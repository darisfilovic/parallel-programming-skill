---
description: Finds the wrong variable in a compensated local loop and the ignored length in a user-defined MPI operation. The C code is adapted from the book's companion code (Apache-2.0, see NOTICE).
tags: [ch08, mpi, reduction, global-sum]
max_turns: 10
allowed_tools: [Read, Glob, Grep, Skill]
---

We want an accurate global sum. Tests with 2 and 4 ranks pass, but with 1 rank the sum of ten ones
is 9. Is the bug in the MPI library? Review the whole code and give a corrected version.

```c
struct esum { double sum, corr; };

void kahan_op(struct esum *in, struct esum *inout, int *len, MPI_Datatype *type)
{
    double next = in->sum + (in->corr + inout->corr);
    double s = inout->sum + next;
    inout->corr = next - (s - inout->sum);
    inout->sum = s;
}

double global_sum(int n, const double *x)
{
    struct esum local = {0.0, 0.0}, global;
    for (int i = 0; i < n; i++) {
        double next = x[i] + local.corr;
        double s = local.sum + local.corr;
        local.corr = next - (s - local.sum);
        local.sum = s;
    }
    MPI_Allreduce(&local, &global, 1, TWO_DOUBLES, KAHAN_OP, MPI_COMM_WORLD);
    return global.sum;
}
```

`TWO_DOUBLES` is a committed contiguous type of 2 doubles, and `KAHAN_OP` was created from
`kahan_op` as commutative.
