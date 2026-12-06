# RetroZilla

An actively maintained fork[citation required] of **[rn10950/RetroZilla](https://github.com/rn10950/RetroZilla)** aimed at making the modern web usable again on vintage PCs: **Windows 95, 98, ME, NT 3.51, NT 4.0, and 2000** (down to a **Pentium II with no SSE**), as well as **Linux**.

Built on Gecko 1.8.1 (the SeaMonkey / Firefox 2 era engine), this continuation keeps the tiny memory footprint and vintage OS compatibility while steadily teaching it to render today's websites instead of crashing or showing blank pages.

- **Active branch:** `nightly` (upstream `rn10950/RetroZilla` mirror is kept on `master`)
- **License:** MPL 1.1 / GPL 2.0 / LGPL 2.1

---

## What Works Today

Compared to classic RetroZilla and Firefox 2, the `nightly` branch brings major improvements to modern site compatibility:

- **Modern layouts & themes:** Multi-column pages, sidebars, sticky headers, dark themes, and responsive layouts render much more cleanly instead of collapsing into unstyled walls of text.
- **Modern JavaScript & interactive pages:** Pages that rely on modern scripts, live updates, saved site settings, and web components are far less likely to break or show up blank.
- **Real sites that render well today:** Wikipedia, Python Docs (including dark mode), Hacker News, Lobsters, DuckDuckGo Lite, Google Search, Example.com, and many blogs, wikis, and documentation sites.
- **Built for real vintage hardware:** Win32 Pentium II builds avoid SSE instructions completely and include MMX-accelerated image/graphics paths for older CPUs.

## What's Still Being Worked On

This is an active work in progress, and not every corner of the modern web works yet:

- **Heavy modern web apps** like GitHub, MDN, YouTube, BBC, and Ars Technica are still being brought up (several render partially or remain unhydrated; see [docs/live-site-audit-2026-12-06.md](docs/live-site-audit-2026-12-06.md) for current site-by-site progress).
- **Some modern media & image formats** aren't supported yet, including WebP images, SVG images inside `<img>` tags, custom web fonts, and modern HTML5 video streaming.
- **Windows 95 real-hardware testing:** The Windows Pentium II cross-build compiles cleanly and passes automated Windows 95 API checks, but static runtime packaging and real-hardware Windows 95 boot testing are still being finalized (see [docs/win95-cross-audit.md](docs/win95-cross-audit.md)).

If you try a site or test a build on real vintage hardware, please open an **Issue**. Bug reports and hardware screenshots are hugely helpful!

---

## Supported Systems

- **Windows:** Windows 95, 98, ME, NT 3.51, NT 4.0, 2000 (and XP/2003)
- **Linux:** x86 / x86_64 (GCC 13+)
- **CPU target:** Pentium II (MMX, zero SSE)

---

## Building From Source

### Linux (GCC 13+)

```bash
MOZCONFIG="$PWD/mozconfig-linux.txt" make -f client.mk build
./obj-linux-release/dist/bin/retrozilla https://www.wikipedia.org/
```

### Windows (Pentium II Cross-Build from Linux via MinGW-w64)

```bash
MOZCONFIG="$PWD/mozconfig-win32-pentium2.txt" make -f client.mk build
# Output: obj-win32-pentium2/dist/bin/retrozilla.exe
```

### Native Windows (Visual C++ 6.0 SP5 + MozillaBuild 1.2)

Upstream RetroZilla's classic Windows 2000 SP4 / XP / 2003 build method is still supported:

1. Install Visual Studio 6.0, [MozillaBuild 1.2](https://ftp.mozilla.org/pub/mozilla/libraries/win32/MozillaBuildSetup-1.2.exe), [VC6 SP5](https://github.com/rn10950/RetroZillaWeb/releases/download/0/vs6sp5.exe) (not SP6), and [VC6 Processor Pack](https://github.com/rn10950/RetroZillaWeb/releases/download/0/vcpp5.exe). *(On 64-bit XP/2003, use [MozillaBuild 1.5](https://ftp.mozilla.org/pub/mozilla/libraries/win32/MozillaBuildSetup-1.5.exe) from a 32-bit `C:\WINDOWS\SysWOW64\cmd.exe` prompt.)*
2. Place the source in a path without spaces (for example `C:\projects\RetroZilla`).
3. Launch `start-msvc6.bat` in `C:\mozilla-build\`.
4. Copy `mozconfig-suite.txt` to `mozconfig` and set `MOZ_OBJDIR` to your build folder.
5. Run `make -f client.mk configure build` (and `make installer` inside `<OBJDIR>/xpinstall` to build an installer).

---

## Contributing

Bug reports, vintage hardware test reports, and pull requests against **`nightly`** are welcome!

- **Roadmap & open tasks:** Browse [kanban/01-backlog/](kanban/01-backlog/) and [docs/live-site-audit-2026-12-06.md](docs/live-site-audit-2026-12-06.md).
- **Developer & portability rules:** See [AGENTS.md](AGENTS.md) and [contributing.md](contributing.md) for VC6 / Windows 95 portability requirements and how to run the automated test gate (`python3 scripts/gate.py`).

## Credits

- Original Mozilla / SeaMonkey / Gecko 1.8.1 contributors
- Upstream RetroZilla by [rn10950](https://github.com/rn10950/RetroZilla) ([original RetroZilla website](https://rn10950.github.io/RetroZillaWeb/))
