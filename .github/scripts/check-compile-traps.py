#!/usr/bin/env python3
"""Two compile breaks that only the long builds used to find (source-level, build-free).

Why this exists
---------------
Both mistakes below are easy to write in this tree, invisible in review, and
accepted by clang-format. Each has reached a build more than once, and a
Windows build takes most of an hour to say so.

  1. DIRECTIVE scan: a preprocessor directive (#ifdef, #else, #endif, ...)
     between the parentheses of a function-like macro call. The standard
     leaves it undefined. GCC and Clang accept it, so Linux and macOS stay
     green; MSVC rejects it (C2121 "'#': invalid character"). The usual way in
     is an RSBS_SINGLE_EXECUTABLE conditional written inside a lambda that is
     an argument of COND_HOOK, COND_VB_SHOULD or a LOCATION macro.
     The fix is a small function above the call that holds the conditional
     (games/mm/2s2h/Enhancements/Cheats/Infinite.cpp,
     MM_InfiniteMoney_RupeeTarget).

  2. STRING scan: a "..." literal that is still open at the end of its line.
     Every compiler rejects it; the usual way in is a scripted edit that
     turned a \\n escape into a real line break.

What it reads
-------------
Every tracked C and C++ file under src/, rsbs/ and games/. Comments and
literals are blanked first, so text that mentions a directive does not count.
A macro is recognised by its name: upper case, digits and underscores, three
characters or more. A lower-case macro (Ship's hook helpers have none) is not
seen. A directive inside an ordinary function call is legal and is not
reported. At #else and #elif the open parentheses go back to what they were at
the matching #if, so two alternative openings of one call do not count twice.
Text inside an #if 0 block is scanned too.

There is no baseline: the tree had no hit when the check was added, and a hit
is always a build that fails on at least one platform.

Usage:
  check-compile-traps.py              scan the checkout this script is in
  check-compile-traps.py --root DIR   scan another checkout
  check-compile-traps.py --self-test  prove that the scans can fail

Exit status: 0 clean, 1 hits (or a failed self-test), 2 nothing to scan.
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

MACRO_NAME = re.compile(r"[A-Z][A-Z0-9_]{2,}$")
CALLEE = re.compile(r"([A-Za-z_]\w*)\s*$")
RAW_STRING = re.compile(r'"([^()\\\s]{0,16})\(')


def blank(text):
    """@p text with comments and literals as spaces, and the lines whose string literal is left open."""
    out = []
    open_strings = []
    i = 0
    n = len(text)
    line = 1

    def skip_to(end):
        nonlocal i, line
        piece = text[i:end]
        out.append(re.sub(r"[^\n]", " ", piece))
        line += piece.count("\n")
        i = end

    directive = False  # inside a #error, #warning or #include line, whose text is not C
    while i < n:
        c = text[i]
        if c == "\n":
            if not (i > 0 and text[i - 1] == "\\"):
                directive = False
            out.append(c)
            line += 1
            i += 1
        elif text.startswith("//", i):
            end = i
            while True:
                end = text.find("\n", end)
                if end < 0:
                    end = n
                    break
                if text[end - 1] != "\\":
                    break
                end += 1
            skip_to(end)
        elif text.startswith("/*", i):
            end = text.find("*/", i + 2)
            skip_to(n if end < 0 else end + 2)
        elif c == "#":
            directive = bool(re.match(r"#[ \t]*(error|warning|include|pragma)\b", text[i : i + 40]))
            out.append(c)
            i += 1
        elif c in "\"'" and directive:
            out.append(" ")
            i += 1
        elif c == '"' and i > 0 and text[i - 1] == "R" and RAW_STRING.match(text, i):
            delimiter = RAW_STRING.match(text, i).group(1)
            end = text.find(")" + delimiter + '"', i)
            skip_to(n if end < 0 else end + len(delimiter) + 2)
        elif c == "'" and i > 0 and text[i - 1].isalnum():
            out.append(" ")  # a digit separator, or an apostrophe in prose
            i += 1
        elif c in "\"'":
            end = i + 1
            while end < n and text[end] != c and text[end] != "\n":
                end += 2 if text[end] == "\\" else 1
            if c == '"' and (end >= n or text[end] == "\n"):
                open_strings.append(line)
                skip_to(min(end, n))
            else:
                skip_to(min(end + (1 if end < n and text[end] == c else 0), n))
        else:
            out.append(c)
            i += 1
    return "".join(out), open_strings


def scan(text):
    """(line, message) for every hit in one file's text."""
    text = text.replace("\r\n", "\n")
    clean, open_strings = blank(text)
    hits = [(line, "string literal is not closed on its line") for line in open_strings]
    calls = []  # (name, line) of every open parenthesis
    conditionals = []  # the open parentheses at each enclosing #if
    i = 0
    n = len(clean)
    line = 1
    line_start = True
    while i < n:
        c = clean[i]
        if c == "\n":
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
            match = re.match(r"#\s*([a-z]+)", clean[i:end])
            name = match.group(1) if match else ""
            macro = next((call for call in reversed(calls) if MACRO_NAME.match(call[0])), None)
            if macro is not None:
                hits.append((first, f"#{name} inside the call of {macro[0]}( opened on line {macro[1]}"))
            if name in ("if", "ifdef", "ifndef"):
                conditionals.append(list(calls))
            elif name in ("else", "elif") and conditionals:
                calls = list(conditionals[-1])
            elif name == "endif" and conditionals:
                conditionals.pop()
            i = end
            continue
        if not c.isspace():
            line_start = False
        if c == "(":
            callee = CALLEE.search(clean, max(0, i - 80), i)
            calls.append((callee.group(1) if callee else "", line))
        elif c == ")" and calls:
            calls.pop()
        i += 1
    return sorted(hits)


