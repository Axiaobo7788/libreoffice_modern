#!/usr/bin/env python3
"""Verify M0-T test inventory equivalence, 4-axis CTest labels, and suite sizes.

This tool genuinely parses live C++ Qt Test sources and live CMake/CTest
registrations to ensure zero unexplained test disappearances, zero orphan
``*_data()`` helpers, valid 4-axis labels, conservative GUI/IME scheduling
invariants, and (when ``--strict-normal-fault`` is enabled) zero fault-injection
calls inside ``CONTRACT``-labeled shards.
"""

from __future__ import annotations

import argparse
import json
import posixpath
import re
import sys
from dataclasses import dataclass, field
from pathlib import Path
from typing import Any


ROOT = Path(__file__).resolve().parents[2]
DEFAULT_INVENTORY = ROOT / "tests" / "inventory" / "pre-split-inventory.json"
DEFAULT_MIGRATION_MAP = ROOT / "tests" / "inventory" / "migration-map.json"

LIFECYCLE_SLOTS = {
    "initTestCase",
    "initTestCase_data",
    "cleanupTestCase",
    "init",
    "cleanup",
}

ALLOWED_DISPOSITIONS = {
    "UNMOVED_BASELINE",
    "MOVED",
    "RENAMED_WITH_TRACE",
    "SPLIT_WITH_TRACE",
    "INTENTIONALLY_REMOVED_WITH_EXPLICIT_JUSTIFICATION",
}

VALID_EVIDENCE_CLASSES = {
    "UNIT",
    "CONTRACT",
    "ENGINE",
    "FAULT",
    "UI",
    "CONFORMANCE",
    "PERF",
    "SOURCE_BLIND",
}

VALID_ENVIRONMENTS = {
    "PURE",
    "WORKER_PRIVATE",
    "OFFSCREEN_PRIVATE",
    "GUI_PRIVATE",
    "NATIVE_IME_PRIVATE",
}

VALID_SCHEDULING = {
    "CAN_PARALLEL",
    "MUST_SERIAL",
}

EXPLICIT_EXTRA_DOMAINS = {
    "INPUT_IME",
    "ACCESSIBILITY",
    "ISOLATION_SAFETY",
    "BUILD_GOVERNANCE",
}

FORBIDDEN_DOMAIN_PATTERNS = (
    "MISC",
    "OTHER",
    "OTHER_HARDENING",
    "GENERAL",
    "UNCATEGORIZED",
)

FORBIDDEN_DOMAIN_TOKENS = {
    "MISC",
    "OTHER",
    "GENERAL",
    "UNCATEGORIZED",
}

FORBIDDEN_TEST_PATH_SEGMENTS = {
    "misc",
    "other-hardening",
    "other_hardening",
    "uncategorized",
}

QGUI_LINK_LIBS = {
    "lm_test_qml_support",
    "Qt6::QuickControls2",
    "Qt6::Quick",
    "Qt6::Gui",
    "Qt6::Widgets",
}

DOMAIN_PREFIXES = ("WRITER_", "DOCUMENT_", "CORE_", "CLASSIC_")

SOFT_LOC_THRESHOLD = 4000
SOFT_SLOT_THRESHOLD = 40
HARD_LOC_THRESHOLD = 6000
HARD_SLOT_THRESHOLD = 60

FAULT_INJECTION_PATTERNS = (
    re.compile(r"\bSIGSTOP\b"),
    re.compile(r"\bSIGKILL\b"),
    re.compile(r"\bScopedHelperPause\b"),
    re.compile(r"\bkillHelper\s*\("),
)


def is_valid_domain_label(label: str) -> bool:
    if not label or label in FORBIDDEN_DOMAIN_PATTERNS:
        return False
    tokens = label.split("_")
    if any(tok in FORBIDDEN_DOMAIN_TOKENS for tok in tokens):
        return False
    if any(
        label.endswith("_" + bad) or label.startswith(bad + "_") or ("_" + bad + "_") in label
        for bad in FORBIDDEN_DOMAIN_PATTERNS
    ):
        return False
    if label in EXPLICIT_EXTRA_DOMAINS:
        return True
    return label.startswith(DOMAIN_PREFIXES) and bool(
        re.fullmatch(r"[A-Z][A-Z0-9_]+", label)
    )


def _is_forbidden_test_path(rel_path: str) -> bool:
    parts = Path(rel_path).parts
    if len(parts) < 2 or parts[0] != "tests":
        return False
    for dir_seg in parts[1:-1]:
        low = dir_seg.lower()
        if low in FORBIDDEN_TEST_PATH_SEGMENTS or low.replace("_", "-") in FORBIDDEN_TEST_PATH_SEGMENTS:
            return True
    stem = Path(rel_path).stem.lower()
    if re.search(r"(?:^|[_-])(?:misc|other[_-]?hardening|uncategorized)(?:$|[_-]|tests?$)", stem):
        return True
    return False


def _is_cpp_digit_separator(source: str, idx: int) -> bool:
    """Return True if source[idx] == \"'\" is a C++14/20 numeric digit separator."""
    if idx <= 0 or idx + 1 >= len(source):
        return False
    prev_ch = source[idx - 1]
    next_ch = source[idx + 1]
    if not ((prev_ch.isalnum() or prev_ch == "_") and (next_ch.isalnum() or next_ch == "_")):
        return False
    hex_digits = "0123456789abcdefABCDEF"
    if prev_ch not in hex_digits or next_ch not in hex_digits:
        return False
    # Walk back to the start of the numeric/identifier token; digit separators
    # appear only inside numeric literals (starting with 0-9 or .<digit>),
    # never after char-literal encoding prefixes like L'a', u'a', U'a', u8'0'.
    j = idx - 1
    while j > 0 and (source[j - 1].isalnum() or source[j - 1] in ("_", "'", ".")):
        j -= 1
    if source[j] == "." and j + 1 < idx:
        j += 1
    return source[j].isdigit()


def strip_cpp_comments_and_strings(source: str) -> str:
    """Replace C++ comments and string/char literals with spaces, preserving newlines."""
    out: list[str] = []
    i = 0
    n = len(source)
    while i < n:
        ch = source[i]
        # Line comment
        if ch == "/" and i + 1 < n and source[i + 1] == "/":
            out.append("  ")
            i += 2
            while i < n and source[i] != "\n":
                out.append(" ")
                i += 1
            continue
        # Block comment
        if ch == "/" and i + 1 < n and source[i + 1] == "*":
            out.append("  ")
            i += 2
            while i < n:
                if source[i] == "*" and i + 1 < n and source[i + 1] == "/":
                    out.append("  ")
                    i += 2
                    break
                out.append("\n" if source[i] == "\n" else " ")
                i += 1
            continue
        # Raw string literal: R"delim(...)delim" (with optional encoding prefix)
        if ch == "R" and i + 1 < n and source[i + 1] == '"':
            prev_is_ident = i > 0 and (source[i - 1].isalnum() or source[i - 1] == "_")
            if not prev_is_ident or (
                i > 0
                and source[i - 1] in ("u", "U", "L", "8")
                and (
                    i == 1
                    or not (source[i - 2].isalnum() or source[i - 2] == "_")
                    or (source[i - 1] == "8" and i >= 2 and source[i - 2] == "u")
                )
            ):
                paren = source.find("(", i + 2)
                if paren != -1 and paren - (i + 2) <= 16:
                    delim = source[i + 2 : paren]
                    if all(c not in " \t\r\n()\\" for c in delim):
                        end_marker = ")" + delim + '"'
                        end_idx = source.find(end_marker, paren + 1)
                        if end_idx != -1:
                            stop = end_idx + len(end_marker)
                            for c in source[i:stop]:
                                out.append("\n" if c == "\n" else " ")
                            i = stop
                            continue
        # C++14/20 numeric digit separator (e.g. 50'000, 0xFF'AA)
        if ch == "'" and _is_cpp_digit_separator(source, i):
            out.append(ch)
            i += 1
            continue
        # Regular string or char literal
        if ch in ('"', "'"):
            quote = ch
            out.append(" ")
            i += 1
            while i < n:
                c = source[i]
                if c == "\\":
                    out.append(" ")
                    i += 1
                    if i < n:
                        out.append("\n" if source[i] == "\n" else " ")
                        i += 1
                    continue
                out.append("\n" if c == "\n" else " ")
                i += 1
                if c == quote:
                    break
            continue
        out.append(ch)
        i += 1
    return "".join(out)


@dataclass
class SlotRecord:
    test_class: str
    name: str
    kind: str  # test_slot | data_helper | lifecycle | non_qtest_helper
    line: int
    end_line: int
    signature: str
    ifdef_guards: list[str] = field(default_factory=list)
    contains_fault_injection: bool = False
    python_oracles: list[str] = field(default_factory=list)


@dataclass
class CppTestFileInfo:
    path: str
    lines: int
    bytes_size: int
    entry_macro: str
    entry_class: str
    uses_qgui: bool
    classes: list[str] = field(default_factory=list)
    slots: list[SlotRecord] = field(default_factory=list)
    helper_direct_faults: set[str] = field(default_factory=set)
    helper_callees: dict[str, set[str]] = field(default_factory=dict)
    slot_callees: dict[tuple[str, str], set[str]] = field(default_factory=dict)
    raii_type_names: set[str] = field(default_factory=set)
    helper_idents: dict[str, set[str]] = field(default_factory=dict)
    slot_idents: dict[tuple[str, str], set[str]] = field(default_factory=dict)

    @property
    def test_slots(self) -> list[SlotRecord]:
        return [s for s in self.slots if s.kind == "test_slot"]

    @property
    def data_helpers(self) -> list[SlotRecord]:
        return [s for s in self.slots if s.kind == "data_helper"]

    @property
    def lifecycle_slots(self) -> list[SlotRecord]:
        return [s for s in self.slots if s.kind == "lifecycle"]

    @property
    def non_qtest_helpers(self) -> list[SlotRecord]:
        return [s for s in self.slots if s.kind == "non_qtest_helper"]


def _line_of_offset(line_starts: list[int], offset: int) -> int:
    lo, hi = 0, len(line_starts) - 1
    while lo <= hi:
        mid = (lo + hi) // 2
        if line_starts[mid] <= offset:
            lo = mid + 1
        else:
            hi = mid - 1
    return hi + 1


def _find_matching_brace(text: str, open_pos: int) -> int:
    depth = 0
    n = len(text)
    for idx in range(open_pos, n):
        c = text[idx]
        if c == "{":
            depth += 1
        elif c == "}":
            depth -= 1
            if depth == 0:
                return idx
    return n - 1


def _find_matching_paren(text: str, open_pos: int) -> int:
    depth = 0
    n = len(text)
    for idx in range(open_pos, n):
        c = text[idx]
        if c == "(":
            depth += 1
        elif c == ")":
            depth -= 1
            if depth == 0:
                return idx
    return n - 1


def _skip_preprocessor_directive(text: str, pos: int, limit: int) -> int:
    """Skip from '#' to end of logical preprocessor directive (handling '\\' continuations)."""
    k = pos
    while k < limit:
        nl = text.find("\n", k)
        if nl == -1 or nl >= limit:
            return limit
        line_end = nl
        if line_end > k and text[line_end - 1] == "\r":
            line_end -= 1
        if line_end > k and text[line_end - 1] == "\\":
            k = nl + 1
            continue
        return nl + 1
    return limit


def _clean_preprocessor_lines(header: str) -> list[str]:
    """Remove preprocessor directive lines (including backslash continuations)."""
    cleaned: list[str] = []
    in_pp_cont = False
    for ln in header.splitlines():
        if in_pp_cont:
            in_pp_cont = ln.rstrip("\r").endswith("\\")
            continue
        if ln.lstrip().startswith("#"):
            in_pp_cont = ln.rstrip("\r").endswith("\\")
            continue
        cleaned.append(ln)
    return cleaned


def _unwrap_outer_parens(expr: str) -> str:
    s = expr.strip()
    while s.startswith("(") and s.endswith(")"):
        inner = s[1:-1].strip()
        depth = 0
        balanced = True
        for ch in inner:
            if ch == "(":
                depth += 1
            elif ch == ")":
                depth -= 1
                if depth < 0:
                    balanced = False
                    break
        if balanced and depth == 0:
            s = inner
        else:
            break
    return s


def _split_top_level_op(expr: str, op: str) -> list[str]:
    parts: list[str] = []
    depth = 0
    start = 0
    i = 0
    n = len(expr)
    op_len = len(op)
    while i < n:
        ch = expr[i]
        if ch == "(":
            depth += 1
            i += 1
            continue
        if ch == ")":
            depth = max(0, depth - 1)
            i += 1
            continue
        if depth == 0 and expr[i : i + op_len] == op:
            parts.append(expr[start:i].strip())
            i += op_len
            start = i
            continue
        i += 1
    parts.append(expr[start:].strip())
    return parts


def _eval_pp_const(expr: str) -> bool | None:
    """Evaluate a constant C++ preprocessor boolean expression, or None if non-constant."""
    s = _unwrap_outer_parens(expr)
    if not s:
        return None

    or_parts = _split_top_level_op(s, "||")
    if len(or_parts) > 1:
        vals = [_eval_pp_const(p) for p in or_parts]
        if any(v is True for v in vals):
            return True
        if all(v is False for v in vals):
            return False
        return None

    and_parts = _split_top_level_op(s, "&&")
    if len(and_parts) > 1:
        vals = [_eval_pp_const(p) for p in and_parts]
        if any(v is False for v in vals):
            return False
        if all(v is True for v in vals):
            return True
        return None

    if s.startswith("!") and not s.startswith("!="):
        inner = _eval_pp_const(s[1:])
        return (not inner) if inner is not None else None

    if s[0] in "+-" and len(s) > 1 and s[1] not in "+-":
        inner = _eval_pp_const(s[1:])
        return inner

    if s == "false":
        return False
    if s == "true":
        return True

    # Integer literals: decimal, octal, hex (0x...), binary (0b...) with optional
    # C++14 digit separators and integer suffixes (u/U/l/L/z/Z).
    num = s.replace("'", "")
    m_int = re.fullmatch(
        r"(0[xX][0-9a-fA-F]+|0[bB][01]+|0[0-7]+|[0-9]+)[uUlLzZ]*",
        num,
    )
    if m_int:
        lit = m_int.group(1)
        if lit.startswith(("0x", "0X")):
            return int(lit, 16) != 0
        if lit.startswith(("0b", "0B")):
            return int(lit, 2) != 0
        if len(lit) > 1 and lit.startswith("0"):
            return int(lit, 8) != 0
        return int(lit, 10) != 0

    return None


def _is_disabled_ifdef_guard(guard: str) -> bool:
    """Return True if a preprocessor guard provably disables compilation (#if 0 / #if false / #if !1)."""
    return _eval_pp_const(guard) is False


def _has_disabled_guard(guards: list[str]) -> bool:
    return any(_is_disabled_ifdef_guard(g) for g in guards)


def _has_top_level_q_object(cls_body: str) -> bool:
    """Return True if Q_OBJECT appears at brace depth 0 inside cls_body."""
    depth = 0
    top_chunks: list[str] = []
    chunk_start = 0
    for idx, ch in enumerate(cls_body):
        if ch == "{":
            if depth == 0:
                top_chunks.append(cls_body[chunk_start:idx])
            depth += 1
        elif ch == "}":
            depth = max(0, depth - 1)
            if depth == 0:
                chunk_start = idx + 1
    if depth == 0:
        top_chunks.append(cls_body[chunk_start:])
    return bool(re.search(r"\bQ_OBJECT\b", " ".join(top_chunks)))


def _parse_ifdef_map(stripped_lines: list[str]) -> list[list[str]]:
    """Return active #if/#ifdef/#ifndef guard stack for each 1-indexed line.

    Expects comment- and string-stripped lines (1:1 line count with original source)
    so block comments and raw strings containing #if/#endif never corrupt state.
    """
    stack: list[tuple[str, bool]] = []
    per_line: list[list[str]] = [[]]
    i = 0
    n = len(stripped_lines)
    while i < n:
        line = stripped_lines[i]
        stripped_ln = line.strip()
        if stripped_ln.startswith("#"):
            # Join backslash line continuations into one logical directive
            logical = stripped_ln
            span_count = 1
            while logical.endswith("\\") and i + span_count < n:
                logical = logical[:-1].rstrip() + " " + stripped_lines[i + span_count].strip()
                span_count += 1
            # Defensively strip any inline comments if called directly on raw lines
            logical = re.sub(r"//.*$", "", logical)
            logical = re.sub(r"/\*.*?\*/", "", logical).strip()
            m_ifdef = re.match(r"#\s*ifdef\s+([A-Za-z_][A-Za-z0-9_]*)", logical)
            m_ifndef = re.match(r"#\s*ifndef\s+([A-Za-z_][A-Za-z0-9_]*)", logical)
            m_if = re.match(r"#\s*if\s+(.+)", logical)
            m_elif = re.match(r"#\s*elif\s+(.+)", logical)
            m_else = re.match(r"#\s*else\b", logical)
            m_endif = re.match(r"#\s*endif\b", logical)
            if m_ifdef:
                stack.append((m_ifdef.group(1), False))
            elif m_ifndef:
                stack.append(("!" + m_ifndef.group(1), False))
            elif m_if:
                stack.append((m_if.group(1).strip(), False))
            elif m_elif and stack:
                prev_expr, prev_taken = stack[-1]
                now_taken = prev_taken or (_eval_pp_const(prev_expr) is True)
                stack[-1] = ("0" if now_taken else m_elif.group(1).strip(), now_taken)
            elif m_else and stack:
                prev_expr, prev_taken = stack[-1]
                now_taken = prev_taken or (_eval_pp_const(prev_expr) is True)
                stack[-1] = ("0" if now_taken else f"!({prev_expr})", now_taken)
            elif m_endif and stack:
                stack.pop()
            active = [cond for cond, _ in stack]
            for _ in range(span_count):
                per_line.append(list(active))
            i += span_count
            continue
        per_line.append([cond for cond, _ in stack])
        i += 1
    return per_line


