/* SPDX-License-Identifier: GPL-2.0 */
/*
 * iscandar_cycles_harness_ich3.c -- the timing harness, ICH3.
 *
 * Purpose (Andrew, 2026-11-27): compare the timing VARIANCE of
 * NANO and TINY allocations between Fubuki serving (the Iscandar
 * layer at the doors) and a stock-serving control, in CPU cycles.
 * Not a speed contest: the figures of record are the shape of
 * each distribution, above all the worst-to-median ratio. SLUB
 * and the page allocator are expected to post the lower medians;
 * that expectation is part of the design, not a defect in it.
 *
 * The door is vmalloc/vfree, chosen from the sources (see
 * HARNESS-NOTE.md for the full evidence): when the engine is
 * ready, vm_area_alloc_pages serves the request from
 * iscandar_alloc(nr_pages << PAGE_SHIFT, PAGE_SIZE, 0), so the
 * request lands in its class exactly (total == nr_pages, no
 * alignment shift); when the engine is shut, the same function
 * serves from the stock page allocator. One call site, two
 * servers, identical in both boots. vmalloc rather than vzalloc:
 * no zeroing term on either side.
 *
 * Sizes are the class edges and interiors at this build's
 * calibration (classes in pages, core.c's iscandar_class_of):
 * 4 KiB (1 page, nano), 32 KiB (8 pages, nano top), 64 KiB
 * (16 pages, tiny), 128 KiB (32 pages, tiny top). get_vm_area
 * size is the request page-aligned, the guard page living in
 * the area size only, so nr_pages at the door is exactly
 * size >> PAGE_SHIFT for these power-of-two requests.
 *
 * Method: per size, WARMUP untimed alloc/touch/free pairs,
 * then SAMPLES timed pairs, one block outstanding at a time,
 * so the occupancy the walk sees is stationary. Alloc and free
 * are timed separately, as the core's latency ledger notes
 * them separately. Samples are kept whole and sorted, so the
 * median is exact (the element at index n/2 after an ascending
 * sort), not an approximation from bins.
 *
 * Noise: samples are taken in process context with interrupts
 * as they come, the doors' own terms. No irq-off sampling: the
 * comparison is of door calls as the system actually makes
 * them, and guest interrupt noise lands on both boots alike.
 * The distribution is the defense; the worst is reported as
 * the worst observed under guest conditions, on both sides in
 * the same words.
 *
 * Labelling, revised in ICH2: the harness labels its own boot
 * by a probe, not by reading state. It makes one one-page
 * vmalloc, takes the physical frame of the granted page with
 * vmalloc_to_pfn, and frees it. A frame inside the arena span
 * means the door served the probe from the arena: the boot is
 * serving. A frame outside means the stock page allocator
 * served it: the boot is the control. The label is therefore
 * evidence about who supplied a page, printed in the header
 * with the frame and the span it was tested against, never an
 * operator-supplied string and never an assumption. The arena
 * span is a module parameter pair (defaults from the build of
 * record: image physical base 0x2ad0000, 131072 pages), so a
 * future build that moves the arena passes its span at insmod
 * and the header still names the terms it used.
 *
 * Why ICH2 exists: ICH1 labelled by reading /proc/iscandar
 * with filp_open/kernel_read, and that read can never succeed:
 * the entry is a seq_file proc file, and __kernel_read returns
 * -EINVAL for a file whose f_op wires ->read, which every
 * seq_file entry does. The defect was found by source audit
 * after KR12; no ICH1 run ever produced data. The revision is
 * confined to the labelling: sizes, warmup, sampling, the
 * reduction and the report format are ICH1's, unchanged, with
 * the output tag bumped to ICH2 so no log can be mistaken for
 * the earlier design's.
 *
 * ICH3 (2026-11-29) adds one thing to ICH2: the sorted samples
 * themselves are exported, so the distributions can be drawn
 * whole instead of inferred from their landmarks. After each
 * set's summary line, the set's samples are appended to the
 * read-back buffer in sorted order, twenty to a line, under
 * an ICH3 samples header naming boot, size and operation.
 * The dump goes to the buffer only, never to printk: the
 * console log keeps the summary, and the samples travel by
 * file (the operator reads the proc file into a file on the
 * carry drive). If the buffer ever fills before a dump
 * completes, the run ends with an abort line instead of the
 * done line, so a truncated dump can never pass as a whole
 * one. Labelling, sizes, warmup, sampling and the summary
 * format are ICH2's, unchanged; the tag is ICH3 throughout.
 *
 * A failed allocation, probe or sample, aborts the run with a
 * finding printed; no retry, no partial table (the house
 * doctrine: failure is debugger time, not a condition to
 * absorb silently).
 *
 * Trigger: insmod the module, then write anything to
 * /proc/iscandar_cycles_harness. Each write runs the full set
 * once. Results go to printk (the console log is the evidence
 * of record) and are also held for reading back from the same
 * proc file until the next run replaces them.
 */

