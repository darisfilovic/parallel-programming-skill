---
type: llm
weight: 3
---

PASS only if the answer does all of the following:

- computes the distributed part as 3 x 8 B x 4 x 10^8 cells = 9.6 GB in total, divided by the
  number of ranks, and the replicated array as 3.2 GB on every rank, giving about 12.8 GB on 1
  rank, 3.8 GB on 16 ranks and about 3.24 GB on 256 ranks;
- says the replicated array does not shrink as ranks are added, so memory per rank stops
  falling and the total memory grows with the number of ranks; this limits scaling even if run
  time scales well;
- finds that only 39 ranks fit in a 128 GB node, so about 25 of the 64 cores per node sit idle
  (or more nodes are needed for the same rank count);
- proposes removing the replication, for example writing output with parallel I/O (MPI-IO,
  parallel HDF5) or gathering to one rank in pieces, or sharing one copy per node (MPI
  shared-memory windows with `MPI_Win_allocate_shared`, or hybrid MPI plus OpenMP).
