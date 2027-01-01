#!/usr/bin/env python3
"""pack.py <version> [--app]: makes ReSkate-PS5-kit-<version>.zip from this folder, and with --app also PPSA99224.zip from ../standalone.
Stops if anything that looks like a game file, a log, a save or a personal path is about to be packed."""
import os, sys, zipfile, re
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(HERE) if os.path.basename(HERE) == "tools" else HERE
KIT = ["README.md", "NOTICE.md", "LICENSE", "install.py", "game-files", "source", "tools", "art"]
BAD_NAME = re.compile(r"(?i)(^|/)(skate\.exe|reskate\.dll|.*\.(cas|cat|toc|sb|sqlite3|log|bak|orig)|mods|data|logs)(/|$)")
BAD_TEXT = [b"/Users/", b"192.168.", b"@gmail", b"sk-"]


def listed(base, names):
    for n in names:
        p = os.path.join(base, n)
        if os.path.isfile(p):
            yield n, p
        for r, ds, fs in os.walk(p):
            ds[:] = [d for d in ds if d != "__pycache__"]
            for f in fs:
                q = os.path.join(r, f); yield os.path.relpath(q, base).replace(os.sep, "/"), q


def check(rel, path, text=True):
    if BAD_NAME.search(rel): sys.exit("not packed, looks like a game or private file: " + rel)
    if text and not rel.lower().endswith((".png", ".jpg", ".dll")) and os.path.getsize(path) < (4 << 20):
        b = open(path, "rb").read()
        for t in BAD_TEXT:
            if t in b and not rel.endswith(("pack.py", "README.md")): sys.exit(f"not packed, holds {t!r}: {rel}")


def main():
    v = sys.argv[1]; out = os.path.join(ROOT, "out"); os.makedirs(out, exist_ok=True)
    z = os.path.join(out, f"ReSkate-PS5-kit-{v}.zip"); n = 0
    with zipfile.ZipFile(z, "w", zipfile.ZIP_DEFLATED) as k:
        for rel, p in listed(ROOT, KIT):
            check(rel, p); k.write(p, f"ReSkate-PS5-kit-{v}/{rel}"); n += 1
    print(z, n, "files", os.path.getsize(z) >> 10, "KB")
    if "--app" in sys.argv:
        app = os.path.join(os.path.dirname(ROOT), *(("standalone", "PPSA99224") if v.startswith("0.1.") else ("standalone", "next", "PPSA99224"))); z = os.path.join(out, "PPSA99224.zip"); n = 0
        with zipfile.ZipFile(z, "w", zipfile.ZIP_DEFLATED) as k:
            for rel, p in listed(app, os.listdir(app)):
                check(rel, p, text=False); k.write(p, "PPSA99224/" + rel); n += 1
        print(z, n, "files", os.path.getsize(z) >> 20, "MB")


if __name__ == "__main__":
    main()