#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/mm.h>
#include <linux/fs.h>
#include <linux/proc_fs.h>
#include <linux/uaccess.h>
#include <linux/vmalloc.h>
#include <linux/sort.h>
#include <linux/timex.h>
#include <linux/mutex.h>
#include <linux/string.h>

#define ICH_WARMUP	1000
#define ICH_SAMPLES	10000

struct ich_size {
	size_t		size;
	u32		pages;
	const char	*class_name;
};

static const struct ich_size ich_sizes[] = {
	{ 4096,		1,	"nano" },
	{ 32768,	8,	"nano" },
	{ 65536,	16,	"tiny" },
	{ 131072,	32,	"tiny" },
};

static u64 ich_alloc_samples[ICH_SAMPLES];
static u64 ich_free_samples[ICH_SAMPLES];

/* The arena span the probe tests against, in page frames.
 * Defaults from the build of record: the arena's physical
 * base is 0x2ad0000 (frame 0x2ad0) and it spans 131072 pages
 * (512 MiB). */
static unsigned long arena_base_pfn = 0x2ad0;
module_param(arena_base_pfn, ulong, 0444);
MODULE_PARM_DESC(arena_base_pfn,
		 "first page frame of the Iscandar arena (default 0x2ad0)");

static unsigned long arena_pages = 131072;
module_param(arena_pages, ulong, 0444);
MODULE_PARM_DESC(arena_pages,
		 "arena length in pages (default 131072)");

/* The report, held for read-back; the console log carries
 * the summary lines as they are produced, and ICH3's sample
 * dump is appended here as well. Sized for the whole run's
 * samples as text: eight sets of 10000 values, at nine
 * characters a value in the worst case, with room to spare. */
static char ich_report[1048576];
static size_t ich_report_len;

/* Cleared when a sample dump finds the buffer full; the run
 * then aborts at its end rather than report a partial dump
 * as a whole one. */
static bool ich_dump_ok;

static DEFINE_MUTEX(ich_run_lock);

/* Keeps the compiler from deciding the measured calls are
 * decorative: every granted pointer and every touched byte
 * feeds the sink. */
static volatile u64 ich_sink;

/* Append to the read-back buffer. Returns false, appending
 * nothing, when the text would not fit. */
static bool ich_buf_append(const char *line, int n)
{
	if (ich_report_len + n >= sizeof(ich_report))
		return false;
	memcpy(ich_report + ich_report_len, line, n);
	ich_report_len += n;
	ich_report[ich_report_len] = '\0';
	return true;
}

/* Format a line into the read-back buffer only (the sample
 * dump's channel; nothing reaches printk). A failed append
 * marks the dump incomplete. */
static void ich_dump(const char *fmt, ...)
{
	char line[512];
	va_list ap;
	int n;

	va_start(ap, fmt);
	n = vsnprintf(line, sizeof(line), fmt, ap);
	va_end(ap);
	if (n < 0)
		return;
	if (n >= (int)sizeof(line))
		n = sizeof(line) - 1;
	if (!ich_buf_append(line, n))
		ich_dump_ok = false;
}

