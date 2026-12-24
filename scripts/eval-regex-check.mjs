#!/usr/bin/env node
// Checks every regex grader of the eval suite against sample answers, offline.
//
// Usage: scripts/eval-regex-check.mjs [--tracked] <evals-dir> <samples.json>
//
//   --tracked  consider only files that git tracks, as CI sees them (check.sh uses this)
//
// samples.json maps "<case>/<grader>" (the case path below the evals dir, then the grader
// file name without .md) to
//   { "pass": ["answer text the grader must pass", ...],
//     "fail": ["answer text the grader must fail", ...] }
// and needs at least one sample on each side for every regex grader.
//
// Cases are found the way the eval runner finds them: a directory that holds prompt.md or
// case.yaml is a case; any other directory is a group that is searched recursively. The
// runner's reserved directories (.git, .claude, node_modules, results, mocks) are skipped.
//
// Exit status (fail closed, like the other checks):
//   0  every regex grader has samples and grades all of them as expected
//   1  a sample is graded wrongly, a regex grader has no samples, or a samples entry has no
//      matching regex grader
//   2  the check cannot run or cannot read the suite exactly as the runner would: missing or
//      unreadable files, symbolic links, invalid JSON, frontmatter outside the strict subset
//      below, graders inside case.yaml, an invalid regex, or an unsupported grader option
import { execFileSync } from "node:child_process";
import { lstatSync, readFileSync, readdirSync } from "node:fs";
import { join, relative, sep } from "node:path";

const usage = "usage: eval-regex-check.mjs [--tracked] <evals-dir> <samples.json>";

// The grader types the eval runner documents. An unknown type is an error, not a skip, so a
// misspelled "regex" grader cannot escape this check.
const GRADER_TYPES = new Set(["regex", "tool_used", "tool_order", "file_exists", "llm", "baseline"]);
// Directory names the runner never treats as cases or groups.
const SKIPPED_DIRS = new Set([".git", ".claude", "node_modules", "results", "mocks"]);
// Unquoted frontmatter values must be plain words, so YAML and this parser read them alike.
const PLAIN_VALUE = /^[A-Za-z0-9_][A-Za-z0-9_.:/-]*$/;
// The one flow map in use: an llm grader that judges a file of the workspace.
const FOCUS_VALUE = /^\{ source: file, path: [A-Za-z0-9_][A-Za-z0-9_./-]* \}$/;

class ScanError extends Error {}

function fail2(message) {
  throw new ScanError(message);
}

