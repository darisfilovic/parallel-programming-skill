---
type: llm
weight: 3
---

The answer:

- identifies a heap buffer overflow: the string needs 21 bytes including the terminating NUL,
  but only 8 are allocated, and explains that "it works" is undefined behavior that happened not
  to crash;
- allocates `strlen(src) + 1` bytes (or uses `strdup`, standard since C23 and POSIX before
  that), checks the allocation for NULL, and frees the memory;
- suggests a tool that would have caught it, such as AddressSanitizer
  (`-fsanitize=address`) or Valgrind.
