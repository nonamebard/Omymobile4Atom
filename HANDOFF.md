# HANDOFF — Omamobile → Unihertz Atom (2018) bring-up state

**Last updated 2026-12-17.** Read this first; `device/atom/NOTES.md` has the full log.

## Goal
Port [Omamobile](https://omamobile.org/) (mainline Linux + Hyprland phone OS) to the
Unihertz **Atom (2018)** — MT6763V Helio P23, 4 GB RAM, 64 GB eMMC, single-slot non-A/B.
Kernel base: `gitlab.com/mtk-mainline/mt6763/linux` branch `mt6763/dev` (Linux 6.1-rc5),
board DTS: `device/atom/dts/mt6763-unihertz-atom.dts`.

## Status: BLOCKED on console visibility

- **Bootloader unlocked**, **Magisk root obtained** (patched Android 9 `boot-verified.img`).
- **Kernel boots and init runs** — proven by the configfs ACM USB gadget enumerating
  `ttyACM0` on the host (0 bytes bulk data, but the gadget *is* our initramfs running).
- **Reboots to Android ~30–70 s after `fastboot boot`** — the MTK TOPRGU hardware
  watchdog (see below), not necessarily a panic.
- **No visible console on screen** — the core blocker. Every attempt (UART, USB gadget,
  lk framebuffer + fbcon) has failed to produce observable kernel output, so all
  debugging has been blind guessing.

## Critical hardware facts (all confirmed on the live device)

| Fact | Value |
|---|---|
| SoC | MT6763V (Helio P23), board `g39v63c2k_dfl` |
| lk framebuffer | **`0x7fd60000`, size `0x190000`** (via `/proc/mtk_memcfg/memory_layout`, root) |
| fb0 geometry | `mtkfb`, virtual 256×1344, **stride 1024 bytes**, 32bpp, visible 240×432, rotate 0 |
| Watchdog | TOPRGU @ `0x10007000`, **max timeout 31 s** (`WDT_MAX_TIMEOUT`), **lk starts it** before handoff |
| UART console | `ttyMT0` @ 921600n1 (stock bootargs) — needs a USB-UART adapter (test points unknown) |
| eMMC/msdc | **not implemented in the mt6763 fork** — blocks any persistent install |

## Kernel boot recipe (works — kernel runs, init runs)

```sh
cd refs/mtk-mt6763
make ARCH=arm64 CROSS_COMPILE=aarch64-linux-gnu- -j$(nproc) Image.gz dtbs
cd ../../build
cat ../refs/mtk-mt6763/arch/arm64/boot/Image.gz \
    ../refs/mtk-mt6763/arch/arm64/boot/dts/mediatek/mt6763-unihertz-atom.dtb > kernel-dtb.bin
(cd initramfs && find . | cpio -o -H newc) | gzip -9 > initramfs.cpio.gz
mkbootimg --kernel kernel-dtb.bin --ramdisk initramfs.cpio.gz \
  --cmdline "bootopt=64S3,32N2,64N2 maxcpus=1 clk_ignore_unused console=tty0" \
  --base 0x40000000 --kernel_offset 0x80000 --ramdisk_offset 0x15000000 \
  --tags_offset 0x14000000 --pagesize 2048 --header_version 0 -o atom-boot.img
adb reboot bootloader && sleep 6 && fastboot boot atom-boot.img
```

`bootopt=64S3,32N2,64N2` is REQUIRED by the stock lk. `maxcpus=1` (secondary-CPU
bring-up panics), `clk_ignore_unused` (else watchdog/clock reboots).

## Top unresolved hypotheses (ranked)

1. **Memory node is 486 MB but the fb is outside it.** Current DTS
   `memory@40000000 { reg = <0x0 0x40000000 0x0 0x1e605000>; }` = ~486 MiB ending at
   `0x5e605000`; the framebuffer at `0x7fd60000` is ~540 MB *outside* that range.
   The simple-framebuffer `ioremap` may fail (or the DRAM above 486 MB may not be
   mapped). **Try extending the memory node** to cover the full 4 GB
   (`reg = <0x0 0x40000000 0x1 0x0>`) and/or add a `reserved-memory` entry for the fb.
2. **Kernel panics before fbcon** — no console ever appears across UART/USB/fb attempts;
   a panic early in boot (before console init) would look exactly like this.
3. **simple-framebuffer doesn't probe** — verify the DT node is correct (format
   `a8r8g8b8`, width 240, stride 1024, height 432) and that `CONFIG_FB_SIMPLE`,
   `CONFIG_FRAMEBUFFER_CONSOLE`, `CONFIG_VT` are all =y (they are), and that
   `CONFIG_FRAMEBUFFER_CONSOLE_DEFERRED_TAKEOVER` is =n (fixed already).
4. **`console=tty0` output going nowhere** — maybe try `console=ttyMT0,921600n1`
   (UART) + `earlycon` with a real USB-UART adapter for the definitive log.

## The single highest-value next step

**Get a USB-UART serial adapter (1.8 V/3.3 V) and tap `ttyMT0`.** That converts blind
guessing into a visible boot log and resolves hypotheses 1–4 in one shot. Everything
else is secondary until the kernel's output is observable.

## pstore note (for crash capture)

A `ramoops` node was added at `0x54410000` (stock pstore region). Caveat: Android's
stock kernel uses a `mediatek,pstore` driver at the same address in a different format
and overwrites it, so post-reboot `/sys/fs/pstore/console-ramoops` shows Android's log,
not ours. Use a *different* reserved region (e.g. `0x5e605000`) + a read path if you
want the mainline kernel's own crash log.
