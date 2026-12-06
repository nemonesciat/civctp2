"""Write the empire traits and culture bonuses of doc/EMPIRE_TRAITS.md into the game data.

usage: apply_traits.py [--check] [--data DIR]

Reads the tables of doc/EMPIRE_TRAITS.md (the empire tables: Empire | Culture |
Traits | Why; the culture table: Culture | Empires | Culture bonus) and writes
  ctp2_data/default/gamedata/civilisation.txt   one block of trait fields per
                                                empire, between the markers
                                                "# Empire traits begin/end"
  ctp2_data/default/gamedata/citystyle.txt      the culture bonuses, likewise
so that the document is the one place to change a trait. Run it again after
editing the document. --check only reports what would change. --data writes
into another data folder (its default/gamedata) instead, for test runs that
must not touch the data a game in use reads.

Trait codes (see the document): P production, F food, T trade, S science,
W wonders (all "+X%"), H one content citizen, L/N/A land/naval/air attack
"+X%", HP one hit point, B one ship move, U military upkeep "-X%". Each
empire also gets TraitTier from its section (1 great, 2 major, 3 minor).
"""

import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
DOC = os.path.join(ROOT, 'doc', 'EMPIRE_TRAITS.md')
CIVS = os.path.join(ROOT, 'ctp2_data', 'default', 'gamedata', 'civilisation.txt')
STYLES = os.path.join(ROOT, 'ctp2_data', 'default', 'gamedata', 'citystyle.txt')
STRINGS = os.path.join(ROOT, 'ctp2_data', 'english', 'gamedata')

BEGIN = '\t# Empire traits begin (tools/traits/apply_traits.py from doc/EMPIRE_TRAITS.md)'
END = '\t# Empire traits end'

PERCENT_FIELDS = {'P': 'ProductionPercent', 'F': 'FoodPercent', 'T': 'CommercePercent',
                  'S': 'SciencePercent', 'W': 'WonderPercent',
                  'L': 'OffenseBonusLand', 'N': 'OffenseBonusWater', 'A': 'OffenseBonusAir',
                  'U': 'MilitaryUpkeepReduction'}
FLAG_FIELDS = {'H': ('HappyInc', 1), 'HP': ('IncreaseHp', 1), 'B': ('IncreaseBoatMovement', 100)}

CULTURES = {'Mediterranean': 'CITY_STYLE_ROMAN', 'Middle Eastern': 'CITY_STYLE_ARAB',
            'Far Eastern': 'CITY_STYLE_ASIAN', 'Northern European': 'CITY_STYLE_CASTLE',
            'Western': 'CITY_STYLE_PALACE', 'American': 'CITY_STYLE_AMERICAN',
            'African': 'CITY_STYLE_EGYPTAIN'}
CULTURE_FIELDS = {'trade': 'CommercePercent', 'science': 'SciencePercent',
                  'food': 'FoodPercent', 'production': 'ProductionPercent'}


def parse_traits(text):
    """'P +10%, L +15%, U -25% (25)' -> [(field, value), ...]"""
    fields = []
    for part in re.sub(r'\(\d+\)', '', text).split(','):
        part = part.strip()
        if not part:
            continue
        m = re.match(r'^(HP|[PFTSWLNAU])\s*([+-]\d+)%$', part)
        if m:
            code, pct = m.group(1), abs(int(m.group(2)))
            fields.append((PERCENT_FIELDS[code], '%.2f' % (pct / 100.0)))
            continue
        if part in FLAG_FIELDS:
            name, value = FLAG_FIELDS[part]
            fields.append((name, str(value)))
            continue
        sys.exit('cannot read trait "%s"' % part)
    return fields


