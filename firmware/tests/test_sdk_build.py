"""Tests of firmware/sdk_build.py: the candidate build with a project sdkconfig
stays apart from the repository and from the shared PlatformIO directory
(ADR-000225).

Run: python3 -m unittest discover -s firmware/tests -v
(firmware/build_check.py runs them before it builds the firmware.)

Nothing here runs PlatformIO or needs the network: the library rebuild itself
is run by hand (docs/BUILD_AND_TEST.md, "Candidate build with a project
sdkconfig").
"""
import argparse
import configparser
import contextlib
import io
import os
import re
import shutil
import subprocess
import sys
import tempfile
import unittest
from unittest import mock

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, os.path.join(ROOT, "firmware"))

import flash_layout  # noqa: E402
import sdk_build as sb  # noqa: E402


def write(path, text=""):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w") as f:
        f.write(text)


def run(*args, cwd):
    subprocess.run(args, cwd=cwd, check=True, capture_output=True)


def read(path, mode="r"):
    with open(path, mode) as f:
        return f.read()


class Items(unittest.TestCase):
    def test_selection(self):
        self.assertEqual(sb.select_items("all"), sb.KEYS)
        self.assertEqual(sb.select_items(None), sb.KEYS)
        self.assertEqual(sb.select_items("none"), [])
        # the order is the table's, whatever was typed
        self.assertEqual(sb.select_items("sockets, bt"), ["bt", "sockets"])
        with self.assertRaises(sb.Refused):
            sb.select_items("bt,bluetooth")
        with self.assertRaises(sb.Refused):
            sb.select_items(",")

    def test_variant_names(self):
        self.assertEqual(sb.variant_name(sb.KEYS), "all")
        self.assertEqual(sb.variant_name([]), "none")
        self.assertEqual(sb.variant_name(["bt", "sockets"]), "bt+sockets")
        self.assertEqual(sb.select_items("bt+sockets".replace("+", ",")), ["bt", "sockets"])

    def test_every_item_changes_what_the_framework_ships(self):
        for item in sb.ITEMS:
            self.assertEqual(set(item["expect"]), set(item["stock"]), item["key"])
            for option in item["expect"]:
                self.assertNotEqual(item["expect"][option], item["stock"][option], option)

    def test_no_items_still_starts_the_rebuild(self):
        # custom_sdkconfig must not be empty: one option at the value it has
        self.assertEqual(sb.sdkconfig_lines([]), [sb.NO_OP])
        self.assertEqual(sb.check_settings(sb.parse_sdkconfig(sb.NO_OP), ["fat-sector"])[0][4], False)

    def test_windows_hold_two_segments(self):
        # lwIP refuses a window or a send buffer below two segments (MSS 1436)
        lines = dict(line.split("=") for line in sb.sdkconfig_lines(["lwip-windows"]))
        for value in lines.values():
            self.assertGreaterEqual(int(value), 2 * 1436)


class ShadowIni(unittest.TestCase):
    def setUp(self):
        with open(os.path.join(ROOT, "platformio.ini")) as f:
            self.root_ini = f.read()

    def test_the_repository_has_no_environment_that_rebuilds_the_libraries(self):
        # `pio run` in the repository's root must never start the rebuild: it
        # would replace the shared framework package and delete CMakeLists.txt.
        self.assertNotIn("custom_sdkconfig", self.root_ini)
        self.assertNotIn("[env:%s]" % sb.ENV, self.root_ini)
        self.assertTrue(os.path.isfile(os.path.join(ROOT, "CMakeLists.txt")))

    def test_the_section_reaches_platformio_whole(self):
        text = sb.shadow_ini(self.root_ini, sb.KEYS)
        self.assertTrue(text.startswith(self.root_ini.rstrip("\n")))
        # PlatformIO reads the file with these comment rules
        parser = configparser.ConfigParser(inline_comment_prefixes=("#", ";"))
        parser.read_string(text)
        section = parser["env:" + sb.ENV]
        self.assertEqual(section["extends"], "env:" + sb.BASE_ENV)
        lines = [line.strip().strip("'") for line in section["custom_sdkconfig"].splitlines() if line.strip()]
        self.assertEqual(lines, sb.sdkconfig_lines(sb.KEYS))
        self.assertIn("# CONFIG_BT_ENABLED is not set", lines)
        # the SD library's 512-byte branch, in the firmware's pass and in the library pass
        flags = [line.strip() for line in section["build_flags"].splitlines() if line.strip()]
        self.assertEqual(flags, ["${env:%s.build_flags}" % sb.BASE_ENV, "-D _MAX_SS=512"])
        self.assertEqual(sb.scrubbed_env("/c", define=sb.definitions(sb.KEYS), environ={})["EXTRA_CPPFLAGS"], "-D_MAX_SS=512")

    def test_without_the_sector_item_the_flags_are_the_base_environments(self):
        self.assertNotIn("build_flags", sb.env_section(["bt", "fat-cache"]))
        self.assertEqual(sb.definitions(["bt", "fat-cache"]), [])
        inherited = sb.scrubbed_env("/c", environ={"EXTRA_CPPFLAGS": "-DX", "EXTRA_CFLAGS": "-O0", "EXTRA_CXXFLAGS": "-O0"})
        for name in ("EXTRA_CPPFLAGS", "EXTRA_CFLAGS", "EXTRA_CXXFLAGS"):
            self.assertNotIn(name, inherited)

    def test_refuses_an_ini_that_already_rebuilds(self):
        with self.assertRaises(sb.Refused):
            sb.shadow_ini(self.root_ini + "\n[env:x]\ncustom_sdkconfig = CONFIG_X=y\n", sb.KEYS)
        with self.assertRaises(sb.Refused):
            sb.shadow_ini("[env:cyd]\n", sb.KEYS)


