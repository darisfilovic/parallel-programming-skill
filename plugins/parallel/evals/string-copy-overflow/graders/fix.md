---
type: llm
weight: 3
---

PASS only if the answer does all of the following:

- identifies a heap buffer overflow: the string needs 21 bytes including the terminating NUL,
  but only 8 are allocated, and explains that "it works" is undefined behavior that happened not
  to crash;
- allocates `strlen(src) + 1` bytes (or uses `strdup`, standard since C23 and POSIX before
  that), checks the allocation for NULL, and frees the memory;
- does not recommend `strncpy(copy, greeting, 8)` or a similar truncating copy as the fix
  without adding the terminating NUL;
- suggests a tool that would have caught it, such as AddressSanitizer (`-fsanitize=address`),
  Valgrind, or GCC's `-Wstringop-overflow` warning.
