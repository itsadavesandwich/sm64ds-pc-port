#!/usr/bin/env python3
"""Compile-coverage survey of walk_window on a non-MSVC toolchain.

Why not just `ninja -k 0 walk_window`: CMake gives every object of a target an
order-only dependency on all of that target's generated sources, and some
generators (tools/facegen.py) need MSVC's undname.exe. With one generator
refusing, ninja schedules no object at all, which measures nothing. So this
reads the compilation database and runs each object's own compile command,
skipping only objects whose source is a generator output that does not exist.

Usage (from a configured build dir, after `ninja -k 0` has run the generators
that can run):
    python port/android/tools/ww_survey.py <build dir> [--jobs N] [--target T]

Prints a summary (compiled / failed / blocked) and the top error classes, with
quoted identifiers folded so one class is one line. Exit code is always 0: the
survey is a measurement, not a gate.
"""
import argparse
import collections
import concurrent.futures
import json
import os
import re
import subprocess
import sys


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("build_dir")
    ap.add_argument("--target", default="walk_window")
    ap.add_argument("--jobs", type=int, default=os.cpu_count() or 2)
    ap.add_argument("--top", type=int, default=40)
    ap.add_argument("--markdown", action="store_true")
    a = ap.parse_args()

    bd = os.path.abspath(a.build_dir)
    objs = subprocess.run(["ninja", "-C", bd, "-t", "inputs", a.target],
                          capture_output=True, text=True, check=True).stdout.split()
    objs = {o for o in objs if o.endswith(".o")}
    db = json.loads(subprocess.run(["ninja", "-C", bd, "-t", "compdb"],
                                   capture_output=True, text=True, check=True).stdout)

    runnable, blocked = [], 0
    for e in db:
        if e.get("output") not in objs:
            continue
        if not os.path.exists(e["file"]):
            blocked += 1
            continue
        runnable.append(e)

    def run(e):
        r = subprocess.run(e["command"], shell=True, cwd=e["directory"],
                           capture_output=True, text=True)
        return e["file"], r.returncode, r.stderr

    failed = {}
    classes = collections.Counter()
    with concurrent.futures.ThreadPoolExecutor(a.jobs) as ex:
        for src, rc, err in ex.map(run, runnable):
            if rc == 0:
                continue
            failed[src] = err
            seen = set()
            for m in re.finditer(r"error: (.*)", err):
                c = re.sub(r"'[^']*'", "'X'", m.group(1))
                c = re.sub(r"\b0x[0-9a-fA-F]+\b|\b\d+\b", "N", c)
                if c not in seen:          # count files per class, not lines
                    seen.add(c)
                    classes[c] += 1

    ok = len(runnable) - len(failed)
    fence = "```" if a.markdown else ""
    if a.markdown:
        print(f"## {a.target} object survey (non-MSVC)\n")
    print(f"objects: {len(objs)}  compiled: {ok}  failed: {len(failed)}  "
          f"blocked (generated source missing): {blocked}")
    print(fence)
    print("files  error class")
    for c, n in classes.most_common(a.top):
        print(f"{n:5d}  {c}")
    print(fence)
    with open(os.path.join(bd, "ww_survey_failures.txt"), "w") as f:
        for src, err in sorted(failed.items()):
            f.write(f"==== {src}\n{err}\n")
    return 0


if __name__ == "__main__":
    sys.exit(main())
