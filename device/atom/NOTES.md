# Unihertz Atom (2018) — Omamobile port notes

Status: **STAGE 0 complete** — stock facts + full hardware map recovered from the
stock firmware's DTB/DTBO and the live device. Kernel base chosen.

## Device identity (confirmed from the live unit over adb + stock firmware)

| Field | Value |
|---|---|
| Serial | `ATOMHZ0000033674` |
| Model / codename | Atom (`atom`) — the **2018** Atom, *not* the 2020 Atom L/XL |
| Board | `g39v63c2k_dfl` (scatter + preloader; `ro.product.board` says `g35…` — vendor typo in build prop) |
| SoC | MediaTek **MT6763V** (Helio P23) — 8× Cortex-A53 (4×2.0 + 4×1.65 GHz), ARMv8-A |
| GPU | Mali-G71 (Bifrost) |
| RAM / storage | 4 GB (MemTotal 3922864 kB) / 64 GB eMMC (`mmcblk0`) |
| Display | 240×432 (native), density 120 |
| OS | Android 9, vendor kernel **4.4.146** |
| Build | `Unihertz/Atom/Atom:9/PPR1.180610.011/root.20191114.164415:user/release-keys` |
| Bootloader | unlocked |
| Partition scheme | **single-slot, non-A/B** |

## Hardware map (recovered from DTB + DTBO + kernel strings + live I²C probe)

Root `compatible = "mediatek,mt6763"`. Serial console: `console=ttyMT0,921600n1`
(from `/chosen/bootargs`) — that is the earlycon line for M1.

| Component | Chip | Bus / addr | Mainline status |
|---|---|---|---|
| SoC | MT6763V | — | `mtk-mainline/mt6763` fork (6.1-rc5): clk + pinctrl + dtsi |
| PMIC (main) | **MT6356** | pwrap | needs port (mt6358/mt6357 close in mainline) |
| Charger / Type-C | **MT6370** | i2c 0x34 | mainline `mt6370` mfd/charger/tcpc exists |
| Display | **Novatek NT35695B** DSI cmd (AUO) | dsi0 | need driver (common MTK LCM; port from a published mt6763 tree) |
| Backlight/bias | Richtek **RT5081** | — | need driver (name from `lcmname` = `…_auo_rt5081_drv`) |
| Touch | **Focaltech FT5x06** | i2c 0x38 | mainline `edt-ft5x06` / `focaltech,fts` |
| Accel + gyro | InvenSense **ICM-206xx** | i2c 0x69 | mainline `inv-mpu6050` IIO |
| ALS / proximity | EM3071x / LTR578 / CM36686 (pick by probe) | i2c 0x51 | ltr559/ltr501 close; others need drivers |
| Magnetometer | QST **QMC5983** | — | `qmc5883c` close; may need a small driver |
| Fingerprint | Goodix | — | no mainline (hard) |
| Camera main | ? | i2c 0x1a | MTK ISP has no mainline driver (hard) |
| Camera sub | ? | i2c 0x10 | same |
| Wi-Fi / BT | MTK combo (`mediatek,wifi` @ 0x180f0000) | — | no mainline driver (hard) |
| USB | `mtk-usb` (MTK musb) | — | mainline `mtk-musb` |
| Misc | MTK vibrator, RGB LED, button backlight | — | trivial |

## Access constraints

- Stock `user` build, SELinux enforcing, **no root** → shell cannot read
  `/proc/cmdline`, `/sys/firmware/fdt`, or the block devices. `adb root` unavailable.
- DTB recovered from the **stock firmware** instead (no root needed): boot.img is a
  standard `ANDROID!` header with a gzip kernel + appended DTB; the board-specific
  DTBO overlay (`odmdtbo.img`, MTK header magic `0x58881688`) carries the panel,
  touch, sensor and camera config.

## Bootloader / fastboot (`fastboot getvar all`)

- `unlocked: yes`, `secure: no`, `warranty: no` — unlocked via `fastboot flashing unlock`
  on 2026-12-16 (factory reset; nothing was on the device).
- `slot-count: 0` — single-slot, no A/B (confirms the partition map).
- `product: g35v63c2k_dfl` — the bootloader/lk reports `g35…`, while the scatter and the
  preloader filename say `g39v63c2k_dfl`; vendor inconsistency, keep both in mind for DTS
  naming.
- `version-bootloader: g35v63c2k_dfl---20200103095432`, `hw-revision: ca01`.
- `version-baseband: MOLY.LR12A.R2.MP.V95.6` (modem firmware rev).
- `max-download-size: 0x8000000` (128 MB fastboot ceiling).
- Full partition sizes: `device/atom/fastboot-getvar.txt`.

## Sources / reference material

- **Kernel base:** `gitlab.com/mtk-mainline/mt6763/linux`, branch `mt6763/dev`
  (Linux 6.1-rc5): `clk-mt6763.c`, `pinctrl-mt6763.c`, `mt6763.dtsi`, `mt6763v.dtsi`,
  and a working board example `mt6763v-volla-yggdrasil.dts` (Volla Phone 2020, MT6763V).
- **Stock firmware:** `Unihertz_Atom_MT6763_20180625_8.1.0.zip` (full SP Flash ROM —
  the recovery net). `firmware/` is gitignored; the decompiled DTS lives in
  `device/atom/dts/`.