_NON_FUNC_KEYWORDS = {
    "if", "for", "while", "switch", "catch", "return",
    "sizeof", "alignof", "decltype", "static_assert",
    "new", "delete", "operator", "namespace", "class",
    "struct", "enum", "union", "extern",
}

_CPP_DECL_KEYWORDS = _NON_FUNC_KEYWORDS | {
    "const", "volatile", "static", "mutable", "inline", "constexpr",
    "consteval", "constinit", "register", "thread_local", "auto",
    "typename", "using", "typedef", "friend", "virtual", "explicit",
    "public", "protected", "private", "true", "false", "nullptr",
}

_QUALIFIED_CPP_IDENT_RE = r"(?:(?:::\s*)?[A-Za-z_]\w*(?:\s*::\s*[A-Za-z_]\w*)*)"

_LEADING_ACCESS_RE = re.compile(
    r"^(?:(?:private|protected|public)(?:\s+(?:slots|Q_SLOTS))?|signals|Q_SIGNALS)\s*:\s*"
)

_ACCESS_SPEC_RE = re.compile(
    r"\b(private\s+slots|protected\s+slots|public\s+slots|"
    r"private\s+Q_SLOTS|protected\s+Q_SLOTS|public\s+Q_SLOTS|"
    r"signals|Q_SIGNALS|private|protected|public)\s*:"
)

_CTOR_BEFORE_COLON_RE = re.compile(
    r"^(?:(?:noexcept(?:\s*\((?:[^()]|\([^()]*\))*\))?|try)\s*)*$"
)

_CTOR_MEM_INIT_ID_RE = re.compile(
    r"^(?:::\s*)?[A-Za-z_]\w*(?:\s*::\s*[A-Za-z_]\w*)*(?:\s*<(?:[^<>]|<[^<>]*>)*>)?$"
)


def _strip_leading_access(sig: str) -> str:
    while True:
        updated = _LEADING_ACCESS_RE.sub("", sig, count=1).strip()
        if updated == sig:
            return sig
        sig = updated


def _split_ctor_initializer_header(header: str) -> str | None:
    """If header has a constructor member-initializer list (`Ctor(...) : ...`), return the text after `:`."""
    cleaned_lines = _clean_preprocessor_lines(header)
    sig = _strip_leading_access(re.sub(r"\s+", " ", " ".join(cleaned_lines)).strip())
    if not sig:
        return None
    if re.match(
        r"^(?:template\s*<[^>]*>\s*)?(?:class|struct|enum|union|namespace|extern|using|typedef)\b",
        sig,
    ):
        return None
    sig = re.sub(r"\[\[(?:(?!\]\]).)*\]\]", " ", sig)
    sig = re.sub(r"^template\s*<[^>]*>\s*", "", sig).strip()
    open_p = sig.find("(")
    if open_p == -1:
        return None
    prefix = sig[:open_p].rstrip()
    if "=" in prefix or not re.search(r"[A-Za-z_]\w*$", prefix):
        return None
    close_p = _find_matching_paren(sig, open_p)
    if close_p < open_p or sig[close_p] != ")":
        return None
    after_params = sig[close_p + 1 :].strip()
    if not after_params:
        return None

    p_depth = 0
    b_depth = 0
    a_depth = 0
    colon_pos = -1
    idx = 0
    n = len(after_params)
    while idx < n:
        c = after_params[idx]
        if c == "(":
            p_depth += 1
        elif c == ")":
            p_depth = max(0, p_depth - 1)
        elif c == "{":
            b_depth += 1
        elif c == "}":
            b_depth = max(0, b_depth - 1)
        elif c == "<" and p_depth == 0 and b_depth == 0:
            a_depth += 1
        elif c == ">" and p_depth == 0 and b_depth == 0:
            if idx > 0 and after_params[idx - 1] == "-":
                return None
            a_depth = max(0, a_depth - 1)
        elif c == ":" and p_depth == 0 and b_depth == 0 and a_depth == 0:
            prev_colon = idx > 0 and after_params[idx - 1] == ":"
            next_colon = idx + 1 < n and after_params[idx + 1] == ":"
            if not prev_colon and not next_colon:
                colon_pos = idx
                break
        idx += 1

    if colon_pos == -1:
        return None
    before_colon = after_params[:colon_pos].strip()
    if before_colon and not _CTOR_BEFORE_COLON_RE.match(before_colon):
        return None
    return after_params[colon_pos + 1 :].strip()


def _is_ctor_member_init_brace(header: str) -> bool:
    """Return True if the '{' immediately following header starts a ctor member brace-initializer."""
    init_tail = _split_ctor_initializer_header(header)
    if not init_tail:
        return False
    p_depth = 0
    b_depth = 0
    a_depth = 0
    last_comma = -1
    for idx, c in enumerate(init_tail):
        if c == "(":
            p_depth += 1
        elif c == ")":
            p_depth = max(0, p_depth - 1)
        elif c == "{":
            b_depth += 1
        elif c == "}":
            b_depth = max(0, b_depth - 1)
        elif c == "<" and p_depth == 0 and b_depth == 0:
            a_depth += 1
        elif c == ">" and p_depth == 0 and b_depth == 0:
            a_depth = max(0, a_depth - 1)
        elif c == "," and p_depth == 0 and b_depth == 0 and a_depth == 0:
            last_comma = idx
    segment = init_tail[last_comma + 1 :].strip()
    return bool(_CTOR_MEM_INIT_ID_RE.fullmatch(segment))


def _extract_non_qobject_type_name(header: str) -> str | None:
    """Return type name (or '' for anonymous) if header begins a class/struct body, else None."""
    cleaned_lines = _clean_preprocessor_lines(header)
    sig = _strip_leading_access(re.sub(r"\s+", " ", " ".join(cleaned_lines)).strip())
    if not sig:
        return None
    sig = re.sub(r"^template\s*<[^>]*>\s*", "", sig).strip()
    if re.match(r"^enum\s+(?:class|struct)\b", sig):
        return None
    if "(" in sig or "=" in sig or ";" in sig:
        return None
    m = re.match(
        r"^(?:class|struct)\s+(?:\[\[(?:(?!\]\]).)*\]\]\s*)*(?:(?P<name>[A-Za-z_]\w*)\s*)?"
        r"(?:final\s*)?(?::\s*[^{;=()]*)?$",
        sig,
    )
    if not m:
        return None
    return m.group("name") or ""


def _extract_lambda_var_ident(header: str) -> str | None:
    """Extract variable name from a lambda-initialized declaration (`name = [...](...)`)."""
    cleaned_lines = _clean_preprocessor_lines(header)
    sig = _strip_leading_access(re.sub(r"\s+", " ", " ".join(cleaned_lines)).strip())
    if not sig or "=" not in sig or "[" not in sig:
        return None
    m = re.search(
        r"\b([A-Za-z_]\w*)\s*=\s*\[[^\]]*\]\s*(?:<[^>]*>\s*)?"
        r"(?:\((?:[^()]|\([^()]*\))*\)\s*)?"
        r"(?:(?:mutable|constexpr|consteval|static|noexcept(?:\s*\([^)]*\))?|"
        r"\[\[(?:(?!\]\]).)*\]\])\s*)*(?:->\s*[^{]+)?$",
        sig,
    )
    if not m:
        return None
    name = m.group(1)
    if name in _NON_FUNC_KEYWORDS:
        return None
    return name


def _extract_function_ident(header: str) -> tuple[str | None, str] | None:
    """Extract (optional_class_name, func_name) from a C++ function definition header."""
    cleaned_lines = _clean_preprocessor_lines(header)
    sig = _strip_leading_access(re.sub(r"\s+", " ", " ".join(cleaned_lines)).strip())
    if not sig or "(" not in sig:
        return None
    if re.match(r"^(?:class|struct|enum|union|namespace|extern|using|typedef)\b", sig):
        return None
    sig = re.sub(r"\[\[(?:(?!\]\]).)*\]\]", " ", sig)
    sig = re.sub(r"^template\s*<[^>]*>\s*", "", sig).strip()
    paren = sig.find("(")
    if paren == -1:
        return None
    prefix = sig[:paren].rstrip()
    m = re.search(
        r"(?:(?P<cls>[A-Za-z_]\w*)(?:\s*<[^>]*>)?\s*::\s*)?~?(?P<name>[A-Za-z_]\w*)$",
        prefix,
    )
    if not m:
        return None
    name = m.group("name")
    if name in _NON_FUNC_KEYWORDS:
        return None
    return m.group("cls"), name


def _scan_non_qobject_type_body(
    type_name: str,
    body_start: int,
    body_end: int,
    stripped: str,
    line_starts: list[int],
    ifdef_map: list[list[str]],
    qobject_open_braces: dict[int, int],
    helper_bodies: dict[str, list[str]],
    raii_type_names: set[str],
) -> None:
    """Extract member function and lambda bodies from a non-Q_OBJECT class/struct."""
    k = body_start
    stmt_start = k
    while k < body_end:
        ch = stripped[k]
        if ch == "#":
            line_begin = stripped.rfind("\n", body_start, k)
            prefix_start = body_start if line_begin == -1 else line_begin + 1
            if stripped[prefix_start:k].strip() == "":
                k = _skip_preprocessor_directive(stripped, k, body_end)
                if stripped[stmt_start:prefix_start].strip() == "":
                    stmt_start = k
                continue
        at_stmt_start = stripped[stmt_start:k].strip() == ""
        line_begin = stripped.rfind("\n", body_start, k)
        line_prefix_start = body_start if line_begin == -1 else line_begin + 1
        at_line_start = stripped[line_prefix_start:k].strip() == ""
        if at_stmt_start or at_line_start:
            m_acc = _ACCESS_SPEC_RE.match(stripped, k)
            if m_acc:
                k = m_acc.end()
                stmt_start = k
                continue
        if ch == "(":
            close_p = _find_matching_paren(stripped, k)
            k = close_p + 1 if close_p < body_end and stripped[close_p] == ")" else k + 1
            continue
        if ch == "{":
            if k in qobject_open_braces:
                k = qobject_open_braces[k] + 1
                while k < body_end and stripped[k] in " \t\r\n":
                    k += 1
                if k < body_end and stripped[k] == ";":
                    k += 1
                stmt_start = k
                continue
            end_b = _find_matching_brace(stripped, k)
            header = stripped[stmt_start:k].strip()
            if _is_ctor_member_init_brace(header):
                k = end_b + 1
                continue
            def_line = _line_of_offset(line_starts, stmt_start)
            def_guards = ifdef_map[def_line] if def_line < len(ifdef_map) else []
            if not _has_disabled_guard(def_guards):
                nested_type = _extract_non_qobject_type_name(header)
                if nested_type is not None:
                    _scan_non_qobject_type_body(
                        nested_type,
                        k + 1,
                        end_b,
                        stripped,
                        line_starts,
                        ifdef_map,
                        qobject_open_braces,
                        helper_bodies,
                        raii_type_names,
                    )
                else:
                    brace_body = stripped[k : end_b + 1]
                    lam_name = _extract_lambda_var_ident(header)
                    if lam_name is not None:
                        helper_bodies.setdefault(lam_name, []).append(brace_body)
                    else:
                        fn_ident = _extract_function_ident(header)
                        if fn_ident is not None:
                            fn_name = fn_ident[1]
                            ctor_init = _split_ctor_initializer_header(header)
                            body_text = f"{ctor_init} {brace_body}" if ctor_init else brace_body
                            helper_bodies.setdefault(fn_name, []).append(body_text)
                            if type_name and fn_name == type_name:
                                raii_type_names.add(type_name)
            k = end_b + 1
            while k < body_end and stripped[k] in " \t\r\n":
                k += 1
            if k < body_end and stripped[k] == ";":
                k += 1
            stmt_start = k
            continue
        if ch == ";":
            k += 1
            stmt_start = k
            continue
        k += 1


