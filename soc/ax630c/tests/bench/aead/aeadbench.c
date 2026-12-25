// SPDX-License-Identifier: GPL-2.0-only
/* The AEADs of SMB 3.1.1: the engine's against the generic ones, results and time. Loading fails with EAGAIN: it leaves nothing. */
#include <crypto/aead.h>
#include <linux/ktime.h>
#include <linux/module.h>
#include <linux/scatterlist.h>
#include <linux/slab.h>

static int seconds;	/* not 0: only opens messages of 1 MiB for so long, for the load of the CPU */
module_param(seconds, int, 0);
static int software;	/* and with the generic implementation */
module_param(software, int, 0);
static int which;	/* 0 GCM, 1 CCM */
module_param(which, int, 0);
static const char *const algs[] = {"gcm(aes)", "ccm(aes)"};
#define MESSAGE SZ_1M
static struct page *pages[2][MESSAGE / PAGE_SIZE];
static u8 *aad[2], *tag[2], iv0[16];	/* what a scatterlist names must come from kmalloc() */

static int crypt(struct crypto_aead *t, int set, int size, bool encrypt)
{
	struct scatterlist *sg = kmalloc_array(DIV_ROUND_UP(size, PAGE_SIZE) + 2, sizeof(*sg), GFP_KERNEL);
	struct aead_request *r = aead_request_alloc(t, GFP_KERNEL);
	DECLARE_CRYPTO_WAIT(wait);
	int i, n = DIV_ROUND_UP(size, PAGE_SIZE), e;
	u8 iv[16];

	memcpy(iv, iv0, 16);
	sg_init_table(sg, n + 2);
	sg_set_buf(sg, aad[set], 32);
	for (i = 0; i < n; i++)
		sg_set_page(sg + 1 + i, pages[set][i], min_t(int, PAGE_SIZE, size - i * PAGE_SIZE), 0);
	sg_set_buf(sg + n + 1, tag[set], 16);
	aead_request_set_callback(r, CRYPTO_TFM_REQ_MAY_BACKLOG, crypto_req_done, &wait);
	aead_request_set_ad(r, 32);
	aead_request_set_crypt(r, sg, sg, size + (encrypt ? 0 : 16), iv);
	e = crypto_wait_req(encrypt ? crypto_aead_encrypt(r) : crypto_aead_decrypt(r), &wait);
	aead_request_free(r);
	kfree(sg);
	return e;
}

static int differs(int size)
{
	int i, at;

	for (i = 0, at = 0; at < size; i++, at += PAGE_SIZE)
		if (memcmp(page_address(pages[0][i]), page_address(pages[1][i]), min_t(int, PAGE_SIZE, size - at)))
			return 1;
	return memcmp(tag[0], tag[1], 16);
}

static int __init bench_init(void)
{
	static const int sizes[] = {1024, 2048, 3000, 4096, 8192, 16384, 65536, 65616, 262144, 1048576};
	static const u8 key[16] = "0123456789abcde";
	int a, s, i, set, e[4], rounds;

	for (set = 0; set < 2; set++) {
		aad[set] = kzalloc(32, GFP_KERNEL);
		tag[set] = kzalloc(16, GFP_KERNEL);
		if (!aad[set] || !tag[set])
			goto out;
		for (i = 0; i < MESSAGE / PAGE_SIZE; i++) {
			pages[set][i] = alloc_page(GFP_KERNEL | __GFP_ZERO);
			if (!pages[set][i])
				goto out;
		}
	}
	iv0[0] = 3;
	for (a = 0; a < 2; a++) {
		struct crypto_aead *t[2] = { crypto_alloc_aead(algs[a], 0, 0), crypto_alloc_aead(algs[a], 0, CRYPTO_ALG_ASYNC) };

		if (IS_ERR(t[0]) || IS_ERR(t[1])) { pr_info("aeadbench %s: %ld %ld\n", algs[a], PTR_ERR(t[0]), PTR_ERR(t[1])); continue; }
		for (i = 0; i < 2; i++) { crypto_aead_setkey(t[i], key, 16); crypto_aead_setauthsize(t[i], 16); }
		if (seconds) {
			u64 end, from, bytes = 0;

			if (a != which) goto next;
			i = !!software;
			e[0] = crypt(t[i], 0, MESSAGE, true); from = ktime_get_ns(); end = from + seconds * NSEC_PER_SEC;
			while (!e[0] && ktime_get_ns() < end) { /* opened and sealed: both ways count */
				e[0] = crypt(t[i], 0, MESSAGE, false) ?: crypt(t[i], 0, MESSAGE, true); bytes += 2 * MESSAGE; cond_resched();
			}
			pr_info("aeadbench %s %s: %llu MB/s, error %d\n", algs[a], crypto_aead_driver_name(t[i]), bytes * 1000 / (ktime_get_ns() - from), e[0]);
			goto next;
		}
		pr_info("aeadbench %s: %s, %s\n", algs[a], crypto_aead_driver_name(t[0]), crypto_aead_driver_name(t[1]));
		for (s = 0; s < ARRAY_SIZE(sizes); s++) {
			u64 best[4] = {~0ull, ~0ull, ~0ull, ~0ull}, from; int wrong = 0;

			rounds = 4 + 1000000 / sizes[s];
			while (rounds--) {
				for (i = 0; i < 4; i++) { /* engine seals, software seals, engine opens, software opens */
					from = ktime_get_ns(); e[i] = crypt(t[i & 1], i & 1, sizes[s], i < 2); best[i] = min(best[i], ktime_get_ns() - from);
					wrong += !!e[i];
					if (i & 1) wrong += !!differs(sizes[s]);
				}
				(*(u32 *)page_address(pages[0][0]))++; (*(u32 *)page_address(pages[1][0]))++;
				cond_resched();
			}
			pr_info("aeadbench %7d bytes: seal %8llu ns, software %8llu; open %8llu, software %8llu; %d wrong\n", sizes[s], best[0], best[1], best[2], best[3], wrong);
		}
next:
		crypto_free_aead(t[0]); crypto_free_aead(t[1]);
	}
out:
	for (set = 0; set < 2; set++) {
		kfree(aad[set]);
		kfree(tag[set]);
		for (i = 0; i < MESSAGE / PAGE_SIZE; i++)
			if (pages[set][i])
				__free_page(pages[set][i]);
	}
	return -EAGAIN;
}
module_init(bench_init);
MODULE_DESCRIPTION("AEAD timing");
MODULE_LICENSE("GPL");
