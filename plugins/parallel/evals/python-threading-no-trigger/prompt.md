---
description: Negative trigger check. A Python threading question must be answered without loading the HPC skill.
tags: [ch07, negative-trigger, python]
max_turns: 4
allowed_tools: [Read, Glob, Grep, Skill]
---

My Python script downloads 200 small JSON files one after the other with `requests.get` and that takes
minutes. How do I do it with several threads, and why does a shared counter that I increase with
`done += 1` need a lock?