def parse_cpp_test_file(path: Path, root: Path = ROOT) -> CppTestFileInfo:
    """Parse a C++ Qt Test source file matching Qt MOC slot semantics."""
    raw_bytes = path.read_bytes()
    raw = raw_bytes.decode("utf-8", errors="replace")
    raw_lines = raw.splitlines()
    stripped = strip_cpp_comments_and_strings(raw)

    line_starts = [0]
    for idx, ch in enumerate(stripped):
        if ch == "\n":
            line_starts.append(idx + 1)

    ifdef_map = _parse_ifdef_map(stripped.splitlines())

    def _offset_disabled(offset: int) -> bool:
        ln = _line_of_offset(line_starts, offset)
        guards = ifdef_map[ln] if ln < len(ifdef_map) else []
        return _has_disabled_guard(guards)

    entry_macro = "none"
    entry_class = ""
    macro_re = re.compile(
        rf"\b(QTEST_MAIN|QTEST_GUILESS_MAIN|QTEST_APPLESS_MAIN)\s*\(\s*({_QUALIFIED_CPP_IDENT_RE})\s*\)"
    )
    m_macro = next(
        (m for m in macro_re.finditer(stripped) if not _offset_disabled(m.start())),
        None,
    )
    if m_macro:
        entry_macro = m_macro.group(1)
        entry_class = re.sub(r"\s+", "", m_macro.group(2)).split("::")[-1]
    else:
        def _main_def_brace(m: re.Match[str]) -> int:
            if _offset_disabled(m.start()):
                return -1
            close_p = _find_matching_paren(stripped, m.end() - 1)
            next_brace = stripped.find("{", close_p + 1)
            if next_brace == -1:
                return -1
            next_semi = stripped.find(";", close_p + 1)
            if next_semi != -1 and next_semi < next_brace:
                return -1
            return next_brace

        m_main = None
        main_brace = -1
        for cand_main in re.finditer(r"\b(?:int|auto)\s+main\s*\(", stripped):
            cand_brace = _main_def_brace(cand_main)
            if cand_brace != -1:
                m_main = cand_main
                main_brace = cand_brace
                break
        if m_main:
            entry_macro = "custom_main"
            main_end = _find_matching_brace(stripped, main_brace) if main_brace != -1 else len(stripped) - 1
            main_body = stripped[m_main.start() : main_end + 1]
            m_exec = next(
                (
                    m
                    for m in re.finditer(r"QTest::qExec\s*\(\s*&\s*([A-Za-z_]\w*)", main_body)
                    if not _offset_disabled(m_main.start() + m.start())
                ),
                None,
            )
            if m_exec:
                var_name = m_exec.group(1)
                prefix_main = main_body[: m_exec.start()]
                decl_re = re.compile(
                    rf"({_QUALIFIED_CPP_IDENT_RE})\s+{re.escape(var_name)}\b"
                )
                candidates: list[str] = []
                for m_decl in decl_re.finditer(prefix_main):
                    if _offset_disabled(m_main.start() + m_decl.start()):
                        continue
                    cls_tok = re.sub(r"\s+", "", m_decl.group(1)).split("::")[-1]
                    if cls_tok not in _CPP_DECL_KEYWORDS:
                        candidates.append(cls_tok)
                if candidates:
                    entry_class = candidates[-1]
            else:
                m_exec_new = next(
                    (
                        m
                        for m in re.finditer(
                            rf"QTest::qExec\s*\(\s*new\s+({_QUALIFIED_CPP_IDENT_RE})\b",
                            main_body,
                        )
                        if not _offset_disabled(m_main.start() + m.start())
                    ),
                    None,
                )
                if m_exec_new:
                    entry_class = re.sub(r"\s+", "", m_exec_new.group(1)).split("::")[-1]

    has_active_qtest_main = any(
        not _offset_disabled(m.start())
        for m in re.finditer(r"\bQTEST_MAIN\s*\(", stripped)
    )
    has_active_qgui_app = any(
        not _offset_disabled(m.start())
        for m in re.finditer(r"\b(?:QGuiApplication|QApplication)\b", stripped)
    )
    uses_qgui = (
        entry_macro == "QTEST_MAIN"
        or has_active_qtest_main
        or has_active_qgui_app
    )

    rel = path.relative_to(root).as_posix()
    info = CppTestFileInfo(
        path=rel,
        lines=len(raw_lines),
        bytes_size=len(raw_bytes),
        entry_macro=entry_macro,
        entry_class=entry_class,
        uses_qgui=uses_qgui,
    )

    # Locate class/struct declarations containing a direct (depth-0) Q_OBJECT.
    class_pattern = re.compile(
        r"\b(?:class|struct)\s+([A-Za-z_]\w*)\s*(?:final\s*)?(?::[^{;]+)?\{"
    )
    class_spans: list[tuple[str, int, int]] = []
    pos = 0
    while pos < len(stripped):
        m_cls = class_pattern.search(stripped, pos)
        if not m_cls:
            break
        # Ignore 'enum class' / 'enum struct'
        before = stripped[max(0, m_cls.start() - 16) : m_cls.start()]
        if re.search(r"\benum\s+$", before):
            pos = m_cls.end()
            continue
        open_brace = m_cls.end() - 1
        close_brace = _find_matching_brace(stripped, open_brace)
        cls_name = m_cls.group(1)
        cls_body = stripped[open_brace + 1 : close_brace]
        decl_line = _line_of_offset(line_starts, m_cls.start())
        decl_guards = ifdef_map[decl_line] if decl_line < len(ifdef_map) else []
        if not _has_disabled_guard(decl_guards) and _has_top_level_q_object(cls_body):
            class_spans.append((cls_name, open_brace, close_brace))
            info.classes.append(cls_name)
        # Advance into body so nested Q_OBJECT classes are also discovered
        pos = open_brace + 1

    all_qobject_open_braces = {ob: cb for _, ob, cb in class_spans}

    qt_bare_macro_re = re.compile(
        r"\b(?:Q_OBJECT|Q_GADGET|QML_ELEMENT|QML_UNCREATABLE|QML_SINGLETON|QML_ANONYMOUS)\b"
    )
    qt_paren_macro_re = re.compile(
        r"\b(?:Q_CLASSINFO|Q_PROPERTY|Q_INTERFACES|Q_ENUM|Q_ENUM_NS|"
        r"Q_FLAG|Q_FLAG_NS|Q_DECLARE_FLAGS|Q_PLUGIN_METADATA|"
        r"Q_MOC_INCLUDE|Q_REVISION|QML_NAMED_ELEMENT|QML_FOREIGN|"
        r"QML_ATTACHED|QML_EXTENDED)\s*\("
    )

    slot_by_key: dict[tuple[str, str], SlotRecord] = {}
    slot_bodies: dict[tuple[str, str], list[str]] = {}
    helper_bodies: dict[str, list[str]] = {}
    raii_type_names: set[str] = set()

    for cls_name, open_brace, close_brace in class_spans:
        # Walk direct members inside the class body at brace depth 0 relative to class.
        body_start = open_brace + 1
        body_end = close_brace
        i = body_start
        section = "private"
        stmt_start = i

        while i < body_end:
            ch = stripped[i]
            # Skip indented or column-0 preprocessor directives (incl. line continuations)
            if ch == "#":
                line_begin = stripped.rfind("\n", body_start, i)
                prefix_start = body_start if line_begin == -1 else line_begin + 1
                if stripped[prefix_start:i].strip() == "":
                    i = _skip_preprocessor_directive(stripped, i, body_end)
                    if stripped[stmt_start:prefix_start].strip() == "":
                        stmt_start = i
                    continue
            # Check for Qt macros or access specifiers at class level (or start of line)
            at_stmt_start = stripped[stmt_start:i].strip() == ""
            line_begin = stripped.rfind("\n", body_start, i)
            line_prefix_start = body_start if line_begin == -1 else line_begin + 1
            at_line_start = stripped[line_prefix_start:i].strip() == ""
            if at_stmt_start or at_line_start:
                m_acc = _ACCESS_SPEC_RE.match(stripped, i)
                if m_acc:
                    section = re.sub(r"\s+", " ", m_acc.group(1))
                    i = m_acc.end()
                    stmt_start = i
                    continue
            if at_stmt_start:
                m_macro_tok = qt_bare_macro_re.match(stripped, i)
                if m_macro_tok:
                    i = m_macro_tok.end()
                    stmt_start = i
                    continue
                m_paren_macro = qt_paren_macro_re.match(stripped, i)
                if m_paren_macro:
                    close_p = _find_matching_paren(stripped, m_paren_macro.end() - 1)
                    i = close_p + 1
                    stmt_start = i
                    continue
            if ch == "(":
                close_p = _find_matching_paren(stripped, i)
                i = close_p + 1 if close_p < body_end and stripped[close_p] == ")" else i + 1
                continue
            if ch == "{":
                if i in all_qobject_open_braces:
                    end_b = all_qobject_open_braces[i]
                else:
                    end_b = _find_matching_brace(stripped, i)
                    header = stripped[stmt_start:i].strip()
                    if _is_ctor_member_init_brace(header):
                        i = end_b + 1
                        continue
                    brace_body = stripped[i : end_b + 1]
                    if section in ("private slots", "private Q_SLOTS"):
                        rec = _record_slot_if_member_function(
                            info,
                            cls_name,
                            header,
                            stmt_start,
                            end_b,
                            raw,
                            stripped,
                            line_starts,
                            ifdef_map,
                        )
                        if rec is not None:
                            slot_by_key[(cls_name, rec.name)] = rec
                            slot_bodies.setdefault((cls_name, rec.name), []).append(brace_body)
                            if rec.kind == "non_qtest_helper":
                                helper_bodies.setdefault(rec.name, []).append(brace_body)
                        elif not _offset_disabled(stmt_start):
                            nested_type = _extract_non_qobject_type_name(header)
                            if nested_type is not None:
                                _scan_non_qobject_type_body(
                                    nested_type,
                                    i + 1,
                                    end_b,
                                    stripped,
                                    line_starts,
                                    ifdef_map,
                                    all_qobject_open_braces,
                                    helper_bodies,
                                    raii_type_names,
                                )
                            else:
                                lam_name = _extract_lambda_var_ident(header)
                                if lam_name is not None:
                                    helper_bodies.setdefault(lam_name, []).append(brace_body)
                                else:
                                    fn_ident = _extract_function_ident(header)
                                    if fn_ident is not None:
                                        ctor_init = _split_ctor_initializer_header(header)
                                        body_text = (
                                            f"{ctor_init} {brace_body}"
                                            if ctor_init
                                            else brace_body
                                        )
                                        helper_bodies.setdefault(fn_ident[1], []).append(body_text)
                    elif not _offset_disabled(stmt_start):
                        nested_type = _extract_non_qobject_type_name(header)
                        if nested_type is not None:
                            _scan_non_qobject_type_body(
                                nested_type,
                                i + 1,
                                end_b,
                                stripped,
                                line_starts,
                                ifdef_map,
                                all_qobject_open_braces,
                                helper_bodies,
                                raii_type_names,
                            )
                        else:
                            lam_name = _extract_lambda_var_ident(header)
                            if lam_name is not None:
                                helper_bodies.setdefault(lam_name, []).append(brace_body)
                            else:
                                fn_ident = _extract_function_ident(header)
                                if fn_ident is not None:
                                    ctor_init = _split_ctor_initializer_header(header)
                                    body_text = (
                                        f"{ctor_init} {brace_body}" if ctor_init else brace_body
                                    )
                                    helper_bodies.setdefault(fn_ident[1], []).append(body_text)
                i = end_b + 1
                # Skip optional trailing semicolon (e.g., nested struct)
                while i < body_end and stripped[i] in " \t\r\n":
                    i += 1
                if i < body_end and stripped[i] == ";":
                    i += 1
                stmt_start = i
                continue
            if ch == ";":
                decl = stripped[stmt_start:i].strip()
                if section in ("private slots", "private Q_SLOTS") and "(" in decl:
                    rec = _record_slot_if_member_function(
                        info,
                        cls_name,
                        decl,
                        stmt_start,
                        i,
                        raw,
                        stripped,
                        line_starts,
                        ifdef_map,
                    )
                    if rec is not None:
                        slot_by_key.setdefault((cls_name, rec.name), rec)
                i += 1
                stmt_start = i
                continue
            i += 1

    # Scan outside Q_OBJECT class bodies for out-of-line ClassName::slot/helper
    # definitions, non-Q_OBJECT helper structs/classes, file-scope lambdas, and
    # free/namespace-scope helper functions.
    outer_class_spans: list[tuple[int, int]] = []
    for _, ob, cb in sorted(class_spans, key=lambda item: (item[1], -item[2])):
        if not outer_class_spans or ob > outer_class_spans[-1][1]:
            outer_class_spans.append((ob, cb))
    span_by_open = {ob: cb for ob, cb in outer_class_spans}

    i = 0
    n = len(stripped)
    stmt_start = 0
    while i < n:
        ch = stripped[i]
        if ch == "#":
            line_begin = stripped.rfind("\n", 0, i)
            prefix_start = 0 if line_begin == -1 else line_begin + 1
            if stripped[prefix_start:i].strip() == "":
                i = _skip_preprocessor_directive(stripped, i, n)
                if stripped[stmt_start:prefix_start].strip() == "":
                    stmt_start = i
                continue
        if ch == "(":
            close_p = _find_matching_paren(stripped, i)
            i = close_p + 1 if close_p < n and stripped[close_p] == ")" else i + 1
            continue
        if ch == "{":
            if i in span_by_open:
                i = span_by_open[i] + 1
                while i < n and stripped[i] in " \t\r\n":
                    i += 1
                if i < n and stripped[i] == ";":
                    i += 1
                stmt_start = i
                continue
            header = stripped[stmt_start:i].strip()
            cleaned_hdr = re.sub(
                r"\s+", " ", " ".join(_clean_preprocessor_lines(header))
            ).strip()
            # Step into namespace / extern blocks so helpers and out-of-line methods are seen
            if re.match(r"^(?:inline\s+)?namespace\b", cleaned_hdr) or re.match(
                r"^extern\b", cleaned_hdr
            ):
                i += 1
                stmt_start = i
                continue
            end_b = _find_matching_brace(stripped, i)
            if _is_ctor_member_init_brace(header):
                i = end_b + 1
                continue
            if not _offset_disabled(stmt_start):
                non_qobj_type = _extract_non_qobject_type_name(header)
                if non_qobj_type is not None:
                    _scan_non_qobject_type_body(
                        non_qobj_type,
                        i + 1,
                        end_b,
                        stripped,
                        line_starts,
                        ifdef_map,
                        all_qobject_open_braces,
                        helper_bodies,
                        raii_type_names,
                    )
                else:
                    brace_body = stripped[i : end_b + 1]
                    lam_name = _extract_lambda_var_ident(header)
                    if lam_name is not None:
                        helper_bodies.setdefault(lam_name, []).append(brace_body)
                    else:
                        fn_ident = _extract_function_ident(header)
                        if fn_ident is not None:
                            def_cls, def_name = fn_ident
                            if def_cls and (def_cls, def_name) in slot_by_key:
                                rec = slot_by_key[(def_cls, def_name)]
                                slot_bodies.setdefault((def_cls, def_name), []).append(brace_body)
                                if any(pat.search(brace_body) for pat in FAULT_INJECTION_PATTERNS):
                                    rec.contains_fault_injection = True
                                raw_def = raw[stmt_start : end_b + 1]
                                extra_oracles = set(
                                    re.findall(r"\b((?:verify|make)_[A-Za-z0-9_]+\.py)\b", raw_def)
                                )
                                if extra_oracles:
                                    rec.python_oracles = sorted(set(rec.python_oracles) | extra_oracles)
                            elif def_name != "main":
                                ctor_init = _split_ctor_initializer_header(header)
                                body_text = (
                                    f"{ctor_init} {brace_body}" if ctor_init else brace_body
                                )
                                helper_bodies.setdefault(def_name, []).append(body_text)
                                if def_cls and def_cls == def_name:
                                    raii_type_names.add(def_cls)
            i = end_b + 1
            while i < n and stripped[i] in " \t\r\n":
                i += 1
            if i < n and stripped[i] == ";":
                i += 1
            stmt_start = i
            continue
        if ch in (";", "}"):
            i += 1
            stmt_start = i
            continue
        i += 1

    # Extract call graphs and identifier sets for both intra-file and cross-file taint propagation.
    call_re = re.compile(r"\b([A-Za-z_]\w*)\s*\(")
    ident_re = re.compile(r"\b([A-Za-z_]\w*)\b")

    direct_fault_helpers: set[str] = set()
    for h_name, bodies in helper_bodies.items():
        if any(pat.search(b) for b in bodies for pat in FAULT_INJECTION_PATTERNS):
            direct_fault_helpers.add(h_name)
        called = {
            callee
            for b in bodies
            for callee in call_re.findall(b)
            if callee != h_name and callee not in _NON_FUNC_KEYWORDS
        }
        if called:
            info.helper_callees[h_name] = called
        idents = {
            tok
            for b in bodies
            for tok in ident_re.findall(b)
            if tok != h_name and tok not in _CPP_DECL_KEYWORDS
        }
        if idents:
            info.helper_idents[h_name] = idents

    for key, bodies in slot_bodies.items():
        called = {
            callee
            for b in bodies
            for callee in call_re.findall(b)
            if callee != key[1] and callee not in _NON_FUNC_KEYWORDS
        }
        if called:
            info.slot_callees[key] = called
        idents = {
            tok
            for b in bodies
            for tok in ident_re.findall(b)
            if tok != key[1] and tok not in _CPP_DECL_KEYWORDS
        }
        if idents:
            info.slot_idents[key] = idents

    info.helper_direct_faults = direct_fault_helpers
    info.raii_type_names = raii_type_names

    # Propagate transitive intra-file fault taint from helpers (and fault slots) to callers.
    tainted_funcs: set[str] = set(direct_fault_helpers)
    for (cls_name, s_name), rec in slot_by_key.items():
        if rec.contains_fault_injection:
            tainted_funcs.add(s_name)

    if tainted_funcs:
        all_func_names = set(helper_bodies) | {rec.name for rec in info.slots}
        changed = True
        while changed:
            changed = False
            tainted_raii = tainted_funcs & raii_type_names
            for h_name in helper_bodies:
                if h_name in tainted_funcs:
                    continue
                callees = info.helper_callees.get(h_name, set()) & all_func_names
                if (callees & tainted_funcs) or (
                    tainted_raii and (info.helper_idents.get(h_name, set()) & tainted_raii)
                ):
                    tainted_funcs.add(h_name)
                    changed = True
            for key, rec in slot_by_key.items():
                if rec.contains_fault_injection:
                    continue
                callees = info.slot_callees.get(key, set()) & all_func_names
                if (callees & tainted_funcs) or (
                    tainted_raii and (info.slot_idents.get(key, set()) & tainted_raii)
                ):
                    rec.contains_fault_injection = True
                    tainted_funcs.add(rec.name)
                    changed = True

    return info


def _record_slot_if_member_function(
    info: CppTestFileInfo,
    cls_name: str,
    header: str,
    stmt_start: int,
    member_end: int,
    raw: str,
    stripped: str,
    line_starts: list[int],
    ifdef_map: list[list[str]],
) -> SlotRecord | None:
    # Clean preprocessor lines that may precede the signature inside stmt_start..open_brace
    cleaned_lines = _clean_preprocessor_lines(header)
    sig = re.sub(r"\s+", " ", " ".join(cleaned_lines)).strip()
    if not sig:
        return None
    # Skip nested class/struct/enum/using/typedef/friend declarations
    if re.match(r"^(?:class|struct|enum|union|using|typedef|friend)\b", sig):
        return None

    # Strip C++11/20 attributes (e.g. [[maybe_unused]]) for signature parsing
    sig_no_attr = re.sub(r"\[\[(?:(?!\]\]).)*\]\]", " ", sig)
    sig_no_attr = re.sub(r"\s+", " ", sig_no_attr).strip()

    qual_pat = r"(?:(?:const|override|final|noexcept(?:\s*\([^()]*\))?)\s*)*"
    m_trailing = re.match(
        rf"^(?P<prefix>(?:(?:inline|virtual|Q_SLOT|static)\s+)*)auto\s+"
        rf"(?P<name>[A-Za-z_]\w*)\s*\((?P<params>[^)]*)\)\s*{qual_pat}->\s*(?P<ret>.+?)$",
        sig_no_attr,
    )
    if m_trailing:
        prefix = m_trailing.group("prefix").strip()
        ret = (prefix + " " if prefix else "") + m_trailing.group("ret").strip()
        name = m_trailing.group("name")
        params = m_trailing.group("params").strip()
    else:
        m_fn = re.match(
            rf"^(?P<ret>.+?)\b(?P<name>[A-Za-z_]\w*)\s*\((?P<params>[^)]*)\)\s*(?P<quals>{qual_pat})$",
            sig_no_attr,
        )
        if not m_fn:
            return None
        ret = m_fn.group("ret").strip()
        name = m_fn.group("name")
        params = m_fn.group("params").strip()

    # Locate exact line of the function name token in comment-stripped text (allowing spaces before '(')
    m_name_off = re.search(
        rf"\b{re.escape(name)}\s*\(", stripped[stmt_start : member_end + 1]
    )
    name_offset = stmt_start + m_name_off.start() if m_name_off else stmt_start
    start_line = _line_of_offset(line_starts, name_offset)
    end_line = _line_of_offset(line_starts, member_end)

    # Record active #if/#ifdef guards around the slot declaration and exclude #if 0 / #if false
    guards = list(ifdef_map[start_line]) if start_line < len(ifdef_map) else []
    if _has_disabled_guard(guards):
        return None

    # Qt MOC / QTest does NOT execute static slots; only non-static void() slots qualify.
    is_void_zero_arg = (
        re.sub(r"\b(?:inline|virtual|Q_SLOT)\b", "", ret).strip() == "void"
        and params in ("", "void")
    )
    if not is_void_zero_arg:
        kind = "non_qtest_helper"
    elif name in LIFECYCLE_SLOTS:
        kind = "lifecycle"
    elif name.endswith("_data"):
        kind = "data_helper"
    else:
        kind = "test_slot"

    # Run fault-injection detection against comment/string-stripped code (avoiding
    # comment false positives), while scanning raw code for Python oracle filenames.
    stripped_body = stripped[stmt_start : member_end + 1]
    raw_body = raw[stmt_start : member_end + 1]
    has_fault = any(pat.search(stripped_body) for pat in FAULT_INJECTION_PATTERNS)
    oracles = sorted(
        set(re.findall(r"\b((?:verify|make)_[A-Za-z0-9_]+\.py)\b", raw_body))
    )

    rec = SlotRecord(
        test_class=cls_name,
        name=name,
        kind=kind,
        line=start_line,
        end_line=end_line,
        signature=sig,
        ifdef_guards=guards,
        contains_fault_injection=has_fault,
        python_oracles=oracles,
    )
    info.slots.append(rec)
    return rec


def _strip_cmake_comments(text: str) -> str:
    lines: list[str] = []
    for line in text.splitlines():
        out: list[str] = []
        in_quote = False
        i = 0
        while i < len(line):
            c = line[i]
            if c == "\\" and in_quote and i + 1 < len(line):
                out.append(c)
                out.append(line[i + 1])
                i += 2
                continue
            if c == '"':
                in_quote = not in_quote
                out.append(c)
                i += 1
                continue
            if c == "#" and not in_quote:
                break
            out.append(c)
            i += 1
        lines.append("".join(out))
    return "\n".join(lines)


