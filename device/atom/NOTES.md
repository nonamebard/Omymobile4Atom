# Unihertz Atom (2018) — Omamobile port notes

Status: **STAGE 0 — stock facts collected, sources locked down.**

## Device identity (confirmed from the live unit over adb)

| Field | Value |
|---|---|
| Serial | `ATOMHZ0000033674` |
| Model / codename | Atom (`atom`) — the **2018** Atom, *not* the 2020 Atom L/XL |
| Board | `g35v63c2k_dfl` |
| SoC | MediaTek **MT6763V** (Helio P23) — 8× Cortex-A53 (4×2.0 + 4×1.65 GHz), 64-bit ARMv8-A |
| GPU | Mali-G71 (Bifrost) — `/dev/mali0` present |
| RAM | 4 GB (MemTotal 3922864 kB) |
| Storage | 64 GB eMMC (`mmcblk0`) |
| Display | 240×432, density 120 (physical, from `wm size`/`density`) |
| OS | Android 9 (Pie), vendor kernel **4.4.146** |
| Build | `Unihertz/Atom/Atom:9/PPR1.180610.011/root.20191114.164415:user/release-keys` |
| Display ID | `Unihertz_Atom_20191114` |
| Security patch | 2019-10-05 |
| Bootloader | unlocked (per owner) |
| Partition scheme | **single-slot, non-A/B** (`ro.build.ab_update` empty, no `_a`/`_b`) |

## Partition map (`/dev/block/platform/bootdevice/by-name`)

```
boot_para  p1    expdb      p4    nvcfg   p6    nvdata  p7    metadata  p8
protect1   p9    protect2   p10   seccfg  p11   sec1    p12   proinfo   p13
md1img     p14   md1dsp     p15   spmfw   p16   sspm_1  p17   sspm_2    p18
gz1        p19   gz2        p20   nvram   p21   lk      p22   lk2       p23
boot       p24   logo       p25   odmdtbo p26   tee1    p27   tee2      p28
vendor     p29   system     p30   cache   p31   userdata p32  flashinfo p33
preloader_a = mmcblk0boot0, preloader_b = mmcblk0boot1
```

Notes: `md1img` = modem firmware (closed). `odmdtbo` = the board's DTBO overlay
(the Atom's own device-tree delta — high-value reverse target). `lk`/`lk2` =
MediaTek Little Kernel bootloader. No `super` partition, no A/B.

## Access constraints

- Stock `user` build, SELinux enforcing, **no root** → shell user (`uid 2000`) cannot read
  `/proc/cmdline`, `/proc/partitions`, `/sys/firmware/fdt`, `/proc/device-tree`, or the
  `boot` partition.
- `adb root` unavailable (release-keys user build).
- Therefore the DTB must be recovered from the **stock firmware image** (contains
  `boot.img`, which embeds the board DTB), not pulled from the live device.

## Sources / reference material

- **Kernel base:** `gitlab.com/mtk-mainline/mt6763/linux`, branch `mt6763/dev` (Linux 6.1-rc5).
  Already present: MT6763 clock driver (`drivers/clk/mediatek/clk-mt6763.c`), pinctrl
  (`pinctrl-mt6763.c` + pinfunc header), SoC DTSI (`mt6763.dtsi`, `mt6763v.dtsi`), and a
  working board example `mt6763v-volla-yggdrasil.dts` (Volla Phone 2020, also MT6763V).
- **Unihertz never published the 2018 Atom's kernel source** (GPL gap; only Atom L/XL, which
  are MT6771). Confirmed via /e/OS community. The `g35v63c2k_dfl` board DTS must be
  reconstructed from the DTB (decompile) + `odmdtbo`.
- **Vendor reference kernels (MT6763, Android 9, 4.4.x)**, for driver/DTS cross-reference:
  - `JamiKettunen/android_kernel_volla_mt6763` (Volla Phone)
  - `GS290-dev/android_kernel_gigaset_mt6763`
  - `vendor-mtk-sources/NOTE5-X605-Kernel-4.4` (Infinix Note 5)
  - `Power535/android_kernel_common_MT6763`
  - `umidigi-mt6763-dev` (UMIDIGI A5 Pro)
- **RE tooling:** `nonamebard/rea` (REA) — for closed blobs later (preloader, `lk`, modem,
  panel init).

## Milestones

- [ ] **M0** Stock firmware downloaded; `boot.img` extracted; board DTB decompiled to DTS
      (`g35v63c2k_dfl`) + `odmdtbo` extracted. Stage-0 notes complete (this file).
- [ ] **M1** First mainline boot: `mt6763v.dtsi` + new `mt6763-unihertz-atom.dts` (from the
      decompiled DTB), UART/earlycon first, eMMC next. RAM-only via `fastboot boot`.
- [ ] **M2** Display (DSI) + simplefb, touch, buttons.
- [ ] **M3** Wi-Fi/BT, battery/charging, haptics, sensors, torch.
- [ ] Long pole / likely-blocked: modem (`md1img`, closed MTK RILD) and cameras (MTK ISP,
      no mainline driver). Treat as stretch goals, not prerequisites.

## Safety / recovery

Single-slot device → Omamobile's "stock stays on slot A" model does not apply. Rule for this
port: **never write `boot`/`system`/`preloader` during bring-up.** Work RAM-only
(`fastboot boot`) for as long as possible. Recovery net = SP Flash Tool (`Firmware Upgrade`
mode) + official Unihertz stock ROM. Full device backup (`mmcblk0` dump) is blocked by the
no-root constraint — get it the moment a temporary root path (e.g. Magisk via patched
`boot.img`) is available.
