# Iscandar-ram: Paper 3 archive

The archive README for Paper 3, finalized 2026-12-03. It replaces
the earlier README in this directory, which predated the built
system.

## What this archive is

Paper 3 of the Iscandar series: *Debian to Iscandar: Full Speed Ahead!*
Subtitle: *Installing the RAM*.

Paper 1 presented Iscandar, a deterministic memory allocator of
arbitrary radix. Paper 2 showed by replay of a recorded Debian boot
load that the design scales to carry that load. Paper 3 implements
the allocator in a running system: a translation layer in a Debian
Trixie kernel reroutes the kernel's random-access memory allocation
calls to Iscandar, which serves them from a 512 MiB arena of 4 KiB
pages, carried in the kernel image in its own section. The buddy
allocator still serves startup and the page-level needs of the
system itself. The resulting guest, Fubuki, boots under QEMU to a
login and runs applications with its allocation calls served by
Iscandar.

Papers 1 and 2 are archived with Zenodo DOIs 10.5281/zenodo.23748412
and 10.5281/zenodo.24044354. Paper 3 is archived with Zenodo DOI
10.5281/zenodo.24810540 (release v1.2.1; v1.2.0 carries the same
content and was published just before the Zenodo integration was
enabled for this repository).

The stack of repositories:

- `iscandar`: the k=3 theory and engine (Paper 1, the monograph).
- `iscandar-k4`: the k=4 extension and the boot-replay replication package (Paper 2).
- `Iscandar-ram`: the live system (Paper 3).

## How the pieces fit

- `paper-3.tex`: the manuscript, version 11. The paper speaks
  throughout of Iscandar bookkeeping, its states (closed, ready),
  and serving.
- `build/kernel/patch/`: the kernel patch series, 0001 to 0014, plus
  the 0015 configuration fragment (`0015-plug-and-play.config`).
  See `README-BUILD.md` for the apply order and the counts: 5
  build patches, 7 fixes, 2 instruments, 1 configuration, 15 total.
  `MANIFEST.md` in that directory accounts for every allocation
  center the coverage audit names.
- `build/elbe/fubuki-iscandar.xml`: the ELBE build input for the
  Fubuki guest image.
- `exerciser/`: the declared-load exerciser (`exerciser.c`,
  `iscandar-exerciser.service`, `Makefile`). Its runs matched
  their predictions in Tests 11 through 15.
- `build/kernel/kr12-scratch/harness/ich3/`: the ICH3 timing
  harness, the dataset of record for the Statistics figures.
  `iscandar_cycles_harness_ich3.c` and its `Makefile`.
- `data/`: census and coverage records from the effort, including
  `MANUAL-COVERAGE.md` in `build/kernel/`.
- ICH3 exports of record: `ich3-serving.txt` and `ich3-control.txt`
  (16 sets, 10,000 sorted samples each, 160,000 samples in all),
  archived with the harness in `build/kernel/kr12-scratch/harness/ich3/`.

## How to use this archive

1. Read `README-BUILD.md` to build the kernel and the guest image.
2. Read `README-RUN.md` to boot Fubuki, run the exerciser, and run
   the timing harness.
3. Read the paper for what was measured and what it means. The
   venue note in `README-RUN.md` states which numbers are
   reproducible across rigs and which are priced by this bench rig.

## Authorship note

The ideas and theories are the author's own. Muse's help was
mechanical only, given at the author's direction: assembling, running,
and graphing test data, and checking the format of the paper. See
the Acknowledgements in `paper-3.tex` for the author's own words.
