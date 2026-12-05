"""Copy the prebuilt libraries into a git worktree, so it only builds the game.

usage: prime_worktree.py WORKTREE [--from CHECKOUT] [--build] [--jobs N]

A fresh worktree has no build outputs, so building the solution compiles every
library first (FFmpeg, anet, tiff, zlib, FreeType, the map generators and the
database generator): 15 to 30 minutes before the game itself. These libraries
almost never change. This script copies their finished outputs from a checkout
that has built them (default: the main checkout, i.e. the first entry of
`git worktree list`):

  ctp2_code/msvc/                         FFmpeg headers and import libraries
  ctp2_code/libs/**/x64/Release/*.lib     anet, tiff, zlib, FreeType
  ctp2_code/mapgen/*/x64/Final/*.lib      map generators
  ctp2_code/gs/dbgen/x64/ctpdb.exe        database code generator
  ctp2_code/ctp/x64/{*.dll,dll/}          the DLLs the game loads at run time

Then build only the game project (--build does this), not the solution:

  MSBuild ctp2_code\\ctp\\civctp.vcxproj /p:Configuration=Final-SDL /p:Platform=x64
          /p:SolutionDir=<worktree>\\ctp2_code\\ctp\\

The game project links the libraries by path, so it needs nothing else. If a
branch changes a library itself, build the whole solution instead.
"""

import argparse
import os
import shutil
import subprocess
import sys
import time
from pathlib import Path

sys.dont_write_bytecode = True

MSBUILD = r"C:\Program Files\Microsoft Visual Studio\2022\Community\MSBuild\Current\Bin\amd64\MSBuild.exe"

# (folder, accepted suffixes) of ignored build outputs to copy, relative to the checkout.
SOURCES = [
    ("ctp2_code/msvc", None),                      # everything: include/, lib/, licenses/
    ("ctp2_code/libs", (".lib",)),
    ("ctp2_code/mapgen", (".lib",)),
    ("ctp2_code/gs/dbgen", (".exe",)),
    ("ctp2_code/ctp/x64", (".dll",)),
]
SKIP_PARTS = {"debug", "logging", "debug-sdl", "logging-sdl"}   # other configurations


def git(cwd, *args):
    return subprocess.run(["git", *args], cwd=cwd, capture_output=True, text=True, check=True).stdout


def main_checkout(worktree):
    first = git(worktree, "worktree", "list", "--porcelain").splitlines()[0]
    return Path(first.split(" ", 1)[1])


def outputs(checkout):
    listed = git(checkout, "ls-files", "--others", "--ignored", "--exclude-standard", "--",
                 *[s for s, _ in SOURCES]).splitlines()
    for rel in listed:
        parts = {p.lower() for p in Path(rel).parts}
        if parts & SKIP_PARTS:
            continue
        for folder, suffixes in SOURCES:
            if rel.startswith(folder + "/") and (suffixes is None or rel.lower().endswith(suffixes)):
                # Only DLLs next to the game, not other things in x64/ (saves, logs).
                if folder == "ctp2_code/ctp/x64" and rel.lower().endswith("ctp2.exe"):
                    continue
                yield rel
                break


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("worktree")
    ap.add_argument("--from", dest="source", help="checkout to copy from (default: the main checkout)")
    ap.add_argument("--build", action="store_true", help="then build the game project (Final-SDL x64)")
    ap.add_argument("--jobs", type=int, default=3, help="parallel compiles for --build (default 3)")
    args = ap.parse_args()

    worktree = Path(args.worktree).resolve()
    source = Path(args.source).resolve() if args.source else main_checkout(worktree)
    if source == worktree:
        sys.exit("the worktree is the source checkout: nothing to copy")

    files = list(outputs(source))
    needed = ["ctp2_code/gs/dbgen/x64/ctpdb.exe", "ctp2_code/msvc/lib/x64/libavcodec.lib"]
    missing = [n for n in needed if n not in files]
    if missing:
        sys.exit("%s has not been built (missing %s): build the solution there first"
                 % (source, ", ".join(missing)))

    copied = 0
    for rel in files:
        src, dst = source / rel, worktree / rel
        if dst.exists() and dst.stat().st_size == src.stat().st_size and dst.stat().st_mtime >= src.stat().st_mtime:
            continue
        dst.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(src, dst)
        copied += 1
    print("copied %d of %d prebuilt files from %s" % (copied, len(files), source))

    if args.build:
        env = dict(os.environ, CDKDIR=str(worktree / "bin"))
        cmd = [MSBUILD, str(worktree / "ctp2_code/ctp/civctp.vcxproj"), "/m:%d" % args.jobs,
               "/p:Configuration=Final-SDL", "/p:Platform=x64", "/p:CL_MPCount=%d" % args.jobs,
               "/p:SolutionDir=%s\\" % (worktree / "ctp2_code/ctp"), "/v:minimal", "/nologo"]
        t0 = time.time()
        r = subprocess.run(cmd, env=env)
        print("game build %s in %.0f s" % ("OK" if r.returncode == 0 else "FAILED", time.time() - t0))
        sys.exit(r.returncode)


if __name__ == "__main__":
    main()
