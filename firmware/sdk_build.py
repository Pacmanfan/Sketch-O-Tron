#!/usr/bin/env python3
"""Sketch-O-Tron - the candidate firmware build with the project's own ESP-IDF
settings ("project sdkconfig", ADR-000225, REQ-CHAT-20261206-007).

The Arduino framework comes with its ESP-IDF libraries already compiled.
pioarduino compiles them again with other settings when an environment has
`custom_sdkconfig` ("hybrid compile"). In the installed platform (55.03.313)
that rebuild

  * writes the rebuilt libraries INTO the installed package
    <core>/packages/framework-arduinoespressif32-libs (esp32/lib, esp32/ld,
    esp32/<memory type>/include/sdkconfig.h, and a marker file `sdkconfig`),
    after which every environment without `custom_sdkconfig` deletes both
    Arduino packages and downloads them again;
  * takes <project>/CMakeLists.txt as the ESP-IDF project file and deletes it
    afterwards - in this repository that file is the desktop build;
  * leaves sdkconfig.defaults, sdkconfig.<env>, .dummy/, managed_components/
    and dependencies.lock in the project directory.

So the candidate is never built in the repository's root and never with the
shared PlatformIO directory. This tool builds it

  * from a copy of the firmware's sources (the "shadow project",
    build/sdk/project: platformio.ini, firmware/, core/, ui/, third_party/ of
    one commit, or of the working tree), and
  * with a private copy of the PlatformIO core directory (build/sdk/.platformio),

and refuses anything else. The environment `cyd-i2c100-sdk` exists only in the
shadow project's platformio.ini, which this tool writes; the repository's
platformio.ini has no environment with `custom_sdkconfig`, so `pio run` in the
repository cannot start the rebuild.

    python3 firmware/sdk_build.py items                 the items and their settings
    python3 firmware/sdk_build.py stock                 env cyd-i2c100, the installed libraries -> build/sdk/out/<commit>/stock
    python3 firmware/sdk_build.py build                 every item          -> build/sdk/out/<commit>/all
    python3 firmware/sdk_build.py build --items none    the rebuild alone   -> build/sdk/out/<commit>/none
    python3 firmware/sdk_build.py build --items bt,sockets                 -> build/sdk/out/<commit>/bt+sockets
    python3 firmware/sdk_build.py report --variant all  settings that took effect, sizes against stock
    python3 firmware/sdk_build.py check                 the repository and the shared packages are untouched
    python3 firmware/sdk_build.py upload --variant all  write that image's application to the board, and nothing else

stock, build and report take --source <commit> (default HEAD) or --source
worktree; <commit> above is its first seven characters. The first build
copies the PlatformIO directory (about 5 GB) and compiles every ESP-IDF
library; it needs the network (ESP-IDF's managed components). Each change of
the items compiles the libraries again; another source with the same items
compiles the firmware only. The image is
build/sdk/out/<commit>/<variant>/firmware.bin (for --source worktree:
build/sdk/out/worktree/<variant>/).

An image lies in that folder only when the build that made it ended with
exit code 0. A build that begins removes what an earlier build left there;
one that fails, or whose checks fail, leaves no firmware.bin, so `upload`
cannot find an image of other sources or of an earlier try. The log of a
failed build is kept there as build-failed.log; when PlatformIO named no
error, its last lines are printed. Beside every image source.txt records
what it was built from, with a digest of those sources.

Which libraries the device's firmware is to have is one name in
firmware/device_libraries.txt (`all` since the owner accepted it on 2026-12-08):
`build --items accepted` builds that set, `upload` without --variant writes
it, and `firmware/devtool.py boot` warns when a board's `ready:` line names
another (the firmware says which libraries it was compiled for:
firmware/src/library_set.h). Every image this tool builds is checked: it
fits the application partition, and it names the libraries of its variant.

`upload` is the only command that talks to a board. It writes one file,
firmware.bin, at 0x10000: never the boot loader, the partition table, the
settings (NVS) or the internal store. It asks the board first
(`devtool.py busy`) and writes nothing while the board is in use; a board
that does not answer counts as in use unless --no-answer says it is known
not to run. Flashing restarts the board. --dry-run checks the image and
prints the command. An image of the working tree (--source worktree) is
written only while the tree's sources are what the image was built from:
after any change to them, build again.

Exit codes: 0 done, 1 the build, a check or the write failed, 2 refused (not
isolated, a wrong argument, the board in use, an image that does not pass
its checks), 3 PlatformIO is not installed.
"""
import argparse
import collections
import fnmatch
import hashlib
import os
import re
import shutil
import subprocess
import sys
import tarfile
import time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

ENV = "cyd-i2c100-sdk"      # the candidate; only ever in the shadow project's platformio.ini
BASE_ENV = "cyd-i2c100"     # the environment it extends, and the one it is compared with
MCU = "esp32"
SOURCES = ("firmware", "core", "ui", "third_party")   # what the firmware is built from, beside platformio.ini
NOT_SOURCES = ("__pycache__", "web_assets.h", "*.pyc")  # in those directories, but made by a build or by Python: never copied, never counted
ARDUINO_PACKAGES = ("framework-arduinoespressif32", "framework-arduinoespressif32-libs")
# What the rebuild leaves in its project directory (and sdkconfig.* files). It
# also deletes that directory's CMakeLists.txt.
LEFTOVERS = (".dummy", "managed_components", "dependencies.lock")
# A custom_sdkconfig must not be empty for the rebuild to start: the variant
# without items sets one option to the value it already has.
NO_OP = "CONFIG_WL_SECTOR_SIZE_4096=y"

STOCK = "stock"              # the shipped libraries: as a variant, in device_libraries.txt and in the firmware's `ready:` line
ACCEPTED = "accepted"        # for --items and --variant: the set named in ACCEPTED_FILE
ACCEPTED_FILE = os.path.join(ROOT, "firmware", "device_libraries.txt")
APP_IMAGE = "firmware.bin"
FLASHABLE = ("firmware.bin", "firmware.factory.bin")   # what a build that did not pass must not leave behind
RECORD = "source.txt"            # beside an image: what it was built from, and the digest of those sources
BUILD_LOG = "build.log"
FAILED_LOG = "build-failed.log"  # the log of the last build that failed in a folder; later builds leave it
LOG_TAIL = 20                    # lines of a failed build's output that are printed
APP_OFFSET = 0x10000         # the application's place in the flash: the only one `upload` writes
UPLOAD_BAUD = 460800
MARKER = b"sot-libraries:"   # firmware/src/library_set.h, libraryMarker()

