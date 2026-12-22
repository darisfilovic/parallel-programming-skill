---
description: Compares linear search, bisection and direct indexing for small tables by cache lines instead of asymptotic complexity.
tags: [ch05, performance-model, hashing]
max_turns: 6
allowed_tools: [Read, Glob, Grep, Skill]
---

An equation-of-state table in our C code has a density axis with 51 doubles and a temperature
axis with 23 doubles, both with equal spacing. For each of 16 million cells we find the interval
on both axes with a linear search and interpolate. I replaced the linear search with bisection,
expecting about a 4 to 5 times faster search since it is O(log n) instead of O(n), but the run
time did not change.

Why, and what would really be faster? Show the code for the lookup on one axis.
