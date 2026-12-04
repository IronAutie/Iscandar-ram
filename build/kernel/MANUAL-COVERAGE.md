# Manual coverage: the Memory Allocation Guide's calls and their Iscandar adaptations

Built 2026-11-24 at Andrew's direction ("make certain all alloc and free
calls listed in it are covered by Iscandar; show me that each one has a
corresponding Iscandar adaptation call").

Basis: `Documentation/core-api/memory-allocation.rst` (the Memory
Allocation Guide, 188 lines) in the applied tree
`~/workspace/kernel-trees/linux-6.12.116-kr`, read in full. Every mapping
below was verified by reading the door branch in that tree the same day.
The adaptation API is `include/linux/iscandar.h`: `iscandar_alloc`,
`iscandar_free`, `iscandar_free_by_page`, `iscandar_grant_size`, and the
registry calls `iscandar_cache_lookup` / `iscandar_cache_register` /
`iscandar_cache_unregister`.

Door census, checked tree-wide 2026-11-24: outside `mm/iscandar/`, door
branches live in exactly five source files: `mm/slub.c`, `mm/vmalloc.c`,
`mm/percpu.c`, `mm/slab_common.c`, `lib/genalloc.c`, plus the two headers
`include/linux/iscandar.h` and `include/iscandar_bridge.h`. (The
2026-11-24 morning census named four; it was scoped to `mm/`.
`lib/genalloc.c` is the fifth.)

