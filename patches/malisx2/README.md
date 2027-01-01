# MaliSX2 patches

Changes by Peel to [MaliSX2](https://github.com/bmdhacks/malisx2) 0.8.1, commit `62af14b8d4261a481ffad920789edbf94a1e792c` (MIT), for the Mali-G52. Apply them in this order from the root of its source with `patch -p1 --fuzz=0`.

| Patch | What it does |
| --- | --- |
| [01-index-driven-vertices](01-index-driven-vertices.patch) | One Indexed Vertex job for a draw instead of a Vertex and a Tiler job, so varyings are only computed for the vertices of visible primitives. `MALISX2_IDVS=0` turns it off. Not for indirect draws, which the core does not make |
| [02-more-uniforms](02-more-uniforms.patch) | Read up to 64 words of uniform buffers per stage from the fast uniform slots, not 32 |
| [03-copy-logic-op](03-copy-logic-op.patch) | Draw with the logic operation COPY as an opaque draw, without a blend shader |
| [04-less-memory](04-less-memory.patch) | Slabs of 256 KiB, not 1 MiB, for the larger blocks of a command buffer, and at most 8 tiler heaps |
| [05-unused-memory](05-unused-memory.patch) | Tiler heaps start with 512 KiB, not 2 MiB. Command memory that no submission took for a while goes back to the system, a little at a time |
