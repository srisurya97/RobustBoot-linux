#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""image.py <O> <programs.img> <out.img> [more command line]: a boot image with a small system on the kernel of build.sh.

programs.img: an Android boot image (header version 0, gzip ramdisk) with static programs in /rb/bin and busybox's links in
/system/bin; a RobustBoot image is one. Taken from it: busybox, adbd, kexec, wpa_supplicant, wpa_cli, rb-reboot."""
import gzip, hashlib, os, struct, sys

HDR, PS = "<8s10I16s512s32s1024s", 2048
KERNEL, RAMDISK, TAGS = 0x80008000, 0x81000000, 0x80000100
CMD = ("console=tty0 fbcon=font:TER16x32 loglevel=7 androidboot.hardware=qcom androidboot.bootdevice=7824900.sdhci "
       "printk.devkmsg=on audit=0 watchdog.open_timeout=60")
PROGRAMS = "busybox adbd kexec wpa_supplicant wpa_cli rb-reboot".split()


def ramdisk_of(path):
    b = open(path, "rb").read()
    f = struct.unpack_from(HDR, b)
    if f[0] != b"ANDROID!" or f[9] != 0:
        sys.exit(f"{path}: not a boot image of header version 0")
    at = f[8] * (1 + (f[1] + f[8] - 1) // f[8])
    return gzip.decompress(b[at:at + f[3]])


def cpio_read(d):
    o = 0
    while True:
        f = [int(d[o + 6 + 8 * i:o + 14 + 8 * i], 16) for i in range(13)]
        name = d[o + 110:o + 109 + f[11]].decode()
        o = (o + 110 + f[11] + 3) & ~3
        if name == "TRAILER!!!":
            return
        yield name, f[1], d[o:o + f[6]]
        o = (o + f[6] + 3) & ~3


def cpio_write(files):
    b = bytearray()
    for i, (name, (mode, body, dev)) in enumerate(list(files.items()) + [("TRAILER!!!", (0, b"", (0, 0)))]):
        n = name.encode() + b"\0"
        links = 2 if mode & 0o170000 == 0o040000 else 1
        b += b"070701" + b"".join(b"%08x" % v for v in (i + 1, mode, 0, 0, links, 0, len(body), 0, 0, *dev, len(n), 0)) + n
        b += b"\0" * (-len(b) % 4) + body
        b += b"\0" * (-len(b) % 4)
    return bytes(b)


def main():
    if len(sys.argv) < 4:
        sys.exit(__doc__)
    O, programs, out = sys.argv[1:4]
    files = {}

    def add(name, mode, body=b"", dev=(0, 0)):
        parent = os.path.dirname(name)
        if parent and parent not in files:
            add(parent, 0o040755)
        files[name] = (mode, body, dev)

    def link(name, to):
        add(name, 0o120777, to.encode())

    for d in "dev proc sys config run tmp mnt lib/firmware".split():
        add(d, 0o040755)
    add("dev/console", 0o020600, dev=(5, 1))
    add("dev/null", 0o020666, dev=(1, 3))
    base = {n: (m, b) for n, m, b in cpio_read(ramdisk_of(programs))}
    for p in PROGRAMS:
        add(f"rb/bin/{p}", 0o100755, base[f"rb/bin/{p}"][1])
    for n, (m, b) in base.items():
        if n.startswith("system/bin/") and m & 0o170000 == 0o120000 and b.endswith(b"busybox"):
            link(n, "/rb/bin/busybox")
    for p in ("kexec", "wpa_supplicant", "wpa_cli"):
        link(f"system/bin/{p}", f"/rb/bin/{p}")
    for n in ("init", "sbin/modprobe", "sbin/mdev", "system/bin/sh"):
        link(n, "/rb/bin/busybox")
    link("bin", "/system/bin")
    for top in (os.path.join(os.path.dirname(os.path.abspath(__file__)), "rootfs"), os.path.join(O, "santoni", "mods")):
        for dp, _, fns in os.walk(top):
            for n in sorted(fns):
                p = os.path.join(dp, n)
                add(os.path.relpath(p, top), 0o100755 if os.access(p, os.X_OK) else 0o100644, open(p, "rb").read())
    kernel = open(os.path.join(O, "santoni", "Image.gz-dtb"), "rb").read()
    ramdisk = gzip.compress(cpio_write(files), 9, mtime=0)
    cmd = " ".join([CMD] + sys.argv[4:]).encode()
    if len(cmd) > 511:
        sys.exit("command line: the bootloader reads 511 characters")
    sha = hashlib.sha1()
    for part in (kernel, ramdisk, b""):
        sha.update(part + struct.pack("<I", len(part)))
    pad = lambda x: x + b"\0" * (-len(x) % PS)
    hdr = struct.pack(HDR, b"ANDROID!", len(kernel), KERNEL, len(ramdisk), RAMDISK, 0, 0, TAGS, PS, 0, 0, b"santoni 7.4", cmd,
                      sha.digest(), b"")
    open(out, "wb").write(pad(hdr) + pad(kernel) + pad(ramdisk))
    print(f"{out}: {os.path.getsize(out)} bytes")


main()