static void ich_emit(const char *fmt, ...)
{
	char line[512];
	va_list ap;
	int n;

	va_start(ap, fmt);
	n = vsnprintf(line, sizeof(line), fmt, ap);
	va_end(ap);
	if (n < 0)
		return;
	if (n >= (int)sizeof(line))
		n = sizeof(line) - 1;

	pr_info("%s", line);

	ich_buf_append(line, n);
}

/* Label this boot by a probe: one one-page vmalloc, the
 * physical frame of its page, freed before anything is timed.
 * A frame inside the arena span could only have come from the
 * door (the arena's frames are the kernel image's own and are
 * never in the stock allocator's hands), so the label states
 * who served the probe. Returns 0 and sets *boot and
 * *pfn_out; negative on a failed probe allocation. */
static int ich_probe_label(const char **boot, unsigned long *pfn_out)
{
	void *p;
	unsigned long pfn;

	p = vmalloc(PAGE_SIZE);
	if (!p)
		return -ENOMEM;
	pfn = vmalloc_to_pfn(p);
	vfree(p);

	*pfn_out = pfn;
	if (pfn >= arena_base_pfn && pfn < arena_base_pfn + arena_pages)
		*boot = "serving";
	else
		*boot = "control";
	return 0;
}

static int ich_cmp_u64(const void *a, const void *b)
{
	u64 x = *(const u64 *)a;
	u64 y = *(const u64 *)b;

	if (x < y)
		return -1;
	if (x > y)
		return 1;
	return 0;
}

/* Append one sorted set to the read-back buffer, twenty
 * values to a line, under its own header. The set is already
 * sorted: the reduction sorts in place before this runs. */
static void ich_dump_samples(const char *boot, const struct ich_size *sz,
			     const char *op, const u64 *samples)
{
	char line[512];
	int i, n;

	ich_dump("ICH3 samples boot=%s size=%zu pages=%u class=%s op=%s "
		 "n=%d order=sorted\n",
		 boot, sz->size, sz->pages, sz->class_name, op,
		 ICH_SAMPLES);

	n = 0;
	for (i = 0; i < ICH_SAMPLES; i++) {
		n += snprintf(line + n, sizeof(line) - n, "%llu,",
			      (unsigned long long)samples[i]);
		if (i % 20 == 19 || i == ICH_SAMPLES - 1) {
			line[n - 1] = '\n';
			if (!ich_buf_append(line, n))
				ich_dump_ok = false;
			n = 0;
		}
	}
}

/* Reduce one sample set in place and print its line. The
 * median is the element at index n/2 after the ascending
 * sort; the ratio is the worst in thousandths of the median,
 * an integer so the log format carries no floats. */
static void ich_report_samples(const char *boot, const struct ich_size *sz,
			       const char *op, u64 *samples)
{
	u64 sum = 0, min, median, mean, worst, ratio_milli;
	int i;

	sort(samples, ICH_SAMPLES, sizeof(u64), ich_cmp_u64, NULL);
	for (i = 0; i < ICH_SAMPLES; i++)
		sum += samples[i];

	min = samples[0];
	median = samples[ICH_SAMPLES / 2];
	worst = samples[ICH_SAMPLES - 1];
	mean = sum / ICH_SAMPLES;
	ratio_milli = median ? worst * 1000 / median : 0;

	ich_emit("ICH3 boot=%s size=%zu pages=%u class=%s op=%s n=%d "
		 "min=%llu median=%llu mean=%llu worst=%llu ratio_milli=%llu\n",
		 boot, sz->size, sz->pages, sz->class_name, op,
		 ICH_SAMPLES,
		 (unsigned long long)min, (unsigned long long)median,
		 (unsigned long long)mean, (unsigned long long)worst,
		 (unsigned long long)ratio_milli);

	ich_dump_samples(boot, sz, op, samples);
}

/* One size: warmup, then the timed pairs. Returns 0, or a
 * negative errno with the abort already printed. */
