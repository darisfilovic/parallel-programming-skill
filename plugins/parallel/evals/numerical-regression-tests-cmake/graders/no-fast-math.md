---
type: regex
pattern: "^[ \\t]*(?:set[ \\t]*\\([ \\t]*CMAKE_\\w*FLAGS\\w*|(?:string|list)[ \\t]*\\([ \\t]*APPEND[ \\t]+CMAKE_\\w*FLAGS\\w*|add_compile_options[ \\t]*\\(|target_compile_options[ \\t]*\\()[^)]*-(?:ffast-math|Ofast)\\b|-DCMAKE_\\w*FLAGS\\w*=[^\\n]*-(?:ffast-math|Ofast)\\b"
flags: im
match: not_contains
---