// Parses the strict frontmatter subset the graders use: one "key: value" per line, each key
// once, values either plain words or YAML double-quoted strings on one line. Anything YAML
// could read differently (comments, single quotes, trailing spaces, anchors, flow lists,
// "---" inside the block, CRLF line ends, a BOM) is an error rather than a guess.
function frontmatter(text, file) {
  if (text.startsWith("\uFEFF")) fail2(`${file}: byte order mark`);
  if (text.includes("\r")) fail2(`${file}: CR line ends`);
  const m = text.match(/^---\n([\s\S]*?)\n---(\n|$)/);
  if (!m) fail2(`${file}: no frontmatter block`);
  // The runner closes the block at the first "---" anywhere, even inside a value.
  if (m[1].includes("---")) fail2(`${file}: "---" inside the frontmatter`);
  const fields = {};
  for (const line of m[1].split("\n")) {
    const kv = line.match(/^([a-z_]+): (.*)$/);
    if (!kv) fail2(`${file}: cannot parse frontmatter line: ${line}`);
    const [, key, raw] = kv;
    if (Object.hasOwn(fields, key)) fail2(`${file}: duplicate key ${key}`);
    let value;
    if (raw.startsWith('"')) {
      if (!/^"(?:[^"\\]|\\.)*"$/.test(raw)) fail2(`${file}: bad quoted value for ${key}`);
      // The YAML double-quoted escapes accepted here (\\ \" \/ \b \f \n \r \t \uXXXX) mean
      // the same in JSON; JSON.parse rejects the YAML-only ones (\x, \N, \e, ...).
      try {
        value = JSON.parse(raw);
      } catch {
        fail2(`${file}: unsupported escape in ${key}`);
      }
    } else if (PLAIN_VALUE.test(raw)) {
      value = raw;
    } else if (key === "focus" && FOCUS_VALUE.test(raw)) {
      value = raw;
    } else {
      fail2(`${file}: value of ${key} must be a plain word or a double-quoted string`);
    }
    fields[key] = value;
  }
  if (Object.hasOwn(fields, "pattern") && !/^pattern: "/m.test(m[1])) {
    fail2(`${file}: pattern must be a double-quoted string`);
  }
  // This check grades answer text only, so a regex on a file would be tested on the wrong input.
  if (Object.hasOwn(fields, "focus") && fields.type !== "llm") {
    fail2(`${file}: focus is supported for llm graders only`);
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

// Lists the git-tracked paths below dir, relative to dir, or null when not filtering.
function trackedFiles(dir, tracked) {
  if (!tracked) return null;
  let out;
  try {
    out = execFileSync("git", ["ls-files", "-z", "--", dir], { encoding: "utf8" });
  } catch (e) {
    fail2(`cannot list tracked files: ${e.message}`);
  }
  const files = new Set();
  for (const p of out.split("\0")) {
    if (p) files.add(relative(dir, p).split(sep).join("/"));
  }
  if (files.size === 0) fail2(`no tracked files below ${dir}`);
  return files;
}

// Returns the entries of a directory, refusing symbolic links (the runner's handling of them
// is not pinned down here) and, with --tracked, keeping only entries that contain or are
// tracked files.
function entries(dir, rel, tracked) {
  let names;
  try {
    names = readdirSync(dir);
  } catch (e) {
    fail2(`cannot list ${dir}: ${e.message}`);
  }
  const result = [];
  for (const name of names.sort()) {
    const path = join(dir, name);
    const relPath = rel ? `${rel}/${name}` : name;
    const st = lstatSync(path);
    if (tracked && ![...tracked].some((f) => f === relPath || f.startsWith(relPath + "/"))) {
      continue;
    }
    if (st.isSymbolicLink()) fail2(`${path}: symbolic links are not supported`);
    result.push({ name, path, relPath, isDir: st.isDirectory() });
  }
  return result;
}

// Collects the cases below dir: [{ id, dir }], where id is the case path below the evals dir.
function findCases(dir, rel, tracked, cases) {
  const list = entries(dir, rel, tracked);
  const names = new Set(list.filter((e) => !e.isDir).map((e) => e.name));
  if (rel && (names.has("prompt.md") || names.has("case.yaml"))) {
    if (names.has("case.yaml")) {
      const yaml = readFileSync(join(dir, "case.yaml"), "utf8");
      // case.yaml graders are not parsed yet; refuse any mention rather than risk skipping
      // them (quoted keys and flow mappings hide the key from a line-based match).
      if (/\bgraders\b/.test(yaml)) fail2(`${rel}/case.yaml: graders in case.yaml are not supported`);
    }
    cases.push({ id: rel, dir, tracked });
    return;
  }
  for (const e of list) {
    if (e.isDir && !SKIPPED_DIRS.has(e.name)) findCases(e.path, e.relPath, tracked, cases);
  }
}

function graderFiles(c) {
  const gdir = join(c.dir, "graders");
  let st;
  try {
    st = lstatSync(gdir);
  } catch {
    fail2(`${c.id}: no graders/ directory (the runner refuses a case without graders)`);
  }
  if (st.isSymbolicLink() || !st.isDirectory()) fail2(`${c.id}/graders: not a directory`);
  return entries(gdir, `${c.id}/graders`, c.tracked)
    .filter((e) => !e.isDir && e.name.endsWith(".md"))
    .map((e) => e.name);
}

function main(argv) {
  const tracked = argv[0] === "--tracked";
  const args = tracked ? argv.slice(1) : argv;
  if (args.length !== 2) fail2(usage);
  const [evalsDir, samplesFile] = args;

  let samples;
  try {
    samples = JSON.parse(readFileSync(samplesFile, "utf8"));
  } catch (e) {
    fail2(`cannot read samples ${samplesFile}: ${e.message}`);
  }
  if (samples === null || typeof samples !== "object" || Array.isArray(samples)) {
    fail2(`${samplesFile}: top level must be an object`);
  }

  const cases = [];
  findCases(evalsDir, "", trackedFiles(evalsDir, tracked), cases);
  if (cases.length === 0) fail2(`no eval cases below ${evalsDir}`);

  const problems = [];
  const seen = new Set();
  let checked = 0;
  for (const c of cases) {
    for (const f of graderFiles(c)) {
      const id = `${c.id}/${f.slice(0, -3)}`;
      const g = frontmatter(readFileSync(join(c.dir, "graders", f), "utf8"), id);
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
