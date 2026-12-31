# Research R121: repo agent round 5

Date: 2026-12-31

This round makes the repo agent guard pinned workflow actions and trust context
evidence by confidence. The interface stays the same: no LLM, no chat, the
same five entry points, the same CLI flags, the same report line and memory
schema version 1.

## Sources

1. Shared repo agent spec (2026-12-29): the contract for `observe`, `decide`,
   `act`, `learn`, `run_cycle` and `status`, the memory schema, the Laplace
   rate `(wins + 1) / (wins + losses + 2)`, the block at two failures and the
   line `agent: <last> · hit rate NN% (wins/tries) · N blocked`.
2. GitHub Docs, "Secure use reference" and "Using pre-written building blocks
   in your workflow": pin actions to a full-length commit SHA, because tags
   and branches can move while a SHA is immutable. The repo already pins
   `actions/checkout`, `actions/setup-node`, `actions/cache`,
   `actions/upload-artifact` and `raven-actions/actionlint` to 40-character
   SHAs, so an unpinned action is real drift the agent can catch and copy
   from a known pin.
3. The agent-memory skill: a claim with little evidence should lean on the
   broader prior; the agent-self-evaluation skill: show evidence and
   confidence instead of a bare score.
4. `docs/RESEARCH-R119.md` and `docs/RESEARCH-R120.md`: kind recency (14
   days), context recency (7 days) and context stats.

## What shipped in 1.73.0

- **OBSERVE**: 21 checks now. New `workflow_pins` reads every
  `.github/workflows/*.yml` file and checks that every `uses:` action is
  pinned to a full 40-character hex commit SHA. Local `./` actions and
  `docker://` uses are skipped. The detail names the first unpinned
  `file:line action@ref` and how many more are missing.
- **DECIDE**: a failing `workflow_pins` emits `fix_workflow_pin` with the
  workflow path as its context, base 0.75 and the expected result "every
  workflow action is pinned to a full SHA".
- **ACT**: `fix_workflow_pin` scans every workflow for pinned SHAs per
  action. For each unpinned `uses:` line in the target workflow it copies
  the single known SHA for that action and keeps the rest of the line. It
  honors `--agent-dry-run`, is idempotent and fails honestly when no pinned
  SHA exists for the action or when workflows disagree on more than one SHA.
- **LEARN**: `effectiveRate` now mixes the kind signals and the context
  signals by context confidence:
  `kindRate = (2 * rate + recentRate) / 3`,
  `contextMix = (contextRate + recentContextRate) / 2`,
  `effective = kindRate * (1 - w) + contextMix * w`,
  where `w = tries / (tries + 2)` for the `kind|context` pair. A file or
  check with one try only moves the score a little; a file or check with a
  record moves it more, and a pair with no context stats uses the kind rate
  only.
- **Compatibility**: the memory schema stays version 1; no new required
  fields, no new CLI flags, no menu changes.
- **Tests**: `src/agent_test.cpp` adds cases for `workflow_pins` and
  `fix_workflow_pin` (dry run, real cycle, idempotent, honest refusal when
  no pinned SHA exists) and for confidence-weighted context learning (exact
  formula and low-evidence check). The real-repo case expects 21 checks.
  `tools/check_agent_cli.py` covers the CLI end to end on the built exe and
  on `combat-wraith-cli`.

## Why this is real

Every workflow action in the repo is already pinned, and a new workflow that
uses a tag is a real supply-chain drift. The action only copies a SHA that
already exists in the repo for the same action and refuses when the answer is
missing or ambiguous, so a person still reviews new pins. The confidence
weight uses the `tries` count the agent already saves, so no new memory field
is needed and old memory keeps working.