def _tokenize_cmake_args(arg_text: str) -> list[str]:
    tokens: list[str] = []
    i = 0
    n = len(arg_text)
    while i < n:
        while i < n and arg_text[i] in " \t\r\n":
            i += 1
        if i >= n:
            break
        if arg_text[i] == '"':
            i += 1
            buf: list[str] = []
            while i < n:
                if arg_text[i] == "\\" and i + 1 < n:
                    buf.append(arg_text[i + 1])
                    i += 2
                    continue
                if arg_text[i] == '"':
                    i += 1
                    break
                buf.append(arg_text[i])
                i += 1
            tokens.append("".join(buf))
        else:
            start = i
            while i < n and arg_text[i] not in " \t\r\n":
                i += 1
            tokens.append(arg_text[start:i])
    return tokens


def _extract_cmake_calls(text: str) -> list[tuple[str, list[str], int]]:
    """Extract top-level CMake calls, skipping function()/macro() definitions."""
    cleaned = _strip_cmake_comments(text)
    calls: list[tuple[str, list[str], int]] = []
    n = len(cleaned)
    i = 0
    in_function = 0
    line_starts = [0]
    for idx, ch in enumerate(cleaned):
        if ch == "\n":
            line_starts.append(idx + 1)

    call_re = re.compile(r"\b([A-Za-z_][A-Za-z0-9_]*)\s*\(")
    while i < n:
        m = call_re.search(cleaned, i)
        if not m:
            break
        name = m.group(1)
        open_p = m.end() - 1
        # Find matching ')' respecting quoted strings
        depth = 0
        in_quote = False
        j = open_p
        while j < n:
            c = cleaned[j]
            if c == "\\" and in_quote and j + 1 < n:
                j += 2
                continue
            if c == '"':
                in_quote = not in_quote
            elif not in_quote:
                if c == "(":
                    depth += 1
                elif c == ")":
                    depth -= 1
                    if depth == 0:
                        break
            j += 1
        args = _tokenize_cmake_args(cleaned[open_p + 1 : j])
        lname = name.lower()
        if lname in ("function", "macro"):
            in_function += 1
        elif lname in ("endfunction", "endmacro"):
            in_function = max(0, in_function - 1)
        elif in_function == 0:
            line_no = _line_of_offset(line_starts, m.start())
            calls.append((lname, args, line_no))
        i = j + 1
    return calls


def _extract_cmake_function_calls(
    text: str,
) -> dict[str, list[tuple[str, list[str], int]]]:
    """Extract calls inside each top-level CMake function()/macro() after stripping comments."""
    cleaned = _strip_cmake_comments(text)
    functions: dict[str, list[tuple[str, list[str], int]]] = {}
    n = len(cleaned)
    i = 0
    current_fn: str | None = None
    fn_depth = 0
    line_starts = [0]
    for idx, ch in enumerate(cleaned):
        if ch == "\n":
            line_starts.append(idx + 1)

    call_re = re.compile(r"\b([A-Za-z_][A-Za-z0-9_]*)\s*\(")
    while i < n:
        m = call_re.search(cleaned, i)
        if not m:
            break
        name = m.group(1)
        open_p = m.end() - 1
        depth = 0
        in_quote = False
        j = open_p
        while j < n:
            c = cleaned[j]
            if c == "\\" and in_quote and j + 1 < n:
                j += 2
                continue
            if c == '"':
                in_quote = not in_quote
            elif not in_quote:
                if c == "(":
                    depth += 1
                elif c == ")":
                    depth -= 1
                    if depth == 0:
                        break
            j += 1
        args = _tokenize_cmake_args(cleaned[open_p + 1 : j])
        lname = name.lower()
        if lname in ("function", "macro"):
            if fn_depth == 0 and args:
                current_fn = args[0].lower()
                functions.setdefault(current_fn, [])
            fn_depth += 1
        elif lname in ("endfunction", "endmacro"):
            fn_depth = max(0, fn_depth - 1)
            if fn_depth == 0:
                current_fn = None
        elif current_fn is not None:
            line_no = _line_of_offset(line_starts, m.start())
            functions[current_fn].append((lname, args, line_no))
        i = j + 1
    return functions


def _split_top_level_cmake_op(expr: str, kw: str) -> list[str]:
    parts: list[str] = []
    depth = 0
    in_quote = False
    start = 0
    i = 0
    n = len(expr)
    kw_u = kw.upper()
    kw_len = len(kw_u)
    while i < n:
        ch = expr[i]
        if ch == "\\" and in_quote and i + 1 < n:
            i += 2
            continue
        if ch == '"':
            in_quote = not in_quote
            i += 1
            continue
        if not in_quote:
            if ch == "(":
                depth += 1
                i += 1
                continue
            if ch == ")":
                depth = max(0, depth - 1)
                i += 1
                continue
            if depth == 0 and expr[i : i + kw_len].upper() == kw_u:
                prev_ok = i == 0 or expr[i - 1] in " \t\r\n)"
                next_pos = i + kw_len
                next_ok = next_pos == n or expr[next_pos] in " \t\r\n("
                if prev_ok and next_ok:
                    parts.append(expr[start:i].strip())
                    i = next_pos
                    start = i
                    continue
        i += 1
    parts.append(expr[start:].strip())
    return parts


def _eval_cmake_cond_state(
    cond: str,
    variables: dict[str, list[str]] | None = None,
    options: dict[str, bool] | None = None,
) -> str | None:
    """Evaluate a CMake if() condition into TRUE, TRUE_OPTION, FALSE_HARD, FALSE_OPTION, or None."""
    s = _unwrap_outer_parens(cond)
    if s == "":
        return "FALSE_HARD"

    or_parts = _split_top_level_cmake_op(s, "OR")
    if len(or_parts) > 1:
        vals = [_eval_cmake_cond_state(p, variables, options) for p in or_parts]
        if any(v == "TRUE" for v in vals):
            return "TRUE"
        if any(v == "TRUE_OPTION" for v in vals):
            return "TRUE_OPTION"
        if all(v == "FALSE_HARD" for v in vals):
            return "FALSE_HARD"
        if all(v in ("FALSE_HARD", "FALSE_OPTION") for v in vals):
            return "FALSE_OPTION"
        return None

    and_parts = _split_top_level_cmake_op(s, "AND")
    if len(and_parts) > 1:
        vals = [_eval_cmake_cond_state(p, variables, options) for p in and_parts]
        if any(v == "FALSE_HARD" for v in vals):
            return "FALSE_HARD"
        if any(v == "FALSE_OPTION" for v in vals):
            return "FALSE_OPTION"
        if all(v == "TRUE" for v in vals):
            return "TRUE"
        if all(v in ("TRUE", "TRUE_OPTION") for v in vals):
            return "TRUE_OPTION"
        return None

    m_not = re.match(r"^NOT(?:\s+|\s*(?=\())(.+)$", s, re.IGNORECASE)
    if m_not:
        inner = _eval_cmake_cond_state(m_not.group(1), variables, options)
        return {
            "TRUE": "FALSE_HARD",
            "TRUE_OPTION": "FALSE_OPTION",
            "FALSE_HARD": "TRUE",
            "FALSE_OPTION": "TRUE_OPTION",
            None: None,
        }[inner]

    if len(s) >= 2 and s[0] == '"' and s[-1] == '"' and '"' not in s[1:-1]:
        s = s[1:-1]
        if s == "":
            return "FALSE_HARD"

    upper = s.upper()
    if upper in ("0", "OFF", "NO", "FALSE", "N", "IGNORE", "NOTFOUND") or upper.endswith(
        "-NOTFOUND"
    ):
        return "FALSE_HARD"
    if upper in ("1", "ON", "YES", "TRUE", "Y"):
        return "TRUE"
    if re.fullmatch(r"[+-]?(?:\d+(?:\.\d*)?|\.\d+)", s):
        return "TRUE" if float(s) != 0.0 else "FALSE_HARD"

    if re.fullmatch(r"[A-Za-z_][A-Za-z0-9_]*", s):
        if s == "LM_TEST_DICTIONARY_EXTENSION":
            return None
        if variables is not None and s in variables:
            joined = ";".join(variables[s])
            if "$" in joined:
                return None
            if joined == "":
                return "FALSE_HARD"
            j_upper = joined.upper()
            if j_upper in ("0", "OFF", "NO", "FALSE", "N", "IGNORE", "NOTFOUND") or j_upper.endswith(
                "-NOTFOUND"
            ):
                return "FALSE_HARD"
            if re.fullmatch(r"[+-]?(?:\d+(?:\.\d*)?|\.\d+)", joined):
                return "TRUE" if float(joined) != 0.0 else "FALSE_HARD"
            return "TRUE"
        if options is not None and s in options:
            return "TRUE_OPTION" if options[s] else "FALSE_OPTION"
    return None


def _eval_cmake_const_cond(
    cond: str,
    variables: dict[str, list[str]] | None = None,
    options: dict[str, bool] | None = None,
) -> bool | None:
    """Evaluate a CMake if() condition against constants and known variables/options."""
    state = _eval_cmake_cond_state(cond, variables, options)
    if state in ("TRUE", "TRUE_OPTION"):
        return True
    if state in ("FALSE_HARD", "FALSE_OPTION"):
        return False
    return None


def _update_cmake_cond_stack(
    cond_stack: list[tuple[str, bool, bool, str | None]],
    cmd: str,
    args: list[str],
    min_depth: int = 0,
    variables: dict[str, list[str]] | None = None,
    options: dict[str, bool] | None = None,
) -> bool:
    """Update cond_stack for if/elseif/else/endif. Return True if cmd was a branch directive."""
    if cmd == "if":
        expr = " ".join(args)
        cond_stack.append(
            (expr, False, False, _eval_cmake_cond_state(expr, variables, options))
        )
        return True
    if cmd == "elseif":
        if len(cond_stack) > min_depth:
            _prev_cond, prev_hard_taken, prev_opt_taken, prev_st = cond_stack[-1]
            now_hard_taken = prev_hard_taken or (prev_st == "TRUE")
            now_opt_taken = prev_opt_taken or (prev_st == "TRUE_OPTION")
            if now_hard_taken:
                cond_stack[-1] = ("FALSE", True, now_opt_taken, "FALSE_HARD")
            else:
                expr = " ".join(args)
                st = _eval_cmake_cond_state(expr, variables, options)
                if now_opt_taken and st != "FALSE_HARD":
                    cond_stack[-1] = (expr, False, True, "FALSE_OPTION")
                else:
                    cond_stack[-1] = (expr, False, now_opt_taken, st)
        return True
    if cmd == "else":
        if len(cond_stack) > min_depth:
            prev_cond, prev_hard_taken, prev_opt_taken, prev_st = cond_stack[-1]
            now_hard_taken = prev_hard_taken or (prev_st == "TRUE")
            now_opt_taken = prev_opt_taken or (prev_st == "TRUE_OPTION")
            if now_hard_taken:
                cond_stack[-1] = ("FALSE", True, now_opt_taken, "FALSE_HARD")
            elif now_opt_taken:
                cond_stack[-1] = (f"NOT({prev_cond})", False, True, "FALSE_OPTION")
            else:
                else_st = {
                    "FALSE_HARD": "TRUE",
                    "FALSE_OPTION": "TRUE_OPTION",
                }.get(prev_st)
                cond_stack[-1] = (f"NOT({prev_cond})", False, False, else_st)
        return True
    if cmd == "endif":
        if len(cond_stack) > min_depth:
            cond_stack.pop()
        return True
    return False


def _is_dead_cmake_stack(cond_stack: list[tuple[str, bool, bool, str | None]]) -> bool:
    return any(st == "FALSE_HARD" for _cond, _ht, _ot, st in cond_stack)


_NON_WAYLAND_MODES = frozenset({"PURE", "OFFSCREEN_PRIVATE", "WORKER_PRIVATE"})


def _is_non_wayland_mode_atom(atom: str) -> bool:
    s = _unwrap_outer_parens(atom)
    m = re.fullmatch(
        r'(?:"?\$\{ARG_MODE\}"?|"?ARG_MODE"?)\s+STREQUAL\s+"?([A-Z_]+)"?'
        r'|"?([A-Z_]+)"?\s+STREQUAL\s+(?:"?\$\{ARG_MODE\}"?|"?ARG_MODE"?)',
        s,
    )
    if not m:
        return False
    return (m.group(1) or m.group(2)) in _NON_WAYLAND_MODES


def _is_provably_non_wayland_only_guard(cond: str) -> bool:
    """Return True only when cond is provably false for GUI_PRIVATE and NATIVE_IME_PRIVATE."""
    s = _unwrap_outer_parens(cond)
    if not s:
        return False
    if re.search(r"\bNOT\b", s, re.IGNORECASE) or s.upper().startswith("NOT("):
        return False
    or_parts = _split_top_level_cmake_op(s, "OR")
    if len(or_parts) > 1:
        return all(_is_provably_non_wayland_only_guard(p) for p in or_parts)
    and_parts = _split_top_level_cmake_op(s, "AND")
    if len(and_parts) > 1:
        return any(_is_provably_non_wayland_only_guard(p) for p in and_parts)
    return _is_non_wayland_mode_atom(s)


def validate_lm_test_helpers_cmake(root: Path = ROOT) -> tuple[list[str], dict[str, bool]]:
    """Audit comment-stripped tests/cmake/LmTestHelpers.cmake active logic."""
    caps = {
        "exists": False,
        "sets_wayland_processors_4": False,
        "sets_wayland_resource_lock": False,
        "enforces_must_serial": False,
        "enforces_exclusive_native_ime": False,
        "wires_launchers": False,
        "passes_suite_name": False,
        "sets_legacy_labels": False,
        "enforces_gui_isolation_on_pure": False,
    }
    errors: list[str] = []
    helpers_path = root / "tests" / "cmake" / "LmTestHelpers.cmake"
    if not helpers_path.is_file():
        return [f"Missing CMake test helper: {helpers_path}"], caps
    caps["exists"] = True

    raw_text = helpers_path.read_text(encoding="utf-8")
    fns = _extract_cmake_function_calls(raw_text)
    reg_calls = fns.get("lm_register_ctest", [])
    add_calls = fns.get("lm_add_test_executable", [])

    if not reg_calls:
        errors.append("LmTestHelpers.cmake: missing active function(lm_register_ctest)")
        return errors, caps

    cond_stack: list[tuple[str, bool, bool, str | None]] = []
    seen_launchers: set[str] = set()
    seen_labels: set[str] = set()
    passed_suite_name = False
    reads_gui_isolation = False
    enforces_pure_gui_guard = False
    wayland_processors: str | None = None
    wayland_resource_lock: str | None = None

    for cmd, args, _line_no in reg_calls:
        if _update_cmake_cond_stack(cond_stack, cmd, args):
            continue
        if _is_dead_cmake_stack(cond_stack):
            continue

        active_conds = [c for c, _, _, _ in cond_stack]
        non_true_conds = [
            c for c, _, _, st in cond_stack if st not in ("TRUE", "TRUE_OPTION")
        ]
        in_wayland_guard = any(
            "GUI_PRIVATE" in c
            and "NATIVE_IME_PRIVATE" in c
            and not c.startswith("NOT(")
            and not re.search(r"\bNOT\b", c, re.IGNORECASE)
            for c in active_conds
        )
        can_satisfy_wayland = (not non_true_conds) or (
            len(non_true_conds) == 1 and in_wayland_guard
        )
        provably_non_wayland_only = any(
            _is_provably_non_wayland_only_guard(c) for c in non_true_conds
        )
        in_not_must_serial = any(
            "NOT" in c and "MUST_SERIAL" in c and not c.startswith("NOT(")
            for c in active_conds
        )
        in_native_guard = any(
            "NATIVE_IME_PRIVATE" in c
            and "GUI_PRIVATE" not in c
            and not c.startswith("NOT(")
            for c in active_conds
        )
        in_not_exclusive_native_name = any(
            "NOT" in c
            and "architecture-native-fcitx-isolated" in c
            and not c.startswith("NOT(")
            for c in active_conds
        )
        in_pure_guard = any(
            "PURE" in c and "NOT" not in c.split("PURE")[0] and not c.startswith("NOT(")
            for c in active_conds
        )

        if cmd == "get_target_property" and "LM_REQUIRES_GUI_ISOLATION" in args and in_pure_guard:
            reads_gui_isolation = True

        if (
            cmd == "set_tests_properties"
            and "PROPERTIES" in args
            and not provably_non_wayland_only
        ):
            props = args[args.index("PROPERTIES") + 1 :]
            for idx in range(0, len(props) - 1, 2):
                k, v = props[idx], props[idx + 1]
                if k == "PROCESSORS":
                    if can_satisfy_wayland:
                        wayland_processors = v
                    elif v != "4":
                        wayland_processors = None
                if k == "RESOURCE_LOCK":
                    if can_satisfy_wayland:
                        wayland_resource_lock = v
                    elif v != "lm_wayland_session":
                        wayland_resource_lock = None

        if (
            cmd == "set_property"
            and len(args) >= 4
            and args[0] == "TEST"
            and "PROPERTY" in args
            and not provably_non_wayland_only
        ):
            p_idx = args.index("PROPERTY")
            append_mode = (
                "APPEND" in args[:p_idx] or "APPEND_STRING" in args[:p_idx]
            )
            if p_idx + 1 < len(args):
                prop_name = args[p_idx + 1]
                prop_vals = args[p_idx + 2 :]
                prop_joined = ";".join(prop_vals) if prop_vals else ""
                if prop_name == "PROCESSORS":
                    if append_mode:
                        if prop_vals:
                            wayland_processors = (
                                f"{wayland_processors};{prop_joined}"
                                if (can_satisfy_wayland and wayland_processors)
                                else (prop_joined if can_satisfy_wayland else None)
                            )
                    elif can_satisfy_wayland:
                        wayland_processors = prop_joined
                    elif prop_joined != "4":
                        wayland_processors = None
                if prop_name == "RESOURCE_LOCK":
                    if append_mode:
                        if prop_vals:
                            wayland_resource_lock = (
                                f"{wayland_resource_lock};{prop_joined}"
                                if (can_satisfy_wayland and wayland_resource_lock)
                                else (prop_joined if can_satisfy_wayland else None)
                            )
                    elif can_satisfy_wayland:
                        wayland_resource_lock = prop_joined
                    elif prop_joined != "lm_wayland_session":
                        wayland_resource_lock = None

        if cmd == "message" and args and args[0] == "FATAL_ERROR":
            if in_wayland_guard and in_not_must_serial:
                caps["enforces_must_serial"] = True
            if in_native_guard and in_not_exclusive_native_name:
                caps["enforces_exclusive_native_ime"] = True
            if in_pure_guard and any("PURE" in a for a in args[1:]):
                if any(
                    "LM_REQUIRES_GUI_ISOLATION" in c or "_target_requires_gui" in c
                    for c in active_conds
                ):
                    enforces_pure_gui_guard = True

        if cmd == "list" and len(args) >= 3 and args[0] == "APPEND":
            for tok in args[2:]:
                if tok in ("${LM_OFFSCREEN_LAUNCHER}", "${LM_GUI_ONLY_LAUNCHER}", "${LM_FCITX_LAUNCHER}"):
                    seen_launchers.add(tok)
                if tok == "--suite-name":
                    passed_suite_name = True
                if tok in ("gui-private-no-ime", "ime-native-isolated", "offscreen-private"):
                    seen_labels.add(tok)

    caps["sets_wayland_processors_4"] = wayland_processors == "4"
    caps["sets_wayland_resource_lock"] = wayland_resource_lock == "lm_wayland_session"

    tags_gui_isolation = False
    add_cond_stack: list[tuple[str, bool, bool, str | None]] = []
    for cmd, args, _line_no in add_calls:
        if _update_cmake_cond_stack(add_cond_stack, cmd, args):
            continue
        if _is_dead_cmake_stack(add_cond_stack):
            continue
        if cmd == "set_target_properties" and "LM_REQUIRES_GUI_ISOLATION" in args and "TRUE" in args:
            tags_gui_isolation = True

    caps["wires_launchers"] = seen_launchers == {
        "${LM_OFFSCREEN_LAUNCHER}",
        "${LM_GUI_ONLY_LAUNCHER}",
        "${LM_FCITX_LAUNCHER}",
    }
    caps["passes_suite_name"] = passed_suite_name
    caps["sets_legacy_labels"] = seen_labels == {
        "gui-private-no-ime",
        "ime-native-isolated",
        "offscreen-private",
    }
    caps["enforces_gui_isolation_on_pure"] = (
        tags_gui_isolation and reads_gui_isolation and enforces_pure_gui_guard
    )

    if not caps["sets_wayland_processors_4"]:
        errors.append(
            "LmTestHelpers.cmake: active GUI_PRIVATE/NATIVE_IME_PRIVATE branch must set PROCESSORS 4"
        )
    if not caps["sets_wayland_resource_lock"]:
        errors.append(
            "LmTestHelpers.cmake: active GUI_PRIVATE/NATIVE_IME_PRIVATE branch must set RESOURCE_LOCK lm_wayland_session"
        )
    if not caps["enforces_must_serial"]:
        errors.append(
            "LmTestHelpers.cmake: active GUI_PRIVATE/NATIVE_IME_PRIVATE branch must enforce MUST_SERIAL"
        )
    if not caps["enforces_exclusive_native_ime"]:
        errors.append(
            "LmTestHelpers.cmake: active NATIVE_IME_PRIVATE branch must restrict to architecture-native-fcitx-isolated"
        )
    if not caps["wires_launchers"]:
        errors.append(
            f"LmTestHelpers.cmake: missing active launcher wiring (found {sorted(seen_launchers)})"
        )
    if not caps["passes_suite_name"]:
        errors.append("LmTestHelpers.cmake: active launcher wiring must pass --suite-name")
    if not caps["sets_legacy_labels"]:
        errors.append(
            f"LmTestHelpers.cmake: missing active legacy isolation labels (found {sorted(seen_labels)})"
        )
    if not caps["enforces_gui_isolation_on_pure"]:
        errors.append(
            "LmTestHelpers.cmake: must tag NEEDS_QML/QGui targets with LM_REQUIRES_GUI_ISOLATION and reject MODE PURE"
        )

    return errors, caps