# The items of docs/audits/memory-pipeline-audit.md 16.8, each selectable by
# itself so that the board can judge it alone. `set` are the lines given to
# custom_sdkconfig; `expect` is what the generated sdkconfig must then say
# (None: the option is not set); `stock` is what the framework ships;
# `define` are preprocessor definitions the item needs in both compile passes.
ITEMS = [
    {"key": "fat-sector",
     "title": "FAT: 512-byte sectors (memory cards never have another size; the larger one is for a FAT "
              "volume in the flash, which the firmware does not have)",
     "set": ["CONFIG_WL_SECTOR_SIZE_512=y", "# CONFIG_WL_SECTOR_SIZE_4096 is not set"],
     # Arduino 3.3.13's SD, SD_MMC and USB libraries choose between FATFS::ssize
     # and a fixed 512 by `#if _MAX_SS != 512`, the name FatFs gave its setting
     # before R0.13. It is defined nowhere any more, so they always read ssize,
     # a field FatFs has only when it is built for several sector sizes: with
     # 512 alone they do not compile. Defining it selects their own 512 branch.
     "define": ["_MAX_SS=512"],
     "expect": {"CONFIG_WL_SECTOR_SIZE": "512", "CONFIG_WL_SECTOR_SIZE_512": "y", "CONFIG_WL_SECTOR_SIZE_4096": None},
     "stock": {"CONFIG_WL_SECTOR_SIZE": "4096", "CONFIG_WL_SECTOR_SIZE_512": None, "CONFIG_WL_SECTOR_SIZE_4096": "y"}},
    {"key": "fat-cache",
     "title": "FAT: no sector buffer in every open file (the files share the volume's one)",
     "set": ["# CONFIG_FATFS_PER_FILE_CACHE is not set"],
     "expect": {"CONFIG_FATFS_PER_FILE_CACHE": None},
     "stock": {"CONFIG_FATFS_PER_FILE_CACHE": "y"}},
    {"key": "bt",
     "title": "Bluetooth off (the firmware uses none)",
     "set": ["# CONFIG_BT_ENABLED is not set"],
     "expect": {"CONFIG_BT_ENABLED": None, "CONFIG_BT_BLUEDROID_ENABLED": None, "CONFIG_BT_CONTROLLER_ENABLED": None},
     "stock": {"CONFIG_BT_ENABLED": "y", "CONFIG_BT_BLUEDROID_ENABLED": "y", "CONFIG_BT_CONTROLLER_ENABLED": "y"}},
    {"key": "lwip-windows",
     "title": "lwIP: TCP send buffer and receive window of two segments instead of four",
     "set": ["CONFIG_LWIP_TCP_SND_BUF_DEFAULT=2920", "CONFIG_LWIP_TCP_WND_DEFAULT=2920"],
     "expect": {"CONFIG_LWIP_TCP_SND_BUF_DEFAULT": "2920", "CONFIG_LWIP_TCP_WND_DEFAULT": "2920"},
     "stock": {"CONFIG_LWIP_TCP_SND_BUF_DEFAULT": "5744", "CONFIG_LWIP_TCP_WND_DEFAULT": "5760"}},
    {"key": "sockets",
     "title": "lwIP: 4 sockets instead of 16 (the web server uses lwIP's callback interface, not sockets)",
     "set": ["CONFIG_LWIP_MAX_SOCKETS=4"],
     "expect": {"CONFIG_LWIP_MAX_SOCKETS": "4"},
     "stock": {"CONFIG_LWIP_MAX_SOCKETS": "16"}},
    {"key": "timer-stack",
     "title": "esp_timer task stack 3,584 + 512 bytes (ESP-IDF's own default) instead of 8,192 + 512",
     "set": ["CONFIG_ESP_TIMER_TASK_STACK_SIZE=3584"],
     "expect": {"CONFIG_ESP_TIMER_TASK_STACK_SIZE": "3584"},
     "stock": {"CONFIG_ESP_TIMER_TASK_STACK_SIZE": "8192"}},
    {"key": "event-stack",
     "title": "event task (sys_evt) stack 1,024 + 2,560 bytes instead of 2,048 + 2,560",
     "set": ["CONFIG_ESP_SYSTEM_EVENT_TASK_STACK_SIZE=1024"],
     "expect": {"CONFIG_ESP_SYSTEM_EVENT_TASK_STACK_SIZE": "1024"},
     "stock": {"CONFIG_ESP_SYSTEM_EVENT_TASK_STACK_SIZE": "2048"}},
]
KEYS = [item["key"] for item in ITEMS]


class Refused(Exception):
    """The request is not carried out: it would leave the isolation, or write
    to a board what must not be written or while it must not be."""


# --------------------------------------------------------------------------
# Items and the shadow project's platformio.ini
# --------------------------------------------------------------------------

def select_items(text):
    """'all', 'none' or a comma-separated list of keys -> the keys, in ITEMS' order."""
    text = (text or "all").strip()
    if text == "all":
        return list(KEYS)
    if text == "none":
        return []
    wanted = [part.strip() for part in text.split(",") if part.strip()]
    unknown = [key for key in wanted if key not in KEYS]
    if unknown or not wanted:
        raise Refused("unknown item(s) %s; the items are: %s" % (", ".join(unknown) or "(none given)", ", ".join(KEYS)))
    return [key for key in KEYS if key in wanted]


def variant_name(keys):
    if list(keys) == KEYS:
        return "all"
    return "+".join(keys) if keys else "none"


def variant_keys(variant):
    """The items of a variant's name: none for the shipped libraries and for the rebuild alone."""
    return [] if variant == STOCK else select_items(variant.replace("+", ","))


def library_name(keys):
    """What a firmware with these items calls its libraries in its `ready:`
    line (libraryName() in firmware/src/library_set.h). Libraries compiled
    again with the shipped settings (variant none) are `stock` there too:
    the name is made from the settings, and those are the same."""
    return variant_name(keys) if keys else STOCK


def library_marker(keys):
    """The constant such a firmware carries (libraryMarker() there)."""
    return MARKER + b"".join(b" " + key.encode() for key in KEYS if key in keys) + b";"


def image_markers(data):
    """Every library marker in an image, as text. None: the image names no
    libraries (sources from before the marker); more than one: not an image
    of this firmware."""
    return sorted(set(m.decode() for m in re.findall(re.escape(MARKER) + rb"(?: [a-z-]+)*;", data)))


def read_accepted(path=None):
    """The libraries the device's firmware is to have: the one name in
    firmware/device_libraries.txt, as a variant's name (`stock`, `all` or
    keys joined by `+`)."""
    path = path or ACCEPTED_FILE
    try:
        with open(path) as f:
            names = [line.split("#", 1)[0].strip() for line in f]
    except OSError as error:
        raise Refused("%s cannot be read (%s): it names the libraries the device's firmware is to have" % (path, error.strerror))
    names = [name for name in names if name]
    if len(names) != 1:
        raise Refused("%s must name one set of libraries, `stock` or items; it has %d" % (path, len(names)))
    if names[0] == STOCK:
        return STOCK
    keys = select_items(names[0].replace("+", ","))
    if not keys:
        raise Refused("%s: `none` cannot be checked on a board (its firmware says `stock`); write `stock`" % path)
    return variant_name(keys)


def sdkconfig_lines(keys):
    lines = []
    for item in ITEMS:
        if item["key"] in keys:
            lines += item["set"]
    return lines or [NO_OP]


def definitions(keys):
    found = []
    for item in ITEMS:
        if item["key"] in keys:
            found += item.get("define", [])
    return found


def env_section(keys):
    """The [env:cyd-i2c100-sdk] section. A line that starts with '#' is quoted:
    PlatformIO's parser would drop it as a comment, and the builder strips the
    quotes again."""
    out = ["",
           "; Written by firmware/sdk_build.py for the shadow project (ADR-000225). Not for the",
           "; repository's platformio.ini: the library rebuild this starts would replace the shared",
           "; framework package and delete the repository's CMakeLists.txt.",
           "; items: %s" % variant_name(keys),
           "[env:%s]" % ENV,
           "extends = env:%s" % BASE_ENV,
           "custom_sdkconfig ="]
    for line in sdkconfig_lines(keys):
        out.append("    " + ("'%s'" % line if line.startswith("#") else line))
    if definitions(keys):
        # for the firmware's own compile pass; the library pass ignores
        # build_flags and gets them through EXTRA_CPPFLAGS (cmd_build)
        out += ["build_flags =", "    ${env:%s.build_flags}" % BASE_ENV] + ["    -D %s" % name for name in definitions(keys)]
    return "\n".join(out) + "\n"


def shadow_ini(root_ini, keys):
    if "custom_sdkconfig" in root_ini:
        raise Refused("the repository's platformio.ini already has a custom_sdkconfig: remove it (ADR-000225)")
    if "[env:%s]" % BASE_ENV not in root_ini:
        raise Refused("platformio.ini has no [env:%s] to extend" % BASE_ENV)
    return root_ini.rstrip("\n") + "\n" + env_section(keys)


