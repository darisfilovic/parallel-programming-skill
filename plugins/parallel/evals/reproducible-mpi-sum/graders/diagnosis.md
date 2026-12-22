---
type: llm
weight: 2
---

PASS only if the answer does all of the following:

- explains that floating-point addition is not associative, and a different rank count changes
  the order and grouping of the additions;
- rejects gathering and sorting on rank 0 as not scalable (memory and communication on one rank);
- says the test should compare with a tolerance instead of exact text, or that the sum must be
  made more accurate before comparing so many digits;
- warns that a difference between rank counts can also be a real parallel bug (for example stale
  ghost cells or cells counted twice), or tells how to check that rounding is the cause.
