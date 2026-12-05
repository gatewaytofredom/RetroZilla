This folder contains a few tests that can be used to test rzGecko's additions.

Just type the URI of the file you want to test into RetroZilla's address bar.

We put these tests into the tree for easier syncing between developers, so everyone
has access to the latest tests.
Automated runner:
  python3 scripts/run_modern_tests.py            # rzTests JS + HTML smoke
  python3 scripts/run_modern_tests.py --full     # + ../pjs snippets + ../pbrowser reftests
Exit code 0 = no new failures, 1 = regression. See scripts/run_modern_tests.py.

Every rzTests/*.js file runs twice (card 109): once in xpcshell (suite
rzTests-js) and once inside the browser (suite rzTests-js-browser, served as
a generated wrapper page with a print() shim). JS files that need chrome
privileges are listed in EXPECTED_SKIP_BROWSER_JS in run_modern_tests.py with
a reason; browser-only failures go in expected-results.json known_fail with a
card id.

Writing an HTML test: put results in an element with id "out" or "results", one
line or element per assertion, starting with PASS or FAIL (FATAL for an aborted
run). Then add the page to expected-results.json:
  min_pass    number of PASS lines a clean run produces
  known_fail  page -> kanban card, for a known bug (reported as XFAIL)
  smoke_only  pages with no assertions; only checked for crashes
