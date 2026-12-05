"""Tests of firmware/flash_layout.py: the partition table, the application size
check and the LittleFS move (ADR-000214).

Run: python3 -m unittest discover -s firmware/tests -v
(firmware/build_check.py runs them before it builds the firmware.)

The migration test needs mklittlefs (the tool that also packs and unpacks the
device's store); it is skipped, and says so, when none is installed.
"""
import json
import os
import shutil
import subprocess
import sys
import tempfile
import unittest
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, os.path.join(ROOT, "firmware"))

import flash_layout as fl  # noqa: E402

OLD_TABLE = """# the table before ADR-000214
nvs,      data, nvs,      0x9000,   0x5000
phy_init, data, phy,      0xe000,   0x1000
factory,  app,  factory,  0x10000,  0x200000
littlefs, data, littlefs, 0x210000, 0x1F0000
"""


def sealed(payload):
    return b"SOT1 %08x %d\n" % (zlib.crc32(payload), len(payload)) + payload


class PartitionTable(unittest.TestCase):
    def setUp(self):
        self.parts = fl.read_csv()

    def test_the_application_partition_has_the_room_adr_000214_decided(self):
        app = fl.app_partition(self.parts)
        self.assertEqual(app["name"], "factory")
        self.assertEqual(app["offset"], 0x10000)
        self.assertGreaterEqual(app["size"], 0x280000)

    def test_littlefs_takes_the_rest_of_the_4_mb_flash_and_keeps_room_for_scratch(self):
        app, lfs = fl.app_partition(self.parts), fl.littlefs_partition(self.parts)
        self.assertEqual(lfs["offset"], app["offset"] + app["size"], "LittleFS follows the application")
        self.assertEqual(lfs["offset"] + lfs["size"], 0x400000, "LittleFS ends at the end of the 4 MB flash")
        # The densest conversion measured 160,670 bytes of scratch (ADR-000214);
        # the store must also hold settings, profiles and some pictures.
        self.assertGreaterEqual(lfs["size"], 1024 * 1024)

    def test_the_table_is_aligned_and_has_no_overlap(self):
        self.assertEqual(fl.check_layout(self.parts), [])
        bad = fl.parse_csv("factory, app, factory, 0x10000, 0x200000\nlittlefs, data, littlefs, 0x200000, 0x210000\n")
        self.assertTrue(any("overlaps" in p for p in fl.check_layout(bad)))
        self.assertTrue(any("beyond" in p for p in fl.check_layout(bad)))

    def test_the_binary_table_round_trips(self):
        blob = fl.build_binary(self.parts)
        self.assertEqual(len(blob), fl.TABLE_MAX)
        self.assertEqual(fl.parse_binary(blob), self.parts)
        with self.assertRaises(fl.LayoutError):
            fl.parse_binary(b"\x00" * 64)

    def test_number_forms_of_the_csv(self):
        self.assertEqual(fl.parse_number("0x1F0000"), 0x1F0000)
        self.assertEqual(fl.parse_number("1M"), 1024 * 1024)
        self.assertEqual(fl.parse_number("20K"), 20 * 1024)
        self.assertEqual(fl.parse_number("4096"), 4096)


class SizeCheck(unittest.TestCase):
    def test_an_image_that_fits_reports_the_usage_and_what_is_left(self):
        parts = fl.parse_csv(OLD_TABLE)
        ok, msg = fl.check_image(2059376, parts)
        self.assertTrue(ok)
        self.assertIn("37776 bytes left", msg)
        self.assertIn("98.2 %", msg)

    def test_an_image_larger_than_the_partition_fails_with_the_excess(self):
        ok, msg = fl.check_image(0x200000 + 1, fl.parse_csv(OLD_TABLE))
        self.assertFalse(ok)
        self.assertIn("1 bytes more than", msg)
        self.assertTrue(msg.startswith("ERROR"))

    def test_exactly_full_fits(self):
        self.assertTrue(fl.check_image(0x200000, fl.parse_csv(OLD_TABLE))[0])

    def test_without_a_factory_partition_the_smallest_ota_slot_counts(self):
        parts = fl.parse_csv("ota_0, app, ota_0, 0x10000, 0x180000\nota_1, app, ota_1, 0x190000, 0x100000\n")
        self.assertEqual(fl.app_partition(parts)["name"], "ota_1")

    def test_the_command_line_exit_codes(self):
        with tempfile.TemporaryDirectory(dir=os.path.join(ROOT, "tmp") if os.path.isdir(os.path.join(ROOT, "tmp")) else None) as d:
            img = os.path.join(d, "firmware.bin")
            with open(img, "wb") as f:
                f.truncate(0x280001)
            self.assertEqual(fl.main(["size", img]), 1)
            with open(img, "wb") as f:
                f.truncate(1000)
            self.assertEqual(fl.main(["size", img]), 0)


