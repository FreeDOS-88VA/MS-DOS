#!/usr/bin/env python3
"""Check historical imports against an offline tsupplis/msdos40-kernel clone."""
import argparse
from pathlib import Path
import subprocess

VA = Path(__file__).resolve().parents[2]
B2 = "42f6da93110ad79112669bf0f9b1f5979f084056"
PATCHES = {
    "23106c354b430d128042f1f6099eeadd710b6d8d": [
        "kernel/dos/dev.asm", "kernel/dos/ctrlc.asm", "kernel/bios/msinit.asm",
        "commands/fastopen/fastseek.asm", "commands/format/format.asm"],
    "b4648be0a4096464e9ce5e6d59b75985e9b4c8b8": [
        "kernel/dos/disk3.asm", "kernel/dos/mknode.asm", "commands/graphics/grint2fh.asm"],
    "c015db406d7e47c463e8f19a8ec61a020e180416": [
        "kernel/ansi/ansiinit.asm", "kernel/ansi/ioctl.asm"],
}


def git(repo, *args):
    return subprocess.check_output(["git", "-C", str(repo), *args])


def hunks(repo, revision, path):
    diff = git(repo, "diff", "--no-ext-diff", "--no-textconv", "--no-color",
               "-U3", revision + "^", revision, "--", path)
    # Retain context and hunk boundaries, ignoring file and line numbers.
    return [part.partition(b"\n")[2] for part in diff.split(b"\n@@ ")[1:]]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("upstream", type=Path)
    parser.add_argument("--va-rev", default="HEAD", help="VA commit to compare with B2")
    args = parser.parse_args()
    target = git(VA, "rev-parse", "--verify", "--end-of-options",
                 args.va_rev + "^{commit}").decode().strip()
    for revision, paths in PATCHES.items():
        for path in paths:
            prefix, rest = path.split("/", 1)
            if rest.startswith("ansi/"):
                prefix = "dev"
            local = "v4.0/src/" + ({"commands": "CMD/", "kernel": "", "dev": "DEV/"}[prefix]
                                   + rest.upper())
            patch = hunks(args.upstream, revision, path)
            if not patch or patch != hunks(VA, B2, local):
                raise SystemExit("B2 hunk mismatch: " + local)
            if git(VA, "diff", "--no-ext-diff", "--name-only", B2, target, "--", local):
                raise SystemExit("Review changes since B2: " + local)
            print(revision[:7], local, "OK")


if __name__ == "__main__":
    main()
