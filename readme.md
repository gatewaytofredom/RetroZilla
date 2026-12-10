# RetroZilla

A modern web browser engine for vintage PCs: **Windows 95 OSR2 through XP** (Pentium II+, zero SSE/SSE2, 64-128 MB RAM) and **Linux**.

Forked from [rn10950/RetroZilla](https://github.com/rn10950/RetroZilla) (Gecko 1.8.1 / SeaMonkey) to bring modern CSS, ES6+ JavaScript, HTML5, and HTTP/2 directly to 1990s hardware without dropping Win95/Pentium II support. Tri-licensed MPL 1.1 / GPL 2.0 / LGPL 2.1.

## Downloads

Pre-built binaries are on **[GitHub Releases](https://github.com/gatewaytofredom/RetroZilla/releases)**. Extract and run `retrozilla.exe` (Windows) or `./retrozilla` (Linux).

| Build | Platform | Requirements |
| :--- | :--- | :--- |
| `retrozilla-*-win32-pentium2.zip` | Windows 95 OSR2 - XP (32-bit) | Pentium II+ (no SSE), 64-128 MB RAM |
| `retrozilla-*-linux-x86_64.tar.xz` | Linux (64-bit) | x86_64, GTK2 |

## What's Supported

- **CSS & Layout:** Grid, Flexbox, CSS variables (`--*`, `light-dark()`), `@layer`, CSS Nesting, `:is()`/`:where()`, `calc()`/`min()`/`max()`/`clamp()`, `aspect-ratio`, `position: sticky`, 2D transforms, `@keyframes`/transitions, `CSS.supports()`, Media Queries L4, `oklch`/`oklab`/`hwb`/gradients.
- **JavaScript & Web APIs:** ES6+ (`let`/`const`, classes, arrows, destructuring, spread, `?.`, `??`, `Promise`, generators, `Map`/`Set`/`WeakMap`, `JSON`), `fetch`, `WebSocket`, `URL`, `querySelector`, `Mutation`/`Intersection`/`ResizeObserver`, `localStorage`, `crypto.getRandomValues`.
- **HTML5, Networking & Graphics:** HTML5 parser and elements (`<dialog>`, `<details>`, `<template>`, `<picture>`, form/media tags), inline SVG, Canvas 2D, HTTP/2 + modern TLS, hardened JPEG/PNG/GIF decoders with CPUID-gated MMX fast paths.
- **What works well vs. limits:** Content sites, docs, wikis, and forums (Wikipedia, Hacker News, Python Docs, Lobsters, DuckDuckGo Lite, retro-computing sites) work well. Heavy client-side SPAs (YouTube player, Discord, Google Docs), JS anti-bot walls, WebP, and 3D transforms are not supported yet. Single-process Gecko 1.8.1 has no modern OS sandbox; use it for general browsing, not banking.

## Building from Source

Full Linux, MinGW-w64 cross-compile, and VC6 SP5 instructions are in [docs/building.md](docs/building.md).

```bash
python3 scripts/setup_dev.py
python3 scripts/check_env.py

# Linux
MOZCONFIG="$PWD/mozconfig-linux.txt" make -f client.mk build

# Windows 95 / Pentium II (cross-compiled from Linux)
MOZCONFIG="$PWD/mozconfig-win32-pentium2.txt" make -f client.mk build

# Verification gate
python3 scripts/gate.py
```

## Branches & Contributing

- **Branches:** `release/2.4` (2.4.x releases), `nightly` (default dev branch; target PRs here), `master` (upstream mirror).
- **Guides:** [docs/building.md](docs/building.md), [docs/RELEASING.md](docs/RELEASING.md), [AGENTS.md](AGENTS.md), and [contributing.md](contributing.md).
- **Credits:** Built on Mozilla / SeaMonkey / Gecko 1.8.1 and upstream RetroZilla by [rn10950](https://github.com/rn10950/RetroZilla).
