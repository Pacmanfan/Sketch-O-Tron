# Sketch-O-Tron — PlatformIO post-build step: the firmware image must fit its
# application partition (ADR-000214).
#
# PlatformIO's own size line compares the ELF's sections with the partition
# (board_build.app_partition_name) or, without it, with the whole 4 MB flash.
# This compares the real firmware.bin with the factory partition of
# firmware/partitions.csv, prints the usage, and when the image is too large
# deletes it (and firmware.factory.bin), so it cannot be flashed over the
# start of LittleFS, and fails the build with the reason.
import os
import sys

Import("env")  # noqa: F821  (provided by PlatformIO)

sys.path.insert(0, os.path.join(env["PROJECT_DIR"], "firmware"))  # noqa: F821
import flash_layout  # noqa: E402


def check_firmware_size(source, target, env):
    image = str(target[0])
    csv = env.subst("$PARTITIONS_TABLE_CSV") or flash_layout.PARTITIONS_CSV
    ok, message = flash_layout.check_image(os.path.getsize(image), flash_layout.read_csv(csv))
    print(message)
    if ok:
        return 0
    base, ext = os.path.splitext(image)
    for path in (image, base + ".factory" + ext):
        if os.path.exists(path):
            os.remove(path)
            print("removed %s (too large to flash)" % os.path.relpath(path, env["PROJECT_DIR"]))
    return 1


env.AddPostAction("$BUILD_DIR/${PROGNAME}.bin", check_firmware_size)  # noqa: F821
