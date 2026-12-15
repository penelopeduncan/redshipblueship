#!/usr/bin/env python3
"""Two compile breaks that only the long builds used to find (source-level, build-free).

Why this exists
---------------
Both mistakes below are easy to write in this tree, easy to miss in review,
and accepted by clang-format. Each has reached a build more than once, and a
Windows build takes most of an hour to say so.

  1. DIRECTIVE scan: a preprocessor directive (#ifdef, #else, #endif, ...)
     between the parentheses of a function-like macro call. The standard
     leaves it undefined. GCC and Clang accept it, so Linux and macOS stay
     green; MSVC rejects it (C2121 "'#': invalid character"). The usual way in
     is an RSBS_SINGLE_EXECUTABLE conditional written inside a lambda that is
     an argument of COND_HOOK or COND_VB_SHOULD.
     The fix is a small function above the call that holds the conditional
     (games/mm/2s2h/Enhancements/Cheats/Infinite.cpp,
     MM_InfiniteMoney_RupeeTarget).

  2. STRING scan: a "..." literal that is still open at the end of its line.
     Every compiler rejects it; the usual way in is a scripted edit that
     turned a \\n escape into a real line break.

What it reads
-------------
Every tracked C and C++ file under src/, rsbs/ and games/. Comments and
literals are blanked first, so text that mentions a directive does not count,
and neither does the first branch of an #if 0.

A call counts as a macro call when the file's own game, src/common or rsbs
#defines its name with parameters and declares no function of that name, or
when it is one of the EXTERNAL_MACROS. Files in src/common and rsbs see both
games. Directives inside an ordinary function call are legal and are not
reported, also when the function is called through an alias such as
CMD_REGISTER. When in doubt the check stays silent: a miss costs one late
build, a false report stops everyone.

After a conditional without an #else, and at each #else and #elif, the open
parentheses go back to what they were at the #if, so alternative openings of
one call do not count twice.

Known limits: a macro that a dependency defines (the display-list macros of
libultraship are such), a macro reached through an alias without parameters, a
name that is a macro in one file and a function in another of the same game,
and digraphs are not seen. There is no baseline file: the tree had no hit when
the check was added.

Usage:
  check-compile-traps.py              scan the checkout this script is in
  check-compile-traps.py --root DIR   scan another checkout
  check-compile-traps.py --self-test  prove that the scans can fail

Exit status: 0 clean, 1 hits (or a failed self-test), 2 nothing could be
scanned (a wrong argument, no git checkout, too few files).
"""

import re
import subprocess
import sys
import tempfile
from pathlib import Path

SUFFIXES = (".c", ".cc", ".cpp", ".h", ".hpp", ".inc")
ROOTS = ("src", "rsbs", "games")
# Fewer files than this means the listing broke, not that the tree shrank.
FLOOR = 4000

# Function-like macros the code calls and a dependency defines.
EXTERNAL_MACROS = re.compile(r"(SPDLOG_(TRACE|DEBUG|INFO|WARN|ERROR|CRITICAL)|assert)$")
# In C++ a keyword, whatever a C header of the game defines.
NEVER_MACROS = {"static_assert"}
DEFINE = re.compile(rb"^[ \t]*#[ \t]*define[ \t]+([A-Za-z_]\w*)\(", re.MULTILINE)
# A line that starts like a declaration: at least one other word before the name. It takes in too much on purpose.
DECLARED = re.compile(
    rb"^[ \t]*(?!(?:return|else|case|goto|throw|delete|new|co_return)\b)[A-Za-z_][\w:<>,\"*& \t]*[\"*& \t:]([A-Za-z_]\w*)\(",
    re.MULTILINE,
)
CALLEE = re.compile(r"([A-Za-z_]\w*)\s*$")
RAW_STRING = re.compile(r'"([^()\\\s]{0,16})\(')
PREFIXED_CHAR = re.compile(r"(?<!\w)(L|u|U|u8)$")
TEXT_DIRECTIVE = re.compile(r"#[ \t]*(error|warning|include|pragma)\b")


def defined_macros(data):
    """The names one file's bytes define as function-like macros."""
    return {name.decode("ascii") for name in DEFINE.findall(data.replace(b"\r", b"\n"))}


def declared_functions(data):
    """The names one file's bytes may declare as functions."""
    return {name.decode("ascii") for name in DECLARED.findall(data.replace(b"\r", b"\n"))}


def scope_of(name):
    """The part of the tree a file belongs to: one game, or the common code."""
    parts = name.split("/")
    return parts[1] if parts[0] == "games" and len(parts) > 2 else "common"


