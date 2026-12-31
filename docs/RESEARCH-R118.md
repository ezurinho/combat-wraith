# Research R118: repo agent round 2

Date: 2026-12-30

This round makes the repo agent from 1.69.0 learn sharper and cover two more
real repo problems, while keeping the same interface: no LLM, no chat, the
same five entry points, the same CLI flags, the same report line and memory
schema version 1.

## Sources

1. Shared repo agent spec (2026-12-29): the contract for `observe`, `decide`,
   `act`, `learn`, `run_cycle` and `status`, the memory schema, the Laplace
   rate `(wins + 1) / (wins + losses + 2)`, the block at two failures and the
   line `agent: <last> · hit rate NN% (wins/tries) · N blocked`.
2. The repo's own gates: `tools/check_workflow_hygiene.py` flags a checkout
   that keeps the token and the embedded offsets header must stay in sync
   with `offsets.json`; `tools/check_readme_truth.py` and the docs use many
   `docs/...` paths that can rot when a file is renamed.
3. Learning ideas from the agent-memory and agent-self-evaluation skills:
   keep one fact per key, prefer evidence-backed rates with a prior, and show
   how much evidence backs each rate instead of a bare percentage.

## What shipped in 1.70.0

- **OBSERVE**: 17 checks now. New `offsets_embedded` compares the body
  between `R"WRAITH_OFFSETS(` and `)WRAITH_OFFSETS"` in
  `src/offsets_default_embedded.hpp` with `offsets.json`. New `doc_links`
  scans `README.md`, `CHANGELOG.md`, `docs/BUILD.md` and `docs/VERIFY.md` for
  `docs/...` paths and fails when one does not exist.
- **DECIDE**: the score is `base * (0.25 + 0.75 * effectiveRate(kind, context))`
  with
  `effectiveRate = (2 * rate(kind) + recentRate(kind) + contextRate(kind, context)) / 4`.
  `rate(kind)` stays the shared Laplace rate. `recentRate` walks the newest
  20 outcomes of the kind from the history with a weight of 0.8 per step and
  falls back to `rate(kind)` when the kind has no history. `contextRate` is
  the Laplace rate of the `kind|context` stats and starts at 0.5. New
  candidates: `fix_workflow_token` (base 0.7, context is the workflow file)
  and `fix_offsets_embedded` (base 0.8, context `offsets_embedded`).
- **ACT**: `fix_workflow_token` adds `persist-credentials: false` under an
  existing `with:` block at the child indent, or adds `with:` first when the
  checkout step has none. `fix_offsets_embedded` rewrites the embedded block
  from `offsets.json` and fails honestly when the header or the markers are
  missing. Both honor `--agent-dry-run`, are idempotent and only touch the
  one workflow file or the one header.
- **LEARN**: `agent-memory.json` keeps `contexts` keyed `kind|context` and a
  `streak` in every stats entry. A win resets the kind and context streaks; a
  loss raises both. Blocks still land at two consecutive failures for the
  same kind and context and still clear on a retry success.
- **Block pruning**: `run_cycle` removes a blocked entry once the check tied
  to it passes (`fix_version_docs` to its version check, `fix_readme_flags`
  to `readme_flags`, both workflow fixes to `workflow_hygiene`,
  `fix_offsets_embedded` to `offsets_embedded`, `fix_agent_docs` to
  `agent_docs`, `repair_agent_memory` to `agent_memory`). A still failing
  check keeps its block and the action stays skipped, so a block never
  retries blindly.
- **Status**: `confidence` is `tries / (tries + 2)` at the top level and per
  kind. Text adds `confidence:`, a `contexts:` list and a `streak` plus
  `confidence` on each kind row. JSON adds top-level `confidence`, per-kind
  `streak` and `confidence`, and a `contexts` object. The shared report line
  is unchanged.
- **Compatibility**: memory stays version 1 with required `stats`, `blocked`
  and `history`; `contexts` and `streak` are optional. A 1.69 file loads with
  its old rate and no context bias; a 1.70 file writes both new fields and
  rejects a negative streak on load.
- **Tests**: `src/agent_test.cpp` adds context-aware choice, recency weighting
  with the 0.8 decay, streak and confidence in text and JSON, stale block
  pruning, `fix_workflow_token` with and without a `with:` block,
  `fix_offsets_embedded`, `doc_links` and 1.69 memory compatibility. The real
  repo case now expects 17 checks. `tools/check_agent_cli.py` checks the new
  status fields on the built overlay exe and on `combat-wraith-cli`.

## Why this is real

Every new check reads files in the repo and every new action edits a real
file with a small, safe, repeatable change. The learning changes are visible
in the numbers: with two failures on one context and three wins on another,
the context that worked wins even when its base is lower. No new flags, no
new menu rows and no new dependencies were added.
