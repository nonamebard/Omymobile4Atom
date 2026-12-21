# Omymobile4Atom

Porting [Omamobile](https://omamobile.org) — native Omarchy on phones (Arch Linux ARM +
Hyprland on a mainline kernel, no Android underneath) — to the **Unihertz Atom (2018)**.

## Device

| | |
|---|---|
| SoC | MediaTek **MT6763V** (Helio P23), 8× Cortex-A53 |
| GPU | Mali-G71 (Bifrost) |
| RAM / storage | 4 GB / 64 GB eMMC |
| Display | 240×432 |
| Stock OS | Android 9, vendor kernel 4.4.146 |
| Board | `g35v63c2k_dfl` |
| Partition scheme | single-slot, non-A/B |

## Status

**Stage 0** — stock facts collected, kernel base chosen. Details in
[`device/atom/NOTES.md`](device/atom/NOTES.md).

## Kernel base

[`gitlab.com/mtk-mainline/mt6763/linux`](https://gitlab.com/mtk-mainline/mt6763/linux)
(Linux 6.1-rc5) — already ships the MT6763 clock driver, pinctrl, and SoC DTSI, plus a
working MT6763V board example (Volla Phone). The board-specific device tree for the Atom
is the work here.

## Layout

- `device/atom/` — device notes, stock facts, descriptor, (future) bring-up overlays
- `scripts/` — extraction and bring-up helpers
- `firmware/` — stock firmware (gitignored: proprietary, not committed)

## Safety

Single-slot device, so Omamobile's "stock stays on slot A" model does not apply. Rule for
this port: **never write `boot`/`system`/`preloader` during bring-up** — work RAM-only
(`fastboot boot`) for as long as possible. Recovery net = SP Flash Tool (`Firmware Upgrade`)
+ official Unihertz stock ROM.

See [PROGRESS.md](PROGRESS.md) for the latest bring-up status (v17-v20).
