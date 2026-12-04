"""Compares two AI benchmark result sets (see run.py).

    py -3.13 -I tools/aibench/compare.py baseline mychange
    py -3.13 -I tools/aibench/compare.py baseline            # summary of one set

Arguments are labels (folders in <bench>/results) or paths to result folders.
All numbers are values at the last turn of each game. "All civs" averages over
the civilisations of a game (barbarians excluded, eliminated civs count with
zero cities etc.) and then over the games; +- is the standard deviation
between games. "t" is Welch's t of the two sets of games; "paired t" compares
game by game (same start save and repeat, which run.py plays with the same
seed) and is used for the flag when every game has its partner. A difference
is flagged * when |t| is at least 2 and ** when at least 3 (needs two or more
games on each side). Games are meant to be deterministic, so that a change
that does nothing gives zero differences, but some nondeterminism is left (see
the README): two runs of the same build differ a little too.

Newer logs have extra columns (see EXTRA_METRICS); they are shown when at
least one of the sets has them ("-" for a set without them). wounded is a
snapshot, so it is averaged over all turns; the others are running totals.
"""

import argparse
import csv
import glob
import json
import math
import os
import sys
from collections import defaultdict

sys.dont_write_bytecode = True  # no __pycache__ in the source tree
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import common  # noqa: E402

METRICS = ['score', 'cities', 'population', 'advances', 'gold', 'military', 'units',
           'units_lost', 'knowledge', 'land']
# Columns added later; older result sets do not have them.
EXTRA_METRICS = ['wounded', 'hp_healed', 'fuel_lost', 'captured', 'razed', 'wounded_lost']
CHECKPOINTS = [25, 50, 100, 150, 200, 300]


class Game:
    def __init__(self, path, start):
        self.path = path
        self.start = start
        self.rows = []
        with open(path, newline='', encoding='latin-1') as f:
            for r in csv.DictReader(f):
                for k in r:
                    if k != 'civ':
                        r[k] = int(r[k])
                self.rows.append(r)
        self.turns = max((r['rel_turn'] for r in self.rows), default=0)
        self.final = {r['player']: r for r in self.rows if r['rel_turn'] == self.turns}
        per_turn = {}
        for r in self.rows:
            per_turn[r['rel_turn']] = r['turn_ms']
        self.turn_ms = [per_turn[t] for t in sorted(per_turn)]

    def civs(self):
        return [p for p in sorted(self.final) if p != 0]

    def has(self, metric):
        return bool(self.rows) and metric in self.rows[0]

    def civ_mean(self, metric, turn=None):
        if not self.has(metric):
            return None
        rows = self.final if turn is None else {r['player']: r for r in self.rows if r['rel_turn'] == turn}
        vals = [rows[p][metric] for p in rows if p != 0]
        return sum(vals) / len(vals) if vals else None

    def turn_mean(self, metric):
        """Mean over all turns (rel_turn >= 1) and civs."""
        if not self.has(metric):
            return None
        vals = [r[metric] for r in self.rows if r['player'] != 0 and r['rel_turn'] >= 1]
        return sum(vals) / len(vals) if vals else None


class ResultSet:
    def __init__(self, arg, bench):
        path = arg if os.path.isdir(arg) else os.path.join(bench, 'results', arg)
        if not os.path.isdir(path):
            sys.exit('no result set %s' % arg)
        self.path = path
        self.label = os.path.basename(os.path.normpath(path))
        self.manifest = {}
        mf = os.path.join(path, 'manifest.json')
        if os.path.isfile(mf):
            with open(mf) as f:
                self.manifest = json.load(f)
        status = {g['csv']: g for g in self.manifest.get('games', [])}
        self.games = []
        self.failed = []
        for p in sorted(glob.glob(os.path.join(path, '*.csv'))):
            name = os.path.basename(p)
            start = name.rsplit('_r', 1)[0]
            g = Game(p, start)
            st = status.get(name, {}).get('status', 'ok')
            if st != 'ok':
                self.failed.append((name, st, g.turns))
            if g.turns > 0:
                self.games.append(g)
        self.target = self.manifest.get('turns') or max((g.turns for g in self.games), default=0)

    def starts(self):
        return sorted({g.start for g in self.games})

    def has(self, metric):
        return any(g.has(metric) for g in self.games)


