# RetroZilla 2.4.0 Hardware & VM Smoke Checklist

Complete this checklist on `retrozilla-<ver>-win32-pentium2.zip` before promoting a `2.4.0` pre-release to `v2.4.0`.

## Target Matrix

| Environment | CPU / RAM | OS Baseline | Result | Tester / Date |
| :--- | :--- | :--- | :--- | :--- |
| Physical Pentium II | Pentium II (no SSE/SSE2), 128-256 MB RAM | Windows XP (SP2/SP3) | PENDING | |
| Windows 98SE VM | Pentium II / i686, 128-256 MB RAM | Windows 98 SE | PENDING | |
| Windows 95 VM | Pentium II / i686, 64-128 MB RAM | Windows 95 OSR2 (+ Winsock 2) | PENDING | |
| Linux x86_64 | x86_64 | Ubuntu / Debian | PENDING | |

## Per-Environment Smoke Steps

Extract the portable archive into a fresh directory (no prior profile) and verify:

1. **Cold Launch & DLL Load:**
   - Double-click `retrozilla.exe` (or run `./retrozilla` on Linux).
   - No missing DLL dialogs (`MSVCRT`, `WS2_32`, `KERNEL32`, `SHLWAPI`, `SHELL32`, etc.) and no `STATUS_ILLEGAL_INSTRUCTION` (`0xC000001D`) on Pentium II.
   - Profile creation succeeds cleanly.
2. **Version Check:**
   - Open `about:` and verify the version string matches the release tag (e.g., `2.4.0-alpha.1` or `2.4.0`).
3. **Local Modern Web Smoke:**
   - Open a local HTML file exercising Flexbox, CSS Grid, CSS variables, SVG, and ES6 JS (or `rzTests/rz-css-grid-auto-placement.htm`).
   - Page renders without layout corruption or console crashes.
4. **Live HTTPS & HTTP/2 Browsing:**
   - Load at least 3 live HTTPS sites (e.g., `https://en.wikipedia.org`, `https://news.ycombinator.com`, `https://github.com`).
   - Verify TLS handshake succeeds, images (PNG/JPEG/GIF/SVG) decode and display, and scrolling is responsive.
5. **Tabs, Downloads & Clean Exit:**
   - Open 5 tabs, switch between them, close them, and download a small file.
   - Close the browser via File -> Exit and confirm the process exits cleanly with no crash dialog or lingering background process.

## Failure Handling

If any environment fails:
1. Record the exact OS version, error dialog / crash address, and URL or action.
2. Fix the root cause on `nightly` with a regression test.
3. Cherry-pick the fix onto `release/2.4`, bump to the next `-alpha.N` or `-rc.N`, and re-run this checklist.