def macros_by_scope(sources):
    """For each scope of @p sources (a dict of name to bytes), the names that are macros and nothing else there."""
    defined = {}
    declared = {}
    for name, data in sources.items():
        defined.setdefault(scope_of(name), set()).update(defined_macros(data))
        declared.setdefault(scope_of(name), set()).update(declared_functions(data))
    result = {}
    for scope in defined:
        seen = defined.keys() if scope == "common" else {scope, "common"} & defined.keys()
        macros = set().union(*(defined[other] for other in seen))
        result[scope] = macros - set().union(*(declared[other] for other in seen)) - NEVER_MACROS
    return result


def blank(text):
    """@p text with comments and literals as spaces, and the lines whose string literal is left open."""
    out = []
    open_strings = []
    i = 0
    n = len(text)
    line = 1
    directive = False  # on a line such as #error or #pragma, whose text need not be C

    def skip_to(end):
        nonlocal i, line
        piece = text[i:end]
        out.append(re.sub(r"[^\n]", " ", piece))
        line += piece.count("\n")
        i = end

    def literal_end(quote):
        """The index after the closing @p quote, or None when the line ends first."""
        end = i + 1
        while end < n and text[end] != quote and text[end] != "\n":
            end += 2 if text[end] == "\\" else 1
        return end + 1 if end < n and text[end] == quote else None

    while i < n:
        c = text[i]
        if c == "\n":
            if not (i > 0 and text[i - 1] == "\\"):
                directive = False
            out.append(c)
            line += 1
            i += 1
        elif text.startswith("//", i):
            end = text.find("\n", i)
            while end > 0 and text[end - 1] == "\\":
                end = text.find("\n", end + 1)
            skip_to(n if end < 0 else end)
        elif text.startswith("/*", i):
            end = text.find("*/", i + 2)
            skip_to(n if end < 0 else end + 2)
        elif c == "#":
            directive = directive or TEXT_DIRECTIVE.match(text, i) is not None
            out.append(c)
            i += 1
        elif c == '"' and i > 0 and text[i - 1] == "R" and RAW_STRING.match(text, i):
            delimiter = RAW_STRING.match(text, i).group(1)
            end = text.find(")" + delimiter + '"', i)
            skip_to(n if end < 0 else end + len(delimiter) + 2)
        elif c == '"':
            end = literal_end(c)
            if end is None and not directive:
                open_strings.append(line)
                end = text.find("\n", i)
                end = n if end < 0 else end
            skip_to(i + 1 if end is None else end)
        elif c == "'":
            # After a letter or a digit this is a digit separator, or an apostrophe in prose: not a literal.
            before = text[max(0, i - 3) : i]
            separator = before[-1:].isalnum() and not PREFIXED_CHAR.search(before)
            end = None if separator else literal_end(c)
            skip_to(i + 1 if end is None else end)
        else:
            out.append(c)
            i += 1
    return "".join(out), open_strings


class Conditional:
    """One open #if: the calls open at it, whether it is an #if 0, and whether an #else was seen."""

    def __init__(self, calls, dead):
        self.calls = calls
        self.dead = dead
        self.has_else = False


def scan(text, macros):
    """(line, message) for every hit in one file's text; @p macros are the function-like macros of the tree."""
    clean, open_strings = blank(text.replace("\r\n", "\n").replace("\r", "\n"))
    hits = []
    dead_lines = set()
    calls = []  # (name, line) of every open parenthesis
    conditionals = []
    i = 0
    n = len(clean)
    line = 1
    line_start = True
    while i < n:
        c = clean[i]
        dead = any(conditional.dead for conditional in conditionals)
        if c == "\n":
            if dead:
                dead_lines.add(line)
            line += 1
            line_start = True
            i += 1
            continue
        if line_start and c == "#":
            first = line
            end = clean.find("\n", i)
            while end > 0 and clean[end - 1] == "\\":
                line += 1
                end = clean.find("\n", end + 1)
            end = n if end < 0 else end
            match = re.match(r"#\s*([a-z]+)\s*(.*)", clean[i:end])
            name, rest = (match.group(1), match.group(2).strip()) if match else ("", "")
            ours = conditionals[-1] if conditionals and name in ("else", "elif", "endif") else None
            # An #else of a dead branch belongs to live code when nothing further out is dead.
            if not any(conditional.dead for conditional in conditionals if conditional is not ours):
                open_calls = ours.calls if ours is not None and ours.dead else calls
                macro = next((x for x in reversed(open_calls) if x[0] in macros or EXTERNAL_MACROS.match(x[0])), None)
                if macro is not None:
                    hits.append((first, f"#{name} inside the call of {macro[0]}( opened on line {macro[1]}"))
            if name in ("if", "ifdef", "ifndef"):
                conditionals.append(Conditional(list(calls), name == "if" and rest == "0"))
            elif ours is not None and name == "endif":
                if not ours.has_else:
                    calls = ours.calls
                conditionals.pop()
            elif ours is not None:
                ours.has_else = ours.has_else or name == "else"
                ours.dead = name == "elif" and rest == "0"
                calls = list(ours.calls)
            i = end
            continue
        if not c.isspace():
            line_start = False
        if c == "(" and not dead:
            callee = CALLEE.search(clean, max(0, i - 80), i)
            calls.append((callee.group(1) if callee else "", line))
        elif c == ")" and not dead and calls:
            calls.pop()
        i += 1
    hits += [(at, "string literal is not closed on its line") for at in open_strings if at not in dead_lines]
    return sorted(hits)


