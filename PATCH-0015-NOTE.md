# Patch 0015: private mapping of the arena, windows closed (design note)

Status: SPECIFICATION ONLY, recorded at the author's
direction 2026-11-28. Nothing built, nothing applied
to any tree. The patch does not exist yet. This note
is the setup: the specification the patch will be
built to, the touch points a builder must check, and
the acceptance test it will be judged by. Its place
in the queue is the author's: archive and save all
current work first (the push of e344a51 included),
development on a clone of the repo, and the tests
already in flight (harness probe fix, Boot B, the
work-alike collection) complete before it.

Classification (Andrew, 2026-11-28): a performance
fix. His rationale, in his words: Iscandar "may run
under a full v/m but is not designed to," and the
patch emphasizes "the atomicity of allocation and
deallocation." Stated in full: the placement logic
already runs its alloc and free under a spin lock
with interrupts masked, atomic in time. What KR12
exposed is that the operation was not atomic in
space: the ground under a grant, its page-table
entries in the image mapping, could be revised by
another subsystem while the grant was out, and the
grant's first write then faulted. Patch 0014 repairs
that revision on the free path and stands as the
standby whatever comes. Patch 0015 removes the
exposure itself: the arena's pages are reached
through a mapping only the layer holds, and no other
standing mapping of them exists in the guest, so no
housekeeping pass has an entry to revise. An alloc
or a free then completes as one indivisible act on
ground that cannot shift under it.

## 1. The specification (Andrew's rulings, 2026-11-28)

1. **The arena stays a section.** The entire arena
   remains defined constant at assembly time, its
   bookkeeping memory taken from the arena area
   itself, its sectors marked and counted in
   advance, delivered by the image loader exactly
   as in patches 0001 to 0014. Nothing is copied
   and nothing moves. The constant-at-assembly-time
   property is preserved whole.
2. **A private mapping is built at init.** Before
   any door opens, the layer maps the entire arena
   section privately (a vmalloc-area mapping,
   read-write, no-execute) over the section's own
   pages. The layer's base pointer then names the
   private mapping, not the image address. Every
   grant, every access by the placement logic, and
   every write goes through the private window.
3. **Page identity stays anchored on the section.**
   Page arithmetic cannot run on a vmalloc address,
   so the conversion helpers split their anchors:
   the frame and the struct page come from the
   section's address, the pointer from the private
   base. One split, in the helpers; the placement
   logic works in offsets and is untouched.
4. **The other windows are closed.** After the
   private mapping is established and verified, the
   arena span's entries in the image mapping and in
   the direct map are made not-present, over
   exactly the arena's range. The private mapping
   is then the only standing window onto the arena
   in the guest. Precedents in tree: the boot code
   rewrites permissions across image ranges for the
   read-only data, and the secret-memory facility
   removes pages from the direct map so only an
   explicit mapping can reach them.
5. **One exception, by the author's ruling: QEMU.**
   The monitor reads guest physical memory directly
   and stands outside the in-guest closure on
   purpose, for diagnostics. The photographs are
   taken through that channel and are unaffected.
6. **Patch 0014 follows the base and gains a
   clause.** Its repair check reads the entry under
   the address the layer actually uses, now the
   private mapping. Its standby duty extends from
   permissions to presence on one path: when the
   vmalloc door frees memory, the stock free path
   restores the direct-map entries of the freed
   pages to their default, present and writable.
   For an arena page that would silently reopen the
   direct window, so after a vmalloc-door free the
   page's direct entry is returned to not-present
   before the page re-enters the pool, counted in
   the standing counter discipline: a page found
   with a window it should not have is a counted
   event, and a page that cannot be vouched for
   fails closed, as 0014 already provides.
7. **The canary's second path changes its window.**
   The witness is confirmed two ways, by the
   placement logic's own arithmetic and through the
   kernel's pages. The second path can no longer
   read through the page's ordinary kernel address,
   which is the direct map this patch closes. It
   reads instead through a temporary one-page
   mapping made from the page itself at check time
   and torn down after: still an independent path,
   built fresh from the page tables, but not a
   standing window.