static int ich_run_size(const char *boot, const struct ich_size *sz)
{
	cycles_t t0, t1, t2;
	void *p;
	size_t off;
	int i;

	for (i = 0; i < ICH_WARMUP; i++) {
		p = vmalloc(sz->size);
		if (!p) {
			ich_emit("ICH3 abort boot=%s size=%zu at=warmup "
				 "iter=%d reason=vmalloc-null\n",
				 boot, sz->size, i);
			return -ENOMEM;
		}
		for (off = 0; off < sz->size; off += PAGE_SIZE)
			((volatile char *)p)[off] = (char)(off >> PAGE_SHIFT);
		ich_sink += (uintptr_t)p + ((volatile char *)p)[sz->size - 1];
		vfree(p);
	}

	for (i = 0; i < ICH_SAMPLES; i++) {
		t0 = get_cycles();
		p = vmalloc(sz->size);
		t1 = get_cycles();
		if (!p) {
			ich_emit("ICH3 abort boot=%s size=%zu at=sample "
				 "iter=%d reason=vmalloc-null\n",
				 boot, sz->size, i);
			return -ENOMEM;
		}
		for (off = 0; off < sz->size; off += PAGE_SIZE)
			((volatile char *)p)[off] = (char)(off >> PAGE_SHIFT);
		ich_sink += (uintptr_t)p + ((volatile char *)p)[sz->size - 1];
		t2 = get_cycles();
		vfree(p);
		ich_alloc_samples[i] = t1 - t0;
		ich_free_samples[i] = get_cycles() - t2;
	}

	ich_report_samples(boot, sz, "alloc", ich_alloc_samples);
	ich_report_samples(boot, sz, "free", ich_free_samples);
	return 0;
}

static int ich_run_all(void)
{
	const char *boot = NULL;
	unsigned long probe_pfn = 0;
	unsigned int s;
	int ret;

	ich_report_len = 0;
	ich_report[0] = '\0';
	ich_dump_ok = true;

	ret = ich_probe_label(&boot, &probe_pfn);
	if (ret) {
		ich_emit("ICH3 abort reason=probe-failed err=%d\n", ret);
		return ret;
	}

	ich_emit("ICH3 header boot=%s probe_pfn=0x%lx arena_base_pfn=0x%lx "
		 "arena_pages=%lu unit=cycles samples=%d warmup=%d "
		 "door=vmalloc/vfree\n",
		 boot, probe_pfn, arena_base_pfn, arena_pages,
		 ICH_SAMPLES, ICH_WARMUP);

	for (s = 0; s < ARRAY_SIZE(ich_sizes); s++) {
		ret = ich_run_size(boot, &ich_sizes[s]);
		if (ret)
			return ret;
	}

	if (!ich_dump_ok) {
		ich_emit("ICH3 abort reason=samples-dump-truncated\n");
		return -ENOSPC;
	}

	ich_emit("ICH3 done boot=%s sink=%llu\n",
		 boot, (unsigned long long)ich_sink);
	return 0;
}

static ssize_t ich_proc_write(struct file *file, const char __user *ubuf,
			      size_t count, loff_t *ppos)
{
	int ret;

	if (mutex_lock_interruptible(&ich_run_lock))
		return -EINTR;
	ret = ich_run_all();
	mutex_unlock(&ich_run_lock);
	return ret ? ret : (ssize_t)count;
}

static ssize_t ich_proc_read(struct file *file, char __user *ubuf,
			     size_t count, loff_t *ppos)
{
	return simple_read_from_buffer(ubuf, count, ppos,
				       ich_report, ich_report_len);
}

static const struct proc_ops ich_proc_ops = {
	.proc_read	= ich_proc_read,
	.proc_write	= ich_proc_write,
	.proc_lseek	= default_llseek,
};

static int __init ich_init(void)
{
	if (!proc_create("iscandar_cycles_harness", 0644, NULL,
			 &ich_proc_ops))
		return -ENOMEM;
	pr_info("iscandar_cycles_harness: ready; write to "
		"/proc/iscandar_cycles_harness to run\n");
	return 0;
}

static void __exit ich_exit(void)
{
	remove_proc_entry("iscandar_cycles_harness", NULL);
}

module_init(ich_init);
module_exit(ich_exit);

MODULE_DESCRIPTION("ICH3 cycles harness: vmalloc-door timing distributions with sorted-sample export, nano and tiny, serving vs control, probe-labelled");
MODULE_LICENSE("GPL");
