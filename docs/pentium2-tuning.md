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
*(Updated with live before/after numbers as cards 067-071 are measured on hardware.)*
