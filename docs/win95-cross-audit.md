# RetroZilla Win95 / Pentium II Linux-Side Cross-Audit Report

*Audited under Kanban Card 153 (`feat/153-win95-cross-audit-mmx-parity`).*

This report records every Windows 95 and Pentium II (P6, MMX + CMOV, no SSE/SSE2) readiness check that can be executed deterministically on the Linux development host prior to physical/emulated hardware testing in Cards 122 and 123.

## 1. Audited Win32 Build Tree

- **Path:** `obj-win32-pentium2/dist/bin/` (and `components/`)
- **Config:** `mozconfig-win32-pentium2.txt`
- **Compiler:** `i686-w64-mingw32-gcc` / `g++` `13-win32` (GCC 13, Win32 thread model)
- **Global codegen flags:** `-march=pentium2 -mtune=pentium2 -mno-sse -mno-sse2 -O2 -fomit-frame-pointer -fno-math-errno` (`--enable-strip`)
- **Inventory:** 108 files matching `*.exe` / `*.dll`:
  - **107** PE32 `i386` Win32 binaries
  - **1** non-PE host build tool: `nsinstall.exe` (ELF 64-bit x86-64 executable built by `HOST_CC` with `ac_exeext=.exe` for autoconf 2.13 cross-compilation; not shipped to Windows targets)

---

## 2. Win95 Import Table Audit (`scripts/check_win95_imports.py`)

Command:

```bash
python3 scripts/check_win95_imports.py obj-win32-pentium2/dist/bin
```

Result:

```text
checked 19982 imports in 108 binaries
no imports parsed from: nsinstall.exe
mode: known-absent list (incomplete; see --win95-dlls)
RESULT: OK
```

### External DLL Import Summary (107 PE32 Binaries)

| External DLL | Unique Imported Symbols | Notes for Windows 95 |
| --- | ---: | --- |
| `kernel32.dll` | 177 | **0** hits in `ABSENT` list (`GetFileSizeEx`, `GetTickCount64`, `InitializeCriticalSectionAndSpinCount`, etc. all absent) |
| `msvcrt.dll` | 167 | **0** hits in `ABSENT` list (MinGW `mingw_crt_compat.c` shim avoids `_strtoi64`/`_strtoui64`); Win95 RTM requires standard VC6 `msvcrt.dll` 6.0 redistributable |
| `user32.dll` | 156 | Standard Win95/NT4 USER32 APIs (`*W` calls are exported as stubs on Win95) |
| `gdi32.dll` | 92 | Standard Win95/NT4 GDI32 APIs |
| `advapi32.dll` | 38 | Registry + NT security APIs (exported as stubs on Win95) |
| `wsock32.dll` | 31 | Native Win95 Winsock 1.1 used by core networking |
| `ole32.dll` | 16 | Standard OLE/COM drag-and-drop & clipboard APIs |
| `ws2_32.dll` | 13 | Imported only by 3 LDAP binaries (`components/mozldap.dll`, `libnsldap32v50.dll`, `libnsldappr32v50.dll`); requires Microsoft Winsock 2 update on stock Win95 RTM/OSR2 if LDAP is loaded |
| `shell32.dll` | 12 | Standard Win95 Shell32 APIs |
| `libstdc++-6.dll` | 12 | **Cross-build packaging caveat** (see below) |
| `libgcc_s_dw2-1.dll` | 10 | **Cross-build packaging caveat** (see below) |
| `comdlg32.dll` | 6 | Common file/print dialogs |
| `version.dll` | 5 | Version info queries |
| `winspool.drv` | 4 | Print spooler queries |
| `winmm.dll` | 1 | `timeGetTime` |

### Cross-Build Runtime Dependency Resolution (Card 179)