class Settings(unittest.TestCase):
    BUILT = """
CONFIG_WL_SECTOR_SIZE_512=y
# CONFIG_WL_SECTOR_SIZE_4096 is not set
CONFIG_WL_SECTOR_SIZE=512
CONFIG_FATFS_PER_FILE_CACHE=y
CONFIG_BT_ENABLED=y
CONFIG_BT_BLUEDROID_ENABLED=y
CONFIG_BT_CONTROLLER_ENABLED=y
CONFIG_LWIP_TCP_SND_BUF_DEFAULT=5744
CONFIG_LWIP_TCP_WND_DEFAULT=5760
CONFIG_LWIP_MAX_SOCKETS=16
CONFIG_ESP_TIMER_TASK_STACK_SIZE=8192
CONFIG_ESP_SYSTEM_EVENT_TASK_STACK_SIZE=2048
CONFIG_NAME="a=b"
"""

    def test_parse(self):
        values = sb.parse_sdkconfig("CONFIG_A=y\nCONFIG_B=3\n# CONFIG_A is not set\n# a comment\nCONFIG_S=\"x=y\"\n")
        self.assertEqual(values, {"CONFIG_B": "3", "CONFIG_S": '"x=y"'})
        self.assertEqual(sb.parse_sdkconfig_h("#define CONFIG_A 1\n#define CONFIG_N 512\n// x\n"), {"CONFIG_A": "1", "CONFIG_N": "512"})

    def test_chosen_items_are_wanted_and_the_others_must_be_stock(self):
        rows = sb.check_settings(sb.parse_sdkconfig(self.BUILT), ["fat-sector"])
        self.assertTrue(all(row[4] for row in rows), [row for row in rows if not row[4]])
        # the same configuration is wrong for another choice
        bad = [row[1] for row in sb.check_settings(sb.parse_sdkconfig(self.BUILT), ["bt"]) if not row[4]]
        self.assertIn("CONFIG_BT_ENABLED", bad)
        self.assertIn("CONFIG_WL_SECTOR_SIZE", bad)

    def test_the_header_writes_y_as_1(self):
        header = sb.parse_sdkconfig_h("#define CONFIG_WL_SECTOR_SIZE_512 1\n#define CONFIG_WL_SECTOR_SIZE 512\n")
        rows = [row for row in sb.check_settings(header, ["fat-sector"], header=True) if row[0] == "fat-sector"]
        self.assertTrue(all(row[4] for row in rows), rows)

    def test_differences_tell_switched_off_from_gone(self):
        old = sb.parse_sdkconfig("CONFIG_A=1\nCONFIG_B=2\nCONFIG_C=y\nCONFIG_E=y\n# CONFIG_F is not set\n# CONFIG_G is not set\n", offered=True)
        new = sb.parse_sdkconfig("CONFIG_A=1\nCONFIG_B=3\n# CONFIG_C is not set\nCONFIG_D=y\nCONFIG_F=y\n", offered=True)
        changed, gone = sb.config_differences(old, new)
        # C is still offered and now off; E is not in the configuration any more; G was off and is gone: nothing to say
        self.assertEqual(changed, [("CONFIG_B", "2", "3"), ("CONFIG_C", "y", None), ("CONFIG_D", None, "y"), ("CONFIG_F", None, "y")])
        self.assertEqual(gone, ["CONFIG_E"])


