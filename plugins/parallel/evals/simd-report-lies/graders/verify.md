---
type: llm
weight: 2
---

PASS only if the answer tells the user to confirm the result in the machine code or the counters,
not in the report: for example disassemble with `objdump -d` and look for packed instructions
such as `vsqrtpd`, `vdivpd` or `vminpd` (in contrast to `vsqrtsd`, `vdivsd`), or rerun likwid and
check that the 256-bit packed count is no longer 0.
