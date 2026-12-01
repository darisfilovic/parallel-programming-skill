# Security policy

## Supported versions

Only the latest release of the `parallel` plugin receives security fixes.

## Reporting a vulnerability

Please do not open a public issue for security problems. Report them privately through GitHub:
**Security → Report a vulnerability** on this repository. You should get a reply within 7 days.

Useful details:

- the affected file (skill text, reference, script, example, or workflow);
- steps to reproduce, or the prompt that triggers the problem;
- the impact, e.g. a skill instruction that could make an agent run something unsafe.

## Scope

In scope:

- the skill and reference content;
- bundled scripts;
- example code and build files;
- the CI workflows in this repository.

Particularly relevant:

- instructions that could lead an agent to run unsafe commands or bypass permissions;
- hidden or misleading content;
- unsafe example code (memory-safety bugs, data races, unpinned downloads).
