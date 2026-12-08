# Per-Platform CPU Optimization & Dispatch Architecture

RetroZilla targets a 30+ year hardware span, from Windows 95 on 486/Pentium/Pentium II CPUs (no SSE, 32-byte cache lines, distinct P6/P5/K6/C3 pipeline quirks) through modern Windows 10/11 and Linux x86_64/ARM systems.

To keep **one universal binary** safe on the lowest CPU/OS floor while accelerating cleanly on newer or variant microarchitectures, RetroZilla uses **Three-Axis Capability Dispatch**.

---

## The Three Axes

### 1. Shared Zero-Dependency Probe (`config/rz_cpu_caps.h`)
Exported at build tier 0 into `dist/include/rz_cpu_caps.h` so `jpeg/`, `modules/libimg/png/`, `gfx/`, and standalone tests all share one CPUID and quirk implementation (zero duplicated inline assembly):

- **ISA Mask (`RZ_CPU_ISA_*`):** Legal instructions on both CPU and host OS (`CMOV`, `MMX`, `MMXEXT`, `3DNOW`, `SSE`, `SSE2`, `SSE3`, `SSSE3`, `SSE4_1`, `AVX`, `AVX2`, `NEON`).
  - On Win32, `nsCPUDetect.cpp` gates `SSE`/`SSE2` through dynamic `GetProcAddress("IsProcessorFeaturePresent")` so Windows 95 and unpatched NT4 never execute XMM instructions even on a Pentium III.
  - On x86/x86_64, `AVX`/`AVX2` require `OSXSAVE` and verified `XCR0` XMM+YMM state via `xgetbv`.
- **Microarchitecture Quirk Mask (`RZ_CPU_QUIRK_*`):** Behavioral traits derived from `(vendor, family, model, stepping)` and cache geometry:
  - `RZ_CPU_QUIRK_SLOW_MMX_GPR`: P6/Pentium II/Pentium III `movd` transfer stall (e.g., disables MMX IDCT while keeping pure-MMX PNG Paeth and JPEG YCbCr).
  - `RZ_CPU_QUIRK_IN_ORDER`: 486, Pentium P5/MMX, VIA C3, early Atom.
  - `RZ_CPU_QUIRK_SLOW_UNALIGNED`: Pre-Nehalem / K6 / K7 / P5 / P6.
  - `RZ_CPU_QUIRK_NO_HW_PREFETCH`: 486, P5, Pentium II, Pentium III Katmai/Coppermine, AMD K6.
  - `RZ_CPU_QUIRK_SPLIT_128`: Pentium 4, K8, Core 1 Yonah split 128-bit pipelines.
  - `RZ_CPU_QUIRK_NO_CPUID`: Pre-CPUID 386/486.
- **User / Pref Controls (`about:config`):**
  - `gfx.cpu.tier`: `"auto"` (default), `"scalar"`, `"mmx"`, `"sse2"`, or `"avx2"`.
  - `gfx.mmx.enabled`: Legacy boolean kill-switch (`true` by default).

### 2. Per-Translation-Unit Kernels & Cascading Function-Pointer Vtable
- Global flags remain pinned to the lowest CPU floor (e.g., `-march=pentium2 -mno-sse -mno-sse2` on Win32).
- Each ISA tier lives in its own isolated `.c` translation unit compiled with per-file flags in `Makefile.in`:
  - `gfx/src/nsBlender_scalar.c` (portable C89 reference, compiled everywhere including VC6 SP5)
  - `gfx/src/nsBlender_mmx.c` (`-mmmx` on GCC i386)
  - `gfx/src/nsBlender_sse2.c` (`-msse2` on GCC x86/x86_64)
- `gfx/src/nsRZKernelDispatch.cpp` populates `RZGfxKernelOps` once using cascading overrides (`scalar` -> `mmx` -> `sse2`), checking both `RZ_GetEffectiveISA()` and `RZ_GetCpuQuirks()`. Hot paths call `RZ_GetGfxKernelOps()->blend_single(...)` directly with zero per-call branching.

### 3. Mandatory Verification Contract
1. **Scalar parity:** Every non-scalar kernel must pass parity testing against its scalar reference across odd widths, unaligned pointers, and boundary inputs (`gfx/tests/test_cpu_dispatch.cpp`, `gfx/tests/test_mmx_scalar_parity.cpp`).
2. **Per-symbol binary ISA audit:** `scripts/check_no_sse.py` verifies that **zero** SSE/SSE2/AVX instructions ever leak into unguarded functions in Win32 Pentium II binaries. Symbols explicitly named as gated kernels (`RZ_*_SSE2`, `rz_*_sse2`, etc.) are audited separately and reported clearly (use `--strict-zero-sse` to reject even gated symbols).

---

## How to Add a New Per-Platform Kernel (5 Steps)

1. **Add the scalar reference** in a `*_scalar.c` file (strict C89) and register its function pointer in `RZGfxKernelOps` (`gfx/src/nsRZKernelDispatch.h`).
2. **Add the isolated ISA kernel** in `*_mmx.c`, `*_sse2.c`, `*_neon.c`, etc., naming exported symbols with the tier suffix (`RZ_MyOp_SSE2`) and adding a per-file `CFLAGS += -m<isa>` rule in `Makefile.in`.
3. **Wire dispatch policy** in `RZ_InitGfxKernelOpsForProfile()` (`gfx/src/nsRZKernelDispatch.cpp`), gating on both `RZ_CPU_ISA_*` and any relevant `RZ_CPU_QUIRK_*` flags.
4. **Add parity + microbenchmark coverage** in `gfx/tests/test_cpu_dispatch.cpp` (run with `--bench` on real target hardware before enabling for a microarchitecture).
5. **Run the audits:** `scripts/check_vc6_compat.py`, `test_cpu_dispatch`, and (for Win32 builds) `scripts/check_no_sse.py` + `scripts/check_win95_imports.py`.
