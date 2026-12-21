# Progress: v17 – v20 (21 Dec 2026)

Kernel: mainline 6.1.0-rc5 tree `refs/mtk-mt6763` (base commit in `device/atom/kernel/base-commit.txt`).
Full working-tree patch: `device/atom/kernel/mt6763-atom-v20.patch` (30 files, includes all new files).
Kernel config: `device/atom/kernel/config-v20`. Board DTS: `device/atom/dts/mt6763-unihertz-atom.dts`.

## Verified working live on the Atom
- **v17**: FocalTech FT5406 touchscreen (`i2c-mt65xx=m`, `edt-ft5x06=m`).
- **v18**: all 8 CPU cores (`mt6763-smp-prep.c`, `online: 0-7`); `squeekboard` on-screen keyboard as a systemd user service.
- **v19**: Mali-G71 MC2 on `panfrost=m`. MT6763 `scpsys` MFG domains (mfg_async/mfg/mfg_core0/mfg_core1) from the stock
  `spm_mtcmos_ctrl_mfg*`; fixed bus-protect ack mask (BIT(21) on 0x258), bus-protect order, `subsys-bg3d` on MFG_CORE1.
- Boot display: `simpledrm` on the lk framebuffer at 0x7fdd0000 (240x432).

## v20: mediatek-drm (built, flashed, live test FAILED to bind)
Added:
- `MT6763_POWER_DOMAIN_DIS` (ctl 0x30c, sta BIT(3), sram_pdn BIT(8), sram_ack BIT(12), bus-prot GENMASK(2,1) @ 0x2a0/0x2a4/0x228,
  verified from stock `spm_mtcmos_ctrl_dis`), marked `MTK_SCPD_ALWAYS_ON`.
- `clk-mt6763-mm.c` (MM_CG_CON0/1 gates), mt6763 entries in mtk-mmsys, mtk-mutex, mtk-smi, mtk_iommu (all reuse mt8183 data),
  mtk_drm_drv (mt8183 main path), mtk_dsi (+command-mode support), phy-mtk-mipi-dsi.
- `panel-unihertz-atom-r63308.c` (R63308_ZMK42, 240x432, 1-lane, RGB565, command mode, reset GPIO 45).
- DT nodes: iommu, mipi_tx0, mmsys, ovl0, ovl_2l0, rdma0, color0, ccorr0, aal0, gamma0, dither0, dsi0+panel, mutex, larb0, smi_common.
- Display modules `=m` and blacklisted at boot (/etc/modprobe.d/mediatek-drm-manual.conf) so simpledrm boot stays safe.

### Live register capture left by lk (read-only)
- DSI0 @0x14014000: MODE_CTRL=0 (command mode), TXRX_CTRL=0x00010204 (1 lane, EXT_TE_EN, HSTX_CKLP_EN),
  PSCTRL=0x2c0001e0 (RGB565, 480 B/line, DCS 0x2c), VACT_NL=0x1b0, SIZE_CON=0x01b000f0,
  PHY_TIMECON0..3 = 0x01030101 0x02050104 0x02060100 0x00020801.
- MIPI_TX0 @0x11e50000 (mt8183 layout): LANE_CON=0xc0, PLL_PWR=0x101, PLL_CON0=0x50000000, PLL_CON1=0x00076411 (~130 Mbps).
- MMSYS: 0xf00=0x10, 0xf04=0x1, 0xf0c=0x1, 0xf24=0x1, 0xf50=0x1 (identical to mt8183 routing). MUTEX0_MOD0=0x000fe601.
- SMI larb0 ports 0-4 = 0x2 (physical). OVL0 source buffer 0x7fd60000.

### v20 live test diagnosis
- Boot OK: dis domain on, mmsys/mutex/smi/larb/iommu probed, devices_deferred empty, simpledrm card0.
- phy + panel modules bound; mediatek-drm bound ovl/rdma/color/ccorr/aal/gamma/dsi, then:
  `mediatek-drm mediatek-drm.1.auto: Failed to find disp-mutex node` -> no mediatek card.
- **Root cause**: `mtk_ddp_comp_dt_ids` in mtk_drm_drv.c lacks `mediatek,mt6763-disp-mutex` and `mediatek,mt6763-dsi`
  (DT nodes carry only the mt6763 string; other blocks work via mt8183 fallback compatibles).
- Side effect: screen went yellow then white. RDMA0 GLOBAL_CON=0 (stopped), OVL0 SRC_CON 0x4003 -> 0x1; probing the OVL/RDMA
  components disturbs the lk scanout that simpledrm relies on.

## Next (v21, not built yet)
1. Add the two compatibles to `mtk_ddp_comp_dt_ids` (or add mt8183 fallback strings to the mutex/dsi DT nodes).
2. Make sure loading mediatek-drm doesn't kill the lk scanout before it takes over (or accept the handover).
3. Then test modprobe mediatek-drm + panfrost and Hyprland on the mediatek card (AQ_DRM_DEVICES if simpledrm stays card0).
