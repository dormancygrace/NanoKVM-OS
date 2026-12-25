// SPDX-License-Identifier: GPL-2.0-only
/* CV181x DDR bandwidth and latency by AXI port, from the monitors in front of the DDR
 * controller.
 *
 * Six ports (video capture, video offline processing, CPU, TPU, video codec,
 * high-speed peripherals) each have a write and a read monitor, 0x80 apart.
 * Writing 0x40004 then 0x40000 to a monitor's control register latches its
 * counters and restarts them (register layout: Sophgo osdrv
 * interdrv/mon/hal/cv181x/mon_platform.c): clock cycles, bytes, requests and
 * the cycles the requests waited, added up. The counters are 32 bits wide and
 * DDR moves a few GB/s, so they are latched every 500 ms into 64-bit totals.
 * Sampling starts with the first read of /proc/ddr_bandwidth or
 * /proc/ddr_latency; both show the same totals:
 *
 *   elapsed_ns N
 *   PORT READ_BYTES WRITE_BYTES
 *
 *   elapsed_ns N
 *   cycles N
 *   PORT READ_REQUESTS READ_WAIT_CYCLES WRITE_REQUESTS WRITE_WAIT_CYCLES
 *
 * Two reads give MB/s and the average latency per port.
 */
#include <linux/io.h>
#include <linux/ktime.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/of.h>
#include <linux/of_address.h>
#include <linux/platform_device.h>
#include <linux/proc_fs.h>
#include <linux/seq_file.h>
#include <linux/workqueue.h>

#define PORTS 6
#define MONITOR_WRITE(port) ((port) * 0x100)
#define MONITOR_READ(port) ((port) * 0x100 + 0x80)
#define CYCLE_COUNT 0x24
#define REQUEST_COUNT 0x28
#define BYTE_COUNT 0x2c
#define WAIT_COUNT 0x34
#define INPUT_SELECT 0x01000100
#define SNAPSHOT_LATCH 0x40004
#define SNAPSHOT_RESTART 0x40000
/* ddr_top: clock gate enable of the AXI monitors (bit 8). */
#define AXI_CLOCK_GATE 0x14
#define AXIMON_CLOCK BIT(8)
#define PERIOD_MS 500

static const char *const port_names[PORTS] = {
	"vip_rt", "vip_off", "cpu", "tpu", "vc", "hsperi",
};

struct aximon_total {
	u64 bytes;
	u64 requests;
	u64 wait_cycles;
};

struct aximon {
	void __iomem *regs;
	struct delayed_work work;
	struct mutex lock;
	bool sampling;
	ktime_t last;
	u64 elapsed_ns;
	u64 cycles;
	struct aximon_total read[PORTS];
	struct aximon_total write[PORTS];
};

static struct aximon *aximon;

static void aximon_latch(struct aximon *m, unsigned int offset)
{
	writel(SNAPSHOT_LATCH, m->regs + offset);
	writel(SNAPSHOT_RESTART, m->regs + offset);
}

static void aximon_add(struct aximon *m, struct aximon_total *t, unsigned int offset)
{
	t->bytes += readl(m->regs + offset + BYTE_COUNT);
	t->requests += readl(m->regs + offset + REQUEST_COUNT);
	t->wait_cycles += readl(m->regs + offset + WAIT_COUNT);
}

/* Latch every monitor and add the counts since the previous latch. */
static void aximon_sample(struct aximon *m, bool count)
{
	ktime_t now;
	int port;

	for (port = 0; port < PORTS; port++) {
		aximon_latch(m, MONITOR_WRITE(port));
		aximon_latch(m, MONITOR_READ(port));
	}
	now = ktime_get();
	if (count) {
		m->elapsed_ns += ktime_to_ns(ktime_sub(now, m->last));
		m->cycles += readl(m->regs + MONITOR_WRITE(0) + CYCLE_COUNT);
		for (port = 0; port < PORTS; port++) {
			aximon_add(m, &m->write[port], MONITOR_WRITE(port));
			aximon_add(m, &m->read[port], MONITOR_READ(port));
		}
	}
	m->last = now;
}