def mean_sd(vals):
    vals = [v for v in vals if v is not None]
    if not vals:
        return None, None, 0
    m = sum(vals) / len(vals)
    sd = math.sqrt(sum((v - m) ** 2 for v in vals) / (len(vals) - 1)) if len(vals) > 1 else 0.0
    return m, sd, len(vals)


def welch_t(a, b):
    ma, sa, na = mean_sd(a)
    mb, sb, nb = mean_sd(b)
    if na < 2 or nb < 2:
        return None
    se = math.sqrt(sa * sa / na + sb * sb / nb)
    if se == 0:
        return 0.0 if ma == mb else math.inf
    return (mb - ma) / se


def flag(t):
    if t is None:
        return ''
    return '**' if abs(t) >= 3 else '*' if abs(t) >= 2 else ''


def fmt(v, digits=1):
    if v is None:
        return '-'
    if abs(v) >= 1000:
        return '%.0f' % v
    return '%.*f' % (digits, v)


def table(header, rows):
    widths = [max(len(str(x)) for x in col) for col in zip(header, *rows)]
    line = lambda r: '  '.join(str(x).rjust(w) if i else str(x).ljust(w) for i, (x, w) in enumerate(zip(r, widths)))
    print(line(header))
    print('  '.join('-' * w for w in widths))
    for r in rows:
        print(line(r))



def describe(rs):
    m = rs.manifest
    print('%s: %d games (%s), %s turns, %s' % (
        rs.label, len(rs.games), ', '.join(rs.starts()), rs.target,
        ('commit %s%s' % (m['git']['commit'][:9], ' (dirty)' if m['git'].get('dirty') else ''))
        if m.get('git', {}).get('commit') else 'no manifest'))
    short = [g for g in rs.games if g.turns < rs.target]
    for name, st, turns in rs.failed:
        print('  FAILED %s: %s after %d turns' % (name, st, turns))
    for g in short:
        if not any(f[0] == os.path.basename(g.path) for f in rs.failed):
            print('  SHORT %s: %d of %d turns' % (os.path.basename(g.path), g.turns, rs.target))


def paired_t(da, db):
    """t of the per-game differences for games present in both sets (same
    start save and repeat, so the same seed when run.py reseeded)."""
    keys = sorted(set(da) & set(db))
    diffs = [db[k] - da[k] for k in keys if da[k] is not None and db[k] is not None]
    m, sd, n = mean_sd(diffs)
    if n < 2:
        return None, n
    if sd == 0:
        return (0.0 if m == 0 else math.inf), n
    return m / (sd / math.sqrt(n)), n


def per_game(rs, fn):
    return {os.path.basename(g.path): fn(g) for g in rs.games}


def summary_rows(a, b):
    rows = []
    items = [(mt, lambda g, mt=mt: g.civ_mean(mt)) for mt in METRICS]
    items.append(('alive civs', lambda g: sum(1 for p in g.civs() if g.final[p]['alive'])))
    for mt in EXTRA_METRICS:
        if a.has(mt) or (b is not None and b.has(mt)):
            if mt == 'wounded':
                items.append(('wounded (avg)', lambda g: g.turn_mean('wounded')))
            else:
                items.append((mt, lambda g, mt=mt: g.civ_mean(mt)))
    items.append(('turn ms (mean)', lambda g: sum(g.turn_ms) / len(g.turn_ms) if g.turn_ms else None))
    items.append(('turn ms (last 10)', lambda g: sum(g.turn_ms[-10:]) / len(g.turn_ms[-10:]) if g.turn_ms else None))
    items.append(('game seconds', lambda g: sum(g.turn_ms) / 1000.0))
    for name, fn in items:
        da = per_game(a, fn)
        va = list(da.values())
        ma, sa, na = mean_sd(va)
        if b is None:
            rows.append([name, fmt(ma), fmt(sa), na])
            continue
        db = per_game(b, fn)
        vb = list(db.values())
        mb, sb, nb = mean_sd(vb)
        t = welch_t(va, vb)
        pt, pn = paired_t(da, db)
        pct = '-' if not ma or mb is None else '%+.1f%%' % (100.0 * (mb - ma) / abs(ma))
        best = pt if pt is not None and pn == len(va) == len(vb) else t
        rows.append([name, '%s +- %s' % (fmt(ma), fmt(sa)), '%s +- %s' % (fmt(mb), fmt(sb)),
                     fmt(None if ma is None or mb is None else mb - ma), pct,
                     '-' if t is None else '%.1f' % t, '-' if pt is None else '%.1f' % pt, flag(best)])
    return rows


