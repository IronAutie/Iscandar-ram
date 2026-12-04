import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.patches import Rectangle

plt.rcParams["font.family"] = "serif"
plt.rcParams["font.size"] = 9

fig = plt.figure(figsize=(6.4, 4.3), dpi=300)
ax = fig.add_axes([0.02, 0.02, 0.96, 0.94])

x0, w = 0.18, 0.34
lx = x0 + w + 0.03

# Arena: 0x20000000 - 0x40000000, four cubes
ay, ah = 0.56, 0.40
cube_h = ah / 4
for i in range(4):
    y = ay + i * cube_h
    ax.add_patch(Rectangle((x0, y), w, cube_h, facecolor="#dbe7f5", edgecolor="black", lw=0.7))
    ax.text(x0 + w/2, y + cube_h/2, f"Cube {i}", ha="center", va="center", fontsize=8)
for i in range(4):
    ax.add_patch(Rectangle((x0, ay + i * cube_h), 0.055, 0.028,
                           facecolor="#eed9a4", edgecolor="black", lw=0.5))
ax.add_patch(Rectangle((x0, ay), w, ah, facecolor="none", edgecolor="black", lw=1.1))
ax.text(x0 - 0.015, ay + ah, "0x40000000", va="center", ha="right", fontsize=8)
ax.text(x0 - 0.015, ay, "0x20000000", va="center", ha="right", fontsize=8)
ax.text(lx, ay + ah/2 + 0.062, "Iscandar (deterministic memory management)", va="center", ha="left", fontsize=9.5, fontweight="bold")
ax.text(lx, ay + ah/2 - 0.052,
        "512 MiB, reserved in memblock before the buddy allocator.\n"
        "4 cubes of 32,768 pages; 84 fixture pages pre-marked;\n"
        "130,988 pages net served. The bottom corner of each cube\n"
        "holds its share of Iscandar's bookkeeping memory,\n"
        "initialized at link time.",
        va="center", ha="left", fontsize=8, color="#333333")

# Adaptation layer: the translation layer alone, set off above and below.
ty, th = 0.480, 0.038
ax.add_patch(Rectangle((x0, ty), w, th, facecolor="#f5dfae", edgecolor="black", lw=0.9))
ax.text(x0 + w/2, ty + th/2, "translation layer", ha="center", va="center", fontsize=7.5)
ax.text(lx, 0.578, "The Translation Layer", va="center", ha="left", fontsize=9.5, fontweight="bold")
ax.text(lx, 0.478,
        "Allocation and Free branches from the kernel text into\n"
        "calls to Iscandar equivalents.",
        va="center", ha="left", fontsize=8, color="#333333")
ax.text(x0 - 0.015, ty + th/2, "in kernel image", va="center", ha="right", fontsize=7, style="italic", color="#555555")

# Debian domain
dy, dh = 0.04, 0.40
ax.add_patch(Rectangle((x0, dy), w, dh, facecolor="#e3e3e3", edgecolor="black", lw=0.9))
ax.text(x0 - 0.015, dy, "0x00000000", va="center", ha="right", fontsize=8)
ax.text(lx, dy + dh/2 + 0.035, "Debian (buddy system memory management)", va="center", ha="left", fontsize=9.5, fontweight="bold")
ax.text(lx, dy + dh/2 - 0.045,
        "Kernel image and initramfs root. 462 MB visible to the\n"
        "buddy allocator at the KR11 reading, 37 MB used: page\n"
        "cache, user pages, page tables, DMA backings.",
        va="center", ha="left", fontsize=8, color="#333333")

ax.set_xlim(0, 1.35)
ax.set_ylim(0, 1.0)
ax.axis("off")
ax.set_title("Loadable memory map of the Fubuki QEMU guest (1 GiB)", fontsize=10, pad=10)

fig.savefig("/home/hatch/workspace/Iscandar-ram/figures/memory-map.pdf", bbox_inches="tight")
fig.savefig("/home/hatch/workspace/Iscandar-ram/figures/memory-map.png", bbox_inches="tight")
print("done")
