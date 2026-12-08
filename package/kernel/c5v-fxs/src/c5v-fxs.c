// SPDX-License-Identifier: GPL-2.0-only
/*
 * TP-Link Archer C5v (EcoNet EN751221) FXS driver: Le9642 SLIC over ZSI.
 *
 * The SLIC is brought up by replaying an MPI command blob
 * (/lib/firmware/c5v-fxs.bin) that each user generates from their own
 * device's stock firmware with tools/fxs-blob. No vendor code or profile
 * data is part of this driver.
 *
 * sysfs (/sys/devices/platform/c5v-fxs/):
 *   lineN_hook   0 = on-hook, 1 = off-hook (poll()able, KOBJ_CHANGE uevent)
 *   lineN_state  write a blob section name without the line suffix,
 *                e.g. "ring" or "standby" -> section "ring0"
 *   signal       raw 4-byte signalling register (0x4F)
 *   status       init result
 */
#include <linux/delay.h>
#include <linux/dma-mapping.h>
#include <linux/kfifo.h>
#include <linux/kthread.h>
#include <linux/miscdevice.h>
#include <linux/poll.h>
#include <linux/uaccess.h>
#include <linux/firmware.h>
#include <linux/io.h>
#include <linux/unaligned.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/of.h>
#include <linux/platform_device.h>
#include <linux/workqueue.h>

#define FW_NAME		"c5v-fxs.bin"
#define NLINES		2

#define SCU_BASE	0x1FB00000
#define SCU_CHIPID	0x064
#define SCU_SLIC_SEL	0x094
#define SCU_RESET	0x834
#define PINMUX_BASE	0x1FA20000
#define PCM_BASE	0x1FBD0000
#define ZSI_BASE	0x1FBD1000

#define ZSI_CFG		0x00
#define ZSI_TX		0x04
#define ZSI_CTL		0x08
#define ZSI_RX		0x0C
#define ZSI_CLK		0x10
#define ZSI_CTL_RX_START BIT(0)
#define ZSI_CTL_TX_DONE	BIT(1)
#define ZSI_CTL_RX_RDY	BIT(2)

#define MPI_EC		0x4A
#define MPI_NOOP	0x06
#define MPI_SIG_RD	0x4F
#define MPI_ID_RD	0x73

struct pcm_ring {
	u32 *desc;
	dma_addr_t desc_dma;
	u8 *buf;
	dma_addr_t buf_dma;
	int idx;
};

struct section {
	char name[32];
	const u8 *ops;	/* first op */
	u16 nops;
};

struct c5v_fxs {
	struct platform_device *pdev;
	void __iomem *scu, *pinmux, *pcm, *zsi;
	struct mutex lock;		/* serialises ZSI transactions */
	const struct firmware *fw;
	struct section sec[16];
	int nsec;
	struct delayed_work poll;
	struct work_struct init_work;
	u8 sig[4];
	int hook[NLINES];
	int ready;
	char status[64];

	/* PCM */
	struct pcm_ring rx, tx;
	struct task_struct *pcm_task;
	struct kfifo rxq[4], txq[4];
	spinlock_t qlock;
	struct mutex rdlock, wrlock;
	wait_queue_head_t wq;
	atomic_t open[4];
	struct miscdevice misc[4];
	char misc_name[4][16];
	int pcm_minor0;
	u32 tone_hz, tone_mask, phase[4];
	int rxpeak[4];
	unsigned long rxframes, txframes, pcm_errors;
	u32 pcm_last_err;
};

static struct c5v_fxs *fxs_dev;

static int poll_ms = 20;
module_param(poll_ms, int, 0444);
MODULE_PARM_DESC(poll_ms, "hook polling interval in ms");

/* ---- ZSI bus ---------------------------------------------------------- */

static int zsi_wait(struct c5v_fxs *f, u32 bit)
{
	int n;

	for (n = 0; n < 50000; n++) {
		if (readl(f->zsi + ZSI_CTL) & bit) {
			writel(readl(f->zsi + ZSI_CTL) | bit, f->zsi + ZSI_CTL);
			return 0;
		}
		udelay(2);
	}
	return -ETIMEDOUT;
}

static void zsi_cfg(struct c5v_fxs *f)
{
	u32 v = readl(f->zsi + ZSI_CFG);

	writel((v & 0xE0FFFFEF) | 0x0F000010, f->zsi + ZSI_CFG);
}

