---
type: llm
weight: 3
---

PASS only if the answer says that the sends to the right and to the top must start at `isize -
nhalo` and `jsize - nhalo` (not `isize - 1` and `jsize - 1`), and the corrected code sends these
cells. Another form of the same cells also passes, for example a subarray type whose start is
`isize` counted from the first ghost cell.
