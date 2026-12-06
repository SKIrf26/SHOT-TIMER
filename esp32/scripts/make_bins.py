# Post-build step: name the output files and make a single merged image for the full-flash build.
#   StageTimer-full.bin: bootloader + partition table + app, flash at offset 0x0
import os
import subprocess

Import("env")  # noqa: F821  (provided by PlatformIO)


def make_bins(source, target, env):
    build_dir = env.subst("$BUILD_DIR")
    app_bin = os.path.join(build_dir, env.subst("${PROGNAME}.bin"))
    name = env.subst("$PIOENV")
    out = os.path.join(build_dir, "StageTimer-%s.bin" % name)

    images = []
    for offset, path in env.get("FLASH_EXTRA_IMAGES", []):
        images += [env.subst(offset), env.subst(path)]
    images += [env.subst("$ESP32_APP_OFFSET"), app_bin]
    cmd = [
        env.subst("$PYTHONEXE"), "-m", "esptool", "--chip", "esp32", "merge_bin",
        "-o", out, "--flash_mode", "dio", "--flash_freq", "80m", "--flash_size", "16MB",
    ] + images
    print(" ".join(cmd))
    subprocess.check_call(cmd)
    print("Full flash image (write at 0x0):", out)


env.AddPostAction("$BUILD_DIR/${PROGNAME}.bin", make_bins)  # noqa: F821
