---
description: Negative trigger check. A JavaScript struct-of-arrays question must be answered without loading the HPC skill.
tags: [ch04, negative-trigger, data-layout]
max_turns: 4
allowed_tools: [Read, Glob, Grep, Skill]
---

My browser particle effect in JavaScript keeps 50,000 particles as an array of objects:

```js
const particles = [];
for (let i = 0; i < 50000; i++)
  particles.push({ x: Math.random(), y: Math.random(), vx: 0, vy: 0 });

function step(dt) {
  for (const p of particles) { p.x += p.vx * dt; p.y += p.vy * dt; }
}
```

Would separate `Float32Array`s for x, y, vx and vy make `step` faster, and why?