def per_civ(rs):
    """(start, player) -> (civ, {metric: [final values]})"""
    out = {}
    for g in rs.games:
        for p in g.civs():
            r = g.final[p]
            civ, vals = out.setdefault((g.start, p), (r['civ'], defaultdict(list)))
            for mt in METRICS + EXTRA_METRICS + ['alive']:
                vals[mt].append(r.get(mt))
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('a', help='baseline label or folder')
    ap.add_argument('b', nargs='?', help='label or folder to compare with the baseline')
    ap.add_argument('--bench', help='bench folder (default: ctp2_code/ctp/x64-bench)')
    ap.add_argument('--civ-metrics', default='score,cities,population,advances,military,units_lost',
                    help='metrics in the per civ table')
    args = ap.parse_args()

    bench = None
    if not (os.path.isdir(args.a) and (args.b is None or os.path.isdir(args.b))):
        bench = common.find_bench_dir(args.bench)
    a = ResultSet(args.a, bench)
    b = ResultSet(args.b, bench) if args.b else None

    describe(a)
    if b:
        describe(b)
        if a.starts() != b.starts():
            print('WARNING: the start saves differ; overall averages are not comparable')
        if a.target != b.target:
            print('WARNING: different numbers of turns (%s vs %s)' % (a.target, b.target))
    print()

    print('All civs, final turn (mean over civs, then games):')
    if b:
        table(['metric', a.label, b.label, 'diff', 'diff %', 't', 'paired t', ''], summary_rows(a, b))
    else:
        table(['metric', 'mean', 'sd', 'games'], summary_rows(a, None))
    print()

    print('Average score by turn:')
    cps = [c for c in CHECKPOINTS if c <= max(a.target, b.target if b else 0)]
    rows = []
    for c in cps:
        va = [g.civ_mean('score', c) for g in a.games]
        row = [str(c), fmt(mean_sd(va)[0])]
        if b:
            vb = [g.civ_mean('score', c) for g in b.games]
            t = welch_t(va, vb)
            row += [fmt(mean_sd(vb)[0]), flag(t)]
        rows.append(row)
    table(['turn', a.label] + ([b.label, ''] if b else []), rows)
    print()

    metrics = [m for m in args.civ_metrics.split(',') if m in METRICS + EXTRA_METRICS]
    print('Per civ (start save / player / civ), final turn, mean over repeats%s:'
          % ('; A -> B' if b else ''))
    ca = per_civ(a)
    cb = per_civ(b) if b else {}
    rows = []
    for key in sorted(set(ca) | set(cb)):
        civ = (ca.get(key) or cb.get(key))[0]
        row = [key[0], str(key[1]), civ]
        for mt in metrics + ['alive']:
            va = ca[key][1][mt] if key in ca else []
            ma = mean_sd(va)[0]
            if b:
                vb = cb[key][1][mt] if key in cb else []
                mb = mean_sd(vb)[0]
                t = welch_t(va, vb)
                row.append('%s>%s%s' % (fmt(ma, 1 if mt == 'alive' else 0), fmt(mb, 1 if mt == 'alive' else 0), flag(t)))
            else:
                row.append(fmt(ma, 1 if mt == 'alive' else 0))
        rows.append(row)
    table(['start', 'pl', 'civ'] + metrics + ['alive'], rows)
    return 0


if __name__ == '__main__':
    sys.exit(main())