static int zsi_tx(struct c5v_fxs *f, u8 b)
{
	writel(b, f->zsi + ZSI_TX);
	return zsi_wait(f, ZSI_CTL_TX_DONE);
}

static int mpi_write(struct c5v_fxs *f, u8 cmd, const u8 *data, int len)
{
	int i, err;

	zsi_cfg(f);
	err = zsi_tx(f, cmd);
	udelay(10);
	for (i = 0; i < len && !err; i++) {
		err = zsi_tx(f, data[i]);
		udelay(10);
	}
	return err;
}

static int mpi_read(struct c5v_fxs *f, u8 cmd, u8 *data, int len)
{
	int i, err;

	zsi_cfg(f);
	err = zsi_tx(f, cmd);
	udelay(10);
	if (!err)
		err = zsi_tx(f, MPI_NOOP);
	udelay(10);
	for (i = 0; i < len && !err; i++) {
		writel(readl(f->zsi + ZSI_CTL) | ZSI_CTL_RX_START, f->zsi + ZSI_CTL);
		err = zsi_wait(f, ZSI_CTL_RX_RDY);
		data[i] = readl(f->zsi + ZSI_RX) & 0xff;
		udelay(10);
	}
	return err;
}

/* select both channels (EC 0x01 = ch0, 0x02 = ch1, 0x03 = both) */
static int mpi_ec(struct c5v_fxs *f, u8 ec)
{
	return mpi_write(f, MPI_EC, &ec, 1);
}

/* ---- hardware setup (values from stock pcm1/spi/slic3 init) ----------- */

static void scu_pulse(struct c5v_fxs *f, u32 bit, unsigned int ms)
{
	u32 v = readl(f->scu + SCU_RESET);

	writel(v | bit, f->scu + SCU_RESET);
	usleep_range(ms * 1000, ms * 1000 + 500);
	writel(v & ~bit, f->scu + SCU_RESET);
	usleep_range(ms * 1000, ms * 1000 + 500);
}

static void pcm_start(struct c5v_fxs *f);

static void hw_setup(struct c5v_fxs *f)
{
	u32 v;

	/* pinmux: PCM + ZSI */
	writel(0x2000, f->pinmux + 0x104);
	writel(1, f->pinmux + 0x0D8);
	writel(readl(f->pinmux + 0x148) | 0xC, f->pinmux + 0x148);

	/* PCM controller + DMA: SLIC needs PCLK/FS before init */
	pcm_start(f);

	/* SLIC interface select (ZSI) and reset */
	v = readl(f->scu + SCU_SLIC_SEL);
	writel((v & ~0xF) | 0x5, f->scu + SCU_SLIC_SEL);
	scu_pulse(f, BIT(0), 10);
	scu_pulse(f, BIT(17), 10);
	msleep(50);

	writel(0x19, f->zsi + ZSI_CLK);
}

/* ---- init blob -------------------------------------------------------- */

static int blob_parse(struct c5v_fxs *f)
{
	const u8 *p = f->fw->data, *end = p + f->fw->size;
	int s, n, i;

	if (f->fw->size < 6 || memcmp(p, "C5VF", 4) || p[4] != 1)
		return -EINVAL;
	n = p[5];
	p += 6;
	if (n > ARRAY_SIZE(f->sec))
		return -E2BIG;
	for (s = 0; s < n; s++) {
		struct section *sec = &f->sec[s];
		u8 nl;

		if (p >= end)
			return -EINVAL;
		nl = *p++;
		if (nl >= sizeof(sec->name) || p + nl + 2 > end)
			return -EINVAL;
		memcpy(sec->name, p, nl);
		sec->name[nl] = 0;
		p += nl;
		sec->nops = (p[0] << 8) | p[1];
		p += 2;
		sec->ops = p;
		for (i = 0; i < sec->nops; i++) {
			if (p + 7 > end || (p[4] != 'W' && p[4] != 'R'))
				return -EINVAL;
			p += 7 + (p[4] == 'W' ? p[6] : 0);
		}
		if (p > end)
			return -EINVAL;
	}
	f->nsec = n;
	return 0;
}

static struct section *blob_find(struct c5v_fxs *f, const char *name)
{
	int i;

	for (i = 0; i < f->nsec; i++)
		if (!strcmp(f->sec[i].name, name))
			return &f->sec[i];
	return NULL;
}

