#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-only
# boot.sh <serial> <image>: starts the image out of RAM (fastboot boot), nothing is written; waits until it answers over adb
set -uo pipefail
P=${1:?serial}; I=${2:?image}
fb() { fastboot devices 2>/dev/null | grep -q "^$P"; }
if ! fb; then
    adb -s "$P" shell '[ -x /rb/bin/rb-reboot ] && exec /rb/bin/rb-reboot bootloader; reboot bootloader' > /dev/null 2>&1 &
    for _ in $(seq 40); do fb && break; sleep 1; done
fi
fb || { echo "no fastboot"; exit 1; }
fastboot -s "$P" boot "$I" || exit 1
for _ in $(seq 60); do
    sleep 1; r=$(adb -s "$P" shell uname -r 2>/dev/null | tr -d '\r')
    case $r in *-RobustBoot-mainline) adb -s "$P" shell touch /run/stay; echo "runs: $r"; exit 0 ;; esac
done
echo "no answer"; exit 1
