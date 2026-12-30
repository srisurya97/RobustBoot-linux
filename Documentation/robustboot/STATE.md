# What works on the Xiaomi Redmi 4X (santoni)

Linux 7.4 with this repository's drivers, tried on one phone up to 2026-12-27: with the small system in `tools/testing/santoni/`, and with
[RobustOS-UbuntuTouch](https://github.com/srisurya97/RobustOS-UbuntuTouch). A new finding is added here, in the change that brings it.

| Part | State |
|---|---|
| start | from the bootloader (`fastboot boot`) and from RobustBoot by kexec; 2.5 to 4.9 s to init |
| display | DPU, DSI, 60 frames/s without underruns; off and on 25 of 25. The panel is asked every 5 s whether it runs and is started again when it does not. Tried with the ebbgDJN panel; the values of the family's 18 others come from the maker's kernel and are only built |
| touch, keys | work |
| graphics (Adreno 505) | OpenGL ES 3.1, pictures equal to the software renderer's; 475 MHz; off when idle |
| Wi-Fi, Bluetooth | join and find; Bluetooth 12 of 12 fresh starts. Connecting Bluetooth devices: not tried |
| modem | starts, all its services answer, finds the LTE networks around. A SIM card: not tried. Its storage is served from copies: the partitions with the phone's identity are never written |
| GPS | position found under the open sky, 16 m |
| sensors | accelerometer, gyroscope, compass, proximity, light |
| sound | loudspeaker (its own amplifier driver), earpiece, both microphones. Headset: not tried |
| cameras | rear (S5K3L8, 4208x3120) and front (OV5675, 2592x1944), both at once too; torch. The rear one's focus motor has no driver entry yet |
| video chip | H.264 and HEVC decoded (720p at 113 frames/s), H.264 encoded up to 1080p |
| battery | gauge and charging work; charging from nearly empty: not tried |
| USB | device, and host with an adapter |
| vibration, LEDs | work |
| infrared LED | `/dev/lirc0`, sends without errors; not tried with a television |
| fingerprint | needs a closed library |
| processor | cores and clusters sleep deeply at rest (99 %); suspend 24 of 24, down to the chip's deepest state |
| storage | eMMC about 200 MB/s, SD card up to what the card can |

What is open: [TODO.md](TODO.md).

## Redmi Note 5A Prime (ugg) and Redmi Note 5A (ugglite)
Nobody has started the full kernel on them. ugg runs RobustBoot's kernel at testers' (screen, touch, adb, Wi-Fi). "Built" is: from the maker's
kernel and compiled, not tried.

| Part | ugg | ugglite |
|---|---|---|
| start, screen as the bootloader left it, touch (both chips), adb | works | built |
| display's own driver, 3 panels; graphics (Adreno 505 / 308) | built | built |
| keys below the screen | built | built |
| charging by the battery's temperature, up to 2 A / 1 A | built | built |
| USB host with an adapter, 5 V from the charger chip | built | built |
| Wi-Fi, Bluetooth, sound, modem, video chip, sensors | built | built |
| rear camera S5K3L8, torch | built | built |
| front camera | S5K3P8SP: driver there, its address not known | S5K5E8: no driver for Linux |
| other rear cameras (OV13855, OV16885) | no driver for Linux | no driver for Linux |
| fingerprint | needs a closed library | not in the phone |

## Not faults of the kernel
The small system's limits: the hardware watchdog restarts the phone when its init does not run in time (`watchdog.open_timeout=`) or stops; it restarts by
itself when nobody reaches it (`santoni.minutes=`); a panic restarts after 10 s. Before a restart is called a fault, the kept log (ramoops) must
show another cause than these.

## What it took to find out
**Voltage and heat.** The top speeds need 1.26 V and faster memory timing; the bootloader leaves 1.225 V and the nominal one. The first driver
froze the phone: its `set_voltage_sel()` called `regulator_set_voltage()` on the supply under it, and the cpufreq threads of the two clusters took the
locks in opposite orders. The kernel was alive, so no watchdog helped. `qcom-msm8940-apc.c` leaves the supply to the regulator core and sets only the
memory timing; the voltages come from each chip's fuses, at most 1.35 V. MSM8940 has other timing registers than MSM8937. The processor slows down from
72 degrees and is switched off at 85. All cores busy for 20 minutes: steady at 79 degrees, 23280 checksums, none wrong.

**Deep sleep.** With the idle states alone the phone panicked after minutes of load, idle and hotplug: cpufreq changed the clock of a cluster that was
in power collapse. `apcs-msm8916.c` keeps one core of the cluster at WFI while its clock changes, as Android's clock-cpu-8939 does.

**The power controller falling silent.** Its answers were lost late in suspend (interrupt off), and all later ones were one off. Nothing is restarted
through a silent one: the power chip's watchdog ends that, after 60 s.

**Slow starts, by chance 2.6 to 21.8 s.** The bootloader leaves four cores at 19.2 MHz, and what ran there before the clock driver came crawled.

**eMMC.** The core that takes its interrupt slept between the requests; kept ready while in use: 128 KiB pieces 108 -> 163 MB/s.
