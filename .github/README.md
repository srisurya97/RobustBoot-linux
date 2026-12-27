# RobustBoot-linux

Linux 7.4 for phones with Qualcomm's MSM8917, MSM8937 and MSM8940, first of all the Xiaomi Redmi 4X (santoni). It is the kernel
of [RobustBoot](https://github.com/srisurya97/RobustBoot), and the ground for whole systems on these phones.

It is Linus's v7.4, the work of [msm89x7-mainline](https://github.com/msm89x7-mainline/linux), and our changes on top.
Linux's own introduction is in [README](../README).

## Version
| | |
|---|---|
| Linux | 7.4 ([Linus's tag](https://github.com/torvalds/linux/tree/v7.4)) |
| Last tag | `v0.7.2-mainline-7.4`, 2026-12-27: the kernel of RobustBoot 0.7.2 and RobustOS-UbuntuTouch 0.2 |
| Its name when it runs | `7.4.0-RobustBoot-mainline` (whole systems) |
| Every version | [changelog.txt](../changelog.txt) |

| Phone | State |
|---|---|
| Xiaomi Redmi 4X (santoni) | developed and tried on one phone: [what works](../Documentation/robustboot/STATE.md) |
| Xiaomi Redmi Note 5A Prime / Y1 (ugg) | in RobustBoot's image: screen and touch work there up to 0.7.1 (tester). The display's own driver: not tried; the cameras have no entries yet |

## Taken from others
| Part | Version | For |
|---|---|---|
| [Linux](https://github.com/torvalds/linux) | v7.4 | everything |
| [msm89x7-mainline](https://github.com/msm89x7-mainline/linux) | their 7.3 development branch, moved to 7.4 | the chips, panels, sound, modem |
| [Mi-Thorium's kernel and device trees](https://github.com/Mi-Thorium) | 4.19 | the maker's values |
| Android's [dm-default-key](https://android.googlesource.com/kernel/common/) | rewritten for Linux 7.4 | encrypted storage |

Build tools: clang and lld 19, Rust 1.85 (for Binder). Who wrote what: [CREDITS.md](../Documentation/robustboot/CREDITS.md).

## Folders
Linux's own, and in them ours: the list is in [ARCHITECTURE.md](../Documentation/robustboot/ARCHITECTURE.md).

| Path | What |
|---|---|
| `Documentation/robustboot/` | our documents |
| `arch/arm64/boot/dts/qcom/` | the chips and phones: `msm8940.dtsi`, `msm8940-xiaomi-*.dts` |
| `arch/arm64/configs/` | `santoni_defconfig`, `pmos.config`, `santoni.config` |
| `drivers/`, `sound/`, `fs/`, `block/` | Linux's drivers, with ours in files of their own |
| `tools/testing/santoni/` | build the whole phone's kernel, a small system to try it |

## Documents
Which one is for what: [Documentation/robustboot](../Documentation/robustboot/README.md).

| I want to | Read |
|---|---|
| fetch, build, start, find a fault | [BRINGUP.md](../Documentation/robustboot/BRINGUP.md) |
| know which branch, how to merge and tag | [WORKFLOW.md](../Documentation/robustboot/WORKFLOW.md) |
| understand how it is put together | [ARCHITECTURE.md](../Documentation/robustboot/ARCHITECTURE.md) |
| add a phone | [PORTING.md](../Documentation/robustboot/PORTING.md) |
| know what works, what is pending | [STATE.md](../Documentation/robustboot/STATE.md), [TODO.md](../Documentation/robustboot/TODO.md) |

## Configurations
| Kernel for | Configuration | Where |
|---|---|---|
| a whole system on santoni | `santoni_defconfig` + `pmos.config` + `santoni.config` | `arch/arm64/configs/`; to try it: [tools/testing/santoni](../tools/testing/santoni/README.md) |
| Android on it | the same + `android-santoni.config` | only on the Android branches; never started on a phone yet |
| RobustBoot | its own, small | in the [RobustBoot](https://github.com/srisurya97/RobustBoot) repository |

What RobustBoot needs of this kernel, and why: [its KERNEL.md](https://github.com/srisurya97/RobustBoot/blob/main/docs/KERNEL.md).

## License
GPL-2.0, as Linux: [COPYING](../COPYING).