def tracked_files(root):
    """The C and C++ files git tracks under ROOTS, or None when @p root is no checkout."""
    listed = subprocess.run(["git", "-C", str(root), "ls-files", "-z", "--", *ROOTS], capture_output=True)
    if listed.returncode != 0:
        print(listed.stderr.decode("utf-8", errors="replace").strip(), file=sys.stderr)
        return None
    return [name for name in listed.stdout.decode("utf-8").split("\0") if name.endswith(SUFFIXES)]


def run(root, names, floor):
    if names is None or len(names) < floor:
        print(f"REFUSED: {len(names or [])} files to scan, want at least {floor}", file=sys.stderr)
        return 2
    # A file deleted in the work tree and not committed yet is still listed.
    sources = {name: (root / name).read_bytes() for name in names if (root / name).is_file()}
    macros = macros_by_scope(sources)
    total = 0
    for name, data in sources.items():
        for line, message in scan(data.decode("utf-8", errors="replace"), macros[scope_of(name)]):
            total += 1
            print(f"{name}:{line}: {message}")
    if total:
        print(f"\n{total} compile trap(s). See the header of {Path(__file__).name} for the fix.", file=sys.stderr)
        return 1
    count = len(set().union(*macros.values()))
    print(f"OK: {len(sources)} files and {count} macros, no directive inside a macro call, no open string literal.")
    return 0


SELF_TEST_MACROS = {"COND_HOOK", "LOCATION", "MAX", "CHECK_A", "CHECK_B", "COND", "TODO", "WIDE", "HK"}

# (label, source, the lines that must be reported)
CASES = (
    ("a directive in a hook macro's lambda",
     'COND_HOOK(A, B, []() {\n    if (x) {\n#ifdef Y\n        f();\n#else\n        g();\n#endif\n    }\n});\n', [3, 5, 7]),
    ("the fix: the conditional in a function above",
     'static int T() {\n#ifdef Y\n    return 1;\n#else\n    return 2;\n#endif\n}\nCOND_HOOK(A, B, []() { f(T()); });\n', []),
    ("a directive in an ordinary call", "row.PreFunc([](Info& info) {\n#ifdef Y\n    f();\n#endif\n});\n", []),
    ("a directive in a call through an alias", 'CMD_REGISTER("give", {\n#ifdef Y\n  { "game" },\n#endif\n});\n', []),
    ("a directive in a call of an upper-case function", "s = CRC32C(\n#ifdef Y\n a\n#else\n b\n#endif\n);\n", []),
    ("a directive in a display-list function", "gSPDisplayList(POLY_OPA_DISP++,\n#ifdef Y\n a\n#endif\n);\n", []),
    ("a directive in a log macro", 'SPDLOG_INFO("{}",\n#ifdef Y\n a\n#endif\n);\n', [2, 4]),
    ("a macro with a short name", "HK(A, []() {\n#ifdef Y\n#endif\n});\n", [2, 3]),
    ("a macro call inside an ordinary call", "f(1,\n  MAX(a, b),\n#ifdef Y\n  2,\n#endif\n  3);\n", []),
    ("an ordinary call inside a macro call", "LOCATION(RC_X, f(a,\n#ifdef Y\n  b,\n#endif\n  c));\n", [2, 4]),
    ("two alternative openings of one call",
     "#ifdef Y\nif (CHECK_A(x) && (\n#else\nif (CHECK_B(x) && (\n#endif\n    y)) {\n}\nint z;\n#ifdef Y\nint q;\n#endif\n", []),
    ("text in an #if 0 block", '#if 0\nTODO(fix "this\n#ifdef Z\n#endif\n#endif\nint x;\n#ifdef Y\nint y;\n#endif\n', []),
    ("an #if 0 inside a macro call", "COND_HOOK(A,\n#if 0\n  b)\n#else\n  c\n#endif\n);\n#ifdef Y\n#endif\n", [2, 4, 6]),
    ("the live branch of an #if 0", "#if 0\n#else\nCOND_HOOK(A,\n#ifdef Y\n#endif\n);\n#endif\n", [4, 5]),
    ("a directive named in a comment and in a string",
     'LOCATION(RC_X, // #ifdef Y\n  f("#endif"), /*\n#else\n*/ b);\n', []),
    ("a macro definition over several lines", "#define COND(a, b) \\\n    f(a, \\\n      b)\nint x;\n", []),
    ("a line break inside a string", 'printf("a %d\n", 1);\n', [1, 2]),
    ("an escaped line end inside a string", 'const char* s = "a \\\nb";\n', []),
    ("a raw string over several lines", 'auto s = R"(a "\nb)";\nauto t = R"x(")" \n)x";\n', []),
    ("a quote as a character, a digit separator, an error line",
     "char c = '\"';\nint n = 1'000;\n#ifdef Y\n#error don't \"do this\n#endif\n", []),
    ("prefixed character literals",
     "x = { u'\"', L'\"', u8'\"', U'\"' };\nWIDE(L'\\\\');\nWIDE(L'(');\nWIDE(u8'(');\nint n = 0xFFu'0;\n#ifdef Y\n#endif\n", []),
    ("a comment opener in a pragma's text",
     '#pragma message("see /* here")\nCOND_HOOK(A, B, []() {\n#ifdef Y\n#endif\n});\n', [3, 4]),
    ("Windows line ends", 'COND_HOOK(A, B, []() {\r\n#ifdef Y\r\n#endif\r\n});\r\n', [2, 3]),
    ("old Macintosh line ends", "COND_HOOK(A, B, []() {\r#ifdef Y\r#endif\r});\r", [2, 3]),
)


