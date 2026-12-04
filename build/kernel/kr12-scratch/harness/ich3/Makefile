# iscandar_cycles_harness_ich3 -- out-of-tree build.
#
# Build on telesart, in the build tree of record for the
# kernel the guest will run (kr15 for the current boots; the
# module's vermagic must match the running kernel exactly,
# and building against the tree that produced the bzImage is
# what guarantees it):
#
#	cd ~/linux-6.12.116-kr15
#	make M=<this directory> modules
#
# Expected: iscandar_cycles_harness_ich3.ko beside this
# Makefile, no warnings. Check before carry-in:
#
#	modinfo -F vermagic iscandar_cycles_harness_ich3.ko
#	# must equal `uname -r` in the guest
#
# The module calls only exported stock symbols (vmalloc,
# vfree, vmalloc_to_pfn, sort) and links against no Iscandar
# symbol, exported or otherwise. It labels its boot by a
# probe: one one-page vmalloc whose physical frame is tested
# against the arena span (module parameters arena_base_pfn
# and arena_pages, defaults from the build of record). The
# same .ko serves both boots, which run the same kernel
# binary; the control boot differs only by the iscandar_hold
# boot parameter.

obj-m += iscandar_cycles_harness_ich3.o
