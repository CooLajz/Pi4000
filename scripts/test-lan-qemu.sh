#!/usr/bin/env bash
# Pi4000: the network socket (LAN) of the Pi 4 / Pi 400 in QEMU, without a Pi.
#
#   QEMU=/path/to/qemu-system-aarch64 scripts/test-lan-qemu.sh CARD.img [folder for the log]
#
# QEMU has no such network chip: tools/lan_qemu adds one to QEMU 9.2's "raspi4b"
# (in QEMU's source: git apply qemu-9.2.patch, copy pi4000_genet.c to hw/net;
# configure with --target-list=aarch64-softmmu --enable-slirp). The driver runs
# in the QEMU variant of the Pi 500 kernel, as the Pi 4's does not start there.
# CARD.img: a card with Pi4000 on it. The rest as in test-pi500-amiga-qemu.sh.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"; B="$ROOT/work/build"
CARD="${1:?a card image}"; OUT="${2:-$ROOT/work/out}"; DTB="${DTB:-$ROOT/work/firmware/bcm2711-rpi-4-b.dtb}"
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
ln -s "$(realpath "${QEMU:?QEMU= the changed qemu-system-aarch64}")" "$T/qemu-system-aarch64"; export PATH="$T:$PATH"
PI=500-qemu bash "$ROOT/scripts/build-kernel.sh" > "$T/log" 2>&1 || { tail -30 "$T/log" >&2; exit 1; }
cp "$DTB" "$T/board.dtb"; N=/chosen/framebuffer@3a000000
fdtput -c "$T/board.dtb" $N; fdtput -t s "$T/board.dtb" $N format r5g6b5; fdtput -t x "$T/board.dtb" $N reg 0 3a000000 3f4800
fdtput -t x "$T/board.dtb" $N width 780; fdtput -t x "$T/board.dtb" $N height 438; fdtput -t x "$T/board.dtb" $N stride f00
cp --sparse=always "$CARD" "$T/card.img"; truncate -s 1G "$T/card.img"
mkdir -p "$OUT"
python3 "$ROOT/tools/lan_qemu/run.py" "$B/Emu68-pi500-qemu.img" "$B/cmake-build-pi500-qemu/Emu68.elf" "$B/initramfs" "$T/board.dtb" "$T/card.img" "$OUT"