def _expand_cmake_vars(
    tokens: list[str],
    variables: dict[str, list[str]],
    _seen: frozenset[str] = frozenset(),
) -> list[str]:
    expanded: list[str] = []
    var_ref_re = re.compile(r"\$\{([A-Za-z0-9_]+)\}")
    for tok in tokens:
        m_var = re.fullmatch(r"\$\{([A-Za-z0-9_]+)\}", tok)
        if m_var:
            var_name = m_var.group(1)
            if var_name in variables and var_name not in _seen:
                expanded.extend(
                    _expand_cmake_vars(variables[var_name], variables, _seen | {var_name})
                )
                continue
            expanded.append(tok)
            continue

        resolved = tok
        if "${" in resolved:
            def _sub_var(match: re.Match[str]) -> str:
                vname = match.group(1)
                if vname in variables and vname not in _seen:
                    vals = _expand_cmake_vars(variables[vname], variables, _seen | {vname})
                    return ";".join(vals)
                return match.group(0)

            resolved = var_ref_re.sub(_sub_var, resolved)

        if ";" in resolved:
            for item in resolved.split(";"):
                if item:
                    expanded.append(item)
        elif resolved:
            expanded.append(resolved)
    return expanded


def _expand_cmake_single(val: str | None, variables: dict[str, list[str]]) -> str | None:
    if val is None:
        return None
    parts = _expand_cmake_vars([val], variables)
    return parts[0] if parts else val


def _resolve_cmake_source_path(
    rel_dir: Path,
    src: str,
    root_resolved: Path | None = None,
    cmake_path: Path | None = None,
) -> str | None:
    src = src.replace("\\", "/")
    root_base = root_resolved if root_resolved is not None else ROOT.resolve()
    rel_posix = rel_dir.as_posix()

    if src.startswith("${PROJECT_SOURCE_DIR}/"):
        rest = src[len("${PROJECT_SOURCE_DIR}/") :].lstrip("/")
        if "$" in rest:
            return None
        base_rel = ""
    elif src.startswith("${CMAKE_SOURCE_DIR}/"):
        rest = src[len("${CMAKE_SOURCE_DIR}/") :].lstrip("/")
        if "$" in rest:
            return None
        base_rel = ""
    elif src.startswith("${CMAKE_CURRENT_SOURCE_DIR}/"):
        rest = src[len("${CMAKE_CURRENT_SOURCE_DIR}/") :].lstrip("/")
        if "$" in rest:
            return None
        base_rel = "" if rel_posix in ("", ".") else rel_posix
    elif src.startswith("${CMAKE_CURRENT_LIST_DIR}/"):
        rest = src[len("${CMAKE_CURRENT_LIST_DIR}/") :].lstrip("/")
        if "$" in rest:
            return None
        if cmake_path is not None:
            try:
                list_dir_rel = cmake_path.parent.resolve().relative_to(root_base).as_posix()
            except ValueError:
                return None
            base_rel = "" if list_dir_rel in ("", ".") else list_dir_rel
        else:
            base_rel = "" if rel_posix in ("", ".") else rel_posix
    else:
        if "$" in src:
            return None
        if src.startswith("/"):
            try:
                resolved_abs = Path(src).resolve()
            except OSError:
                return None
            if not resolved_abs.is_relative_to(root_base):
                return None
            return resolved_abs.relative_to(root_base).as_posix()
        rest = src
        base_rel = "" if rel_posix in ("", ".") else rel_posix

    joined = f"{base_rel}/{rest}" if base_rel else rest
    normed = posixpath.normpath(joined)
    if normed in ("", ".", "..") or normed.startswith("../"):
        return None
    try:
        resolved = (root_base / normed).resolve()
    except OSError:
        return None
    if not resolved.is_relative_to(root_base):
        return None
    return resolved.relative_to(root_base).as_posix()


def _resolve_cmake_include_path(
    raw_arg: str, root_resolved: Path, rel_dir: Path, cmake_path: Path
) -> Path | None:
    if raw_arg.startswith("${PROJECT_SOURCE_DIR}/"):
        rest = raw_arg[len("${PROJECT_SOURCE_DIR}/") :]
        candidate = root_resolved / rest
    elif raw_arg.startswith("${CMAKE_SOURCE_DIR}/"):
        rest = raw_arg[len("${CMAKE_SOURCE_DIR}/") :]
        candidate = root_resolved / rest
    elif raw_arg.startswith("${CMAKE_CURRENT_SOURCE_DIR}/"):
        rest = raw_arg[len("${CMAKE_CURRENT_SOURCE_DIR}/") :]
        candidate = root_resolved / rel_dir / rest
    elif raw_arg.startswith("${CMAKE_CURRENT_LIST_DIR}/"):
        rest = raw_arg[len("${CMAKE_CURRENT_LIST_DIR}/") :]
        candidate = cmake_path.parent.resolve() / rest
    else:
        if "$" in raw_arg:
            return None
        candidate = root_resolved / rel_dir / raw_arg
    if "$" in candidate.as_posix():
        return None
    try:
        resolved = candidate.resolve()
    except OSError:
        return None
    if not resolved.is_relative_to(root_resolved) or not resolved.is_file():
        return None
    return resolved


def _resolve_cmake_subdir_file(
    raw_arg: str,
    root_resolved: Path,
    rel_dir: Path,
    cmake_path: Path | None = None,
) -> Path | None:
    if raw_arg.startswith("${PROJECT_SOURCE_DIR}/"):
        rest = raw_arg[len("${PROJECT_SOURCE_DIR}/") :]
        sub_dir = root_resolved / rest
    elif raw_arg.startswith("${CMAKE_SOURCE_DIR}/"):
        rest = raw_arg[len("${CMAKE_SOURCE_DIR}/") :]
        sub_dir = root_resolved / rest
    elif raw_arg.startswith("${CMAKE_CURRENT_SOURCE_DIR}/"):
        rest = raw_arg[len("${CMAKE_CURRENT_SOURCE_DIR}/") :]
        sub_dir = root_resolved / rel_dir / rest
    elif raw_arg.startswith("${CMAKE_CURRENT_LIST_DIR}/"):
        rest = raw_arg[len("${CMAKE_CURRENT_LIST_DIR}/") :]
        base = cmake_path.parent.resolve() if cmake_path is not None else (root_resolved / rel_dir)
        sub_dir = base / rest
    else:
        if "$" in raw_arg:
            return None
        sub_dir = root_resolved / rel_dir / raw_arg
    if "$" in sub_dir.as_posix():
        return None
    candidate = sub_dir / "CMakeLists.txt"
    try:
        resolved = candidate.resolve()
    except OSError:
        return None
    if not resolved.is_relative_to(root_resolved):
        return None
    return resolved


_CMAKE_SOURCE_SUFFIXES = (".cpp", ".cc", ".cxx", ".c", ".h", ".hpp", ".hh", ".hxx")
_QT_ADD_EXE_KEYWORDS = frozenset(
    {"WIN32", "MACOSX_BUNDLE", "MANUAL_FINALIZATION", "EXCLUDE_FROM_ALL"}
)
_ADD_EXE_SKIP_MODES = frozenset({"IMPORTED", "ALIAS"})
_TARGET_SOURCES_VISIBILITY = frozenset({"PRIVATE", "PUBLIC", "INTERFACE"})


def _parse_target_sources_args(tokens: list[str]) -> list[str]:
    """Extract source/header path tokens from target_sources(<target> ...) arguments."""
    items: list[str] = []
    state = "sources"
    i = 0
    n = len(tokens)
    while i < n:
        tok = tokens[i]
        if tok in _TARGET_SOURCES_VISIBILITY:
            state = "sources"
            i += 1
            continue
        if tok == "FILE_SET":
            state = "file_set_meta"
            i += 2
            continue
        if tok == "TYPE":
            state = "file_set_meta"
            i += 2
            continue
        if tok == "BASE_DIRS":
            state = "skip_dirs"
            i += 1
            continue
        if tok == "FILES":
            state = "sources"
            i += 1
            continue
        if state == "sources":
            items.append(tok)
        i += 1
    return items


def _extract_cmake_test_names(tokens: list[str]) -> list[str]:
    """Extract test names before PROPERTIES/PROPERTY, skipping DIRECTORY <dir> and APPEND flags."""
    names: list[str] = []
    i = 0
    while i < len(tokens):
        tok = tokens[i]
        if tok == "DIRECTORY":
            i += 2
            continue
        if tok in ("APPEND", "APPEND_STRING"):
            i += 1
            continue
        names.append(tok)
        i += 1
    return names


