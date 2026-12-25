/* The EIP-130 driver against an engine made of software, with faults on demand. */
#ifndef FAKE_H
#define FAKE_H
#ifndef __ASSEMBLY__
#include <crypto/engine.h>
#include <linux/clk.h>
#include <linux/dma-mapping.h>
#include <linux/firmware.h>
#include <linux/interrupt.h>
#include <linux/io.h>
#include <linux/iopoll.h>
#include <linux/miscdevice.h>
#include <linux/platform_device.h>
#include <linux/reset.h>
u32 fk_read(const volatile void __iomem *p);
void fk_write(u32 v, volatile void __iomem *p);
void __iomem *fk_regs(void);
int fk_irq(struct device *dev, irq_handler_t h, void *data);
void fk_sync(void);
int fk_reset(int assert);
void fk_clocks(int on);
int fk_firmware(const struct firmware **fw);
int fk_misc(struct miscdevice *m);
int fk_alg(struct skcipher_engine_alg *a);
void fk_unalg(struct skcipher_engine_alg *a);
void fk_owner(dma_addr_t a, size_t n, int dir, int what);
#undef readl
#undef writel
#undef readl_relaxed
#undef writel_relaxed
#undef readq_relaxed
#undef writeq_relaxed
#define readl fk_read
#define writel fk_write
#define readl_relaxed fk_read
#define writel_relaxed fk_write
#define readq_relaxed(p) ({ const volatile void __iomem *_p = (p); u64 _l = fk_read(_p); _l | (u64)fk_read(_p + 4) << 32; })
#define writeq_relaxed(v, p) do { u64 _v = (v); volatile void __iomem *_p = (p); fk_write((u32)_v, _p); fk_write(_v >> 32, _p + 4); } while (0)
#define devm_platform_ioremap_resource(d, n) fk_regs()
#define platform_get_irq(d, n) 77
#define devm_request_irq(d, i, h, f, n, x) fk_irq(d, h, x)
#define synchronize_irq(i) fk_sync()
#define devm_clk_bulk_get(d, n, c) 0
#define clk_bulk_prepare_enable(n, c) (fk_clocks(1), 0)
#define clk_bulk_disable_unprepare(n, c) fk_clocks(0)
#define devm_reset_control_bulk_get_exclusive(d, n, r) 0
#define reset_control_bulk_assert(n, r) fk_reset(1)
#define reset_control_bulk_deassert(n, r) fk_reset(0)
#define firmware_request_nowarn(f, n, d) fk_firmware(f)
#define release_firmware(f) do { (void)(f); } while (0)
#define misc_register fk_misc
#define crypto_engine_register_skcipher fk_alg
#define crypto_engine_unregister_skcipher fk_unalg
#undef dma_map_single
#undef dma_unmap_single
#define dma_map_single(d, p, n, dir) ({ dma_addr_t _a = dma_map_single_attrs(d, p, n, dir, 0); fk_owner(_a, n, dir, 0); _a; })
#define dma_unmap_single(d, a, n, dir) do { fk_owner(a, n, dir, 3); dma_unmap_single_attrs(d, a, n, dir, 0); } while (0)
#define dma_sync_single_for_device(d, a, n, dir) do { fk_owner(a, n, dir, 1); (dma_sync_single_for_device)(d, a, n, dir); } while (0)
#define dma_sync_single_for_cpu(d, a, n, dir) do { fk_owner(a, n, dir, 2); (dma_sync_single_for_cpu)(d, a, n, dir); } while (0)
#endif
#endif
