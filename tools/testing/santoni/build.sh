#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-only
# build.sh <O>: the kernel, its modules and the device trees of santoni, ugg and ugglite (the bootloader picks), with clang; O/santoni/{Image.gz-dtb,mods/,version.txt}
set -euo pipefail
S=$(cd "$(dirname "$0")/../../.." && pwd); O=${1:?output folder}; mkdir -p "$O"; O=$(cd "$O" && pwd); D=$O/santoni; mkdir -p "$D"; cd "$S"
T="msm8940-xiaomi-santoni.dtb msm8940-xiaomi-ugg.dtb msm8917-xiaomi-ugglite.dtb"
C="santoni_defconfig pmos.config santoni.config"   # arch/arm64/configs/
echo "source: $(git rev-parse --short=12 HEAD)$(git diff --quiet HEAD || echo ' + changes')"
M=(make "-j$(nproc)" "O=$O" ARCH=arm64 LLVM=1 LOCALVERSION=)   # LOCALVERSION=: no "+" after the name
"${M[@]}" $C > "$O/config.log" 2>&1
lost=0; while read -r l; do case $l in CONFIG_*) grep -qxF -- "$l" "$O/.config" || { echo "LOST: $l"; lost=1; } ;; esac
done < arch/arm64/configs/santoni.config; [ $lost = 0 ]
"${M[@]}" Image.gz modules ${T//msm89/qcom/msm89} > "$O/build.log" 2>&1 ||
    { grep -E "error|Error" "$O/build.log" | head -20; exit 1; }
rm -rf "$D/mods"; "${M[@]}" modules_install INSTALL_MOD_PATH="$D/mods" INSTALL_MOD_STRIP=1 > "$O/install.log" 2>&1
R=$(cat "$O/include/config/kernel.release"); rm -f "$D/mods/lib/modules/$R/build"; depmod -b "$D/mods" "$R"
(cd "$O/arch/arm64/boot"; cat Image.gz; cd dts/qcom; cat $T) > "$D/Image.gz-dtb"
echo "$R" | tee "$D/version.txt"