class SettingsFallback(unittest.TestCase):
    SETTINGS = {"version": 1, "system": {"first_run_done": True, "kiosk": True},
                "machine": {"name": "V3 hardware (A4988 via MCP23017)", "driver": "mcp23017", "draw_width": 559,
                            "draw_height": 388, "margin": 20, "travel_min_x": 0, "travel_max_x": 559, "travel_min_y": 0,
                            "travel_max_y": 388, "invert_x": True, "invert_y": False, "steps_per_unit_x": 4,
                            "steps_per_unit_y": 4, "swap_xy": True, "calibrated": True},
                "display": {"brightness": 80, "timeout_seconds": 120, "theme": 0, "touch_calibrated": True,
                            "touch_x_min": 210, "touch_x_max": 3870, "touch_y_min": 240, "touch_y_max": 3800,
                            "touch_swap_xy": False, "touch_invert_x": True, "touch_invert_y": False},
                "network": {"ap_enabled": False, "ssid": "Sketch-O-Tron"}}

    def test_each_category_is_one_console_command_under_the_line_limit(self):
        cmds = fl.settings_commands(sealed(json.dumps(self.SETTINGS, indent=2).encode()))
        self.assertEqual(len(cmds), 4)   # every category but "version"
        back = {}
        for c in cmds:
            self.assertTrue(c.startswith("python3 firmware/devtool.py api PUT /settings '"))
            body = c.split("'", 1)[1].rsplit("'", 1)[0]
            self.assertLess(len("api PUT /settings " + body), fl.CONSOLE_LINE_MAX)
            back.update(json.loads(body))
        self.assertEqual(back["display"]["touch_x_min"], 210, "the touch calibration is restored")
        self.assertEqual(back["machine"], self.SETTINGS["machine"])

    def test_a_damaged_settings_file_is_refused(self):
        blob = bytearray(sealed(json.dumps(self.SETTINGS).encode()))
        blob[-3] ^= 1
        with self.assertRaises(fl.LayoutError):
            fl.settings_commands(bytes(blob))


@unittest.skipUnless(fl.find_mklittlefs(), "SKIPPED: mklittlefs not installed; the LittleFS move was not tested")
class Migration(unittest.TestCase):
    """A full-flash image under the old table, with a LittleFS made by mklittlefs
    like the device's (4 KB blocks), moved to the current table."""

    def setUp(self):
        base = os.path.join(ROOT, "tmp") if os.path.isdir(os.path.join(ROOT, "tmp")) else None
        self.dir = tempfile.mkdtemp(prefix="test-flash-layout-", dir=base)
        self.tool = fl.find_mklittlefs()
        self.files = {
            "cfg/settings": sealed(json.dumps(SettingsFallback.SETTINGS, indent=2).encode()),
            "cfg/ids": sealed(b'{"art":5,"job":17}'),
            "cfg/seeded": b"1",
            "art/art-0001.gray": bytes(range(256)) * 72,
            "art/art-0001.thumb": b"\x80" * 3084,
            "art/art-0001.meta": sealed(b'{"id":"art-0001","name":"Sphere"}'),
            "jobs/job-0003.sotj": b"SOTJ" + b"\x01" * 9000,
        }
        src = os.path.join(self.dir, "src")
        for name, data in list(self.files.items()) + [("tmp/path.scratch", b"\0" * 5000)]:
            os.makedirs(os.path.dirname(os.path.join(src, name)), exist_ok=True)
            with open(os.path.join(src, name), "wb") as f:
                f.write(data)
        old = fl.parse_csv(OLD_TABLE)
        lfs = fl.littlefs_partition(old)
        img = os.path.join(self.dir, "old-lfs.bin")
        fl.run_mklittlefs(self.tool, ["-c", src, "-b", "4096", "-p", "256", "-s", str(lfs["size"]), img])
        flash = bytearray(b"\xff" * 0x400000)
        flash[fl.TABLE_OFFSET:fl.TABLE_OFFSET + fl.TABLE_MAX] = fl.build_binary(old)
        with open(img, "rb") as f:
            data = f.read()
        flash[lfs["offset"]:lfs["offset"] + len(data)] = data
        self.backup = os.path.join(self.dir, "backup-4MB.bin")
        with open(self.backup, "wb") as f:
            f.write(flash)

    def tearDown(self):
        shutil.rmtree(self.dir, ignore_errors=True)

    def test_every_file_but_the_scratch_files_moves_to_the_new_partition_unchanged(self):
        out = os.path.join(self.dir, "new-lfs.bin")
        lines = []
        result = fl.migrate(self.backup, out, self.tool, log=lines.append)
        new = fl.littlefs_partition(fl.read_csv())
        self.assertEqual(os.path.getsize(out), new["size"])
        self.assertEqual(result["old"]["offset"], 0x210000)
        self.assertEqual(result["files"], self.files)
        self.assertEqual(result["dropped"], ["path.scratch"])
        # Read back independently of migrate()'s own check.
        back = os.path.join(self.dir, "back")
        fl.run_mklittlefs(self.tool, ["-u", back, "-b", "4096", "-p", "256", "-s", str(new["size"]), out])
        self.assertEqual(fl.tree_files(back), self.files)
        text = "\n".join(lines)
        self.assertIn("write-flash 0x%x %s" % (new["offset"], out), text)
        self.assertIn("api PUT /settings '{\"display\"", text, "the fallback restores the touch calibration")

    def test_the_command_line_writes_the_image(self):
        out = os.path.join(self.dir, "cli.bin")
        res = subprocess.run([sys.executable, os.path.join(ROOT, "firmware", "flash_layout.py"), "migrate", self.backup, out,
                              "--mklittlefs", self.tool], capture_output=True, text=True)
        self.assertEqual(res.returncode, 0, res.stdout + res.stderr)
        self.assertIn("read back identical", res.stdout)

    def test_a_backup_without_a_partition_table_is_refused(self):
        blank = os.path.join(self.dir, "blank.bin")
        with open(blank, "wb") as f:
            f.write(b"\xff" * 0x400000)
        with self.assertRaises(fl.LayoutError):
            fl.migrate(blank, os.path.join(self.dir, "x.bin"), self.tool, log=lambda s: None)

    def test_a_truncated_backup_is_refused(self):
        short = os.path.join(self.dir, "short.bin")
        with open(self.backup, "rb") as f, open(short, "wb") as g:
            g.write(f.read(0x300000))
        with self.assertRaises(fl.LayoutError):
            fl.migrate(short, os.path.join(self.dir, "x.bin"), self.tool, log=lambda s: None)


if __name__ == "__main__":
    unittest.main()
