# RetroZilla Pentium II (P6) & 128 MB RAM Tuning Guide

## Target Hardware Profile
- **CPU:** Intel Mobile Pentium II "Dixon" (Family 6, Model 6, 366 MHz, 32 KB L1, 256 KB full-speed on-die L2, 66 MHz SDRAM bus, MMX + CMOV, **no SSE/SSE2**)
- **RAM:** 128 MB SDRAM (~80-120 MB/s sustained memory bandwidth)
- **GPU:** ATI Rage LT Pro AGP 2X (8 MB VRAM, 1024x768 @ 16bpp)
- **OS:** Windows 95 / 98 / ME / NT4 / 2000 / XP SP3

## Compiler & Gating Strategy
1. **Global P6 flags** (`mozconfig-win32-pentium2.txt`):
   - `-march=pentium2 -mtune=pentium2 -mno-sse -mno-sse2 -O2 -fomit-frame-pointer -fno-math-errno`
   - `--enable-strip` to reduce binary footprint and page-in pressure.
   - All shipped `.exe` / `.dll` binaries in `dist/bin/` are verified to contain **0 `%xmm` instructions**.
2. **Three-Layer Gating for MMX & Win32 Hotpaths**:
   - **Compile-time isolation:** MMX kernels live in dedicated `.c` translation units compiled with per-file `-mmmx` only on x86 GCC; VC6 SP5 builds remain untouched.
   - **Runtime CPUID:** `RZ_HasMMX()` checks `EFLAGS.ID` (bit 21) before `CPUID` leaf 1 `EDX` bit 23 (safe on 486/early Pentium).
   - **User kill-switches (`about:config`):**
     - `gfx.mmx.enabled` (default `true`)
     - `gfx.win32.scratch_dib.enabled` (default `true`)
     - `memory.trim_on_idle` (default `true`)

## 128 MB Low-RAM Profile
Copy `rzTests/profiles/lowram-128mb-user.js` as `user.js` into your RetroZilla profile directory to cap bfcache (`max_total_viewers = 0`), cap memory cache at 4 MB, enable minimize + idle working-set trimming, and batch initial layout paints.

## Hardware Benchmark Results (366 MHz Pentium II, 128 MB RAM, XP SP3)

Measured live on Gateway Solo (`192.168.1.113`, Mobile Pentium II "Dixon" 366 MHz, 127.5 MB RAM, ATI Rage LT Pro AGP 2X 8 MB VRAM, 1024x768 @ 16bpp, Windows XP SP3) using the local loopback benchmark (`12x` 640x480 JPEG decode, `12x` 512x512 RGBA PNG decode, `30` frames of 6 overlapping 512x512 RGBA layers, active & +15s idle `tasklist` working set):

| Workload | Baseline (Stock) | Optimized (`067`–`070`) | Optimized + `lowram-128mb-user.js` (`067`–`071`) | Delta vs Baseline |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12x 640x480 decode | 3,145 ms | **3,004 ms** | 3,094 ms | **-4.5%** (-141 ms) |
| PNG 12x 512x512 RGBA decode | 5,458 ms | **4,486 ms** | 4,617 ms | **-17.8%** (-972 ms) |
| Alpha 30 frames (6 layers, XP DDB) | 6,790 ms | 6,800 ms | 6,830 ms | ~0% (XP uses `msimg32!AlphaBlend` for DDBs; Card 068 accelerates Win95/98/NT4 & unoptimized/progressive paints) |
| Active Mem Usage (`retrozilla.exe`) | 44,336 K | 38,276 K | **38,112 K** | **-14.0%** (-6,224 K) |
| Idle (+15s) Mem Usage (`retrozilla.exe`) | 44,336 K | **412 K** | **752 K** | **-99.1%** (-43,924 K) |
| CSS `opacity` solid (40 frames, 4 layers — Card 072) | 2,273 ms | **1,983 ms** | — | **-12.8%** (-290 ms) |
| CSS `opacity` dual-buffer (40 frames, 4 layers — Card 072) | 3,225 ms | **2,954 ms** | — | **-8.4%** (-271 ms) |
| 500-comment HN table fast scroll (50x 900px — Cards 073/074) | 3,025 ms | **2,884 ms** | — | **-4.7%** (-141 ms; plus interactive `WM_MOUSEMOVE` drag coalescing) |

### Microarchitecture Notes from Hardware Testing
- **libpng MMX row filters (`UP`/`SUB`/`AVG`/`PAETH`):** Big win (-17.8% end-to-end including HTTP + zlib + GDI) because row unfiltering runs inside L1/L2 cache and branchless 4-channel MMX Paeth eliminates P6 branch mispredictions.
- **libjpeg MMX:** 4-pixel MMX `YCbCr -> RGB` (`pmulhw` + `packuswb`) gave a clean -4.5% end-to-end win; a row-by-row `pmaddwd` + `movd` IDCT was benchmarked at +169 ms slower due to P6 MMX-to-GPR `movd` transfer stalls and was reverted to scalar Loeffler `jpeg_idct_islow`.
- **Win32 Idle Working-Set Trim (`memory.trim_on_idle`):** Tracking elapsed time since real user/paint activity (`WM_KEY*`/`WM_MOUSE*`/`WM_PAINT`) rather than raw `MsgWaitForMultipleObjects` timeout (which background Gecko timers reset) allowed clean reclamation from ~38 MB down to <1 MB after 10s idle with zero active-browsing thrashing.
- **0 `%xmm` Verification:** Verified `0` real `%xmm` instructions across all rebuilt DLLs (`gkgfx.dll`, `gkgfxwin.dll`, `imglib2.dll`, `gkwidget.dll`) with `emms` present in every MMX kernel.