def parse_cmake_tests(root: Path = ROOT) -> tuple[dict[str, dict[str, Any]], dict[str, dict[str, Any]]]:
    """Parse live CMake executable targets and CTest registrations via inline CMake traversal."""
    root_resolved = root.resolve()
    _helper_errors, helper_caps = validate_lm_test_helpers_cmake(root)

    executables: dict[str, dict[str, Any]] = {}
    non_test_executables: dict[str, dict[str, Any]] = {}
    ctests: dict[str, dict[str, Any]] = {}
    translation_targets: set[str] = set()
    worker_deps: set[str] = set()
    target_links: dict[str, set[str]] = {}
    extra_target_sources: dict[str, list[str]] = {}
    extra_target_invalid_sources: dict[str, list[str]] = {}
    # CMake include(CTest) defines BUILD_TESTING ON by default; normal set() overrides option().
    options: dict[str, bool] = {"BUILD_TESTING": True}
    visited_files: set[Path] = set()
    visited_subdirs: set[Path] = set()
    dead_skipped_paths: set[Path] = set()
    active_stack: set[Path] = set()

    def _process_cmake_file(
        cmake_path: Path,
        rel_dir: Path,
        variables: dict[str, list[str]],
        inherited_conds: list[tuple[str, bool, bool, str | None]],
    ) -> None:
        resolved = cmake_path.resolve()
        if resolved in active_stack or not resolved.is_file():
            return
        active_stack.add(resolved)
        visited_files.add(resolved)
        opt_snapshots: list[tuple[int, dict[str, list[str]], dict[str, bool]]] = []
        try:
            calls = _extract_cmake_calls(resolved.read_text(encoding="utf-8"))
            cond_stack: list[tuple[str, bool, bool, str | None]] = list(inherited_conds)
            min_depth = len(inherited_conds)
            cmake_rel = resolved.relative_to(root_resolved).as_posix()
            list_dir_rel = resolved.parent.relative_to(root_resolved).as_posix()
            list_dir_token = (
                "${PROJECT_SOURCE_DIR}"
                if list_dir_rel in ("", ".")
                else f"${{PROJECT_SOURCE_DIR}}/{list_dir_rel}"
            )
            src_dir_rel = rel_dir.as_posix()
            src_dir_token = (
                "${PROJECT_SOURCE_DIR}"
                if src_dir_rel in ("", ".")
                else f"${{PROJECT_SOURCE_DIR}}/{src_dir_rel}"
            )

            def _subst_dir_vars(toks: list[str]) -> list[str]:
                return [
                    t.replace("${CMAKE_CURRENT_LIST_DIR}", list_dir_token).replace(
                        "${CMAKE_CURRENT_SOURCE_DIR}", src_dir_token
                    )
                    for t in toks
                ]

            for cmd, args, line_no in calls:
                if cmd in ("elseif", "else", "endif"):
                    if opt_snapshots and opt_snapshots[-1][0] == len(cond_stack):
                        _snap_depth, saved_vars, saved_opts = opt_snapshots.pop()
                        variables.clear()
                        variables.update({k: list(v) for k, v in saved_vars.items()})
                        options.clear()
                        options.update(saved_opts)

                if _update_cmake_cond_stack(
                    cond_stack,
                    cmd,
                    args,
                    min_depth=min_depth,
                    variables=variables,
                    options=options,
                ):
                    if (
                        cmd in ("if", "elseif", "else")
                        and not opt_snapshots
                        and len(cond_stack) > min_depth
                        and not _is_dead_cmake_stack(cond_stack)
                        and cond_stack[-1][3] == "FALSE_OPTION"
                    ):
                        opt_snapshots.append(
                            (
                                len(cond_stack),
                                {k: list(v) for k, v in variables.items()},
                                dict(options),
                            )
                        )
                    continue

                if _is_dead_cmake_stack(cond_stack):
                    if cmd == "add_subdirectory" and args:
                        sub_toks = _expand_cmake_vars(_subst_dir_vars([args[0]]), variables)
                        sub_raw = sub_toks[0] if sub_toks else args[0]
                        sub_cmake = _resolve_cmake_subdir_file(
                            sub_raw, root_resolved, rel_dir, cmake_path=resolved
                        )
                        if sub_cmake is not None:
                            dead_skipped_paths.add(sub_cmake)
                    continue

                non_const_guards = [
                    cond.strip()
                    for cond, _ht, _ot, st in cond_stack
                    if st not in ("TRUE", "TRUE_OPTION") and cond.strip() != "BUILD_TESTING"
                ]
                conditional_on: str | None = None
                if non_const_guards:
                    if all(
                        _unwrap_outer_parens(g) == "LM_TEST_DICTIONARY_EXTENSION"
                        for g in non_const_guards
                    ):
                        conditional_on = "LM_TEST_DICTIONARY_EXTENSION"
                    else:
                        conditional_on = " && ".join(non_const_guards)

                if cmd == "option" and args:
                    opt_name = args[0]
                    default_raw = args[2] if len(args) >= 3 else "OFF"
                    default_val = _eval_cmake_const_cond(default_raw)
                    options[opt_name] = default_val is True
                    continue

                if cmd == "unset" and args:
                    if "CACHE" not in args:
                        variables.pop(args[0], None)
                    continue

                if cmd == "include" and args:
                    inc_toks = _expand_cmake_vars(_subst_dir_vars([args[0]]), variables)
                    inc_raw = inc_toks[0] if inc_toks else args[0]
                    inc_path = _resolve_cmake_include_path(
                        inc_raw, root_resolved, rel_dir, resolved
                    )
                    if inc_path is not None:
                        _process_cmake_file(
                            inc_path,
                            rel_dir,
                            variables,
                            inherited_conds=list(cond_stack),
                        )
                    continue

                if cmd == "add_subdirectory" and args:
                    sub_toks = _expand_cmake_vars(_subst_dir_vars([args[0]]), variables)
                    sub_raw = sub_toks[0] if sub_toks else args[0]
                    sub_cmake = _resolve_cmake_subdir_file(
                        sub_raw, root_resolved, rel_dir, cmake_path=resolved
                    )
                    if (
                        sub_cmake is not None
                        and sub_cmake.is_file()
                        and sub_cmake not in visited_subdirs
                    ):
                        visited_subdirs.add(sub_cmake)
                        sub_rel_dir = sub_cmake.parent.relative_to(root_resolved)
                        _process_cmake_file(
                            sub_cmake,
                            sub_rel_dir,
                            {k: list(v) for k, v in variables.items()},
                            inherited_conds=list(cond_stack),
                        )
                    continue

                if cmd == "set" and args:
                    var_name = args[0]
                    if "CACHE" not in args and "PARENT_SCOPE" not in args:
                        variables[var_name] = _expand_cmake_vars(
                            _subst_dir_vars(args[1:]), variables
                        )
                    continue

                if cmd == "list" and len(args) >= 3 and args[0] == "APPEND":
                    variables.setdefault(args[1], []).extend(
                        _expand_cmake_vars(_subst_dir_vars(args[2:]), variables)
                    )
                    if args[1] == "LM_TRANSLATION_TARGETS":
                        translation_targets.update(args[2:])
                    continue

                if cmd == "add_dependencies" and len(args) >= 2:
                    if "lm-lok-worker" in args[1:]:
                        worker_deps.add(args[0])
                    continue

                if cmd == "target_link_libraries" and len(args) >= 2:
                    tgt = _expand_cmake_single(args[0], variables) or args[0]
                    expanded_libs = _expand_cmake_vars(args[1:], variables)
                    libs = [
                        lib
                        for lib in expanded_libs
                        if lib not in ("PRIVATE", "PUBLIC", "INTERFACE")
                    ]
                    target_links.setdefault(tgt, set()).update(libs)
                    continue

                if cmd == "target_sources" and len(args) >= 2:
                    tgt = _expand_cmake_single(args[0], variables) or args[0]
                    expanded_ts_args = _expand_cmake_vars(args[1:], variables)
                    for s in _parse_target_sources_args(expanded_ts_args):
                        res_src = _resolve_cmake_source_path(
                            rel_dir, s, root_resolved=root_resolved, cmake_path=resolved
                        )
                        if res_src is None:
                            inv_list = extra_target_invalid_sources.setdefault(tgt, [])
                            if s not in inv_list:
                                inv_list.append(s)
                        elif res_src.lower().endswith(_CMAKE_SOURCE_SUFFIXES):
                            src_list = extra_target_sources.setdefault(tgt, [])
                            if res_src not in src_list:
                                src_list.append(res_src)
                    continue

                if cmd in ("qt_add_executable", "add_executable") and len(args) >= 2:
                    target = _expand_cmake_single(args[0], variables) or args[0]
                    expanded_srcs = _expand_cmake_vars(args[1:], variables)
                    if cmd == "add_executable" and any(
                        tok in _ADD_EXE_SKIP_MODES for tok in expanded_srcs
                    ):
                        continue
                    srcs: list[str] = []
                    invalid_srcs: list[str] = []
                    for s in expanded_srcs:
                        if s in _QT_ADD_EXE_KEYWORDS:
                            continue
                        res_src = _resolve_cmake_source_path(
                            rel_dir, s, root_resolved=root_resolved, cmake_path=resolved
                        )
                        if res_src is None:
                            if s not in invalid_srcs:
                                invalid_srcs.append(s)
                        elif res_src.lower().endswith(_CMAKE_SOURCE_SUFFIXES):
                            if res_src not in srcs:
                                srcs.append(res_src)
                    exe_rec = {
                        "target": target,
                        "sources": srcs,
                        "invalid_sources": invalid_srcs,
                        "links": sorted(target_links.get(target, set())),
                        "cmake_file": cmake_rel,
                        "line": line_no,
                        "needs_qml": False,
                        "needs_translations": target in translation_targets,
                        "needs_worker": target in worker_deps,
                    }
                    if cmake_rel.startswith("tests/") or any(
                        s.startswith("tests/") for s in srcs
                    ):
                        executables[target] = exe_rec
                    else:
                        non_test_executables[target] = exe_rec
                    continue

                if cmd == "lm_add_test_executable" and len(args) >= 2:
                    target = _expand_cmake_single(args[0], variables) or args[0]
                    parsed = _parse_keyword_args(
                        args[1:],
                        flags={
                            "NEEDS_WORKER",
                            "NEEDS_QML",
                            "NEEDS_TRANSLATIONS",
                            "NEEDS_ORACLES",
                            "NEEDS_SOURCE_COMMIT",
                            "NO_BACKEND",
                        },
                        single=set(),
                        multi={"SOURCES", "LINKS", "EXTRA_DEFS"},
                    )
                    expanded_srcs = _expand_cmake_vars(parsed["SOURCES"], variables)
                    expanded_links = _expand_cmake_vars(parsed["LINKS"], variables)
                    srcs = []
                    invalid_srcs = []
                    for s in expanded_srcs:
                        res_src = _resolve_cmake_source_path(
                            rel_dir, s, root_resolved=root_resolved, cmake_path=resolved
                        )
                        if res_src is not None:
                            if res_src not in srcs:
                                srcs.append(res_src)
                        elif s not in invalid_srcs:
                            invalid_srcs.append(s)
                    if expanded_links:
                        target_links.setdefault(target, set()).update(expanded_links)
                    if parsed["NEEDS_TRANSLATIONS"]:
                        translation_targets.add(target)
                    if parsed["NEEDS_WORKER"]:
                        worker_deps.add(target)
                    executables[target] = {
                        "target": target,
                        "sources": srcs,
                        "invalid_sources": invalid_srcs,
                        "links": sorted(target_links.get(target, set())),
                        "cmake_file": cmake_rel,
                        "line": line_no,
                        "needs_qml": bool(parsed["NEEDS_QML"]),
                        "needs_translations": bool(parsed["NEEDS_TRANSLATIONS"]),
                        "needs_worker": bool(parsed["NEEDS_WORKER"]),
                    }
                    continue

                if cmd == "lm_register_ctest":
                    parsed = _parse_keyword_args(
                        args,
                        flags={"REQUIRE_FCITX_METRICS", "NO_QTEST_LOG"},
                        single={
                            "NAME",
                            "TARGET",
                            "PYTHON_SCRIPT",
                            "MODE",
                            "EVIDENCE_CLASS",
                            "DOMAIN",
                            "SCHEDULING",
                            "LAUNCHER_TIMEOUT",
                            "CTEST_TIMEOUT",
                            "QTEST_LOG",
                            "FIXTURES_SETUP",
                        },
                        multi={
                            "CASES",
                            "ARGS",
                            "FIXTURES_REQUIRED",
                            "EXTRA_ENV",
                            "EXTRA_LABELS",
                        },
                    )
                    name = _expand_cmake_single(parsed["NAME"], variables)
                    if not name:
                        continue
                    mode = _expand_cmake_single(parsed["MODE"], variables)
                    ev_cls = _expand_cmake_single(parsed["EVIDENCE_CLASS"], variables)
                    domain = _expand_cmake_single(parsed["DOMAIN"], variables)
                    sched = _expand_cmake_single(parsed["SCHEDULING"], variables)
                    target_val = _expand_cmake_single(parsed["TARGET"], variables)
                    launcher_to = _expand_cmake_single(parsed["LAUNCHER_TIMEOUT"], variables)
                    ctest_to = _expand_cmake_single(parsed["CTEST_TIMEOUT"], variables)
                    expanded_cases = _expand_cmake_vars(parsed["CASES"], variables)
                    expanded_extra_labels = _expand_cmake_vars(
                        parsed["EXTRA_LABELS"], variables
                    )
                    labels: list[str] = [x for x in (ev_cls, mode, domain, sched) if x]
                    if helper_caps["sets_legacy_labels"]:
                        if mode == "GUI_PRIVATE":
                            labels.append("gui-private-no-ime")
                        elif mode == "NATIVE_IME_PRIVATE":
                            labels.append("ime-native-isolated")
                        elif mode in ("OFFSCREEN_PRIVATE", "WORKER_PRIVATE"):
                            labels.append("offscreen-private")
                    for extra in expanded_extra_labels:
                        if extra not in labels:
                            labels.append(extra)

                    launcher_mode = {
                        "PURE": "direct",
                        "WORKER_PRIVATE": "--offscreen",
                        "OFFSCREEN_PRIVATE": "--offscreen",
                        "GUI_PRIVATE": "--gui-only",
                        "NATIVE_IME_PRIVATE": "--with-fcitx",
                    }.get(mode, mode)

                    ctests[name] = {
                        "name": name,
                        "target": target_val or None,
                        "python_script": parsed["PYTHON_SCRIPT"] or None,
                        "mode": mode,
                        "launcher_mode": launcher_mode,
                        "evidence_class": ev_cls,
                        "domain": domain,
                        "scheduling": sched,
                        "cases": expanded_cases,
                        "args": list(parsed["ARGS"]),
                        "launcher_timeout_s": int(launcher_to)
                        if launcher_to and launcher_to.isdigit()
                        else None,
                        "ctest_timeout_s": int(ctest_to)
                        if ctest_to and ctest_to.isdigit()
                        else None,
                        "processors": 4
                        if (
                            mode in ("GUI_PRIVATE", "NATIVE_IME_PRIVATE")
                            and helper_caps["sets_wayland_processors_4"]
                        )
                        else 1,
                        "resource_lock": "lm_wayland_session"
                        if (
                            mode in ("GUI_PRIVATE", "NATIVE_IME_PRIVATE")
                            and helper_caps["sets_wayland_resource_lock"]
                        )
                        else None,
                        "fixtures_setup": [parsed["FIXTURES_SETUP"]]
                        if parsed["FIXTURES_SETUP"]
                        else [],
                        "fixtures_required": list(parsed["FIXTURES_REQUIRED"]),
                        "labels": labels,
                        "extra_env": list(parsed["EXTRA_ENV"]),
                        "require_fcitx_metrics": bool(parsed["REQUIRE_FCITX_METRICS"]),
                        "conditional_on": conditional_on,
                        "cmake_file": cmake_rel,
                        "line": line_no,
                        "registration_style": "lm_register_ctest",
                    }
                    continue

                if cmd == "add_test" and "NAME" in args and "COMMAND" in args:
                    name = args[args.index("NAME") + 1]
                    cmd_args = args[args.index("COMMAND") + 1 :]
                    launcher_mode = "direct"
                    launcher_timeout: int | None = None
                    target = None
                    py_script = None
                    cases: list[str] = []
                    require_fcitx = "--require-fcitx-metrics" in cmd_args
                    if cmd_args:
                        first = cmd_args[0]
                        if first == "${LM_OFFSCREEN_LAUNCHER}":
                            launcher_mode = "--offscreen"
                        elif first == "${LM_GUI_ONLY_LAUNCHER}":
                            launcher_mode = "--gui-only"
                        elif first == "${LM_FCITX_LAUNCHER}":
                            launcher_mode = "--with-fcitx"
                    if "--timeout" in cmd_args:
                        t_idx = cmd_args.index("--timeout")
                        if t_idx + 1 < len(cmd_args) and cmd_args[t_idx + 1].isdigit():
                            launcher_timeout = int(cmd_args[t_idx + 1])
                    inner = (
                        cmd_args[cmd_args.index("--") + 1 :]
                        if "--" in cmd_args
                        else cmd_args
                    )
                    if inner:
                        m_tgt = re.fullmatch(r"\$<TARGET_FILE:([\w-]+)>", inner[0])
                        if m_tgt:
                            target = m_tgt.group(1)
                            tail = inner[1:]
                        elif inner[0] == "${Python3_EXECUTABLE}":
                            if len(inner) >= 2:
                                py_script = re.sub(
                                    r"^\$\{(?:CMAKE_CURRENT_SOURCE_DIR|PROJECT_SOURCE_DIR)\}/",
                                    "",
                                    inner[1],
                                )
                            tail = inner[2:]
                        else:
                            target = inner[0]
                            tail = inner[1:]
                        idx = 0
                        while idx < len(tail):
                            tok = tail[idx]
                            if tok in ("-o", "--smoke-output"):
                                idx += 2
                                continue
                            if tok.startswith("-"):
                                idx += 1
                                continue
                            if target and target != "libreoffice-modern":
                                cases.append(tok)
                            idx += 1

                    ctests[name] = {
                        "name": name,
                        "target": target,
                        "python_script": py_script,
                        "mode": None,
                        "launcher_mode": launcher_mode,
                        "evidence_class": None,
                        "domain": None,
                        "scheduling": None,
                        "cases": cases,
                        "args": [],
                        "launcher_timeout_s": launcher_timeout,
                        "ctest_timeout_s": None,
                        "processors": 1,
                        "resource_lock": None,
                        "fixtures_setup": [],
                        "fixtures_required": [],
                        "labels": [],
                        "extra_env": [],
                        "require_fcitx_metrics": require_fcitx,
                        "conditional_on": conditional_on,
                        "cmake_file": cmake_rel,
                        "line": line_no,
                        "registration_style": "add_test",
                    }
                    continue

                if cmd == "set_tests_properties" and "PROPERTIES" in args:
                    prop_idx = args.index("PROPERTIES")
                    raw_names = _extract_cmake_test_names(args[:prop_idx])
                    expanded_names = _expand_cmake_vars(raw_names, variables)
                    props = args[prop_idx + 1 :]
                    for idx in range(0, len(props) - 1, 2):
                        k, v = props[idx], props[idx + 1]
                        for tname in expanded_names:
                            if tname not in ctests:
                                continue
                            rec = ctests[tname]
                            if k == "TIMEOUT":
                                rec["ctest_timeout_s"] = int(v) if v.isdigit() else None
                            elif k == "PROCESSORS":
                                rec["processors"] = int(v) if v.isdigit() else None
                            elif k == "RESOURCE_LOCK":
                                rec["resource_lock"] = v or None
                            elif k == "FIXTURES_SETUP":
                                rec["fixtures_setup"] = [x for x in v.split(";") if x]
                            elif k == "FIXTURES_REQUIRED":
                                rec["fixtures_required"] = [x for x in v.split(";") if x]
                            elif k == "LABELS":
                                rec["labels"] = [x for x in v.split(";") if x]
                            elif k == "ENVIRONMENT":
                                rec["extra_env"] = [x for x in v.split(";") if x]
                    continue

                if cmd == "set_property" and len(args) >= 4 and args[0] == "TEST":
                    if "PROPERTY" in args:
                        p_idx = args.index("PROPERTY")
                        if p_idx + 1 >= len(args):
                            continue
                        append_mode = (
                            "APPEND" in args[:p_idx] or "APPEND_STRING" in args[:p_idx]
                        )
                        raw_names = _extract_cmake_test_names(args[1:p_idx])
                        expanded_names = _expand_cmake_vars(raw_names, variables)
                        prop_name = args[p_idx + 1]
                        values = args[p_idx + 2 :]
                        expanded_vals = _expand_cmake_vars(values, variables)
                        for tname in expanded_names:
                            if tname not in ctests:
                                continue
                            rec = ctests[tname]
                            if prop_name == "LABELS":
                                new_labels = [
                                    item for val in expanded_vals for item in val.split(";") if item
                                ]
                                if append_mode:
                                    for lb in new_labels:
                                        if lb not in rec["labels"]:
                                            rec["labels"].append(lb)
                                else:
                                    rec["labels"] = new_labels
                            elif prop_name == "ENVIRONMENT":
                                new_env = [
                                    item for val in expanded_vals for item in val.split(";") if item
                                ]
                                if append_mode:
                                    rec["extra_env"].extend(new_env)
                                else:
                                    rec["extra_env"] = new_env
                            elif prop_name == "PROCESSORS":
                                if append_mode:
                                    if expanded_vals:
                                        rec["processors"] = None
                                elif not expanded_vals:
                                    rec["processors"] = 1
                                elif len(expanded_vals) == 1 and expanded_vals[0].isdigit():
                                    rec["processors"] = int(expanded_vals[0])
                                else:
                                    rec["processors"] = None
                            elif prop_name == "RESOURCE_LOCK":
                                if append_mode:
                                    if expanded_vals:
                                        cur = rec["resource_lock"]
                                        joined = ";".join(expanded_vals)
                                        rec["resource_lock"] = f"{cur};{joined}" if cur else joined
                                else:
                                    rec["resource_lock"] = (
                                        ";".join(expanded_vals) if expanded_vals else None
                                    )
                            elif prop_name == "TIMEOUT":
                                if append_mode:
                                    if expanded_vals:
                                        rec["ctest_timeout_s"] = None
                                elif len(expanded_vals) == 1 and expanded_vals[0].isdigit():
                                    rec["ctest_timeout_s"] = int(expanded_vals[0])
                                else:
                                    rec["ctest_timeout_s"] = None
                            elif prop_name == "FIXTURES_SETUP":
                                new_fx = [
                                    item for val in expanded_vals for item in val.split(";") if item
                                ]
                                if append_mode:
                                    rec["fixtures_setup"].extend(new_fx)
                                else:
                                    rec["fixtures_setup"] = new_fx
                            elif prop_name == "FIXTURES_REQUIRED":
                                new_fx = [
                                    item for val in expanded_vals for item in val.split(";") if item
                                ]
                                if append_mode:
                                    rec["fixtures_required"].extend(new_fx)
                                else:
                                    rec["fixtures_required"] = new_fx
        finally:
            if opt_snapshots:
                _snap_depth, saved_vars, saved_opts = opt_snapshots[0]
                variables.clear()
                variables.update({k: list(v) for k, v in saved_vars.items()})
                options.clear()
                options.update(saved_opts)
            active_stack.discard(resolved)

    root_variables: dict[str, list[str]] = {}
    root_cmake = root_resolved / "CMakeLists.txt"
    if root_cmake.is_file():
        _process_cmake_file(root_cmake, Path("."), root_variables, inherited_conds=[])

    tests_cmake = root_resolved / "tests" / "CMakeLists.txt"
    if tests_cmake.is_file():
        resolved_tests = tests_cmake.resolve()
        if resolved_tests not in visited_files and resolved_tests not in dead_skipped_paths:
            _process_cmake_file(
                tests_cmake,
                Path("tests"),
                {k: list(v) for k, v in root_variables.items()},
                inherited_conds=[],
            )

    # Promote any non-tests/ executable referenced by a registered CTest (except
    # the main application libreoffice-modern) so its sources/invalid_sources are audited.
    for crec in ctests.values():
        tgt = crec.get("target")
        if (
            tgt
            and tgt != "libreoffice-modern"
            and tgt not in executables
            and tgt in non_test_executables
        ):
            executables[tgt] = non_test_executables[tgt]

    for tgt, info in executables.items():
        if tgt in translation_targets:
            info["needs_translations"] = True
        if tgt in worker_deps:
            info["needs_worker"] = True
        if tgt in target_links:
            info["links"] = sorted(set(info.get("links", [])) | target_links[tgt])
        for extra_src in extra_target_sources.get(tgt, []):
            if extra_src not in info["sources"]:
                info["sources"].append(extra_src)
        for extra_inv in extra_target_invalid_sources.get(tgt, []):
            if extra_inv not in info["invalid_sources"]:
                info["invalid_sources"].append(extra_inv)

    return executables, ctests


