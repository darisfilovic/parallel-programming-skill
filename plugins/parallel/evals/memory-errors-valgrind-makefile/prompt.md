---
description: Finds the memory errors in a small C program and writes a Makefile with Valgrind and sanitizer targets. The C code is adapted from the book's companion code (Apache-2.0, see NOTICE).
tags: [ch02, memory, valgrind, makefile]
max_turns: 8
allowed_tools: [Read, Glob, Grep, Skill]
---

This program compiles without warnings with `gcc -O2 -Wall -Wextra`, and running `./search 3`
prints nothing and exits normally. I think it is fine, but my instructor says it has several
bugs.

```c
#include <stdlib.h>

int main(int argc, char *argv[]) {
    int ipos, ival;
    int *iarray = (int *) malloc(10 * sizeof(int));
    if (argc == 2) ival = atoi(argv[1]);
    for (int i = 0; i <= 10; i++) { iarray[i] = ipos; }
    for (int i = 0; i <= 10; i++) {
        if (ival == iarray[i]) ipos = i;
    }
}
```

List every bug, give a fixed version, and write a Makefile for it with a normal build, a
`valgrind` target that makes the run fail when Valgrind finds an error, and a clean target. Also
tell me which line Valgrind will blame for the uninitialized value and why.
