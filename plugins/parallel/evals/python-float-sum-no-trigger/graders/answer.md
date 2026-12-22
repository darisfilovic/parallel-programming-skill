---
type: llm
weight: 2
---

PASS only if the answer does both:

- explains that 0.1 has no exact binary representation and that rounding errors add up in a plain
  running sum, while `math.fsum` tracks the lost parts and rounds once at the end;
- recommends `decimal.Decimal` (or integer cents) for invoice amounts.
