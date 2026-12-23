---
type: llm
weight: 3
---

PASS only if the answer says that the corner ghost cells are never filled, and the corrected code
fills them: either in two phases, with the first direction completed (a wait) before the second one
is sent and the second one including the ghost cells of the first; or with separate messages to the
diagonal neighbors. Widening the types without a wait between the phases is a FAIL.
