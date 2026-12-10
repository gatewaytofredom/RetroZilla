# Site audit: theoldnet.com

Date: 2026-12-09. Card 282. Build: obj-linux-release (Linux, Xvfb 1280x1024, throwaway HOME under
/var/tmp, user.js with showInConsole/strict/dump enabled). Artifacts (outside repo):
`/tmp/rz-audit-theoldnet/` (`run.sh`, `N-8.png`/`N-20.png`/`N-35.png`, `N.out`/`N.err`, `N.rss`,
`gdb.out`, `home.html`, `gifs/`, `slow.py`). Every browser run went through the 1.5 GB RSS
watchdog; none tripped it. Window was resized with xdotool to 1024x768 (xwininfo confirms) and F5
sent. Peak browser RSS was about 61-62 MB in every run (sampled with `ps -C retrozilla-bin`, which
cannot distinguish concurrent browsers from other audit agents, so treat it as approximate).

## Summary

| URL | Outcome |
| :-- | :-- |
| http://theoldnet.com/ | CRASH: SIGABRT ("free(): double free detected in tcache 2") in the GIF decoder, reproducible every time (3 of 3 runs); no page ever painted |
| http://theoldnet.com/get?url=yahoo.com&year=1998 | OK: 302 to a web.archive.org snapshot, rendered cleanly |

The host is reachable and alive (curl and example.com control both fine), so this card should NOT
go to blocked. The finding is a real RetroZilla crash bug triggered by the home page's GIFs.

## Network notes

- DNS theoldnet.com -> 138.197.157.224; nginx/Express backend, plain HTTP, no TLS needed.
- A plain `curl` gets only the 11-byte body "Hello World" for every path (UA gating). With a
  Firefox 2 style User-Agent the server returns the real 78 KB iso-8859-1 home page (a 1990s style
  link directory with about 184 `<img>` tags, 75 unique, nearly all GIFs, plus 3 script tags:
  googletagmanager gtag.js and `//webring.theoldnet.com/widget/widget.js`). Audit conclusions are
  based on what RetroZilla itself fetched, not on the curl output.
- `/get?url=yahoo.com&year=1998` answers `302 Location:
  https://web.archive.org/web/19981022173245if_/http://yahoo.com` (the "year" param is turned into
  a Wayback timestamp). The page the browser finally showed was
  `https://web.archive.org/web/19981212034238if_/http://www.yahoo.com/` (Wayback picked the nearest
  capture).

## URL 1: http://theoldnet.com/

Outcome: crash. The browser process aborted before the first paint; screenshots at 8/20/35 s are
the black Xvfb root (no window left). `1.err`: `free(): double free detected in tcache 2` then
`Aborted (core dumped)`; `1.out` empty; no JS console output (it dies first). Control run of
http://example.com/ in the same harness rendered fine, so this is not a harness/profile problem.

gdb backtrace (release build, partial symbols, `gdb.out`):

```
#6  malloc_printerr "free(): double free detected in tcache 2"
#8  __GI___libc_free
#9  gif_destroy(gif_struct*)            libimglib2.so
#10 nsGIFDecoder2::Close()              libimglib2.so
#11 imgRequest::OnStopRequest(...)      libimglib2.so
#12 ProxyListener::OnStopRequest
#13 nsStreamListenerTee::OnStopRequest  libnecko.so
#14 nsHttpChannel::OnStopRequest
...  nsInputStreamPump -> PL_ProcessPendingEvents -> GTK2 event_processor_callback
```

Bisection (all in `/tmp/rz-audit-theoldnet/`):

1. A local copy of the page with `<base href=http://theoldnet.com/>` still crashes; a copy with all
   `<img>` removed does not need scripts to crash, and a page containing only the 75 unique image
   URLs still crashes. So the trigger is image loading, not JS or CSS.
2. Halving the unique list narrowed it to 19 GIFs, then to a single file:
   `/images/iexplorer.gif` (9132 bytes, GIF89a, 88x31, 20 frames; frame 1 and 20 are full 88x31,
   frames 2-19 are 25x25 sub-rectangles at offset 60,3; ends with a trailing application extension
   block after the last image and then the 0x3B trailer).
3. The same GIF served from a local python server at full speed does NOT crash (all 66 downloaded
   GIFs rendered fine when delivered in one chunk). Served in 64-byte chunks with a 3 ms delay
   (`slow.py`) it crashes (`double free or corruption (fasttop)` in one run, tcache double free in
   the others). So the bug depends on incremental delivery (multiple OnDataAvailable calls splitting
   the stream at awkward points) of an animated GIF, and fails at stream close.
4. A page with only 1 other GIF from that set did not crash, so it is specific to this file's
   structure plus chunk boundaries, not "any GIF over the network".

Visual/usability: nothing renders at all, so the home page is completely unusable (the browser
exits). Any site using this kind of animated GIF with a trailing extension is at risk; this is a
security-relevant heap corruption (double free on attacker-controlled image data), not just a
cosmetic bug.

Root-cause hypothesis: `gif_destroy` (modules/libpr0n/decoders/gif/GIF2.cpp area) frees a buffer
(likely the saved-frame/`hold`/`local_colormap` or `rowbuf`/`hold_data` style pointer) that was
already freed or reassigned while parsing a chunk-split extension block / frame boundary, without
nulling the pointer, so Close() after a complete stream double-frees. Not confirmed (no debug
symbols; source not read for this audit).

## URL 2: http://theoldnet.com/get?url=yahoo.com&year=1998

Outcome: OK. 302 to web.archive.org, loaded over HTTPS (TLS worked, no cert errors), window title
"Yahoo! - RetroZilla", status "Done". Screenshot `2-35.png` shows the 1998 Yahoo! directory: logo
and nav buttons, Yahoo! Games / Travel / Corbis banner, search box, two-column category list,
footer links all laid out correctly (viewport 1024x768, content area scrolls; vertical scrollbar
present). No stdout/stderr output (`2.out`/`2.err` empty), no JS errors, no hang. RSS about 61 MB.

Minor observation: the Wayback toolbar is absent because the `if_` URL flavour is used (by
design). Nothing broken seen.

## Recommended follow-up backlog cards

1. fix(imgdecoders) P1 (security): GIF decoder double free in `gif_destroy` on incremental
   delivery of `iexplorer.gif`. Add a regression test that feeds the GIF through
   `nsGIFDecoder2::WriteFrom` in many small chunk sizes (xpcshell or fuzz corpus entry under
   `fuzz/` for `fuzz_image_decoders`) and a negative-control proof. Keep the repro:
   `/tmp/rz-audit-theoldnet/gifs/_images_iexplorer.gif` (download from
   http://theoldnet.com/images/iexplorer.gif with a browser-like UA) and the chunked server
   `slow.py 64 ms-delay`.
2. test(fuzz) P2: extend the image-decoder fuzz harness to split input into random chunks, since
   the single-shot path hid this bug.
3. audit follow-up P3: once card 1 is fixed, re-run this audit to examine the real home page
   layout (nothing past the crash could be assessed), including the webring widget script and
   gtag.js behaviour.

## Process notes (honesty)

- My first batch used `pkill -f retrozilla-bin`, which matched my own wrapper (exit 144); the
  script was fixed to `pkill -x`. During cleanup I ran `pkill -x retrozilla-bin -u <me>`, which
  can also kill another concurrent audit agent's browser for the same Unix user; if another
  audit shows an unexplained kill around 2026-12-09 05:3x local, that is the cause.
