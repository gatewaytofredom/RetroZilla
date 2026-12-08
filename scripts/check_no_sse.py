#!/usr/bin/env python3
"""Verify Win32 Pentium II binaries contain zero SSE/SSE2/AVX instructions
(kanban card 153).

Stock Windows 95 and Pentium II CPUs lack SSE/SSE2 (and stock Win95 does not
save/restore XMM state), so any accidental %xmm register use or SSE/MMXEXT
instruction triggers #UD (invalid opcode) crashes on target hardware.

Usage:
  python3 scripts/check_no_sse.py [BIN_DIR_OR_FILE ...]
  python3 scripts/check_no_sse.py --verbose obj-win32-pentium2/dist/bin

Exit code: 0 clean, 1 SSE/SSE2 instructions found, 2 nothing could be checked.
Python 3 standard library only.
"""

from __future__ import annotations

import argparse
from concurrent.futures import ThreadPoolExecutor
import glob
import os
import re
import shutil
import struct
import subprocess
import sys

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DEFAULT_BIN = os.path.join(REPO, "obj-win32-pentium2", "dist", "bin")

SYM_RE = re.compile(r"^[0-9a-fA-F]+\s+<([^>]+)>:")
XMM_RE = re.compile(r"%[xyz]mm\d+\b")
MMX_RE = re.compile(r"%mm[0-7]\b")
ANGLE_RE = re.compile(r"<[^>]*>")

# SSE/SSE2/SSE3/SSE4/MMXEXT mnemonics that can appear WITHOUT an %xmm operand
# (e.g. operating on %mm0..%mm7 or memory/GPRs). All of these fault with #UD
# on a Pentium II (P6 with MMX + CMOV, no SSE/MMXEXT).
SSE_NO_XMM_MNEMONICS = frozenset((
    # SSE fences & cache / MXCSR control
    "sfence", "lfence", "mfence", "clflush",
    "prefetcht0", "prefetcht1", "prefetcht2", "prefetchnta",
    "ldmxcsr", "stmxcsr",
    # SSE / MMXEXT integer instructions operating on %mm registers
    "maskmovq", "movntq", "pavgb", "pavgw", "pextrw", "pinsrw",
    "pmaxsw", "pmaxub", "pminsw", "pminub", "pmovmskb", "pmulhuw",
    "psadbw", "pshufw",
    # SSE2 GPR-only non-temporal store
    "movnti",
    # SSE3 x87 / monitor instructions
    "fisttp", "fisttps", "fisttpl", "fisttpll", "monitor", "mwait",
    # SSE4.2 / ABM instructions
    "popcnt", "popcntl", "popcntw", "lzcnt", "crc32", "crc32b", "crc32w", "crc32l",
))

# MinGW/GNU ld folds DWARF LSDA unwind data (.gcc_except_table) into the end
# of the .text section. objdump -d disassembles those data bytes as if they
# were instructions, which can coincidentally match SSE opcodes.
DATA_TABLE_PREFIXES = (
    ".gcc_except_table",
    ".rdata",
    ".rodata",
)

# Runtime-gated per-ISA kernel symbols compiled in isolated translation units
# (e.g. RZ_BlendSingleImage_SSE2 in nsBlender_sse2.c). Only reachable behind
# RZ_CPU_ISA_* + OS XMM/YMM gates in RZGfxKernelOps.
GATED_KERNEL_SYM_RE = re.compile(
    r"^_?(?:RZ|rz)_[A-Za-z0-9_]+_(?:SSE|SSE2|SSE3|SSSE3|SSE4_?1|AVX|AVX2|sse|sse2|sse3|ssse3|sse4_?1|avx|avx2)(?:@\d+)?(?:\.[A-Za-z0-9_.]+)?$"
)


def is_gated_kernel_symbol(sym):
    return bool(GATED_KERNEL_SYM_RE.match(sym))


def find_objdump():
    tool = shutil.which("i686-w64-mingw32-objdump") or shutil.which("objdump")
    if not tool:
        raise RuntimeError("neither i686-w64-mingw32-objdump nor objdump found")
    return tool


def is_pe32_i386(path):
    """Return True if path is a 32-bit x86 PE binary (IMAGE_FILE_MACHINE_I386)."""
    try:
        with open(path, "rb") as f:
            hdr = f.read(64)
            if len(hdr) < 64 or hdr[:2] != b"MZ":
                return False
            pe_off = int.from_bytes(hdr[60:64], "little")
            f.seek(pe_off)
            sig = f.read(6)
            return sig[:4] == b"PE\x00\x00" and sig[4:6] == b"\x4c\x01"
    except OSError:
        return False