def tracked_files(root):
    listed = subprocess.run(
        ["git", "-C", str(root), "ls-files", "-z", "--", *ROOTS], capture_output=True, check=True
    ).stdout.decode("utf-8")
    return [name for name in listed.split("\0") if name.endswith(SUFFIXES)]


def run(root, names, floor):
    if len(names) < floor:
        print(f"REFUSED: {len(names)} files to scan, want at least {floor}: the listing is broken", file=sys.stderr)
        return 2
    total = 0
    for name in names:
        path = root / name
        if not path.is_file():
            continue  # deleted in the work tree and not committed yet
        for line, message in scan(path.read_bytes().decode("utf-8", errors="replace")):
            total += 1
            print(f"{name}:{line}: {message}")
    if total:
        print(f"\n{total} compile trap(s). See the header of {Path(__file__).name} for the fix.", file=sys.stderr)
        return 1
    print(f"OK: {len(names)} files, no directive inside a macro call and no open string literal.")
    return 0


# (label, source, the lines that must be reported)
CASES = (
    ("a directive in a hook macro's lambda",
     'COND_HOOK(A, B, []() {\n    if (x) {\n#ifdef Y\n        f();\n#else\n        g();\n#endif\n    }\n});\n', [3, 5, 7]),
    ("the fix: the conditional in a function above",
     'static int T() {\n#ifdef Y\n    return 1;\n#else\n    return 2;\n#endif\n}\nCOND_HOOK(A, B, []() { f(T()); });\n', []),
    ("a directive in an ordinary call",
     "row.PreFunc([](Info& info) {\n#ifdef Y\n    f();\n#endif\n});\n", []),
    ("a macro call inside an ordinary call",
     "f(1,\n  MAX(a, b),\n#ifdef Y\n  2,\n#endif\n  3);\n", []),
    ("an ordinary call inside a macro call",
     "LOCATION(RC_X, f(a,\n#ifdef Y\n  b,\n#endif\n  c));\n", [2, 4]),
    ("two alternative openings of one call",
     "#ifdef Y\nif (CHECK_A(x) && (\n#else\nif (CHECK_B(x) && (\n#endif\n    y)) {\n}\nint z;\n#ifdef Y\nint q;\n#endif\n", []),
    ("a directive named in a comment and in a string",
     'LOCATION(RC_X, // #ifdef Y\n  f("#endif"), /*\n#else\n*/ b);\n', []),
    ("a macro definition over several lines",
     "#define COND(a, b) \\\n    f(a, \\\n      b)\nint x;\n", []),
    ("a line break inside a string", 'printf("a %d\n", 1);\n', [1, 2]),
    ("an escaped line end inside a string", 'const char* s = "a \\\nb";\n', []),
    ("a raw string over several lines", 'auto s = R"(a "\nb)";\nauto t = R"x(")" \n)x";\n', []),
    ("a quote as a character, a digit separator, an error line",
     "char c = '\"';\nint n = 1'000;\n#ifdef Y\n#error don't \"do this\n#endif\n", []),
    ("Windows line ends", 'COND_HOOK(A, B, []() {\r\n#ifdef Y\r\n#endif\r\n});\r\n', [2, 3]),
)


def self_test():
    failures = 0

    def expect(label, ok):
        nonlocal failures
        failures += 0 if ok else 1
        print(f"self-test: {label}: {'ok' if ok else 'FAIL'}")

    for label, source, want in CASES:
        got = [line for line, _ in scan(source)]
        expect(label if got == want else f"{label} (lines {got}, want {want})", got == want)
    with tempfile.TemporaryDirectory() as folder:
        root = Path(folder)
        (root / "bad.cpp").write_bytes(CASES[0][1].encode())
        (root / "good.cpp").write_bytes(CASES[1][1].encode())
        expect("a tree with a hit exits 1", run(root, ["good.cpp", "bad.cpp"], 1) == 1)
        expect("a clean tree exits 0", run(root, ["good.cpp"], 1) == 0)
        expect("an empty listing is refused", run(root, [], 1) == 2)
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
