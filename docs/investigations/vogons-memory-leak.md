# Memory Leak Investigation: vogons.org and github.com

Date: 2026-12-09 (Card 286)
Build: `obj-linux-release` (Linux x86_64, GTK2, Xvfb)
Artifacts (outside repo): `/tmp/rz-leak-vogons/`

## Executive Summary

1. **vogons.org (no unbounded leak reproduced):** Under controlled 10+ minute idle runs (`vogons-home`, `vogons-f46`, `vogons-t44836`) and 2-minute active/reload runs (`vogons-t17341`, `vogons-t17341-reload`, `vogons-t17341-nojs`, `vogons-t17341-noimg`), RSS stayed bounded between 66 MB and 83 MB (`[heap]` on `vogons-t44836` was flat at 22,548 KB from t=5s to t=620s). However, `vogons.org`'s inline SVG logo triggered `Gdk-CRITICAL` warnings (`gdk_window_get_visual` on a non-window `GdkDrawable`), and one `vogons-t17341-nojs` attempt aborted in 2.06s with `double free or corruption (out)` (exit 134) immediately after 9 `Gdk-CRITICAL` pairs.
2. **github.com (100% reproducible, 312 MB/s heap runaway):** Loading `https://github.com/` or `https://github.com/rn10950/RetroZilla` hit the 1.5 GB RSS watchdog in ~5.7s to 6.2s (~1,554 MB to 1,684 MB RSS, 100% of 1 CPU).
3. **Two independent root causes on `github.com`:**
   - **Bug 1 (ESM self-import cycle):** `nsScriptLoader::FetchModuleDependencies` (`content/base/src/nsScriptLoader.cpp:1769`) only checks `LookupModuleNamespace()` (which is not populated until `EvaluateModuleCode`) and has no visited/in-flight module set. `github.com`'s `core-42ad487f486e36a1.js` (446,420 bytes) contains a self-import (`import*as c from"./core-42ad487f486e36a1.js"`), causing an infinite cached `OnStreamComplete -> ConvertToUTF16 -> FetchModuleDependencies` loop that retains `mScriptText` and `mModuleScriptText` via `mParentModule`.
   - **Bug 2 (SVG Cairo nil-surface -> NaN CTM -> infinite dashed stroke loop):** Even with `javascript.enabled=false` (`gh-nojs`), `https://github.com/` still hit 1,684,020 KB (1,644.55 MB) in 6.19s. `nsSVGCairoCanvas::Init` (`layout/svg/renderer/src/cairo/nsSVGCairoCanvas.cpp:282`) calls `gdk_window_get_visual(drawable)` on a non-window `GdkDrawable`, passing `Visual*=NULL` to `cairo_xlib_surface_create`, which returns `&_cairo_surface_nil` (`gfx/cairo/cairo/src/cairo-surface.c:43`) with `device_x_scale = 0.0` and `device_y_scale = 0.0`. `cairo_get_matrix` computes `1/0.0 = Inf` and `0.0 * Inf = -NaN`, leaving `mInitialTransform` as `[-nan, -nan, -nan, -nan, -nan, -nan]`. `nsSVGCairoPathGeometry::GeneratePath` calls `cairo_matrix_invert` (whose `if (det == 0)` check passes on `NaN`) and strokes `ExpandableArrow-stem` (`M1.75 8H11`, `stroke-dasharray: 10`, `stroke-dashoffset: 10px`). Inside `_cairo_stroker_line_to_dashed` (`gfx/cairo/cairo/src/cairo-path-stroke.c:672`), `while (remain)` loops forever with `remain = NaN`, allocating trapezoids via `_cairo_traps_add_trap`.

## Methodology

