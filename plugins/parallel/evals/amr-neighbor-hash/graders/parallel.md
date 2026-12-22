---
type: llm
weight: 1
---

PASS only if the answer says both:

- the lookup costs constant time per cell, so the read loop is linear in the number of cells
  (the write loop is linear in the number of fine buckets written);
- both loops can run in parallel because AMR cells do not overlap, so no two cells write the same
  bucket, and the reads only read, with the write loop finished before the read loop starts.