def collect_binaries(paths, recursive=False):
    """Return list of (display_label, abs_path) for .exe/.dll inputs."""
    found = []
    for target in paths:
        if os.path.isfile(target):
            found.append((os.path.basename(target), os.path.abspath(target)))
            continue
        if not os.path.isdir(target):
            continue
        if recursive:
            for root, _dirs, filenames in os.walk(target):
                for fn in filenames:
                    if fn.lower().endswith((".exe", ".dll")):
                        full = os.path.join(root, fn)
                        found.append((os.path.relpath(full, target), full))
        else:
            for sub in ("", "components"):
                for ext in ("*.exe", "*.dll"):
                    for full in glob.glob(os.path.join(target, sub, ext)):
                        if os.path.isfile(full):
                            found.append((os.path.relpath(full, target), full))
    found.sort(key=lambda item: item[0])
    return found


def is_data_symbol(sym):
    return sym.startswith(DATA_TABLE_PREFIXES)


def _parse_pe_exports(data, opt_off, opt_sz, img_base, sec_list):
    """Return {func_vma: export_name} for named PE32 exports."""
    if opt_sz < 104:
        return {}
    num_rva = struct.unpack_from("<I", data, opt_off + 92)[0]
    if num_rva < 1:
        return {}
    exp_rva, exp_sz = struct.unpack_from("<II", data, opt_off + 96)
    if exp_rva == 0 or exp_sz == 0:
        return {}

    def rva_to_off(rva):
        for _name, vaddr, vsize, rsize, roff in sec_list:
            span = vsize if vsize > rsize else rsize
            if vaddr <= rva < vaddr + span and (rva - vaddr) < rsize:
                return roff + (rva - vaddr)
        return None

    exp_off = rva_to_off(exp_rva)
    if exp_off is None or exp_off + 40 > len(data):
        return {}
    num_funcs, num_names, aof_rva, aon_rva, aoo_rva = struct.unpack_from("<IIIII", data, exp_off + 20)
    aof_off = rva_to_off(aof_rva)
    aon_off = rva_to_off(aon_rva)
    aoo_off = rva_to_off(aoo_rva)
    if aof_off is None or aon_off is None or aoo_off is None:
        return {}

    exports = {}
    for i in range(num_names):
        if aon_off + 4 * i + 4 > len(data) or aoo_off + 2 * i + 2 > len(data):
            break
        nrva = struct.unpack_from("<I", data, aon_off + 4 * i)[0]
        ord_idx = struct.unpack_from("<H", data, aoo_off + 2 * i)[0]
        if ord_idx >= num_funcs or aof_off + 4 * ord_idx + 4 > len(data):
            continue
        frva = struct.unpack_from("<I", data, aof_off + 4 * ord_idx)[0]
        if exp_rva <= frva < exp_rva + exp_sz:
            continue  # forwarded export
        noff = rva_to_off(nrva)
        if noff is None:
            continue
        try:
            end = data.index(0, noff)
        except ValueError:
            continue
        ename = data[noff:end].decode("ascii", "replace")
        exports[img_base + frva] = ename
    return exports


def _looks_like_eh_frame(data, roff, rsize, vsize):
    eh_len = min(vsize, rsize)
    if eh_len < 12 or roff == 0 or roff + eh_len > len(data):
        return False
    length, cie_id = struct.unpack_from("<II", data, roff)
    ver = data[roff + 8]
    return 8 <= length <= eh_len - 4 and cie_id == 0 and ver in (1, 3, 4)


