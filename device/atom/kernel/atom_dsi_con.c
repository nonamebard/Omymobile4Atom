// SPDX-License-Identifier: GPL-2.0
/*
 * Minimal MT6763 DSI0 CMD_MODE 8x8 framebuffer earlycon & console
 * for Unihertz Atom (240x432, OVL0 layer 3 at 0x7fdd0000, pitch 960, eBGRA8888).
 */
#include <linux/atomic.h>
#include <linux/console.h>
#include <linux/export.h>
#include <linux/font.h>
#include <linux/init.h>
#include <linux/io.h>
#include <linux/kernel.h>
#include <linux/serial_core.h>
#include <linux/spinlock.h>
#include <linux/string.h>
#include <asm/barrier.h>
#include <asm/early_ioremap.h>

#define ATOM_FB_PHYS		0x7fdd0000UL
#define ATOM_FB_W		240
#define ATOM_FB_H		432
#define ATOM_FB_PITCH		960
#define ATOM_FB_MAP_SIZE	0x66000UL	/* 414720 bytes rounded up to 4K */

/* Early fixmap split: 256 rows * 960 = 0x3c000 (240 KiB <= 256 KiB slot) */
#define ATOM_EARLY_SPLIT_Y	256
#define ATOM_EARLY_TOP_SIZE	0x3c000UL
#define ATOM_EARLY_BOT_PHYS	(ATOM_FB_PHYS + ATOM_EARLY_TOP_SIZE)
#define ATOM_EARLY_BOT_SIZE	0x2a000UL	/* 176 * 960 = 0x29400 -> 4K aligned */

/* MT6763 DSI0 (0x14014000) + DISP_MUTEX (0x14016000) */
#define ATOM_MMIO_PHYS		0x14014000UL
#define ATOM_MMIO_SIZE		0x3000UL
#define DSI0_START		0x0000
#define DSI0_INTSTA		0x000c
#define DSI0_CMDQ_SIZE		0x0060
#define DSI0_CMDQ0		0x0200
#define MUTEX0_EN		0x2020
#define DSI_BUSY_BIT		BIT(31)

/* eBGRA8888 little-endian: 0xAARRGGBB */
#define ATOM_BG_COLOR		0xFF001840U	/* Dark navy blue */
#define ATOM_FG_COLOR		0xFFFFFFFFU	/* Bright white */

#define ATOM_FONT_W		8
#define ATOM_FONT_H		8
#define ATOM_COLS		(ATOM_FB_W / ATOM_FONT_W)	/* 30 */
#define ATOM_ROWS		(ATOM_FB_H / ATOM_FONT_H)	/* 54 */

static DEFINE_RAW_SPINLOCK(atom_con_lock);

static void __iomem *fb_early_top;
static void __iomem *fb_early_bot;
static void __iomem *mmio_early;

static void __iomem *fb_perm;
static void __iomem *mmio_perm;

static bool atom_use_perm;
static bool atom_early_active;
static atomic_t atom_handed_off = ATOMIC_INIT(0);

static char text_buf[ATOM_ROWS][ATOM_COLS];
static int cur_col;
static int cur_row;

static inline void __iomem *atom_fb_row_ptr(int y)
{
	if (atom_use_perm)
		return fb_perm + (size_t)y * ATOM_FB_PITCH;
	if (y < ATOM_EARLY_SPLIT_Y)
		return fb_early_top + (size_t)y * ATOM_FB_PITCH;
	return fb_early_bot + (size_t)(y - ATOM_EARLY_SPLIT_Y) * ATOM_FB_PITCH;
}

static inline bool atom_fb_ready(void)
{
	if (atom_use_perm)
		return fb_perm && mmio_perm;
	return fb_early_top && fb_early_bot && mmio_early;
}

