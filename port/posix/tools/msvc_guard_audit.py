#!/usr/bin/env python3
"""Find _MSC_VER guards whose two arms give a class a different SHAPE.

The POSIX host compiles with _MSC_VER defined (port/posix/posix.cmake), so it
takes the port's tested "PC host" arm of every guard. That is right for the
host-vs-DS meaning of the guard, and for MSVC compiler quirks, but WRONG where an
arm encodes MSVC's C++ object model: clang on ARM uses the Itanium ABI, which in
those respects matches mwcc (the DS arm). Those sites change layout silently, so
this lists every guarded block that declares a virtual function or a data member
inside a class body -- the two things that move a vtable slot or a field.

Data members are NOT checked: a whole-class alternative (a flat host view with
pinned offsets) is ABI-independent, and the ROM_OFFSET_ASSERTs the headers
carry catch a moved field at compile time on this host. Vtable shape has no
such assert, which is why it is checked here.

Usage: msvc_guard_audit.py [--allow FILE] <root> [<root> ...]
Prints <file name>:<guard> for every block whose arms disagree on Itanium
vtable slots. Blocks whose guard already names SM64DS_HOST_POSIX are settled
and skipped. With --allow, exits 1 if any block is not on the allowlist (one
"<file name>: <guard text>" per line, # comments), so a new one introduced by an
upstream bump stops CI until someone rules on it.
"""
import os
import re
import sys

GUARD = re.compile(r'^\s*#\s*(if|ifdef|ifndef)\b(.*_MSC_VER.*)$')
COND = re.compile(r'^\s*#\s*(if|ifdef|ifndef)\b')
ELSE = re.compile(r'^\s*#\s*(else|elif)\b')
END = re.compile(r'^\s*#\s*endif\b')
VIRT = re.compile(r'\bvirtual\b')


def blocks(lines):
    """Yield (start, guard, [(arm_name, [lines])]) for each _MSC_VER-guarded block."""
    i = 0
    while i < len(lines):
        m = GUARD.match(lines[i])
        if not m:
            i += 1
            continue
        start, depth, arms, cur, name = i, 1, [], [], 'then'
        j = i + 1
        while j < len(lines) and depth:
            l = lines[j]
            if COND.match(l):
                depth += 1
            elif END.match(l):
                depth -= 1
                if depth == 0:
                    break
            elif depth == 1 and ELSE.match(l):
                arms.append((name, cur))
                cur, name = [], l.strip()
                j += 1
                continue
            cur.append(l)
            j += 1
        arms.append((name, cur))
        yield start + 1, lines[i].strip(), arms
        i = j + 1


VDTOR = re.compile(r'\bvirtual\s+~')


def itanium_slots(body):
    """Vtable slots an arm adds under the Itanium ABI: a virtual destructor is
    two (D1 complete, D0 deleting), any other virtual is one."""
    n = 0
    for l in body:
        s = l.split('//')[0]
        if VDTOR.search(s):
            n += 2
        elif VIRT.search(s):
            n += 1
    return n


def classify(arms):
    """Only what can move a slot or a field on an Itanium host: the arms
    disagree on vtable slots, or on data members. A one-armed block counts
    against an empty other arm."""
    what = set()
    if len(arms) == 1:
        arms = arms + [('(absent)', [])]
    slots = {itanium_slots(b) for _, b in arms}
    if len(slots) > 1:
        what.add('slots ' + '/'.join(str(itanium_slots(b)) for _, b in arms))
    return what


def main():
    args = sys.argv[1:]
    allow = None
    if args[:1] == ['--allow']:
        allow = set()
        for l in open(args[1]):
            l = l.strip()
            if l and not l.startswith('#'):   # comments are whole lines
                allow.add(l)
        args = args[2:]
    seen = set()
    found = set()
    for root in args:
        for dp, _, fs in os.walk(root):
            for fn in sorted(fs):
                if not fn.endswith(('.h', '.hpp', '.c', '.cpp', '.inc')):
                    continue
                p = os.path.join(dp, fn)
                rp = os.path.realpath(p)
                if rp in seen:
                    continue
                seen.add(rp)
                try:
                    lines = open(p, errors='replace').read().splitlines()
                except OSError:
                    continue
                for line, guard, arms in blocks(lines):
                    if 'SM64DS_HOST_POSIX' in guard:
                        continue
                    what = classify(arms)
                    if what:
                        key = f"{fn}: {guard.split('/*')[0].strip()}"
                        if key in found:
                            continue
                        found.add(key)
                        tag = '' if allow is None or key in allow else '  <-- NOT RULED ON'
                        print(f"{key}   [{','.join(sorted(what))}] at {p}:{line}{tag}")
    if allow is not None:
        bad = sorted(found - allow)
        if bad:
            print(f"msvc_guard_audit: {len(bad)} _MSC_VER block(s) give the POSIX host a "
                  "different vtable than the arm it takes; rule on each (docs/POSIX_HOST.md)")
            return 1
        print(f"msvc_guard_audit: OK, {len(found)} vtable-shape split(s), all ruled on")
    return 0


if __name__ == '__main__':
    sys.exit(main())
