---
type: regex
pattern: "cmake_minimum_required\\s*\\(\\s*VERSION\\s+(?!\\S*\\.\\.\\.)(2|3\\.[0-4])\\b"
flags: i
match: not_contains
---
