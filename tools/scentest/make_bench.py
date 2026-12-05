"""Creates a bench folder for a git worktree, so that tests run with the
worktree's game data (ctp2_data) changes.

The bench folder of the main checkout reads the main checkout's ctp2_data. A
worktree has the tracked data only (no Activision files), so its bench reads
the main checkout's data and puts the worktree's ctp2_data on top of it (the
RuleSets setting of userprofile.txt: extra data folders take priority).

    py -3.13 -I tools/scentest/make_bench.py --exe ctp2_code/ctp/x64/ctp2.exe
    py -3.13 -I tools/scentest/run.py --bench ctp2_code/ctp/x64-bench

Copies the DLLs, settings and scenario test start saves of the main bench
(not its executables or results) to <worktree>/ctp2_code/ctp/x64-bench and the
given executable as ctp2.exe. Run it again to update the executable.

--units-flag UNIT_X:Flag (repeatable) gives a unit type a flag that no unit of
the game has, for tests of features only mods use (e.g. CanCaptureTile): the
bench gets its own Units.txt with the flag, on top of the other data.
"""

import argparse
import glob
import os
import shutil
import subprocess
import sys

sys.dont_write_bytecode = True  # no __pycache__ in the source tree
HERE = os.path.dirname(os.path.abspath(__file__))
CHECKOUT = os.path.normpath(os.path.join(HERE, '..', '..'))


def main_checkout():
    common = subprocess.run(['git', 'rev-parse', '--path-format=absolute', '--git-common-dir'],
                            cwd=HERE, capture_output=True, text=True, check=True).stdout.strip()
    return os.path.normpath(os.path.dirname(common))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--exe', required=True, help='game executable to copy as ctp2.exe')
    ap.add_argument('--source', help='bench folder to copy from (default: the main checkout\'s)')
    ap.add_argument('--units-flag', action='append', default=[], metavar='UNIT_X:Flag',
                    help='give a unit type a flag in the bench\'s own Units.txt (for mod-only features)')
    args = ap.parse_args()

    main_root = main_checkout()
    source = os.path.abspath(args.source or os.path.join(main_root, 'ctp2_code', 'ctp', 'x64-bench'))
    target = os.path.join(CHECKOUT, 'ctp2_code', 'ctp', 'x64-bench')
    if os.path.normcase(source) == os.path.normcase(target):
        sys.exit('this is the main checkout: use its bench folder as it is')
    if not os.path.isfile(os.path.join(source, 'civpaths.txt')):
        sys.exit('no bench folder at %s' % source)

    os.makedirs(os.path.join(target, 'saves'), exist_ok=True)
    for f in os.listdir(source):
        p = os.path.join(source, f)
        if os.path.isfile(p) and not f.lower().endswith('.exe'):
            shutil.copy2(p, target)
    if os.path.isdir(os.path.join(target, 'dll')):
        shutil.rmtree(os.path.join(target, 'dll'))
    shutil.copytree(os.path.join(source, 'dll'), os.path.join(target, 'dll'))
    for s in glob.glob(os.path.join(source, 'saves', 'scentest_*.c2g')):
        shutil.copy2(s, os.path.join(target, 'saves'))
    shutil.copy2(args.exe, os.path.join(target, 'ctp2.exe'))

    # Base data and scenarios from the main checkout (relative paths: the
    # game reads civpaths.txt word by word, so no spaces)
    def rel(path):
        r = os.path.relpath(path, target)
        if ' ' in r:
            sys.exit('relative path %r contains a space' % r)
        return r

    with open(os.path.join(target, 'civpaths.txt'), encoding='latin-1', newline='') as f:
        lines = f.read().splitlines()
    lines = [rel(os.path.join(main_root, 'ctp2_data')) if l.strip().lower().endswith('ctp2_data')
             else rel(os.path.join(main_root, 'scenarios')) if l.strip().lower().endswith('scenarios')
             else l for l in lines]
    with open(os.path.join(target, 'civpaths.txt'), 'w', encoding='latin-1', newline='\r\n') as f:
        f.write('\n'.join(lines) + '\n')

    # The worktree's data on top
    profile = os.path.join(target, 'userprofile.txt')
    with open(profile, encoding='latin-1', newline='') as f:
        lines = f.read().splitlines()
    rulesets = 'RuleSets=' + rel(os.path.join(CHECKOUT, 'ctp2_data'))
    testdata = os.path.join(target, 'testdata')
    if os.path.isdir(testdata):
        shutil.rmtree(testdata)
    if args.units_flag:
        units = os.path.join(CHECKOUT, 'ctp2_data', 'default', 'gamedata', 'Units.txt')
        if not os.path.isfile(units):
            units = os.path.join(main_root, 'ctp2_data', 'default', 'gamedata', 'Units.txt')
        with open(units, 'rb') as f:
            data = f.read()
        nl = b'\r\n' if b'\r\n' in data else b'\n'
        for spec in args.units_flag:
            unit, flag = spec.split(':')
            head = unit.encode() + b' {' + nl
            if data.count(nl + head) != 1:
                sys.exit('unit type %s not found in %s' % (unit, units))
            data = data.replace(nl + head, nl + head + b'   ' + flag.encode() + nl)
        os.makedirs(os.path.join(testdata, 'default', 'gamedata'))
        with open(os.path.join(testdata, 'default', 'gamedata', 'Units.txt'), 'wb') as f:
            f.write(data)
        rulesets = 'RuleSets=' + rel(testdata) + ';' + rulesets[len('RuleSets='):]
    lines = [l for l in lines if not l.startswith('RuleSets=')] + [rulesets]
    with open(profile, 'w', encoding='latin-1', newline='\r\n') as f:
        f.write('\n'.join(lines) + '\n')

    print('bench folder %s: data %s with %s on top' % (target, rel(os.path.join(main_root, 'ctp2_data')),
                                                        rel(os.path.join(CHECKOUT, 'ctp2_data'))))
    for spec in args.units_flag:
        print('test data: %s' % spec)
    return 0


if __name__ == '__main__':
    sys.exit(main())