def analyze_pe_metadata(path):
    """Return (lsda_start, gated_ranges) for a MinGW PE32 binary.

    lsda_start is the lowest .gcc_except_table VMA folded into .text above all
    .eh_frame FDEs, or None. gated_ranges is a list of (start_vma, end_vma, name)
    for exported runtime-gated kernel symbols (so stripped DLLs still resolve).
    """
    try:
        with open(path, "rb") as f:
            data = f.read()
    except OSError:
        return None, []
    if len(data) < 64 or data[:2] != b"MZ":
        return None, []
    pe_off = struct.unpack_from("<I", data, 60)[0]
    if pe_off + 24 > len(data) or data[pe_off:pe_off + 4] != b"PE\x00\x00":
        return None, []
    num_sec = struct.unpack_from("<H", data, pe_off + 6)[0]
    sym_off, num_syms = struct.unpack_from("<II", data, pe_off + 12)
    strtab_off = (sym_off + num_syms * 18) if sym_off else 0
    opt_sz = struct.unpack_from("<H", data, pe_off + 20)[0]
    opt_off = pe_off + 24
    if opt_off + opt_sz > len(data) or opt_sz < 32:
        return None, []
    img_base = struct.unpack_from("<I", data, opt_off + 28)[0]
    sec_off = opt_off + opt_sz

    secs = {}
    sec_list = []
    eh_sec = None
    for i in range(num_sec):
        o = sec_off + i * 40
        if o + 40 > len(data):
            break
        raw_name = data[o:o + 8].rstrip(b"\x00").decode("ascii", "replace")
        if raw_name.startswith("/") and strtab_off:
            try:
                idx = int(raw_name[1:])
                end = data.index(0, strtab_off + idx)
                name = data[strtab_off + idx:end].decode("ascii", "replace")
            except (ValueError, IndexError):
                name = raw_name
        else:
            name = raw_name
        vsize, vaddr, rsize, roff = struct.unpack_from("<IIII", data, o + 8)
        info = (img_base + vaddr, vsize, roff, rsize)
        secs[name] = info
        sec_list.append((name, vaddr, vsize, rsize, roff))
        if name == ".eh_frame":
            eh_sec = info
        elif eh_sec is None and raw_name.startswith("/") and _looks_like_eh_frame(data, roff, rsize, vsize):
            eh_sec = info

    exports = _parse_pe_exports(data, opt_off, opt_sz, img_base, sec_list)
    gated_exports = {vma: ename for vma, ename in exports.items() if is_gated_kernel_symbol(ename)}

    if ".text" not in secs or eh_sec is None:
        return None, []
    text_vma, text_sz, _, _ = secs[".text"]
    eh_vma, eh_sz, eh_off, eh_rsz = eh_sec
    eh_len = min(eh_sz, eh_rsz)
    if eh_off + eh_len > len(data):
        return None, []
    eh = data[eh_off:eh_off + eh_len]

    cies = {}
    pos = 0
    max_pc_end = 0
    min_lsda = None
    gated_ranges = []
    while pos + 4 <= len(eh):
        length = struct.unpack_from("<I", eh, pos)[0]
        if length == 0:
            break
        rec_start = pos + 4
        rec_end = rec_start + length
        if rec_end > len(eh):
            break
        cie_id = struct.unpack_from("<I", eh, rec_start)[0]
        if cie_id == 0:
            p = rec_start + 4
            if p >= rec_end:
                break
            ver = eh[p]
            p += 1
            try:
                aug_end = eh.index(0, p, rec_end)
            except ValueError:
                pos = rec_end
                continue
            aug = eh[p:aug_end].decode("ascii", "replace")
            p = aug_end + 1
            for _ in range(2):
                while p < rec_end and (eh[p] & 0x80):
                    p += 1
                p += 1
            if ver == 1:
                p += 1
            else:
                while p < rec_end and (eh[p] & 0x80):
                    p += 1
                p += 1
            lsda_enc = None
            fde_enc = 0
            if aug.startswith("z") and p < rec_end:
                while p < rec_end and (eh[p] & 0x80):
                    p += 1
                p += 1
                for ch in aug[1:]:
                    if p >= rec_end:
                        break
                    if ch == "P":
                        penc = eh[p]
                        p += 1
                        fmt = penc & 0x0F
                        p += 4 if fmt in (0, 3, 0x0B) else (8 if fmt in (4, 0x0C) else 2)
                    elif ch == "L":
                        lsda_enc = eh[p]
                        p += 1
                    elif ch == "R":
                        fde_enc = eh[p]
                        p += 1
            cies[pos] = (fde_enc, lsda_enc)
        else:
            cie_pos = rec_start - cie_id
            if cie_pos in cies:
                fde_enc, lsda_enc = cies[cie_pos]
                p = rec_start + 4
                if (fde_enc & 0x0F) in (0, 3, 0x0B) and p + 8 <= rec_end:
                    raw_pc, pc_range = struct.unpack_from("<iI", eh, p)
                    pc_begin = (eh_vma + p + raw_pc) if (fde_enc & 0x70) == 0x10 else (raw_pc & 0xFFFFFFFF)
                    if text_vma <= pc_begin < text_vma + text_sz:
                        if pc_begin + pc_range > max_pc_end:
                            max_pc_end = pc_begin + pc_range
                        if pc_begin in gated_exports:
                            gated_ranges.append((pc_begin, pc_begin + pc_range, gated_exports[pc_begin]))
                    p += 8
                    if lsda_enc is not None and p < rec_end:
                        aug_len = 0
                        shift = 0
                        while p < rec_end:
                            b = eh[p]
                            p += 1
                            aug_len |= (b & 0x7F) << shift
                            if not (b & 0x80):
                                break
                            shift += 7
                        if aug_len >= 4 and (lsda_enc & 0x0F) in (0, 3, 0x0B) and p + 4 <= rec_end:
                            raw_lsda = struct.unpack_from("<i", eh, p)[0]
                            lsda = (eh_vma + p + raw_lsda) if (lsda_enc & 0x70) == 0x10 else (raw_lsda & 0xFFFFFFFF)
                            if text_vma <= lsda < text_vma + text_sz:
                                if min_lsda is None or lsda < min_lsda:
                                    min_lsda = lsda
        pos = rec_end

    lsda_start = min_lsda if (min_lsda is not None and min_lsda > max_pc_end) else None
    return lsda_start, gated_ranges


