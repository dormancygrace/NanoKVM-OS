// SPDX-License-Identifier: GPL-2.0-only
#include <crypto/engine.h>
#include <crypto/aead.h>
#include <crypto/aes.h>
#include <crypto/utils.h>
#include <linux/random.h>
#include <linux/unaligned.h>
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
static int skip; module_param(skip, int, 0444);
static int drop, fw_delay = 300, misc_delay, misc_fails, alg_fails_at = -1, algs, alg_fake, recoveries, dead_reads;
module_param(drop, int, 0644);
module_param(recoveries, int, 0444);
static struct { dma_addr_t a; size_t n; int dir, id; u8 dev[2048]; } maps[16];
static int this_device, peer_boxes, peer_count; /* the other user poisons the engine right after that many answers were taken from the boxes */
static bool peer_met;

void fk_owner(dma_addr_t a, size_t n, int dir, int what)
{
	unsigned long f; int i; size_t b;
	raw_spin_lock_irqsave(&state, f);
	for (i = 0; i < 16; i++)
		if (what ? maps[i].n && a >= maps[i].a && a + n <= maps[i].a + maps[i].n : !maps[i].n)
			break;
	if (i == 16) BAD("no mapping for %pad", &a);
	else if (what == 0) { maps[i].id = this_device; maps[i].a = a; maps[i].n = n; maps[i].dir = dir; memset(maps[i].dev, 1, sizeof(maps[i].dev)); }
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

static void gmul(u8 *x, const u8 *h)
{
	u64 z0 = 0, z1 = 0, v0 = get_unaligned_be64(h), v1 = get_unaligned_be64(h + 8), a[2] = { get_unaligned_be64(x), get_unaligned_be64(x + 8) }, m; int i;
	for (i = 0; i < 128; i++) { m = -(a[i / 64] >> (63 - i % 64) & 1); z0 ^= v0 & m; z1 ^= v1 & m; m = -(v1 & 1); v1 = v1 >> 1 | v0 << 63; v0 = v0 >> 1 ^ (m & 0xe100000000000000ULL); }
	put_unaligned_be64(z0, x); put_unaligned_be64(z1, x + 8);
}
/* What the token asks for, on the memory it names. */
static void work(u32 *t, u32 *res)
{
	static struct aes_key k; u8 key[32], iv[16], b[16], h[16] = {}, x[16] = {}, c[16]; int i; u32 n, o, len = t[2], mode = t[11] >> 4 & 15, kl = ((t[11] >> 16 & 3) + 1) * 8; bool enc = t[11] >> 15 & 1;
	u8 *in, *out, *aad;
	if ((t[0] >> 24 & 15) != 1) return;
	in = phys_to_virt(t[3]); out = phys_to_virt(t[6]);
	for (i = 0; i < 8; i++) put_unaligned_le32(t[17 + i], key + 4 * i);
	for (i = 0; i < 4; i++) put_unaligned_le32(t[13 + i], iv + 4 * i);
	if (aes_preparekey(&k, key, kl)) { BAD("key of %u", kl); return; }
	if (mode == 7) {
		aes_encrypt(&k, h, h); memcpy(c, iv, 16);
		aad = phys_to_virt(t[9]);
		for (o = 0; o < t[25]; o += 16) { crypto_xor(x, aad + o, min(16u, t[25] - o)); gmul(x, h); }
	}
	for (o = 0; o < len; o += 16) {
		n = min(16u, len - o);
		if (mode == 0) { if (enc) aes_encrypt(&k, out + o, in + o); else aes_decrypt(&k, out + o, in + o); }
		else if (mode == 1 && enc) { crypto_xor(iv, in + o, 16); aes_encrypt(&k, iv, iv); memcpy(out + o, iv, 16); }
		else if (mode == 1) { memcpy(b, in + o, 16); aes_decrypt(&k, c, b); crypto_xor(c, iv, 16); memcpy(out + o, c, 16); memcpy(iv, b, 16); }
		else {
			if (mode == 7) put_unaligned_be32(get_unaligned_be32(iv + 12) + 1, iv + 12);
			aes_encrypt(&k, b, iv);
			if (mode == 2) put_unaligned_be32(get_unaligned_be32(iv + 12) + 1, iv + 12);
			for (i = 0; i < n; i++) out[o + i] = in[o + i] ^ b[i];
			if (mode == 7) { crypto_xor(x, enc ? out + o : in + o, n); gmul(x, h); }
		}
	}
	if (mode == 7) {
		put_unaligned_be64((u64)t[25] * 8, b); put_unaligned_be64((u64)len * 8, b + 8); crypto_xor(x, b, 16); gmul(x, h);
		aes_encrypt(&k, b, c); crypto_xor(x, b, 16);
		for (i = 0; i < 4; i++) res[6 + i] = get_unaligned_le32(x + 4 * i);
	}
}

static void answer(struct work_struct *w)
{
	unsigned int box; unsigned long f;
	/* an answer from before its interrupt was enabled */
	raw_spin_lock_irqsave(&irq_line, f); if (raw & enabled && handler) handler(77, handler_data); raw_spin_unlock_irqrestore(&irq_line, f);
	usleep_range(20, 60);
	for (box = 2; box <= 4; box++) {
		u32 *m = regs + AX_MBOX(box) / 4, op, token[64], res[16] = {}; bool todo;
		raw_spin_lock_irqsave(&state, f); todo = mbox & MBOX_IN(box) && !(mbox & MBOX_OUT(box)); memcpy(token, m, sizeof(token)); raw_spin_unlock_irqrestore(&state, f);
		if (todo) work(token, res);
		raw_spin_lock_irqsave(&irq_line, f);
		raw_spin_lock(&state);
		if (!todo) { /* a doorbell since then waits for the next round */ raw_spin_unlock(&state); raw_spin_unlock_irqrestore(&irq_line, f); continue; }
		if (drop > 0) { drop--; SAY("token of mailbox %u lost", box); mbox &= ~MBOX_IN(box); module_status |= 0; raw_spin_unlock(&state); raw_spin_unlock_irqrestore(&irq_line, f); continue; }
		op = m[0] >> 24 & 15;
		if (op == 1) { dma("cipher in", m[3], m[5], false); dma("cipher out", m[6], m[8], true); dma("aad", m[9], (m[11] >> 4 & 15) == 7 ? m[25] : 0, false); }
		if (op == 2) dma("hash in", m[3], m[5], false);
		if (op == 4 && !(m[0] >> 28)) dma("trng", m[3], m[2], true);
		m[0] &= 0xffff; if (op == 1) memcpy(m + 2, res + 2, 32);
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
	if (o == MBOX_CTRL && peer_count && v & peer_boxes && !--peer_count) { peer_met = true; ax_poison(handler_data); }
	if ((o == MBOX_CTRL && v & 0x1110) || o == AIC_ENABLE_SET) schedule_work(&answering);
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

static void cut_up(struct scatterlist *sg, u8 *p, u32 n)
{
	int i, k = 1 + get_random_u32_below(7); u32 l;
	sg_init_table(sg, 8);
	for (i = 0; i < k; i++) { l = i == k - 1 ? n : get_random_u32_below(n / 2 + 1); if (!l && i < k - 1) { k = i + 1 < k ? k : k; l = n ? 1 : 0; } if (l >= n) { l = n; k = i + 1; } sg_set_buf(sg + i, p, l); p += l; n -= l; if (!n) break; }
	sg_mark_end(sg + i);
}
static int go(struct crypto_aead *t, bool enc, u8 *src, u8 *dst, u32 al, u32 cl, const u8 *iv0)
{
	struct scatterlist s[8], d[8]; struct aead_request *r = aead_request_alloc(t, GFP_KERNEL); DECLARE_CRYPTO_WAIT(w); u8 iv[16]; int e; u32 tag = crypto_aead_authsize(t), room = al + cl + (enc ? tag : 0);
	memcpy(iv, iv0, 16); cut_up(s, src, max(room, al + cl)); if (src != dst) cut_up(d, dst, room);
	aead_request_set_callback(r, CRYPTO_TFM_REQ_MAY_BACKLOG, crypto_req_done, &w);
	aead_request_set_ad(r, al); aead_request_set_crypt(r, s, src == dst ? s : d, cl, iv);
	e = crypto_wait_req(enc ? crypto_aead_encrypt(r) : crypto_aead_decrypt(r), &w);
	aead_request_free(r); return e;
}
static void aeads(void)
{
	static const char *const n[] = { "gcm(aes)", "ccm(aes)" }; u8 *a = NULL, *b = kmalloc(80000, GFP_KERNEL), *c = kmalloc(80000, GFP_KERNEL), *p = kmalloc(80000, GFP_KERNEL), key[32], iv[16]; int k, i, bad, e1, e2;
	kvfree(a); a = kmalloc(80000, GFP_KERNEL);
	for (k = 0; k < 2; k++) {
		struct crypto_aead *hw = crypto_alloc_aead(n[k], 0, 0), *sw = crypto_alloc_aead(n[k], 0, CRYPTO_ALG_ASYNC);
		if (IS_ERR(hw) || IS_ERR(sw)) { BAD("no %s: %ld %ld", n[k], PTR_ERR(hw), PTR_ERR(sw)); continue; }
		SAY("%s: %s against %s", n[k], crypto_aead_driver_name(hw), crypto_aead_driver_name(sw));
		for (bad = i = 0; i < 400; i++) {
			u32 kl = 16 + 8 * get_random_u32_below(3), al = get_random_u32_below(i % 5 ? 65 : 100), cl = i < 100 ? get_random_u32_below(300) : i % 2 ? 16 * get_random_u32_below(4000) : get_random_u32_below(70000), tag = i % 3 ? 16 : k ? 4 + 2 * get_random_u32_below(7) : 12 + get_random_u32_below(5); bool same = i & 1;
			get_random_bytes(key, 32); get_random_bytes(iv, 16); if (k) iv[0] = i % 2 ? 3 : 2 + get_random_u32_below(6); get_random_bytes(p, al + cl);
			e1 = crypto_aead_setkey(hw, key, kl) ?: crypto_aead_setauthsize(hw, tag); e2 = crypto_aead_setkey(sw, key, kl) ?: crypto_aead_setauthsize(sw, tag);
			if (e1 || e2) { BAD("setkey %d %d", e1, e2); bad++; continue; }
			memset(a, 0, 80000); memset(b, 0, 80000); memcpy(a, p, al + cl); memcpy(b, p, al + cl); memset(c, 0, 80000); if (!same) memcpy(c, p, al);
			e1 = go(sw, true, a, a, al, cl, iv); e2 = go(hw, true, b, same ? b : c, al, cl, iv);
			if (e1 != e2 || (!e1 && memcmp(a, same ? b : c, al + cl + tag))) { bad++; if (bad < 6) BAD("%s seal %u+%u key %u tag %u same %d: %d %d", n[k], al, cl, kl, tag, same, e1, e2); }
			if (e1) continue;
			memcpy(b, a, al + cl + tag); memset(c, 0, 80000);
			e2 = go(hw, false, b, same ? b : c, al, cl + tag, iv);
			if (e2 || memcmp(p + al, (same ? b : c) + al, cl)) { bad++; if (bad < 6) BAD("%s open %u+%u key %u tag %u same %d: %d", n[k], al, cl, kl, tag, same, e2); }
			memcpy(b, a, al + cl + tag); b[get_random_u32_below(al + cl + tag)] ^= 4;
			e2 = go(hw, false, b, b, al, cl + tag, iv); if (e2 != -EBADMSG) { bad++; if (bad < 6) BAD("%s forged %u+%u: %d", n[k], al, cl, e2); }
		}
		SAY("%s: %d cases, %d wrong", n[k], i, bad);
		drop = 1; memset(b, 0, 80000); SAY("a message whose first token is lost: %d", go(hw, true, b, b, 32, 60000, iv));
		memset(a, 0, 80000); go(sw, true, a, a, 32, 60000, iv); SAY("same as software: %d", !memcmp(a, b, 60048)); msleep(800);
		SAY("after the recovery: %d", (memset(b, 0, 80000), go(hw, true, b, b, 32, 60000, iv))); SAY("same as software: %d", !memcmp(a, b, 60048));
		crypto_free_aead(hw); crypto_free_aead(sw);
	}
	kfree(a); kfree(b); kfree(c); kfree(p);
}

/* A request returned: whatever it read has to be the CPU's. */
static void owned(const char *what, int e, bool same)
{
	int i, b, dev = 0; unsigned long f;
	raw_spin_lock_irqsave(&state, f);
	for (i = 0; i < 16; i++) if (maps[i].n && maps[i].id == this_device && maps[i].dir != DMA_FROM_DEVICE) for (b = 0; b < DIV_ROUND_UP(maps[i].n, 64); b++) dev += maps[i].dev[b];
	raw_spin_unlock_irqrestore(&state, f);
	if (!peer_met || e || !same || dev) BAD("%s, the peer's failure %s: %d, right %d, lines still the engine's %d", what, peer_met ? "met" : "not met", e, same, dev);
	else SAY("%s, the peer fails after the answer: 0, right, all buffers the CPU's", what);
	peer_met = false; msleep(800); ((struct ax_dev *)handler_data)->recoveries = 0;
}
static void peers(void)
{
	static const char *const n[] = { "gcm(aes)", "ccm(aes)" }; u8 *a = kzalloc(8192, GFP_KERNEL), *b = kzalloc(8192, GFP_KERNEL), iv[16] = { 3 }, key[16] = { 1 }; int k, e; struct crypto_skcipher *t; struct skcipher_request *r; struct scatterlist sg; DECLARE_CRYPTO_WAIT(w); struct aes_enckey ek; bool same;
	((struct ax_dev *)handler_data)->recoveries = 0;
	for (k = 0; k < 2; k++) {
		struct crypto_aead *hw = crypto_alloc_aead(n[k], 0, 0), *sw = crypto_alloc_aead(n[k], 0, CRYPTO_ALG_ASYNC);
		crypto_aead_setkey(hw, key, 16); crypto_aead_setkey(sw, key, 16); crypto_aead_setauthsize(hw, 16); crypto_aead_setauthsize(sw, 16);
		memset(a, 5, 8192); memset(b, 5, 8192); go(sw, true, a, a, 32, 4096, iv);
		peer_boxes = MBOX_OUT(3) | MBOX_OUT(4); peer_count = k ? 2 : 1; e = go(hw, true, b, b, 32, 4096, iv); owned(k ? "programs' mailboxes, CCM seal" : "programs' mailboxes, GCM seal", e, !memcmp(a, b, 4144));
		memcpy(b, a, 8192); memset(a, 5, 8192); peer_count = 2; e = go(hw, false, b, b, 32, 4112, iv); owned(k ? "programs' mailboxes, CCM open" : "programs' mailboxes, GCM open", e, !memcmp(a, b, 4128));
		crypto_free_aead(hw); crypto_free_aead(sw);
	}
	t = crypto_alloc_skcipher("axera-eip130-ecb", 0, 0); r = skcipher_request_alloc(t, GFP_KERNEL); memset(b, 5, 4096); sg_init_one(&sg, b, 4096); crypto_skcipher_setkey(t, key, 16);
	skcipher_request_set_callback(r, CRYPTO_TFM_REQ_MAY_BACKLOG, crypto_req_done, &w); skcipher_request_set_crypt(r, &sg, &sg, 4096, NULL);
	aes_prepareenckey(&ek, key, 16); memset(a, 5, 16); aes_encrypt(&ek, a, a); peer_boxes = MBOX_OUT(2); peer_count = 1; e = crypto_wait_req(crypto_skcipher_encrypt(r), &w);
	same = !memcmp(a, b, 16) && !memcmp(a, b + 4080, 16); owned("the kernel's mailbox, ECB", e, same);
	/* one of two pieces: the first is right, the second finds the engine out of use */
	{ struct crypto_aead *hw = crypto_alloc_aead("ccm(aes)", 0, 0); struct crypto_aead *sw = crypto_alloc_aead("ccm(aes)", 0, CRYPTO_ALG_ASYNC); u8 *c = kzalloc(20000, GFP_KERNEL), *d = kzalloc(20000, GFP_KERNEL); crypto_aead_setkey(hw, key, 16); crypto_aead_setauthsize(hw, 16); crypto_aead_setkey(sw, key, 16); crypto_aead_setauthsize(sw, 16); go(sw, true, d, d, 32, 16384 + 1030, iv);
	  peer_boxes = MBOX_OUT(3) | MBOX_OUT(4); peer_count = 2; e = go(hw, true, c, c, 32, 16384 + 1030, iv); SAY("a message whose second piece meets it: %d, right %d", e, !memcmp(c, d, 32 + 16384 + 1030 + 16)); kfree(d); crypto_free_aead(sw); peer_met = false; msleep(800); crypto_free_aead(hw); kfree(c); }
	skcipher_request_free(r); crypto_free_skcipher(t); kfree(a); kfree(b);
}

static struct platform_device *device(int id)
{
	struct platform_device_info i = { .name = "axera-eip130", .id = id, .dma_mask = DMA_BIT_MASK(32) };
	this_device = id; algs = 0; module_status = BIT(9) | BIT(22) | BIT(23); mbox = raw = enabled = 0;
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
	SAY("== 5 the peer fails between an answer and the hand-over"); peers();
	SAY("== 4 the AEADs"); if (!skip) aeads();
	SAY("== resets %d", recoveries);
	return 0;
}
late_initcall(run);
