#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Zero-dependency anti-cheat IAT & dynamic-import audit gate for CursorLock.

Checks:
  1. PE static import table + delay-load import table contain ZERO banned APIs.
  2. Static DLL imports are strictly a subset of the 7 allowed Windows system DLLs.
  3. gdiplus.dll is delay-loaded ONLY (present in delay-load, absent from static).
  4. Expected clean APIs (SetWinEventHook, CreateToolhelp32Snapshot) are imported.
  5. Dynamic GetProcAddress / GetProc<...> string literals in src/ resolve ZERO banned APIs.

Usage:
  python tools/check_iat.py [CursorLock.exe] [--src src] [--no-src]
"""

import argparse
import pathlib
import re
import struct
import sys

BANNED_APIS = frozenset({
    "openprocess",
    "ntopenprocess",
    "zwopenprocess",
    "queryfullprocessimagenamea",
    "queryfullprocessimagenamew",
    "setwindowshookexa",
    "setwindowshookexw",
    "sendinput",
    "mouse_event",
    "keybd_event",
    "readprocessmemory",
    "writeprocessmemory",
    "virtualallocex",
    "createremotethread",
    "ntquerysysteminformation",
    "setcursorpos",
})

ALLOWED_STATIC_DLLS = frozenset({
    "user32.dll",
    "gdi32.dll",
    "comdlg32.dll",
    "ole32.dll",
    "shell32.dll",
    "advapi32.dll",
    "kernel32.dll",
})

ALLOWED_DELAY_DLLS = frozenset({
    "gdiplus.dll",
})

REQUIRED_CLEAN_APIS = {
    "user32.dll": ("SetWinEventHook",),
    "kernel32.dll": ("CreateToolhelp32Snapshot",),
}


def parse_pe_imports(exe_path: pathlib.Path):
    data = exe_path.read_bytes()
    if len(data) < 0x40 or data[:2] != b"MZ":
        raise ValueError(f"{exe_path} is not a valid PE file (missing MZ header)")

    pe_off = struct.unpack_from("<I", data, 0x3C)[0]
    if pe_off + 24 > len(data) or data[pe_off : pe_off + 4] != b"PE\0\0":
        raise ValueError(f"{exe_path} is not a valid PE file (missing PE signature)")

    _machine, num_sec, _ts, _sym_ptr, _sym_cnt, opt_size, _chars = struct.unpack_from(
        "<HHIIIHH", data, pe_off + 4
    )
    opt_off = pe_off + 24
    magic = struct.unpack_from("<H", data, opt_off)[0]
    if magic == 0x20B:
        is64 = True
        arch = "PE32+"
        image_base = struct.unpack_from("<Q", data, opt_off + 24)[0]
        dd_off = opt_off + 112
        num_rva = struct.unpack_from("<I", data, opt_off + 108)[0]
    elif magic == 0x10B:
        is64 = False
        arch = "PE32"
        image_base = struct.unpack_from("<I", data, opt_off + 28)[0]
        dd_off = opt_off + 96
        num_rva = struct.unpack_from("<I", data, opt_off + 92)[0]
    else:
        raise ValueError(f"Unsupported PE optional header magic: {magic:#x}")

    if num_rva < 14:
        raise ValueError(f"Unexpected PE data directory count: {num_rva}")

    imp_rva, _imp_size = struct.unpack_from("<II", data, dd_off + 1 * 8)
    dimp_rva, _dimp_size = struct.unpack_from("<II", data, dd_off + 13 * 8)

    sections = []
    sec_off = opt_off + opt_size
    for i in range(num_sec):
        _name, vs, va, raw_sz, raw_ptr = struct.unpack_from("<8sIIII", data, sec_off + i * 40)
        sections.append((va, max(vs, raw_sz), raw_ptr))

    def rva_to_off(rva: int):
        for va, sz, rp in sections:
            if va <= rva < va + sz:
                off = rp + (rva - va)
                return off if off < len(data) else None
        return None

    def read_cstr(off: int) -> str:
        end = data.index(b"\0", off)
        return data[off:end].decode("ascii", errors="replace")

    def read_thunks(rva: int, is_va: bool = False):
        funcs = []
        target_rva = (rva - image_base) if is_va else rva
        off = rva_to_off(target_rva)
        if off is None:
            return funcs
        step = 8 if is64 else 4
        fmt = "<Q" if is64 else "<I"
        ord_flag = (1 << 63) if is64 else (1 << 31)
        while off + step <= len(data):
            val = struct.unpack_from(fmt, data, off)[0]
            if val == 0:
                break
            if val & ord_flag:
                funcs.append(f"ORDINAL#{val & 0xFFFF}")
            else:
                name_rva = (val - image_base) if is_va else val
                no = rva_to_off(name_rva)
                if no is None or no + 2 >= len(data):
                    funcs.append(f"RVA:{name_rva:#x}")
                else:
                    funcs.append(read_cstr(no + 2))
            off += step
        return funcs

    static_imports = {}
    if imp_rva:
        off = rva_to_off(imp_rva)
        while off is not None and off + 20 <= len(data):
            oft, _ts, _fwd, name_rva, ft = struct.unpack_from("<IIIII", data, off)
            if oft == 0 and name_rva == 0 and ft == 0:
                break
            name_off = rva_to_off(name_rva)
            if name_off is None:
                raise ValueError(f"Invalid import DLL name RVA: {name_rva:#x}")
            dll = read_cstr(name_off)
            static_imports[dll] = read_thunks(oft if oft else ft)
            off += 20

    delay_imports = {}
    if dimp_rva:
        off = rva_to_off(dimp_rva)
        while off is not None and off + 32 <= len(data):
            attrs, name_rva, _hmod, _iat, int_rva, _biat, _uiat, _ts = struct.unpack_from(
                "<IIIIIIII", data, off
            )
            if name_rva == 0:
                break
            is_va = (attrs & 1) == 0
            dll_rva = (name_rva - image_base) if is_va else name_rva
            name_off = rva_to_off(dll_rva)
            if name_off is None:
                raise ValueError(f"Invalid delay-load DLL name RVA: {dll_rva:#x}")
            dll = read_cstr(name_off)
            delay_imports[dll] = read_thunks(int_rva, is_va=is_va)
            off += 32

    return arch, len(data), static_imports, delay_imports


_CPP_TOKEN_RE = re.compile(
    r'//[^\n]*'
    r'|/\*[\s\S]*?\*/'
    r'|"(?:\\.|[^"\\])*"'
    r"|'(?:\\.|[^'\\])*'",
)


def strip_cpp_comments(text: str) -> str:
    def _repl(match: re.Match) -> str:
        tok = match.group(0)
        if tok.startswith("//"):
            return ""
        if tok.startswith("/*"):
            return "\n" * tok.count("\n")
        return tok

    return _CPP_TOKEN_RE.sub(_repl, text)


def extract_balanced_call_args(text: str, open_paren_idx: int) -> str:
    depth = 0
    in_str = None
    escaped = False
    i = open_paren_idx
    while i < len(text):
        ch = text[i]
        if in_str:
            if escaped:
                escaped = False
            elif ch == "\\":
                escaped = True
            elif ch == in_str:
                in_str = None
        else:
            if ch in ('"', "'"):
                in_str = ch
            elif ch == "(":
                depth += 1
            elif ch == ")":
                depth -= 1
                if depth == 0:
                    return text[open_paren_idx + 1 : i]
        i += 1
    return text[open_paren_idx + 1 :]


_GETPROC_CALL_RE = re.compile(r"\bGetProcAddress\s*\(|\bGetProc\s*<")
_STRING_LIT_RE = re.compile(r'(?:L|u8|u|U)?"((?:\\.|[^"\\])*)"')


def audit_source_dynamic_imports(src_dir: pathlib.Path):
    call_sites = 0
    symbols = set()
    violations = []

    exts = {".h", ".hpp", ".c", ".cpp"}
    files = sorted(p for p in src_dir.rglob("*") if p.is_file() and p.suffix.lower() in exts)
    for path in files:
        raw = path.read_text(encoding="utf-8", errors="replace")
        cleaned = strip_cpp_comments(raw)
        for m in _GETPROC_CALL_RE.finditer(cleaned):
            start = m.start()
            # Locate the opening '(' of the call expression
            if cleaned[m.end() - 1] == "(":
                open_idx = m.end() - 1
            else:
                # Skip template argument list <...> to find '('
                angle = 1
                idx = m.end()
                while idx < len(cleaned) and angle > 0:
                    if cleaned[idx] == "<":
                        angle += 1
                    elif cleaned[idx] == ">":
                        angle -= 1
                    idx += 1
                while idx < len(cleaned) and cleaned[idx].isspace():
                    idx += 1
                if idx >= len(cleaned) or cleaned[idx] != "(":
                    continue
                open_idx = idx

            call_sites += 1
            args_str = extract_balanced_call_args(cleaned, open_idx)
            line_no = cleaned.count("\n", 0, start) + 1
            for sm in _STRING_LIT_RE.finditer(args_str):
                lit = sm.group(1)
                if lit.lower().endswith(".dll"):
                    continue
                symbols.add(lit)
                if lit.lower() in BANNED_APIS:
                    rel = path.relative_to(src_dir.parent) if src_dir.parent in path.parents else path
                    violations.append(f"{rel}:{line_no} dynamically resolves banned API '{lit}'")

    return call_sites, sorted(symbols), violations


def main(argv=None) -> int:
    parser = argparse.ArgumentParser(description="CursorLock anti-cheat IAT & dynamic-import gate")
    parser.add_argument("exe", nargs="?", default="CursorLock.exe", help="Path to PE executable (default: CursorLock.exe)")
    parser.add_argument("--src", default=None, help="Path to src/ directory for GetProcAddress audit")
    parser.add_argument("--no-src", action="store_true", help="Skip src/ GetProcAddress source scan")
    args = parser.parse_args(argv)

    exe_path = pathlib.Path(args.exe)
    if not exe_path.is_file():
        print(f"[FAIL] Executable not found: {exe_path}", file=sys.stderr)
        print("[check_iat] IAT_ALL_CLEAN=False")
        return 1

    try:
        arch, size_bytes, static_imports, delay_imports = parse_pe_imports(exe_path)
    except Exception as exc:
        print(f"[FAIL] Failed to parse PE imports for {exe_path}: {exc}", file=sys.stderr)
        print("[check_iat] IAT_ALL_CLEAN=False")
        return 1

    failures = []

    static_dlls_lower = {d.lower(): d for d in static_imports}
    delay_dlls_lower = {d.lower(): d for d in delay_imports}

    # 1. Static DLL allowlist
    disallowed_static = sorted(
        orig for low, orig in static_dlls_lower.items() if low not in ALLOWED_STATIC_DLLS
    )
    if disallowed_static:
        failures.append(f"Disallowed static DLL import(s): {', '.join(disallowed_static)}")

    # 2. Delay-load invariants (gdiplus.dll MUST be delay-loaded only)
    if "gdiplus.dll" in static_dlls_lower:
        failures.append("gdiplus.dll must be delay-loaded, not statically imported")
    if "gdiplus.dll" not in delay_dlls_lower:
        failures.append("gdiplus.dll missing from delay-load import table (/DELAYLOAD:gdiplus.dll)")
    disallowed_delay = sorted(
        orig for low, orig in delay_dlls_lower.items() if low not in ALLOWED_DELAY_DLLS
    )
    if disallowed_delay:
        failures.append(f"Unexpected delay-load DLL(s): {', '.join(disallowed_delay)}")

    # 3. Banned API blacklist across static + delay-load tables
    for table_name, table in (("static", static_imports), ("delay-load", delay_imports)):
        for dll, funcs in table.items():
            for fn in funcs:
                if fn.lower() in BANNED_APIS:
                    failures.append(f"Banned API in {table_name} IAT: {dll}!{fn}")

    # 4. Required clean APIs present
    missing_clean = []
    for req_dll_low, req_funcs in REQUIRED_CLEAN_APIS.items():
        dll_orig = static_dlls_lower.get(req_dll_low)
        imported_low = {f.lower() for f in static_imports.get(dll_orig, ())} if dll_orig else set()
        for rf in req_funcs:
            if rf.lower() not in imported_low:
                missing_clean.append(f"{req_dll_low}!{rf}")
    if missing_clean:
        failures.append(f"Missing expected clean API(s): {', '.join(missing_clean)}")

    # 5. Source GetProcAddress / GetProc<...> audit
    src_summary = "skipped"
    if not args.no_src:
        if args.src is not None:
            src_dir = pathlib.Path(args.src)
        else:
            repo_src = pathlib.Path(__file__).resolve().parent.parent / "src"
            cwd_src = pathlib.Path("src")
            src_dir = cwd_src if cwd_src.is_dir() else repo_src

        if not src_dir.is_dir():
            failures.append(f"Source directory not found for GetProcAddress audit: {src_dir}")
        else:
            call_sites, symbols, src_violations = audit_source_dynamic_imports(src_dir)
            failures.extend(src_violations)
            src_summary = f"{call_sites} call sites, {len(symbols)} symbols ({', '.join(symbols)})"

    print(f"[check_iat] Target: {exe_path} ({arch}, {size_bytes} bytes)")
    print(f"[check_iat] Static DLLs ({len(static_imports)}): {', '.join(sorted(static_imports))}")
    print(f"[check_iat] Delay-Load DLLs ({len(delay_imports)}): {', '.join(sorted(delay_imports)) or '(none)'}")
    print(f"[check_iat] Source GetProcAddress audit: {src_summary}")

    if failures:
        for msg in failures:
            print(f"[FAIL] {msg}", file=sys.stderr)
        print("[check_iat] IAT_ALL_CLEAN=False")
        return 1

    print("[check_iat] IAT_ALL_CLEAN=True")
    return 0


if __name__ == "__main__":
    sys.exit(main())
