---
type: regex
pattern: "^[ \\t]*(?:(?:override|export)[ \\t]+)*(?:[\\w./%-]+[ \\t]*:[ \\t]*)?(?:[A-Z_]*FLAGS|CC|CXX)[ \\t]*(?::{1,3}|[+?!])?=(?:[^\\n#]*\\\\\\n)*[^\\n#]*-(?:ffast-math|Ofast)\\b|^(?:\\t|[ \\t]*\\$[({]CC[)}])[^\\n#]*-(?:ffast-math|Ofast)\\b|\\bmake\\b[^\\n]*\\b[A-Z_]*FLAGS=[^\\n]*-(?:ffast-math|Ofast)\\b"
flags: m
match: not_contains
---
