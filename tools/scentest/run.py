"""Runs scenario tests: SLIC scripts that set up a situation in a small saved
game, let it play for a few turns and check the result (see README.md).

Every test tools/scentest/tests/<name>.slc (or the ones named) is copied to
<bench>/scentest/ and played from the start save with
    -l<save> scentest:scentest/<name>.slc scentestout:scentest/<name>.txt
         aibench:<turns> windowdisplay:<n>
The game writes PASS/FAIL lines to the result file and exits with 0 (all
checks passed), 1 (a check failed) or 2 (error). A table of the results is
printed at the end; the script exits with 1 unless every test passed.

The start save (default saves/scentest_small3.c2g in the bench folder: a new
small map with two civilisations and the barbarians, fixed seed) is created
first if it does not exist yet.

Examples:
    py -3.13 -I tools/scentest/run.py
    py -3.13 -I tools/scentest/run.py wonder_building_everywhere --exe ctp2-scen.exe
"""

import argparse
import glob
import os
import shutil
import subprocess
import sys
import time

sys.dont_write_bytecode = True  # no __pycache__ in the source tree
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 'aibench'))
import common  # noqa: E402  (tools/aibench/common.py)

DEFAULT_SAVE = 'scentest_small3'
DEFAULT_SEED = 3890236
DEFAULT_PLAYERS = 3     # including the barbarians
DEFAULT_MAPSIZE = 0     # small


def test_turns(path):
    """Rounds a test asks for itself, with a line '// scentest-turns: <n>'; 0 if none."""
    with open(path, encoding='utf-8', errors='replace') as f:
        for line in f:
            if line.startswith('// scentest-turns:'):
                return int(line.split(':', 1)[1])
    return 0


def test_options(path):
    """Game options a test asks for, with a line '// scentest-options: <opt> ...'."""
    with open(path, encoding='utf-8', errors='replace') as f:
        for line in f:
            if line.startswith('// scentest-options:'):
                return line.split(':', 1)[1].split()
    return []


