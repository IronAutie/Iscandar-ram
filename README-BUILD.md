# Building Paper 3's Fubuki guest

Part of the Paper 3 archive, finalized 2026-12-03. Build on
telesart, in the foreground, one step at a time, as the bench rule
requires. Paths below are the bench paths of record; adapt them
only where your tree lives elsewhere.

## Base tree

Linux 6.12.116, from the kernel.org tarball
`linux-6.12.116.tar.xz`. Verify its SHA-256 against the published
value before use. The bench tree of record is `~/linux-6.12.116-kr`
(the kr15 lineage; the harness build below names kr15 explicitly).

## Patches, in order

Apply in `build/kernel/patch/`, in numeric order, 0001 through 0014:

- 0001 kernel core (new `mm/iscandar/`, bookkeeping sections,
  `/proc/iscandar`, `iscandar_hold` boot parameter)
- 0002 slab centers
- 0003 cache setup
- 0004 vmalloc backing
- 0005 second ring and bulk
- 0006 registry form check
- 0007 beam free gear success code
- 0008 register at cache create
- 0009 aligned grants and ksize
- 0010 vmalloc free by pages
- 0011 vmalloc zero term
- 0012 account breakpoint pads
- 0013 step counters
- 0014 self repair on free (dynamic page repair)

Each patch was rebased against the real tree on telesart; the
rebased forms live in `build/kernel/patch/rebased/`. The patch
directory's own `README.md` and `MANIFEST.md` are the record of
what each patch touches. Note: that older patch README still says
"mass" in places. The paper's plain word is bookkeeping memory.
Do not copy the old wording into new text.

## Patch 0015: configuration, not code

Patch 0015 is a promotion, not an addition. Ten symbols move from
module to built in, so the USB storage chain exists before any
insertion. Apply `0015-plug-and-play.config` in the build tree,
then `make olddefconfig`:

```
scripts/config --enable USB_COMMON --enable USB \
  --enable USB_XHCI_HCD --enable USB_XHCI_PCI \
  --enable SCSI --enable BLK_DEV_SD \
  --enable USB_STORAGE --enable USB_UAS \
  --enable VFAT_FS --enable EXFAT_FS
```

EXT4_FS is already built in and is not part of the delta. The rest
of 0015 is not kernel code: the QEMU launch gains a qemu-xhci
controller, and the guest image gains the automount rule that
presents an inserted drive at `/home` (with `/iso` beside it).
See `PATCH-0015-NOTE.md` sections 9 and 10.

## Kernel build and link check

Build in the foreground. A clean build of record finished with
bzImage 10,916,352 bytes (2026-11-21 build). After the link, check:

- `.iscandar_state` is 561,424 bytes (beam 266,512 plus ledger
  262,144 plus registry 32,768, with 194 caches)
- `.iscandar_arena` is 536,870,912 bytes (512 MiB, 131,072 pages
  of 4 KiB; 84 fixture pages, 130,988 pages net served)

Use `build/link-check.sh` where it applies to your tree.

## Guest image (ELBE)

Build input: `build/elbe/fubuki-iscandar.xml`. The build of record
ran, in the ELBE initvm form:

```
elbe initvm submit /home/andrew/telezart/fubuki-iscandar.xml
```

The path is the bench path of record: telesart is the machine,
telezart is the software, and the XML lives in the software's
directory on that machine. The file as archived here is
`build/elbe/fubuki-iscandar.xml`.

The resulting image of record is `fubuki.img`, 2,097,152,000 bytes,
root on `/dev/vda1`, built 2026-11-22 with validation no errors.

## What is not in this build

Patch 0014's push is a separate step from building. The archive
builds from the patch files in this directory, not from a pushed
commit. Do not treat a successful local build as a pushed archive.
