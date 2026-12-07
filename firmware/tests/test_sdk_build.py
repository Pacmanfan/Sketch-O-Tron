"""Tests of firmware/sdk_build.py: the candidate build with a project sdkconfig
stays apart from the repository and from the shared PlatformIO directory
(ADR-000225).

Run: python3 -m unittest discover -s firmware/tests -v
(firmware/build_check.py runs them before it builds the firmware.)

Nothing here runs PlatformIO or needs the network: the library rebuild itself
is run by hand (docs/BUILD_AND_TEST.md, "Candidate build with a project
sdkconfig").
"""
import configparser
import os
import subprocess
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, os.path.join(ROOT, "firmware"))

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


if __name__ == "__main__":
    unittest.main()
