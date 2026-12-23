---
type: llm
weight: 3
---

PASS only if the answer says that the local loop computes `s = local.sum + local.corr` where it
must be `local.sum + next`, so the last element stays in the correction and is missing from
`local.sum`, and that MPI is not at fault. The corrected code must contain the right line or an
equivalent correct compensated loop.
