# ICH3 figure captions: DRAFT, for Andrew's check only
# Not inserted into paper-3.tex or Overleaf.
# UPDATED 2026-11-29 evening (America/Los_Angeles) to Andrew's pooled-ruler ruling
# of tonight's session (2026-11-30 02:55-03:53 UTC). This supersedes the earlier
# version of this file, which used per-set serving-median normalization: the
# serving median stood at 1 in every panel. Andrew rejected that scheme because
# it recenters each panel on Iscandar and cannot show Iscandar wandering, then
# rejected the shared serving ruler (one fixed point by construction) and ruled
# for the pooled ruler in his words: "I want the pooled ruler. It says the same
# thing but is less vulnerable to accusations of fixing."
# Rule followed: no em dashes in drafted text; no point in either figure sits
# anywhere by construction.

## Allocation figure (fig:ich3-alloc-distributions)

\caption{Time performance of memory allocation by Iscandar (blue solid curve) versus Buddy System (dashed curve) as experienced by tests run under a patched version of Debian (Fubuki).\\
The horizontal axis is the QEMU simulated microprocessor cycles taken by each allocation, whether Iscandar or buddy system, divided by the median of cycles taken by all the allocations timed for this figure. Both curves were measured at the same door, the vmalloc call: in the serving boot the Iscandar translation layer supplies the pages, and in the control boot the stock vmalloc path supplies them from the buddy allocator. Both boots ran the same binary, loop, sizes and counts: 1,000 warm-up pairs, then 10,000 timed pairs at each of 1, 8, 16 and 32 pages, with allocation and deallocation timed separately. The vertical axis is the share of the 10,000 calls in each bin, in percent, plotted on a log scale.}

Body text following the figure (Andrew's paragraph of 2026-11-30T03:53 UTC, with the two tightenings he was given in reply: the page key stated once, and "shift with" in place of "shift in proportion to"):

\noindent The median of all 80,000 samples is 32,030 cycles. On that ruler, Iscandar's medians for 1, 8, 16 and 32 pages stand at 0.86, 0.91, 0.97, 1.12, and the control's at 0.39, 1.00, 1.73, 3.18.

\noindent Note how Iscandar's medians stay near one place, while the Buddy System's medians shift with the number of pages requested.

## Deallocation figure (fig:ich3-free-distributions)

\caption{Time performance of memory deallocation by Iscandar (blue solid curve) versus Buddy System (dashed curve) as experienced by tests run under a patched version of Debian (Fubuki).\\
The horizontal axis is the QEMU simulated microprocessor cycles taken by each deallocation, whether Iscandar or buddy system, divided by the median of cycles taken by all the deallocations timed for this figure. Both curves were measured at the same door, the vmalloc call: in the serving boot the Iscandar translation layer supplies the pages, and in the control boot the stock vmalloc path supplies them from the buddy allocator. Both boots ran the same binary, loop, sizes and counts: 1,000 warm-up pairs, then 10,000 timed pairs at each of 1, 8, 16 and 32 pages, with allocation and deallocation timed separately. The vertical axis is the share of the 10,000 calls in each bin, in percent, plotted on a log scale.}

Body text following the figure (parallel construction, same tightenings):

\noindent The median of all 80,000 samples is 20,212 cycles. On that ruler, Iscandar's medians for 1, 8, 16 and 32 pages stand at 0.70, 0.84, 1.01, 1.42, and the control's at 0.34, 0.72, 1.21, 2.18.

\noindent Note how Iscandar's medians stay near one place, while the Buddy System's medians shift with the number of pages requested.

## Statistics thesis sentence, settled tonight (2026-11-30T03:20 UTC)

"The buddy system's timing center wanders with size, Iscandar's distribution is scale-invariant, and that difference is one of kind, not amount." Guard recorded in the same session: state the claim as timing predictability, not reliability of results; the buddy system returns correct memory. The "first time real science" framing stays out of the paper until a literature pass backs a narrower version.

## Setting elements included, and their sources
- Pooled ruler and medians: allocation ruler 32,030 cycles over all 80,000 timed allocation samples; deallocation ruler 20,212 cycles over its 80,000 samples; median lists as above (chat, 2026-11-30T03:37 UTC and T03:53 UTC).
- Caption head: Andrew's own wording (2026-11-30T03:34 UTC and T03:41 UTC), kept verbatim. A tighter alternative was offered in reply at T03:43 UTC ("Performance in time of memory allocation by Iscandar (blue solid curve) versus Buddy System (dashed curve), as measured by tests run under a patched version of Debian (Fubuki).") and Andrew has not ruled on it; it is recorded here only, not substituted.
- Door and paired design: ICH3 measured at the vmalloc door on both sides, same binary, loop, sizes and counts, 1,000 warm-up pairs then 10,000 timed pairs per size, alloc and free timed separately (memory record, claim bc191b340abf82acf7804bad0b83791a).
- Stock vmalloc pages come from the buddy allocator, checked against the 6.12 source in chat (2026-11-30T01:52 UTC).

## Still owed before paste
- Overflow / axis-end counts under the pooled ruler: the earlier draft's "axis ends at 10^2, at most 19 calls of 10,000 in any set" was computed under the superseded per-set normalization and is NOT carried forward. The pooled-ruler rebuild's overflow counts were mentioned in chat (2026-11-30T03:00 UTC, for the intermediate shared-ruler rebuild) but no pooled-ruler maxima are in the record used here. Recompute from the rebuilt figures before any caption states an axis end or an overflow count.
- Whether the figures as rebuilt on disk match the pooled ruler: the rebuild was reported in chat (2026-11-30T03:37 UTC); no figure file in this directory was checked against it in this update.
