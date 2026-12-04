"""Runs AI benchmark games and collects their CSV logs.

For every start save and repeat, the game is started in the bench folder with
    -l<save> aibench:<turns> aibenchout:<csv> windowdisplay:<n>
and plays all civilisations by AI for <turns> turns. The CSVs (plus the game's
side logs) land in <bench>/results/<label>/, with a manifest.json describing
the run. Compare two labels with compare.py.

Example:
    py -3.13 -I tools/aibench/run.py --label baseline --turns 150 --repeats 3 --jobs 3
"""

import argparse
import datetime
import glob
import json
import os
import re
import subprocess
import sys
import time

sys.dont_write_bytecode = True  # no __pycache__ in the source tree
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import common  # noqa: E402


def git_info():
    def git(*a):
        try:
            return subprocess.run(['git'] + list(a), cwd=common.HERE, capture_output=True,
                                  text=True, check=True).stdout.strip()
        except (OSError, subprocess.CalledProcessError):
            return ''
    return {'commit': git('rev-parse', 'HEAD'), 'branch': git('rev-parse', '--abbrev-ref', 'HEAD'),
            'dirty': bool(git('status', '--porcelain', '--untracked-files=no'))}


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--label', required=True, help='name of the result set (letters, digits, _)')
    ap.add_argument('--turns', type=int, default=150)
    ap.add_argument('--repeats', type=int, default=1, help='games per start save')
    ap.add_argument('--starts', nargs='*', help='start saves (default: all saves/*.c2g in the bench folder)')
    ap.add_argument('--bench', help='bench folder (default: ctp2_code/ctp/x64-bench)')
    ap.add_argument('--jobs', type=int, default=1, help='games run at the same time')
    ap.add_argument('--timeout', type=int, default=0,
                    help='seconds per game before it is killed (default: 60 + 20 per turn)')
    ap.add_argument('--display', type=int, default=1, help='SDL display index for the windows (-1: default)')
    ap.add_argument('--watch', action='store_true', help='play animations (slow)')
    ap.add_argument('--no-reseed', action='store_true',
                    help='do not reseed: every repeat replays the save exactly (games are deterministic)')
    ap.add_argument('--opt', action='append', default=[],
                    help='extra game option, e.g. --opt aibenchcapture:1 (repeatable)')
    ap.add_argument('--force', action='store_true', help='overwrite an existing result set')
    args = ap.parse_args()

    if not re.fullmatch(r'[A-Za-z0-9_]+', args.label):
        sys.exit('label must only contain letters, digits and _')

    bench = common.find_bench_dir(args.bench)
    starts = args.starts or sorted(glob.glob(os.path.join(bench, 'saves', '*.c2g')))
    starts = [os.path.relpath(os.path.abspath(s), bench) for s in starts]
    if not starts:
        sys.exit('no start saves in %s' % os.path.join(bench, 'saves'))
    for s in starts:
        if not os.path.isfile(os.path.join(bench, s)):
            sys.exit('start save not found: %s' % s)

    rel_out = os.path.join('results', args.label)
    out = os.path.join(bench, rel_out)
    if os.path.isdir(out) and os.listdir(out) and not args.force:
        sys.exit('%s exists; use another label or --force' % out)
    os.makedirs(out, exist_ok=True)
    for f in glob.glob(os.path.join(out, '*')):
        os.remove(f)

    timeout = args.timeout or 60 + 20 * args.turns
    exe = os.path.join(bench, 'ctp2.exe')
    manifest = {
        'label': args.label, 'turns': args.turns, 'repeats': args.repeats,
        'reseed': not args.no_reseed, 'options': args.opt,
        'started': datetime.datetime.now().isoformat(timespec='seconds'),
        'exe_mtime': datetime.datetime.fromtimestamp(os.path.getmtime(exe)).isoformat(timespec='seconds'),
        'exe_size': os.path.getsize(exe), 'git': git_info(), 'starts': starts, 'games': [],
    }

    queue = []
    for s in starts:
        name = os.path.splitext(os.path.basename(s))[0]
        for r in range(1, args.repeats + 1):
            queue.append((s, name, r))

    print('%d games (%d start saves x %d), %d turns, %d at a time, timeout %d s'
          % (len(queue), len(starts), args.repeats, args.turns, args.jobs, timeout))
    running = []
    t0 = time.time()
    while queue or running:
        while queue and len(running) < max(1, args.jobs):
            s, name, r = queue.pop(0)
            csv = os.path.join(rel_out, '%s_r%d.csv' % (name, r))
            opts = ['aibench:%d' % args.turns, 'aibenchout:' + csv]
            if args.display >= 0:
                opts.append('windowdisplay:%d' % args.display)
            if not args.no_reseed:
                # Repeat r uses seed r in every run, so two result sets play
                # the same variants and can be compared game by game.
                opts.append('aibenchseed:%d' % r)
            if args.watch:
                opts.append('aibenchwatch')
            opts += args.opt
            proc = common.start_game(bench, opts, load=s)
            running.append((proc, time.time(), s, name, r, csv))
            print('  started %s repeat %d' % (name, r), flush=True)
            time.sleep(2)  # let it create its window before the next one
        for item in list(running):
            proc, started, s, name, r, csv = item
            if proc.poll() is None and time.time() - started < timeout:
                continue
            status = common.wait_game(proc, timeout, started)
            running.remove(item)
            secs = time.time() - started
            turns_done = 0
            path = os.path.join(bench, csv)
            if os.path.isfile(path):
                with open(path, encoding='latin-1') as f:
                    rows = f.read().splitlines()[1:]
                if rows:
                    turns_done = int(rows[-1].split(',')[1])
            if status == 'ok' and turns_done < args.turns:
                status = 'incomplete'
            manifest['games'].append({'start': s, 'name': name, 'repeat': r, 'csv': os.path.basename(csv),
                                      'status': status, 'seconds': round(secs, 1), 'turns': turns_done})
            print('  %s repeat %d: %s, %d turns, %.0f s' % (name, r, status, turns_done, secs), flush=True)
        time.sleep(1)

    manifest['finished'] = datetime.datetime.now().isoformat(timespec='seconds')
    manifest['wall_seconds'] = round(time.time() - t0, 1)
    with open(os.path.join(out, 'manifest.json'), 'w') as f:
        json.dump(manifest, f, indent=2)
    bad = [g for g in manifest['games'] if g['status'] != 'ok']
    print('done in %.0f s; %d of %d games ok; results in %s'
          % (manifest['wall_seconds'], len(manifest['games']) - len(bad), len(manifest['games']), out))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