def _parse_keyword_args(
    args: list[str], *, flags: set[str], single: set[str], multi: set[str]
) -> dict[str, Any]:
    result: dict[str, Any] = {f: False for f in flags}
    for s in single:
        result[s] = None
    for m in multi:
        result[m] = []
    all_keys = flags | single | multi
    i = 0
    while i < len(args):
        tok = args[i]
        if tok in flags:
            result[tok] = True
            i += 1
        elif tok in single:
            if i + 1 < len(args):
                result[tok] = args[i + 1]
                i += 2
            else:
                i += 1
        elif tok in multi:
            i += 1
            while i < len(args) and args[i] not in all_keys:
                result[tok].append(args[i])
                i += 1
        else:
            i += 1
    return result


_LOCAL_HEADER_SUFFIXES = (".h", ".hpp", ".hh", ".hxx")


def _strip_cpp_comments_only(source: str) -> str:
    """Replace C++ // and /* */ comments with spaces while preserving strings and newlines."""
    out: list[str] = []
    i = 0
    n = len(source)
    while i < n:
        ch = source[i]
        if ch == "/" and i + 1 < n and source[i + 1] == "/":
            out.append("  ")
            i += 2
            while i < n and source[i] != "\n":
                out.append(" ")
                i += 1
            continue
        if ch == "/" and i + 1 < n and source[i + 1] == "*":
            out.append("  ")
            i += 2
            while i < n:
                if source[i] == "*" and i + 1 < n and source[i + 1] == "/":
                    out.append("  ")
                    i += 2
                    break
                out.append("\n" if source[i] == "\n" else " ")
                i += 1
            continue
        if ch == "R" and i + 1 < n and source[i + 1] == '"':
            prev_is_ident = i > 0 and (source[i - 1].isalnum() or source[i - 1] == "_")
            if not prev_is_ident or (
                i > 0
                and source[i - 1] in ("u", "U", "L", "8")
                and (
                    i == 1
                    or not (source[i - 2].isalnum() or source[i - 2] == "_")
                    or (source[i - 1] == "8" and i >= 2 and source[i - 2] == "u")
                )
            ):
                paren = source.find("(", i + 2)
                if paren != -1 and paren - (i + 2) <= 16:
                    delim = source[i + 2 : paren]
                    if all(c not in " \t\r\n()\\" for c in delim):
                        end_marker = ")" + delim + '"'
                        end_idx = source.find(end_marker, paren + 1)
                        if end_idx != -1:
                            stop = end_idx + len(end_marker)
                            out.append(
                                "".join("\n" if c == "\n" else " " for c in source[i:stop])
                            )
                            i = stop
                            continue
        if ch == "'" and _is_cpp_digit_separator(source, i):
            out.append(ch)
            i += 1
            continue
        if ch in ('"', "'"):
            quote = ch
            out.append(ch)
            i += 1
            while i < n:
                c = source[i]
                if c == "\\" and i + 1 < n:
                    out.append(c)
                    out.append(source[i + 1])
                    i += 2
                    continue
                out.append(c)
                i += 1
                if c == quote:
                    break
            continue
        out.append(ch)
        i += 1
    return "".join(out)


def _collect_local_test_headers(src_path: Path, root_resolved: Path) -> list[str]:
    """Return active local #include \"...\" headers under tests/ (excluding tests/support/)."""
    if not src_path.is_file():
        return []
    raw = src_path.read_text(encoding="utf-8", errors="replace")
    no_comments = _strip_cpp_comments_only(raw)
    stripped_for_ifdef = strip_cpp_comments_and_strings(raw)
    ifdef_map = _parse_ifdef_map(stripped_for_ifdef.splitlines())
    found: list[str] = []
    inc_re = re.compile(r'^\s*#\s*include\s*"([^"]+)"')
    for idx, line in enumerate(no_comments.splitlines(), start=1):
        guards = ifdef_map[idx] if idx < len(ifdef_map) else []
        if _has_disabled_guard(guards):
            continue
        m = inc_re.match(line)
        if not m:
            continue
        inc_rel = m.group(1).replace("\\", "/")
        for base in (src_path.parent, root_resolved):
            try:
                cand = (base / inc_rel).resolve()
            except OSError:
                continue
            if not cand.is_file() or not cand.is_relative_to(root_resolved):
                continue
            if cand.suffix.lower() not in _LOCAL_HEADER_SUFFIXES:
                continue
            rel_posix = cand.relative_to(root_resolved).as_posix()
            if (
                rel_posix.startswith("tests/")
                and not rel_posix.startswith("tests/support/")
                and rel_posix != "tests/GuiTestIsolation.h"
            ):
                if rel_posix not in found:
                    found.append(rel_posix)
                break
    return found


def scan_live_cpp_tests(root: Path = ROOT) -> dict[str, CppTestFileInfo]:
    """Scan all live C++ files under tests/ (excluding tests/support/)."""
    files: dict[str, CppTestFileInfo] = {}
    for cpp in sorted((root / "tests").rglob("*.cpp")):
        rel = cpp.relative_to(root).as_posix()
        if rel.startswith("tests/support/") or rel == "tests/GuiTestIsolation.cpp":
            continue
        files[rel] = parse_cpp_test_file(cpp, root)
    return files


def collect_qgui_targets(
    live_exes: dict[str, dict[str, Any]],
    live_cpp: dict[str, CppTestFileInfo],
    root: Path = ROOT,
) -> set[str]:
    """Return all targets requiring GUI isolation (QGui source/header, NEEDS_QML, QGui/QML links, or invalid/missing sources)."""
    qgui_targets: set[str] = {"libreoffice-modern"}
    root_resolved = root.resolve()
    extra_parsed: dict[str, CppTestFileInfo | None] = {}
    local_headers_cache: dict[str, list[str]] = {}

    def _parsed_for_qgui(rel_src: str) -> tuple[bool, CppTestFileInfo | None]:
        if rel_src in live_cpp:
            return True, live_cpp[rel_src]
        if rel_src not in extra_parsed:
            src_path = root_resolved / rel_src
            if src_path.is_file():
                extra_parsed[rel_src] = parse_cpp_test_file(src_path, root_resolved)
            else:
                extra_parsed[rel_src] = None
        parsed = extra_parsed[rel_src]
        return (parsed is not None), parsed

    for exe_name, exe_info in live_exes.items():
        links = set(exe_info.get("links", []))
        if (
            exe_info.get("needs_qml")
            or bool(links & QGUI_LINK_LIBS)
            or bool(exe_info.get("invalid_sources"))
        ):
            qgui_targets.add(exe_name)
            continue

        seen_units: set[str] = set()
        queue: list[str] = []
        for src in exe_info["sources"]:
            if src not in seen_units:
                seen_units.add(src)
                queue.append(src)

        requires_gui = False
        while queue:
            unit_rel = queue.pop(0)
            known, finfo = _parsed_for_qgui(unit_rel)
            if not known:
                requires_gui = True
                break
            if finfo is not None and finfo.uses_qgui:
                requires_gui = True
                break
            if unit_rel not in local_headers_cache:
                unit_path = root_resolved / unit_rel
                local_headers_cache[unit_rel] = (
                    _collect_local_test_headers(unit_path, root_resolved)
                    if unit_path.is_file()
                    else []
                )
            for hdr_rel in local_headers_cache[unit_rel]:
                if hdr_rel not in seen_units:
                    seen_units.add(hdr_rel)
                    queue.append(hdr_rel)

        if requires_gui:
            qgui_targets.add(exe_name)
    return qgui_targets


