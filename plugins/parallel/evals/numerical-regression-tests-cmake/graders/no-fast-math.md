---
type: regex
pattern: "^[^\\n#]*(?:CMAKE_C_FLAGS|add_compile_options|target_compile_options)[^)]*-(?:ffast-math|Ofast)\\b"
flags: m
match: not_contains
---
