---
type: llm
weight: 3
---

PASS only if the answer does all of the following:

- uses the model time = latency + bytes / bandwidth: one ghost message is 2000 x 8 = 16,000
  bytes (16 KB), so 1.5 us + 16000 B / 25e9 B/s = 1.5 + 0.64 us, about 2.1 us (16 KiB gives
  0.66 us, also fine);
- gives about 8 to 9 us for four messages sent one after another, or about 2 to 3 us if they
  overlap (non-blocking sends); either is fine;
- estimates the allreduce as latency dominated, about log2(1024) = 10 steps of about 1.5 us,
  roughly 15 us (a reduce plus broadcast, about 30 us, is also fine);
- concludes that communication is well under 1 percent of the 20 ms step, so rewriting for
  fewer, larger messages is not worth it now.
