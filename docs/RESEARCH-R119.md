# Research R119: repo agent round 3

Date: 2026-12-31

This round makes the repo agent guard the release assets and forget old
outcomes over time. The interface stays the same: no LLM, no chat, the same
five entry points, the same CLI flags, the same report line and memory schema
version 1.

## Sources

1. Shared repo agent spec (2026-12-29): the contract for `observe`, `decide`,
   `act`, `learn`, `run_cycle` and `status`, the memory schema, the Laplace
   rate `(wins + 1) / (wins + losses + 2)`, the block at two failures and the
   line `agent: <last> · hit rate NN% (wins/tries) · N blocked`.
2. The release process in `docs/releasing.md` and
   `.github/workflows/windows-release.yml`: every release publishes the same
   six assets, so a README release line or a release workflow that drops one
   is a real drift the agent can catch.
3. The agent-memory skill: old facts should fade unless they keep recurring,
   and the agent-self-evaluation skill: show evidence and confidence instead
   of a bare score.

## What shipped in 1.71.0

- **OBSERVE**: 19 checks now. New `readme_assets` reads the README release
  line (the first line starting with `Release [`) and checks that it names
  all six release assets: `combat-wraith.exe`,
  `CombatWraith-<version>-windows-x64.zip`, `offsets.default.json`,
  `LICENSE`, `RELEASE_NOTES.txt` and `SHA256SUMS.txt`. New
  `release_workflow_assets` reads
  `.github/workflows/windows-release.yml` and checks that the upload list
  still names all six assets (with the `$version` zip template).
- **DECIDE**: a failing `readme_assets` emits `fix_readme_assets` with
  context `readme_assets`, base 0.65 and the expected result "README release
  line names the 6 release assets". A failing `release_workflow_assets` has
  no auto fix and goes to `record_observation` with `review failing checks`.
- **ACT**: `fix_readme_assets` reads `.github/version`, keeps the part of the
  release line before ` carries ` and the rest of the line after the first
  period, and writes the six-asset list with the current version. It honors
  `--agent-dry-run`, is idempotent and fails honestly when the release line
  is missing or has no `carries` list.
- **LEARN**: `recentRate` walks the newest 20 outcomes of the kind as before
  (0.8 step decay), and now also scales each outcome by `0.5 ^ (ageDays / 14)`
  when its ISO UTC timestamp parses. Old losses fade and fresh wins move the
  score faster. A stamp that does not parse keeps the step decay only, so
  1.69 and 1.70 memory files and test fixtures with synthetic stamps behave
  the same. `rate(kind)` and the shared Laplace formula are unchanged.
- **Compatibility**: the memory schema stays version 1; no new required
  fields, no new CLI flags, no menu changes.
- **Tests**: `src/agent_test.cpp` adds cases for `readme_assets` and
  `fix_readme_assets` (dry run, real cycle, idempotent, honest failure),
  `release_workflow_assets` (no auto fix) and the 14-day time decay (exact
  expected value and comparison with unparseable stamps). The clean fixture
  and the CLI fixture now carry the six release assets and a valid
  `windows-release.yml`; the real-repo case expects 19 checks.
  `tools/check_agent_cli.py` covers the CLI end to end on the built exe and
  on `combat-wraith-cli`.

## Why this is real

Every new check reads files the release actually depends on, and the new
action edits the real README release line with a small repeatable change.
The time decay uses the timestamps the agent already saves, so no new memory
field is needed and old memory keeps working.