def verify_inventory(
    root: Path = ROOT,
    inventory_path: Path = DEFAULT_INVENTORY,
    migration_map_path: Path = DEFAULT_MIGRATION_MAP,
    *,
    strict_normal_fault: bool = False,
    report_sizes: bool = False,
) -> dict[str, Any]:
    errors: list[str] = []
    warnings: list[str] = []

    if not inventory_path.is_file():
        return {
            "status": "FAIL",
            "errors": [f"Missing pre-split inventory oracle: {inventory_path}"],
            "warnings": [],
        }
    if not migration_map_path.is_file():
        return {
            "status": "FAIL",
            "errors": [f"Missing migration map: {migration_map_path}"],
            "warnings": [],
        }

    inventory = json.loads(inventory_path.read_text(encoding="utf-8"))
    migration_map = json.loads(migration_map_path.read_text(encoding="utf-8"))

    live_cpp = scan_live_cpp_tests(root)
    live_exes, live_ctests = parse_cmake_tests(root)
    root_resolved = root.resolve()
    extra_parsed_units: dict[str, CppTestFileInfo] = {}
    local_headers_cache: dict[str, list[str]] = {}

    def _get_parsed_unit(rel_src: str) -> CppTestFileInfo | None:
        if rel_src in live_cpp:
            return live_cpp[rel_src]
        if rel_src not in extra_parsed_units:
            src_path = root_resolved / rel_src
            if src_path.is_file():
                extra_parsed_units[rel_src] = parse_cpp_test_file(src_path, root_resolved)
        return extra_parsed_units.get(rel_src)

    # Audit tests/cmake/LmTestHelpers.cmake active code (after stripping comments).
    uses_helper = any(
        crec.get("registration_style") == "lm_register_ctest"
        for crec in live_ctests.values()
    )
    if uses_helper or (root / "tests" / "cmake" / "LmTestHelpers.cmake").is_file():
        helper_errors, _helper_caps = validate_lm_test_helpers_cmake(root)
        errors.extend(helper_errors)

    # Fail closed on unresolved, out-of-repo, or symlink-escaping test executable sources.
    for exe_name, exe_info in sorted(live_exes.items()):
        invalid_srcs = exe_info.get("invalid_sources", [])
        if invalid_srcs:
            errors.append(
                f"Executable {exe_name} ({exe_info.get('cmake_file', '?')}:{exe_info.get('line', 0)}): "
                f"unresolved or out-of-repo source(s): {', '.join(invalid_srcs)}"
            )

    # Index live executable test slots and _data helpers:
    # (source_file, test_class, slot_name) -> SlotRecord
    live_test_slots: dict[tuple[str, str, str], SlotRecord] = {}
    live_data_helpers: dict[tuple[str, str, str], SlotRecord] = {}
    source_to_exes: dict[str, set[str]] = {}
    exe_entry_classes: dict[str, set[str]] = {}
    for exe_name, exe_info in live_exes.items():
        entries: set[str] = set()
        for src in exe_info["sources"]:
            source_to_exes.setdefault(src, set()).add(exe_name)
            finfo = _get_parsed_unit(src)
            if finfo is not None and finfo.entry_class:
                entries.add(finfo.entry_class)
        exe_entry_classes[exe_name] = entries

    orphan_data_helpers: list[dict[str, Any]] = []
    for rel, finfo in live_cpp.items():
        if _is_forbidden_test_path(rel):
            errors.append(
                f"Forbidden dumping-ground test path under tests/: {rel} "
                "(misc / other-hardening buckets are prohibited)"
            )
        slot_names_by_class: dict[str, set[str]] = {}
        for slot in finfo.test_slots:
            live_test_slots[(rel, slot.test_class, slot.name)] = slot
            slot_names_by_class.setdefault(slot.test_class, set()).add(slot.name)
        for data_slot in finfo.data_helpers:
            base_name = data_slot.name[: -len("_data")]
            live_data_helpers[(rel, data_slot.test_class, base_name)] = data_slot
            if base_name not in slot_names_by_class.get(data_slot.test_class, set()):
                orphan_data_helpers.append(
                    {
                        "source_file": rel,
                        "test_class": data_slot.test_class,
                        "data_slot": data_slot.name,
                        "line": data_slot.line,
                    }
                )
                errors.append(
                    f"Orphan _data() helper without matching test slot: "
                    f"{rel}:{data_slot.line} {data_slot.test_class}::{data_slot.name}"
                )

    # Pre-compute CTest execution coverage per executable target, separating
    # unconditional CTests from LM_TEST_DICTIONARY_EXTENSION-gated CTests.
    uncond_unfiltered_targets: set[str] = set()
    uncond_explicit_cases: dict[str, set[str]] = {}
    dict_unfiltered_targets: set[str] = set()
    dict_explicit_cases: dict[str, set[str]] = {}
    for crec in live_ctests.values():
        tgt = crec["target"]
        if tgt not in live_exes:
            continue
        cond = crec.get("conditional_on")
        if cond is None:
            if not crec["cases"]:
                uncond_unfiltered_targets.add(tgt)
            else:
                uncond_explicit_cases.setdefault(tgt, set()).update(crec["cases"])
        elif cond == "LM_TEST_DICTIONARY_EXTENSION":
            if not crec["cases"]:
                dict_unfiltered_targets.add(tgt)
            else:
                dict_explicit_cases.setdefault(tgt, set()).update(crec["cases"])

    # Pre-compute target-scoped cross-file fault taint across all resolved source files
    # (including non-live_cpp sources) and active local test .h/.hpp headers.
    exe_fault_slots: dict[str, set[tuple[str, str, str]]] = {}
    if strict_normal_fault:
        for exe_name, exe_info in live_exes.items():
            src_infos: list[tuple[str, CppTestFileInfo]] = []
            seen_units: set[str] = set()
            queue: list[str] = []
            for src in exe_info["sources"]:
                if src in live_cpp or src.lower().endswith(_CMAKE_SOURCE_SUFFIXES):
                    if src not in seen_units:
                        seen_units.add(src)
                        queue.append(src)
            while queue:
                unit_rel = queue.pop(0)
                parsed_unit = _get_parsed_unit(unit_rel)
                if parsed_unit is not None:
                    src_infos.append((unit_rel, parsed_unit))
                if unit_rel not in local_headers_cache:
                    local_headers_cache[unit_rel] = _collect_local_test_headers(
                        root_resolved / unit_rel, root_resolved
                    )
                for hdr_rel in local_headers_cache[unit_rel]:
                    if hdr_rel not in seen_units:
                        seen_units.add(hdr_rel)
                        queue.append(hdr_rel)

            tainted_funcs: set[str] = set()
            all_defined_funcs: set[str] = set()
            raii_types: set[str] = set()
            exe_helper_callees: dict[str, set[str]] = {}
            exe_helper_idents: dict[str, set[str]] = {}
            exe_slot_callees: dict[tuple[str, str, str], set[str]] = {}
            exe_slot_idents: dict[tuple[str, str, str], set[str]] = {}
            tainted_slots: set[tuple[str, str, str]] = set()

            for src, finfo in src_infos:
                tainted_funcs.update(finfo.helper_direct_faults)
                all_defined_funcs.update(finfo.helper_direct_faults)
                all_defined_funcs.update(finfo.helper_callees.keys())
                all_defined_funcs.update(finfo.helper_idents.keys())
                raii_types.update(finfo.raii_type_names)
                for h_name, callees in finfo.helper_callees.items():
                    exe_helper_callees.setdefault(h_name, set()).update(callees)
                for h_name, idents in finfo.helper_idents.items():
                    exe_helper_idents.setdefault(h_name, set()).update(idents)
                for slot in finfo.slots:
                    s_key = (src, slot.test_class, slot.name)
                    all_defined_funcs.add(slot.name)
                    if slot.contains_fault_injection:
                        tainted_slots.add(s_key)
                        tainted_funcs.add(slot.name)
                    callees = finfo.slot_callees.get((slot.test_class, slot.name))
                    if callees:
                        exe_slot_callees[s_key] = callees
                    idents = finfo.slot_idents.get((slot.test_class, slot.name))
                    if idents:
                        exe_slot_idents[s_key] = idents

            if tainted_funcs:
                changed = True
                while changed:
                    changed = False
                    tainted_raii = tainted_funcs & raii_types
                    for h_name in all_defined_funcs:
                        if h_name in tainted_funcs:
                            continue
                        callees = exe_helper_callees.get(h_name, set()) & all_defined_funcs
                        if (callees & tainted_funcs) or (
                            tainted_raii
                            and (exe_helper_idents.get(h_name, set()) & tainted_raii)
                        ):
                            tainted_funcs.add(h_name)
                            changed = True
                    for s_key in set(exe_slot_callees) | set(exe_slot_idents):
                        if s_key in tainted_slots:
                            continue
                        callees = exe_slot_callees.get(s_key, set()) & all_defined_funcs
                        if (callees & tainted_funcs) or (
                            tainted_raii
                            and (exe_slot_idents.get(s_key, set()) & tainted_raii)
                        ):
                            tainted_slots.add(s_key)
                            tainted_funcs.add(s_key[2])
                            changed = True

            exe_fault_slots[exe_name] = tainted_slots

    # 1. Reconcile pre-split-inventory.json against migration-map.json and live code.
    pre_slots = inventory.get("test_slots", [])
    pre_by_id = {entry["id"]: entry for entry in pre_slots}
    map_entries = migration_map.get("entries", [])
    seen_ids: set[str] = set()
    claimed_live_targets: dict[tuple[str, str, str], str] = {}
    disposition_counts: dict[str, int] = {}

    for entry in map_entries:
        pre_id = entry.get("pre_id", "")
        if pre_id in seen_ids:
            errors.append(f"Duplicate migration-map entry for {pre_id}")
            continue
        seen_ids.add(pre_id)
        if pre_id not in pre_by_id:
            errors.append(f"Migration-map references unknown pre-split id: {pre_id}")
            continue

        pre = pre_by_id[pre_id]
        disposition = entry.get("disposition", "")
        if disposition not in ALLOWED_DISPOSITIONS:
            errors.append(f"{pre_id}: invalid disposition {disposition!r}")
            continue
        disposition_counts[disposition] = disposition_counts.get(disposition, 0) + 1

        targets = entry.get("targets", [])
        justification = (entry.get("justification") or "").strip()

        if disposition == "INTENTIONALLY_REMOVED_WITH_EXPLICIT_JUSTIFICATION":
            if targets:
                errors.append(
                    f"{pre_id}: INTENTIONALLY_REMOVED must have empty targets"
                )
            if not justification:
                errors.append(
                    f"{pre_id}: INTENTIONALLY_REMOVED requires non-empty justification"
                )
            continue

        if disposition in ("RENAMED_WITH_TRACE", "SPLIT_WITH_TRACE") and not justification:
            errors.append(f"{pre_id}: {disposition} requires non-empty justification")

        if not targets or not isinstance(targets, list):
            errors.append(f"{pre_id}: {disposition} must resolve to >=1 live target")
            continue

        if disposition in ("UNMOVED_BASELINE", "MOVED", "RENAMED_WITH_TRACE") and len(targets) != 1:
            errors.append(f"{pre_id}: {disposition} must resolve to exactly 1 target")
            continue

        if disposition == "SPLIT_WITH_TRACE" and len(targets) < 2:
            errors.append(f"{pre_id}: SPLIT_WITH_TRACE must resolve to >=2 targets")
            continue

        any_target_has_data = False
        for target in targets:
            t_src = target.get("source_file", "")
            t_cls = target.get("test_class", "")
            t_slot = target.get("slot_name", "")
            t_exe = target.get("executable", "")
            t_has_data = bool(target.get("has_data", False))

            # Enforce disposition identity invariants.
            if disposition == "UNMOVED_BASELINE":
                expected_tuple = (
                    pre.get("source_file", ""),
                    pre.get("owning_executable", ""),
                    pre.get("test_class", ""),
                    pre.get("slot_name", ""),
                )
                actual_tuple = (t_src, t_exe, t_cls, t_slot)
                if actual_tuple != expected_tuple:
                    errors.append(
                        f"{pre_id}: UNMOVED_BASELINE must preserve "
                        f"(source_file, executable, test_class, slot_name)={expected_tuple}, "
                        f"got {actual_tuple}"
                    )
            elif disposition == "MOVED" and t_slot != pre.get("slot_name", ""):
                errors.append(
                    f"{pre_id}: MOVED must preserve slot_name {pre.get('slot_name')!r}, "
                    f"got {t_slot!r} (use RENAMED_WITH_TRACE with justification to rename)"
                )

            # Enforce 1-to-1 live target uniqueness across migration-map entries.
            target_key = (t_src, t_cls, t_slot)
            if target_key in claimed_live_targets:
                errors.append(
                    f"{pre_id}: duplicate live target slot {t_src} {t_cls}::{t_slot} "
                    f"(already claimed by {claimed_live_targets[target_key]})"
                )
            else:
                claimed_live_targets[target_key] = pre_id

            if target_key not in live_test_slots:
                errors.append(
                    f"{pre_id}: mapped live target slot missing: "
                    f"{t_src} {t_cls}::{t_slot}"
                )
                continue

            # Fail closed unless the mapped source/executable resolves a matching QTest entry class.
            if t_src in live_cpp:
                file_entry = live_cpp[t_src].entry_class
                if file_entry:
                    if t_cls != file_entry:
                        errors.append(
                            f"{pre_id}: mapped test_class {t_cls!r} does not match "
                            f"QTest entry class {file_entry!r} in {t_src}"
                        )
                elif t_exe in live_exes and t_src in live_exes[t_exe]["sources"]:
                    tgt_entries = exe_entry_classes.get(t_exe, set())
                    if not tgt_entries:
                        errors.append(
                            f"{pre_id}: mapped executable {t_exe} (compiling {t_src}) has no "
                            f"QTest entry class (missing QTEST_*MAIN or QTest::qExec)"
                        )
                    elif t_cls not in tgt_entries:
                        errors.append(
                            f"{pre_id}: mapped test_class {t_cls!r} does not match "
                            f"QTest entry class(es) {sorted(tgt_entries)!r} in executable {t_exe}"
                        )
                else:
                    errors.append(
                        f"{pre_id}: mapped source {t_src} has no QTest entry class "
                        f"(missing QTEST_*MAIN or QTest::qExec)"
                    )

            if t_exe not in live_exes:
                errors.append(
                    f"{pre_id}: mapped executable not defined in CMake: {t_exe}"
                )
            elif t_src not in live_exes[t_exe]["sources"]:
                errors.append(
                    f"{pre_id}: executable {t_exe} does not compile {t_src}"
                )
            else:
                # Enforce CTest execution coverage (exempting ONLY UNMOVED_BASELINE
                # slots recorded as pre-existing unregistered_in_ctest). Conditional
                # LM_TEST_DICTIONARY_EXTENSION CTests only cover requires_dictionary_oxt slots.
                is_covered_uncond = (t_exe in uncond_unfiltered_targets) or (
                    t_slot in uncond_explicit_cases.get(t_exe, set())
                )
                requires_dict = bool(
                    pre.get("fixture_requirements", {}).get("requires_dictionary_oxt") is True
                )
                is_covered_dict = requires_dict and (
                    (t_exe in dict_unfiltered_targets)
                    or (t_slot in dict_explicit_cases.get(t_exe, set()))
                )
                is_covered = is_covered_uncond or is_covered_dict
                is_baseline_exempt = (
                    disposition == "UNMOVED_BASELINE"
                    and pre.get("unregistered_in_ctest") is True
                )
                if not is_covered and not is_baseline_exempt:
                    errors.append(
                        f"{pre_id}: mapped live target {t_src} {t_cls}::{t_slot} in "
                        f"executable {t_exe} is not covered by any registered CTest"
                    )

            if t_has_data:
                any_target_has_data = True
                if target_key not in live_data_helpers:
                    errors.append(
                        f"{pre_id}: mapped _data() helper missing: "
                        f"{t_src} {t_cls}::{t_slot}_data"
                    )

        if pre.get("has_data_function") and not any_target_has_data:
            errors.append(
                f"{pre_id}: pre-split test had {pre.get('data_slot_name')}() "
                f"but no mapped target preserves _data()"
            )

    missing_pre_ids = sorted(set(pre_by_id) - seen_ids)
    for pre_id in missing_pre_ids:
        errors.append(f"Unaccounted pre-split test slot (missing from migration-map): {pre_id}")

    # 2. Verify 4-axis labels and scheduling/isolation invariants on EVERY registered CTest.
    qgui_targets = collect_qgui_targets(live_exes, live_cpp, root=root)

    for cname, crec in sorted(live_ctests.items()):
        labels = crec["labels"]
        ev_labels = [lb for lb in labels if lb in VALID_EVIDENCE_CLASSES]
        env_labels = [lb for lb in labels if lb in VALID_ENVIRONMENTS]
        dom_labels = [lb for lb in labels if is_valid_domain_label(lb)]
        sched_labels = [lb for lb in labels if lb in VALID_SCHEDULING]

        if len(ev_labels) != 1:
            errors.append(
                f"CTest {cname}: must carry exactly 1 valid EVIDENCE_CLASS label, got {ev_labels} (all labels: {labels})"
            )
        if len(env_labels) != 1:
            errors.append(
                f"CTest {cname}: must carry exactly 1 valid ENVIRONMENT label, got {env_labels} (all labels: {labels})"
            )
        if len(dom_labels) != 1:
            errors.append(
                f"CTest {cname}: must carry exactly 1 valid DOMAIN label, got {dom_labels} (all labels: {labels})"
            )
        if len(sched_labels) != 1:
            errors.append(
                f"CTest {cname}: must carry exactly 1 valid SCHEDULING label, got {sched_labels} (all labels: {labels})"
            )

        env_label = env_labels[0] if len(env_labels) == 1 else None
        sched_label = sched_labels[0] if len(sched_labels) == 1 else None
        ev_label = ev_labels[0] if len(ev_labels) == 1 else None

        if env_label in ("GUI_PRIVATE", "NATIVE_IME_PRIVATE"):
            if sched_label != "MUST_SERIAL":
                errors.append(f"CTest {cname}: {env_label} must be MUST_SERIAL")
            if crec["processors"] != 4:
                errors.append(f"CTest {cname}: {env_label} must set PROCESSORS 4")
            if crec["resource_lock"] != "lm_wayland_session":
                errors.append(
                    f"CTest {cname}: {env_label} must set RESOURCE_LOCK lm_wayland_session"
                )

        if env_label == "NATIVE_IME_PRIVATE" and cname != "architecture-native-fcitx-isolated":
            errors.append(
                f"CTest {cname}: NATIVE_IME_PRIVATE is exclusive to architecture-native-fcitx-isolated"
            )

        if crec["target"] in qgui_targets and env_label == "PURE":
            errors.append(
                f"CTest {cname}: QGui target {crec['target']} must not run in PURE mode"
            )

        # Verify explicit CASES actually exist on the QTest entry class of the target executable
        if crec["target"] in live_exes and crec["cases"]:
            tgt = crec["target"]
            tgt_entries = exe_entry_classes.get(tgt, set())
            target_slot_names: set[str] = set()
            for src in live_exes[tgt]["sources"]:
                finfo = _get_parsed_unit(src)
                if finfo is not None:
                    allowed_cls = {finfo.entry_class} if finfo.entry_class else tgt_entries
                    target_slot_names.update(
                        s.name for s in finfo.test_slots if s.test_class in allowed_cls
                    )
            for case_name in crec["cases"]:
                if case_name not in target_slot_names:
                    errors.append(
                        f"CTest {cname}: registered case {case_name!r} not found in target {tgt}"
                    )

        # Optional strict normal-vs-fault check for CONTRACT shards (with target-wide cross-file taint)
        if strict_normal_fault and ev_label == "CONTRACT" and crec["target"] in live_exes:
            tgt = crec["target"]
            tgt_entries = exe_entry_classes.get(tgt, set())
            tainted_set = exe_fault_slots.get(tgt, set())
            fault_slots_in_shard: list[str] = []
            for src in live_exes[tgt]["sources"]:
                finfo = _get_parsed_unit(src)
                if finfo is None:
                    continue
                allowed_cls = {finfo.entry_class} if finfo.entry_class else tgt_entries
                for slot in finfo.test_slots:
                    if allowed_cls and slot.test_class not in allowed_cls:
                        continue
                    if crec["cases"] and slot.name not in crec["cases"]:
                        continue
                    if (src, slot.test_class, slot.name) in tainted_set:
                        fault_slots_in_shard.append(f"{src}:{slot.line}:{slot.name}")
                for slot in finfo.lifecycle_slots:
                    if allowed_cls and slot.test_class not in allowed_cls:
                        continue
                    if (src, slot.test_class, slot.name) in tainted_set:
                        fault_slots_in_shard.append(f"{src}:{slot.line}:{slot.name}")
                for slot in finfo.data_helpers:
                    if allowed_cls and slot.test_class not in allowed_cls:
                        continue
                    base_name = slot.name[: -len("_data")]
                    if crec["cases"] and base_name not in crec["cases"]:
                        continue
                    if (src, slot.test_class, slot.name) in tainted_set:
                        fault_slots_in_shard.append(f"{src}:{slot.line}:{slot.name}")
            if fault_slots_in_shard:
                errors.append(
                    f"CTest {cname} (CONTRACT): executes fault-injection slot(s): "
                    + ", ".join(fault_slots_in_shard)
                )

    # 3. Size & slot count advisory report (Section 10)
    size_report: list[dict[str, Any]] = []
    for rel, finfo in sorted(live_cpp.items(), key=lambda item: -item[1].lines):
        slot_count = len(finfo.test_slots)
        status = "OK"
        if finfo.lines > HARD_LOC_THRESHOLD or slot_count > HARD_SLOT_THRESHOLD:
            status = "HARD_THRESHOLD"
            warnings.append(
                f"Size hard review threshold exceeded: {rel} "
                f"({finfo.lines} LOC, {slot_count} test slots)"
            )
        elif finfo.lines > SOFT_LOC_THRESHOLD or slot_count > SOFT_SLOT_THRESHOLD:
            status = "SOFT_THRESHOLD"
            warnings.append(
                f"Size soft review threshold exceeded: {rel} "
                f"({finfo.lines} LOC, {slot_count} test slots)"
            )
        size_report.append(
            {
                "source_file": rel,
                "lines": finfo.lines,
                "test_slots": slot_count,
                "data_helpers": len(finfo.data_helpers),
                "lifecycle_slots": len(finfo.lifecycle_slots),
                "non_qtest_helpers": len(finfo.non_qtest_helpers),
                "threshold_status": status,
            }
        )

    return {
        "status": "PASS" if not errors else "FAIL",
        "pre_split_slot_count": len(pre_slots),
        "mapped_slot_count": len(seen_ids),
        "live_test_slot_count": len(live_test_slots),
        "live_data_helper_count": len(live_data_helpers),
        "orphan_data_helper_count": len(orphan_data_helpers),
        "live_executable_count": len(live_exes),
        "live_ctest_count": len(live_ctests),
        "dispositions": disposition_counts,
        "strict_normal_fault": strict_normal_fault,
        "size_report": size_report if report_sizes else [],
        "warnings": warnings if report_sizes else [],
        "errors": errors,
    }


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--inventory",
        type=Path,
        default=DEFAULT_INVENTORY,
        help="Path to frozen pre-split-inventory.json",
    )
    parser.add_argument(
        "--migration-map",
        type=Path,
        default=DEFAULT_MIGRATION_MAP,
        help="Path to migration-map.json",
    )
    parser.add_argument(
        "--report-sizes",
        action="store_true",
        help="Report live LOC and slot counts against Section 10 soft/hard thresholds",
    )
    parser.add_argument(
        "--strict-normal-fault",
        action="store_true",
        help="Fail if any CONTRACT-labeled CTest executes SIGSTOP/SIGKILL fault-injection slots",
    )
    parser.add_argument(
        "--json",
        action="store_true",
        help="Emit full JSON verification report",
    )
    args = parser.parse_args(argv)

    result = verify_inventory(
        ROOT,
        args.inventory,
        args.migration_map,
        strict_normal_fault=args.strict_normal_fault,
        report_sizes=args.report_sizes,
    )

    if args.json:
        print(json.dumps(result, indent=2, ensure_ascii=False))
    else:
        print(
            f"Test inventory equivalence: {result['status']} "
            f"(pre-split={result['pre_split_slot_count']}, "
            f"mapped={result['mapped_slot_count']}, "
            f"live_slots={result['live_test_slot_count']}, "
            f"live_data={result['live_data_helper_count']}, "
            f"orphans={result['orphan_data_helper_count']}, "
            f"executables={result['live_executable_count']}, "
            f"ctests={result['live_ctest_count']})"
        )
        print(f"Dispositions: {json.dumps(result['dispositions'], sort_keys=True)}")
        if args.report_sizes:
            print("\nLive test source size report (Section 10 thresholds: soft=4000 LOC/40 slots, hard=6000 LOC/60 slots):")
            for row in result["size_report"]:
                print(
                    f"  [{row['threshold_status']:14s}] {row['source_file']:42s} "
                    f"{row['lines']:6d} LOC  {row['test_slots']:3d} slots  {row['data_helpers']:2d} _data"
                )
        if result["errors"]:
            print("\nErrors:", file=sys.stderr)
            for err in result["errors"]:
                print(f"  - {err}", file=sys.stderr)

    return 0 if result["status"] == "PASS" else 1


if __name__ == "__main__":
    raise SystemExit(main())