def find_eh_lsda_start(path):
    lsda_start, _ = analyze_pe_metadata(path)
    return lsda_start


def scan_binary(tool, label, path, include_data_tables=False, strict_zero_sse=False):
    """Disassemble one PE32 binary and return a scan result dict."""
    if not is_pe32_i386(path):
        return {
            "label": label,
            "skipped": True,
            "error": None,
            "hits": [],
            "gated_hits": [],
            "data_ignored": [],
            "mmx_insns": 0,
            "emms_insns": 0,
        }

    lsda_start, gated_ranges = analyze_pe_metadata(path)
    if include_data_tables:
        lsda_start = None

    p = subprocess.run(
        [tool, "-d", path],
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
    )
    if p.returncode != 0:
        err = p.stderr.decode("utf-8", "replace").strip()
        return {
            "label": label,
            "skipped": False,
            "error": err or ("objdump exited %d" % p.returncode),
            "hits": [],
            "gated_hits": [],
            "data_ignored": [],
            "mmx_insns": 0,
            "emms_insns": 0,
        }

    hits = []
    gated_hits = []
    data_ignored = []
    mmx_insns = 0
    emms_insns = 0
    cur_sym = "<unknown>"

    for line in p.stdout.decode("utf-8", "replace").splitlines():
        m = SYM_RE.match(line)
        if m:
            cur_sym = m.group(1)
            continue

        parts = line.split("\t")
        if len(parts) < 3:
            continue

        insn = parts[2].split("#", 1)[0]
        insn_clean = ANGLE_RE.sub("", insn).strip()
        if not insn_clean:
            continue

        addr_str = parts[0].strip().rstrip(":")
        in_data = is_data_symbol(cur_sym)
        if not in_data and lsda_start is not None:
            try:
                if int(addr_str, 16) >= lsda_start:
                    in_data = True
            except ValueError:
                pass

        mnem = insn_clean.split(None, 1)[0]

        if not in_data:
            if MMX_RE.search(insn_clean):
                mmx_insns += 1
            if mnem == "emms":
                emms_insns += 1

        if XMM_RE.search(insn_clean) or mnem in SSE_NO_XMM_MNEMONICS:
            gated_sym = cur_sym if is_gated_kernel_symbol(cur_sym) else None
            if gated_sym is None and gated_ranges:
                try:
                    addr_val = int(addr_str, 16)
                    for g_start, g_end, g_name in gated_ranges:
                        if g_start <= addr_val < g_end:
                            gated_sym = g_name
                            break
                except ValueError:
                    pass
            sym_tag = cur_sym if not (in_data and not is_data_symbol(cur_sym)) else ".gcc_except_table(lsda)"
            if gated_sym is not None and sym_tag != ".gcc_except_table(lsda)":
                sym_tag = gated_sym
            rec = (sym_tag, addr_str, insn_clean)
            if in_data and not include_data_tables:
                data_ignored.append(rec)
            elif not strict_zero_sse and gated_sym is not None:
                gated_hits.append(rec)
            else:
                hits.append(rec)

    return {
        "label": label,
        "skipped": False,
        "error": None,
        "hits": hits,
        "gated_hits": gated_hits,
        "data_ignored": data_ignored,
        "mmx_insns": mmx_insns,
        "emms_insns": emms_insns,
    }


