Per-test expectation sidecars for rzTests (kanban card 141).

Each new test card adds its own JSON file here instead of editing
rzTests/expected-results.json, eliminating merge conflicts across
parallel workers.

Schema (one file per test, e.g. rz-my-feature.json):
  {
    "file": "rz-my-feature.htm",   // optional; defaults to <stem>.htm/.html/.js
    "min_pass": 10                 // or "smoke_only": true, or "known_fail": "123"
  }

Rules:
- A test must NOT appear in both rzTests/expected-results.json and a sidecar
  here (run_modern_tests.py and gate.py fail fast on duplicates).
- Known failures must specify the tracking card ID string; gate.py --card <NNN>
  blocks closing card NNN while any sidecar or expected-results.json entry
  still lists "known_fail": "<NNN>".
