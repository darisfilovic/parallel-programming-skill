---
type: regex
pattern: "(?<![\\d.,/])512(?:\\.0+)?(?:[\\s*~]|\\\\[,;:! ]|\\\\(?:text|mathrm)\\{)*(?:DP\\s+|FP64\\s+|double[- ]precision\\s+)?G(?:\\s*FLOP|F/s)|(?<![\\d.,/])0\\.512(?:[\\s*~]|\\\\[,;:! ]|\\\\(?:text|mathrm)\\{)*TFLOP"
flags: i
---