# --------------------------------------------------------------------------
# sdkconfig text
# --------------------------------------------------------------------------

_ASSIGN = re.compile(r"^(CONFIG_[A-Za-z0-9_]+)=(.*)$")
_UNSET = re.compile(r"^# (CONFIG_[A-Za-z0-9_]+) is not set$")


def parse_sdkconfig(text, offered=False):
    """sdkconfig text -> {option: value}; an option that is not set is absent.
    With `offered`, an option the file says "is not set" is kept with the
    value None: it is offered by this configuration and switched off, unlike
    one the file does not mention (its component is not part of the build, or
    what it depends on is off)."""
    values = {}
    for line in text.splitlines():
        line = line.strip()
        match = _ASSIGN.match(line)
        if match:
            values[match.group(1)] = match.group(2)
            continue
        match = _UNSET.match(line)
        if match:
            if offered:
                values[match.group(1)] = None
            else:
                values.pop(match.group(1), None)
    return values


def parse_sdkconfig_h(text):
    """sdkconfig.h text -> {option: value} ('y' is written as 1 there)."""
    values = {}
    for line in text.splitlines():
        match = re.match(r"^#define (CONFIG_[A-Za-z0-9_]+) (.*)$", line.strip())
        if match:
            values[match.group(1)] = match.group(2)
    return values


def check_settings(values, keys, header=False):
    """Compare a generated configuration with what the chosen items ask for.
    Returns [(item key, option, wanted, found, ok)]; an item that was not chosen
    must still have the framework's value."""
    rows = []
    for item in ITEMS:
        wanted = item["expect"] if item["key"] in keys else item["stock"]
        for option, value in wanted.items():
            found = values.get(option)
            if header and value == "y":
                value = "1"
            rows.append((item["key"], option, value, found, found == value))
    return rows


def config_differences(old, new):
    """Two configurations parsed with `offered` -> (changed, gone): `changed`
    lists [(option, old value, new value)] for every option the new one still
    mentions with another value, and every option it adds; `gone` are the
    options that were set and that the new one does not mention any more."""
    changed, gone = [], []
    for option in sorted(set(old) | set(new)):
        before, after = old.get(option), new.get(option)
        if option not in new:
            if before is not None:
                gone.append(option)
        elif before != after:
            changed.append((option, before, after))
    return changed, gone


# --------------------------------------------------------------------------
# Where things are
# --------------------------------------------------------------------------

class Layout:
    """The directories of one invocation. Everything this tool writes is under sdk_dir."""

    def __init__(self, root=ROOT, sdk_dir=None, source_core=None):
        self.root = os.path.realpath(root)
        self.sdk_dir = os.path.realpath(sdk_dir or os.environ.get("SOT_SDK_DIR") or os.path.join(self.root, "build", "sdk"))
        self.source_core = os.path.realpath(source_core or os.environ.get("PLATFORMIO_CORE_DIR")
                                            or os.path.expanduser("~/.platformio"))
        # The builder deletes a framework package only below a path that
        # contains ".platformio" and "packages": keep the name.
        self.core = os.path.join(self.sdk_dir, ".platformio")
        self.project = os.path.join(self.sdk_dir, "project")
        self.stock_project = os.path.join(self.sdk_dir, "stock")
        self.out = os.path.join(self.sdk_dir, "out")
        self.cache = os.path.join(self.sdk_dir, "cache")

    def libs(self, core=None):
        return os.path.join(core or self.core, "packages", "framework-arduinoespressif32-libs")


def inside(path, parent):
    path, parent = os.path.realpath(path), os.path.realpath(parent)
    return path == parent or path.startswith(parent + os.sep)


def check_isolation(layout):
    """Refuse a layout in which the rebuild could reach the repository's own
    files or the shared PlatformIO directory."""
    if inside(layout.root, layout.sdk_dir):
        raise Refused("the build directory %s contains the repository" % layout.sdk_dir)
    if inside(layout.core, layout.source_core) or inside(layout.source_core, layout.core):
        raise Refused("the private PlatformIO directory %s is not apart from the shared one %s" % (layout.core, layout.source_core))
    if inside(layout.source_core, layout.sdk_dir):
        raise Refused("the shared PlatformIO directory %s lies inside the build directory" % layout.source_core)
    for project in (layout.project, layout.stock_project):
        if not inside(project, layout.sdk_dir) or os.path.realpath(project) == layout.root:
            raise Refused("the shadow project %s is not inside %s" % (project, layout.sdk_dir))
    if inside(layout.sdk_dir, layout.root):
        # Inside the repository the directory must be one git ignores, so that
        # nothing the rebuild leaves can be committed.
        probe = subprocess.run(["git", "-C", layout.root, "check-ignore", "-q", layout.sdk_dir])
        if probe.returncode != 0:
            raise Refused("%s is inside the repository but not ignored by git" % layout.sdk_dir)


def scrubbed_env(core, cache=None, environ=None, define=()):
    """The environment of a PlatformIO run in the core directory `core`:
    nothing inherited that could point it at another directory or add compiler
    options. `cache` is given for the private directory only; `define` are
    preprocessor definitions for the library pass (ESP-IDF's project.cmake
    reads EXTRA_CPPFLAGS). The library pass also gets the project's own build
    flags, which PlatformIO has applied before it starts: its definitions, and
    its -fexceptions, which comes after everything given here and gives the
    libraries' C code unwind tables (about 61 KB of flash in the image)."""
    env = {name: value for name, value in (environ if environ is not None else os.environ).items()
           if not name.startswith(("PLATFORMIO_", "IDF_", "ESP_IDF_", "EXTRA_C"))
           and name not in ("PIOENV", "VIRTUAL_ENV", "PYTHONPATH")}
    env["PLATFORMIO_SETTING_ENABLE_TELEMETRY"] = "no"
    env["PLATFORMIO_CORE_DIR"] = core
    if cache:
        # ESP-IDF's component manager caches its downloads in the user's cache
        # directory unless told otherwise.
        env["IDF_COMPONENT_CACHE_PATH"] = os.path.join(cache, "idf-components")
    if define:
        env["EXTRA_CPPFLAGS"] = " ".join("-D%s" % name for name in define)
    return env


# --------------------------------------------------------------------------
# The private PlatformIO directory
# --------------------------------------------------------------------------

def relocate(tree, old, new):
    """Rewrite every text file under `tree` that names the directory `old`
    (the virtual environments' scripts, package records) to name `new`."""
    listing = subprocess.run(["grep", "-rIlZ", "--exclude-dir=__pycache__", "-F", old, tree], capture_output=True)
    if listing.returncode not in (0, 1):
        raise Refused("grep failed while relocating %s: %s" % (tree, listing.stderr.decode(errors="replace").strip()))
    count = 0
    for name in [n for n in listing.stdout.split(b"\0") if n]:
        path = os.fsdecode(name)
        if os.path.islink(path):
            continue
        with open(path, "rb") as f:
            data = f.read()
        # `new` contains `old` when the copy is made of a copy: replace whole names only once.
        changed = data.replace(os.fsencode(new), b"\0SOT\0").replace(os.fsencode(old), os.fsencode(new)).replace(b"\0SOT\0", os.fsencode(new))
        if changed != data:
            mode = os.stat(path).st_mode
            with open(path, "wb") as f:
                f.write(changed)
            os.chmod(path, mode)
            count += 1
    return count


def stock_libraries(libs):
    """True when a framework-arduinoespressif32-libs package is as it was
    installed: the rebuild's marker and its saved template are absent."""
    return (os.path.isdir(os.path.join(libs, MCU, "lib")) and not os.path.exists(os.path.join(libs, "sdkconfig"))
            and not os.path.exists(os.path.join(libs, MCU, "sdkconfig.orig")))


