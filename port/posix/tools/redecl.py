#!/usr/bin/env python3
"""Give every block-scope `extern` variable in a translation unit its own name.

THE PROBLEM. Recovered decomp code often declares a ROM global inside a
function, and declares it again inside another function with a different type:
`extern int data_0209e650;` in one (used as `&data_0209e650`), `extern int
data_0209e650[];` in the next (used as `data_0209e650`). mwccarm and MSVC accept
that; clang does not, because both declarations name ONE C++ entity.

THE REWRITE (POSIX host only, applied to whole-TU host copies at build time):
each block-scope declaration

    extern T NAME<array/pointer suffix>;

becomes

    extern T NAME__xN<suffix> __asm__("NAME");

and NAME is renamed to NAME__xN from that declaration to the end of its block.
The asm label binds the renamed entity to the original linker symbol, so the
object code is the same as if clang had accepted the original: every use still
reads and writes the one ROM global. A C++ variable at namespace scope has an
unmangled symbol, so the label is the plain name; a declaration inside a named
namespace (whose symbol would be mangled) is left alone rather than guessed at.

The same pass handles a file-scope declaration that clang rejects for a
"different language linkage" against a later definition (an `extern "C"`
declaration of a variable, then a C++ definition): the declaration and its uses
up to the definition take the renamed entity, the definition keeps NAME.

Usage: redecl.py FILE [FILE ...]   (rewrites in place; idempotent)
"""
import re
import sys

MARK = "/* redecl.py: block-scope externs renamed (port/posix/tools/redecl.py) */\n"


def mask(src):
    """Same-length copy with comments, string/char literals and preprocessor
    lines blanked, so braces and identifiers can be found by position."""
    out = list(src)
    i, n = 0, len(src)
    line_start = True
    while i < n:
        c = src[i]
        if line_start and c in " \t":
            i += 1
            continue
        if line_start and c == "#":
            j = i
            while j < n:
                if src[j] == "\n" and src[j - 1] != "\\":
                    break
                j += 1
            for k in range(i, j):
                if out[k] != "\n":
                    out[k] = " "
            i = j
            continue
        line_start = c == "\n"
        if src.startswith("//", i):
            j = src.find("\n", i)
            j = n if j < 0 else j
            for k in range(i, j):
                out[k] = " "
            i = j
        elif src.startswith("/*", i):
            j = src.find("*/", i + 2)
            j = n if j < 0 else j + 2
            for k in range(i, j):
                if out[k] != "\n":
                    out[k] = " "
            i = j
        elif c in "\"'":
            j = i + 1
            while j < n and src[j] != c:
                j += 2 if src[j] == "\\" else 1
            for k in range(i + 1, min(j, n)):
                out[k] = " "
            i = j + 1
        else:
            i += 1
    return "".join(out)


OPENER_SKIP = re.compile(
    r'(?:\bextern\s+"C"\s*|\bnamespace\b[^;{}]*|\b(?:struct|class|union|enum)\b[^;{}()]*|=\s*)$')


NAMED_NS = re.compile(r'\bnamespace\s+[A-Za-z_]\w*\s*$')

# extern <type tokens> NAME <[...]...> ;
# extern <type> (*NAME)(args) ;   extern <type> (Class::*NAME[n])(args) ;
DECL = re.compile(
    r'\bextern\s+(?!"C")'
    r'(?P<type>[A-Za-z_][\w\s:<>,*&]*?[\s*&])'
    r'(?:(?P<name>[A-Za-z_]\w*)|\(\s*(?:[A-Za-z_]\w*\s*::\s*)?\*\s*(?P<pname>[A-Za-z_]\w*)'
    r'\s*(?:\[[^\]]*\]\s*)*\))'
    r'(?P<suffix>(?:\s*\[[^\]]*\])*(?:\s*\([^;{}]*\))?)\s*;')


def brace_kind(src, k):
    # The ORIGINAL text, not the mask: the mask blanks string contents, which
    # would turn `extern "C" {` into `extern " " {`.
    before = src[max(0, k - 200):k].rstrip()
    if NAMED_NS.search(before):
        return "ns"
    return "other" if OPENER_SKIP.search(before) else "code"


def find_decls(src, m):
    """Every block-scope extern variable declaration, in order:
    (start, semicolon, name, name position, block end). One pass: the brace
    stack is carried along, and each block's end is its matching brace."""
    match = {}
    stack = []
    for k, ch in enumerate(m):
        if ch == "{":
            stack.append(k)
        elif ch == "}" and stack:
            match[stack.pop()] = k
    hits = [h for h in DECL.finditer(m)]
    decls = []
    stack = []
    hi = 0
    for k, ch in enumerate(m):
        while hi < len(hits) and hits[hi].start() == k:
            h = hits[hi]
            hi += 1
            which = "name" if h.group("name") else "pname"
            if h.group("name") and "(" in h.group("suffix"):
                continue                  # a function declaration, not a variable
            kinds = [brace_kind(src, p) for p in stack]
            if "ns" in kinds or "code" not in kinds:
                continue                  # namespaced (mangled) or not in code
            inner = max(i for i, kd in enumerate(kinds) if kd == "code")
            bend = match.get(stack[inner], len(m))
            semi = m.rfind(";", h.start(), h.end())
            decls.append([h.start(), semi, h.group(which), h.start(which), bend])
        if ch == "{":
            stack.append(k)
        elif ch == "}" and stack:
            stack.pop()
    return decls


