#!/usr/bin/env node
// Checks every regex grader of the eval suite against sample answers, offline.
//
// Usage: scripts/eval-regex-check.mjs <evals-dir> <samples.json>
//
// samples.json maps "<case>/<grader>" (the grader file name without .md) to
//   { "pass": ["answer text the grader must pass", ...],
//     "fail": ["answer text the grader must fail", ...] }
// and needs at least one sample on each side for every regex grader.
//
// Exit status (fail closed, like the other checks):
//   0  every regex grader has samples and grades all of them as expected
//   1  a sample is graded wrongly, a regex grader has no samples, or a samples entry has no
//      matching grader
//   2  the check cannot run: missing or unreadable files, invalid JSON or frontmatter,
//      an invalid regex, or an unsupported grader option
import { readFileSync, readdirSync, statSync } from "node:fs";
import { join } from "node:path";

const usage = "usage: eval-regex-check.mjs <evals-dir> <samples.json>";

// The grader types the eval runner documents. An unknown type is an error, not a skip, so a
// misspelled "regex" grader cannot escape this check.
const GRADER_TYPES = new Set(["regex", "tool_used", "tool_order", "file_exists", "llm", "baseline"]);

class ScanError extends Error {}

function fail2(message) {
  throw new ScanError(message);
}

// Parses the simple frontmatter the graders use: one "key: value" per line, values either
// unquoted scalars or YAML double-quoted strings without line breaks. Anything else is an
// error rather than a guess, so a grader can never be silently misread.
function frontmatter(text, file) {
  const m = text.match(/^---\n([\s\S]*?)\n---(\n|$)/);
  if (!m) fail2(`${file}: no frontmatter block`);
  const fields = {};
  for (const line of m[1].split("\n")) {
    if (line.trim() === "") continue;
    const kv = line.match(/^([a-z_]+):\s*(.*)$/);
    if (!kv) fail2(`${file}: cannot parse frontmatter line: ${line}`);
    let value = kv[2];
    if (value.startsWith('"')) {
      if (!/^"(?:[^"\\]|\\.)*"$/.test(value)) fail2(`${file}: bad quoted value for ${kv[1]}`);
      // YAML double-quoted escapes used here (\\ and \") match JSON's.
      try {
        value = JSON.parse(value);
      } catch {
        fail2(`${file}: unsupported escape in ${kv[1]}`);
      }
    }
    fields[kv[1]] = value;
  }
  return fields;
}

function grade(grader, text, id) {
  const flags = grader.flags ?? "";
  if (!/^[imsu]*$/.test(flags)) fail2(`${id}: unsupported flags "${flags}"`);
  if (grader.target !== undefined && grader.target !== "last_message") {
    fail2(`${id}: target "${grader.target}" is not supported by this check`);
  }
  let re;
  try {
    re = new RegExp(grader.pattern, flags + "g");
  } catch (e) {
    fail2(`${id}: invalid regex: ${e.message}`);
  }
  const count = (text.match(re) ?? []).length;
  const match = grader.match ?? "contains";
  if (match === "contains") return count > 0;
  if (match === "not_contains") return count === 0;
  const n = match.match(/^count:(\d+)$/);
  if (n) return count === Number(n[1]);
  fail2(`${id}: unsupported match "${match}"`);
}

function main(argv) {
  if (argv.length !== 2) fail2(usage);
  const [evalsDir, samplesFile] = argv;

  let samples;
  try {
    samples = JSON.parse(readFileSync(samplesFile, "utf8"));
  } catch (e) {
    fail2(`cannot read samples ${samplesFile}: ${e.message}`);
  }
  if (samples === null || typeof samples !== "object" || Array.isArray(samples)) {
    fail2(`${samplesFile}: top level must be an object`);
  }

  let cases;
  try {
    cases = readdirSync(evalsDir).filter((c) => c !== "results" && !c.startsWith("."));
  } catch (e) {
    fail2(`cannot list ${evalsDir}: ${e.message}`);
  }

  const problems = [];
  const seen = new Set();
  let checked = 0;
  for (const c of cases.sort()) {
    const caseDir = join(evalsDir, c);
    if (!statSync(caseDir).isDirectory()) continue;
    const gradersDir = join(caseDir, "graders");
    let files;
    try {
      files = readdirSync(gradersDir).filter((f) => f.endsWith(".md"));
    } catch (e) {
      fail2(`cannot list ${gradersDir}: ${e.message}`);
    }
    for (const f of files.sort()) {
      const id = `${c}/${f.slice(0, -3)}`;
      const g = frontmatter(readFileSync(join(gradersDir, f), "utf8"), id);
      if (!GRADER_TYPES.has(g.type)) fail2(`${id}: unknown grader type "${g.type}"`);
      if (g.type !== "regex") continue;
      if (typeof g.pattern !== "string" || g.pattern === "") fail2(`${id}: regex without pattern`);
      seen.add(id);
      const s = samples[id];
      if (!s || !Array.isArray(s.pass) || !Array.isArray(s.fail) || !s.pass.length || !s.fail.length) {
        problems.push(`${id}: needs at least one "pass" and one "fail" sample`);
        continue;
      }
      for (const [want, list] of [[true, s.pass], [false, s.fail]]) {
        for (const text of list) {
          if (typeof text !== "string") fail2(`${id}: samples must be strings`);
          checked++;
          if (grade(g, text, id) !== want) {
            problems.push(`${id}: expected ${want ? "PASS" : "FAIL"} for ${JSON.stringify(text)}`);
          }
        }
      }
    }
  }
  for (const id of Object.keys(samples)) {
    if (!seen.has(id)) problems.push(`${id}: samples entry without a regex grader`);
  }

  if (problems.length) {
    for (const p of problems) console.error(`eval-regex-check: ${p}`);
    console.error(`eval-regex-check: ${problems.length} problem(s)`);
    return 1;
  }
  console.log(`eval-regex-check: OK (${seen.size} regex graders, ${checked} samples)`);
  return 0;
}

try {
  process.exitCode = main(process.argv.slice(2));
} catch (e) {
  // Only the message: a stack trace would print absolute paths.
  console.error(`eval-regex-check: ${e instanceof Error ? e.message : String(e)}`);
  process.exitCode = 2;
}
