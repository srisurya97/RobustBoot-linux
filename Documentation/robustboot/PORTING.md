# Adding a phone

For phones with MSM8917, MSM8937 or MSM8940. RobustBoot's side (profile, partitions): its
[PORTING.md](https://github.com/srisurya97/RobustBoot/blob/main/docs/PORTING.md).

| # | Step | How |
|---|---|---|
| 1 | Is it there already? | `ls arch/arm64/boot/dts/qcom/ | grep xiaomi`; msm89x7-mainline; panels in `drivers/gpu/drm/panel/msm89x7-generated/` |
| 2 | Get the maker's facts | the device tree appended to the phone's own kernel (`Image.gz-dtb` in its boot image), read with `dtc`; the maker's kernel source |
| 3 | Write the device tree | `msm8940-xiaomi-<phone>.dts` from the nearest phone: `qcom,msm-id` and `qcom,board-id` exactly as the maker's (the bootloader chooses by them), memory, reserved regions, regulators |
| 4 | First start with the bootloader's picture | a `-robustboot` tree with a `simple-framebuffer`; touch, keys, eMMC, USB. This is all RobustBoot needs |
| 5 | Add it to the builds | here `T=` in `tools/testing/santoni/build.sh`; in RobustBoot `MAINLINE_DTBS` in `source.env` |
| 6 | Then part by part | display, graphics, Wi-Fi (firmware from the phone's own partitions), sound, sensors, cameras, modem |
| 7 | Its panel | the bootloader names it on the command line (`mdss_mdp.panel=`); that name chooses the driver. Values from the maker's `dsi-panel-*.dtsi` |
| 8 | Write it down | [STATE.md](STATE.md), the front page's table, `changelog.txt` |

Two chips for one job (ugg's touch) share pins: ask which one answers before a driver takes them.
Everything is started with `fastboot boot`, with somebody at the phone, one change at a time.
