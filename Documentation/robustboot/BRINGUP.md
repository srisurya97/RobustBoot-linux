# Bring-up: fetch, build, start, repair

## Fetch
The source needs a disk that tells capitals apart. On a Mac: a Docker volume.
```sh
docker build -t robustboot-kernel:1 <RobustBoot>/tools/kernel                                                       # Debian 13, clang 19
docker build -t robustboot-kernel-mainline:1 - < <RobustBoot>/families/xiaomi/mi8937/kernel-mainline/Dockerfile     # and Rust, for Binder
docker run --rm -it -v rb-mainline:/k robustboot-kernel-mainline:1 bash
cd /k && git clone -b robustboot-mainline-7.4 https://github.com/srisurya97/RobustBoot-linux linux-7.4
```

## Build
| Kernel for | Command | Result |
|---|---|---|
| a whole system | in the container: `cd /k/linux-7.4 && tools/testing/santoni/build.sh /k/out-7.4-santoni` | `/k/out-7.4-santoni/santoni/`: `Image.gz-dtb`, `mods/`, `version.txt` |
| RobustBoot | on the computer, in RobustBoot: `families/xiaomi/mi8937/kernel-mainline/build.sh` | `build/kernel-dist/xiaomi/mi8937/mainline-7.4/` |

"LOST: CONFIG_..." means that an option's requirement is missing: the kernel would have dropped it without a word.
A trial of RobustBoot's kernel beside the usual one: `RB_TRIAL=<name>` with the source in `/k/linux-7.4-<name>`.

## Start it
Never flash an untried kernel. `fastboot boot` writes nothing:
```sh
tools/testing/santoni/image.py <out> <a RobustBoot image> santoni.img santoni.minutes=5
tools/testing/santoni/boot.sh <serial> santoni.img
```
The small system shows the kernel's log on the screen, gives adb, and restarts by itself ([its README](../../tools/testing/santoni/README.md)). In Ubuntu Touch: replace `boot.img` of its
menu entry, and its modules, or build its zip.

**Prove first which kernel runs**: `cat /proc/version`, the number after `#` and the date.

## Find a fault
| Question | Where to look |
|---|---|
| why did it restart? | the kept log of the last kernel: `/sys/fs/pstore` in RobustBoot. The next kernel must have `ramoops.mem_address=` and `ramoops.console_size=` as RobustBoot's |
| it hangs | the processor's and the power chip's watchdogs end it after up to 60 s; no log: the hang was too early, or the CPU's cache was lost |
| a part does not start | `dmesg`, `/sys/kernel/debug/devices_deferred`, `regulator_summary`, `clk/clk_summary` |
| is a value right? | the same register or property with the maker's kernel |
| does it hold? | the same thing 20 times, and all cores under load with checksums compared |

**Do not read** `/sys/kernel/debug/gpio` and `pinctrl/*/pinmux-pins`, nor registers of a block whose clock is off: pins and blocks that belong to TrustZone
restart the phone.

## Repair the phone
A kernel from `fastboot boot` is gone after a restart (hold power). Everything beyond: RobustBoot's
[BRINGUP.md](https://github.com/srisurya97/RobustBoot/blob/main/docs/BRINGUP.md), "Repair".

## How it came to be
msm89x7-mainline's 7.1.3 ran RobustBoot on santoni on 2026-12-23; the same day the needed parts moved onto Linus's 7.4. Then in this order: CPU voltage and heat, deep
sleep, display, graphics, Wi-Fi, Bluetooth, cameras, sound, sensors, modem, suspend (24-25 December), ugg's touch, Ubuntu Touch on it (25-26), the maker's panel and
USB values (27). What each took is in [STATE.md](STATE.md); how Claude works: look for existing work first, compare with the maker's
values, change one thing, try it from memory, measure, write cause and proof into the commit.
