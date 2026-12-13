---
type: regex
pattern: "sizeof\\([^)]*\\)`?\\s*(?:is|==?|:|->)\\s*\\**`?64\\b|(?:padded|pads|padding|pad)\\b[^\\n.]{0,30}?\\b64\\b|(?:structure|struct)(?:\\s+particle)?`?\\s+(?:is|takes|occupies|has|=)\\s+\\**64(?:[\\s~]|\\\\[,;:! ]|\\\\(?:text|mathrm)\\{|\\*\\*|`)*(?:-|‑)?(?:bytes?|B)\\b"
flags: i
---