def prepare_core(layout, say=print):
    """Make the private copy of the PlatformIO directory, once."""
    stamp = os.path.join(layout.core, ".sot-private-core")
    if os.path.isfile(stamp):
        return False
    if not os.path.isfile(os.path.join(layout.source_core, "penv", "bin", "pio")):
        raise Refused("no PlatformIO in %s (penv/bin/pio)" % layout.source_core)
    if not stock_libraries(layout.libs(layout.source_core)):
        raise Refused("the framework libraries in %s are not the installed ones (a library rebuild has been run there): "
                      "reinstall them before copying" % layout.source_core)
    if os.path.exists(layout.core):
        shutil.rmtree(layout.core)
    say("sdk_build: copying %s to %s (about 5 GB, once)" % (layout.source_core, layout.core))
    # .cache holds downloads only; everything else is needed (packages,
    # platforms, the tools ESP-IDF installs, both virtual environments).
    shutil.copytree(layout.source_core, layout.core, symlinks=True, ignore=shutil.ignore_patterns(".cache"))
    count = relocate(layout.core, layout.source_core, layout.core)
    say("sdk_build: %d file(s) of the copy now name the copy instead of %s" % (count, layout.source_core))
    with open(stamp, "w") as f:
        f.write("private copy of %s for firmware/sdk_build.py (ADR-000225)\n" % layout.source_core)
    return True


def restore_arduino_packages(layout, say=print):
    """Put the installed Arduino packages back into the private directory, so
    that the builder compiles the libraries instead of downloading the packages
    again (which it does when it finds rebuilt libraries of other settings)."""
    if not stock_libraries(layout.libs(layout.source_core)):
        raise Refused("the framework libraries in %s are not the installed ones any more" % layout.source_core)
    for package in ARDUINO_PACKAGES:
        source = os.path.join(layout.source_core, "packages", package)
        target = os.path.join(layout.core, "packages", package)
        if not inside(target, layout.core) or not os.path.isdir(source):
            raise Refused("cannot restore %s" % package)
        if os.path.exists(target):
            shutil.rmtree(target)
        shutil.copytree(source, target, symlinks=True)
    say("sdk_build: the Arduino packages of the private directory are the installed ones again")


# --------------------------------------------------------------------------
# The shadow project
# --------------------------------------------------------------------------

def git(root, *args):
    return subprocess.run(["git", "-C", root] + list(args), capture_output=True, text=True, check=True).stdout.strip()


def resolve_source(root, source):
    """'worktree' or a revision -> (label for the record, revision or None,
    the name of its output directory). The builds of one source are kept
    together, so that a variant is compared with the stock build of the same
    sources."""
    head = git(root, "rev-parse", "HEAD")
    if source == "worktree":
        dirty = git(root, "status", "--porcelain", "--", "platformio.ini", *SOURCES)
        return ("working tree at %s%s" % (head[:7], " with local changes" if dirty else ""), None, "worktree")
    revision = git(root, "rev-parse", "--verify", source + "^{commit}")
    return ("commit %s" % revision, revision, revision[:7])


def sync_project(layout, project, revision, ini_text, reset=False):
    """Bring the shadow project's sources to `revision` (None: the working
    tree) and write its platformio.ini. Everything else in it (the rebuild's
    files, the build directory) stays, unless `reset`."""
    check_isolation(layout)
    if not inside(project, layout.sdk_dir) or os.path.realpath(project) in (layout.sdk_dir, layout.root):
        raise Refused("not a shadow project: %s" % project)
    if reset and os.path.isdir(project):
        shutil.rmtree(project)
    os.makedirs(project, exist_ok=True)
    for name in SOURCES:
        target = os.path.join(project, name)
        if os.path.isdir(target):
            shutil.rmtree(target)
    if revision is None:
        skip = shutil.ignore_patterns(*NOT_SOURCES)
        for name in SOURCES:
            shutil.copytree(os.path.join(layout.root, name), os.path.join(project, name), ignore=skip)
    else:
        archive = subprocess.Popen(["git", "-C", layout.root, "archive", "--format=tar", revision, "--"] + list(SOURCES),
                                   stdout=subprocess.PIPE)
        with archive.stdout, tarfile.open(fileobj=archive.stdout, mode="r|") as tar:
            try:
                tar.extractall(project, filter="data")
            except TypeError:  # Python before 3.12
                tar.extractall(project)
        if archive.wait() != 0:
            raise Refused("git archive %s failed" % revision)
    with open(os.path.join(project, "platformio.ini"), "w") as f:
        f.write(ini_text)


def root_ini(layout, revision):
    if revision is None:
        with open(os.path.join(layout.root, "platformio.ini")) as f:
            return f.read()
    return git(layout.root, "show", "%s:platformio.ini" % revision) + "\n"


def sources_digest(base, ini_text):
    """One digest of what a firmware is built from: every file of SOURCES
    below `base`, by name and content, and the text of platformio.ini. The
    shadow project straight after `sync_project` and the working tree it was
    copied from give the same digest for as long as the tree is not changed;
    what a build or Python adds there (NOT_SOURCES) does not count."""
    def skipped(name):
        return any(fnmatch.fnmatch(name, pattern) for pattern in NOT_SOURCES)
    digest = hashlib.sha256()
    digest.update(hashlib.sha256(ini_text.encode()).hexdigest().encode() + b"\n")
    for top in SOURCES:
        # followlinks: the copy of a working tree holds a linked directory's files, not the link
        for folder, dirs, files in os.walk(os.path.join(base, top), followlinks=True):
            dirs[:] = sorted(name for name in dirs if not skipped(name))
            for name in sorted(files):
                if skipped(name):
                    continue
                path = os.path.join(folder, name)
                with open(path, "rb") as f:
                    mark = hashlib.sha256(f.read()).hexdigest()
                digest.update(("%s\0%s\n" % (os.path.relpath(path, base).replace(os.sep, "/"), mark)).encode())
    return digest.hexdigest()[:32]


def write_record(out_dir, label, digest):
    with open(os.path.join(out_dir, RECORD), "w") as f:
        f.write("%s\nsources %s\n" % (label, digest))


def read_record(out_dir):
    """(what the build in `out_dir` was made from, the digest of those
    sources): each None when the folder does not say."""
    try:
        with open(os.path.join(out_dir, RECORD)) as f:
            lines = [line.strip() for line in f.read().splitlines() if line.strip()]
    except OSError:
        return None, None
    digests = [line.split()[1] for line in lines[1:] if line.startswith("sources ") and len(line.split()) == 2]
    return (lines[0] if lines else None), (digests[0] if digests else None)


def seed_libdeps(layout, project, env):
    """The pinned libraries (lvgl, the web server) are taken from the
    repository's own download when there is one, instead of the registry."""
    source = os.path.join(layout.root, "build", "pio-libdeps", BASE_ENV)
    target = os.path.join(project, "build", "pio-libdeps", env)
    if os.path.isdir(source) and not os.path.isdir(target):
        shutil.copytree(source, target, symlinks=True)


def names_a_cause(line):
    """Does this line of PlatformIO's output say why a build failed? A
    compiler or linker error ("error:", also "fatal error:"), SCons's own
    ("*** [target] Error 1", "scons: *** ..."), or PlatformIO's ("Error: ...").
    The rebuild's banners ("*** Compile Arduino IDF libs ... ***") do not."""
    text = line.strip()
    if "error:" in text or "undefined reference" in text or text.startswith("Error"):
        return True
    return "***" in text and not (text.startswith("***") and text.endswith("***") and len(text) > 6)