/* caller holds f->lock */
static int blob_run(struct c5v_fxs *f, struct section *sec, bool keep_delays)
{
	const u8 *p = sec->ops;
	u8 buf[256];
	int i, err = 0;

	for (i = 0; i < sec->nops && !err; i++) {
		u32 delay = get_unaligned_be32(p);
		u8 kind = p[4], cmd = p[5], len = p[6];

		if (keep_delays && delay > 20000)
			msleep(delay / 1000);
		else if (keep_delays && delay > 100)
			usleep_range(delay, delay + 100);
		if (kind == 'W') {
			err = mpi_write(f, cmd, p + 7, len);
			p += 7 + len;
		} else {
			err = mpi_read(f, cmd, buf, len);
			p += 7;
		}
	}
	return err;
}

/* ---- hook polling ----------------------------------------------------- */

static void poll_fn(struct work_struct *w)
{
	struct c5v_fxs *f = container_of(to_delayed_work(w), struct c5v_fxs, poll);
	u8 sig[4];
	int ch, err;

	mutex_lock(&f->lock);
	err = mpi_ec(f, 0x01);
	if (!err)
		err = mpi_read(f, MPI_SIG_RD, sig, sizeof(sig));
	if (!err)
		memcpy(f->sig, sig, sizeof(sig));
	mutex_unlock(&f->lock);

	if (!err) {
		for (ch = 0; ch < NLINES; ch++) {
			int h = sig[ch] & 1;

			if (h != f->hook[ch]) {
				char attr[16];

				f->hook[ch] = h;
				snprintf(attr, sizeof(attr), "line%d_hook", ch);
				sysfs_notify(&f->pdev->dev.kobj, NULL, attr);
				kobject_uevent(&f->pdev->dev.kobj, KOBJ_CHANGE);
				dev_dbg(&f->pdev->dev, "line %d %s-hook\n", ch, h ? "off" : "on");
			}
		}
	}
	schedule_delayed_work(&f->poll, msecs_to_jiffies(poll_ms));
}

/* ---- PCM / DMA (register map from stock pcm1 regMap) ------------------ */

#define PCM_CTRL	0x00
#define PCM_TXTS(n)	(0x04 + 4 * (n))
#define PCM_RXTS(n)	(0x14 + 4 * (n))
#define PCM_ISR		0x24	/* read clears */
#define PCM_IMR		0x28
#define PCM_TXPOLL	0x2c
#define PCM_RXPOLL	0x30
#define PCM_TXRING	0x34
#define PCM_RXRING	0x38
#define PCM_RINGCFG	0x3c	/* [3:0] descriptors, [7:4] stride in words */
#define PCM_DMA		0x40
#define PCM_ISR_ERR	0x7c0

#define PCM_NCH		4
#define PCM_NDESC	15
#define PCM_SAMPLES	80			/* 10 ms at 8 kHz */
#define PCM_CHBYTES	(PCM_SAMPLES * 2)	/* 16-bit linear */
#define PCM_FRAME	(PCM_NCH * PCM_CHBYTES)
#define DESC_WORDS	9
#define DESC_OWN	BIT(31)			/* set: owned by DMA engine */
#define DESC_CTRL	(DESC_OWN | (((1 << PCM_NCH) - 1) << 16) | PCM_SAMPLES)
#define PCM_FIFO	8192

