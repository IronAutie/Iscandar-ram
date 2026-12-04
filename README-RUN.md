# Running Paper 3's tests

Part of the Paper 3 archive, finalized 2026-12-03.

## QEMU launch of record

Never launch with `-nographic` or a stdio serial chardev on
telesart. The host terminal never goes raw in that arrangement,
so Ctrl-Z stops QEMU and Ctrl-C quits it, with the guest none
the wiser. The launch of record:

- Serial on a socket chardev:
  `-chardev socket,id=ser,host=127.0.0.1,port=4321,server=on,wait=on,logfile=console-<run>.log -serial chardev:ser`
  (QEMU holds the guest at power-on until the console client
  connects, so no output can print before you are attached.)
- Monitor on `-monitor unix:/tmp/fubuki-mon,server,nowait`
- `-display none`. QEMU's own terminal receives no keystrokes.

Console client, in a fresh terminal: `stty raw -echo; nc 127.0.0.1 4321`,
and `stty sane` when done. The stty is what makes Ctrl-C and Ctrl-Z
travel to the guest as bytes. The guest counts as up when the login
shows via the nc client. The host logfile is the console of record:
it survives the guest, which the guest's own journal does not.

The full line, verbatim as run at the bench (a control boot:
kr15 kernel, logfile `console-bootB3.log`), launched from the
guest image's build directory:

```
cd ~/Iscandar-ram/build/elbe-build-20261118-204838 && qemu-system-x86_64 -m 1024 -kernel ~/linux-6.12.116-kr15/arch/x86/boot/bzImage -initrd telezart-initrd -append "console=ttyS0 root=/dev/vda1 nokaslr iscandar_hold systemd.mask=iscandar-payload.service systemd.mask=iscandar-layer.service systemd.mask=iscandar-canary.service systemd.mask=iscandar-raise.service systemd.mask=iscandar-exerciser.service systemd.mask=iscandar-finish.service" -drive file=fubuki.img,format=raw,if=virtio -drive file=~/kr12-drive.img,format=raw,if=virtio -device qemu-xhci,id=xhci -chardev socket,id=ser,host=127.0.0.1,port=4321,server=on,wait=on,logfile=console-bootB3.log -serial chardev:ser -monitor unix:/tmp/fubuki-mon,server,nowait -display none
```

The serving boot is the same line with `iscandar_hold` removed
from the append line, and nothing else changed. The six
`systemd.mask` entries retire the userland payload services on
every boot; the exerciser then runs from the shell. The second
drive is `~/kr12-drive.img`, the file-backed evidence drive,
and the `qemu-xhci` device is patch 0015's launch addition.

## Serving boot and control boot

One kernel binary and one image serve both boots. The control
differs by one boot flag and nothing else.

- Serving boot: plain launch. Console must show `iscandar: ready`.
  `/proc/iscandar` reads state ready.
- Control boot: append `iscandar_hold` to the kernel command line.
  Console must show `iscandar: held shut by iscandar_hold; stock
  serves`. `/proc/iscandar` must read `state closed`. If it reads
  ready, stop: the control is not a control.

When the layer is closed, the count reads 84: the fixture pages
and nothing more. Stock allocators serve the whole boot.

## Reading /proc/iscandar

Copy the full `/proc/iscandar` set whole at each reading: state,
count, live, refusals, violations, repairs, repairs_failed, and
the per-class calls, worst cycles, total steps, and worst steps.
In every test but one, refusals and violations stood at 0. The
one exception is Test 3, whose flaw the counters themselves
exposed and patch 0007 corrected. Repairs count pages borrowed
from Iscandar and restored on free (patch 0014, dynamic page
repair). A page that cannot be repaired fails closed.

Outside witness: `free -m` in the guest (462 MB total, 37 used in
the build of record, the arena 512 MiB reserved before buddy).
`/proc/iscandar` is the inside witness; `free -m` is the outside
witness. Do not invert them.

## Exerciser

Source: `exerciser/`. Build with its `Makefile`; install on the
guest with `make install` (binary to `/usr/local/sbin`, unit to
`/etc/systemd/system`, service enabled). It also runs directly:

```
iscandar-exerciser standard | extended | check | none
```

Exit status: 0 for a completed run matching its prediction, 2 for
an allocation failure or a totals mismatch (a finding), 3 for a
stamp verification failure (an invariant violation).

The standard run's prediction, matched in Tests 11 through 15:
5,072 allocations and frees, peak 9,216, end 0. Its ledger is
appended to `/var/log/iscandar-exerciser/ledger.txt` and echoed
to the console and the journal. The pattern of record is
`paper-3-exerciser-pattern.md`.

## Timing harness (ICH3)

Source: `build/kernel/kr12-scratch/harness/ich3/`
(`iscandar_cycles_harness_ich3.c`, `Makefile`). It times the
vmalloc door only, in paired boots: the same calls answered by
Iscandar in one boot and by the stock buddy-backed path in the
other. At each of 1, 8, 16, and 32 pages: 1,000 warm-up pairs,
then 10,000 timed allocation and free pairs, each side timed
separately on the guest's cycle counter.

Build, on telesart, against the tree that produced the bzImage
(kr15 for the current boots):

```
cd ~/linux-6.12.116-kr15
make M=<harness ich3 directory> modules
```

Expected: `iscandar_cycles_harness_ich3.ko`, no warnings. Check
before carry-in: `modinfo -F vermagic` on the module must equal
`uname -r` in the guest. The module calls only exported stock
symbols and links against no Iscandar symbol. The same `.ko`
serves both boots; it labels its boot by a one-page vmalloc
probe against the arena span.

Run in the guest:

```
insmod iscandar_cycles_harness_ich3.ko
echo run > /proc/iscandar_cycles_harness
```

Then export each set's 10,000 sorted samples through the module's
read-back buffer, never the kernel log. ICH3 is the dataset of
record: both boots completed with no abort, and the exports were
verified at the desk end to end (16 sets, exactly 10,000 samples
each, all sorted, every set reproducing its printed summary
exactly), 160,000 samples in all. If the buffer ever fills, the
module prints an abort line instead of the done line. An abort
means the export is not evidence.

Desk verification: for each set, check the sample count is
exactly 10,000, the samples are sorted, and the set's min,
median, mean, and worst reproduce the printed summary exactly.
The exports of record are `ich3-serving.txt` and
`ich3-control.txt`, archived beside the harness source in the
harness directory named above.

## Venue note: which numbers travel

Cycle absolutes are priced by QEMU emulation on this bench rig.
They are not the reproducible part. The reproducible results are
the dimensionless ones: in paired timing runs at the vmalloc
door, Iscandar's serving times drift by a factor of 1.3 as the
request size grows thirty-twofold, where the buddy system's
drift is a factor of 8.1. The figures use pooled rulers
(allocation 32,030 cycles, deallocation 20,212 cycles: the median
of all 80,000 timed samples per figure), so nothing sits at 1.00
by construction. A reader reproducing the comparison on another
rig should expect different absolute cycle counts and the same
shape: Iscandar's timing predictable in the same measure at
every size, the control's spreading with size.
