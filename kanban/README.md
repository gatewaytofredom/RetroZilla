# RetroZilla Kanban Board

Filesystem-based task board for coordinating the orchestrator and parallel Mistral Vibe CLI workers.

## Lanes
- `01-backlog/` — Scoped, ready-to-claim tasks ordered by priority (`P0` → `P2`).
- `02-in-progress/` — Actively claimed by a worker or orchestrator (must remain file-disjoint).
- `03-review/` — Implementation finished; awaiting orchestrator build, test, and VC6 portability audit.
- `04-done/` — Verified and integrated.
- `05-blocked/` — Waiting on an external dependency or prerequisite card.

## Card Convention
- Copy `TEMPLATE.txt` to `01-backlog/<NNN>-<short-slug>.txt`.
- Every card must declare `OWNS` (exact files/directories writable by that worker) and `ACCEPTANCE CRITERIA`.
- Only the orchestrator moves cards from `03-review/` to `04-done/`.

## Done-readiness
A card moves to `04-done/` only when `python3 scripts/gate.py --card <NNN>` exits 0
(PASS on every runnable stage, no unchecked acceptance boxes, no `known_fail` entries
for the card). `NOT RUN` stages never count as passes. See scripts/gate.py.