8. **Order and failure posture.** Private mapping
   first, canary verification through it second,
   windows closed third, doors opened last. If the
   private mapping cannot be built, the layer fails
   closed to stock serving, the KR2 degrade
   posture: state closed, count 84, the buddy
   system serves, and the failure is on the record
   rather than worked around.

## 2. Touch points (desk checks owed before any build)

- **Conversion helpers**: every site that turns an
  offset into a pointer or a page. The split in
  item 3 must be total; a single site still using
  the image address as a pointer reopens the fault
  this patch exists to close.
- **Door paths doing physical arithmetic**: any
  door that computes on a grant's physical address
  outside the helpers (the vmalloc door's page
  array above all) must take the frame from the
  section anchor.
- **The /proc state read**: it renders bookkeeping
  memory through the layer's pointers; it must read
  through the private base after the switch.
- **The percpu and genalloc doors**: their mapping
  expectations checked against pages whose direct
  and image entries are not-present. The percpu
  allocator builds its own mappings of the pages it
  is given, which is the shape this patch relies
  on; the check is that nothing in either door
  dereferences a page's direct address.
- **The exact closing calls in 6.12.116 source**:
  the image range is in the high mapping, the
  direct range is a different mapping, and the two
  closures are two different operations. The calls,
  their flush requirements, and their behaviour at
  2 MiB granularity are to be read in the staged
  tree and named in the patch, not assumed.
- **vmap over image-section pages**: the pages of a
  kernel image section carry struct pages; the
  builder confirms the page array construction for
  the arena's frames in the staged source before
  relying on it.

## 3. Open point for the author

The state section is a separate image section from
the arena, and it is never lent out, so no other
mapping of its pages is ever revised in the KR12
manner. Whether patch 0015 also brings the state
section under the private mapping and the window
closure, or leaves it because it is never lent, is
the author's call. This note takes no position.

## 4. Acceptance test (bench, when its turn comes)

Built on the clone, full set 0001 to 0015, the KR12
and KR13 sequences rerun against the new
construction, expecting:

1. Boot to login; /proc/iscandar reads state ready,
   refusals 0, violations 0, and repairs 0 at login
   (contrast Test 13, where 0014 counted 59 by
   login under the image mapping).
2. The exerciser matches prediction, as at KR11
   through KR13.
3. The harness module loads (insmod), the KR12
   trigger, followed by fork traffic. Expected: no
   fault, and repairs still 0, repairs_failed 0.
   The repairs counter sitting at zero through the
   module sequence is this patch's proof of
   undisturbed, with 0014 standing underneath it as
   the catch if the proof ever fails.
4. A negative check through the monitor: the
   arena's image address no longer resolves to a
   present entry, while the bookkeeping photograph
   (561,424 bytes, read physically) renders
   unchanged. The inside witness and the outside
   witness agree that the memory is both closed and
   intact.
5. Guest powers down clean.

## 5. What this patch does not claim

- It does not remove host noise from timings under
  a virtual machine, and it is not asked to: the
  logic is measured by the steps it counts, and
  cycle figures are adjusted for virtual CPU
  stealing in the harness, with the adjustment
  stated in the figure captions (author's rulings,
  2026-11-28).
- It does not protect a borrower from its own
  grant. A borrower's window onto its own memory is
  the loan itself.
- It does not extend to multi-CPU flush questions,
  which are Fubuki's future, not its present; the
  one-CPU completeness argument is the same as
  patch 0014's.

## 6. Desk-check addendum (2026-11-28, before any code)

The desk checks owed in section 2 were run against
the staged 6.12.116 tree (kr13-scratch build tree,
core.c at its 0014 state). Three findings, the third
of which conflicts with the specification as written
and waits on the author's ruling.

