---
type: llm
weight: 3
---

PASS only if the corrected version keeps the accuracy of the compensated sum to the end: the lane
corrections `c` are used when the lanes are combined, and the lanes and the remaining elements are
added with compensation (Kahan, Neumaier or two-sum), not with a plain `+` or a plain `hadd`.
Dropping `c`, or adding the lanes or the remainder with plain additions, is a FAIL.