static const s16 sine[256] = {
	0, 196, 393, 589, 784, 979, 1174, 1368, 1561, 1753, 1944, 2134, 2322, 2509, 2695, 2879,
	3061, 3242, 3420, 3597, 3771, 3943, 4113, 4280, 4445, 4606, 4766, 4922, 5075, 5225, 5372, 5516,
	5657, 5794, 5928, 6058, 6184, 6307, 6426, 6541, 6652, 6759, 6862, 6961, 7055, 7146, 7232, 7314,
	7391, 7464, 7532, 7596, 7656, 7710, 7760, 7806, 7846, 7882, 7913, 7940, 7961, 7978, 7990, 7998,
	8000, 7998, 7990, 7978, 7961, 7940, 7913, 7882, 7846, 7806, 7760, 7710, 7656, 7596, 7532, 7464,
	7391, 7314, 7232, 7146, 7055, 6961, 6862, 6759, 6652, 6541, 6426, 6307, 6184, 6058, 5928, 5794,
	5657, 5516, 5372, 5225, 5075, 4922, 4766, 4606, 4445, 4280, 4113, 3943, 3771, 3597, 3420, 3242,
	3061, 2879, 2695, 2509, 2322, 2134, 1944, 1753, 1561, 1368, 1174, 979, 784, 589, 393, 196,
	0, -196, -393, -589, -784, -979, -1174, -1368, -1561, -1753, -1944, -2134, -2322, -2509, -2695, -2879,
	-3061, -3242, -3420, -3597, -3771, -3943, -4113, -4280, -4445, -4606, -4766, -4922, -5075, -5225, -5372, -5516,
	-5657, -5794, -5928, -6058, -6184, -6307, -6426, -6541, -6652, -6759, -6862, -6961, -7055, -7146, -7232, -7314,
	-7391, -7464, -7532, -7596, -7656, -7710, -7760, -7806, -7846, -7882, -7913, -7940, -7961, -7978, -7990, -7998,
	-8000, -7998, -7990, -7978, -7961, -7940, -7913, -7882, -7846, -7806, -7760, -7710, -7656, -7596, -7532, -7464,
	-7391, -7314, -7232, -7146, -7055, -6961, -6862, -6759, -6652, -6541, -6426, -6307, -6184, -6058, -5928, -5794,
	-5657, -5516, -5372, -5225, -5075, -4922, -4766, -4606, -4445, -4280, -4113, -3943, -3771, -3597, -3420, -3242,
	-3061, -2879, -2695, -2509, -2322, -2134, -1944, -1753, -1561, -1368, -1174, -979, -784, -589, -393, -196,
};

static void pcm_ring_init(struct pcm_ring *r, bool own)
{
	int i, ch;

	for (i = 0; i < PCM_NDESC; i++) {
		u32 *d = r->desc + i * DESC_WORDS;

		for (ch = 0; ch < PCM_NCH; ch++)
			d[1 + ch] = (r->buf_dma + i * PCM_FRAME + ch * PCM_CHBYTES) & 0x1fffffff;
		for (; ch < 8; ch++)
			d[1 + ch] = 0;
		WRITE_ONCE(d[0], own ? DESC_CTRL : DESC_CTRL & ~DESC_OWN);
	}
	r->idx = 0;
}

static int pcm_alloc(struct c5v_fxs *f)
{
	struct device *dev = &f->pdev->dev;
	struct pcm_ring *rings[] = { &f->rx, &f->tx };
	int i, ch;

	dma_set_mask_and_coherent(dev, DMA_BIT_MASK(32));
	for (i = 0; i < 2; i++) {
		struct pcm_ring *r = rings[i];

		r->desc = dma_alloc_coherent(dev, PCM_NDESC * DESC_WORDS * 4, &r->desc_dma, GFP_KERNEL);
		/* one spare frame of slack after the ring */
		r->buf = dma_alloc_coherent(dev, (PCM_NDESC + 1) * PCM_FRAME, &r->buf_dma, GFP_KERNEL);
		if (!r->desc || !r->buf)
			return -ENOMEM;
		memset(r->buf, 0, (PCM_NDESC + 1) * PCM_FRAME);
	}
	for (ch = 0; ch < PCM_NCH; ch++) {
		if (kfifo_alloc(&f->rxq[ch], PCM_FIFO, GFP_KERNEL) ||
		    kfifo_alloc(&f->txq[ch], PCM_FIFO, GFP_KERNEL))
			return -ENOMEM;
	}
	return 0;
}

static void pcm_free(struct c5v_fxs *f)
{
	struct device *dev = &f->pdev->dev;
	struct pcm_ring *rings[] = { &f->rx, &f->tx };
	int i;

	for (i = 0; i < 2; i++) {
		if (rings[i]->desc)
			dma_free_coherent(dev, PCM_NDESC * DESC_WORDS * 4, rings[i]->desc, rings[i]->desc_dma);
		if (rings[i]->buf)
			dma_free_coherent(dev, (PCM_NDESC + 1) * PCM_FRAME, rings[i]->buf, rings[i]->buf_dma);
	}
	for (i = 0; i < PCM_NCH; i++) {
		kfifo_free(&f->rxq[i]);
		kfifo_free(&f->txq[i]);
	}
}

