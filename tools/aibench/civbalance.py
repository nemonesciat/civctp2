"""How each empire does against the others in its games, for balancing traits.

usage: civbalance.py RESULTS [BASELINE] [--metric score] [--min 3]

RESULTS and BASELINE may each be several result sets joined by commas; their
games are pooled.

For each game of a result set (folder under <bench>/results, or a path), each
empire's value of the metric at the last turn is divided by the mean of the
empires of that game (barbarians left out; an empire that died counts with
what it had). These relative values are averaged per empire over all the games
it played. With a BASELINE result set, the change is shown too.

Use result sets from many start saves with random empires (for example the
civsNN starts), so that start positions even out.
"""

import argparse
import csv
import glob
import math
import os
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import common  # noqa: E402


def relative(path, metric):
    """{civ: [relative values]} over the games of a result set."""
    out = {}
    for p in sorted(glob.glob(os.path.join(path, '*.csv'))):
        with open(p, newline='', encoding='latin-1') as f:
            rows = [r for r in csv.DictReader(f) if r['player'] != '0']
        if not rows:
            continue
        last = max(int(r['rel_turn']) for r in rows)
        final = {}
        for r in rows:
            if int(r['rel_turn']) <= last:
                final[r['player']] = r          # the last row of each player
        vals = [(r['civ'], float(r[metric])) for r in final.values()]
        mean = sum(v for _, v in vals) / len(vals)
        if mean <= 0:
            continue
        for civ, v in vals:
            out.setdefault(civ, []).append(v / mean)
    return out


def stats(vals):
    n = len(vals)
    m = sum(vals) / n
    sd = math.sqrt(sum((v - m) ** 2 for v in vals) / (n - 1)) if n > 1 else 0.0
    return m, sd / math.sqrt(n) if n else 0.0, n


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('results')
    ap.add_argument('baseline', nargs='?')
    ap.add_argument('--metric', default='score')
    ap.add_argument('--min', type=int, default=3, help='leave out empires with fewer games')
    args = ap.parse_args()
    bench = common.find_bench_dir(None)

    def resolve(a):
        return a if os.path.isdir(a) else os.path.join(bench, 'results', a)

    def pooled(arg):
        out = {}
        for part in arg.split(','):
            for civ, vals in relative(resolve(part), args.metric).items():
                out.setdefault(civ, []).extend(vals)
        return out

    res = pooled(args.results)
    base = pooled(args.baseline) if args.baseline else {}

    rows = []
    for civ, vals in res.items():
        if len(vals) < args.min:
            continue
        m, se, n = stats(vals)
        bm = stats(base[civ])[0] if civ in base and len(base[civ]) >= args.min else None
        rows.append((m, civ, se, n, bm))
    rows.sort(reverse=True)

    print('%s relative to the game mean (1.00 = average)%s' %
          (args.metric, ', baseline %s' % args.baseline if args.baseline else ''))
    print('%-18s %6s %6s %4s %9s' % ('empire', 'mean', '+-se', 'n', 'baseline'))
    for m, civ, se, n, bm in rows:
        print('%-18s %6.2f %6.2f %4d %9s' % (civ, m, se, n, '%.2f' % bm if bm is not None else '-'))
    spread = [r[0] for r in rows]
    if spread:
        print('spread of means: %.2f .. %.2f (sd %.2f) over %d empires' %
              (min(spread), max(spread), stats(spread)[1] * math.sqrt(len(spread)), len(spread)))


if __name__ == '__main__':
    main()
