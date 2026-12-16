#!/usr/bin/env bash
# Package the mt6763-unihertz-atom boot image for RAM-only `fastboot boot`.
# Usage: scripts/make_boot.sh [kernel-dir] [output.img]
set -euo pipefail

KERNEL_DIR="${1:-refs/mtk-mt6763}"
OUT="${2:-build/atom-boot.img}"
BOARD_DTB="$KERNEL_DIR/arch/arm64/boot/dts/mediatek/mt6763-unihertz-atom.dtb"
IMAGE_GZ="$KERNEL_DIR/arch/arm64/boot/Image.gz"

WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT
mkdir -p "$(dirname "$OUT")"

# empty ramdisk (first boot: "no root fs" panic is the success signal)
mkdir -p "$WORK/rd"
(cd "$WORK/rd" && find . | cpio -o -H newc 2>/dev/null) | gzip -9 > "$WORK/empty.cpio.gz"

# MTK: the DTB is appended to the (gzip) kernel, not page-aligned
cat "$IMAGE_GZ" "$BOARD_DTB" > "$WORK/kernel-dtb.bin"

mkbootimg \
  --kernel "$WORK/kernel-dtb.bin" \
  --ramdisk "$WORK/empty.cpio.gz" \
  --cmdline "bootopt=64S3,32N2,64N2 maxcpus=1 clk_ignore_unused console=ttyMT0,921600n1 earlycon" \
  --base 0x40000000 --kernel_offset 0x80000 --ramdisk_offset 0x15000000 \
  --tags_offset 0x14000000 --pagesize 2048 --header_version 0 \
  -o "$OUT"

echo "wrote $OUT"
