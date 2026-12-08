# `gfx/src/` Module Map (CPU/Hardware Dispatch, Blending & Win32 Gfx)

Strict C89 in `*.c` kernels and `config/rz_*_caps.h`; VC6-safe C++98 in `*.cpp`. Win32 Pentium II builds MUST emit 0 unguarded SSE/SSE2 instructions (`-march=pentium2 -mno-sse -mno-sse2`) and 0 static post-Win95 imports.

## Core Files & Entry Symbols
- `nsCPUDetect.{h,cpp}`: Runtime CPU capability detection (`RZ_HasMMX`, `RZ_HasCMOV`, `RZ_IsMMXEnabled`, `RZ_IsScratchDIBEnabled`, pref gating). Replaced/extended by `config/rz_cpu_caps.h` and `nsRZKernelDispatch` in Card 185 (`docs/cpu-platform-dispatch.md`).
- `nsRZOsCaps.{h,cpp}`: Centralized OS-API capability dispatch (`RZ_GetOsCaps`, `RZ_HasOsApi`, `RZ_GetOsTier`, `RZ_GetOsProcTable`, `RZ_TrimProcessWorkingSet`) backed by `config/rz_os_caps.h` (Card 190).
- `nsHardwareCaps.{h,cpp}`: Hardware probes + unified 4-tier `RZResourceProfile` (`RZ_GetResourceProfile`, `RZ_GetResourceTier`, `RZ_GetPhysicalMemoryMB`, `RZ_GetDisplayBPP`, `RZ_IsRemoteSession`, `RZ_IsLowRAMMode`, DirectDraw/DirectSound/OpenGL probes).
- `nsBlender.cpp` + isolated `nsBlender_scalar.c` / `nsBlender_mmx.c` / `nsBlender_sse2.c`: Alpha blending kernels (per-file `-mmmx` / `-msse2` flags only; never enable SIMD globally).
- `windows/nsImageWin.cpp` (~2.2K LOC): Win32 DIB/DDB image drawing, scratch-DIB compositing, gated `nsImageWin_mmx.c` kernel (`RZ_DrawComposited24_MMX`).
- `windows/nsNativeThemeWin.cpp`, `windows/nsScreenManagerWin.cpp`: Dynamic `uxtheme.dll` and multi-monitor `user32.dll` probes.
- `gfx/tests/`: Standalone scalar-vs-MMX/SSE2 parity and microbenchmark harnesses (`test_mmx_scalar_parity.cpp`, `README.txt`).

## Coupled Files (Must Update Together)
- **New `.c` / `.cpp` file:** Add to `gfx/src/Makefile.in` (or `gfx/src/windows/Makefile.in`) with per-file `CFLAGS += -mmmx` / `-msse2` rules for ISA-specific kernels only.
- **New SIMD kernel:** Must pair with a strict-C89 scalar reference, runtime CPU/OS gate, `emms` (for MMX), and parity test in `gfx/tests/`.

## Fast Incremental Build & Verification Commands
```bash
# Incremental compile (Linux)
make -C obj-linux-release/gfx/src && make -C obj-linux-release/layout/build

# Standalone MMX scalar-parity harness
g++ -O2 -I gfx/tests/standalone_inc gfx/tests/test_mmx_scalar_parity.cpp -o /tmp/test_mmx && /tmp/test_mmx

# Win32 zero-SSE and Win95 import audits (after Win32 build)
python3 scripts/check_no_sse.py obj-win32-pentium2/dist/bin
python3 scripts/check_win95_imports.py obj-win32-pentium2/dist/bin
```
