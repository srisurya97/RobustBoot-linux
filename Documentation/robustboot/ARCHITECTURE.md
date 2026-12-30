# How this kernel is put together

```
 Linus's Linux 7.4
   + msm89x7-mainline       the chips MSM8917, MSM8937, MSM8940; panels; modem; sound
   + our changes            what these phones still needed, and what RobustBoot and Android's encryption need
        │
        ├── RobustBoot's configuration (in the RobustBoot repository)     small; draws on the bootloader's picture
        │      device trees msm8940-xiaomi-{santoni,ugg}-robustboot, msm8917-xiaomi-ugglite-robustboot
        │
        └── santoni_defconfig + pmos.config + santoni.config (here)       a whole system: display, graphics, sound, cameras, modem
               device trees msm8940-xiaomi-{santoni,ugg}, msm8917-xiaomi-ugglite (ugg and ugglite share msm8917-xiaomi-ulysse.dtsi)
```
One source, two configurations. The bootloader gets kernel and device trees as one file (`Image.gz-dtb`) and picks the tree by the board's number.

## Where ours is
| Path | What |
|---|---|
| `arch/arm64/boot/dts/qcom/msm8940.dtsi`, `pm*.dtsi`, `pmi*.dtsi` | the chip and its power chips |
| `arch/arm64/boot/dts/qcom/msm8940-xiaomi-*.dts` | the phones; `-robustboot`: with the bootloader's framebuffer |
| `arch/arm64/configs/santoni_defconfig`, `pmos.config`, `santoni.config` | the base; what a Linux distribution needs; what this phone needs |
| `drivers/gpu/drm/panel/msm89x7-generated/` | the panels, made from the makers' device trees; `msm89x7-panel.c`: order, pauses and checks, shared by Xiaomi's |
| `drivers/gpu/drm/msm/dsi/` | the display link set up as the maker does |
| `drivers/regulator/qcom-msm8940-apc.c`, `drivers/clk/qcom/apcs-msm8916.c` | CPU voltage and memory timing; clocks and deep sleep |
| `drivers/firmware/qcom/qcom_qseecom_dev.c` | `/dev/qseecom`, for Android's Keymaster |
| `drivers/md/dm-default-key.c`, changes in `fs/f2fs`, `fs/crypto`, `block` | Android's metadata encryption |
| `drivers/power/supply/qcom-smbchg.c`, `pmi8994_fg.c` | charger, fuel gauge |
| `drivers/media/i2c/s5k2xx.c`, `drivers/media/platform/qcom/` | rear camera, camera and video units |
| `drivers/net/ipa2-lite/`, `drivers/soc/qcom/memshare*.c` | mobile data, the modem's memory |
| `drivers/iio/common/qcom_smgr/` | sensors behind the sound processor |
| `drivers/input/misc/pmi8998-haptics.c`, `drivers/leds/flash/leds-qcom-flash-v1.c` | vibration, torch |
| `tools/testing/santoni/` | build script, a small test system, starting it |
| `Documentation/robustboot/`, `.github/README.md`, `changelog.txt` | our documents |

## Rules
- Linux's own driver and way first. A patch only for what it does not have.
- What is ours stays in files of its own, so that a new version has little to disagree with.
- Values come from this phone's own device tree in the maker's kernel, never from a similar chip's: MSM8937 and MSM8940 differ.
- Handing over to the next kernel (kexec) leaves the phone as the bootloader would: RPM channel closed, CPU clusters on GPLL0, the power chip's interrupts off,
  the USB controller off the bus.