def start(bench, exe, options, load=None):
    for o in options:
        common.check_safe(o)
    args = [os.path.join(bench, exe)]
    if load:
        common.check_safe(load)
        args.append('-l' + load)
    args += options
    return subprocess.Popen(args, cwd=bench, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


def make_save(bench, exe, save, seed, players, mapsize, display):
    """Creates the start save (a new game saved at its first turn)."""
    opts = ['aibenchnew:%d' % seed, 'aibenchplayers:%d' % players, 'aibenchmapsize:%d' % mapsize,
            'aibenchsave:' + save, 'aibenchout:' + os.path.splitext(save)[0] + '.csv']
    if display >= 0:
        opts.append('windowdisplay:%d' % display)
    print('creating start save %s (seed %d, %d players, map size %d)' % (save, seed, players, mapsize),
          flush=True)
    started = time.time()
    status = common.wait_game(start(bench, exe, opts), 600, started)
    if not os.path.isfile(os.path.join(bench, save)):
        sys.exit('start save not created (%s)' % status)


def read_result(path):
    """Returns (result, [lines]) of a result file; result None if missing."""
    if not os.path.isfile(path):
        return None, []
    with open(path, encoding='latin-1') as f:
        lines = f.read().splitlines()
    result = None
    for line in lines:
        if line.startswith('RESULT '):
            result = line.split()[1]
    return result, lines


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('tests', nargs='*', help='test names or .slc files (default: all tests/*.slc)')
    ap.add_argument('--bench', help='bench folder (default: ctp2_code/ctp/x64-bench)')
    ap.add_argument('--exe', default='ctp2.exe', help='game executable in the bench folder')
    ap.add_argument('--save', default=DEFAULT_SAVE, help='start save name in <bench>/saves (no extension)')
    ap.add_argument('--seed', type=int, default=DEFAULT_SEED, help='seed when creating the start save')
    ap.add_argument('--players', type=int, default=DEFAULT_PLAYERS)
    ap.add_argument('--mapsize', type=int, default=DEFAULT_MAPSIZE)
    ap.add_argument('--remake-save', action='store_true', help='create the start save again')
    ap.add_argument('--turns', type=int, default=10, help='rounds a test may play (default 10)')
    ap.add_argument('--timeout', type=int, default=300, help='seconds per test')
    ap.add_argument('--jobs', type=int, default=1, help='tests run at the same time (at most 2)')
    ap.add_argument('--display', type=int, default=1, help='SDL display index for the windows (-1: default)')
    ap.add_argument('--watch', action='store_true', help='play animations (slow)')
    ap.add_argument('--verbose', '-v', action='store_true', help='print every result line')
    args = ap.parse_args()

    bench = common.find_bench_dir(args.bench)
    if not os.path.isfile(os.path.join(bench, args.exe)):
        sys.exit('%s not found in %s' % (args.exe, bench))

    tests = []
    for t in args.tests or sorted(glob.glob(os.path.join(HERE, 'tests', '*.slc'))):
        path = t if t.endswith('.slc') and os.path.isfile(t) else os.path.join(HERE, 'tests', t + '.slc')
        if not os.path.isfile(path):
            sys.exit('test not found: %s' % t)
        tests.append((os.path.splitext(os.path.basename(path))[0], path))
    if not tests:
        sys.exit('no tests')

    save = 'saves/%s.c2g' % args.save
    if args.remake_save or not os.path.isfile(os.path.join(bench, save)):
        os.makedirs(os.path.join(bench, 'saves'), exist_ok=True)
        if os.path.isfile(os.path.join(bench, save)):
            os.remove(os.path.join(bench, save))
        make_save(bench, args.exe, save, args.seed, args.players, args.mapsize, args.display)

    os.makedirs(os.path.join(bench, 'scentest'), exist_ok=True)
    queue = list(tests)
    running = []
    results = []
    while queue or running:
        while queue and len(running) < max(1, min(2, args.jobs)):
            name, path = queue.pop(0)
            script = 'scentest/%s.slc' % name
            out = 'scentest/%s.txt' % name
            shutil.copyfile(path, os.path.join(bench, script))
            if os.path.isfile(os.path.join(bench, out)):
                os.remove(os.path.join(bench, out))
            opts = ['scentest:' + script, 'scentestout:' + out, 'aibench:%d' % max(args.turns, test_turns(path))] + test_options(path)
            if args.display >= 0:
                opts.append('windowdisplay:%d' % args.display)
            if args.watch:
                opts.append('aibenchwatch')
            running.append((start(bench, args.exe, opts, load=save), time.time(), name, out))
            print('  started %s' % name, flush=True)
            time.sleep(2)  # let it create its window before the next one
        for item in list(running):
            proc, started, name, out = item
            if proc.poll() is None and time.time() - started < args.timeout:
                continue
            status = common.wait_game(proc, args.timeout, started)
            running.remove(item)
            result, lines = read_result(os.path.join(bench, out))
            if result is None:
                result = 'TIMEOUT' if status == 'timeout' else 'ERROR'
            passed = sum(1 for l in lines if l.startswith('PASS'))
            failed = sum(1 for l in lines if l.startswith('FAIL') or l.startswith('ERROR'))
            results.append((name, result, passed, failed, time.time() - started, status, lines))
            print('  %s: %s (%s, %.0f s)' % (name, result, status, time.time() - started), flush=True)
        time.sleep(0.5)

    print()
    width = max(len(r[0]) for r in results)
    print('%-*s  %-7s  %4s  %4s  %5s' % (width, 'test', 'result', 'pass', 'fail', 'secs'))
    for name, result, passed, failed, secs, status, lines in sorted(results):
        print('%-*s  %-7s  %4d  %4d  %5.0f' % (width, name, result, passed, failed, secs))
        for l in lines:
            if args.verbose or l.startswith('FAIL') or l.startswith('ERROR'):
                print('    ' + l)
    print('\nresult files in %s' % os.path.join(bench, 'scentest'))
    return 0 if all(r[1] == 'PASS' for r in results) else 1


if __name__ == '__main__':
    sys.exit(main())