def rename_uses(region, name, new):
    """Whole-word name -> new in a code region, skipping comments, strings and
    member accesses (x.name, p->name, T::name)."""
    m = mask(region)
    pat = re.compile(r'(?<![\w.>:])' + re.escape(name) + r'\b')
    out, last = [], 0
    for hit in pat.finditer(m):
        s = hit.start()
        if m[max(0, s - 2):s] in ("->", "::"):
            continue
        out.append(region[last:s])
        out.append(new)
        last = hit.end()
    out.append(region[last:])
    return "".join(out)


def rewrite(src):
    if MARK in src:
        return src, 0
    decls = find_decls(src, mask(src))
    if not decls:
        return src, 0
    # Last first: an edit changes text only from its own declaration to its
    # block's end, so earlier declarations keep their start; any earlier block
    # that contains the edit has its end moved by the edit's length change.
    for idx in range(len(decls) - 1, -1, -1):
        dstart, semi, name, npos, bend = decls[idx]
        new = f"{name}__x{idx + 1}"
        head = src[dstart:npos] + new + src[npos + len(name):semi] + f' __asm__("{name}")'
        body = rename_uses(src[semi:bend], name, new)
        replacement = head + body
        delta = len(replacement) - (bend - dstart)
        src = src[:dstart] + replacement + src[bend:]
        for j in range(idx):
            if decls[j][4] >= bend:
                decls[j][4] += delta
    return MARK + src, len(decls)


FILE_DECL = re.compile(
    r'^[ \t]*(?P<lead>extern\s+"C"\s+)?(?P<ext>extern\s+)?'
    r'(?P<type>(?:const\s+|volatile\s+|struct\s+|unsigned\s+|signed\s+)*[A-Za-z_][\w:<>,]*[\s*&]+)'
    r'(?P<name>[A-Za-z_]\w*)\s*(?:\[[^\]]*\]\s*)*(?P<end>[=;])', re.M)


def c_regions(src, m):
    """[start, end) spans of file-scope `extern "C" { ... }` blocks."""
    spans, stack = [], []
    for k, ch in enumerate(m):
        if ch == "{":
            stack.append((k, len(stack) == 0 and re.search(r'\bextern\s+"C"\s*$', src[max(0, k - 40):k].rstrip() + " ")
                          is not None and src[max(0, k - 40):k].rstrip().endswith('"C"')))
        elif ch == "}" and stack:
            k0, is_c = stack.pop()
            if is_c:
                spans.append((k0, k))
    return spans


def fix_linkage(src):
    """A file-scope variable definition takes the language linkage of the first
    file-scope declaration of the same name. For a variable the symbol is the
    same either way; clang only refuses the mismatch. A C++ definition after a C
    declaration gets `extern "C"`; a C definition after a C++ declaration gets
    `extern "C++"`, which also overrides an enclosing extern "C" block."""
    m = mask(src)
    spans = c_regions(src, m)
    depth = [0] * (len(m) + 1)
    d = 0
    for k, ch in enumerate(m):
        depth[k] = d
        if ch == "{":
            d += 1
        elif ch == "}":
            d -= 1
    def in_c(pos):
        return any(a < pos < b for a, b in spans)
    def at_file_scope(pos):
        return depth[pos] == 0 or (depth[pos] == 1 and in_c(pos))
    first = {}
    edits = []
    # Matched on the original text (the mask blanks "C"), and kept only where
    # the name is code rather than a comment or a string.
    for h in FILE_DECL.finditer(src):
        pos = h.start("name")
        if m[pos] != src[pos] or m[h.start()] != src[h.start()]:
            continue
        if not at_file_scope(pos):
            continue
        if h.group("type").split()[0] in ("return", "typedef", "static", "else", "goto", "case"):
            continue
        name = h.group("name")
        lead = h.group("lead")
        linkage_c = bool(lead) or in_c(pos)
        is_def = h.group("end") == "=" and (not h.group("ext") or bool(lead))
        if name not in first:
            first[name] = linkage_c
            continue
        if not is_def or first[name] == linkage_c:
            continue
        if first[name]:
            edits.append((h.start("type"), 0, 'extern "C" '))
        elif lead:
            edits.append((h.start("lead"), len(lead), 'extern "C++" '))
        else:
            edits.append((h.start("type"), 0, 'extern "C++" '))
    for at, n, text in sorted(edits, reverse=True):
        src = src[:at] + text + src[at + n:]
    return src, len(edits)


def main():
    total = 0
    for path in sys.argv[1:]:
        with open(path, encoding="utf-8", errors="surrogateescape", newline="") as f:
            src = f.read()
        new, n = rewrite(src)
        new, n2 = fix_linkage(new)
        if n2 and MARK not in new:
            new = MARK + new
        n += n2
        if n:
            with open(path, "w", encoding="utf-8", errors="surrogateescape", newline="") as f:
                f.write(new)
        total += n
        print(f"redecl: {path}: {n} declaration(s) rewritten")
    return 0


if __name__ == "__main__":
    sys.exit(main())
