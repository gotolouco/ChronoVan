#!/usr/bin/env python3
"""check_pack.py: the release gate for a ChronoVan pack override (tools\\check-pack.ps1 runs it with Nativ's Python).

usage: check_pack.py ROOT PIPELINE PACK_REL VERSION [--ref REF | --worktree]

ROOT       the project root (a git checkout)
PIPELINE   Nativ's pipeline folder (it holds packconf.py)
PACK_REL   the pack's path under ROOT with forward slashes, e.g. overrides/<TitleId>/pack.toml
VERSION    the game version whose settings are checked, e.g. 1.00

Reads the pack the way a release zip holds it: from git (REF, default HEAD; `git archive` zips that tree), or the file on
disk with --worktree. It is then read with Nativ's own packconf (read, then load for every version and every switch,
as `packconf.py --check` does for the packs Nativ ships; --check cannot be pointed at another pack) and, for VERSION,
FUNCTION_SEEDS must be words "0x<hex>:<kind>" separated by spaces, MODULES must hold libsmart, and there must be no
GENERATED setting. Exit 0 if all of it holds; otherwise one "FAIL <reason>" line and exit 1. Nothing in the pack changes.
"""
import argparse
import os
import re
import subprocess
import sys

BOM = b"\xef\xbb\xbf"
SEEDS = re.compile(r"0x[0-9A-Fa-f]+:[A-Za-z0-9]+(?: 0x[0-9A-Fa-f]+:[A-Za-z0-9]+)*")


def fail(msg):
    print("FAIL " + msg)
    sys.exit(1)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("root")
    ap.add_argument("pipeline")
    ap.add_argument("pack")
    ap.add_argument("version")
    ap.add_argument("--ref", default="HEAD")
    ap.add_argument("--worktree", action="store_true")
    a = ap.parse_args()

    disk = os.path.join(a.root, *a.pack.split("/"))
    if a.worktree:
        src = "the working tree"
        try:
            with open(disk, "rb") as f:
                data = f.read()
        except OSError as e:
            fail(f"cannot read {disk}: {e}")
    else:
        src = a.ref
        r = subprocess.run(["git", "-C", a.root, "show", f"{a.ref}:{a.pack}"], capture_output=True)
        if r.returncode:
            fail(f"{a.pack} is not in {a.ref}: {r.stderr.decode(errors='replace').strip()}")
        data = r.stdout
        try:
            with open(disk, "rb") as f:
                if f.read().replace(b"\r\n", b"\n") != data.replace(b"\r\n", b"\n"):
                    print(f"WARN the pack on disk differs from {a.ref}: the release zip holds {a.ref}, commit the change first")
        except OSError:
            pass
    if data.startswith(BOM):
        fail("the pack starts with a UTF-8 BOM: write it without one")

    work = os.path.join(a.root, "out", "_check_pack")
    os.makedirs(work, exist_ok=True)
    tmp = os.path.join(work, "pack.toml")
    with open(tmp, "wb") as f:
        f.write(data)

    sys.path.insert(0, a.pipeline)
    try:
        import packconf
    except ImportError as e:
        fail(f"cannot load packconf from {a.pipeline} ({e}); it needs the Python 3.11+ that tools\\setup.ps1 installs")

    try:
        settings, versions, when = packconf.read(tmp)
        if not settings.get("NAME"):
            fail("the pack has no NAME")
        if not versions:
            fail('the pack has no [versions."..."] table')
        if a.version not in versions:
            fail(f"version {a.version!r} is not in the pack (it has: {', '.join(versions)})")
        for ver in [""] + list(versions):
            for on in ([False, True] if when else [False]):
                packconf.load(tmp, ver, {s: "1" for s in when} if on else {})
        v = packconf.load(tmp, a.version)
    except packconf.PackError as e:
        fail(f"the pack does not parse: {e}")
    except Exception as e:  # a parse problem must show up, never pass silently
        fail(f"the pack check crashed: {type(e).__name__}: {e}")

    seeds = v.get("FUNCTION_SEEDS", "").strip()
    if not SEEDS.fullmatch(seeds):
        fail(f'FUNCTION_SEEDS for version {a.version} is empty or not words "0x<hex>:<kind>" separated by spaces (got {seeds!r})')
    if "libsmart" not in v.get("MODULES", "").split():
        fail("MODULES does not hold libsmart")
    if v.get("GENERATED"):
        fail("the pack has a GENERATED setting: Nativ would make the pack again and drop the override")
    print(f"ok     {a.pack} from {src}: version {a.version}, FUNCTION_SEEDS {seeds}")


if __name__ == "__main__":
    main()