- Every browser run used `xvfb-run -a` with a throwaway `HOME` under `/tmp/rz-leak-vogons/home-<label>/`, `-CreateProfile default` + `-P default`, and `user.js` in `.retrozilla/default/*.slt/`.
- RSS, VSZ, PSS, private dirty, anon, swap, thread count, CPU jiffies, and FD count were sampled every ~1s into `<label>.rss.csv` via `/tmp/rz-leak-vogons/probe.py`, with a 1.5 GB RSS watchdog (`SIGKILL` above 1.5 GB) to prevent machine swap exhaustion.
- `/proc/<pid>/smaps` summaries were captured at intervals (`t05s`, `t20s`, `t60s`, `t300s`, `end`, and at RSS thresholds `250mb`, `600mb`, `1000mb`, `1300mb`).
- Runaway `github.com` processes were attached with `gdb` (`gh-gdb.gdb.log`, `gh-nojs-gdb.gdb.log`, `gh-bp-js2.gdb.log`, `gh-bp-nojs2.gdb.log`, `gh-bp-nojs3.gdb.log`) and traced with `NSPR_LOG_MODULES=nsHttp:3` (`gh-nspr.nspr.log`).

## RSS Timelines

### 1. vogons.org Measurements

| Run | URL / Mode | Duration (s) | t0 RSS (KB) | End RSS (KB) | Peak RSS (KB / MB) | Outcome |
| :--- | :--- | ---: | ---: | ---: | ---: | :--- |
| `vogons-home` | `https://www.vogons.org/` (idle) | 621.86 | 60,212 | 70,844 | 70,844 / 69.18 | Flat, stopped at limit |
| `vogons-f46` | `viewforum.php?f=46` (idle) | 621.44 | 60,268 | 68,028 | 68,028 / 66.43 | Flat, stopped at limit |
| `vogons-t44836` | `viewtopic.php?t=44836` (39 imgs, idle) | 621.28 | 60,272 | 70,200 | 70,200 / 68.55 | Flat (`[heap]` 22,548 KB at t=5s & t=620s) |
| `vogons-t17341` | `viewtopic.php?t=17341&start=60220` (36 imgs, idle) | 121.87 | 60,528 | 81,756 | 81,776 / 79.86 | Flat (81,756 KB at t=120.83s) |
| `vogons-t17341-reload` | `t=17341` (F5 every 10s) | 121.29 | 60,144 | 84,388 | 84,408 / 82.43 | Leveled off, no unbounded growth |
| `vogons-t17341-nojs` | `t=17341` (`javascript.enabled=false`) | 61.13 | 60,244 | 81,796 | 81,796 / 79.88 | Attempt 1 aborted (exit 134, double free); attempt 2 flat |
| `vogons-t17341-noimg` | `t=17341` (`permissions.default.image=2`) | ~35.25 | 60,760 | 70,360 | 70,360 / 68.71 | Flat |

### 2. github.com Isolation Measurements

| Run | URL / Prefs | Duration (s) | t0 RSS (KB) | Peak RSS (KB / MB) | Outcome |
| :--- | :--- | ---: | ---: | ---: | :--- |
| `gh-default` | `https://github.com/` (default) | 6.20 | 69,144 | 1,610,264 / 1,572.52 | Watchdog SIGKILL (-9), ~312 MB/s `[heap]` growth |
| `gh-noimg` | `https://github.com/` (`permissions.default.image=2`) | 5.70 | 141,996 | 1,584,180 / 1,547.05 | Watchdog SIGKILL (-9) |
| `gh-noh2` | `https://github.com/` (`http2=false`) | 5.69 | 152,748 | 1,630,680 / 1,592.46 | Watchdog SIGKILL (-9) |
| `gh-nspr` | `https://github.com/` (`NSPR_LOG_MODULES=nsHttp:3`) | 5.70 | 138,972 | 1,616,664 / 1,578.77 | Watchdog SIGKILL (-9), ~24 HTTP reqs (cached loop) |
| `gh-nojs` | `https://github.com/` (`javascript.enabled=false`) | 6.19 | 81,372 | 1,684,020 / 1,644.55 | Watchdog SIGKILL (-9), SVG dashed-stroke loop |
| `gh-repo` | `https://github.com/rn10950/RetroZilla` (default) | 5.89 | 68,776 | 1,554,604 / 1,518.17 | Watchdog SIGKILL (-9), ESM self-import loop |
| `gh-repo-nojs` | `https://github.com/rn10950/RetroZilla` (`javascript.enabled=false`) | 21.66 | 84,336 | 85,092 / 83.10 | Flat, stopped cleanly at duration limit |

## Root-Cause Details

### Bug 1: Infinite ESM Module Dependency Loop (`nsScriptLoader::FetchModuleDependencies`)

