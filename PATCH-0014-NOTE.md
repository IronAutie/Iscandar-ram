# Patch 0014: self-repair of the arena's image mapping — design note

Status: DRAFT for the author's check. Nothing committed,
nothing applied to any tree of record. The diff is
`build/kernel/patch/0014-self-repair-on-free.patch`;
all work was done in `build/kernel/kr13-scratch/`
(`pristine/` = core.c as it stands with patches
0001–0013 applied, taken from kr12-scratch's work
copy; `work/` = the patched copy; `build-tree/` = a
full copy of the staged tree used for the compile
check).

Purpose: close the defect KR12 diagnosed and
reproduced (2026-11-27). The arena is a section of
the kernel image, so its pages are highmap pages, and
the kernel's protection machinery mirrors a
protection change made on any other mapping of such
a page into the image mapping (cpa_process_alias,
arch/x86/mm/pat/set_memory.c). Module memory is
served by the vmalloc door from the arena; the module
loader sets its init sections read-only in the
vmalloc mapping (module_enable_ro,
kernel/module/strict_rwx.c), the change is mirrored
into the image entries, and the init pages are freed
at the end of the load with read-only image entries
left behind. Nothing in the stock design restores
them: a stock vmalloc page has no image alias to
restore. The engine's books are offsets and stayed
correct throughout (violations 0 across both faulting
boots); a recycled page faulted on its first write
through the slab door, twice, on two different
recycled init pages (arena offset pages 34,957 and
54,936), each time within a fraction of a second of
a module load. No earlier test loaded a module,
which is why eleven boots stayed quiet.

Andrew's ruling (2026-11-27): "self-repairing is
mandatory." The layer does not depend on other
subsystems leaving its pages alone, and it does not
refuse the allocations that expose it; it restores
its own mapping state.

## 1. What the diff changes

One file: mm/iscandar/core.c, +124 −2. No engine
text is touched (R9 stands for this patch), and no
other door changes: every door's recycling funnels
into iscandar_free, so one implementation covers
all sources.

- **Includes (+3)**: `<asm/pgtable.h>` and
  `<asm/tlbflush.h>`, for lookup_address, the entry
  constructors and flags, and flush_tlb_one_kernel.
- **The repair section (+~105)**, placed after the
  step ledger: a header comment stating the mechanism
  and the ruling in plain words; two counters,
  `iscandar_repairs` and `iscandar_repairs_failed`;
  the data template macro `ISCANDAR_DATA_FLAGS`
  (_PAGE_PRESENT | _PAGE_RW | _PAGE_ACCESSED |
  _PAGE_DIRTY | _PAGE_GLOBAL | _PAGE_NX);
  `iscandar_repair_page(page)`, the per-page check
  and repair; and `iscandar_repair_run(start, total)`,
  the run loop over it.
- **The seat in iscandar_free (+14, and one added
  local)**: after the ledger record is decoded into
  (start, total) and before the pointer is
  reconstructed and beam_free is called, the run's
  image entries are vouched for and repaired. On a
  repair failure the free fails closed in the free
  path's standing shape: repairs_failed and
  violations are counted, the lock is released, an
  error is printed, and the books stay exactly as
  they are, so the run does not re-enter the pool.
- **The state read (+2 −2)**: the counters line
  gains `repairs %llu repairs_failed %llu`, in the
  same style as the existing counters.

The per-page repair, exactly: the page's arena
address is walked with `lookup_address(va, &level)`.
The correct content is fully determined: physical
address = the arena's physical base (the frame of
`iscandar_offset_to_page(0)`, the computation the
core already uses) plus the page offset, under the
data template. At PG_LEVEL_4K the wanted entry is
that phys with the template (low bits 0x163 plus the
NX bit, the form the bench dumps read on sound
pages); at PG_LEVEL_2M it is the 2 MiB block's phys
with the template plus _PAGE_PSE (the 0x1e3 form).
An entry that already equals the wanted entry is
left alone. An entry that differs is rewritten with
set_pte / set_pmd and its translation flushed with
flush_tlb_one_kernel(va), and iscandar_repairs is
incremented once per entry actually rewritten. No
entry (lookup_address returns NULL) or a level this
repair does not write (PG_LEVEL_1G, PG_LEVEL_512G,
PG_LEVEL_NONE) returns an error and fails the free
closed, as above.

## 2. Judgment calls (author to rule)