def run_pio(pio, project, env_name, env, log_path, say=print, verbose=False):
    """pio run -e <env> in `project`; the output goes to the log and, in short,
    to the terminal. `verbose` puts every compiler command in the log. The
    lines that name a cause are printed as they come. When the build fails
    and no line named one, that is said and the end of the output is
    printed: it is all there is to go by."""
    os.makedirs(os.path.dirname(log_path), exist_ok=True)
    started = time.time()
    tail = collections.deque(maxlen=LOG_TAIL)
    lines = causes = 0
    command = [pio, "run", "-d", project, "-e", env_name] + (["-v"] if verbose else [])
    with open(log_path, "w") as log, subprocess.Popen(command, cwd=project, env=env, stdout=subprocess.PIPE,
                                                      stderr=subprocess.STDOUT, text=True, errors="replace") as proc:
        for line in proc.stdout:
            log.write(line)
            lines += 1
            tail.append(line.rstrip())
            cause = names_a_cause(line)
            causes += cause
            if cause or line.startswith(("***", "RAM:", "Flash:", "firmware.bin", "=====")) or "[FAILED]" in line:
                say("  " + line.rstrip())
        code = proc.wait()
    say("sdk_build: pio run -e %s: exit %d after %d s (log: %s)" % (env_name, code, time.time() - started, log_path))
    if code != 0 and not causes:
        say("sdk_build: none of the %d lines PlatformIO printed names an error. The last %d:" % (lines, len(tail)))
        for line in tail:
            say("  | " + line)
    return code


OUTPUTS = ("firmware.bin", "firmware.factory.bin", "firmware.elf", "firmware.map", "bootloader.bin", "partitions.bin")
SETTINGS = ("sdkconfig", "sdkconfig.h", "sdkconfig.defaults")   # of the library rebuild, kept beside its image


def clear_outputs(out_dir):
    """A build that begins takes its folder over: what an earlier build left
    there is of other sources (the working tree's folder has one name for
    every state of the tree) or of an earlier try, and neither `report` nor
    `upload` may find it if this build fails. Returns the names removed. The
    log of the last failed build stays, and so does a file this tool did not
    write."""
    removed = []
    if os.path.isdir(out_dir):
        for name in sorted(os.listdir(out_dir)):
            if name in OUTPUTS + SETTINGS + (RECORD, BUILD_LOG, "report.txt") or (name.startswith("options-gone-") and name.endswith(".txt")):
                os.remove(os.path.join(out_dir, name))
                removed.append(name)
    return removed


def withdraw_image(out_dir):
    """After a build that did not pass: nothing that could be flashed stays.
    The ELF, the map and the settings stay for whoever looks into it."""
    removed = []
    for name in FLASHABLE:
        path = os.path.join(out_dir, name)
        if os.path.isfile(path):
            os.remove(path)
            removed.append(name)
    return removed


def keep_failed_log(out_dir):
    """The log of a build that failed gets a name the next build does not
    take: the cause can still be read after a second try has passed."""
    log, kept = os.path.join(out_dir, BUILD_LOG), os.path.join(out_dir, FAILED_LOG)
    if os.path.isfile(log):
        os.replace(log, kept)
    return kept


def build_failed(out_dir, why, say=print):
    """What every failed build says at its end; returns the exit code."""
    removed = withdraw_image(out_dir)
    say("sdk_build: NO IMAGE: %s. %s holds no firmware.bin%s; `upload` will ask for a build."
        % (why, out_dir, " (removed: %s)" % ", ".join(removed) if removed else ""))
    return 1


def collect(build_dir, out_dir, extra=()):
    os.makedirs(out_dir, exist_ok=True)
    missing = []
    for name in OUTPUTS:
        source = os.path.join(build_dir, name)
        if os.path.isfile(source):
            shutil.copy2(source, os.path.join(out_dir, name))
        else:
            missing.append(name)
    for source, name in extra:
        if os.path.isfile(source):
            shutil.copy2(source, os.path.join(out_dir, name))
        else:
            missing.append(name)
    return missing


def memory_type_dir(libs):
    """esp32dev: flash mode dio -> <libs>/esp32/dio_qspi (the builder's rule)."""
    return os.path.join(libs, MCU, "dio_qspi")


# --------------------------------------------------------------------------
# What must stay as it was
# --------------------------------------------------------------------------

def fingerprint(directory, content=False):
    """A digest of a directory's file names and sizes, with either their
    modification times or (`content`) what they contain."""
    digest = hashlib.sha256()
    count = 0
    for base, dirs, files in os.walk(directory):
        dirs.sort()
        for name in sorted(files):
            if name.startswith("pioarduino-build.py."):
                # every build, also an ordinary one, keeps a copy of the
                # package's build script beside it while it runs
                continue
            path = os.path.join(base, name)
            try:
                st = os.lstat(path)
                if content and not os.path.islink(path):
                    with open(path, "rb") as f:
                        mark = hashlib.sha256(f.read()).hexdigest()
                else:
                    mark = str(st.st_mtime_ns)
            except OSError:
                continue
            digest.update(("%s\0%d\0%s\n" % (os.path.relpath(path, directory), st.st_size, mark)).encode())
            count += 1
    return "%s (%d files)" % (digest.hexdigest()[:16], count)


def shared_state(layout):
    """What a rebuild must not change: the shared Arduino packages and the
    repository's root."""
    state = {}
    for package in ARDUINO_PACKAGES:
        # Every build, also an ordinary one, writes the framework's
        # idf_component.yml again with what it held: that package (84 MB) is
        # compared by content, the libraries (2.4 GB) by size and time.
        state["shared " + package] = fingerprint(os.path.join(layout.source_core, "packages", package),
                                                 content=not package.endswith("-libs"))
    # The rebuild deletes its project's CMakeLists.txt; the repository's is the desktop build.
    state["repository CMakeLists.txt"] = "present" if os.path.isfile(os.path.join(layout.root, "CMakeLists.txt")) else "missing"
    left = [name for name in os.listdir(layout.root) if name in LEFTOVERS or name.startswith("sdkconfig")]
    state["rebuild files in the repository's root"] = ", ".join(sorted(left)) or "none"
    state["shared libraries are the installed ones"] = "yes" if stock_libraries(layout.libs(layout.source_core)) else "NO"
    return state


def check_untouched(layout, before=None, say=print):
    after = shared_state(layout)
    ok = (after["rebuild files in the repository's root"] == "none" and after["repository CMakeLists.txt"] != "missing"
          and after["shared libraries are the installed ones"] == "yes")
    for name in sorted(after):
        changed = before is not None and before.get(name) != after[name]
        ok = ok and not changed
        say("  %-42s %s%s" % (name, after[name], "   CHANGED (was %s)" % before.get(name) if changed else ""))
    say("sdk_build: the repository and the shared packages are %s" % ("untouched" if ok else "NOT as they were"))
    return ok


# --------------------------------------------------------------------------
# Sizes
# --------------------------------------------------------------------------

def tool(layout, name):
    return os.path.join(layout.source_core, "packages", "toolchain-xtensa-esp-elf", "bin", "xtensa-esp32-elf-" + name)


def section_sizes(layout, elf):
    """{section: (size, address)} of an ELF, from the toolchain's `size -A`."""
    out = subprocess.run([tool(layout, "size"), "-A", elf], capture_output=True, text=True, check=True).stdout
    sections = {}
    for line in out.splitlines():
        parts = line.split()
        if len(parts) == 3 and parts[0].startswith(".") and parts[1].isdigit():
            sections[parts[0]] = (int(parts[1]), int(parts[2]))
    return sections


def symbol_sizes(layout, elf):
    out = subprocess.run([tool(layout, "nm"), "-S", "--defined-only", elf], capture_output=True, text=True, check=True).stdout
    symbols = {}
    for line in out.splitlines():
        parts = line.split()
        if len(parts) == 4:
            symbols[parts[3]] = (int(parts[1], 16), parts[2])
    return symbols