static void aximon_work(struct work_struct *work)
{
	struct aximon *m = container_of(to_delayed_work(work), struct aximon, work);

	mutex_lock(&m->lock);
	aximon_sample(m, true);
	mutex_unlock(&m->lock);
	schedule_delayed_work(&m->work, msecs_to_jiffies(PERIOD_MS));
}

/* The totals up to now; the first call starts the sampling. */
static void aximon_update(struct aximon *m)
{
	if (!m->sampling) {
		m->sampling = true;
		aximon_sample(m, false);
		schedule_delayed_work(&m->work, msecs_to_jiffies(PERIOD_MS));
	} else {
		aximon_sample(m, true);
	}
}

static int aximon_bandwidth_show(struct seq_file *s, void *unused)
{
	struct aximon *m = aximon;
	int port;

	mutex_lock(&m->lock);
	aximon_update(m);
	seq_printf(s, "elapsed_ns %llu\n", m->elapsed_ns);
	for (port = 0; port < PORTS; port++)
		seq_printf(s, "%s %llu %llu\n", port_names[port], m->read[port].bytes, m->write[port].bytes);
	mutex_unlock(&m->lock);
	return 0;
}

static int aximon_latency_show(struct seq_file *s, void *unused)
{
	struct aximon *m = aximon;
	int port;

	mutex_lock(&m->lock);
	aximon_update(m);
	seq_printf(s, "elapsed_ns %llu\ncycles %llu\n", m->elapsed_ns, m->cycles);
	for (port = 0; port < PORTS; port++)
		seq_printf(s, "%s %llu %llu %llu %llu\n", port_names[port],
			   m->read[port].requests, m->read[port].wait_cycles,
			   m->write[port].requests, m->write[port].wait_cycles);
	mutex_unlock(&m->lock);
	return 0;
}

static int aximon_probe(struct platform_device *pdev)
{
	struct proc_dir_entry *bandwidth;
	struct aximon *m;
	void __iomem *top;
	int port;

	if (aximon)
		return -EBUSY;
	m = devm_kzalloc(&pdev->dev, sizeof(*m), GFP_KERNEL);
	if (!m)
		return -ENOMEM;
	m->regs = devm_platform_ioremap_resource(pdev, 0);
	if (IS_ERR(m->regs))
		return PTR_ERR(m->regs);
	/* ddr_top is shared with the DDR setup; map it without claiming it. */
	top = of_iomap(pdev->dev.of_node, 1);
	if (!top)
		return -ENOMEM;
	writel(readl(top + AXI_CLOCK_GATE) | AXIMON_CLOCK, top + AXI_CLOCK_GATE);
	iounmap(top);
	for (port = 0; port < PORTS; port++) {
		writel(INPUT_SELECT, m->regs + MONITOR_WRITE(port));
		writel(INPUT_SELECT, m->regs + MONITOR_READ(port));
	}
	mutex_init(&m->lock);
	INIT_DELAYED_WORK(&m->work, aximon_work);
	platform_set_drvdata(pdev, m);
	aximon = m;
	bandwidth = proc_create_single("ddr_bandwidth", 0444, NULL, aximon_bandwidth_show);
	if (!bandwidth || !proc_create_single("ddr_latency", 0444, NULL, aximon_latency_show)) {
		proc_remove(bandwidth);
		cancel_delayed_work_sync(&m->work);
		aximon = NULL;
		return -ENOMEM;
	}
	return 0;
}

static void aximon_remove(struct platform_device *pdev)
{
	struct aximon *m = platform_get_drvdata(pdev);

	remove_proc_entry("ddr_latency", NULL);
	remove_proc_entry("ddr_bandwidth", NULL);
	cancel_delayed_work_sync(&m->work);
	aximon = NULL;
}

static const struct of_device_id aximon_of_match[] = {
	{ .compatible = "nanokvm,cv181x-aximon" },
	{ }
};
MODULE_DEVICE_TABLE(of, aximon_of_match);

static struct platform_driver aximon_driver = {
	.probe = aximon_probe,
	.remove = aximon_remove,
	.driver = {
		.name = "cv181x-aximon",
		.of_match_table = aximon_of_match,
	},
};
module_platform_driver(aximon_driver);

MODULE_DESCRIPTION("CV181x DDR bandwidth and latency by AXI port");
MODULE_LICENSE("GPL");
