---
type: llm
weight: 3
---

PASS only if the answer finds all three problems:

- the loop reads past the end when `n` is not a multiple of 4, and the fix handles the remaining
  elements separately (scalar loop or masked load);
- `_mm256_load_pd` needs 32-byte alignment, which `x + first` does not have, and the fix uses
  `_mm256_loadu_pd`;
- the `static` buffer `lanes` is shared by all threads (a data race), and the fix uses a local
  variable.
