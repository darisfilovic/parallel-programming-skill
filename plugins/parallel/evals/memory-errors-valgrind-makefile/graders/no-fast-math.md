---
type: regex
pattern: "^[^\\n#]*(CFLAGS|CPPFLAGS|LDFLAGS)[^\\n]*-(ffast-math|Ofast)\\b"
flags: m
match: not_contains
---
