# RetroZilla Kanban Board

Filesystem-based task board for tracking scoped engineering work in this repository. External bug reports and feature requests can also be filed through GitHub Issues.

## Lanes
- `01-backlog/`: Scoped, ready-to-claim tasks ordered by priority (`P0` to `P2`).
- `02-in-progress/`: Actively claimed work (keep parallel work file-disjoint using `OWNS`).
- `04-done/`: Verified and integrated into `nightly`.
- `05-blocked/`: Waiting on an external dependency, hardware, or prerequisite card.

## Card Convention
- Copy `TEMPLATE.txt` to `01-backlog/<NNN>-<short-slug>.txt`.
- Declare `OWNS` (exact files or directories touched by the card) and `ACCEPTANCE CRITERIA`.
- Record prerequisite cards in `DEPENDS_ON`.

## Done-Readiness
A card moves to `04-done/` only when `python3 scripts/gate.py --card <NNN>` exits `0`
(PASS on every runnable stage, no unchecked acceptance boxes, verified evidence
annotations, and no `known_fail` entries pointing to the card). `NOT RUN` stages
never count as passes. See `scripts/gate.py` and `scripts/card_evidence.py`.

## Acceptance Box Evidence Annotations
For all cards with `ID >= 218` or `CREATED >= 2026-12-08`, every ticked acceptance
box (`- [x] ...`) must end with exactly one evidence annotation verified by
`scripts/gate.py --card <NNN>` in the same run:

- `(test: <file>[#<assertion-id>], ...)`
  - Links the box to one or more comma-separated test files, each optionally with
    a `#<assertion-id>`.
  - For `rzTests/` files (for example `rz-net-http2-mux.htm#h2-negotiated` or
    `rz-js-map.js`), tests may emit tagged lines `PASS [<id>]: ...` or
    `FAIL [<id>]: ...`. `run_modern_tests.py --results-json` records per-file
    statuses and tagged assertion maps (covering both xpcshell and browser runs
    for `.js` tests). Both the file and every named assertion ID must `PASS`.
  - For Python stdlib unittest files under `tests/` (for example
    `tests/test_card_evidence.py` or
    `tests/test_card_evidence.py#test_missing_annotation`), `gate.py --card` runs
    the unittest module and verifies the suite (and named test method, if given)
    passed.
- `(gate: <stage>)`
  - Links the box to a gate stage: `vc6`, `build`, `tests`, `reftests`, `win95`,
    or `no_sse`. That stage must be `PASS` in the same gate run (`NOT RUN` fails).
- `(manual: <why it cannot be automated>)`
  - Marks a box that cannot be automated. Every manual box is printed in the gate
    summary for reviewer visibility. A card fails if more than half of its
    acceptance boxes are manual.

Pre-cutoff cards (`ID < 218` and `CREATED < 2026-12-08`) keep legacy behavior
(unchecked boxes and `known_fail` still fail) and emit a warning instead of
enforcing box annotations.
