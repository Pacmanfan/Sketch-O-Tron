#!/usr/bin/env python3
"""Sketch-O-Tron — the flash layout: application size check and the LittleFS move.

    python3 firmware/flash_layout.py size <firmware.bin> [partitions.csv]
        Compares the application image with its partition (firmware/partitions.csv).
        Exit 1 when it does not fit. The firmware build runs the same check
        (firmware/size_check.py) and fails instead of leaving a flashable image.

    python3 firmware/flash_layout.py migrate <flash-backup.bin> <out-image.bin> [--mklittlefs PATH]
        Moves the internal store (LittleFS: settings, touch calibration,
        machine profile, conversion profiles, and the artwork, jobs and history
        kept internally when no memory card is used) of a full-flash backup taken
        under an older partition table into an image for the current table.
        The partition tables are read from the backup itself (0x8000) and from
        firmware/partitions.csv. Scratch files (/tmp) are left out: the firmware
        removes them at start. Prints the esptool command that writes the image,
        and, as a fallback, the settings as `devtool.py api PUT /settings`
        commands (each under the serial console's line limit).

Host-only: never opens a serial port. mklittlefs comes from --mklittlefs, the
MKLITTLEFS environment variable, PATH, PlatformIO's tool-mklittlefs or the
Arduino IDE's esp32 tools (ADR-000214).
"""
import glob
import hashlib
import json
import os
import shutil
import struct
import subprocess
import sys
import tempfile
import zlib

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PARTITIONS_CSV = os.path.join(ROOT, "firmware", "partitions.csv")

TABLE_OFFSET = 0x8000           # where the bootloader reads the partition table
TABLE_MAX = 0xC00               # 3 KB: at most 95 entries and the MD5 record
ENTRY_MAGIC = b"\xaa\x50"
MD5_MAGIC = b"\xeb\xeb"
LFS_BLOCK = 4096                # esp_littlefs: 4 KB flash sectors
LFS_PAGE = 256                  # CONFIG_LITTLEFS_PAGE_SIZE
CONSOLE_LINE_MAX = 700          # firmware/src/main.cpp serialConsole(): longer lines are cut

TYPES = {"app": 0x00, "data": 0x01}
SUBTYPES = {
    0x00: {"factory": 0x00, "test": 0x20, **{"ota_%d" % i: 0x10 + i for i in range(16)}},
    0x01: {"ota": 0x00, "phy": 0x01, "nvs": 0x02, "coredump": 0x03, "nvs_keys": 0x04, "efuse": 0x05,
           "undefined": 0x06, "esphttpd": 0x80, "fat": 0x81, "spiffs": 0x82, "littlefs": 0x83},
}


class LayoutError(Exception):
    pass


def parse_number(text):
    t = text.strip().upper()
    scale = 1
    if t.endswith("K"):
        scale, t = 1024, t[:-1]
    elif t.endswith("M"):
        scale, t = 1024 * 1024, t[:-1]
    return int(t, 0) * scale


def parse_csv(text):
    """Partitions of an ESP-IDF partition CSV: name, type, subtype, offset, size."""
    parts = []
    for line in text.splitlines():
        line = line.split("#", 1)[0].strip()
        if not line:
            continue
        cells = [c.strip() for c in line.split(",")]
        if len(cells) < 5:
            raise LayoutError("partition line has fewer than 5 fields: %r" % line)
        name, ptype, sub, off, size = cells[:5]
        t = TYPES.get(ptype, None)
        if t is None:
            t = parse_number(ptype)
        s = SUBTYPES.get(t, {}).get(sub, None)
        if s is None:
            s = parse_number(sub)
        if not off:
            raise LayoutError("partition %s has no offset (the table gives every offset explicitly)" % name)
        parts.append({"name": name, "type": t, "subtype": s, "offset": parse_number(off), "size": parse_number(size)})
    return parts


