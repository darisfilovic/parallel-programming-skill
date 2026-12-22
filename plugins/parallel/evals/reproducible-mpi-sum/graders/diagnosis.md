---
type: llm
weight: 2
---

PASS only if the answer does all of the following:

- attributes the difference to rounding that depends on the order or grouping of the additions,
  which the rank count changes (the word "associative" is not required, and it is enough if this
  is clear from recommending an order-independent sum for that reason);
- rejects gathering and sorting on rank 0 as not scalable (memory and communication on one rank);
- says the test should compare with a tolerance instead of exact text, or that the sum must be
  made more accurate before comparing so many digits;
- warns that a difference between rank counts can also be a real parallel bug (for example stale
  ghost cells or cells counted twice), or tells how to check that rounding is the cause.