- **Location:** `content/base/src/nsScriptLoader.cpp` (`nsScriptLoader::FetchModuleDependencies`, line 1769).
- **Mechanism:** `FetchModuleDependencies` parses `import` specifiers and skips dependencies only if `LookupModuleNamespace()` already has an entry. Because `LookupModuleNamespace()` is populated later in `EvaluateModuleCode`, any self-importing or cyclic ES module (`core-42ad487f486e36a1.js` on `github.com` contains `import*as c from"./core-42ad487f486e36a1.js"`) re-requests itself from the cache without bound.
- **GDB evidence (`gh-gdb.gdb.log`):** Main thread spins in `PL_ProcessPendingEvents -> nsInputStreamPump::OnStateStop -> nsHttpChannel::OnStopRequest -> nsStreamLoader::OnStopRequest -> nsScriptLoader::OnStreamComplete -> nsScriptLoader::ConvertToUTF16 -> nsUTF8ToUnicode::Convert`, retaining `mScriptText` and `mModuleScriptText` via `mParentModule` across iterations.

### Bug 2: SVG Cairo Nil Surface, NaN CTM, and Infinite Dashed Stroke Loop

- **Locations:**
  - `layout/svg/renderer/src/cairo/nsSVGCairoCanvas.cpp:282` (`nsSVGCairoCanvas::Init`)
  - `gfx/cairo/cairo/src/cairo-surface.c:43` (`_cairo_surface_nil`)
  - `gfx/cairo/cairo/src/cairo-path-stroke.c:672` (`_cairo_stroker_line_to_dashed`)
- **Mechanism:**
  1. On GTK2, `nsSVGCairoCanvas::Init` calls `gdk_window_get_visual(drawable)` on a non-window `GdkDrawable` (emitting `Gdk-CRITICAL: IA__gdk_window_get_visual: assertion 'GDK_IS_WINDOW (window)' failed` and `IA__gdk_x11_visual_get_xvisual: assertion 'visual != NULL' failed`).
  2. Passing `Visual*=NULL` to `cairo_xlib_surface_create` returns `&_cairo_surface_nil`, whose `device_x_scale` and `device_y_scale` are zero-initialized (`0.0`).
  3. `cairo_get_matrix` -> `_cairo_gstate_apply_device_inverse_transform` divides by `0.0` (`Inf`) and multiplies by `0.0` (`-NaN`), leaving `mInitialTransform` as `[-nan, -nan, -nan, -nan, -nan, -nan]`.
  4. `nsSVGCairoPathGeometry::GeneratePath` calls `cairo_matrix_invert`, whose `if (det == 0)` check passes on `NaN`, setting a NaN CTM.
  5. When painting `github.com`'s `ExpandableArrow-stem` (`M1.75 8H11`, `stroke-dasharray: 10`, `stroke-dashoffset: 10px`), `_cairo_stroker_line_to_dashed` executes `while (remain)` forever because `remain` is `NaN` (`NaN != 0` is true), endlessly allocating trapezoids in `_cairo_traps_add_trap`.
- **Note on `vogons.org`:** `vogons.org`'s inline SVG logo also triggers the `Gdk-CRITICAL` `gdk_window_get_visual` / `gdk_x11_visual_get_xvisual` warnings, and one `vogons-t17341-nojs` run aborted with `double free or corruption (out)` right after 9 `Gdk-CRITICAL` pairs. Without `stroke-dasharray`, it does not enter `_cairo_stroker_line_to_dashed`.

## Follow-Up Implementation Cards

- **Card 287 (P1, `content/base`):** Fix ESM self-import and cycle infinite loop in `nsScriptLoader::FetchModuleDependencies` by tracking an in-flight/visited module URI set on the loader/root request.
- **Card 288 (P1, `layout/svg` + `gfx/cairo`):** Fix `nsSVGCairoCanvas::Init` non-window `GdkDrawable` visual lookup (`gdk_drawable_get_visual` + null/error-surface guard) and guard `_cairo_stroker_line_to_dashed` against non-finite `remain`/`mag` values.
- **Card 289 (P1, `modules/libpr0n/decoders/gif`):** Fix `nsGIFDecoder2::Close()` / `gif_destroy` heap double-free on chunked animated GIF delivery (`iexplorer.gif` from `docs/site-audits/theoldnet.md`).