- **Vendor kernel references (MT6763, 4.4.x)** for the NT35695B LCM init table and
  board DTS cross-reference (Unihertz never published the Atom's kernel source):
  `JamiKettunen/android_kernel_volla_mt6763`, `GS290-dev/android_kernel_gigaset_mt6763`,
  `Power535/android_kernel_common_MT6763`, `vendor-mtk-sources/NOTE5-X605-Kernel-4.4`,
  `umidigi-mt6763-dev`.
- **RE tooling:** `nonamebard/rea` (REA) — for closed blobs (preloader, `lk`, modem).
- **Dump tooling:** `mtkclient` (venv at `~/.local/share/mtkclient-venv`, udev rule
  `51-mtk.rules`) — BROM readback for a full backup + the exact Android 9 build,
  without root or flashing.

## Milestones

- [x] **M0** Stock firmware; base DTB + board DTBO decompiled; hardware map written.
- [~] **M1** First mainline boot: **DONE 2026-12-16** — `Image.gz` + `mt6763-unihertz-atom.dtb`
      packaged as a v0 boot image and RAM-booted via `fastboot boot`. lk handed off, the
      kernel probed drivers (musb took USB → device dropped off the bus), panicked at
      "no root fs" (empty ramdisk, the expected good signal), and the watchdog rebooted
      to Android. Still open: an *observable* console (lk framebuffer via REA, or UART)
      and a real initramfs; **eMMC/msdc is not in the fork yet** — that is the big gap
      before a persistent rootfs.
- [ ] **M2** Display (NT35695B DSI cmd + simplefb), touch (FT5x06), buttons.
- [ ] **M3** MT6370 charger/Type-C, MT6356 regulators + gauge, sensors (IIO),
      vibrator, LEDs, USB.
- [ ] **Long pole** Wi-Fi/BT (closed MTK combo), cameras (no mainline ISP),
      fingerprint.
- [ ] **Out of reach** modem (`md1img`, closed MTK RILD) — treat as non-goal.

## Bring-up log — console + watchdog (2026-12-17)

- **Root obtained** via Magisk 31.1: patched the Android 9 `boot-verified.img`,
  `fastboot flash boot` → `su -c id` = `uid=0`. Unlocks `/proc/mtk_memcfg`,
  `pm grant`, full `dd` of partitions, etc.
- **lk framebuffer (screen console target):** `mblock-6-framebuffer` at
  **`0x7fd60000`, size `0x190000`** (read from `/proc/mtk_memcfg/memory_layout`
  after `echo 0 > /proc/sys/kernel/kptr_restrict`). `fb0` = `mtkfb`,
  virtual 256×1344, **stride 1024 (bytes)**, 32bpp, visible 240×432, rotate 0.
  Board DTS `framebuffer0` node = `simple-framebuffer` @ 0x7fd60000,
  `a8r8g8b8`, width 240, stride 1024, height 432; `console=tty0`.
- **Gotcha — `CONFIG_FRAMEBUFFER_CONSOLE_DEFERRED_TAKEOVER=y`** (in the fork's
  defconfig) means fbcon *never* takes over the console on a simple-framebuffer-
  only device (it waits for a DRM driver). Result: kernel boots but **no text on
  screen** — confirmed from user screenshots (silent screen → "unlocked, boot in
  5s" reboot). Fix: `scripts/config -d FRAMEBUFFER_CONSOLE_DEFERRED_TAKEOVER`.
- **Watchdog:** MTK TOPRGU max timeout is **31 s** (`WDT_MAX_TIMEOUT`) and **lk
  starts it before handoff** (`[WDT] wdt init` in lk.img strings). If nothing
  pets it the hardware resets with no panic and no log → "reboots to Android"
  ~30–70 s after boot, regardless of USB gadget / framebuffer / init layout.
  `mtk_wdt` probes (`mediatek,mt6763-wdt`), re-arms on probe via
  `mtk_wdt_set_timeout`→`mtk_wdt_ping` if lk left it enabled, then init must pet
  `/dev/watchdog` (busybox `watchdog -t 5 /dev/watchdog &`). Disabling the driver
  did NOT help (worse — nothing feeds lk's watchdog).
- **pstore/ramoops:** added a `ramoops` node @ `0x54410000` (stock pstore
  region) so the console survives a reboot. Caveat: Android's stock kernel uses a
  *`mediatek,pstore`* driver at the same address in MTK format, so it overwrites
  the mainline ramoops content — reading it post-reboot shows Android's log, not
  ours. A different reserved region + a read path is still needed.
- **USB console dead end:** `ttyACM0` enumerates but 0 bytes — mt6763 musb bulk
  data path is broken in this fork; screen console is the way forward.

## Safety / recovery

Single-slot device → Omamobile's "stock stays on slot A" model does not apply. Rule:
**never write `boot`/`system`/`preloader` during bring-up** — RAM-only (`fastboot boot`)
for as long as possible. Recovery net = SP Flash Tool (`Firmware Upgrade`) + the stock
ROM zip, and a BROM readback via `mtkclient` for a full eMMC backup before anything
destructive.
