"""Creates the benchmark start positions in <bench>/saves/.

Each start is a new game set up from the bench folder's userprofile.txt (rules,
difficulty, map plug-ins) with a fixed random seed, player count and map size,
saved at the beginning of the first human turn - the same state as a save
made by hand right after starting a game. The game exits after saving.

    py -3.13 -I tools/aibench/make_starts.py            # the default set
    py -3.13 -I tools/aibench/make_starts.py --name mystart --seed 42 --players 8 --mapsize 1
"""

import argparse
import os
import sys
import time

sys.dont_write_bytecode = True  # no __pycache__ in the source tree
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import common  # noqa: E402

# name, seed, players (including the barbarians), map size (0 small .. 3 gigantic)
DEFAULT_STARTS = [
    ('start1_medium8', 1001, 8, 1),
    ('start2_large8', 2002, 8, 2),
    ('start3_small6', 3003, 6, 0),
    ('start4_medium8', 4004, 8, 1),
    ('start5_large8', 5005, 8, 2),
    ('start6_gigantic8', 6006, 8, 3),
]


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--bench', help='bench folder (default: ctp2_code/ctp/x64-bench)')
    ap.add_argument('--name')
    ap.add_argument('--seed', type=int)
    ap.add_argument('--players', type=int, default=8)
    ap.add_argument('--mapsize', type=int, default=1)
    ap.add_argument('--display', type=int, default=1)
    ap.add_argument('--force', action='store_true', help='overwrite existing saves')
    args = ap.parse_args()

    bench = common.find_bench_dir(args.bench)
    os.makedirs(os.path.join(bench, 'saves'), exist_ok=True)
    starts = [(args.name, args.seed, args.players, args.mapsize)] if args.name else DEFAULT_STARTS
    failed = 0
    for name, seed, players, mapsize in starts:
        save = os.path.join('saves', name + '.c2g')
        if os.path.exists(os.path.join(bench, save)) and not args.force:
            print('%s exists, skipped (--force to recreate)' % save)
            continue
        opts = ['aibenchnew:%d' % seed, 'aibenchplayers:%d' % players, 'aibenchmapsize:%d' % mapsize,
                'aibenchsave:' + save, 'aibenchout:' + os.path.join('saves', name + '.csv')]
        if args.display >= 0:
            opts.append('windowdisplay:%d' % args.display)
        started = time.time()
        proc = common.start_game(bench, opts)
        status = common.wait_game(proc, 600, started)
        ok = os.path.isfile(os.path.join(bench, save))
        failed += not ok
        print('%s: seed %d, %d players, map size %d: %s, %s (%.0f s)'
              % (save, seed, players, mapsize, status, 'saved' if ok else 'NOT SAVED', time.time() - started))
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