STRUCTURES = (("sizeof(FATFS)", "a mounted FAT volume, with its sector window"),
              ("sizeof(FIL)", "an open file on it"),
              ("sizeof(vfs_fat_ctx_t)", "the mount's context, before its files"),
              ("sizeof(sockets)", "lwIP's socket table"))


def structure_sizes(layout, elf):
    """{expression: bytes} read from the ELF's debug information with the
    toolchain's gdb; empty when gdb is not installed."""
    gdb = os.path.join(layout.source_core, "packages", "tool-xtensa-esp-elf-gdb", "bin", "xtensa-esp32-elf-gdb")
    if not os.path.isfile(gdb):
        return {}
    cmd = [gdb, "-batch", "-nx"]
    for expression, _ in STRUCTURES:
        cmd += ["-ex", "print %s" % expression]
    out = subprocess.run(cmd + [elf], capture_output=True, text=True).stdout
    values = [int(m) for m in re.findall(r"^\$\d+ = (\d+)$", out, re.M)]
    return dict(zip((e for e, _ in STRUCTURES), values)) if len(values) == len(STRUCTURES) else {}


def image_figures(layout, out_dir):
    """The figures of one build that the comparison uses."""
    elf = os.path.join(out_dir, "firmware.elf")
    sections = section_sizes(layout, elf)
    size = lambda name: sections.get(name, (0, 0))[0]  # noqa: E731
    figures = {
        "firmware.bin": os.path.getsize(os.path.join(out_dir, "firmware.bin")),
        "code in flash (.flash.text)": size(".flash.text"),
        "constants in flash (.flash.rodata)": size(".flash.rodata"),
        "code in RAM (.iram0.vectors + .iram0.text)": size(".iram0.vectors") + size(".iram0.text"),
        "initialised data (.dram0.data)": size(".dram0.data"),
        "zeroed data (.dram0.bss)": size(".dram0.bss"),
        "static RAM (.dram0.data + .dram0.bss)": size(".dram0.data") + size(".dram0.bss"),
    }
    figures["start of .dram0.data"] = sections.get(".dram0.data", (0, 0))[1]
    figures["end of static RAM (heap begins)"] = sections.get(".dram0.heap_start", (0, 0))[1]
    return figures


def check_image(out_dir, variant, board_csv=None):
    """What an image has to pass before it is called built, and again before
    it is written to a board: (good, lines to print).

      * it is an application image and fits the application partition of
        the table it was built with (PlatformIO's own size line runs in the
        build; this is the file that will be flashed, checked where it lies);
      * that partition starts where `upload` writes, and with `board_csv`
        (the repository's firmware/partitions.csv, the table on the board:
        `upload` never writes a table) it is the same partition;
      * the firmware names the libraries of the variant it is filed under.
        An image of sources from before the marker names none: that is
        said, and it is not a failure."""
    import flash_layout   # beside this file
    lines, good = [], True
    image = os.path.join(out_dir, APP_IMAGE)
    with open(image, "rb") as f:
        data = f.read()
    if data[:1] != b"\xe9":
        good = False
        lines.append("ERROR: %s is not an ESP32 application image (it begins with 0x%s, not 0xe9)" % (image, data[:1].hex() or "nothing"))
    try:
        with open(os.path.join(out_dir, "partitions.bin"), "rb") as f:
            app = flash_layout.app_partition(flash_layout.parse_binary(f.read()))
        fits, message = flash_layout.check_image(len(data), [app])
        good = good and fits
        lines.append(message)
        if app["offset"] != APP_OFFSET:
            good = False
            lines.append("ERROR: its partition table has the application at 0x%x; this tool writes at 0x%x only" % (app["offset"], APP_OFFSET))
        if board_csv:
            board = flash_layout.app_partition(flash_layout.read_csv(board_csv))
            if (board["offset"], board["size"]) != (app["offset"], app["size"]):
                good = False
                lines.append("ERROR: built for another partition table: the application partition is 0x%x bytes at 0x%x there and 0x%x bytes "
                             "at 0x%x in %s, which is the board's" % (app["size"], app["offset"], board["size"], board["offset"], board_csv))
    except (OSError, flash_layout.LayoutError) as error:
        good = False
        lines.append("ERROR: the partition table beside the image cannot be used (%s): the image's size is not checked" % error)
    wanted = library_marker(variant_keys(variant)).decode()
    found = image_markers(data)
    if not found:
        lines.append("libraries: the image names none (sources from before firmware/src/library_set.h); only its folder says `%s`" % variant)
    elif found != [wanted]:
        good = False
        lines.append("ERROR: the image names its libraries as %s; variant %s is \"%s\". It was not compiled against the libraries it is filed under"
                     % (" and ".join('"%s"' % text for text in found), variant, wanted))
    else:
        lines.append("libraries: the image names them as its variant does (\"%s\"; `ready:` will say `libraries %s`)"
                     % (wanted, library_name(variant_keys(variant))))
    return good, lines


def upload_command(esptool, port, image, baud=UPLOAD_BAUD):
    """The one esptool call of `upload`."""
    return [esptool, "--chip", MCU, "--port", port, "--baud", str(baud), "write-flash", "0x%x" % APP_OFFSET, image]


def only_the_application(command):
    """Refuses an esptool command that would write anything but one
    firmware.bin at 0x10000, or erase anything. The boot loader (0x1000),
    the partition table (0x8000), the settings (NVS, 0x9000) and the
    internal store with the pictures and jobs are not this tool's to write:
    a candidate has the same boot loader and table as the ordinary build,
    and firmware.factory.bin at 0 would overwrite the settings."""
    words = [str(word) for word in command]
    verbs = [i for i, word in enumerate(words) if word in ("write-flash", "write_flash")]
    erasing = [word for word in words if word.replace("_", "-") in ("erase-flash", "erase-region", "--erase-all", "-e")]
    rest = words[verbs[0] + 1:] if len(verbs) == 1 else []
    try:
        one_place = len(rest) == 2 and int(rest[0], 0) == APP_OFFSET and os.path.basename(rest[1]) == APP_IMAGE
    except ValueError:
        one_place = False
    if erasing or not one_place:
        raise Refused("this tool writes %s at 0x%x and nothing else; not: %s" % (APP_IMAGE, APP_OFFSET, " ".join(words)))
    return command


