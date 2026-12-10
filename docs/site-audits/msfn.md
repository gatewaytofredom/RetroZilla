# Site audit: msfn.org

Date: 2026-12-09. Card 278. Build: obj-linux-release (Linux, Xvfb 1280x1024, throwaway HOME under
/var/tmp, user.js with showInConsole/strict/dump enabled). Artifacts (outside repo):
`/tmp/rz-audit-msfn/` (`run.sh`, `N-8.png`/`N-20.png`/`N-35.png` screenshots, `N.out`/`N.err`
logs, `N.rss`, `N.win`) for URL N = 1, 2, 3 in the order listed below. Every run went through the
RSS watchdog (1.5 GB group limit); no run tripped it.

Window size: the browser window was resized with xdotool to 1024x768 (xwininfo confirms
1024x768+0+0) and F5 was sent.

## Summary

msfn.org is NOT reachable from the audit host, so no page content could be evaluated. All three
URLs end in RetroZilla's "Failed to Connect: The connection was refused when attempting to contact
msfn.org" error page. This is a network-path problem (not a RetroZilla bug): curl, bash /dev/tcp
and ping all fail to the same address, while other hosts work from the same machine
(`curl https://example.com/` -> 200).

Verdict: unreachable from this environment, so the card should go to blocked (or be retried from a
different network). It is not evidence that the site is dead for everyone; I could not confirm
that from here.

## Network evidence

```
DNS: msfn.org -> 151.106.17.234 (system resolver and dig @8.8.8.8 agree; no AAAA record)
     NS: pdns1/pdns2.registrar-servers.com
curl https://msfn.org/board/   -> (7) Failed to connect to msfn.org port 443 after ~2.7 s
curl https://msfn.org/board/forum/8-windows-9xme/ -> (7) Failed to connect after ~3 s
curl https://msfn.org/board/forum/91-windows-9x-member-projects/ -> (28) timed out after 20 s
curl http://msfn.org/board/    -> (28) timed out after 15 s (port 80 as well)
bash /dev/tcp/151.106.17.234/{80,443,22} -> "No route to host" (EHOSTUNREACH) on all three
ping -c2 151.106.17.234 -> 100% packet loss, "+1 errors" (ICMP host unreachable)
curl https://example.com/ -> 200 (general connectivity is fine)
```

The mix of "No route to host" (ICMP host-unreachable from an upstream router) and connect timeouts
points to the server/hosting provider being down, null-routed, or blocking this source address, at
the time of the test. traceroute is not installed, so the failing hop was not identified.

## Per-URL results

| # | URL | Outcome | Peak RSS | Exit |
| - | --- | ------- | -------- | ---- |
| 1 | https://msfn.org/board/ | TLS/network error: "Failed to Connect" error page (connection refused / unreachable) | see note | 0 (watchdog), no crash |
| 2 | https://msfn.org/board/forum/8-windows-9xme/ | same | see note | 0, no crash |
| 3 | https://msfn.org/board/forum/91-windows-9x-member-projects/ | same | see note | 0, no crash |

RSS note: my sampler used `ps -C retrozilla-bin`, which also matched other agents' browsers on the
host, so the per-run number is only an upper bound. The largest retrozilla-bin RSS seen anywhere
on the host at the three sample points was about 70 MB (69668, 59744, 71004 KB); an error page
cannot have used more than that. No memory-guard kill, no hang, no crash, no signals.

### 1. https://msfn.org/board/

- Load outcome: network error. The error page rendered promptly and correctly (screenshot
  `1-35.png`): title "Page Load Error - RetroZilla", heading "Failed to Connect", status bar
  "Done", Try Again button, theme and fonts fine, layout correct at 1024x768.
- Logs: `1.out` is empty; `1.err` only has `retrozilla-bin: Fatal IO error 11 ... on X server`,
  which is emitted when my harness tears down Xvfb while the browser is still alive. It is a
  teardown artifact, not a site or engine fault. No JS, CSS or TLS messages (no TLS handshake ever
  started because the TCP connect failed).
- Visual/usability: none beyond the error page. Nothing to say about the forum itself.
- Root cause: TCP connect to 151.106.17.234:443 fails (EHOSTUNREACH / timeout), see above.

### 2. https://msfn.org/board/forum/8-windows-9xme/

- Same outcome and screenshot (`2-35.png`), same logs. Note the error text says "refused" even
  though the OS error for some attempts was a host-unreachable or timeout; RetroZilla maps both to
  the same page. Minor wording issue only.

### 3. https://msfn.org/board/forum/91-windows-9x-member-projects/

- Same outcome and screenshot (`3-35.png`), same logs. (curl hit a 20 s connect timeout here
  rather than an immediate failure, so the failure mode varies between attempts.)

## Not verifiable

Because nothing loaded, the following expected msfn.org risks are unconfirmed, and are noted only
as untested hypotheses from the site's known stack (Invision Community, modern TLS, heavy JS):

- TLS 1.2/1.3 only with ECDHE suites (RetroZilla handled this on other sites such as github.com).
- Invision's large bundled JS and CSS (custom properties, flex/grid, `:has()`) may render degraded.
- Cloudflare or similar bot challenge fronting the site. No evidence either way here, since the
  connection never completed.

## Recommended follow-ups

1. Re-run this card from a network that can reach 151.106.17.234 (or check an independent
   reachability service). If msfn.org is up elsewhere, rerun the three URLs with the same
   `/tmp/rz-audit-msfn/run.sh` harness; if still down, move card 278 to blocked with this
   evidence.
2. (Low) Error-page wording: "connection was refused" is shown for host-unreachable and timeout
   cases. Distinguishing "no route to host" / "timed out" (NS_ERROR_NET_TIMEOUT vs
   NS_ERROR_CONNECTION_REFUSED mapping in docshell/netError) would be more accurate. Not worth a
   card unless other audits hit the same.
3. Harness note for future audits: sample RSS by the specific browser pid (not `ps -C`) when other
   browsers run on the host, and kill the browser before tearing down Xvfb to avoid the
   "Fatal IO error 11" stderr line.