def read_csv(path=PARTITIONS_CSV):
    with open(path, encoding="utf-8") as f:
        return parse_csv(f.read())


def build_binary(parts):
    """The binary table the bootloader reads (as gen_esp32part.py writes it)."""
    out = b""
    for p in parts:
        label = p["name"].encode()[:16].ljust(16, b"\0")
        out += ENTRY_MAGIC + struct.pack("<BBII", p["type"], p["subtype"], p["offset"], p["size"]) + label + struct.pack("<I", 0)
    out += MD5_MAGIC + b"\xff" * 14 + hashlib.md5(out).digest()
    return out.ljust(TABLE_MAX, b"\xff")


def parse_binary(blob):
    """Partitions of a binary partition table (bytes from 0x8000 of a flash image)."""
    parts = []
    for at in range(0, min(len(blob), TABLE_MAX), 32):
        entry = blob[at:at + 32]
        if len(entry) < 32 or entry[:2] in (MD5_MAGIC, b"\xff\xff"):
            break
        if entry[:2] != ENTRY_MAGIC:
            raise LayoutError("no partition table at 0x%x (entry %d has magic %s)" % (TABLE_OFFSET, at // 32, entry[:2].hex()))
        ptype, sub, off, size = struct.unpack("<BBII", entry[2:12])
        name = entry[12:28].split(b"\0", 1)[0].decode("ascii", "replace")
        parts.append({"name": name, "type": ptype, "subtype": sub, "offset": off, "size": size})
    if not parts:
        raise LayoutError("the partition table at 0x%x is empty" % TABLE_OFFSET)
    return parts


def app_partition(parts):
    """The partition the firmware image is written to: factory, else the first OTA slot."""
    apps = [p for p in parts if p["type"] == 0x00]
    if not apps:
        raise LayoutError("the partition table has no application partition")
    factory = [p for p in apps if p["subtype"] == 0x00]
    return factory[0] if factory else min(apps, key=lambda p: p["size"])


def littlefs_partition(parts):
    for p in parts:
        if p["type"] == 0x01 and (p["subtype"] == 0x83 or p["name"] == "littlefs"):
            return p
    raise LayoutError("the partition table has no LittleFS partition")


def check_image(size, parts):
    """(fits, message) for an application image of `size` bytes."""
    app = app_partition(parts)
    left = app["size"] - size
    pct = 100.0 * size / app["size"]
    where = "partition '%s' (0x%x bytes at 0x%x)" % (app["name"], app["size"], app["offset"])
    if left < 0:
        return False, ("ERROR: firmware.bin is %d bytes, %d bytes more than the %d-byte application %s. "
                       "It would not boot, and flashing it would overwrite the start of LittleFS. "
                       "Make room (firmware/partitions.csv, ADR-000214) or trim the code."
                       % (size, -left, app["size"], where))
    return True, "firmware.bin: %d of %d bytes of the application %s (%.1f %%), %d bytes left" % (size, app["size"], where, pct, left)


def check_layout(parts, flash_size=0x400000):
    """Problems of a partition table: overlaps, alignment, beyond the flash."""
    problems = []
    ordered = sorted(parts, key=lambda p: p["offset"])
    for a, b in zip(ordered, ordered[1:]):
        if a["offset"] + a["size"] > b["offset"]:
            problems.append("%s overlaps %s" % (a["name"], b["name"]))
    for p in parts:
        align = 0x10000 if p["type"] == 0x00 else 0x1000
        if p["offset"] % align:
            problems.append("%s at 0x%x is not aligned to 0x%x" % (p["name"], p["offset"], align))
        if p["offset"] + p["size"] > flash_size:
            problems.append("%s ends beyond the %d-byte flash" % (p["name"], flash_size))
    return problems


# ---- the LittleFS move ------------------------------------------------------------

def find_mklittlefs(explicit=None):
    candidates = [explicit, os.environ.get("MKLITTLEFS"), shutil.which("mklittlefs")]
    home = os.path.expanduser("~")
    candidates += sorted(glob.glob(os.path.join(home, ".platformio", "packages", "tool-mklittlefs*", "mklittlefs")))
    candidates += sorted(glob.glob(os.path.join(home, ".arduino15", "packages", "esp32", "tools", "mklittlefs", "*", "mklittlefs")))
    for c in candidates:
        if c and os.path.isfile(c) and os.access(c, os.X_OK):
            return c
    return None


def run_mklittlefs(tool, args):
    res = subprocess.run([tool] + args, capture_output=True, text=True)
    if res.returncode != 0:
        raise LayoutError("mklittlefs %s failed: %s" % (" ".join(args[:2]), (res.stdout + res.stderr).strip()[-400:]))
    return res.stdout


def tree_files(top):
    """{relative path: bytes} of every file under top (empty directories are not kept:
    the firmware creates /art, /jobs, /cfg and /tmp at start)."""
    files = {}
    for d, _, names in os.walk(top):
        for n in names:
            full = os.path.join(d, n)
            with open(full, "rb") as f:
                files[os.path.relpath(full, top).replace(os.sep, "/")] = f.read()
    return files


def unseal(blob):
    """The payload of a sealed file ("SOT1 <crc32> <length>\\n" + payload, core/storage/filesystem.h)."""
    nl = blob.find(b"\n")
    head = blob[:nl].split() if nl > 0 else []
    if len(head) != 3 or head[0] != b"SOT1":
        raise LayoutError("not a sealed file")
    crc, length = int(head[1], 16), int(head[2])
    payload = blob[nl + 1:]
    if len(payload) != length or zlib.crc32(payload) != crc:
        raise LayoutError("sealed file is damaged (length or checksum)")
    return payload


def settings_commands(sealed):
    """The stored settings as `devtool.py api PUT /settings` commands, one per
    category, so each console line stays under CONSOLE_LINE_MAX (a partial
    update keeps every other value, core/network/api.cpp Api::settings)."""
    settings = json.loads(unseal(sealed).decode("utf-8"))
    cmds = []
    for key, value in settings.items():
        if not isinstance(value, dict):
            continue      # "version": the firmware writes its own
        body = json.dumps({key: value}, separators=(",", ":"))
        if len("api PUT /settings ") + len(body) >= CONSOLE_LINE_MAX:
            raise LayoutError("settings category '%s' is too long for one console line" % key)
        cmds.append("python3 firmware/devtool.py api PUT /settings '%s'" % body)
    return cmds


def migrate(backup_path, out_path, tool, csv_path=PARTITIONS_CSV, log=print):
    with open(backup_path, "rb") as f:
        flash = f.read()
    old = littlefs_partition(parse_binary(flash[TABLE_OFFSET:TABLE_OFFSET + TABLE_MAX]))
    new = littlefs_partition(read_csv(csv_path))
    if old["offset"] + old["size"] > len(flash):
        raise LayoutError("the backup is %d bytes; its LittleFS partition ends at 0x%x (take a full-flash backup)"
                          % (len(flash), old["offset"] + old["size"]))
    log("old LittleFS: 0x%x bytes at 0x%x (from the backup's partition table)" % (old["size"], old["offset"]))
    log("new LittleFS: 0x%x bytes at 0x%x (%s)" % (new["size"], new["offset"], os.path.relpath(csv_path, ROOT)))
    with tempfile.TemporaryDirectory(prefix="sot-lfs-", dir=os.path.join(ROOT, "tmp") if os.path.isdir(os.path.join(ROOT, "tmp")) else None) as work:
        old_img = os.path.join(work, "old.bin")
        with open(old_img, "wb") as f:
            f.write(flash[old["offset"]:old["offset"] + old["size"]])
        unpacked = os.path.join(work, "files")
        run_mklittlefs(tool, ["-u", unpacked, "-b", str(LFS_BLOCK), "-p", str(LFS_PAGE), "-s", str(old["size"]), old_img])
        scratch = os.path.join(unpacked, "tmp")
        dropped = sorted(tree_files(scratch)) if os.path.isdir(scratch) else []
        if os.path.isdir(scratch):
            shutil.rmtree(scratch)
        files = tree_files(unpacked)
        if not files:
            raise LayoutError("the old LittleFS holds no files (nothing to keep; was it ever mounted?)")
        total = sum(len(v) for v in files.values())
        # Every file takes whole 4 KB blocks unless it is inlined in its directory; keep a margin.
        blocks = sum((len(v) + LFS_BLOCK - 1) // LFS_BLOCK for v in files.values()) + 16
        if blocks * LFS_BLOCK > new["size"]:
            raise LayoutError("the files (%d bytes in %d) do not fit the new %d-byte LittleFS" % (total, len(files), new["size"]))
        run_mklittlefs(tool, ["-c", unpacked, "-b", str(LFS_BLOCK), "-p", str(LFS_PAGE), "-s", str(new["size"]), out_path])
        if os.path.getsize(out_path) != new["size"]:
            raise LayoutError("mklittlefs wrote %d bytes, not the partition's %d" % (os.path.getsize(out_path), new["size"]))
        check = os.path.join(work, "check")
        run_mklittlefs(tool, ["-u", check, "-b", str(LFS_BLOCK), "-p", str(LFS_PAGE), "-s", str(new["size"]), out_path])
        back = tree_files(check)
        if back != files:
            missing = sorted(set(files) ^ set(back)) or sorted(k for k in files if files[k] != back.get(k))
            raise LayoutError("the new image does not read back the same files: %s" % ", ".join(missing[:5]))
    log("kept %d files, %d bytes; read back identical from the new image:" % (len(files), total))
    for name in sorted(files):
        log("  /%s %d" % (name, len(files[name])))
    if dropped:
        log("left out %d scratch file(s) under /tmp (removed at start anyway)" % len(dropped))
    log("write it after flashing the new firmware (the board must be in the bootloader, as esptool does):")
    log("  esptool --chip esp32 --port /dev/ttyUSB0 --baud 460800 write-flash 0x%x %s" % (new["offset"], out_path))
    if "cfg/settings" in files:
        try:
            cmds = settings_commands(files["cfg/settings"])
            log("fallback, if the store does not mount after the write (the settings only, through the API):")
            for c in cmds:
                log("  " + c)
        except (LayoutError, ValueError) as e:
            log("fallback: the stored settings could not be read (%s)" % e)
    else:
        log("no /cfg/settings in the old store: the device was on its defaults")
    return {"old": old, "new": new, "files": files, "dropped": dropped}


def main(argv):
    import argparse
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="what")
    s = sub.add_parser("size", help="the application image against its partition")
    s.add_argument("image")
    s.add_argument("partitions", nargs="?", default=PARTITIONS_CSV)
    m = sub.add_parser("migrate", help="move the LittleFS of a full-flash backup to the current table")
    m.add_argument("backup")
    m.add_argument("out")
    m.add_argument("--partitions", default=PARTITIONS_CSV, help="the target table (default firmware/partitions.csv)")
    m.add_argument("--mklittlefs", default=None)
    args = ap.parse_args(argv)
    try:
        if args.what == "size":
            ok, msg = check_image(os.path.getsize(args.image), read_csv(args.partitions))
            print(msg)
            return 0 if ok else 1
        if args.what == "migrate":
            tool = find_mklittlefs(args.mklittlefs)
            if not tool:
                print("BLOCKED: mklittlefs was not found (give --mklittlefs PATH or set MKLITTLEFS)")
                return 3
            migrate(args.backup, args.out, tool, args.partitions)
            return 0
    except (LayoutError, OSError) as e:
        print("ERROR: " + str(e))
        return 1
    ap.print_help()
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