/* same order as stock pcm1 init_module + dmaEnable */
static void pcm_start(struct c5v_fxs *f)
{
	static const u32 ts[PCM_NCH] = { 0xbc101000, 0xbc301020, 0xbc501040, 0xbc701060 };
	int i;

	pcm_ring_init(&f->rx, true);
	pcm_ring_init(&f->tx, true);	/* silence */
	wmb();

	writel(0, f->pcm + PCM_IMR);
	writel(0x7100040b, f->pcm + PCM_CTRL);
	writel(0x0f000000, f->pcm + PCM_DMA);
	scu_pulse(f, BIT(11), 1);
	writel(f->tx.desc_dma & 0x1fffffff, f->pcm + PCM_TXRING);
	writel(f->rx.desc_dma & 0x1fffffff, f->pcm + PCM_RXRING);
	writel((DESC_WORDS << 4) | PCM_NDESC, f->pcm + PCM_RINGCFG);
	writel(0x0f000001, f->pcm + PCM_DMA);
	writel(0x00000001, f->pcm + PCM_DMA);
	writel(0x0f000001, f->pcm + PCM_DMA);
	for (i = 0; i < PCM_NCH; i++) {
		writel(ts[i], f->pcm + PCM_TXTS(i));
		writel(ts[i], f->pcm + PCM_RXTS(i));
	}
	writel(0xf1071306, f->pcm + PCM_CTRL);
	writel(0xf5071306, f->pcm + PCM_CTRL);
	readl(f->pcm + PCM_ISR);
	writel(0x0f000003, f->pcm + PCM_DMA);
	writel(1, f->pcm + PCM_RXPOLL);
	writel(1, f->pcm + PCM_TXPOLL);
}

static void pcm_stop(struct c5v_fxs *f)
{
	writel(0x0f000000, f->pcm + PCM_DMA);
	writel(0, f->pcm + PCM_IMR);
}

static int pcm_thread(void *arg)
{
	struct c5v_fxs *f = arg;

	while (!kthread_should_stop()) {
		u32 isr = readl(f->pcm + PCM_ISR);
		int n, ch, i;

		if (isr & PCM_ISR_ERR) {
			f->pcm_errors++;
			f->pcm_last_err = isr;
		}

		/* RX: hand completed frames to the per-channel fifos */
		for (n = 0; n < PCM_NDESC; n++) {
			u32 *d = f->rx.desc + f->rx.idx * DESC_WORDS;
			u8 *frame = f->rx.buf + f->rx.idx * PCM_FRAME;

			if (READ_ONCE(d[0]) & DESC_OWN)
				break;
			rmb();
			for (ch = 0; ch < PCM_NCH; ch++) {
				s16 *s = (s16 *)(frame + ch * PCM_CHBYTES);
				int peak = 0;

				for (i = 0; i < PCM_SAMPLES; i++)
					peak = max(peak, abs((int)s[i]));
				f->rxpeak[ch] = max(f->rxpeak[ch], peak);
				if (atomic_read(&f->open[ch])) {
					kfifo_in_spinlocked(&f->rxq[ch], s, PCM_CHBYTES, &f->qlock);
					wake_up_interruptible(&f->wq);
				}
			}
			wmb();
			WRITE_ONCE(d[0], DESC_CTRL);
			f->rx.idx = (f->rx.idx + 1) % PCM_NDESC;
			f->rxframes++;
		}
		if (n)
			writel(1, f->pcm + PCM_RXPOLL);

		/* TX: refill frames the engine has sent */
		for (n = 0; n < PCM_NDESC; n++) {
			u32 *d = f->tx.desc + f->tx.idx * DESC_WORDS;
			u8 *frame = f->tx.buf + f->tx.idx * PCM_FRAME;

			if (READ_ONCE(d[0]) & DESC_OWN)
				break;
			for (ch = 0; ch < PCM_NCH; ch++) {
				s16 *s = (s16 *)(frame + ch * PCM_CHBYTES);
				unsigned int got = 0;

				if (f->tone_hz && (f->tone_mask & BIT(ch))) {
					u32 step = f->tone_hz * 65536 / 8000;

					for (i = 0; i < PCM_SAMPLES; i++) {
						s[i] = sine[(f->phase[ch] >> 8) & 0xff];
						f->phase[ch] = (f->phase[ch] + step) & 0xffff;
					}
					continue;
				}
				if (atomic_read(&f->open[ch]))
					got = kfifo_out_spinlocked(&f->txq[ch], s, PCM_CHBYTES, &f->qlock);
				if (got < PCM_CHBYTES)
					memset((u8 *)s + got, 0, PCM_CHBYTES - got);
			}
			wake_up_interruptible(&f->wq);
			wmb();
			WRITE_ONCE(d[0], DESC_CTRL);
			f->tx.idx = (f->tx.idx + 1) % PCM_NDESC;
			f->txframes++;
		}
		if (n)
			writel(1, f->pcm + PCM_TXPOLL);

		usleep_range(2000, 3000);
	}
	return 0;
}

