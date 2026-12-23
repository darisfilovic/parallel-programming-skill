---
description: Finds the wrong send offset for halo widths above 1 and the missing order between the two exchange phases for corner cells. The C code is adapted from the book's companion code (Apache-2.0, see NOTICE).
tags: [ch08, mpi, ghost-cells, datatypes]
max_turns: 10
timeout_seconds: 600
allowed_tools: [Read, Glob, Grep, Skill]
---

Our 2D code worked with a 5-point stencil and `nhalo = 1`. We changed to a 9-point box stencil that
also reads the diagonal neighbors, and to `nhalo = 2`. Now there are errors along the edges between
ranks. `x[0][0]` is the first real cell, and ghost cells have negative indices or indices
from `jsize` and `isize` on.

```c
MPI_Type_vector(jsize, nhalo, isize + 2*nhalo, MPI_DOUBLE, &horiz);   /* columns */
MPI_Type_vector(nhalo, isize, isize + 2*nhalo, MPI_DOUBLE, &vert);    /* rows */
MPI_Type_commit(&horiz);
MPI_Type_commit(&vert);

MPI_Request r[8];
MPI_Irecv(&x[0][isize],   1, horiz, nright, 1, comm, &r[0]);
MPI_Isend(&x[0][0],       1, horiz, nleft,  1, comm, &r[1]);
MPI_Irecv(&x[0][-nhalo],  1, horiz, nleft,  2, comm, &r[2]);
MPI_Isend(&x[0][isize-1], 1, horiz, nright, 2, comm, &r[3]);
MPI_Irecv(&x[jsize][0],   1, vert,  ntop,   3, comm, &r[4]);
MPI_Isend(&x[0][0],       1, vert,  nbot,   3, comm, &r[5]);
MPI_Irecv(&x[-nhalo][0],  1, vert,  nbot,   4, comm, &r[6]);
MPI_Isend(&x[jsize-1][0], 1, vert,  ntop,   4, comm, &r[7]);
MPI_Waitall(8, r, MPI_STATUSES_IGNORE);
```

Find all the problems, give the corrected exchange, and tell me how to test it so that a wrong ghost
cell cannot go unnoticed.