1. **The repair runs before beam_free, not after.**
   The design as sketched said "per page, before the
   page is marked free in the engine's books." This
   draft vouches for the run before the store takes
   it back at all: the whole free runs inside the
   engine's spin section, so no allocation can
   interleave, and a failed repair leaves engine and
   ledger in exact agreement (both still show the
   run granted), instead of a run the store has
   taken back but the ledger still holds. The cost
   is that the repair also runs on frees that
   beam_free would then refuse (the overlay /
   double-free class): the repair is idempotent and
   decision-free, so the extra passes change no
   outcome, only a few walks.
2. **A 2 MiB repair rewrites the whole block entry
   for one freed page.** That is sound here because
   the correct entry is uniform across the arena:
   every arena page wants its own phys under the
   same template, so a partially live block wants
   exactly the entry the repair writes. The repair
   can therefore never make a live neighbour worse;
   it can only restore the block's one correct form.
3. **Two counters, not one.** `repairs` counts
   entries actually rewritten (the design's counter).
   `repairs_failed` counts frees failed closed by
   the repair; those also increment the existing
   `violations`, because a page the layer cannot
   vouch for is the same class of finding the free
   path already records there (R12). If the author
   wants the failure carried by violations alone,
   deleting the counter and its /proc field is a
   two-line change.
4. **flush_tlb_one_kernel is the flush.** It is the
   6.12 header's named single-address kernel flush
   (arch/x86/include/asm/tlbflush.h), INVLPG-class,
   and it flushes global translations on the local
   CPU. On Fubuki's single CPU that is complete. On
   a future multi-CPU build, another CPU could hold
   a stale translation of a repaired entry; the
   single-address flush was the design's specified
   action, so the wider flush is not taken here, but
   the point is on the record for the author.

## 3. Desk check (what was run, and the results)

1. **Apply check**: the patch applies cleanly
   (`patch -p1`, dry-run then real) to the pristine
   0013-applied core.c, and the applied result is
   byte-identical to the work copy the diff was
   generated from.
2. **Sequence check**: in a full copy of the staged
   tree (patches 0001–0012 applied, as staged), the
   repo's 0013 patch and then 0014 both apply
   cleanly in sequence, and the resulting core.c is
   byte-identical to the work copy.
3. **Kernel compile**: in that same copied tree,
   mm/iscandar/core.o was compiled with the exact
   command line recorded in the tree's own
   .core.o.cmd. It compiles with no errors and no
   warnings (an empty diagnostic log). The unpatched
   (0013-only) core.c compiled the same way as a
   baseline, also clean, so the patch adds no
   warnings. The resulting object references
   lookup_address and flush_tlb_one_kernel as
   external symbols and carries the two counters in
   its data, as expected. Limits, stated plainly:
   objtool post-processing did not run and no link
   was attempted (the same environment gap the 0013
   note records: this VM lacks the libelf headers a
   full make wants). The bench build on telesart
   remains the full compile and link check, as with
   every patch in the set.
4. **Symbol check**: every symbol the patch uses is
   verified present in the 6.12.116 staged tree.
   lookup_address is declared in
   arch/x86/include/asm/pgtable_types.h and defined
   and exported in arch/x86/mm/pat/set_memory.c; for
   a large PMD it returns the PMD entry pointer cast
   to pte_t*, and the tree's own protection code
   casts it back to (pmd_t*) exactly as this patch
   does. flush_tlb_one_kernel is declared in
   arch/x86/include/asm/tlbflush.h and defined in
   arch/x86/mm/tlb.c. set_pte, set_pmd, __pte, __pmd,
   pte_val, pmd_val, the _PAGE_ flags, PG_LEVEL_4K /
   PG_LEVEL_2M, and PMD_MASK are all in the x86
   pgtable headers the new includes pull in.
5. **Template check**: the wanted entries compose
   to the exact values the bench dumps read on sound
   pages at KR12: low bits 0x163 (plus NX) at 4K and
   0x1e3 (plus NX) at 2 MiB.

No behavioural desk check is claimed: the repair's
effect exists only against a live page table, and
the bench is its first test.

## 4. What remains for the bench (KR13)

Build the full set (0001–0014) as the shipping build
is built, boot it, and run the KR12 sequence that
produced the fault, expecting the opposite outcome:

1. Boot to login; /proc/iscandar reads state ready,
   refusals 0, violations 0, repairs 0,
   repairs_failed 0.
2. Run the exerciser; its run matches prediction as
   at KR11 and KR12, and /proc still reads clean.
   Repairs may stay 0 here: no module has loaded, so
   nothing has written an arena image entry.
3. Load the harness module (insmod), the KR12
   trigger. Then drive slab traffic that forks, the
   traffic that faulted (a shell loop spawning
   processes is the bench's simplest form; udevd's
   own forking on the module uevent may suffice, as
   it did twice at KR12).
4. Expected: no fault, udevd alive, and /proc reads
   repairs at least 1 (the module's freed init pages
   passing through a free with their mirrored
   read-only entries repaired), repairs_failed 0,
   violations 0. The exact repairs figure is the
   bench's to produce: it counts entries rewritten,
   and a 2 MiB block repaired once serves every page
   in it.
5. The harness itself still aborts on its /proc
   state read (the __kernel_read defect found at
   KR12); that is a separate, already-diagnosed
   instrument fault, not a KR13 finding. Its fix
   still awaits the author's ruling, and Boot B
   (the iscandar_hold control) is still held until
   the author rules on the sequence.

## 5. Risks and open points

- **First live exercise is the bench's.** The desk
  proves the patch applies, compiles, and names real
  symbols; it cannot prove the repair fires, because
  nothing at the desk writes a mirrored entry. KR13
  step 4's repairs count is the first evidence.
- **Cost**: one lookup_address walk per freed page,
  inside the spin section, on the free path only.
  Frees already carry the ledger and latency work
  there; the allocation path and its measured step
  and cycle figures are untouched. A boot's
  worst_cycles on the free side may read slightly
  higher for the walk, the same caveat class as
  0013's counters.
- **The 1G level fails closed.** If the arena's
  mapping is ever built with 1 GiB entries, every
  free would fail closed and the engine would jam
  shut on the first free, loudly, with
  repairs_failed and violations counting. The bench
  build's mapping is 2 MiB and 4K (measured at
  KR12), so this is a stated boundary, not an
  expected event; extending the repair to write a
  correct 1G entry is possible if the author wants
  the level covered rather than refused.