/* ---- /dev/fxs-pcmN: raw 16-bit native-endian 8 kHz PCM per channel --- */

static int pcm_open(struct inode *ino, struct file *file)
{
	struct c5v_fxs *f = fxs_dev;
	int ch = iminor(ino) - f->pcm_minor0;

	if (ch < 0 || ch >= PCM_NCH || !f->ready)
		return -ENODEV;
	if (atomic_cmpxchg(&f->open[ch], 0, 1))
		return -EBUSY;
	kfifo_reset(&f->rxq[ch]);
	kfifo_reset(&f->txq[ch]);
	file->private_data = (void *)(long)ch;
	return 0;
}

static int pcm_release(struct inode *ino, struct file *file)
{
	atomic_set(&fxs_dev->open[(long)file->private_data], 0);
	return 0;
}

static ssize_t pcm_read(struct file *file, char __user *buf, size_t len, loff_t *off)
{
	struct c5v_fxs *f = fxs_dev;
	int ch = (long)file->private_data;
	unsigned int copied;
	int err;

	len &= ~1;
	if (!len)
		return 0;
	if (kfifo_is_empty(&f->rxq[ch])) {
		if (file->f_flags & O_NONBLOCK)
			return -EAGAIN;
		err = wait_event_interruptible(f->wq, !kfifo_is_empty(&f->rxq[ch]));
		if (err)
			return err;
	}
	mutex_lock(&f->rdlock);
	err = kfifo_to_user(&f->rxq[ch], buf, len, &copied);
	mutex_unlock(&f->rdlock);
	return err ? err : copied;
}

static ssize_t pcm_write(struct file *file, const char __user *buf, size_t len, loff_t *off)
{
	struct c5v_fxs *f = fxs_dev;
	int ch = (long)file->private_data;
	unsigned int copied;
	int err;

	len &= ~1;
	if (!len)
		return 0;
	if (kfifo_is_full(&f->txq[ch])) {
		if (file->f_flags & O_NONBLOCK)
			return -EAGAIN;
		err = wait_event_interruptible(f->wq, !kfifo_is_full(&f->txq[ch]));
		if (err)
			return err;
	}
	mutex_lock(&f->wrlock);
	err = kfifo_from_user(&f->txq[ch], buf, len, &copied);
	mutex_unlock(&f->wrlock);
	return err ? err : copied;
}

static __poll_t pcm_poll(struct file *file, poll_table *wait)
{
	struct c5v_fxs *f = fxs_dev;
	int ch = (long)file->private_data;
	__poll_t m = 0;

	poll_wait(file, &f->wq, wait);
	if (!kfifo_is_empty(&f->rxq[ch]))
		m |= EPOLLIN | EPOLLRDNORM;
	if (!kfifo_is_full(&f->txq[ch]))
		m |= EPOLLOUT | EPOLLWRNORM;
	return m;
}

static const struct file_operations pcm_fops = {
	.owner = THIS_MODULE,
	.open = pcm_open,
	.release = pcm_release,
	.read = pcm_read,
	.write = pcm_write,
	.poll = pcm_poll,
	.llseek = noop_llseek,
};

/* ---- sysfs ------------------------------------------------------------ */

static ssize_t hook_show(struct device *d, int ch, char *buf)
{
	return sysfs_emit(buf, "%d\n", fxs_dev->hook[ch]);
}

static ssize_t state_store(struct device *d, int ch, const char *buf, size_t n)
{
	struct c5v_fxs *f = fxs_dev;
	struct section *sec;
	char name[32];
	int err;

	if (!f->ready)
		return -EAGAIN;
	if (snprintf(name, sizeof(name), "%.*s%d", (int)strcspn(buf, "\n"), buf, ch)
	    >= sizeof(name))
		return -EINVAL;
	if (!strncmp(name, "init", 4))
		return -EPERM;
	sec = blob_find(f, name);
	if (!sec)
		return -ENOENT;
	mutex_lock(&f->lock);
	err = blob_run(f, sec, false);
	mutex_unlock(&f->lock);
	return err ? err : n;
}