def report(layout, source_dir, variant, say=print):
    out_dir = os.path.join(layout.out, source_dir, variant)
    stock_dir = os.path.join(layout.out, source_dir, "stock")
    if not os.path.isfile(os.path.join(out_dir, "firmware.elf")):
        raise Refused("no build in %s" % out_dir)
    keys = select_items(variant.replace("+", ","))
    lines = []
    emit = lines.append
    ok = True
    emit("variant %s (%s)" % (variant, read_record(out_dir)[0] or "source not recorded"))
    emit("")
    emit("Settings (generated sdkconfig of the library rebuild; sdkconfig.h the firmware was compiled with)")
    built = parse_sdkconfig(open(os.path.join(out_dir, "sdkconfig")).read())
    header = parse_sdkconfig_h(open(os.path.join(out_dir, "sdkconfig.h")).read())
    header_rows = {(row[0], row[1]): row for row in check_settings(header, keys, header=True)}
    for key, option, wanted, found, good in check_settings(built, keys):
        h = header_rows[(key, option)]
        ok = ok and good and h[4]
        emit("  %-12s %-44s %-9s sdkconfig %-9s sdkconfig.h %-9s %s" % (
            key if key in keys else "(" + key + ")", option, "wanted " + str(wanted or "unset"), found or "unset", h[3] or "unset",
            "ok" if good and h[4] else "MISMATCH"))
    emit("  (an item in brackets was not chosen: its options must have the framework's values)")
    # What else differs. Against the framework's own configuration that is a
    # long list, most of it the rebuild's doing and not the items': the same
    # list of the variant without items is the measure of that.
    expected = set()
    for item in ITEMS:
        expected |= set(item["expect"])
    show = lambda value: "unset" if value is None else value  # noqa: E731
    built_offered = parse_sdkconfig(open(os.path.join(out_dir, "sdkconfig")).read(), offered=True)
    references = [("the framework's sdkconfig", "framework", os.path.join(layout.libs(layout.source_core), MCU, "sdkconfig"))]
    if variant != "none":
        references.append(("the rebuild without items (variant none)", "none", os.path.join(layout.out, source_dir, "none", "sdkconfig")))
    for name, tag, path in references:
        if not os.path.isfile(path):
            continue
        reference = parse_sdkconfig(open(path).read(), offered=True)
        changed, gone = config_differences(reference, built_offered)
        changed = [row for row in changed if row[0] not in expected]
        emit("")
        emit("Other options, against %s: %d with another value, %d no longer in the configuration" % (name, len(changed), len(gone)))
        for option, before, after in changed:
            emit("  %-52s %s -> %s" % (option, show(before) if option in reference else "absent", show(after)))
        if gone:
            listing = "options-gone-%s.txt" % tag
            with open(os.path.join(out_dir, listing), "w") as f:
                f.write("\n".join(gone) + "\n")
            emit("  (the %d that are gone belong to components the rebuild does not contain, or depend on an option that is"
                 " now off; listed in %s)" % (len(gone), listing))
    if os.path.isfile(os.path.join(stock_dir, "firmware.elf")):
        a, b = image_figures(layout, stock_dir), image_figures(layout, out_dir)
        emit("")
        emit("Sizes in bytes: stock (%s) | %s | difference" % (BASE_ENV, variant))
        for name in a:
            if name.startswith(("start of", "end of")):
                emit("  %-46s 0x%08x   0x%08x   %+d" % (name, a[name], b[name], b[name] - a[name]))
            else:
                emit("  %-46s %10d   %10d   %+d" % (name, a[name], b[name], b[name] - a[name]))
        sa, sb = symbol_sizes(layout, os.path.join(stock_dir, "firmware.elf")), symbol_sizes(layout, os.path.join(out_dir, "firmware.elf"))
        emit("")
        emit("Symbols (bytes, or absent): stock | %s" % variant)
        for name in ("sockets", "esp_bt_mem_release", "btdm_controller_status"):
            emit("  %-46s %10s   %10s" % (name, sa[name][0] if name in sa else "absent", sb[name][0] if name in sb else "absent"))
        ta, tb = structure_sizes(layout, os.path.join(stock_dir, "firmware.elf")), structure_sizes(layout, os.path.join(out_dir, "firmware.elf"))
        if ta and tb:
            emit("")
            emit("Structures (bytes, from the debug information): stock | %s" % variant)
            for expression, meaning in STRUCTURES:
                emit("  %-46s %10d   %10d   %s" % (expression, ta[expression], tb[expression], meaning))
        for name in ("bootloader.bin", "partitions.bin"):
            pa, pb = os.path.join(stock_dir, name), os.path.join(out_dir, name)
            if os.path.isfile(pa) and os.path.isfile(pb):
                same = open(pa, "rb").read() == open(pb, "rb").read()
                emit("  %-46s %s" % (name, "identical to stock's" if same else "DIFFERS from stock's (%d | %d bytes)" % (os.path.getsize(pa), os.path.getsize(pb))))
    else:
        emit("")
        emit("No stock build to compare with (python3 firmware/sdk_build.py stock).")
    emit("")
    fits, image_lines = check_image(out_dir, variant)
    for line in image_lines:
        emit(line)
    ok = ok and fits
    emit("settings: %s" % ("every one as wanted" if ok else "MISMATCH"))
    text = "\n".join(lines) + "\n"
    with open(os.path.join(out_dir, "report.txt"), "w") as f:
        f.write(text)
    say(text.rstrip("\n"))
    return ok


# --------------------------------------------------------------------------
# Commands
# --------------------------------------------------------------------------

def cmd_items(args, layout):
    for item in ITEMS:
        print("%-12s %s" % (item["key"], item["title"]))
        for line in item["set"]:
            print("             %s" % line)
    return 0


def cmd_stock(args, layout):
    check_isolation(layout)
    pio = os.path.join(layout.source_core, "penv", "bin", "pio")
    if not os.path.isfile(pio):
        print("BLOCKED: PlatformIO was not found (%s)" % pio)
        return 3
    label, revision, source_dir = resolve_source(layout.root, args.source)
    before = shared_state(layout)
    ini = root_ini(layout, revision)
    sync_project(layout, layout.stock_project, revision, ini, reset=args.rebuild)
    digest = sources_digest(layout.stock_project, ini)
    seed_libdeps(layout, layout.stock_project, BASE_ENV)
    out_dir = os.path.join(layout.out, source_dir, "stock")
    clear_outputs(out_dir)
    code = run_pio(pio, layout.stock_project, BASE_ENV, scrubbed_env(layout.source_core), os.path.join(out_dir, BUILD_LOG))
    if code != 0:
        return build_failed(out_dir, "the build failed (its log: %s)" % keep_failed_log(out_dir))
    missing = collect(os.path.join(layout.stock_project, "build", "pio", BASE_ENV), out_dir)
    write_record(out_dir, "%s, env %s, the installed framework libraries" % (label, BASE_ENV), digest)
    if missing:
        return build_failed(out_dir, "missing after the build: %s" % ", ".join(missing))
    good, lines = check_image(out_dir, STOCK)
    print("\n".join(lines))
    untouched = check_untouched(layout, before)
    if not (good and untouched):
        return build_failed(out_dir, "the image does not pass its checks" if not good
                            else "the build changed the repository or the shared packages (above)")
    print("sdk_build: stock image: %s" % os.path.join(out_dir, "firmware.bin"))
    return 0


def cmd_build(args, layout):
    check_isolation(layout)
    if args.items == ACCEPTED:
        accepted = read_accepted()
        if accepted == STOCK:
            raise Refused("the device's firmware is to have the shipped libraries (%s): that image is built with `stock`, or by `pio run`"
                          % os.path.relpath(ACCEPTED_FILE, layout.root))
        keys = variant_keys(accepted)
    else:
        keys = select_items(args.items)
    variant = variant_name(keys)
    label, revision, source_dir = resolve_source(layout.root, args.source)
    before = shared_state(layout)
    prepare_core(layout)
    pio = os.path.join(layout.core, "penv", "bin", "pio")
    # The libraries in the private directory belong to one set of items. For
    # another set (or on request) start from the installed packages and an
    # empty project: an sdkconfig left by another variant would win over the
    # new settings.
    stamp_path = os.path.join(layout.core, ".sot-sdk-variant")
    current = None
    if os.path.isfile(stamp_path):
        with open(stamp_path) as f:
            current = f.read().strip()
    fresh = args.rebuild or current != variant or not os.path.isdir(layout.project)
    if fresh:
        if os.path.isfile(stamp_path):
            os.remove(stamp_path)
        if not stock_libraries(layout.libs()):
            restore_arduino_packages(layout)
    ini = root_ini(layout, revision)
    sync_project(layout, layout.project, revision, shadow_ini(ini, keys), reset=fresh)
    digest = sources_digest(layout.project, ini)     # before the build adds its own files to the copy
    seed_libdeps(layout, layout.project, ENV)
    out_dir = os.path.join(layout.out, source_dir, variant)
    print("sdk_build: variant %s from %s; libraries %s" % (variant, label, "compiled now" if fresh else "kept from the last build"))
    clear_outputs(out_dir)
    code = run_pio(pio, layout.project, ENV, scrubbed_env(layout.core, layout.cache, define=definitions(keys)),
                   os.path.join(out_dir, BUILD_LOG), verbose=args.verbose)
    untouched = check_untouched(layout, before)
    if code != 0:
        return build_failed(out_dir, "the build failed (its log: %s)" % keep_failed_log(out_dir))
    with open(stamp_path, "w") as f:
        f.write(variant + "\n")
    missing = collect(os.path.join(layout.project, "build", "pio", ENV), out_dir, extra=(
        (os.path.join(layout.libs(), "sdkconfig"), "sdkconfig"),
        (os.path.join(memory_type_dir(layout.libs()), "include", "sdkconfig.h"), "sdkconfig.h"),
        (os.path.join(layout.project, "sdkconfig.defaults"), "sdkconfig.defaults")))
    write_record(out_dir, "%s, env %s, items: %s" % (label, ENV, ", ".join(keys) or "none (the rebuild alone)"), digest)
    if missing:
        return build_failed(out_dir, "missing after the build: %s" % ", ".join(missing))
    good = report(layout, source_dir, variant)
    if not (good and untouched):
        return build_failed(out_dir, "the settings or the image do not pass their checks (the report above)" if not good
                            else "the build changed the repository or the shared packages (above)")
    print("sdk_build: image to flash: %s" % os.path.join(out_dir, "firmware.bin"))
    return 0