def audit(paths, recursive=False, include_data_tables=False, strict_zero_sse=False, jobs=None, verbose=False):
    """Return (exit_code, report_lines)."""
    try:
        tool = find_objdump()
    except RuntimeError as e:
        return 2, [str(e)]

    files = collect_binaries(paths, recursive=recursive)
    if not files:
        return 2, ["no .exe/.dll files under %s" % ", ".join(paths)]

    max_workers = jobs or min(8, (os.cpu_count() or 4))
    with ThreadPoolExecutor(max_workers=max_workers) as pool:
        results = list(pool.map(
            lambda item: scan_binary(tool, item[0], item[1], include_data_tables, strict_zero_sse),
            files,
        ))

    checked = 0
    skipped = []
    errors = []
    all_hits = []
    all_gated = []
    all_data_ignored = []
    mmx_summary = []

    for r in results:
        if r["skipped"]:
            skipped.append(r["label"])
            continue
        if r["error"]:
            errors.append((r["label"], r["error"]))
            continue
        checked += 1
        if r["hits"]:
            for sym, addr, insn in r["hits"]:
                all_hits.append((r["label"], sym, addr, insn))
        if r["gated_hits"]:
            syms = sorted(set(sym for sym, _addr, _insn in r["gated_hits"]))
            all_gated.append((r["label"], len(r["gated_hits"]), syms))
        if r["data_ignored"]:
            for sym, addr, insn in r["data_ignored"]:
                all_data_ignored.append((r["label"], sym, addr, insn))
        if r["mmx_insns"] or r["emms_insns"]:
            mmx_summary.append((r["label"], r["mmx_insns"], r["emms_insns"]))

    if checked == 0:
        return 2, ["no PE32 i386 binaries could be disassembled"]

    lines = [
        "disassembler: %s" % os.path.basename(tool),
        "checked %d PE32 i386 binaries (%d total files scanned)" % (checked, len(files)),
    ]
    if skipped:
        lines.append("skipped non-PE32 host binary: %s" % ", ".join(skipped))
    if errors:
        for label, err in errors:
            lines.append("ERROR: %s: %s" % (label, err))
    if all_data_ignored:
        lines.append(
            "ignored %d non-code data-table match(es) (e.g. .gcc_except_table)" %
            len(all_data_ignored)
        )
        if verbose:
            for label, sym, addr, insn in all_data_ignored:
                lines.append("  DATA-TABLE: %s <%s> %s: %s" % (label, sym, addr, insn))
    if all_gated:
        lines.append("gated SSE/AVX kernels in %d binaries: %s" % (
            len(all_gated),
            ", ".join("%s (%d insns in %s)" % (lbl, cnt, "/".join(syms)) for lbl, cnt, syms in all_gated),
        ))
    if mmx_summary:
        lines.append("MMX code present in %d binaries: %s" % (
            len(mmx_summary),
            ", ".join("%s (%d mm, %d emms)" % m for m in mmx_summary),
        ))
    for label, sym, addr, insn in all_hits:
        lines.append("FAIL: %s <%s> %s: %s" % (label, sym, addr, insn))

    if errors and not all_hits:
        return 2, lines
    return (1 if all_hits else 0), lines


def main():
    ap = argparse.ArgumentParser(
        description="Verify Win32 Pentium II binaries contain 0 unguarded SSE/SSE2/AVX instructions."
    )
    ap.add_argument(
        "paths",
        nargs="*",
        default=[DEFAULT_BIN],
        help="Win32 dist/bin directory or .exe/.dll files (default: obj-win32-pentium2/dist/bin)",
    )
    ap.add_argument(
        "--recursive",
        action="store_true",
        help="Scan directories recursively instead of top-level + components/",
    )
    ap.add_argument(
        "--include-data-tables",
        action="store_true",
        help="Do not filter out non-code .gcc_except_table/.rdata matches in .text",
    )
    ap.add_argument(
        "--strict-zero-sse",
        action="store_true",
        help="Fail even on runtime-gated *_SSE2/*_AVX2 kernel symbols",
    )
    ap.add_argument(
        "-j", "--jobs",
        type=int,
        default=None,
        help="Number of parallel objdump worker threads",
    )
    ap.add_argument(
        "-v", "--verbose",
        action="store_true",
        help="Print filtered data-table matches as well",
    )
    args = ap.parse_args()
    code, lines = audit(
        args.paths,
        recursive=args.recursive,
        include_data_tables=args.include_data_tables,
        strict_zero_sse=args.strict_zero_sse,
        jobs=args.jobs,
        verbose=args.verbose,
    )
    print("\n".join(lines))
    print("RESULT: %s" % {0: "OK (0 unguarded SSE/SSE2 instructions)", 1: "UNGUARDED SSE/SSE2 INSTRUCTIONS FOUND", 2: "NOT CHECKED"}[code])
    return code


if __name__ == "__main__":
    sys.exit(main())