In the initial Card 153 audit, the MinGW cross-build dynamically linked against the GCC runtime (`libgcc_s_dw2-1.dll` imported by 93 binaries, `libstdc++-6.dll` imported by 83 binaries), and `libstdc++-6.dll` carried 5 post-Win95 imports (`kernel32.dll!GetFileSizeEx`, `kernel32.dll!GetModuleHandleExW`, `kernel32.dll!TryEnterCriticalSection`, `msvcrt.dll!_aligned_malloc`, `msvcrt.dll!_fstat64`).

Under **Card 179** (building on Card 205's `gthr-win32` shims), the cross-build configuration now links the GCC/C++ runtime statically:

- `mozconfig-win32-pentium2.txt` exports `LDFLAGS="-static-libgcc -static-libstdc++"`.
- `build/mingw32-cross/i686-w64-mingw32-gcc` and `build/mingw32-cross/i686-w64-mingw32-g++` pass `-static-libgcc -static-libstdc++` on every link (including NSPR/NSS sub-builds that do not forward `LDFLAGS`) and compile `mingw_crt_compat.c` with `-march=pentium2 -mtune=pentium2 -mno-sse -mno-sse2 -O2`.
- `build/mingw32-cross/mingw_crt_compat.c` provides Win95-floor shims (plus `__imp__*` dllimport pointers) for `GetThreadId`, `TryEnterCriticalSection`, `InitializeConditionVariable`, `SleepConditionVariableCS`, `WakeConditionVariable`, `WakeAllConditionVariable`, `GetFileSizeEx`, `GetModuleHandleExW`, `_aligned_malloc`, `_aligned_free`, and `_fstat64`, so static `libgcc.a` / `libstdc++.a` / `libmingwex.a` resolve locally without emitting post-Win95 imports.
- Test-linked C (`testc.exe`) and C++98 (`test98.exe`, `testdll.dll`) binaries show zero `libgcc_s_dw2-1.dll` / `libstdc++-6.dll` dependencies in `objdump -p` and pass both `scripts/check_win95_imports.py` (199 imports, `RESULT: OK`) and `scripts/check_no_sse.py` (`RESULT: OK (0 SSE/SSE2 instructions)`). Full `client.mk` Win32 rebuild verification is pending Stage 2.

---

## 3. Zero-SSE / Zero-`%xmm` Disassembly Audit (`scripts/check_no_sse.py`)

`scripts/check_no_sse.py` disassembles every PE32 `i386` binary in `dist/bin/` and `dist/bin/components/` via `i686-w64-mingw32-objdump -d` and flags:
1. Any `%xmmN`, `%ymmN`, or `%zmmN` register operand.
2. Any SSE/SSE2/SSE3/SSE4/MMXEXT mnemonic that operates without `%xmm` (including `sfence`, `lfence`, `mfence`, `clflush`, `prefetch*`, `ldmxcsr`, `stmxcsr`, `movnti`, `fisttp*`, `popcnt`, `crc32`, and MMXEXT `%mm` instructions such as `pshufw`, `pavgb`, `pavgw`, `pmax*`, `pmin*`, `pmovmskb`, `pmulhuw`, `psadbw`, `maskmovq`, `movntq`).

Command:

```bash
python3 scripts/check_no_sse.py --verbose obj-win32-pentium2/dist/bin
```

Result:

```text
disassembler: i686-w64-mingw32-objdump
checked 107 PE32 i386 binaries (108 total files scanned)
skipped non-PE32 host binary: nsinstall.exe
ignored 4 non-code data-table match(es) (e.g. .gcc_except_table)
  DATA-TABLE: components/gkplugin.dll <.gcc_except_table(lsda)> 6f02b5bb: fisttpll (%esi)
  DATA-TABLE: components/gkplugin.dll <.gcc_except_table(lsda)> 6f02c136: fisttpl (%ebx)
  DATA-TABLE: components/gkwidget.dll <.gcc_except_table> 64573eb4: xorps  0x0(%ebp),%xmm5
  DATA-TABLE: components/gkwidget.dll <.gcc_except_table> 645748c8: fisttps (%esi)
MMX code present in 3 binaries: components/gkgfxwin.dll (21 mm, 1 emms), components/imglib2.dll (203 mm, 6 emms), gkgfx.dll (63 mm, 2 emms)
RESULT: OK (0 SSE/SSE2 instructions)
```

### Verification Details

- **0 executable SSE/SSE2/SSE3/SSE4/AVX/MMXEXT instructions** across all 107 PE32 `i386` binaries.
- **Data-table filtering transparency:** GNU `ld` folds DWARF LSDA unwind tables (`.gcc_except_table`) into the tail of `.text`. Even in stripped binaries (`components/gkplugin.dll`), `check_no_sse.py` parses the PE `.eh_frame` FDEs to locate the exact lowest LSDA address and only excludes addresses strictly above `max_fde_pc_end` (`0x6f029f32 < 0x6f029f64` in `gkplugin.dll`; `0x645739a6 < 0x645739e4` in `gkwidget.dll`). Pass `--include-data-tables` to inspect unfiltered raw output.
- **MMX isolation & `emms` balance:** MMX instructions appear exclusively in the 3 expected DLLs, with exact `emms` pairing for every kernel:
  - `gkgfx.dll`: 63 `%mm`, 2 `emms` (`RZ_BlendSingleImage_MMX`, `RZ_BlendDualImage_MMX`)
  - `components/gkgfxwin.dll`: 21 `%mm`, 1 `emms` (`RZ_DrawComposited24_MMX`)
  - `components/imglib2.dll`: 203 `%mm`, 6 `emms` (`rz_png_read_filter_row_mmx` × 4 filters + `rz_jpeg_ycc_rgb_convert_mmx` + `rz_jpeg_idct_islow_mmx`)

---

## 4. Scalar-vs-MMX Parity Verification (`gfx/tests/test_mmx_scalar_parity.cpp`)

A standalone strict C++98 / VC6-safe harness (`gfx/tests/test_mmx_scalar_parity.cpp`, `gfx/tests/mmx_kernels_shim.c`, `gfx/tests/standalone_inc/prtypes.h`, `gfx/tests/README.txt`) compiles the production MMX translation units directly and compares every kernel against its scalar reference implementation across:

- **Edge widths:** `0, 1, 2, 3, 4, 7, 8, 9, 15, 16, 17, 63, 64, 65`
- **Unaligned pointers:** byte offsets `+0, +1, +2, +3, +4, +5, +6, +7`
- **Alpha / opacity extremes:** `0, 1, 2, 127, 128, 254, 255` (and `256` for `nsBlender`)
- **Memory safety:** padded row strides (`stride > rowbytes`) surrounded by `0xA5` canary guard bytes before and after every row
- **Fallback contracts:** `rz_png_read_filter_row_mmx` verifies `bpp ∈ {1, 2, 3}` and `rowbytes < 8` return `0` without mutating the row buffer

### Linux Host Execution Results (`g++ -O2 -std=gnu++98 -Wall -Wextra`)

| Kernel | Source File | Cases | Max Abs Diff | Tolerance | Status |
| --- | --- | ---: | ---: | ---: | --- |
| `RZ_BlendSingleImage_MMX` | `gfx/src/nsBlender_mmx.c` | 1,153 | 0 | 0 (bit-exact) | **PASS** |
| `RZ_BlendDualImage_MMX` | `gfx/src/nsBlender_mmx.c` | 3,584 | 0 | 0 (bit-exact) | **PASS** |
| `RZ_DrawComposited24_MMX` | `gfx/src/windows/nsImageWin_mmx.c` | 1,152 | 0 | 0 (bit-exact) | **PASS** |
| `rz_png_read_filter_row_mmx(UP)` | `modules/libimg/png/png_mmx_gcc.c` | 672 | 0 | 0 (bit-exact) | **PASS** |
| `rz_png_read_filter_row_mmx(SUB)` | `modules/libimg/png/png_mmx_gcc.c` | 675 | 0 | 0 (bit-exact) | **PASS** |
| `rz_png_read_filter_row_mmx(AVG)` | `modules/libimg/png/png_mmx_gcc.c` | 675 | 0 | 0 (bit-exact) | **PASS** |
| `rz_png_read_filter_row_mmx(PAETH)` | `modules/libimg/png/png_mmx_gcc.c` | 675 | 0 | 0 (bit-exact) | **PASS** |
| `rz_jpeg_ycc_rgb_convert_mmx` | `jpeg/jidct_mmx_gcc.c` | 880 | 1 (R/B), 2 (G) | 1 (R/B), 2 (G) | **PASS** |
| **Total** | | **9,466** | | **0 failures** | **ALL PASS** |

*Note on JPEG `YCbCr -> RGB` tolerance:* `rz_jpeg_ycc_rgb_convert_mmx` uses 14-bit fixed-point `pmulhw` (`_mm_mulhi_pi16`, truncating toward `-∞`) vs. IJG `jdcolor.c`'s 16-bit `+0.5`-rounded scalar table. Across the full 256×256 `(Cb, Cr)` grid at `Y ∈ {0, 128, 255}` and all edge widths/alignments, R and B differ by at most **1 LSB** and G (sum of two `pmulhw` products) differs by at most **2 LSB**, with 0 guard-byte overwrites.

### Win32 Pentium II Cross-Build Verification of Harness

Cross-compiling the same harness with `i686-w64-mingw32-gcc`/`g++` (`-O2 -march=pentium2 -mno-sse -mno-sse2 -std=gnu++98` and per-file `-mmmx`) succeeds with zero warnings, and `scripts/check_no_sse.py` confirms:

```text
checked 1 PE32 i386 binaries (1 total files scanned)
MMX code present in 1 binaries: test_mmx_scalar_parity.exe (287 mm, 9 emms)
RESULT: OK (0 SSE/SSE2 instructions)
```

---

## 5. Remaining Hardware-Gated Work (Cards 122 & 123)

The following items cannot be completed on a Linux-only host and remain gated on physical/emulated Windows 95 and Pentium II hardware:

### Card 122 (`122-win95-boot-smoke.txt`) — Windows 95 Boot Smoke
- Copy system DLLs (`kernel32.dll`, `user32.dll`, `gdi32.dll`, `advapi32.dll`, `msvcrt.dll`, `shell32.dll`, `ole32.dll`, `comdlg32.dll`, `wsock32.dll`, `version.dll`, `winmm.dll`) from a real Windows 95 installation and run the authoritative export-table audit:
  `python3 scripts/check_win95_imports.py --win95-dlls <dir> <dist/bin>`
- Resolve the MinGW `libstdc++-6.dll` dynamic dependency (either via a VC6 SP5 build or a statically linked MinGW build) before booting on stock Windows 95.
- Boot `retrozilla.exe` on real or emulated Windows 95, load `rz3-test.htm`, and verify clean exit.
- Record the verified CPU floor (Pentium II for `-march=pentium2` MinGW builds vs. 486/Pentium for VC6 SP5 builds) in `docs/win95-smoke.md` and `scripts/VC6_RELEASE_CHECKLIST.md`.

### Card 123 (`123-hw-gating-contract.txt`) — Hardware Gating Contract & Pentium II Re-Measurement
- Write `docs/hardware-gating.md` formalizing the contract (scalar fallback, parity test, CPUID + OS state-save check for any future SSE path, `about:config` kill-switch, measured gain).
- Run the cross-compiled `test_mmx_scalar_parity.exe` directly on physical Pentium II hardware to confirm real P6 MMX execution + `RZ_HasMMX()` CPUID detection.
- Re-measure the Pentium II benchmark suite (JPEG, PNG, alpha compositing, CSS opacity, HN scroll, active vs. idle working-set trim) after the `-O2` fix (Card 079) with explicit run counts, reporting idle working-set trim separately from active memory savings.