def cmd_report(args, layout):
    source_dir = resolve_source(layout.root, args.source)[2]
    return 0 if report(layout, source_dir, variant_name(select_items(args.variant.replace("+", ",")))) else 1


def cmd_upload(args, layout, call=subprocess.call, say=print):
    """Writes one built image's application to the board. `call` runs a
    command and returns its exit code (the tests give their own)."""
    source_dir = resolve_source(layout.root, args.source)[2]
    accepted = read_accepted()
    variant = accepted if args.variant == ACCEPTED else args.variant
    keys = variant_keys(variant)
    if variant != STOCK:
        variant = variant_name(keys)
    out_dir = os.path.join(layout.out, source_dir, variant)
    image = os.path.join(out_dir, APP_IMAGE)
    if not os.path.isfile(image):
        raise Refused("no image %s: build it first (python3 firmware/sdk_build.py %s --source %s)" % (
            image, "stock" if variant == STOCK else "build --items " + ",".join(keys or ["none"]), args.source))
    built_from, digest = read_record(out_dir)
    say("built from: %s" % (built_from or "not recorded beside the image"))
    if args.source == "worktree":
        # One folder for every state of the working tree: the image is the
        # tree's only if the sources have not changed since it was built.
        again = "build it again (python3 firmware/sdk_build.py %s --source worktree)" % (
            "stock" if variant == STOCK else "build --items " + ",".join(keys or ["none"]))
        if digest is None:
            raise Refused("the image in %s does not say which state of the working tree it was built from: %s" % (out_dir, again))
        with open(os.path.join(layout.root, "platformio.ini")) as f:
            now = sources_digest(layout.root, f.read())
        if now != digest:
            raise Refused("the working tree's sources have changed since the image in %s was built; it is not the firmware "
                          "of the tree as it is: %s" % (out_dir, again))
        say("sources: the working tree is as it was when the image was built")
    good, lines = check_image(out_dir, variant, board_csv=os.path.join(layout.root, "firmware", "partitions.csv"))
    say("\n".join(lines))
    if not good:
        raise Refused("the image does not pass its checks; nothing was written")
    if library_name(keys) != accepted:
        say("NOTE: the device's firmware is to have the libraries `%s` (%s); this image has `%s`. Flash it for a measurement only:\n"
            "      `devtool.py boot` warns on this board until the accepted image is back (this command without --variant)."
            % (accepted, os.path.relpath(ACCEPTED_FILE, layout.root), library_name(keys)))
    import devtool   # beside this file; the port is the one its `busy` asks
    bin_dir = os.path.join(layout.source_core, "penv", "bin")
    command = only_the_application(upload_command(os.path.join(bin_dir, "esptool"), devtool.PORT, image))
    if args.dry_run:
        say("sdk_build: --dry-run, the board is not asked and nothing is written. It would run:\n  %s" % " ".join(command))
        return 0
    if not os.path.isfile(command[0]):
        say("BLOCKED: esptool was not found (%s)" % command[0])
        return 3
    state = call([os.path.join(bin_dir, "python"), os.path.join(layout.root, "firmware", "devtool.py"), "busy"])
    if state == 1:
        raise Refused("the board is in use. Flashing restarts it and would end what it is doing for good; nothing was written")
    if state == 2 and not args.no_answer:
        raise Refused("the board does not answer: it counts as in use, and nothing was written. If it is known not to run "
                      "(a firmware that does not start), add --no-answer")
    if state not in (0, 2):
        raise Refused("`devtool.py busy` ended with %s: the board's state is not known, and nothing was written" % state)
    code = call(only_the_application(command))
    if code != 0:
        say("FAIL: esptool ended with %s; the board may hold part of the image: write it again" % code)
        return 1
    say("sdk_build: written at 0x%x: %s (%d bytes). The board has restarted.\n"
        "Now run: %s firmware/devtool.py boot\n"
        "its `ready:` line must end with `libraries %s`." % (APP_OFFSET, image, os.path.getsize(image),
                                                           os.path.join(bin_dir, "python"), library_name(keys)))
    return 0


def cmd_check(args, layout):
    check_isolation(layout)
    return 0 if check_untouched(layout) else 1


def main(argv=None):
    parser = argparse.ArgumentParser(description="Candidate firmware build with a project sdkconfig, isolated (ADR-000225).")
    sub = parser.add_subparsers(dest="command", required=True)
    sub.add_parser("items", help="list the items").set_defaults(run=cmd_items)
    for name, run, text in (("stock", cmd_stock, "build env %s of the same sources with the installed libraries" % BASE_ENV),
                            ("build", cmd_build, "build env %s with the chosen items" % ENV)):
        p = sub.add_parser(name, help=text)
        p.add_argument("--source", default="HEAD", help="a commit (default HEAD) or 'worktree'")
        p.add_argument("--rebuild", action="store_true", help="start again from an empty shadow project")
        if name == "build":
            p.add_argument("--items", default="all", help="all, none, keys separated by commas (see: items), or accepted: "
                                                          "the set named in firmware/device_libraries.txt")
            p.add_argument("--verbose", action="store_true", help="every compiler command in the build log")
        p.set_defaults(run=run)
    p = sub.add_parser("report", help="settings and sizes of a built variant")
    p.add_argument("--source", default="HEAD", help="the sources it was built from: a commit (default HEAD) or 'worktree'")
    p.add_argument("--variant", default="all")
    p.set_defaults(run=cmd_report)
    sub.add_parser("check", help="the repository and the shared packages are untouched").set_defaults(run=cmd_check)
    p = sub.add_parser("upload", help="write a built image's application to the board at 0x%x, and nothing else" % APP_OFFSET)
    p.add_argument("--source", default="HEAD", help="the sources it was built from: a commit (default HEAD) or 'worktree'")
    p.add_argument("--variant", default=ACCEPTED, help="stock, all, none or keys joined by +; default: the set named in "
                                                       "firmware/device_libraries.txt")
    p.add_argument("--no-answer", action="store_true", help="write also to a board that does not answer `devtool.py busy` "
                                                            "(never to one that says it is in use)")
    p.add_argument("--dry-run", action="store_true", help="check the image and print the command; the board is not touched")
    p.set_defaults(run=cmd_upload)
    args = parser.parse_args(argv)
    try:
        return args.run(args, Layout())
    except Refused as refusal:
        print("REFUSED: %s" % refusal)
        return 2
    except subprocess.CalledProcessError as error:
        print("FAIL: %s: %s" % (" ".join(map(str, error.cmd)), (error.stderr or "").strip()))
        return 1


if __name__ == "__main__":
    sys.exit(main())
