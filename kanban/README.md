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
(PASS on every runnable stage, no unchecked acceptance boxes, and no `known_fail`
entries pointing to the card). `NOT RUN` stages never count as passes. See `scripts/gate.py`.