1. **The closing call exists and mirrors both
   ways.** cpa_process_alias (arch/x86/mm/pat/
   set_memory.c) mirrors a primary change on a
   highmap address into the direct map, and a
   primary change on a direct address into the
   highmap when the frame is in the highmap. One
   set_memory_np over the arena's span, from either
   side, closes both windows, with CPA's own
   flushes. The arena's physical base (0x2ad0000)
   is not 2 MiB aligned, so CPA will split the
   shared PMD at the span's head; splitting changes
   granularity, not permissions.
2. **The canary needs no change under arena-only
   scope.** The witness word lives in the
   bookkeeping memory (the state section, adjacent
   below the arena), not in the arena. Its three
   paths read the state section through the image
   mapping, the struct, and the direct map. Closing
   the arena's windows touches none of them.
   Section 1, item 7 is therefore moot in the
   arena-only form, and live only if the author
   extends the span to the bookkeeping memory as
   well (the open point in section 3).
3. **The slab door cannot take its grants through
   a vmalloc-range window.** Slab grants are
   ordinary kmalloc objects in the kernel's eyes:
   code across mm reaches them with virt_to_page
   and its relatives, which are defined only on
   direct and image addresses. A grant whose
   address is a vmalloc-range address breaks that
   discipline wherever it flows. It follows that
   item 2's "every grant through the private
   window" cannot hold for the slab door, and item
   4's closure of the image window is incompatible
   with slab grants staying image-addressed, which
   they must. The vmalloc and percpu doors take
   pages and build their own mappings, and are
   unaffected by this finding.

Two shapes survive the finding, for the author's
ruling:

- **Shape A.** The private mapping is built over
  the arena and serves the layer's own accesses
  and the page-taking doors. Slab grants stay
  image-addressed. The direct window over the
  arena is closed (subject to an audit of
  page_address users on arena pages); the image
  window stays, because slab writes through it,
  with patch 0014 vouching for its entries at
  every recycle. The atomicity claim is stated in
  this form: while a slab grant is live it has no
  second mapping for the mirror to act on, and at
  recycle 0014 verifies the entry before the page
  can be granted again.
- **Shape B.** As A, but no window is closed at
  all: patch 0015 is the private window for the
  layer's own grant-touching paths (the zeroing
  terms above all), and the immunity rests on
  0014 entire. The smallest change, and the
  weakest claim.

The acceptance test in section 4 is written for
the full-closure form and will be re-cut to the
shape the author rules.

## 7. Rethink ruling (2026-11-28, evening)

Andrew, 2026-11-28 19:14: keep patch 0014, and rethink patch 0015. The specification in sections 1 to 5 and the desk-check addendum in section 6 are superseded as a design and kept as a record. The rethink starts from the evening's settled points: the entire arena is to be treated as forever beyond kernel governance; the initramfs device is to split into the section needed by the kernel slab and the section outside kernel governance; Andrew's stated lean is that slabs stay in the kernel section, untranslated, with stock slab keeping its batching; and the slab door as built removed that batching, which the KR11 filesystem wake priced at 51,663 live pages. No new specification is written until Andrew settles the split.

## 8. Final disposition (2026-11-28, evening)

Andrew, 2026-11-28 20:05: patch 0015 will not be implemented. The evening's work is instead a customization of patch 0014: steal time is to be measured under QEMU and subtracted from the time statistics, and when not running under QEMU, steal time is zero. The split design and the specification above remain on the blackboard record only.

## 9. Number reused: new patch 0015 is the plug-and-play pair (2026-11-28, later evening)

Andrew, 2026-11-28 20:27 to 20:48 (America/Los_Angeles): the old 0015 above stays not-implemented, and the number is reused for a different patch. Do not read section 8 as closing the number.

Purpose, in Andrew's words: a new patch 15 must allow the guest to see any thumb drive inserted into the laptop, so he can run a test suite from /home as his next command after login.

Specification as recorded in chat:

1. **Two doors, both plug-and-play, nothing installed.**
   - /home: an inserted thumb drive arrives as /home itself. Contents to be determined. An earlier reading, /home/micropython, was an example of the form, not the spec, and is struck.
   - /iso: the payloads the ISO carries arrive mounted at /iso, MicroPython the example given. Contents to be settled in the patch design.
2. **Three parts to build.** In the guest kernel: support for the virtual USB host controller QEMU presents, the usb-storage driver, and the interchange filesystems (vfat, exfat, ext4), if the current config lacks any of them. In the rig: a USB controller on the QEMU launch line (today's line has none) and the physical drive passed through on insertion, through the monitor channel the rig already uses. In the guest userspace: an automount rule so the drive arrives mounted at its fixed path with nothing typed, mounted with sync-leaning options so a pull is survivable.
3. **Static payloads.** A payload that arrives mounted, from /iso or from the /home drive, carries its own libraries: statically linked, self-contained, run from where it landed. The exerciser already shipped this way once; this patch makes the arrangement general.
4. **Sequence.** This patch comes before bare metal. The settled order is: Test 14 in the rig on the customized 0014, harness revision, statistics under QEMU with the steal instrument adjusting; then patch 0015; then the bare-metal bring-up, boot path first; then the same statistics on physical hardware and the cross-venue comparison.

Associated design context from the same session, recorded as context and not assigned a patch number by Andrew:

- Minimal ISO: the base can be cut to boot, generic drivers, and the mount machinery. Generic set named in chat: AHCI, NVMe, USB mass storage, xHCI, USB HID, vfat/exfat/ext4/squashfs/overlayfs/iso9660, virtio, framebuffer console, common wired network chips. Size floor is set by the kernel, on the order of tens of megabytes.
- Wireless is a payload, not base: firmware and supplicant arrive by mount through /iso. Credentials are not the distribution's to carry.
- Boot-time files on the /home drive, one fact in each: /home/wifi (the network name), /home/access (its password), /home/url (the first page the machine seeks out and loads). Order at boot is fixed by this: /home must arrive before the wireless payload starts, because the payload reads those files.

## 10. Design of the new 0015: config audit (2026-11-29)

Desk audit of the build config (kr13-scratch tree .config, the lineage the bench builds use; the bench tree's config on telesart is the authority and is to be confirmed symbol for symbol before the build). Already built in (=y): USB, USB_COMMON, USB_XHCI_HCD, USB_XHCI_PCI, USB_EHCI_HCD, USB_STORAGE, SCSI, BLK_DEV_SD, USB_HID, HID, EXT4_FS, VFAT_FS. Missing: CONFIG_EXFAT_FS (not set) and CONFIG_USB_UAS (not set).

The kernel delta of the new 0015 is therefore two symbols, both to be built in: EXFAT_FS=y (exFAT is how larger thumb drives arrive formatted; without it such a drive cannot mount at all) and USB_UAS=y (the faster transport SSD enclosures speak; usb-storage's bulk-only path covers the rest). Built in rather than modules, matching the storage stack's existing form and the purpose: controller, transport, and filesystems must all exist before any insertion, with no load order to arrange.

The remaining parts stand as section 9 records them: the launch line gains a qemu-xhci controller, the monitor passes the physical drive through on insertion (device_add usb-host), and the guest image gains the automount rule that presents an inserted drive at /home with sync-leaning options, the /iso door beside it for the distribution's payloads.

Desk preparation (2026-11-29, after Test 14 passed): the config delta is written as build/kernel/patch/0015-plug-and-play.config, a two-symbol fragment (CONFIG_EXFAT_FS=y, CONFIG_USB_UAS=y) with the apply commands in its header. Rig parts, stated exactly: the launch line gains `-device qemu-xhci,id=xhci`; on insertion the monitor takes `device_add usb-host,vendorid=0x<vid>,productid=0x<pid>` with the drive's IDs read from the host's lsusb at the time, and `device_del` on removal. The Test 15 build is to be made in a fresh clone of the kr14 tree (kr15), keeping the Test 14 tree pristine as that test's artifact; first bench step is confirming the kr14 config carries the same audit result as the desk config.

Automount rule, design draft (2026-11-29, for the author's review when the image work is taken up; nothing installed anywhere):

- The /home door is a udev rule in the guest image, keyed on the USB bus so the virtio carry drive is never touched: a block device arriving with ID_BUS=usb and a partition triggers a mount of that first partition at /home, options sync and noatime, so a pull loses nothing that was reported written. First inserted device takes the seat; a second USB device arriving while /home is held is left unmounted.
- On the remove event for the device holding /home, a lazy unmount releases the seat, so the next insertion can take it.
- The /iso door is a different mechanism, a fixed mount rather than a rule: the distribution's own medium (the CD device when present) mounted read-only at /iso from boot. Operator media never lands there; distribution payloads never land at /home. The two doors stay separate in mechanism as they are in ownership.
- The guest's working user is root, so no uid or umask arrangement is needed for the /home mount in the rig's form.

Acceptance ruling (Andrew, 2026-11-29): no thumb drive is available to test with, so Test 15's criterion is reduced to its initial form: the kr15 build boots on the revised launch line with the qemu-xhci controller present, reaches login with state ready and no fault, and powers down clean. The insertion and automount test is deferred until a drive is at hand; it is not waived, only postponed.
Update (Andrew, 2026-11-29, minutes later): two 32 GB drives found at the bench, so the insertion test is reinstated in the form the current image supports: passthrough by monitor, guest enumeration, and a manual mount check. The automount rule itself is still image work owed; Test 15 does not yet prove the drive arriving at /home by itself.
Bench fact (2026-11-29): the laptop's SD reader is MMC-attached, not USB (host lsblk: mmcblk0, 29.7G, one FAT partition, host-mounted at /media/andrew/3139-6331). USB passthrough therefore cannot reach the SanDisk Extreme card. Route for Test 15: the card backs an emulated USB storage device on the guest's qemu-xhci controller (-drive if=none,format=raw,file=/dev/mmcblk0 with -device usb-storage), which exercises the guest's xHCI, usb-storage, and filesystem path end to end. Discipline: the host mount of the card must be released before QEMU opens the device, so only one side ever writes the filesystem. The laptop's USB 2.0 ports are reported disabled by ESD (Andrew), which is what makes the SD path the practical medium.

Correction (2026-11-29, at the bench): the desk config audit in section 10 read the kr13-scratch tree's .config, which is NOT the bench lineage's config. The bench config (kr15 tree, read at the bench) is modular and Debian-style: USB_COMMON, USB, USB_XHCI_HCD, USB_XHCI_PCI, USB_EHCI_HCD, USB_STORAGE, USB_UAS, SCSI, BLK_DEV_SD, VFAT_FS, and EXFAT_FS are all present but =m; EXT4_FS is =y. The kernel delta of the new 0015 is therefore a promotion of the USB storage chain from =m to =y (ten symbols, listed in the corrected fragment build/kernel/patch/0015-plug-and-play.config), so the door exists before any insertion with no module load. Future audits must read the bench tree's config, not the desk tree's.

Test 15 result (2026-11-29): PASSED, past the reduced criterion. The kr15 build (clone of kr14, ten-symbol promotion applied and verified) booted on the launch line with -device qemu-xhci,id=xhci: state ready, no fault, count 46728 = 84 + 46644, refusals 0, violations 0, repairs 57, repairs_failed 0. The guest enumerated the xHCI controller at boot. The NixOS SD card, repartitioned and formatted ext4 (label FUBUKIHOME) on the host and handed over through the monitor as an emulated usb-storage device backed by /dev/mmcblk0, enumerated in the guest as sda, mounted at /home by hand, and carried a file written in the guest and read back on the host from the physical card. Final reading count 48695 = 84 + 48611, clean; clean power-down. Remaining for the patch's full form: the automount rule in the guest image.