static void __atom_dsi_flush_locked(void)
{
	void __iomem *mmio = atom_use_perm ? mmio_perm : mmio_early;
	int i;

	if (!mmio)
		return;

	dsb(sy);

	for (i = 0; i < 100000; i++) {
		if (!(readl_relaxed(mmio + DSI0_INTSTA) & DSI_BUSY_BIT))
			break;
		cpu_relax();
	}

	writel_relaxed(1, mmio + MUTEX0_EN);
	dsb(sy);
	writel_relaxed(0x002c3909U, mmio + DSI0_CMDQ0);
	writel_relaxed(1, mmio + DSI0_CMDQ_SIZE);
	dsb(sy);
	writel_relaxed(0, mmio + DSI0_START);
	dsb(sy);
	writel_relaxed(1, mmio + DSI0_START);
	dsb(sy);
}

void atom_dsi_flush(void)
{
	unsigned long flags;

	raw_spin_lock_irqsave(&atom_con_lock, flags);
	if (atom_use_perm && mmio_perm)
		__atom_dsi_flush_locked();
	raw_spin_unlock_irqrestore(&atom_con_lock, flags);
}
EXPORT_SYMBOL_GPL(atom_dsi_flush);

void atom_dsi_con_handoff(void)
{
	atomic_set(&atom_handed_off, 1);
}
EXPORT_SYMBOL_GPL(atom_dsi_con_handoff);

static void atom_draw_glyph(int col, int row, unsigned char ch)
{
	const u8 *glyph = (const u8 *)font_vga_8x8.data + ((size_t)ch * ATOM_FONT_H);
	int dy, dx;

	for (dy = 0; dy < ATOM_FONT_H; dy++) {
		void __iomem *dst = atom_fb_row_ptr(row * ATOM_FONT_H + dy) +
				    (size_t)col * ATOM_FONT_W * 4;
		u8 bits = glyph[dy];

		for (dx = 0; dx < ATOM_FONT_W; dx++) {
			u32 px = (bits & (0x80U >> dx)) ? ATOM_FG_COLOR : ATOM_BG_COLOR;

			writel_relaxed(px, dst + (size_t)dx * 4);
		}
	}
}

static void atom_clear_screen(void)
{
	int y, x;

	memset(text_buf, ' ', sizeof(text_buf));
	cur_col = 0;
	cur_row = 0;

	for (y = 0; y < ATOM_FB_H; y++) {
		void __iomem *dst = atom_fb_row_ptr(y);

		for (x = 0; x < ATOM_FB_W; x++)
			writel_relaxed(ATOM_BG_COLOR, dst + (size_t)x * 4);
	}
}

static void atom_scroll_up(void)
{
	int r, c;

	memmove(text_buf[0], text_buf[1], (ATOM_ROWS - 1) * ATOM_COLS);
	memset(text_buf[ATOM_ROWS - 1], ' ', ATOM_COLS);

	for (r = 0; r < ATOM_ROWS; r++) {
		for (c = 0; c < ATOM_COLS; c++)
			atom_draw_glyph(c, r, (unsigned char)text_buf[r][c]);
	}
}

static void atom_newline(void)
{
	cur_col = 0;
	cur_row++;
	if (cur_row >= ATOM_ROWS) {
		atom_scroll_up();
		cur_row = ATOM_ROWS - 1;
	}
}

static void atom_putc(char ch)
{
	if (ch == '\r') {
		cur_col = 0;
		return;
	}
	if (ch == '\n') {
		atom_newline();
		return;
	}
	if (ch == '\t') {
		int spaces = 4 - (cur_col & 3);

		while (spaces--)
			atom_putc(' ');
		return;
	}

	if ((unsigned char)ch < 0x20 || (unsigned char)ch > 0x7e)
		ch = ' ';

	if (cur_col >= ATOM_COLS)
		atom_newline();

	text_buf[cur_row][cur_col] = ch;
	atom_draw_glyph(cur_col, cur_row, (unsigned char)ch);
	cur_col++;
}

