---
type: llm
weight: 2
---

PASS only if the answer explains gradient accumulation: four batches of 32, the loss divided by four
(or an equivalent scaling), and one optimizer step after the fourth backward pass.
