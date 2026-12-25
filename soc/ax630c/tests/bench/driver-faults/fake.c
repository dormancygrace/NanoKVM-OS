// SPDX-License-Identifier: GPL-2.0-only
#include <crypto/engine.h>
#include <crypto/skcipher.h>
#include <linux/clk.h>
#include <linux/delay.h>
#include <linux/dma-mapping.h>
#include <linux/firmware.h>
#include <linux/hrtimer.h>
#include <linux/interrupt.h>
#include <linux/kthread.h>
#include <linux/miscdevice.h>
#include <linux/module.h>
#include <linux/platform_device.h>
#include <linux/reset.h>
#include "axera-eip130.h"

#pragma clang diagnostic ignored "-Wmissing-prototypes"
#define SAY(f, ...) pr_info("FAKE " f "\n", ##__VA_ARGS__)
#define BAD(f, ...) pr_err("FAKE BAD " f "\n", ##__VA_ARGS__)
static u32 regs[0x18000 / 4];
static u32 mbox, raw, enabled, module_status = BIT(9) | BIT(22) | BIT(23);
static DEFINE_RAW_SPINLOCK(state);
static DEFINE_RAW_SPINLOCK(irq_line);
static irq_handler_t handler;
static void *handler_data;
static bool clocks;
static int drop, fw_delay = 300, misc_delay, misc_fails, alg_fails_at = -1, algs, alg_fake, recoveries, dead_reads;
module_param(drop, int, 0644);
module_param(recoveries, int, 0444);
static struct { dma_addr_t a; size_t n; int dir; u8 dev[2048]; } maps[16];

void fk_owner(dma_addr_t a, size_t n, int dir, int what)
{
	unsigned long f; int i; size_t b;
	raw_spin_lock_irqsave(&state, f);
	for (i = 0; i < 16; i++)
		if (what ? maps[i].n && a >= maps[i].a && a + n <= maps[i].a + maps[i].n : !maps[i].n)
			break;
	if (i == 16) BAD("no mapping for %pad", &a);
	else if (what == 0) { maps[i].a = a; maps[i].n = n; maps[i].dir = dir; memset(maps[i].dev, 1, sizeof(maps[i].dev)); }
	else if (what == 3) maps[i].n = 0;
	else {
		if (dir != maps[i].dir) BAD("sync with direction %d of a mapping with %d", dir, maps[i].dir);
		for (b = (a - maps[i].a) / 64; b < DIV_ROUND_UP(a - maps[i].a + n, 64); b++) maps[i].dev[b] = what == 1;
	}
	raw_spin_unlock_irqrestore(&state, f);
}

static void dma(const char *what, dma_addr_t a, size_t n, bool writes)
{
	int i; size_t b;
	if (!n) return;
	for (i = 0; i < 16; i++)
		if (maps[i].n && a >= maps[i].a && a + n <= maps[i].a + maps[i].n) break;
	if (i == 16) { BAD("%s: DMA to %pad outside of the mappings", what, &a); return; }
	if (maps[i].dir == (writes ? DMA_TO_DEVICE : DMA_FROM_DEVICE))
		BAD("%s: the engine %s a mapping with direction %d", what, writes ? "writes" : "reads", maps[i].dir);
	for (b = (a - maps[i].a) / 64; b < DIV_ROUND_UP(a - maps[i].a + n, 64); b++)
		if (!maps[i].dev[b]) { BAD("%s: the CPU owns the memory (%s)", what, writes ? "write" : "read"); break; }
}

static void answer(struct work_struct *w)
{
	unsigned int box; unsigned long f;
	usleep_range(20, 60);
	for (box = 2; box <= 4; box++) {
		u32 *m = regs + AX_MBOX(box) / 4, op;
		raw_spin_lock_irqsave(&irq_line, f);
		raw_spin_lock(&state);
		if (!(mbox & MBOX_IN(box)) || mbox & MBOX_OUT(box)) { raw_spin_unlock(&state); raw_spin_unlock_irqrestore(&irq_line, f); continue; }
		if (drop > 0) { drop--; SAY("token of mailbox %u lost", box); mbox &= ~MBOX_IN(box); module_status |= 0; raw_spin_unlock(&state); raw_spin_unlock_irqrestore(&irq_line, f); continue; }
		op = m[0] >> 24 & 15;
		if (op == 1) { dma("cipher in", m[3], m[5], false); dma("cipher out", m[6], m[8], true); dma("aad", m[9], (m[11] >> 4 & 15) == 7 ? m[25] : 0, false); }
		if (op == 2) dma("hash in", m[3], m[5], false);
		if (op == 4 && !(m[0] >> 28)) dma("trng", m[3], m[2], true);
		m[0] &= 0xffff;
		mbox = (mbox & ~MBOX_IN(box)) | MBOX_OUT(box);
		raw |= IRQ_OUT(box);
		raw_spin_unlock(&state);
		if (raw & enabled && handler) handler(77, handler_data);
		raw_spin_unlock_irqrestore(&irq_line, f);
	}
	if (mbox & 0x1110 & ~(mbox >> 1)) schedule_work(w);
}
static DECLARE_WORK(answering, answer);

