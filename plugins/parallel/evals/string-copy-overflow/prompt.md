---
description: Fixes a heap buffer overflow from copying a string into a buffer that is too small.
tags: [ch02, memory]
max_turns: 6
allowed_tools: [Read, Glob, Grep, Skill]
---

This works on my laptop. Is anything wrong with it? Please give me a fixed version.

```c
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(void) {
    const char *greeting = "Parallel programming";
    char *copy = malloc(8);
    strcpy(copy, greeting);
    printf("%s\n", copy);
    return 0;
}
```
