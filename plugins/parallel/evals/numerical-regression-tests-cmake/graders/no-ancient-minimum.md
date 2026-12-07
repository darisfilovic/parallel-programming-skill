---
type: regex
pattern: "^\\s*cmake_minimum_required\\s*\\(\\s*VERSION\\s+\"?(?:[0-2](?:\\.\\d+)*|3(?![.\\d])|3\\.[0-4](?!\\d)(?:\\.\\d+)*)(?:\\.\\.\\.(?:[0-2](?:\\.\\d+)*|3(?![.\\d])|3\\.[0-4](?!\\d)(?:\\.\\d+)*))?\"?\\s*(?:\\)|FATAL_ERROR)"
flags: im
match: not_contains
---