def self_test():
    failures = 0

    def expect(label, ok):
        nonlocal failures
        failures += 0 if ok else 1
        print(f"self-test: {label}: {'ok' if ok else 'FAIL'}")

    for label, source, want in CASES:
        got = [line for line, _ in scan(source, SELF_TEST_MACROS)]
        expect(label if got == want else f"{label} (lines {got}, want {want})", got == want)
    names = defined_macros(b"#define A(x) x\r\n  #  define b_2(x, y) \\\n y\n#define ALIAS f\n#define PAREN (1)\n// #define\n")
    expect(f"only macros with parameters are collected ({sorted(names)})", names == {"A", "b_2"})
    names = declared_functions(
        b'  void f(int a);\nextern "C" Gfx* g(int);\nstd::string C::h() {\nreturn k(1);\nL(x, m(2));\nx = n(3);\n#define o p(4)\n'
    )
    expect(f"declarations are told from calls ({sorted(names)})", names == {"f", "g", "h"})
    scopes = macros_by_scope({
        "games/oot/a.h": b"#define LOG(x) x\n#define BOTH(x) x\n#define static_assert(x) x\nint BOTH(int);\n",
        "games/mm/a.h": b"void LOG(const char* x);\n#define MM_ONLY(x) x\n",
        "src/common/a.h": b"#define SHARED(x) x\n",
    })
    expect(
        f"a macro counts where no function has its name ({sorted((k, sorted(v)) for k, v in scopes.items())})",
        scopes == {"oot": {"LOG", "SHARED"}, "mm": {"MM_ONLY", "SHARED"}, "common": {"MM_ONLY", "SHARED"}},
    )
    with tempfile.TemporaryDirectory() as folder:
        root = Path(folder)
        (root / "macros.h").write_bytes(b"#define COND_HOOK(a, b, c) f(a, b, c)\n")
        (root / "bad.cpp").write_bytes(CASES[0][1].encode())
        (root / "good.cpp").write_bytes(CASES[1][1].encode())
        expect("a tree with a hit exits 1", run(root, ["macros.h", "good.cpp", "bad.cpp"], 1) == 1)
        expect("a clean tree exits 0", run(root, ["macros.h", "good.cpp"], 1) == 0)
        expect("too few files are refused", run(root, ["good.cpp"], 2) == 2)
        expect("a folder that is no checkout is refused", run(root, tracked_files(root), 1) == 2)
    if failures:
        print(f"self-test FAILED: {failures}", file=sys.stderr)
        return 1
    print("self-test passed")
    return 0


def main(argv):
    if argv == ["--self-test"]:
        return self_test()
    root = Path(__file__).resolve().parents[2]
    if len(argv) == 2 and argv[0] == "--root":
        root = Path(argv[1])
    elif argv:
        print(__doc__, file=sys.stderr)
        return 2
    return run(root, tracked_files(root), FLOOR)


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
