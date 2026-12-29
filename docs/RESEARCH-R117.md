# Research R117: repo agent

Date: 2026-12-29

This round gives combat-wraith its own autonomous self-learning agent, with
the same interface as the other ezurinho repos: no LLM and no chat. The agent
watches the repo, picks one action with rules and the learned success rate,
applies it when it is safe, and remembers every outcome so it chooses better
over time.

## Sources

1. Shared repo agent spec (2026-12-29): the five entry points `observe`,
   `decide`, `act`, `learn`, `run_cycle` plus `status`; the memory schema, the
   Laplace rate and the one-line report format shared by every repo.
2. The research agent pattern from ezur-bot: observe, decide with rules, act,
   and keep a memory of what worked and what failed.
3. The repo's own gates: `tools/check_readme_truth.py`,
   `tools/check_english.py`, `tools/check_ui_style.py`,
   `tools/check_workflow_hygiene.py`, `tools/check_settings_check.py` and
   `tools/check_cli.py`. The agent repeats the light ones in C++ so a cycle
   needs no build and no subprocess.

## What shipped in 1.69.0

- **Module**: `src/agent.hpp` and `src/agent.cpp` in `namespace wraith::agent`.
  Portable C++20 with only the standard library, the vendored JSON header,
  `src/fileio.hpp` for atomic writes and `src/flags.hpp` for the one flag list.
- **OBSERVE**: reads `.github/version`, the saved ctest log or the light check
  counts, 15 checks (`version_file`, `version_readme`, `version_changelog`,
  `version_verify`, `readme_flags`, `readme_files`, `usage_flags`,
  `agent_docs`, `english`, `ui_style`, `workflow_hygiene`, `ci_workflows`,
  `offsets_json`, `deps_manifest`, `agent_memory`), recent errors, the CI
  state (`unknown` when no run status is available) and dependency signals
  (missing packages, range versions, pinned workflow actions).
- **DECIDE**: rules emit candidates for failing checks; every candidate is
  scored `base * (0.25 + 0.75 * rate(kind))` where `rate(kind)` is the Laplace
  rate `(wins + 1) / (wins + losses + 2)`, so the rate starts at 0.5 and moves
  with every outcome. Ties break by base, kind and context. A low-priority
  `record_observation` candidate keeps the agent busy when everything passes.
- **ACT**: `fix_version_docs`, `fix_readme_flags`, `fix_workflow_timeout`,
  `fix_agent_docs`, `repair_agent_memory` and `record_observation`. Each is
  idempotent, safe (no delete, no push, no release, no secrets), honors
  `--agent-dry-run`, and returns an honest failure when the problem cannot be
  fixed safely (for example a rejected flag in README prose).
- **LEARN**: appends every act to `history` (capped at 200 newest entries),
  updates `stats[kind]` wins, losses, tries and last stamp, counts consecutive
  failures for the same kind and context, adds a `blocked` entry at two,
  clears it on a success, and writes `agent-memory.json` atomically. The
  summary exposes the hit rate, per-kind stats, the blocked list and the last
  entry.
- **CLI**: `--agent-run`, `--agent-status`, `--agent-json`, `--agent-dry-run`
  and `--agent-reset-memory` on the overlay exe and on `combat-wraith-cli`.
  `src/flags.cpp` owns `flagNames()`, the single list the README, the usage
  text and the agent compare against.
- **Menu**: the info page (page 5) draws one flat row with the agent line
  (`agent: fix version docs · hit rate 67% (4/6) · 1 blocked`) using the menu
  palette tokens, so it follows dark and light mode. The live host reads
  `agent-memory.json` and re-reads it only when the file changes.
- **Tests**: `src/agent_test.cpp` builds as `combat-wraith-agent-test` (ctest
  on every platform, also in `tests.bat`). It proves the initial 0.5 rate and
  score, the choice change after learning, the block after two failures and
  the skip, the block clear on success, persistence, dry run, the 200-entry
  cap, memory repair and reset, status text and JSON, the real checks on temp
  fixtures and one real cycle on this repository. `tools/check_agent_cli.py`
  runs the flags end to end on the built overlay exe and the portable CLI.
