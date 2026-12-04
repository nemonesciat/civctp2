"""Shared helpers for the AI benchmark scripts."""

import os
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))


def find_bench_dir(explicit=None):
    """The bench folder: --bench, else ctp2_code/ctp/x64-bench of this
    checkout, else of the main checkout (when run from a git worktree)."""
    if explicit:
        return os.path.abspath(explicit)
    candidates = [os.path.normpath(os.path.join(HERE, '..', '..', 'ctp2_code', 'ctp', 'x64-bench'))]
    try:
        common = subprocess.run(['git', 'rev-parse', '--path-format=absolute', '--git-common-dir'],
                                cwd=HERE, capture_output=True, text=True, check=True).stdout.strip()
        candidates.append(os.path.normpath(os.path.join(os.path.dirname(common), 'ctp2_code', 'ctp', 'x64-bench')))
    except (OSError, subprocess.CalledProcessError):
        pass
    for c in candidates:
        if os.path.isfile(os.path.join(c, 'ctp2.exe')):
            return c
    sys.exit('bench folder with ctp2.exe not found (tried %s); use --bench' % ', '.join(candidates))


def check_safe(arg):
    """The game looks for its -l (load) and -s (scenario) options anywhere in
    the command line, so other arguments must not contain them."""
    low = arg.lower()
    if '-l' in low or '-s' in low or ' ' in arg:
        sys.exit('argument %r contains "-l", "-s" or a space, which the game would misread; '
                 'use other names' % arg)


def start_game(bench, options, load=None):
    """Starts ctp2.exe in the bench folder (its working directory) and returns
    the process. load is a save game path relative to the bench folder."""
    for o in options:
        check_safe(o)
    args = []
    if load:
        if ' ' in load or '-s' in load.lower():
            sys.exit('save path %r must not contain spaces or "-s"' % load)
        args.append('-l' + load)
    args += options
    return subprocess.Popen([os.path.join(bench, 'ctp2.exe')] + args, cwd=bench,
                            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


def wait_game(proc, timeout, started):
    """Waits for a game started at time started; returns its status."""
    try:
        code = proc.wait(timeout=max(1, timeout - (time.time() - started)))
        return 'ok' if code == 0 else 'exit %d' % code
    except subprocess.TimeoutExpired:
        proc.kill()
        proc.wait()
        return 'timeout'