Dispositions: SERVED (a door branch calls the adaptation), COMPOSITION
(no branch of its own; every path it can take lands on a door), SUBSTRATE
(no door, by Andrew's ruling: the page allocator stands underneath),
MOOT (not present in Fubuki's build), OPEN (not established).

## Allocation calls named in the Guide

| # | Guide call | Path in the applied tree | Iscandar adaptation | Disposition |
|---|------------|--------------------------|---------------------|-------------|
| 1 | kmalloc (small) | kmalloc caches -> `slab_alloc_node` (mm/slub.c:4218) | `iscandar_alloc(s->object_size, s->align, cache_id)`; ctor run at the door; `__GFP_ZERO` memset at the door | SERVED |
| 2 | kzalloc | kmalloc family with `__GFP_ZERO` -> same center | same door; the door's memset is the zeroing | SERVED |
| 3 | kmalloc_array, kcalloc | wrappers over kmalloc / kzalloc | same door by composition | SERVED |
| 4 | kmalloc, large (above cache maximum) | `__kmalloc_large_noprof` (mm/slub.c:4358) | `iscandar_alloc(size, 0, 0)`; `__GFP_ZERO` memset at the door | SERVED |
| 5 | krealloc, krealloc_array | `krealloc_noprof` (mm/slab_common.c:1323) -> `__do_krealloc` | `__ksize` door (row 23), kmalloc door, kfree door | COMPOSITION |
| 6 | kmem_cache_create, kmem_cache_create_usercopy | `__kmem_cache_create_args` (mm/slab_common.c:384); registration at the exit of `do_kmem_cache_create` (mm/slub.c:6214, patch 0008); boot-cache identity followed in `bootstrap` (mm/slub.c:6045) | `iscandar_cache_register(s, object_size, align, flags)` | SERVED (control path) |
| 7 | kmem_cache_alloc and wrappers (alloc_node, zalloc, alloc_lru) | `slab_alloc_node` (mm/slub.c:4218) | `iscandar_alloc` under the registry id; a cache with no registry entry after ready is refused with a printed finding, not a fallback | SERVED |
| 8 | kmem_cache_alloc_bulk | `__kmem_cache_alloc_bulk` (mm/slub.c:5042) loops over `slab_alloc_node`, one call per object | the row 7 door, per object | SERVED in Fubuki's configuration (SLUB_TINY not set). The SLUB_TINY twin body calls `__slab_alloc_node` directly and would bypass the door; outside this build's configuration, noted not hidden |
| 9 | vmalloc, vzalloc, and derivatives (vmalloc_node, vzalloc_node, vmalloc_user, __vmalloc) | `__vmalloc_node_range` -> `vm_area_alloc_pages` (mm/vmalloc.c:3620) | `iscandar_alloc(nr_pages << PAGE_SHIFT, PAGE_SIZE, 0)`; pages filled by `iscandar_offset_to_page(iscandar_ptr_to_offset(run) + i*PAGE_SIZE)` | SERVED, with the flag gap in the next section: `__GFP_ZERO` was not consumed at this door (the KR7/KR8 fault; vzalloc relies on it). Patch 0011 closes it: authored, desk-applied, desk-compiled clean (commit 23ae0df); the bench sequence remains |
| 10 | alloc_pages, __get_free_pages family | mm/page_alloc.c carries no adaptation branch | none | SUBSTRATE by ruling (2026-11-10 reconciliation: the page-direct family is the declared exception) |
| 11 | kvmalloc, kvzalloc, kvmalloc_array, kvmalloc_node | `__kvmalloc_node_noprof` (mm/util.c:650), no branch of its own | kmalloc first (row 1/4 door), vmalloc on fallback (row 9 door) | COMPOSITION. The 2026-11-20 address-range check (arena wholly above the vmalloc end) is what makes row 21's partition exact |
| 12 | percpu allocation (__alloc_percpu, alloc_percpu) | not named in the Guide; covered anyway: `pcpu_alloc_noprof` (mm/percpu.c:1747) | `iscandar_alloc(size * num_possible_cpus(), align, 0)`; the door memsets the run itself | SERVED (beyond the Guide) |
| 13 | cma_alloc | mm/cma.c carries no adaptation branch | none | MOOT for Fubuki: CONFIG_CMA is not set in the build's configuration (checked 2026-11-12). Reopens if a future configuration enables CMA |
| 14 | zs_malloc | mm/zsmalloc.c carries no adaptation branch | none needed: see the examination below | CLOSED 2026-11-24: zsmalloc IS in Fubuki's build (CONFIG_ZSMALLOC=y in telezart-kconfig, and zswap's default zpool). Disposition SUBSTRATE: its object storage is page-allocator supply (`alloc_page`, mm/zsmalloc.c:993) under the row 10 ruling; its metadata (handle and zspage caches, created at mm/zsmalloc.c:302 and :311) rides the slab doors like any cache |
| 15 | dma_alloc* family | kernel/dma carries no adaptation branch; the family rides the page allocator | none | SUBSTRATE by the row 10 ruling (reconciliation: DMA-coherent allocations are served through the substrate path) |

## Freeing calls named in the Guide

| # | Guide call | Path in the applied tree | Iscandar adaptation | Disposition |
|---|------------|--------------------------|---------------------|-------------|
| 16 | kfree | mm/slub.c:4864 | range test `iscandar_ptr_in_arena` -> `iscandar_free(object, 0)` | SERVED |
| 17 | kmem_cache_free | mm/slub.c:4828 | range test -> `iscandar_free(x, iscandar_cache_lookup(s))` | SERVED |
| 18 | kmem_cache_free_bulk | mm/slub.c:5012 | per-pointer range decision; arena pointers go home one by one, the rest are compacted to the stock body | SERVED |
| 19 | _rcu flavors (kfree_rcu, kmem_cache_free_rcu) | defer into kfree / kmem_cache_free | rows 16/17 by composition; `kmem_cache_destroy`'s door notes the kvfree_rcu_barrier for in-flight rcu frees | SERVED |
| 20 | vfree | mm/vmalloc.c:3452 (patch 0010) | door decided by the first page: `iscandar_page_in_arena(vm->pages[0])` -> `iscandar_free_by_page(vm->pages[0])`; the stock accounting around it is kept, only the page return differs | SERVED |
| 21 | kvfree, kvfree_sensitive | mm/util.c:696, no branch of its own | partition by `is_vmalloc_addr`: vmalloc-born -> vfree (row 20), kmalloc-born -> kfree (row 16) | COMPOSITION, partition exact per the 2026-11-20 address-range check |
| 22 | kmem_cache_destroy | mm/slab_common.c:521 | `iscandar_cache_unregister(s)` | SERVED (control path) |
| 23 | __ksize (not a free; the size query krealloc and the _size helpers stand on) | mm/slab_common.c:1046 (patch 0009) | `iscandar_ptr_in_arena` -> `iscandar_grant_size(object)`, the ledger being the grant's size record | SERVED |

Beyond the Guide, also covered: gen_pool allocation and free
(lib/genalloc.c:302 and :521 call `iscandar_alloc` / `iscandar_free`
under the served-set gate noted at chunk add, lib/genalloc.c:211), and
free_percpu (mm/percpu.c:2284, range test -> `iscandar_free`). Mempool
carries no branch and rides its backings, which are rows above.

## Flag terms the Guide names, as the doors stand

The Guide's second half is flags. Read against the door code:

- `__GFP_ZERO`: consumed at the slab doors (memset in `slab_alloc_node`
  and in `__kmalloc_large_noprof`) and at the percpu door (memset of the
  whole run). At the vmalloc door, patch 0011 adds the memset:
  authored, desk-applied, desk-compiled clean (commit 23ae0df); the
  bench sequence remains.
- `__GFP_ACCOUNT` (GFP_KERNEL_ACCOUNT): not consumed. The door path in
  `slab_alloc_node` returns before the stock memcg accounting hooks, so
  door grants carry no kmem accounting. Andrew's ruling (2026-11-24):
  no accounting is implemented, and no call into the core is made for
  it on either side; at each door where stock would spend the term
  (the charge point on the alloc doors when the flag is raised, the
  uncharge point on the free doors) the door carries a breakpointable
  statement and nothing else: a landing pad in his style, so a
  debugger can stop on any use, with no state kept and the ledger
  untouched. Built as patch 0012 (commit f061b3c): alloc seats
  guarded by the flag in slab_alloc_node, __kmalloc_large_noprof,
  vm_area_alloc_pages, and pcpu_alloc_noprof (percpu carries the
  term in stock; gen_pool takes no gfp, so no seat exists there);
  free seats at the uncharge point of kmem_cache_free, kfree,
  kmem_cache_free_bulk, vfree, and free_percpu. The free call
  carries no flag, so a free seat is reached by every door free:
  the pair seat, not a detector; the alloc seats are the
  detectors. Desk checks: apply-check byte-identical, all three
  objects compile clean, pad symbols present. Bench sequence
  remains.
- `__GFP_NOFAIL`: not honored; a door refusal is NULL, the doors' failure
  shape. Refused by design (a deterministic allocator does not loop), the
  ruling to be written into the paper's terms.
- Reclaim terms (`__GFP_RECLAIM`, `__GFP_DIRECT_RECLAIM`,
  `__GFP_NORETRY`, `__GFP_RETRY_MAYFAIL`): no reclaim exists in the
  engine; a request fits exactly or refuses. The semantics differ from
  stock by design, and the difference is the product.
- Atomic context (GFP_ATOMIC, GFP_NOWAIT): served. The core call runs
  inside the irqsave section and does not sleep, so atomic callers are
  not refused; the percpu door's comment states this in so many words.
- Node and zone terms (NUMA node arguments, GFP_DMA, GFP_DMA32,
  GFP_HIGHUSER and family): not consumed. The build is a single-arena
  uniprocessor; DMA requests go substrate (row 15). Refused by design
  under the paper's stated embedded scope.

## Open items this table leaves

1. Patch 0011 (vmalloc door `__GFP_ZERO` memset): authored,
   desk-applied, and desk-compiled clean (commit 23ae0df). Andrew
   ruled 2026-11-24 that the fix was already resolved and only its
   formal inclusion was owed. Remaining: the bench sequence (push,
   pull, apply, foreground rebuild, KR9).
2. `__GFP_ACCOUNT`: ruled 2026-11-24 (see the flag section) and
   built as patch 0012 (commit f061b3c): breakpointable statements
   at the doors, no call, no state. Bench sequence remains.
3. zs_malloc (row 14): examined 2026-11-24, at Andrew's direction.
   Findings: `zs_malloc` returns an opaque handle, not a pointer;
   objects are reached through `zs_map_object` and released by
   `zs_free`. Its storage is whole pages from `alloc_page` (the file's
   only page source, mm/zsmalloc.c:993), which is the page-direct
   family, substrate by ruling. Its bookkeeping (the handle cache and
   the zspage cache, `kmem_cache_create` at mm/zsmalloc.c:302 and :311)
   is ordinary cache traffic and is door-served. In this tree its
   direct caller is zram (drivers/block/zram/zram_drv.c); zswap
   reaches it through the zpool API. So no adaptation call exists
   because the substrate ruling already covers the only supply it
   draws on; dooring zs_malloc itself would mean replacing a second
   allocator's interior, which no ruling calls for. One grep on
   telesart still settles whether it is in Fubuki's build at all:
   `grep -E 'CONFIG_(ZSMALLOC|ZSWAP|ZRAM|CMA)' ~/linux-6.12.116-kr/elbe-build-*/telezart-kconfig`
   Settled the same evening by the grep's output from telesart:
   CONFIG_ZSMALLOC=y, CONFIG_ZSWAP_ZPOOL_DEFAULT_ZSMALLOC=y (zswap
   itself is built but CONFIG_ZSWAP_DEFAULT_ON is not set, so it is
   off unless enabled), CONFIG_ZRAM=m, and CONFIG_CMA not set (row 13
   confirmed by the same output). Row 14 is therefore CLOSED with
   disposition substrate: built, standing on the page allocator, its
   caches on the doors. No gap and no new ruling. (The desk tree's
   own .config, the defconfig-derived check config and not Fubuki's,
   has ZSWAP and ZRAM off and no ZSMALLOC; it would have given the
   wrong answer, which is why the build's config was the one to ask.)