static void atom_dsi_write(struct console *co, const char *s, unsigned int count)
{
	unsigned long flags;
	bool locked;
	unsigned int i;

	if (atomic_read(&atom_handed_off) && !oops_in_progress)
		return;

	if (oops_in_progress)
		locked = raw_spin_trylock_irqsave(&atom_con_lock, flags);
	else {
		raw_spin_lock_irqsave(&atom_con_lock, flags);
		locked = true;
	}

	if (!atom_fb_ready())
		goto out;

	for (i = 0; i < count; i++)
		atom_putc(s[i]);

	__atom_dsi_flush_locked();

out:
	if (locked)
		raw_spin_unlock_irqrestore(&atom_con_lock, flags);
}

static int __init atom_dsi_earlycon_setup(struct earlycon_device *device,
					  const char *opt)
{
	unsigned long flags;

	fb_early_top = early_ioremap(ATOM_FB_PHYS, ATOM_EARLY_TOP_SIZE);
	fb_early_bot = early_ioremap(ATOM_EARLY_BOT_PHYS, ATOM_EARLY_BOT_SIZE);
	mmio_early = early_ioremap(ATOM_MMIO_PHYS, ATOM_MMIO_SIZE);

	if (!fb_early_top || !fb_early_bot || !mmio_early) {
		if (fb_early_top)
			early_iounmap(fb_early_top, ATOM_EARLY_TOP_SIZE);
		if (fb_early_bot)
			early_iounmap(fb_early_bot, ATOM_EARLY_BOT_SIZE);
		if (mmio_early)
			early_iounmap(mmio_early, ATOM_MMIO_SIZE);
		fb_early_top = fb_early_bot = mmio_early = NULL;
		return -ENOMEM;
	}

	raw_spin_lock_irqsave(&atom_con_lock, flags);
	atom_clear_screen();
	__atom_dsi_flush_locked();
	raw_spin_unlock_irqrestore(&atom_con_lock, flags);

	atom_early_active = true;
	device->con->write = atom_dsi_write;
	return 0;
}
EARLYCON_DECLARE(atomdsi, atom_dsi_earlycon_setup);

static struct console atom_dsi_console = {
	.name	= "atomdsi",
	.write	= atom_dsi_write,
	.flags	= CON_PRINTBUFFER | CON_ENABLED,
	.index	= -1,
};

static int __init atom_dsi_con_upgrade(void)
{
	void __iomem *new_fb;
	void __iomem *new_mmio;
	void __iomem *old_top, *old_bot, *old_mmio;
	unsigned long flags;

	new_fb = ioremap_wc(ATOM_FB_PHYS, ATOM_FB_MAP_SIZE);
	new_mmio = ioremap(ATOM_MMIO_PHYS, ATOM_MMIO_SIZE);
	if (!new_fb || !new_mmio) {
		if (new_fb)
			iounmap(new_fb);
		if (new_mmio)
			iounmap(new_mmio);
		return -ENOMEM;
	}

	raw_spin_lock_irqsave(&atom_con_lock, flags);
	fb_perm = new_fb;
	mmio_perm = new_mmio;
	old_top = fb_early_top;
	old_bot = fb_early_bot;
	old_mmio = mmio_early;
	fb_early_top = NULL;
	fb_early_bot = NULL;
	mmio_early = NULL;
	atom_use_perm = true;
	if (!atom_early_active) {
		atom_clear_screen();
		__atom_dsi_flush_locked();
	}
	raw_spin_unlock_irqrestore(&atom_con_lock, flags);

	if (old_top)
		early_iounmap(old_top, ATOM_EARLY_TOP_SIZE);
	if (old_bot)
		early_iounmap(old_bot, ATOM_EARLY_BOT_SIZE);
	if (old_mmio)
		early_iounmap(old_mmio, ATOM_MMIO_SIZE);

	if (!atom_early_active)
		register_console(&atom_dsi_console);

	return 0;
}
arch_initcall(atom_dsi_con_upgrade);