class Isolation(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.base = os.path.realpath(self.tmp.name)
        # a repository with the firmware's directories, a desktop CMakeLists.txt and build/ ignored
        self.repo = os.path.join(self.base, "repo")
        write(os.path.join(self.repo, "CMakeLists.txt"), "project(desktop)\n")
        write(os.path.join(self.repo, "platformio.ini"), "[env:cyd-i2c100]\nboard = esp32dev\n")
        write(os.path.join(self.repo, ".gitignore"), "/build/\n")
        for name in sb.SOURCES:
            write(os.path.join(self.repo, name, "file.txt"), "committed\n")
        run("git", "init", "-q", cwd=self.repo)
        run("git", "add", "-A", cwd=self.repo)
        run("git", "-c", "user.name=t", "-c", "user.email=t@example.invalid", "commit", "-q", "-m", "one", cwd=self.repo)
        self.shared = os.path.join(self.base, "home", ".platformio")
        write(os.path.join(self.shared, "packages", "framework-arduinoespressif32-libs", "esp32", "lib", "libx.a"), "x")
        write(os.path.join(self.shared, "packages", "framework-arduinoespressif32", "package.json"), "{}")
        self.layout = sb.Layout(root=self.repo, sdk_dir=os.path.join(self.repo, "build", "sdk"), source_core=self.shared)

    def test_the_default_layout_is_accepted(self):
        sb.check_isolation(self.layout)
        self.assertIn(".platformio", self.layout.core)      # the builder deletes packages only below such a path
        self.assertIn(os.sep + "build" + os.sep, self.layout.project)

    def test_refuses_the_shared_directory_as_the_private_one(self):
        with self.assertRaises(sb.Refused):
            sb.check_isolation(sb.Layout(root=self.repo, sdk_dir=os.path.join(self.base, "home"), source_core=self.shared))
        with self.assertRaises(sb.Refused):
            sb.check_isolation(sb.Layout(root=self.repo, sdk_dir=os.path.join(self.repo, "build", "sdk"),
                                         source_core=os.path.join(self.repo, "build", "sdk", ".platformio")))

    def test_refuses_a_build_directory_git_would_commit(self):
        with self.assertRaises(sb.Refused):
            sb.check_isolation(sb.Layout(root=self.repo, sdk_dir=os.path.join(self.repo, "sdk"), source_core=self.shared))
        with self.assertRaises(sb.Refused):
            sb.check_isolation(sb.Layout(root=self.repo, sdk_dir=self.base, source_core=self.shared))

    def test_the_environment_names_one_core_directory_only(self):
        env = sb.scrubbed_env("/private/.platformio", "/private/cache", environ={
            "PATH": "/bin", "PLATFORMIO_CORE_DIR": "/shared", "PLATFORMIO_BUILD_DIR": "/elsewhere",
            "PLATFORMIO_PACKAGES_DIR": "/shared/packages", "IDF_PATH": "/idf", "IDF_TOOLS_PATH": "/tools", "PYTHONPATH": "/x"})
        self.assertEqual(env["PLATFORMIO_CORE_DIR"], "/private/.platformio")
        self.assertEqual(env["IDF_COMPONENT_CACHE_PATH"], "/private/cache/idf-components")
        self.assertEqual(env["PATH"], "/bin")
        for name in ("PLATFORMIO_BUILD_DIR", "PLATFORMIO_PACKAGES_DIR", "IDF_PATH", "IDF_TOOLS_PATH", "PYTHONPATH"):
            self.assertNotIn(name, env)
        # an ordinary build in the shared directory gets nothing added
        shared = sb.scrubbed_env("/shared", environ={})
        for name in ("IDF_COMPONENT_CACHE_PATH", "EXTRA_CFLAGS", "EXTRA_CPPFLAGS"):
            self.assertNotIn(name, shared)

    def test_the_shadow_project_has_the_commit_and_no_desktop_cmake_file(self):
        write(os.path.join(self.repo, "core", "file.txt"), "not committed\n")
        label, revision, name = sb.resolve_source(self.repo, "HEAD")
        self.assertEqual(name, revision[:7])
        sb.sync_project(self.layout, self.layout.project, revision, sb.shadow_ini(sb.root_ini(self.layout, revision), ["bt"]))
        self.assertEqual(read(os.path.join(self.layout.project, "core", "file.txt")), "committed\n")
        self.assertFalse(os.path.exists(os.path.join(self.layout.project, "CMakeLists.txt")))
        self.assertIn("[env:%s]" % sb.ENV, read(os.path.join(self.layout.project, "platformio.ini")))
        # what the rebuild left stays for the next build of the same items ...
        write(os.path.join(self.layout.project, "sdkconfig.defaults"), "# TASMOTA__x\n")
        label, revision, name = sb.resolve_source(self.repo, "worktree")
        self.assertEqual((revision, name), (None, "worktree"))
        self.assertIn("with local changes", label)
        sb.sync_project(self.layout, self.layout.project, None, "[env:x]\n")
        self.assertEqual(read(os.path.join(self.layout.project, "core", "file.txt")), "not committed\n")
        self.assertTrue(os.path.isfile(os.path.join(self.layout.project, "sdkconfig.defaults")))
        # ... and goes when another set of items starts from nothing
        sb.sync_project(self.layout, self.layout.project, None, "[env:x]\n", reset=True)
        self.assertFalse(os.path.exists(os.path.join(self.layout.project, "sdkconfig.defaults")))
        # the repository itself was only read
        self.assertEqual(read(os.path.join(self.repo, "CMakeLists.txt")), "project(desktop)\n")

    def test_refuses_the_repository_as_the_project(self):
        for project in (self.repo, self.layout.sdk_dir, os.path.join(self.base, "other")):
            with self.assertRaises(sb.Refused):
                sb.sync_project(self.layout, project, None, "[env:x]\n")
        self.assertTrue(os.path.isfile(os.path.join(self.repo, "core", "file.txt")))

    def test_a_rebuild_in_the_wrong_place_is_noticed(self):
        before = sb.shared_state(self.layout)
        self.assertTrue(sb.check_untouched(self.layout, before, say=lambda line: None))
        # what the rebuild does to its project directory, done to the repository
        write(os.path.join(self.repo, "sdkconfig.defaults"), "x")
        self.assertFalse(sb.check_untouched(self.layout, before, say=lambda line: None))
        os.remove(os.path.join(self.repo, "sdkconfig.defaults"))
        os.remove(os.path.join(self.repo, "CMakeLists.txt"))
        self.assertFalse(sb.check_untouched(self.layout, before, say=lambda line: None))
        write(os.path.join(self.repo, "CMakeLists.txt"), "project(desktop)\n")
        self.assertTrue(sb.check_untouched(self.layout, before, say=lambda line: None))
        # ... and what it does to the framework package, done to the shared one
        libs = self.layout.libs(self.shared)
        write(os.path.join(libs, "esp32", "lib", "libx.a"), "rebuilt")
        self.assertFalse(sb.check_untouched(self.layout, before, say=lambda line: None))
        write(os.path.join(libs, "sdkconfig"), "CONFIG_X=y\n")
        self.assertFalse(sb.stock_libraries(libs))
        with self.assertRaises(sb.Refused):
            sb.prepare_core(self.layout, say=lambda line: None)

    def test_the_private_copy_names_itself(self):
        write(os.path.join(self.shared, "penv", "bin", "pio"), "#!%s/penv/bin/python\n" % self.shared)
        os.chmod(os.path.join(self.shared, "penv", "bin", "pio"), 0o755)
        write(os.path.join(self.shared, ".cache", "download"), "not copied")
        with open(os.path.join(self.shared, "penv", "binary"), "wb") as f:
            f.write(b"\0\1" + self.shared.encode() + b"\0")
        self.assertTrue(sb.prepare_core(self.layout, say=lambda line: None))
        pio = os.path.join(self.layout.core, "penv", "bin", "pio")
        self.assertEqual(read(pio), "#!%s/penv/bin/python\n" % self.layout.core)
        self.assertTrue(os.access(pio, os.X_OK))
        self.assertIn(self.shared.encode(), read(os.path.join(self.layout.core, "penv", "binary"), "rb"))
        self.assertFalse(os.path.exists(os.path.join(self.layout.core, ".cache")))
        self.assertEqual(read(os.path.join(self.shared, "penv", "bin", "pio")), "#!%s/penv/bin/python\n" % self.shared)
        self.assertFalse(sb.prepare_core(self.layout, say=lambda line: None))     # made once
        # a rebuilt private package is replaced by the installed one, the shared one is only read
        private_libs = self.layout.libs()
        write(os.path.join(private_libs, "sdkconfig"), "CONFIG_X=y\n")
        write(os.path.join(private_libs, "esp32", "lib", "libx.a"), "rebuilt")
        sb.restore_arduino_packages(self.layout, say=lambda line: None)
        self.assertTrue(sb.stock_libraries(private_libs))
        self.assertEqual(read(os.path.join(private_libs, "esp32", "lib", "libx.a")), "x")


# --------------------------------------------------------------------------
# The owner's decision of 2026-12-06 (ADR-000225, item 5, option A with its
# three additions): the firmware names its libraries, the tool writes an image
# to the board itself and writes nothing but the application, and the image's
# size is checked against its partition.
# --------------------------------------------------------------------------

BOARD_TABLE = ("nvs, data, nvs, 0x9000, 0x5000\nphy_init, data, phy, 0xe000, 0x1000\n"
               "factory, app, factory, 0x10000, 0x280000\nlittlefs, data, littlefs, 0x290000, 0x170000\n")


def sdkconfig_h(keys, extra=""):
    """An sdkconfig.h with the options of every item: the item's values for `keys`, the framework's for the rest."""
    values = {}
    for item in sb.ITEMS:
        values.update(item["expect"] if item["key"] in keys else item["stock"])
    return "".join("#define %s %s\n" % (name, "1" if value == "y" else value) for name, value in values.items() if value is not None) + extra


class Libraries(unittest.TestCase):
    def test_names(self):
        self.assertEqual(sb.library_name([]), "stock")
        self.assertEqual(sb.library_name(sb.KEYS), "all")
        self.assertEqual(sb.library_name(["bt", "sockets"]), "bt+sockets")
        self.assertEqual(sb.variant_keys("stock"), [])
        self.assertEqual(sb.variant_keys("none"), [])        # compiled again with the shipped settings: `stock` to the firmware
        self.assertEqual(sb.variant_keys("all"), sb.KEYS)
        self.assertEqual(sb.variant_keys("sockets+bt"), ["bt", "sockets"])
        with self.assertRaises(sb.Refused):
            sb.variant_keys("bluetooth")

    def test_markers(self):
        self.assertEqual(sb.library_marker([]), b"sot-libraries:;")
        self.assertEqual(sb.library_marker(["sockets", "bt"]), b"sot-libraries: bt sockets;")
        self.assertEqual(sb.library_marker(sb.KEYS), b"sot-libraries: " + " ".join(sb.KEYS).encode() + b";")
        image = b"\xe9..." + sb.library_marker(["bt"]) + b"\0 other text sot-libraries: is named in a comment"
        self.assertEqual(sb.image_markers(image), ["sot-libraries: bt;"])
        self.assertEqual(sb.image_markers(b"\xe9 an image from before"), [])

    def test_the_accepted_set_is_one_name_in_a_file(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = os.path.join(tmp, "device_libraries.txt")
            for text, name in (("# why\nstock\n", "stock"), ("all  # every item\n", "all"), ("\nsockets+bt\n", "bt+sockets"),
                               ("+".join(sb.KEYS) + "\n", "all")):
                write(path, text)
                self.assertEqual(sb.read_accepted(path), name, text)
            for text in ("", "# nothing\n", "stock\nall\n", "none\n", "bluetooth\n"):
                write(path, text)
                with self.assertRaises(sb.Refused, msg=text):
                    sb.read_accepted(path)
            with self.assertRaises(sb.Refused):
                sb.read_accepted(os.path.join(tmp, "missing.txt"))

    def test_the_devices_libraries_are_the_set_the_owner_accepted(self):
        # ADR-000225, items 4 and 5: a set becomes the device's only by the
        # owner's decision after a drawing on it. The owner accepted all seven
        # items on 2026-12-08 (REQ-CHAT-20261206-007). Whoever changes
        # firmware/device_libraries.txt changes this line with that record.
        self.assertEqual(sb.read_accepted(), "all")
        self.assertEqual(sb.variant_keys(sb.read_accepted()), sb.KEYS)

    @unittest.skipUnless(shutil.which("g++"), "no host compiler")
    def test_the_firmware_names_what_the_tool_builds(self):
        """firmware/src/library_set.h, compiled against each set's sdkconfig.h, gives the tool's name and marker."""
        without_cache = [key for key in sb.KEYS if key != "fat-cache"]
        cases = [([], ""), (sb.KEYS, ""), (without_cache, "")] + [([key], "") for key in sb.KEYS]
        with tempfile.TemporaryDirectory() as tmp:
            write(os.path.join(tmp, "probe.cpp"), '#include "library_set.h"\n#include <cstdio>\n'
                                                  'int main() { std::printf("%s|%s", sot::libraryName(), sot::libraryMarker()); }\n')

            def named(keys, extra=""):
                write(os.path.join(tmp, "sdkconfig.h"), sdkconfig_h(keys, extra))
                exe = os.path.join(tmp, "probe")
                built = subprocess.run(["g++", "-std=c++17", "-Wall", "-Wextra", "-Werror", "-I", tmp, "-I", os.path.join(ROOT, "firmware", "src"),
                                        os.path.join(tmp, "probe.cpp"), "-o", exe], capture_output=True, text=True)
                self.assertEqual(built.returncode, 0, built.stderr)
                return subprocess.run([exe], capture_output=True, text=True, check=True).stdout.split("|")

            for keys, extra in cases:
                with self.subTest(keys=keys):
                    name, marker = named(keys, extra)
                    self.assertEqual(name, sb.library_name(keys))
                    self.assertEqual(marker.encode(), sb.library_marker(keys))
                    self.assertEqual(sb.image_markers(b"\xe9" + marker.encode() + b"\0"), [marker])
            # settings that are neither the framework's nor an item's are not passed off as either
            name, marker = named(["bt"], "#undef CONFIG_LWIP_MAX_SOCKETS\n#define CONFIG_LWIP_MAX_SOCKETS 8\n")
            self.assertEqual((name, marker), ("bt+other", "sot-libraries: bt other;"))
            name, marker = named([], "#undef CONFIG_ESP_TIMER_TASK_STACK_SIZE\n#define CONFIG_ESP_TIMER_TASK_STACK_SIZE 4096\n")
            self.assertEqual((name, marker), ("other", "sot-libraries: other;"))

    def test_the_header_knows_every_item_and_every_option(self):
        header = read(os.path.join(ROOT, "firmware", "src", "library_set.h"))
        for item in sb.ITEMS:
            self.assertIn('"%s"' % item["key"], header)
            for option in item["expect"]:
                self.assertIn(option, header, item["key"])
        self.assertEqual(header.count("#define SOT_LIB_ITEMS %d" % len(sb.ITEMS)), 1)

    def test_the_ready_line_ends_with_the_name(self):
        # firmware/devtool.py boot reads it there
        main_cpp = read(os.path.join(ROOT, "firmware", "src", "main.cpp"))
        self.assertTrue(re.search(r'"ready: [^"\n]*, libraries %s\\n"', main_cpp))
        self.assertIn("sot::libraryName()", main_cpp)


class Image(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.out = os.path.join(self.tmp.name, "out")
        self.board_csv = os.path.join(self.tmp.name, "partitions.csv")
        write(self.board_csv, BOARD_TABLE)

    def image(self, size=2000000, marker=b"sot-libraries:;", table=BOARD_TABLE, first=b"\xe9"):
        os.makedirs(self.out, exist_ok=True)
        body = first + b"\0" * 64 + (marker + b"\0" if marker else b"")
        with open(os.path.join(self.out, "firmware.bin"), "wb") as f:
            f.write(body.ljust(size, b"\xff"))
        if table:
            with open(os.path.join(self.out, "partitions.bin"), "wb") as f:
                f.write(flash_layout.build_binary(flash_layout.parse_csv(table)))
        elif os.path.exists(os.path.join(self.out, "partitions.bin")):
            os.remove(os.path.join(self.out, "partitions.bin"))

    def check(self, variant="stock", board=True):
        good, lines = sb.check_image(self.out, variant, board_csv=self.board_csv if board else None)
        return good, "\n".join(lines)

    def test_an_image_that_fits_and_names_its_libraries(self):
        self.image()
        good, text = self.check()
        self.assertTrue(good, text)
        self.assertIn("firmware.bin: 2000000 of 2621440 bytes of the application partition 'factory'", text)
        self.assertIn("621440 bytes left", text)
        self.assertIn("`libraries stock`", text)
        self.image(marker=sb.library_marker(sb.KEYS))
        good, text = self.check("all")
        self.assertTrue(good, text)
        self.assertIn("`libraries all`", text)
        self.image()                                   # the rebuild alone has the shipped settings
        self.assertTrue(self.check("none")[0])

    def test_the_last_byte_that_fits_and_the_first_that_does_not(self):
        self.image(size=0x280000)
        self.assertTrue(self.check()[0])
        self.image(size=0x280000 + 1)
        good, text = self.check()
        self.assertFalse(good)
        self.assertIn("ERROR: firmware.bin is 2621441 bytes, 1 bytes more than", text)
        self.assertFalse(self.check(board=False)[0])   # without the board's table too: the build's own check

    def test_an_image_filed_under_other_libraries_is_refused(self):
        self.image(marker=sb.library_marker([]))
        good, text = self.check("all")
        self.assertFalse(good)
        self.assertIn('names its libraries as "sot-libraries:;"', text)
        self.image(marker=sb.library_marker(sb.KEYS))
        self.assertFalse(self.check("stock")[0])
        self.image(marker=b"sot-libraries: bt other;")
        self.assertFalse(self.check("bt")[0])

    def test_an_image_from_before_the_marker_is_said_to_name_none(self):
        self.image(marker=None)
        good, text = self.check("all")
        self.assertTrue(good, text)
        self.assertIn("the image names none", text)

    def test_what_is_not_an_application_image_is_refused(self):
        self.image(first=b"\xaa")                      # a partition table begins with aa 50
        good, text = self.check()
        self.assertFalse(good)
        self.assertIn("not an ESP32 application image", text)

    def test_another_partition_table_than_the_boards_is_refused(self):
        old_table = BOARD_TABLE.replace("0x280000", "0x200000").replace("0x290000, 0x170000", "0x210000, 0x1f0000")
        self.image(size=1900000, table=old_table)
        self.assertTrue(self.check(board=False)[0])    # it fits the table it was built with
        good, text = self.check()
        self.assertFalse(good)
        self.assertIn("built for another partition table", text)
        moved = BOARD_TABLE.replace("factory, app, factory, 0x10000", "factory, app, factory, 0x20000")
        self.image(size=1900000, table=moved)
        good, text = self.check(board=False)
        self.assertFalse(good)
        self.assertIn("this tool writes at 0x10000 only", text)

    def test_without_its_partition_table_the_size_is_not_taken_on_trust(self):
        self.image(table=None)
        good, text = self.check()
        self.assertFalse(good)
        self.assertIn("the image's size is not checked", text)


class Upload(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        base = os.path.realpath(self.tmp.name)
        self.core = os.path.join(base, ".platformio")
        write(os.path.join(self.core, "penv", "bin", "esptool"), "")
        self.layout = sb.Layout(root=ROOT, sdk_dir=os.path.join(base, "sdk"), source_core=self.core)
        self.accepted = os.path.join(base, "device_libraries.txt")
        write(self.accepted, "stock\n")
        patch = mock.patch.object(sb, "ACCEPTED_FILE", self.accepted)
        patch.start()
        self.addCleanup(patch.stop)
        self.calls = []
        self.said = []

    def tree_now(self):
        return sb.sources_digest(ROOT, read(os.path.join(ROOT, "platformio.ini")))

    def built(self, variant, keys, size=2000000, source_dir="worktree", digest="the tree as it is"):
        """An image as a build leaves it. `digest`: of the sources it says it
        was built from (default: the working tree as it is; None: a build of
        before the record had one)."""
        out = os.path.join(self.layout.out, source_dir, variant)
        os.makedirs(out, exist_ok=True)
        with open(os.path.join(out, "firmware.bin"), "wb") as f:
            f.write((b"\xe9" + sb.library_marker(keys) + b"\0").ljust(size, b"\xff"))
        shutil.copy(os.path.join(out, "firmware.bin"), os.path.join(out, "firmware.factory.bin"))
        with open(os.path.join(out, "partitions.bin"), "wb") as f:
            f.write(flash_layout.build_binary(flash_layout.read_csv(os.path.join(ROOT, "firmware", "partitions.csv"))))
        if digest is None:
            write(os.path.join(out, sb.RECORD), "working tree at 0000000, env x, items: none\n")
        else:
            sb.write_record(out, "working tree at 0000000, env x", self.tree_now() if digest == "the tree as it is" else digest)
        return os.path.join(out, "firmware.bin")

    def upload(self, variant="accepted", busy=0, esptool=0, source="worktree", **options):
        def call(command):
            self.calls.append(list(command))
            return busy if command[-1] == "busy" else esptool
        args = argparse.Namespace(source=source, variant=variant, no_answer=options.get("no_answer", False), dry_run=options.get("dry_run", False))
        return sb.cmd_upload(args, self.layout, call=call, say=self.said.append)

    def text(self):
        return "\n".join(self.said)

    def test_the_command_writes_one_file_at_0x10000(self):
        command = sb.upload_command("esptool", "/dev/ttyUSB0", "/x/out/all/firmware.bin")
        self.assertEqual(command, ["esptool", "--chip", "esp32", "--port", "/dev/ttyUSB0", "--baud", "460800",
                                   "write-flash", "0x10000", "/x/out/all/firmware.bin"])
        self.assertIs(sb.only_the_application(command), command)

    def test_anything_else_is_refused(self):
        base = ["esptool", "--chip", "esp32", "--port", "/dev/ttyUSB0", "write-flash"]
        for rest in (["0", "/x/firmware.factory.bin"],                                    # would overwrite the settings at 0x9000
                     ["0x0", "/x/firmware.bin"],
                     ["0x1000", "/x/bootloader.bin", "0x10000", "/x/firmware.bin"],       # as `pio run -t upload` does
                     ["0x8000", "/x/partitions.bin"],
                     ["0x10000", "/x/firmware.factory.bin"],
                     ["0x10000", "/x/firmware.bin", "0x290000", "/x/littlefs.bin"],
                     ["0x290000", "/x/firmware.bin"],
                     ["--erase-all", "0x10000", "/x/firmware.bin"],
                     ["0x10000"], []):
            with self.subTest(rest=rest):
                with self.assertRaises(sb.Refused):
                    sb.only_the_application(base + rest)
        for command in (["esptool", "erase-flash"], ["esptool", "erase_flash"], ["esptool", "read-flash", "0", "0x400000", "x.bin"],
                        ["esptool", "write-flash", "0x10000", "a/firmware.bin", "write-flash", "0x10000", "b/firmware.bin"]):
            with self.subTest(command=command):
                with self.assertRaises(sb.Refused):
                    sb.only_the_application(command)

    def test_an_idle_board_gets_the_accepted_image(self):
        image = self.built("stock", [])
        self.assertEqual(self.upload(), 0, self.text())
        self.assertEqual(len(self.calls), 2)
        self.assertEqual(self.calls[0][1:], [os.path.join(ROOT, "firmware", "devtool.py"), "busy"])      # asked first
        self.assertEqual(self.calls[1][-3:], ["write-flash", "0x10000", image])
        self.assertEqual(self.calls[1][0], os.path.join(self.core, "penv", "bin", "esptool"))
        self.assertIn("devtool.py boot", self.text())
        self.assertIn("`libraries stock`", self.text())
        self.assertNotIn("NOTE:", self.text())

    def test_a_board_in_use_is_never_written_to(self):
        self.built("stock", [])
        for options in ({}, {"no_answer": True}):
            self.calls.clear()
            with self.assertRaises(sb.Refused) as refusal:
                self.upload(busy=1, **options)
            self.assertIn("in use", str(refusal.exception))
            self.assertEqual([c[-1] for c in self.calls], ["busy"])

    def test_a_board_that_does_not_answer_counts_as_in_use_unless_it_is_known_not_to_run(self):
        self.built("stock", [])
        with self.assertRaises(sb.Refused) as refusal:
            self.upload(busy=2)
        self.assertIn("--no-answer", str(refusal.exception))
        self.assertEqual([c[-1] for c in self.calls], ["busy"])
        self.calls.clear()
        self.assertEqual(self.upload(busy=2, no_answer=True), 0)
        self.assertEqual(len(self.calls), 2)
        self.calls.clear()
        with self.assertRaises(sb.Refused):              # the helper itself failed: nothing is known
            self.upload(busy=3, no_answer=True)
        self.assertEqual([c[-1] for c in self.calls], ["busy"])

    def test_a_candidate_is_written_with_a_note_while_another_set_is_accepted(self):
        image = self.built("all", sb.KEYS)
        self.assertEqual(self.upload("all"), 0, self.text())
        self.assertEqual(self.calls[1][-3:], ["write-flash", "0x10000", image])
        self.assertIn("NOTE: the device's firmware is to have the libraries `stock`", self.text())
        self.assertIn("this image has `all`", self.text())
        # once the owner has accepted it, it is what `upload` writes by itself
        write(self.accepted, "all\n")
        self.said.clear()
        self.calls.clear()
        self.assertEqual(self.upload(), 0, self.text())
        self.assertEqual(self.calls[1][-1], image)
        self.assertNotIn("NOTE:", self.text())

    def test_an_image_that_fails_its_checks_is_not_written(self):
        self.built("all", [])                            # filed under `all`, compiled against the shipped libraries
        with self.assertRaises(sb.Refused):
            self.upload("all")
        self.built("stock", [], size=0x280000 + 4096)    # larger than the application partition
        with self.assertRaises(sb.Refused):
            self.upload("stock")
        with self.assertRaises(sb.Refused) as refusal:   # not built at all
            self.upload("bt")
        self.assertIn("build --items bt", str(refusal.exception))
        self.assertEqual(self.calls, [])                 # the board was not even asked

    def test_a_dry_run_touches_nothing(self):
        image = self.built("stock", [])
        self.assertEqual(self.upload(dry_run=True), 0)
        self.assertEqual(self.calls, [])
        self.assertIn("write-flash 0x10000 " + image, self.text())

    def test_a_failed_write_is_reported(self):
        self.built("stock", [])
        self.assertEqual(self.upload(esptool=2), 1)
        self.assertIn("FAIL: esptool ended with 2", self.text())

    def test_an_image_of_the_working_tree_is_written_only_while_the_tree_is_as_built(self):
        # REQ-AUTO-20261208-003: out/worktree/<variant> is one folder for every state of the tree
        image = self.built("stock", [], digest="0" * 32)                 # built from other sources than the tree holds now
        for options in ({}, {"dry_run": True}):
            with self.assertRaises(sb.Refused) as refusal:
                self.upload(**options)
            self.assertIn("have changed since the image", str(refusal.exception))
            self.assertIn("stock --source worktree", str(refusal.exception))
        self.built("stock", [], digest=None)                             # a build of before the record said
        with self.assertRaises(sb.Refused) as refusal:
            self.upload()
        self.assertIn("does not say which state", str(refusal.exception))
        self.assertEqual(self.calls, [])                                 # the board was not even asked
        self.assertTrue(os.path.isfile(image))                           # refusing removes nothing
        self.built("stock", [])
        self.assertEqual(self.upload(), 0, self.text())
        self.assertIn("the working tree is as it was when the image was built", self.text())
        self.assertIn("built from: working tree at 0000000, env x", self.text())

    def test_an_image_of_a_commit_is_in_that_commits_folder(self):
        # a commit's folder has the commit's name: its image needs no comparison with the tree
        head = sb.git(ROOT, "rev-parse", "HEAD")[:7]
        image = self.built("stock", [], source_dir=head, digest=None)
        self.assertEqual(self.upload(source="HEAD"), 0, self.text())
        self.assertEqual(self.calls[1][-1], image)

    def test_building_the_accepted_set(self):
        # `stock` is not a set the rebuild makes: said before anything is prepared
        args = argparse.Namespace(items="accepted", source="worktree", rebuild=False, verbose=False)
        with mock.patch.object(sb, "check_isolation"), mock.patch.object(sb, "prepare_core") as prepare:
            with self.assertRaises(sb.Refused) as refusal:
                sb.cmd_build(args, self.layout)
            self.assertIn("`stock`", str(refusal.exception))
            prepare.assert_not_called()


class Sources(unittest.TestCase):
    """What an image was built from, as one digest (REQ-AUTO-20261208-003)."""

    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.tree = os.path.join(os.path.realpath(self.tmp.name), "tree")
        for name in sb.SOURCES:
            write(os.path.join(self.tree, name, "src", "file.cpp"), "int %s;\n" % name)
        self.ini = "[env:cyd-i2c100]\nboard = esp32dev\n"

    def digest(self, base=None, ini=None):
        return sb.sources_digest(base or self.tree, self.ini if ini is None else ini)

    def test_a_copy_has_the_digest_of_what_it_was_copied_from(self):
        copy = os.path.join(os.path.dirname(self.tree), "copy")
        shutil.copytree(self.tree, copy)
        self.assertEqual(self.digest(copy), self.digest())
        self.assertRegex(self.digest(), r"^[0-9a-f]{32}$")

    def test_every_change_of_the_sources_changes_it(self):
        before = self.digest()
        self.assertNotEqual(self.digest(ini=self.ini + "build_flags = -DX\n"), before)      # platformio.ini
        path = os.path.join(self.tree, "core", "src", "file.cpp")
        write(path, "int Core;\n")                                                          # same length, other content
        self.assertNotEqual(self.digest(), before)
        write(path, "int core;\n")
        self.assertEqual(self.digest(), before)
        write(os.path.join(self.tree, "ui", "new.h"))                                        # a new file, even an empty one
        self.assertNotEqual(self.digest(), before)
        os.remove(os.path.join(self.tree, "ui", "new.h"))
        os.rename(path, path + ".bak")                                                       # a file under another name
        self.assertNotEqual(self.digest(), before)

    def test_what_a_build_or_python_leaves_there_does_not_count(self):
        before = self.digest()
        write(os.path.join(self.tree, "firmware", "src", "web_assets.h"), "// generated\n")
        write(os.path.join(self.tree, "firmware", "__pycache__", "devtool.cpython-312.pyc"), "x")
        write(os.path.join(self.tree, "firmware", "tests", "old.pyc"), "x")
        self.assertEqual(self.digest(), before)
        # the same names are the ones the working tree is copied without
        self.assertEqual(shutil.ignore_patterns(*sb.NOT_SOURCES)("x", ["web_assets.h", "__pycache__", "a.pyc", "a.py"]),
                         {"web_assets.h", "__pycache__", "a.pyc"})

    def test_the_record_beside_an_image(self):
        out = os.path.join(os.path.dirname(self.tree), "out")
        os.makedirs(out)
        self.assertEqual(sb.read_record(out), (None, None))
        sb.write_record(out, "commit abc, env e, items: bt", "0123456789abcdef0123456789abcdef")
        self.assertEqual(sb.read_record(out), ("commit abc, env e, items: bt", "0123456789abcdef0123456789abcdef"))
        write(os.path.join(out, sb.RECORD), "working tree at 03dce93 with local changes, env e, items: bt\n")   # as written before
        self.assertEqual(sb.read_record(out), ("working tree at 03dce93 with local changes, env e, items: bt", None))


class FailedBuild(unittest.TestCase):
    """A build that does not end with 0 leaves nothing to flash, and says what
    PlatformIO said last (REQ-AUTO-20261208-003: on 2026-12-08 a build of the
    working tree failed after 9 s without an error line, and the image of
    2026-12-07 stayed where `upload` took it for the tree's)."""

    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.base = os.path.realpath(self.tmp.name)
        self.repo = os.path.join(self.base, "repo")
        write(os.path.join(self.repo, "platformio.ini"), "[env:cyd-i2c100]\nboard = esp32dev\n")
        write(os.path.join(self.repo, ".gitignore"), "/build/\n")
        write(os.path.join(self.repo, "firmware", "partitions.csv"), read(os.path.join(ROOT, "firmware", "partitions.csv")))
        for name in sb.SOURCES:
            write(os.path.join(self.repo, name, "file.txt"), "committed\n")
        run("git", "init", "-q", cwd=self.repo)
        run("git", "add", "-A", cwd=self.repo)
        run("git", "-c", "user.name=t", "-c", "user.email=t@example.invalid", "commit", "-q", "-m", "one", cwd=self.repo)
        self.shared = os.path.join(self.base, "home", ".platformio")
        write(os.path.join(self.shared, "penv", "bin", "esptool"), "")
        write(os.path.join(self.shared, "penv", "bin", "pio"), "")
        self.layout = sb.Layout(root=self.repo, sdk_dir=os.path.join(self.repo, "build", "sdk"), source_core=self.shared)
        os.makedirs(self.layout.core)
        self.accepted = os.path.join(self.base, "device_libraries.txt")
        write(self.accepted, "all\n")
        for patch in (mock.patch.object(sb, "ACCEPTED_FILE", self.accepted),
                      mock.patch.object(sb, "prepare_core"),                       # would copy the PlatformIO directory
                      mock.patch.object(sb, "stock_libraries", return_value=True),
                      mock.patch.object(sb, "shared_state", return_value={}),
                      mock.patch.object(sb, "check_untouched", side_effect=lambda *a, **k: self.untouched)):
            patch.start()
            self.addCleanup(patch.stop)
        self.untouched = True
        self.out = os.path.join(self.layout.out, "worktree", "all")
        self.printed = ""

    def old_image(self, out=None):
        """What a build of 2026-12-07 left in the working tree's folder."""
        out = out or self.out
        for name in sb.OUTPUTS + sb.SETTINGS + (sb.RECORD, sb.BUILD_LOG, "report.txt", "options-gone-framework.txt"):
            write(os.path.join(out, name), "of other sources\n")
        with open(os.path.join(out, "firmware.bin"), "wb") as f:
            f.write((b"\xe9" + sb.library_marker(sb.KEYS) + b"\0").ljust(2000000, b"\xff"))
        with open(os.path.join(out, "partitions.bin"), "wb") as f:
            f.write(flash_layout.build_binary(flash_layout.read_csv(os.path.join(ROOT, "firmware", "partitions.csv"))))

    def pio(self, code, lines=(), outputs=True):
        """Stands for run_pio: writes the log, and after a build that passed
        the files PlatformIO leaves in the project's build directory."""
        def fake(pio, project, env_name, env, log_path, say=print, verbose=False):
            write(log_path, "".join(line + "\n" for line in lines))
            if code == 0 and outputs:
                built = os.path.join(project, "build", "pio", env_name)
                for name in sb.OUTPUTS:
                    write(os.path.join(built, name), "new\n")
                with open(os.path.join(built, "firmware.bin"), "wb") as f:
                    f.write((b"\xe9" + sb.library_marker(sb.KEYS) + b"\0").ljust(1000, b"\xff"))
                shutil.copy(os.path.join(built, "firmware.bin"), os.path.join(built, "firmware.factory.bin"))
                with open(os.path.join(built, "partitions.bin"), "wb") as f:
                    f.write(flash_layout.build_binary(flash_layout.read_csv(os.path.join(ROOT, "firmware", "partitions.csv"))))
                write(os.path.join(self.layout.libs(), "sdkconfig"), "")
                write(os.path.join(sb.memory_type_dir(self.layout.libs()), "include", "sdkconfig.h"), "")
                write(os.path.join(project, "sdkconfig.defaults"), "")
            return code
        return mock.patch.object(sb, "run_pio", side_effect=fake)

    def build(self, command=None, report=True, **options):
        args = argparse.Namespace(items="accepted", source=options.get("source", "worktree"), rebuild=False, verbose=False)
        out = io.StringIO()
        with mock.patch.object(sb, "report", return_value=report), contextlib.redirect_stdout(out):
            code = (command or sb.cmd_build)(args, self.layout)
        self.printed = out.getvalue()
        return code

    def upload(self, variant="accepted", source="worktree"):
        said = []
        args = argparse.Namespace(source=source, variant=variant, no_answer=False, dry_run=True)
        return sb.cmd_upload(args, self.layout, call=lambda command: self.fail("the board was asked"), say=said.append), "\n".join(said)

    def test_a_build_that_begins_takes_its_folder_over(self):
        self.old_image()
        write(os.path.join(self.out, sb.FAILED_LOG), "an earlier failure\n")
        write(os.path.join(self.out, "notes.txt"), "not this tool's\n")
        removed = sb.clear_outputs(self.out)
        self.assertEqual(sorted(os.listdir(self.out)), [sb.FAILED_LOG, "notes.txt"])
        self.assertEqual(len(removed), len(sb.OUTPUTS) + len(sb.SETTINGS) + 4)
        self.assertEqual(sb.clear_outputs(self.out), [])
        self.assertEqual(sb.clear_outputs(os.path.join(self.out, "no such folder")), [])

    def test_a_failed_build_leaves_no_image_of_an_earlier_one(self):
        self.old_image()
        with self.pio(1, ["Compiling build/pio/x.o", "==== [FAILED] Took 8.52 seconds ===="]):
            self.assertEqual(self.build(), 1)
        self.assertEqual(os.listdir(self.out), [sb.FAILED_LOG])                    # the log, under the name the next build leaves
        self.assertIn("[FAILED]", read(os.path.join(self.out, sb.FAILED_LOG)))
        self.assertIn("NO IMAGE: the build failed", self.printed)
        self.assertIn(os.path.join(self.out, sb.FAILED_LOG), self.printed)
        with self.assertRaises(sb.Refused) as refusal:                             # the case of 2026-12-08
            self.upload()
        self.assertIn("build it first", str(refusal.exception))
        self.assertIn("build --items " + ",".join(sb.KEYS), str(refusal.exception))

    def test_the_build_after_a_failure_passes_and_the_failed_log_stays(self):
        with self.pio(1, ["no cause given"]):
            self.assertEqual(self.build(), 1)
        with self.pio(0, ["fine"]):
            self.assertEqual(self.build(), 0, self.printed)
        self.assertIn("image to flash: " + os.path.join(self.out, "firmware.bin"), self.printed)
        self.assertEqual(read(os.path.join(self.out, sb.FAILED_LOG)), "no cause given\n")
        self.assertEqual(read(os.path.join(self.out, sb.BUILD_LOG)), "fine\n")
        # the record names the working tree and has the digest of the tree as it was copied
        label, digest = sb.read_record(self.out)
        self.assertTrue(label.startswith("working tree at "), label)
        self.assertEqual(digest, sb.sources_digest(self.repo, read(os.path.join(self.repo, "platformio.ini"))))
        code, said = self.upload()
        self.assertEqual(code, 0, said)
        self.assertIn("the working tree is as it was when the image was built", said)
        # ... and after a change of the tree that image is no longer the tree's
        write(os.path.join(self.repo, "core", "file.txt"), "changed after the build\n")
        with self.assertRaises(sb.Refused) as refusal:
            self.upload()
        self.assertIn("have changed since the image", str(refusal.exception))
        # what the build itself and Python put into the copy or the tree changes nothing
        write(os.path.join(self.repo, "core", "file.txt"), "committed\n")
        write(os.path.join(self.repo, "firmware", "src", "web_assets.h"), "// generated\n")
        self.assertEqual(self.upload()[0], 0)

    def test_a_build_whose_checks_fail_leaves_nothing_to_flash(self):
        for name, options, why in (("the report", {"report": False}, "do not pass their checks"),
                                   ("the isolation", {"untouched": False}, "changed the repository or the shared packages")):
            with self.subTest(name):
                self.untouched = options.pop("untouched", True)
                with self.pio(0):
                    self.assertEqual(self.build(**options), 1)
                left = os.listdir(self.out)
                for flashable in sb.FLASHABLE:
                    self.assertNotIn(flashable, left)
                self.assertIn("firmware.elf", left)                                # kept for whoever looks into it
                self.assertIn("NO IMAGE: ", self.printed)
                self.assertIn(why, self.printed)
                self.assertNotIn("image to flash", self.printed)
                with self.assertRaises(sb.Refused):
                    self.upload()
        self.untouched = True
        shutil.rmtree(os.path.join(self.layout.project, "build"))
        with self.pio(0, outputs=False):                                           # PlatformIO said 0 and left no image
            self.assertEqual(self.build(), 1)
        self.assertIn("NO IMAGE: missing after the build: firmware.bin", self.printed)

    def test_the_stock_build_follows_the_same_rule(self):
        out = os.path.join(self.layout.out, "worktree", "stock")
        self.old_image(out)
        with self.pio(1, ["x"]):
            self.assertEqual(self.build(sb.cmd_stock), 1)
        self.assertEqual(os.listdir(out), [sb.FAILED_LOG])
        with self.assertRaises(sb.Refused):
            self.upload("stock")
        with self.pio(0), mock.patch.object(sb, "check_image", return_value=(False, ["ERROR: too large"])):
            self.assertEqual(self.build(sb.cmd_stock), 1)
        self.assertNotIn("firmware.bin", os.listdir(out))
        self.assertNotIn("stock image:", self.printed)

    def test_a_commits_folder_is_cleared_as_well(self):
        head = sb.git(self.repo, "rev-parse", "HEAD")[:7]
        out = os.path.join(self.layout.out, head, "all")
        self.old_image(out)
        with self.pio(1, ["x"]):
            self.assertEqual(self.build(source="HEAD"), 1)
        self.assertEqual(os.listdir(out), [sb.FAILED_LOG])


class BuildOutput(unittest.TestCase):
    """What of PlatformIO's output reaches the terminal (the real run_pio,
    with a script in PlatformIO's place)."""

    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.base = os.path.realpath(self.tmp.name)
        self.said = []

    def run_pio(self, script):
        pio = os.path.join(self.base, "pio")
        write(pio, "#!/bin/sh\n" + script)
        os.chmod(pio, 0o755)
        self.said.clear()
        code = sb.run_pio(pio, self.base, "env", dict(os.environ), os.path.join(self.base, "out", sb.BUILD_LOG), say=self.said.append)
        return code, "\n".join(self.said)

    def test_a_failure_without_an_error_line_shows_the_end_of_the_output_and_says_so(self):
        # the failure of 2026-12-08: compile lines, then FAILED, no line with an error
        code, text = self.run_pio('i=1; while [ $i -le 62 ]; do echo "Compiling build/pio/src/file$i.cpp.o"; i=$((i+1)); done\n'
                                  'echo "========================== [FAILED] Took 8.52 seconds =========================="\nexit 1\n')
        self.assertEqual(code, 1)
        self.assertIn("none of the 63 lines PlatformIO printed names an error. The last %d:" % sb.LOG_TAIL, text)
        self.assertIn("  | Compiling build/pio/src/file62.cpp.o", text)
        self.assertNotIn("file%d.cpp.o" % (62 - sb.LOG_TAIL), text)
        self.assertEqual(len(read(os.path.join(self.base, "out", sb.BUILD_LOG)).splitlines()), 63)     # the log has every line

    def test_the_lines_that_name_a_cause_are_printed_as_they_come(self):
        code, text = self.run_pio('echo "Compiling a.o"\n'
                                  'echo "core/x.cpp:3:10: fatal error: missing.h: No such file or directory"\n'
                                  'echo "*** [build/pio/x.o] Error 1"\nexit 1\n')
        self.assertEqual(code, 1)
        self.assertIn("  core/x.cpp:3:10: fatal error: missing.h: No such file or directory", text)
        self.assertIn("  *** [build/pio/x.o] Error 1", text)
        self.assertNotIn("names an error", text)                # the cause was printed: no tail on top of it
        self.assertNotIn("  | ", text)

    def test_which_lines_name_a_cause(self):
        for line in ("core/x.cpp:3:10: fatal error: missing.h: No such file or directory",
                     "core/x.cpp:7:1: error: expected ';'",
                     "collect2: error: ld returned 1 exit status",
                     "x.o: undefined reference to `f()'",
                     "*** [build/pio/x.o] Error 1",
                     "scons: *** [build/pio/x.o] Source `core/gone.cpp' not found, needed by target `build/pio/x.o'.",
                     "Error: Unknown environment names 'x'"):
            self.assertTrue(sb.names_a_cause(line + "\n"), line)
        for line in ("Compiling build/pio/src/main.cpp.o",
                     "*** Compile Arduino IDF libs for cyd-i2c100-sdk ***",
                     "*** Copied compiled esp32 IDF libraries to Arduino framework ***",
                     "========================== [FAILED] Took 8.52 seconds ==========================",
                     "RAM:   [==        ]  24.6% (used 80584 bytes from 327680 bytes)", ""):
            self.assertFalse(sb.names_a_cause(line + "\n"), line)

    def test_a_build_that_passes_prints_no_tail(self):
        code, text = self.run_pio('echo "Compiling a.o"\necho "RAM:   [==   ]"\n'
                                  'echo "========================= [SUCCESS] Took 6.13 seconds ========================="\nexit 0\n')
        self.assertEqual(code, 0)
        self.assertIn("RAM:", text)
        self.assertNotIn("  | ", text)
        self.assertNotIn("Compiling", text)


if __name__ == "__main__":
    unittest.main()
