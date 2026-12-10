Import("env")
import os
import shutil

APP_BIN = "$BUILD_DIR/${PROGNAME}.bin"
FIRMWARE_DIR = os.path.join(env['PROJECT_DIR'], "docs", "firmware")
# Complete flash image for the first installation. Flashed at 0x0, it also erases the stored configuration!
MERGED_BIN = os.path.join(FIRMWARE_DIR, "ocs2_esp32_latest.bin")
# Update files which keep the stored configuration (SPIFFS partition):
# - app: flash at 0x10000
# - otadata: flash at 0xe000 together with the app, so the ESP32 boots the app at 0x10000 again after an OTA update
UPDATE_APP_BIN = os.path.join(FIRMWARE_DIR, "ocs2_esp32_update_app_0x10000.bin")
UPDATE_OTADATA_BIN = os.path.join(FIRMWARE_DIR, "ocs2_esp32_update_otadata_0xe000.bin")
# Additionally needed by the web flash tool (docs/manifest_ocs2.json), which flashes all parts separately
BOOTLOADER_BIN = os.path.join(FIRMWARE_DIR, "ocs2_esp32_bootloader_0x1000.bin")
PARTITIONS_BIN = os.path.join(FIRMWARE_DIR, "ocs2_esp32_partitions_0x8000.bin")
OTADATA_OFFSET = 0xE000
BOOTLOADER_OFFSET = 0x1000
PARTITIONS_OFFSET = 0x8000
BOARD_CONFIG = env.BoardConfig()


def find_extra_image(env, wanted_offset):
    # FLASH_EXTRA_IMAGES contains (offset, path) tuples: bootloader, partitions, boot_app0 (otadata)
    for offset, path in env.get("FLASH_EXTRA_IMAGES", []):
        if int(env.subst(offset), 16) == wanted_offset:
            return env.subst(path)
    return None


def copy_extra_image(env, wanted_offset, destination):
    image = find_extra_image(env, wanted_offset)
    if image:
        shutil.copyfile(image, destination)
    else:
        print("Warning: no flash image found for offset " + hex(wanted_offset))


def merge_bin(source, target, env):
    print("Merging firmware images")

    # The list contains all extra images (bootloader, partitions, eboot) and
    # the final application binary
    flash_images = env.Flatten(env.get("FLASH_EXTRA_IMAGES", [])) + ["$ESP32_APP_OFFSET", APP_BIN]

    # Run esptool to merge images into a single binary
    env.Execute(
        " ".join(
            [
                "$PYTHONEXE",
                "$OBJCOPY",
                "--chip",
                BOARD_CONFIG.get("build.mcu", "esp32"),
                "merge_bin",
                "--fill-flash-size",
                BOARD_CONFIG.get("upload.flash_size", "4MB"),
                "--flash_mode dio",
                "--flash_freq 40m",
                "-o",
                MERGED_BIN,
            ]
            + flash_images
        )
    )

    # Update files, which keep the configuration
    shutil.copyfile(env.subst(APP_BIN), UPDATE_APP_BIN)
    copy_extra_image(env, OTADATA_OFFSET, UPDATE_OTADATA_BIN)
    # Parts for the web flash tool
    copy_extra_image(env, BOOTLOADER_OFFSET, BOOTLOADER_BIN)
    copy_extra_image(env, PARTITIONS_OFFSET, PARTITIONS_BIN)
    print("Update files (keep the configuration): " + UPDATE_APP_BIN + " @ 0x10000, " + UPDATE_OTADATA_BIN + " @ 0xe000")


# Only the release environment writes the files in docs/firmware (the web installer publishes them),
# other environments (e.g. OCS2-ESP32-OTA for uploads over WiFi) leave them untouched.
RELEASE_ENV = "OCS2-ESP32"
if env["PIOENV"] != RELEASE_ENV:
    print("Firmware files in docs/firmware are only written by env:" + RELEASE_ENV)
    Return()

# Run the merge on every build, not only when the firmware was rebuilt. Otherwise the files in docs/firmware
# can be outdated (e.g. after switching branches or restoring them with git), while the build says SUCCESS.
merge_target = env.Alias("merge_firmware", APP_BIN, merge_bin)
env.AlwaysBuild(merge_target)
env.Default(merge_target)
env.AddPostAction("upload", merge_bin)
print("Post build action added for merging firmware")
