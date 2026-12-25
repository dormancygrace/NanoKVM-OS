// SPDX-License-Identifier: GPL-2.0-only
/* Times the AEADs that SMB 3.1.1 can use on a request of its size. Loading always fails with EAGAIN: it leaves nothing. */
#include <crypto/aead.h>
#include <linux/ktime.h>
#include <linux/module.h>
#include <linux/scatterlist.h>
#include <linux/slab.h>
#include <linux/sched/cputime.h>

static int sizes[] = {4096, 16384, 65536, 262144};
static char *algs[] = {"ccm(aes)", "gcm(aes)"};

static int one(const char *name, int keylen, int size)
{
	struct crypto_aead *tfm = crypto_alloc_aead(name, 0, CRYPTO_ALG_ASYNC);
	struct scatterlist *sg;
	struct aead_request *req;
	int pages = DIV_ROUND_UP(size, PAGE_SIZE), i, r = 0, rounds = 4000000 / size + 8;
	u8 key[32] = {1, 2, 3}, iv[16] = {}, *aad;
	u64 best[2] = {~0ull, ~0ull};

	if (IS_ERR(tfm)) {
		pr_info("aeadbench %s: %ld\n", name, PTR_ERR(tfm));
		return 0;
	}
	aad = kzalloc(64, GFP_KERNEL);
	sg = kcalloc(pages + 2, sizeof(*sg), GFP_KERNEL);
	req = aead_request_alloc(tfm, GFP_KERNEL);
	sg_init_table(sg, pages + 2);
	sg_set_buf(sg, aad, 32);
	for (i = 0; i < pages; i++)
		sg_set_page(sg + 1 + i, alloc_page(GFP_KERNEL | __GFP_ZERO), PAGE_SIZE, 0);
	sg_set_buf(sg + pages + 1, aad + 32, 16);
	r = crypto_aead_setkey(tfm, key, keylen) ?: crypto_aead_setauthsize(tfm, 16);
	iv[0] = 3; /* CCM: a counter of four bytes */
	for (i = 0; i < rounds * 2 && !r; i++) {
		int decrypt = i >= rounds;
		u64 t;

		aead_request_set_callback(req, 0, NULL, NULL);
		aead_request_set_ad(req, 32);
		aead_request_set_crypt(req, sg, sg, size + (decrypt ? 16 : 0), iv);
		if (decrypt) { /* make the text to open */
			aead_request_set_crypt(req, sg, sg, size, iv);
			r = crypto_aead_encrypt(req);
			aead_request_set_crypt(req, sg, sg, size + 16, iv);
		}
		if (r)
			break;
		t = ktime_get_ns();
		r = decrypt ? crypto_aead_decrypt(req) : crypto_aead_encrypt(req);
		t = ktime_get_ns() - t;
		best[decrypt] = min(best[decrypt], t);
		cond_resched();
	}
	pr_info("aeadbench %s key %d size %d: seal %llu ns, open %llu ns, error %d, %s\n", name, keylen * 8, size,
		best[0], best[1], r, crypto_tfm_alg_driver_name(crypto_aead_tfm(tfm)));
	for (i = 0; i < pages; i++)
		__free_page(sg_page(sg + 1 + i));
	kfree(aad);
	kfree(sg);
	aead_request_free(req);
	crypto_free_aead(tfm);
	return 0;
}

static int __init bench_init(void)
{
	int a, s;

	for (a = 0; a < ARRAY_SIZE(algs); a++)
		for (s = 0; s < ARRAY_SIZE(sizes); s++)
			one(algs[a], 16, sizes[s]);
	return -EAGAIN;
}
module_init(bench_init);
MODULE_DESCRIPTION("AEAD timing");
MODULE_LICENSE("GPL");
