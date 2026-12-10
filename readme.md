# RetroZilla

A modern web browser engine for vintage PCs: **Windows 95 through XP** (down to a **Pentium II with no SSE**) and **Linux**.

Forked from **[rn10950/RetroZilla](https://github.com/rn10950/RetroZilla)** (Gecko 1.8.1 / SeaMonkey), this continuation keeps the tiny memory footprint and 1990s OS compatibility while bringing **2020s CSS, ES6+ JavaScript, and HTML5** directly to old hardware.

- **Downloads:** Grab ready-to-run builds on **[GitHub Releases](https://github.com/gatewaytofredom/RetroZilla/releases)**
- **Branches:** `release/2.4` (2.4.x releases), `nightly` (latest dev), `master` (upstream `rn10950/RetroZilla`)
- **License:** MPL 1.1 / GPL 2.0 / LGPL 2.1

## Downloads

No installer needed: download the archive from **[GitHub Releases](https://github.com/gatewaytofredom/RetroZilla/releases)**, unzip it anywhere, and run `retrozilla.exe` (Windows) or `./retrozilla` (Linux).

| Build | Platform | Requirements |
| :--- | :--- | :--- |
| `retrozilla-*-win32-pentium2.zip` | Windows 95 OSR2 - XP (32-bit) | Pentium II or newer (zero SSE/SSE2), 64-128 MB RAM |
| `retrozilla-*-linux-x86_64.tar.xz` | Linux (64-bit) | x86_64 with GTK2 |

---

## Feature Support Matrix

### Layout & Styling
| Feature | Status | Notes |
| :--- | :---: | :--- |
| **CSS Grid** (`minmax`, named areas, `fr`, `gap`) | Yes | Full modern page grids |
| **Flexbox** (multi-line, wrapping, `order`, alignment) | Yes | Tested against WPT Flexbox subset |
| **Themes & Variables** (`--*` / `var()`, `light-dark()`) | Yes | Live dark/light mode switching |
| **Modern Cascade** (`@layer`, CSS Nesting `&`, `:where()` / `:is()`) | Yes | Includes 2022-2024 CSS specs |
| **Modern Colors & Gradients** (`oklch`, `oklab`, `color-mix`, multi-stop) | Yes | Plus `#RGBA` / `#RRGGBBAA` |
| **Sizing & Flow** (`min/max/clamp`, `aspect-ratio`, `position: sticky`, `display: contents`) | Yes | Responsive layouts & sticky headers |
| **Visuals** (`border-radius`, 2D `transform`, `mask-image`) | Yes | Rounded cards, transforms, and SVG mask icons |
| **Web Fonts** (`@font-face` WOFF / TTF) | Partial | Parsing in place; live font loading in progress |
| **CSS Animations & Transitions** (`@keyframes`, `CSS.supports()`) | Yes | Plus 2D `transform` (3D transforms planned) |

### JavaScript & Web APIs
| Feature | Status | Notes |
| :--- | :---: | :--- |
| **ES6+ Syntax** (`class`, arrows, templates, destructuring, spread, `?.`, `??`) | Yes | Runs natively in C89 SpiderMonkey |
| **Async & Iteration** (`Promise`, `async/await`, generators, `Symbol`, `for..of`) | Yes | Tested against Test262 subset |
| **Collections & JSON** (`Map`, `Set`, `WeakMap`, `WeakSet`, native `JSON`) | Yes | Ephemeron-aware GC for `WeakMap` |
| **Networking** (`fetch`, CORS, `WebSocket` `ws:`/`wss:`, modern TLS) | Yes | Direct connections, no proxy needed |
| **DOM & Observers** (`querySelector`, `Mutation`/`Intersection`/`ResizeObserver`, `URL`) | Yes | Plus `localStorage` and `crypto.getRandomValues` |
| **Heavy Web Apps** (full GitHub UI, YouTube, Discord, big React/Next.js SPAs) | Partial | Still in progress; see [site scoreboard](docs/site-scoreboard-m4.md) |

### HTML5, Graphics & Media
| Feature | Status | Notes |
| :--- | :---: | :--- |
| **HTML5 Parser & Controls** (`<dialog>`, `<details>`, `<template>`, `<picture>`) | Yes | Tested against HTML5lib suite |
| **SVG** (inline `<svg>` and SVG inside `<img>` / CSS masks) | Yes | Crisp vector icons and graphics |
| **Canvas 2D** (`roundRect`, `ellipse`, dashed lines, `Path2D`) | Yes | Modern 2D drawing APIs |
| **JPEG / PNG / GIF** | Yes | With CPUID-gated MMX fast paths |
| **WebP & HTML5 `<video>` Streaming** | Planned | Not yet implemented |

### Platforms & Hardware
| Target | Status | Notes |
| :--- | :---: | :--- |
| **Linux (x86 / x86_64, GCC 13+)** | Yes | Primary build & CI target |
| **Windows 95 OSR2 - XP (Pentium II, zero SSE)** | Yes | Passes Win95 API & zero-SSE audits; live-tested on Pentium II XP (Win95/98 VM smoke in progress; [audit](docs/win95-cross-audit.md)) |
| **Native Windows Build (VC6 SP5)** | Yes | Enforced automatically on every change |

---

## Good to Know

- **What actually works (visually audited, low-JS / content sites):** [example.com](https://example.com/), [Hacker News](https://news.ycombinator.com/), [Python Docs](https://docs.python.org/3/), [Wikipedia](https://en.wikipedia.org/), [Lobsters](https://lobste.rs/), [DuckDuckGo Lite](https://lite.duckduckgo.com/lite/), [NPR Text](https://text.npr.org/), and similar documentation sites, wikis, blogs, and self-hosted tools.
- **What does not work reliably yet:** Sites behind modern JS anti-bot / challenge walls (Google Search results, Cloudflare-gated Stack Overflow, logged-out Reddit) and heavy SPA web apps (GitHub, YouTube, MDN, BBC, Ars Technica) are either blocked by anti-bot JS or still being brought up. See [docs/live-site-audit-2026-12-06.md](docs/live-site-audit-2026-12-06.md) for the last site-by-site visual audit.
- **Security note:** Single-process Gecko 1.8.1 on vintage Windows has no modern OS sandbox. Use it behind a home router for browsing, docs, forums, and retro computing, not for banking or sensitive accounts.

---

## Quick Build

Check your environment first (full Linux, MinGW, and VC6 instructions live in [docs/building.md](docs/building.md)):

```bash
python3 scripts/check_env.py
```

**Linux:**
```bash
MOZCONFIG="$PWD/mozconfig-linux.txt" make -f client.mk build
./obj-linux-release/dist/bin/retrozilla https://en.wikipedia.org/
```

**Windows 95 / Pentium II (cross-compiled from Linux):**
```bash
MOZCONFIG="$PWD/mozconfig-win32-pentium2.txt" make -f client.mk build
# Output: obj-win32-pentium2/dist/bin/retrozilla.exe
```

**Run the full verification gate:**
```bash
python3 scripts/gate.py
```

---

## Contributing & Credits

Bug reports, vintage hardware screenshots, and pull requests against `nightly` are welcome.
- **Build guide:** [docs/building.md](docs/building.md)
- **Portability & engineering rules:** [AGENTS.md](AGENTS.md) and [contributing.md](contributing.md)
- **Open work:** tracked on a personal board kept outside this repository (see the Personal Kanban Board section of [AGENTS.md](AGENTS.md)); file bugs and requests through GitHub Issues

Built on the work of the original Mozilla / SeaMonkey / Gecko 1.8.1 contributors and upstream RetroZilla by [rn10950](https://github.com/rn10950/RetroZilla) ([website](https://rn10950.github.io/RetroZillaWeb/)).