#define LINE_ATTRS(ch)							\
static ssize_t line##ch##_hook_show(struct device *d,			\
		struct device_attribute *a, char *buf)			\
{ return hook_show(d, ch, buf); }					\
static DEVICE_ATTR_RO(line##ch##_hook);					\
static ssize_t line##ch##_state_store(struct device *d,		\
		struct device_attribute *a, const char *buf, size_t n)	\
{ return state_store(d, ch, buf, n); }					\
static DEVICE_ATTR_WO(line##ch##_state)

LINE_ATTRS(0);
LINE_ATTRS(1);

static ssize_t signal_show(struct device *d, struct device_attribute *a, char *buf)
{
	return sysfs_emit(buf, "%*phN\n", 4, fxs_dev->sig);
}
static DEVICE_ATTR_RO(signal);

static ssize_t tone_store(struct device *d, struct device_attribute *a,
			  const char *buf, size_t n)
{
	unsigned int hz, mask = 0xf;

	if (sscanf(buf, "%u %i", &hz, &mask) < 1 || hz > 3999)
		return -EINVAL;
	fxs_dev->tone_mask = mask;
	fxs_dev->tone_hz = hz;
	return n;
}
static DEVICE_ATTR_WO(tone);

static ssize_t rxlevel_show(struct device *d, struct device_attribute *a, char *buf)
{
	struct c5v_fxs *f = fxs_dev;
	ssize_t r = sysfs_emit(buf, "%d %d %d %d\n", f->rxpeak[0], f->rxpeak[1],
			       f->rxpeak[2], f->rxpeak[3]);

	memset(f->rxpeak, 0, sizeof(f->rxpeak));
	return r;
}
static DEVICE_ATTR_RO(rxlevel);

static ssize_t pcmstat_show(struct device *d, struct device_attribute *a, char *buf)
{
	struct c5v_fxs *f = fxs_dev;

	return sysfs_emit(buf, "rx %lu tx %lu err %lu last %#x isr %#x dma %#x\n",
			  f->rxframes, f->txframes, f->pcm_errors, f->pcm_last_err,
			  readl(f->pcm + PCM_ISR), readl(f->pcm + PCM_DMA));
}
static DEVICE_ATTR_RO(pcmstat);

static ssize_t status_show(struct device *d, struct device_attribute *a, char *buf)
{
	return sysfs_emit(buf, "%s\n", fxs_dev->status);
}
static DEVICE_ATTR_RO(status);

static struct attribute *fxs_attrs[] = {
	&dev_attr_line0_hook.attr, &dev_attr_line0_state.attr,
	&dev_attr_line1_hook.attr, &dev_attr_line1_state.attr,
	&dev_attr_signal.attr, &dev_attr_status.attr,
	&dev_attr_tone.attr, &dev_attr_rxlevel.attr, &dev_attr_pcmstat.attr, NULL,
};
static const struct attribute_group fxs_group = { .attrs = fxs_attrs };

/* ---- init ------------------------------------------------------------- */

static void init_fn(struct work_struct *w)
{
	struct c5v_fxs *f = container_of(w, struct c5v_fxs, init_work);
	struct device *dev = &f->pdev->dev;
	struct section *init;
	u8 id[2];
	int err;

	err = request_firmware(&f->fw, FW_NAME, dev);
	if (err) {
		snprintf(f->status, sizeof(f->status), "no /lib/firmware/%s (%d)", FW_NAME, err);
		goto out;
	}
	err = blob_parse(f);
	init = err ? NULL : blob_find(f, "init");
	if (!init) {
		snprintf(f->status, sizeof(f->status), "bad %s", FW_NAME);
		goto out;
	}

	err = pcm_alloc(f);
	if (err) {
		snprintf(f->status, sizeof(f->status), "PCM alloc failed (%d)", err);
		goto out;
	}
	hw_setup(f);

	mutex_lock(&f->lock);
	err = mpi_ec(f, 0x01);
	if (!err)
		err = mpi_read(f, MPI_ID_RD, id, 2);
	if (err || id[0] != 0x08 || id[1] != 0x75) {
		mutex_unlock(&f->lock);
		snprintf(f->status, sizeof(f->status), "SLIC not found (%d, %02x %02x)",
			 err, id[0], id[1]);
		goto out;
	}
	err = blob_run(f, init, true);
	mutex_unlock(&f->lock);
	if (err) {
		snprintf(f->status, sizeof(f->status), "init failed (%d)", err);
		goto out;
	}

	f->ready = 1;
	snprintf(f->status, sizeof(f->status), "ready (Le9642 %02x%02x, %d sections)",
		 id[0], id[1], f->nsec);
	schedule_delayed_work(&f->poll, 0);

	f->pcm_task = kthread_run(pcm_thread, f, "c5v-fxs-pcm");
	if (IS_ERR(f->pcm_task))
		f->pcm_task = NULL;
	for (int ch = 0; ch < PCM_NCH; ch++) {
		struct miscdevice *m = &f->misc[ch];

		snprintf(f->misc_name[ch], sizeof(f->misc_name[ch]), "fxs-pcm%d", ch);
		m->minor = MISC_DYNAMIC_MINOR;
		m->name = f->misc_name[ch];
		m->fops = &pcm_fops;
		m->mode = 0600;
		if (misc_register(m))
			m->name = NULL;
		else if (ch == 0)
			f->pcm_minor0 = m->minor;
		else if (m->minor != f->pcm_minor0 + ch)
			dev_warn(dev, "fxs-pcm%d minor not contiguous\n", ch);
	}
out:
	dev_info(dev, "%s\n", f->status);
}

static int __init c5v_fxs_init(void)
{
	struct c5v_fxs *f;
	u32 chip;
	int err;

	if (!of_machine_is_compatible("tplink,archer-c5v"))
		return -ENODEV;

	f = kzalloc(sizeof(*f), GFP_KERNEL);
	if (!f)
		return -ENOMEM;
	mutex_init(&f->lock);
	mutex_init(&f->rdlock);
	mutex_init(&f->wrlock);
	spin_lock_init(&f->qlock);
	init_waitqueue_head(&f->wq);
	INIT_DELAYED_WORK(&f->poll, poll_fn);
	INIT_WORK(&f->init_work, init_fn);
	strscpy(f->status, "initialising", sizeof(f->status));

	f->scu = ioremap(SCU_BASE, 0x1000);
	f->pinmux = ioremap(PINMUX_BASE, 0x1000);
	f->pcm = ioremap(PCM_BASE, 0x1000);
	f->zsi = ioremap(ZSI_BASE, 0x100);
	if (!f->scu || !f->pinmux || !f->pcm || !f->zsi) {
		err = -ENOMEM;
		goto err_unmap;
	}
	chip = readl(f->scu + SCU_CHIPID) >> 16;
	if (chip != 0x0007) {
		pr_err("c5v-fxs: unexpected chip id %04x\n", chip);
		err = -ENODEV;
		goto err_unmap;
	}

	f->pdev = platform_device_register_simple("c5v-fxs", -1, NULL, 0);
	if (IS_ERR(f->pdev)) {
		err = PTR_ERR(f->pdev);
		goto err_unmap;
	}
	err = sysfs_create_group(&f->pdev->dev.kobj, &fxs_group);
	if (err)
		goto err_pdev;

	fxs_dev = f;
	schedule_work(&f->init_work);
	return 0;

err_pdev:
	platform_device_unregister(f->pdev);
err_unmap:
	if (f->zsi) iounmap(f->zsi);
	if (f->pcm) iounmap(f->pcm);
	if (f->pinmux) iounmap(f->pinmux);
	if (f->scu) iounmap(f->scu);
	kfree(f);
	return err;
}

static void __exit c5v_fxs_exit(void)
{
	struct c5v_fxs *f = fxs_dev;

	cancel_work_sync(&f->init_work);
	cancel_delayed_work_sync(&f->poll);
	for (int ch = 0; ch < PCM_NCH; ch++)
		if (f->misc[ch].name)
			misc_deregister(&f->misc[ch]);
	if (f->pcm_task)
		kthread_stop(f->pcm_task);
	pcm_stop(f);
	pcm_free(f);
	sysfs_remove_group(&f->pdev->dev.kobj, &fxs_group);
	platform_device_unregister(f->pdev);
	release_firmware(f->fw);
	iounmap(f->zsi);
	iounmap(f->pcm);
	iounmap(f->pinmux);
	iounmap(f->scu);
	kfree(f);
}

module_init(c5v_fxs_init);
module_exit(c5v_fxs_exit);

MODULE_DESCRIPTION("TP-Link Archer C5v FXS (Le9642 over EcoNet ZSI)");
MODULE_LICENSE("GPL");
MODULE_FIRMWARE(FW_NAME);
