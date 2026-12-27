# Trying this kernel on a Xiaomi Redmi 4X (santoni)

The whole phone's kernel and a small system to look at it with. Nothing is written to the phone. What works: [STATE.md](../../../Documentation/robustboot/STATE.md).

    tools/testing/santoni/build.sh ../out
    tools/testing/santoni/image.py ../out robustboot.img santoni.img santoni.minutes=5
    tools/testing/santoni/boot.sh <serial> santoni.img

- `build.sh`: kernel, modules, device tree. Configuration: `santoni_defconfig`, `pmos.config`, `santoni.config` in
  `arch/arm64/configs/`. Needs clang, lld and, for Binder, Rust.
- `image.py`: the boot image. Its static programs (busybox, adbd and others) come out of a RobustBoot image.
- `boot.sh`: `fastboot boot`, then waits for adb. The bootloader must be unlocked.
- `rootfs/`: what the small system adds.

The small system prints the kernel's log on the screen, loads the drivers and offers adb over USB. It has no user space for the
modem, sound or graphics. Firmware is read from the phone's own `modem` partition; none is in the image.

With `santoni.minutes=<n>` it restarts after n minutes, unless somebody reaches it over adb and makes `/run/stay` (good for 30
minutes, then touch it again). A kernel that hangs is ended by the processor's watchdog, and one whose restart hangs by the power
chip's; init feeds both.