static void alive(u32 o)
{
	if (!clocks && !dead_reads++) { BAD("register %x without clocks", o); dump_stack(); }
}
u32 fk_read(const volatile void __iomem *p)
{
	u32 o = (u8 *)p - (u8 *)regs, v; unsigned long f;
	alive(o);
	raw_spin_lock_irqsave(&state, f);
	v = o == MBOX_CTRL ? mbox : o == AIC_RAW ? raw : o == AIC_ENABLED ? raw & enabled : o == MODULE_STATUS ? module_status : regs[o / 4];
	raw_spin_unlock_irqrestore(&state, f);
	return v;
}
void fk_write(u32 v, volatile void __iomem *p)
{
	u32 o = (u8 *)p - (u8 *)regs, b; unsigned long f;
	alive(o);
	raw_spin_lock_irqsave(&state, f);
	switch (o) {
	case MBOX_CTRL:
		for (b = 1; b <= 4; b++) {
			if (v & MBOX_LINK(b)) mbox |= MBOX_LINK(b);
			if (v & MBOX_UNLINK(b)) mbox &= ~MBOX_LINK(b);
			if (v & MBOX_OUT(b)) mbox &= ~MBOX_OUT(b);
			if (v & MBOX_IN(b) && b > 1) { if (!(mbox & MBOX_LINK(b))) BAD("mailbox %u not linked", b); mbox |= MBOX_IN(b); }
		}
		break;
	case AIC_ENABLE: enabled = v; break;
	case AIC_ENABLE_SET: enabled |= v; break;
	case AIC_ENABLE_CLR: enabled &= ~v; break;
	case AIC_ACK: raw &= ~v; break;
	case MODULE_STATUS: module_status |= BIT(20) | BIT(22) | BIT(23); break;
	default: regs[o / 4] = v;
	}
	raw_spin_unlock_irqrestore(&state, f);
	if (o == MBOX_CTRL && v & 0x1110) schedule_work(&answering);
}
void __iomem *fk_regs(void) { return (void __iomem *)regs; }
static void no_irq(void *x) { unsigned long f; raw_spin_lock_irqsave(&irq_line, f); handler = NULL; raw_spin_unlock_irqrestore(&irq_line, f); }
int fk_irq(struct device *dev, irq_handler_t h, void *data) { handler_data = data; handler = h; return devm_add_action(dev, no_irq, NULL); }
void fk_sync(void) { unsigned long f; raw_spin_lock_irqsave(&irq_line, f); raw_spin_unlock_irqrestore(&irq_line, f); }
int fk_reset(int assert) { if (!clocks) BAD("reset without clocks"); mbox = raw = enabled = 0; module_status = BIT(9); if (assert) recoveries++; return 0; }
void fk_clocks(int on) { clocks = on; dead_reads = 0; }
int fk_firmware(const struct firmware **fw)
{
	static u8 bytes[1024]; static struct firmware f = { .size = sizeof(bytes), .data = bytes };
	SAY("the recovery reads the firmware"); msleep(fw_delay); *fw = &f; return 0;
}
int fk_misc(struct miscdevice *m) { SAY("misc_register"); msleep(misc_delay); return misc_fails ? -EBUSY : misc_register(m); }

static void lose_one(void)
{
	struct crypto_skcipher *t = crypto_alloc_skcipher("axera-eip130-ecb", 0, 0);
	struct skcipher_request *r; struct scatterlist sg; u8 *b; DECLARE_CRYPTO_WAIT(w); int e;
	if (IS_ERR(t)) { BAD("no ecb: %ld", PTR_ERR(t)); return; }
	b = kzalloc(64, GFP_KERNEL); r = skcipher_request_alloc(t, GFP_KERNEL); sg_init_one(&sg, b, 64);
	crypto_skcipher_setkey(t, b, 16);
	skcipher_request_set_callback(r, CRYPTO_TFM_REQ_MAY_BACKLOG, crypto_req_done, &w);
	skcipher_request_set_crypt(r, &sg, &sg, 64, NULL);
	e = crypto_wait_req(crypto_skcipher_encrypt(r), &w); SAY("a request before the loss: %d", e);
	drop = 1; e = crypto_wait_req(crypto_skcipher_encrypt(r), &w); SAY("the lost request: %d", e);
	skcipher_request_free(r); crypto_free_skcipher(t); kfree(b);
}
int fk_alg(struct skcipher_engine_alg *a)
{
	if (algs++ == alg_fails_at) { lose_one(); return -ENOMEM; }
	return alg_fake ? 0 : crypto_engine_register_skcipher(a);
}
void fk_unalg(struct skcipher_engine_alg *a) { crypto_engine_unregister_skcipher(a); }

static struct platform_device *device(int id)
{
	struct platform_device_info i = { .name = "axera-eip130", .id = id, .dma_mask = DMA_BIT_MASK(32) };
	algs = 0; module_status = BIT(9) | BIT(22) | BIT(23); mbox = raw = enabled = 0;
	return platform_device_register_full(&i);
}
static int __init run(void)
{
	struct platform_device *p;
	SAY("== 1 a later registration fails with a recovery pending");
	alg_fails_at = 2; p = device(1); SAY("bound: %d", !!p->dev.driver); msleep(800); platform_device_unregister(p); msleep(300);
	SAY("== 2 the TRNG times out, the device is not registered");
	alg_fails_at = -1; alg_fake = 1; drop = 1; misc_fails = 1; misc_delay = 100; p = device(2); SAY("bound: %d", !!p->dev.driver); msleep(1500);
	SAY("== 3 the TRNG times out, the device is registered");
	alg_fake = 0; drop = 1; misc_fails = 0; p = device(3); SAY("bound: %d", !!p->dev.driver); msleep(1500);
	SAY("== resets %d", recoveries);
	return 0;
}
late_initcall(run);
