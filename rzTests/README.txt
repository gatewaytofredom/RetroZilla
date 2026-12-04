This folder contains a few tests that can be used to test rzGecko's additions.

Just type the URI of the file you want to test into RetroZilla's address bar.

We put these tests into the tree for easier syncing between developers, so everyone
has access to the latest tests.
Automated runner:
  python3 scripts/run_modern_tests.py            # rzTests JS + HTML smoke
  python3 scripts/run_modern_tests.py --full     # + ../pjs snippets + ../pbrowser reftests
Exit code 0 = baseline passes, 1 = regression. See scripts/run_modern_tests.py.
