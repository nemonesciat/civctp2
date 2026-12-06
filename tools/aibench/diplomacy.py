"""Diplomacy figures of benchmark result sets (columns alliances, pacts, wars, power).

usage: diplomacy.py LABEL [LABEL ...]

For each result set (a folder under x64-bench/results, or a path) and for the
turns 50, 100 and 150 after the start, averaged over its games:
  alliances, pacts, wars,  per living empire (each agreement counts once for
  peace, embassies         each side; peace and embassies only in newer sets)
  lead power share         the strongest empire's share of all power
  lead score share         the best scoring empire's share of all score
  lead/second              the strongest empire's power over the second's
  fear a leader            share of empires that fear a runaway leader
  best regard              each empire's highest regard for one it has met
                           (500 neutral, 700 friend, 900 allied)
Barbarians (player 0) are left out. Older result sets without the diplomacy
columns are skipped.
"""

import csv
import glob
import os
import sys

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import common  # noqa: E402

TURNS = [50, 100, 150]


def game_rows(path):
    with open(path, newline='', encoding='latin-1') as f:
        rows = list(csv.DictReader(f))
    if not rows or 'alliances' not in rows[0]:
        return None
    by_turn = {}
    for r in rows:
        if r['player'] == '0' or r['alive'] != '1':
            continue
        by_turn.setdefault(int(r['rel_turn']), []).append(r)
    return by_turn


def figures(rows):
    n = len(rows)
    power = sorted((int(r['power']) for r in rows), reverse=True)
    score = sorted((int(r['score']) for r in rows), reverse=True)
    total_power = sum(power) or 1
    total_score = sum(score) or 1
    return {
        'alliances': sum(int(r['alliances']) for r in rows) / n,
        'pacts': sum(int(r['pacts']) for r in rows) / n,
        'wars': sum(int(r['wars']) for r in rows) / n,
        'peace': sum(int(r.get('peace') or 0) for r in rows) / n,
        'embassies': sum(int(r.get('embassies') or 0) for r in rows) / n,
        'lead power share': power[0] / total_power,
        'lead score share': score[0] / total_score,
        'lead/second': power[0] / power[1] if len(power) > 1 and power[1] else 0.0,
        # share of empires that fear a runaway leader (column fears, newer sets)
        'fear a leader': sum(1 for r in rows if int(r.get('fears') or 0) > 0) / n,
        # highest regard for a met empire (column best_regard, newer sets)
        'best regard': sum(int(r.get('best_regard') or 0) for r in rows) / n,
    }


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    bench = common.find_bench_dir(None)
    for label in sys.argv[1:]:
        path = label if os.path.isdir(label) else os.path.join(bench, 'results', label)
        games = [g for g in (game_rows(p) for p in sorted(glob.glob(os.path.join(path, '*.csv')))) if g]
        print('%s: %d games' % (label, len(games)))
        if not games:
            continue
        names = list(figures(next(iter(games[0].values()))).keys())
        print('  %-18s' % 'turn' + ''.join('%10d' % t for t in TURNS))
        for name in names:
            line = '  %-18s' % name
            for t in TURNS:
                vals = [figures(g[t])[name] for g in games if t in g and len(g[t]) > 1]
                line += '%10.3f' % (sum(vals) / len(vals)) if vals else '%10s' % '-'
            print(line)


if __name__ == '__main__':
    main()
