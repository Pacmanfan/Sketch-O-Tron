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

stock, build and report take --source <commit> (default HEAD) or --source
worktree; <commit> above is its first seven characters. The first build
copies the PlatformIO directory (about 5 GB) and compiles every ESP-IDF
library; it needs the network (ESP-IDF's managed components). Each change of
the items compiles the libraries again; another source with the same items
compiles the firmware only. Nothing here talks to a board: the image is
build/sdk/out/<commit>/<variant>/firmware.bin.

Exit codes: 0 done, 1 the build or a check failed, 2 refused (not isolated,
or a wrong argument), 3 PlatformIO is not installed.
"""
import argparse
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
ARDUINO_PACKAGES = ("framework-arduinoespressif32", "framework-arduinoespressif32-libs")
# What the rebuild leaves in its project directory (and sdkconfig.* files). It
# also deletes that directory's CMakeLists.txt.
LEFTOVERS = (".dummy", "managed_components", "dependencies.lock")
# A custom_sdkconfig must not be empty for the rebuild to start: the variant
# without items sets one option to the value it already has.
NO_OP = "CONFIG_WL_SECTOR_SIZE_4096=y"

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
    """The request is not carried out because it would leave the isolation."""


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
        skip = shutil.ignore_patterns("__pycache__", "web_assets.h", "*.pyc")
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


def seed_libdeps(layout, project, env):
    """The pinned libraries (lvgl, the web server) are taken from the
    repository's own download when there is one, instead of the registry."""
    source = os.path.join(layout.root, "build", "pio-libdeps", BASE_ENV)
    target = os.path.join(project, "build", "pio-libdeps", env)
    if os.path.isdir(source) and not os.path.isdir(target):
        shutil.copytree(source, target, symlinks=True)


def run_pio(pio, project, env_name, env, log_path, say=print, verbose=False):
    """pio run -e <env> in `project`; the output goes to the log and, in short,
    to the terminal. `verbose` puts every compiler command in the log."""
    os.makedirs(os.path.dirname(log_path), exist_ok=True)
    started = time.time()
    with open(log_path, "w") as log:
        proc = subprocess.Popen([pio, "run", "-d", project, "-e", env_name] + (["-v"] if verbose else []), cwd=project, env=env,
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors="replace")
        for line in proc.stdout:
            log.write(line)
            if line.startswith(("***", "Error", "RAM:", "Flash:", "firmware.bin", "=====")) or ": error:" in line or "[FAILED]" in line:
                say("  " + line.rstrip())
        code = proc.wait()
    say("sdk_build: pio run -e %s: exit %d after %d s (log: %s)" % (env_name, code, time.time() - started, log_path))
    return code


OUTPUTS = ("firmware.bin", "firmware.factory.bin", "firmware.elf", "firmware.map", "bootloader.bin", "partitions.bin")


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


def report(layout, source_dir, variant, say=print):
    out_dir = os.path.join(layout.out, source_dir, variant)
    stock_dir = os.path.join(layout.out, source_dir, "stock")
    if not os.path.isfile(os.path.join(out_dir, "firmware.elf")):
        raise Refused("no build in %s" % out_dir)
    keys = select_items(variant.replace("+", ","))
    lines = []
    emit = lines.append
    ok = True
    record = os.path.join(out_dir, "source.txt")
    emit("variant %s (%s)" % (variant, open(record).read().strip() if os.path.isfile(record) else "source not recorded"))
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
    sync_project(layout, layout.stock_project, revision, root_ini(layout, revision), reset=args.rebuild)
    seed_libdeps(layout, layout.stock_project, BASE_ENV)
    out_dir = os.path.join(layout.out, source_dir, "stock")
    code = run_pio(pio, layout.stock_project, BASE_ENV, scrubbed_env(layout.source_core), os.path.join(out_dir, "build.log"))
    if code != 0:
        return 1
    missing = collect(os.path.join(layout.stock_project, "build", "pio", BASE_ENV), out_dir)
    with open(os.path.join(out_dir, "source.txt"), "w") as f:
        f.write("%s, env %s, the installed framework libraries\n" % (label, BASE_ENV))
    if missing:
        print("sdk_build: missing after the build: %s" % ", ".join(missing))
        return 1
    print("sdk_build: stock image: %s" % os.path.join(out_dir, "firmware.bin"))
    return 0 if check_untouched(layout, before) else 1


def cmd_build(args, layout):
    check_isolation(layout)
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
    current = open(stamp_path).read().strip() if os.path.isfile(stamp_path) else None
    fresh = args.rebuild or current != variant or not os.path.isdir(layout.project)
    if fresh:
        if os.path.isfile(stamp_path):
            os.remove(stamp_path)
        if not stock_libraries(layout.libs()):
            restore_arduino_packages(layout)
    sync_project(layout, layout.project, revision, shadow_ini(root_ini(layout, revision), keys), reset=fresh)
    seed_libdeps(layout, layout.project, ENV)
    out_dir = os.path.join(layout.out, source_dir, variant)
    print("sdk_build: variant %s from %s; libraries %s" % (variant, label, "compiled now" if fresh else "kept from the last build"))
    code = run_pio(pio, layout.project, ENV, scrubbed_env(layout.core, layout.cache, define=definitions(keys)),
                   os.path.join(out_dir, "build.log"), verbose=args.verbose)
    untouched = check_untouched(layout, before)
    if code != 0:
        return 1
    with open(stamp_path, "w") as f:
        f.write(variant + "\n")
    missing = collect(os.path.join(layout.project, "build", "pio", ENV), out_dir, extra=(
        (os.path.join(layout.libs(), "sdkconfig"), "sdkconfig"),
        (os.path.join(memory_type_dir(layout.libs()), "include", "sdkconfig.h"), "sdkconfig.h"),
        (os.path.join(layout.project, "sdkconfig.defaults"), "sdkconfig.defaults")))
    with open(os.path.join(out_dir, "source.txt"), "w") as f:
        f.write("%s, env %s, items: %s\n" % (label, ENV, ", ".join(keys) or "none (the rebuild alone)"))
    if missing:
        print("sdk_build: missing after the build: %s" % ", ".join(missing))
        return 1
    good = report(layout, source_dir, variant)
    print("sdk_build: image to flash: %s" % os.path.join(out_dir, "firmware.bin"))
    return 0 if good and untouched else 1


def cmd_report(args, layout):
    source_dir = resolve_source(layout.root, args.source)[2]
    return 0 if report(layout, source_dir, variant_name(select_items(args.variant.replace("+", ",")))) else 1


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
            p.add_argument("--items", default="all", help="all, none, or keys separated by commas (see: items)")
            p.add_argument("--verbose", action="store_true", help="every compiler command in the build log")
        p.set_defaults(run=run)
    p = sub.add_parser("report", help="settings and sizes of a built variant")
    p.add_argument("--source", default="HEAD", help="the sources it was built from: a commit (default HEAD) or 'worktree'")
    p.add_argument("--variant", default="all")
    p.set_defaults(run=cmd_report)
    sub.add_parser("check", help="the repository and the shared packages are untouched").set_defaults(run=cmd_check)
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
