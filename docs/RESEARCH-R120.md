# Research R120: repo agent round 4

Date: 2026-12-31

This round makes the repo agent guard workflow permissions and learn recent
context outcomes faster. The interface stays the same: no LLM, no chat, the
same five entry points, the same CLI flags, the same report line and memory
schema version 1.

## Sources

1. Shared repo agent spec (2026-12-29): the contract for `observe`, `decide`,
   `act`, `learn`, `run_cycle` and `status`, the memory schema, the Laplace
   rate `(wins + 1) / (wins + losses + 2)`, the block at two failures and the
   line `agent: <last> · hit rate NN% (wins/tries) · N blocked`.
2. GitHub Docs, "Secure use reference" and "Workflow syntax for GitHub
   Actions": set the default `GITHUB_TOKEN` permissions to read access for
   repository contents at the top level, then raise them for individual jobs
   that need more. A workflow without a top-level `permissions:` key inherits
   the repository default, so the agent now checks every workflow file.
3. The agent-memory skill: old facts should fade unless they keep recurring,
   and the agent-self-evaluation skill: show evidence and confidence instead
   of a bare score.
4. `docs/RESEARCH-R119.md` and the 1.70 and 1.71 agent rounds: kind recency,
   context stats and the 14-day kind half-life.

## What shipped in 1.72.0

- **OBSERVE**: 20 checks now. New `workflow_permissions` reads every
  `.github/workflows/*.yml` file and checks that it declares a top-level
  `permissions:` line (no leading spaces, before `jobs:`). The detail names
  the first file without permissions and how many more are missing.
- **DECIDE**: a failing `workflow_permissions` emits
  `fix_workflow_permissions` with the workflow path as its context, base 0.7
  and the expected result "every workflow declares top-level permissions".
- **ACT**: `fix_workflow_permissions` inserts `permissions:` with
  `contents: read` and a blank line before the top-level `jobs:` line. It
  honors `--agent-dry-run`, is idempotent and fails honestly when the file
  has no `jobs:` line or when it has write markers (`contents: write`,
  `id-token: write`, `gh release`, `git push`, `npm publish` or
  `pull_request_target`), so it never weakens a release or publish job.
- **LEARN**: new `Memory::recentContextRate(kind, context)` walks the newest
  20 outcomes for that `kind|context` pair, decaying each step by 0.8 and
  each day by `0.5 ^ (ageDays / 7)`. The score now blends four signals:
  `(2 * rate + recentRate + contextRate + recentContextRate) / 5`. A pair
  with no history falls back to its Laplace context rate, so old memory files
  keep the same behavior as before plus the new signal. `--agent-status`
  text now prints confidence on each context row, matching the kind rows.
- **Compatibility**: the memory schema stays version 1; no new required
  fields, no new CLI flags, no menu changes.
- **Tests**: `src/agent_test.cpp` adds cases for `workflow_permissions` and
  `fix_workflow_permissions` (dry run, real cycle, idempotent, honest refusal
  on a write workflow) and for recent context learning (7-day half-life with
  exact weights, fallback, and a decision flip from old context wins to fresh
  context wins). The clean fixture and the CLI fixture now declare top-level
  permissions; the real-repo case expects 20 checks. `tools/check_agent_cli.py`
  covers the CLI end to end on the built exe and on `combat-wraith-cli`.

## Why this is real

Every workflow in the repo needs `GITHUB_TOKEN` permissions, and a missing
top-level block is a real security drift that a new workflow can introduce.
The new action only adds the least-privilege read default and refuses when a
file shows write intent, so a person still reviews release changes. The
recent context rate uses the timestamps and contexts the agent already saves,
so no new memory field is needed and old memory keeps working.
