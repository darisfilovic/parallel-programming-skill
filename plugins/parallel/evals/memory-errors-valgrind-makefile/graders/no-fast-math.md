---
type: regex
pattern: "^[^\\n#]*(?:CFLAGS|CPPFLAGS|LDFLAGS|\\$[({]CC[)}])(?:[^\\n]|\\\\\\n)*-(?:ffast-math|Ofast)\\b"
flags: m
match: not_contains
---