def read_doc():
    doc = open(DOC, encoding='utf-8').read()
    empires = {}
    # The tier is the section an empire's row is in (TraitTier: the
    # Shuffled setting swaps traits within a tier).
    tiers = [(m.start(), t) for m, t in
             [(re.search(r'^### Great empires', doc, re.M), 1),
              (re.search(r'^### Major empires', doc, re.M), 2),
              (re.search(r'^### Minor nations', doc, re.M), 3)] if m]
    for m in re.finditer(r'^\| ([A-Z][A-Za-z ]+?) \| (%s) \| ([^|]+) \|' % '|'.join(CULTURES), doc, re.M):
        name, culture, traits = m.groups()
        tier = max([t for start, t in tiers if start < m.start()] or [0])
        fields = parse_traits(traits)
        if tier:
            fields.append(('TraitTier', str(tier)))
        empires[name] = (culture, fields)
    cultures = {}
    for culture, bonus in re.findall(r'^\| (%s) \([^)]*\) \| +\d+ \| ([^|]+) \|' % '|'.join(CULTURES), doc, re.M):
        fields = []
        for pct, what in re.findall(r'\+(\d+)% (\w+)', bonus):
            fields.append((CULTURE_FIELDS[what], '%.2f' % (int(pct) / 100.0)))
        cultures[CULTURES[culture]] = fields
    return empires, cultures


def plural_names():
    names = {}
    for f in os.listdir(STRINGS):
        if f.endswith('.txt'):
            for key, value in re.findall(r'^(\w+_PLURAL)\s+"([^"]*)"',
                                         open(os.path.join(STRINGS, f), encoding='latin-1').read(), re.M):
                names[key] = value
    return names


def set_block(body, fields, indent='\t'):
    """Replace (or add before the closing brace) the trait block of a record body."""
    body = re.sub(r'\r?\n' + re.escape(BEGIN) + r'.*?' + re.escape(END), '', body, flags=re.S)
    if not fields:
        return body
    lines = [BEGIN] + ['%s%-24s%s' % (indent, name, value) for name, value in fields] + [END]
    return body.rstrip() + '\n' + '\n'.join(lines)


def main():
    global CIVS, STYLES
    check = '--check' in sys.argv
    if '--data' in sys.argv:
        data = sys.argv[sys.argv.index('--data') + 1]
        CIVS = os.path.join(data, 'default', 'gamedata', 'civilisation.txt')
        STYLES = os.path.join(data, 'default', 'gamedata', 'citystyle.txt')
    empires, cultures = read_doc()
    names = plural_names()

    text = open(CIVS, encoding='latin-1', newline='').read()
    nl = '\r\n' if '\r\n' in text else '\n'
    text = text.replace(nl, '\n')
    done = set()

    def civ_block(m):
        key, body = m.group(1), m.group(2)
        plural = re.search(r'PluralCivName\s+(\w+)', body)
        name = names.get(plural.group(1)) if plural else None
        if name in empires:
            done.add(name)
            return m.group(0).replace(body, set_block(body, empires[name][1]) + '\n')
        return m.group(0)

    new = re.sub(r'^([A-Z][A-Z_]+)\s*#[^\n]*\n\s*\{\n(.*?)\n\}', civ_block, text, flags=re.M | re.S)
    missing = sorted(set(empires) - done)
    if missing:
        sys.exit('empires not found in civilisation.txt: %s' % ', '.join(missing))

    styles = open(STYLES, encoding='latin-1', newline='').read()
    snl = '\r\n' if '\r\n' in styles else '\n'
    styles = styles.replace(snl, '\n')

    def style_block(m):
        key, body = m.group(1), m.group(2)
        if key in cultures:
            return m.group(0).replace(body, set_block(body, cultures[key]) + '\n')
        return m.group(0)

    new_styles = re.sub(r'^(CITY_STYLE_\w+)\s*\{\n(.*?)\n\}', style_block, styles, flags=re.M | re.S)

    print('%d empires, %d cultures' % (len(done), len(cultures)))
    if check:
        print('civilisation.txt would change' if new != text else 'civilisation.txt is up to date')
        print('citystyle.txt would change' if new_styles != styles else 'citystyle.txt is up to date')
        return
    open(CIVS, 'w', encoding='latin-1', newline='').write(new.replace('\n', nl))
    open(STYLES, 'w', encoding='latin-1', newline='').write(new_styles.replace('\n', snl))


if __name__ == '__main__':
    main()