- **Concurrency premise**: the repair and its
  counters rest on the standing discipline that
  every engine entry runs inside core.c's
  spin_lock_irqsave section. iscandar_free is the
  repair's only caller and holds the lock across
  it. lookup_address itself is a bare walk, used by
  the tree in atomic contexts (kfence), and the
  write and flush sleep nowhere, so the free path's
  atomic discipline (R2) is kept.

## Customization addendum (2026-11-28, evening)

Andrew's ruling (2026-11-28 20:05): patch 0015 will not be implemented; patch 0014 is customized instead. The patch file 0014-self-repair-on-free.patch now carries two features: the self-repair as written and verified at Test 13, unchanged, and the steal instrument. The instrument reads the paravirt steal clock beside the cycle count at the cycle ledger's two seats (iscandar_alloc, iscandar_free), accumulates steal_total_ns per class, and subtracts each call's steal (converted by tsc_khz, clamped at zero) to keep a worst_cycles_adj per class beside the raw worst_cycles. /proc/iscandar appends worst_cycles_adj and steal_total_ns to the class line; the raw fields are first and unchanged. Where no steal clock is registered, on bare metal above all, the clock reads zero and the adjusted figures equal the raw ones exactly. Desk verification: the combined patch was generated against the 0013 state (recovered by reversing the original 0014), applies forward to a file identical to the desk tree's core.c, and that core.c compiles clean with the tree's saved build command (this VM lacks the libelf headers objtool wants, so the kbuild route stops at objtool; the gcc step itself is the compile check, as before). Bench verdict is still owed: the next test is the steal instrument's, as Test 13 was the repair's.

Addendum (2026-11-29): bench verdict delivered at Test 14. The customized patch was applied in a clone of the KR13 tree (original 0014 reversed first; both patch files hash-verified; resulting core.c byte-identical to the desk tree's). Opening reading: state ready, count 45091 = 84 + 45007, refusals 0, violations 0, repairs 58, repairs_failed 0. steal_total_ns read 0 on every class and worst_cycles_adj equalled worst_cycles throughout: the rig's QEMU venue credits the guest no steal, so adjusted equals raw, as it will on bare metal. Exerciser matched (fifth consecutive). Harness insmod clean; repairs 59 after the load. Three hundred fork/exec iterations quiet. Final count 45028 = 84 + 44944. Clean power-down.
