#!/usr/bin/env python3
"""Works out src/game/rando_swordless.h: what else than a sword opens each of the randomizer's places.

usage: swordless.py path/to/oracles-randomizer-ng/randomizer > src/game/rando_swordless.h

That project (GPL-3.0) knows for every place what it takes. For each of ours this asks its graph: with the items our own rules
want there anyway and no sword, which others will do? What it can not tell stays with the sword.
"""
import itertools, os, re, sys, yaml

HERE = os.path.dirname(os.path.abspath(__file__))
TABLE = open(os.path.join(HERE, '../src/game/rando_data.h'), encoding='utf-8').read()
ROOT = sys.argv[1]
EXPLAIN = '-v' in sys.argv

# treasure id: name in the graph; the order of BITS is that of the header
IDS = {0x03: 'bombs', 0x04: 'cane', 0x06: 'boomerang', 0x08: 'magnet gloves', 0x0a: 'switch hook', 0x0f: 'seed shooter', 0x13: 'slingshot', 0x15: 'shovel',
       0x16: 'bracelet', 0x17: 'feather', 0x19: 'satchel', 0x2e: 'flippers', 0x4a: 'flippers', 0x25: 'echoes', 0x26: 'currents', 0x27: 'ages'}
SEASON = ['spring', 'summer', 'autumn', 'winter']
BITS = ['bombs', 'satchel', 'boomerang', 'magic boomerang', 'cane', 'switch hook', 'bracelet', 'feather', 'shovel', 'flippers', 'seed shooter', 'slingshot', 'magnet gloves']
TWICE = {'magic boomerang': 'boomerang', 'power glove': 'bracelet', 'long hook': 'switch hook', 'cape': 'feather', 'hyper slingshot': 'slingshot', 'mermaid suit': 'flippers', 'noble sword': 'sword'}
# Not in the pool, so where the original game has it. Trees need a blade or the rod to give seeds; ember seeds come with the satchel, and
# more of them from Vasu as long as Link has no sword (rando_supplies).
FIXED = [{
    'start': [], 'lynna city': [], 'ember seeds': ['satchel'], 'graveyard key': ['grave under tree'], 'cheval rope': ["cheval's invention"], 'island chart': ["balloon guy's gift"],
    'crown key': ['goron elder'], 'mermaid key': ['goron dance, with letter'], 'old mermaid key': ['big bang game'], 'tuni nut': ['patch'], 'bomb flower': ['defeat great moblin'],
    "ricky's gloves": ['south shore dirt'], 'mystery tree seeds': ['deku forest tree'], 'scent tree seeds': ['crescent island tree'], 'pegasus tree seeds': ['rolling ridge west tree'],
    'gale tree seeds': ["ambi's palace tree"], 'nuun': ['lynna city', 'currents'],
}, {
    'start': [], 'ember seeds': ['satchel'], 'harvest ember seeds': ['satchel'], 'gnarled key': ['maku tree'], 'floodgate key': ["floodgate keeper's house"], 'dragon key': ['goron mountain, across pits'],
    "member's card": ['d3 boss'], 'rod': ['temple of seasons'], 'square jewel': ['spool swamp cave'], 'pyramid jewel': ['diving spot outside D4'],
    'x-shaped jewel': ["black beast's chest"], 'round jewel': ['old man in treehouse'], "master's plaque": ["master diver's challenge"], 'spring banana': ['spring banana tree'],
    'mystery tree seeds': ['woods of winter tree'], 'scent tree seeds': ['north horon tree'], 'pegasus tree seeds': ['spool swamp tree'], 'gale tree seeds': ['sunken city tree'],
    'ribbon': {'or': []}, 'star ore': ['subrosia seaside'], 'rusty bell': ['samasa desert pit'], 'north horon default winter': [], 'eastern suburbs default autumn': [],
    'woods of winter default summer': [], 'spool swamp default autumn': [], 'holodrum plain default spring': [], 'sunken city default summer': [], 'lost woods default autumn': [],
    'tarm ruins default spring': [], 'western coast default winter': [], 'temple remains default winter': [],
    'exit eastern suburbs portal': ['enter volcanoes east portal'], 'exit volcanoes east portal': ['enter eastern suburbs portal'], 'exit spool swamp portal': ['enter subrosia market portal'],
    'exit subrosia market portal': ['enter spool swamp portal'], 'exit mt. cucco portal': ['enter strange brothers portal'], 'exit strange brothers portal': ['enter mt. cucco portal'],
    'exit eyeglass lake portal': ['enter great furnace portal'], 'exit great furnace portal': ['enter eyeglass lake portal'], 'exit horon village portal': ['enter house of pirates portal'],
    'exit house of pirates portal': ['enter horon village portal'], 'exit temple remains lower portal': ['enter volcanoes west portal'], 'exit volcanoes west portal': ['enter temple remains lower portal'],
    'exit temple remains upper portal': ['enter d8 entrance portal'], 'exit d8 entrance portal': ['enter temple remains upper portal'],
}]
# Bombs hurt every ordinary enemy as a sword does (objectCollisionTable of both games). A boomerang only stuns most of them.
BOMBS_KILL = ['kill normal', 'kill normal no cane']
# To the end of a dungeon without the fight there: that is the boss's own matter, wherever he is.
PATHS = [{1: ['d1 wide room', 'break bush', 'd1 boss key'], 2: ['d2 color room', 'd2 boss key'], 3: ['d3 boss door', 'd3 boss key'], 4: ['d4 large floor puzzle', 'd4 boss key', 'switch hook'],
          5: ['d5 switch A', 'd5 boss key', 'cane'], 6: ['d6 past spinner', 'd6 boss key', 'mermaid suit', {'or': ['cape', 'any seed shooter', 'magic boomerang']}], 7: ['d7 boss key', 'flood d7'],
          8: ['d8 boss key', 'd8 tile room']},
         {1: ['d1 floormaster room', 'd1 boss key'], 2: ['d2 spinner', 'd2 boss key'], 3: ['d3 omuai stairs', 'd3 boss key'], 4: ['enter gohma'], 5: ['d5 post-syger', 'magnet gloves', 'd5 boss key', 'feather'],
          6: ['d6 pre-boss room', 'd6 boss key'], 7: ['d7 maze chest', 'd7 boss key'], 8: ['d8 SW crystal', 'd8 NW crystal', 'd8 boss key']}]
BOSSES = [{1: [['bracelet', 'satchel']], 2: [['bombs']], 3: [['satchel', 'seed shooter']], 6: [['satchel', 'seed shooter']], 7: [[]]},
          {2: [['bombs', 'bracelet']], 4: [['satchel', 'slingshot']], 5: [['magnet gloves']], 6: [['magic boomerang', 'satchel', 'slingshot']]}]
# Around the towns no story is in the way: these need what they need and nothing of what comes before them in the original order.
EARLY = [['black tower worker', 'lynna city chest', 'deku forest cave east', 'deku forest cave west'],
         ['horon village SE chest', 'horon village SW chest']]
RESCUE = 11     # from this rank on the story of Ages wants Nayru saved, and Veran takes a blade


def places(name):
    body = TABLE[TABLE.index('static const Check %s[]' % name):]
    out = []
    for line in body[:body.index('\n};')].split('\n')[1:]:
        m = re.match(r'\s*\{(\w+), (\w+), (\w+), (\d+), (\w+), (\w+), (\w+), \{.*?\}, "(.*?)", ".*?", (\w+), (\w+), (.*?), "(.*)"\},', line)
        if m:
            q = m.groups()
            out.append(dict(rank=int(q[3]), key=q[4] == 'true', id=int(q[5], 0), param=int(q[6], 0), options=q[8], dungeon=int(q[9], 0), flags=q[10], where=q[11]))
    return out


def graph(g):
    out = {}
    for f in (['ages_items', 'ages_kill', 'labrynna', 'ages_dungeons'], ['seasons_items', 'seasons_kill', 'portals', 'holodrum', 'subrosia', 'seasons_dungeons'])[g]:
        out.update(yaml.safe_load(open('%s/logic/%s.yaml' % (ROOT, f))))
    for name in list(FIXED[g]) + list(TWICE): out.pop(name, None)
    out.update(FIXED[g])
    out['hard'] = {'or': []}
    for name in ('bombs', 'rod' if g == 0 else 'cane', 'switch hook' if g else 'slingshot', 'seed shooter' if g else 'magnet gloves', 'flute', 'shield', 'fixed rupees', 'echoes', 'currents', 'ages'): out.pop(name, None)
    if g: out['rod'] = ['temple of seasons']
    for k in BOMBS_KILL:
        if k in out: out[k] = {'or': [out[k], 'bombs']}
    for d, path in PATHS[g].items(): out['d%d end' % d] = path
    return out


def solve(nodes, have):
    """everything that can be reached; have: item -> how many"""
    true = {k for k, n in have.items() if n > 0} | {k for k, v in TWICE.items() if have.get(v, 0) > 1}
    counts = dict(have)

    def holds(e):
        if isinstance(e, str): return e in true
        if isinstance(e, list): return all(holds(x) for x in e)
        if 'or' in e: return any(holds(x) for x in e['or'])
        if 'count' in e:
            n, what = e['count']
            return counts.get(what, 0) >= n and all(holds({k: v}) for k, v in e.items() if k != 'count')
        return False
    left, more = dict(nodes), True
    while more:
        more = False
        for k in list(left):
            if k not in true and holds(left[k]):
                true.add(k); del left[k]; more = True
    return true


def main():
    tables = [places('ages_checks'), places('seasons_checks')]
    graphs = [graph(0), graph(1)]
    missing = []

    def given(g, rank):
        have = {}
        for c in tables[g]:
            if c['key'] and c['rank'] < rank and c['options'] in ('CHESTS', 'GIFTS') and (c['id'] in IDS or c['id'] == 7):
                name = SEASON[c['param']] if c['id'] == 7 else IDS[c['id']]
                have[name] = have.get(name, 0) + 1
        return have

    def ways(g, node, have, extra=()):
        """the least sets of items that make up for the sword; [()]: none is needed; []: the sword it is"""
        if node not in graphs[g]: missing.append(node); return []
        nodes = dict(graphs[g])
        for e in extra: nodes[e] = []
        free = [b for b in BITS if not (have.get(TWICE.get(b, b), 0) >= (2 if b in TWICE else 1))]
        found = []
        for n in range(4):
            for pick in itertools.combinations(free, n):
                if any(set(f) <= set(pick) for f in found) or ('boomerang' in pick and 'magic boomerang' in pick): continue
                h = dict(have)
                for p in pick: h[TWICE.get(p, p)] = 2 if p in TWICE else max(h.get(p, 0), 1)
                if node in solve(nodes, h): found.append(pick)
        return found

    def mask(way): return sum(1 << BITS.index(b) for b in way)

    lists, index = [], {}

    def put(found):
        key = tuple(sorted(mask(w) for w in found))
        if key not in index:
            index[key] = len(lists); lists.append(key)
        return index[key]
    put([])
    rows, early, doors = [], [], []
    for g in range(2):
        doors.append([0] * 9)
        for d in range(1, 9):
            rank = min(c['rank'] for c in tables[g] if (c['dungeon'] & 15 if c['dungeon'] != 0x0c else 6) == d and c['dungeon'] not in (0xff, 0x0d))
            node = 'd%d entrance' % d
            if g == 0: node = {2: 'd2 past entrance', 6: 'd6 present entrance'}.get(d, node)
            found = ways(g, node, given(g, rank)) if g or rank < RESCUE else []
            if g == 0 and d == 6 and [] != found: found = [w for w in found if 'd6 past entrance' in solve(graphs[0], dict(given(0, rank), **{TWICE.get(p, p): 2 if p in TWICE else 1 for p in w}))]
            doors[g][d] = put(found)
            if EXPLAIN: print('door', g, d, rank, found, file=sys.stderr)
        row, erow = [], []
        for c in tables[g]:
            node, extra = c['where'], []
            d = {0x0c: 6, 0x0d: 0, 0xff: 0}.get(c['dungeon'], c['dungeon'])
            if c['options'] == 'BOSSES': node = 'd%d end' % d
            if d:
                extra = ['enter d%d' % d] + (['enter d6 present', 'enter d6 past'] if g == 0 and d == 6 else [])
            have = given(g, c['rank'])
            keys = {'d%d small key' % d, 'd6 past small key', 'd6 present small key', 'd0 small key'} if 'NEEDS_KEYS' in c['flags'] else set()
            for k in keys: have[k] = 9
            if 'NEEDS_BOSS_KEY' in c['flags']: have['d%d boss key' % d] = 1
            sword_only = c['options'] in ('GASHA', 'STORES', 'SWORDS') or 'NO_KEY_ITEM' in c['flags'] or (g == 0 and c['rank'] >= RESCUE)
            found = [] if sword_only else ways(g, node, have, extra)
            row.append(put(found))
            alone = ways(g, c['where'], {}) if c['where'] in EARLY[g] and not keys else []
            erow.append(put(alone))
            if EXPLAIN: print(g, c['rank'], c['where'], '|', found if not sword_only else 'sword', '|', alone or '', file=sys.stderr)
        rows.append(row); early.append(erow)
    bosses = [[put(BOSSES[g].get(d, [])) for d in range(9)] for g in range(2)]
    if missing: print('not in the graph:', sorted(set(missing)), file=sys.stderr)

    p = print
    p('#ifndef ORACLES_RANDO_SWORDLESS_H\n#define ORACLES_RANDO_SWORDLESS_H\n// Made by tools/swordless.py from the logic of oracles-randomizer-ng (GPL-3.0); do not edit.')
    p('// A way is a set of items that makes up for the sword, a bit for each of swordless_kinds; the ways of a list are ored.')
    p('// List 0 has none: there it takes the sword.')
    p('static const struct { uint8_t id, count; } swordless_kinds[] = {%s};' % ', '.join('{0x%02x, %d}' % (next(i for i, n in IDS.items() if n == TWICE.get(b, b)), 2 if b in TWICE else 1) for b in BITS))
    flat, starts = [], []
    for l in lists: starts.append(len(flat)); flat += list(l)
    starts.append(len(flat))
    wrap = lambda name, kind, v, f='%d': p('static const %s %s[] = {\n  %s};' % (kind, name, ',\n  '.join(', '.join(f % x for x in v[i:i + 24]) for i in range(0, len(v), 24))))
    wrap('swordless_ways', 'uint16_t', flat, '0x%04x')
    wrap('swordless_lists', 'uint16_t', starts)
    p('// by place, in the order of the tables: with the items that its rank wants, and with nothing else at all')
    for g, n in enumerate(('ages', 'seasons')):
        wrap(n + '_swordless', 'uint8_t' if len(lists) < 256 else 'uint16_t', rows[g])
        wrap(n + '_early', 'uint8_t' if len(lists) < 256 else 'uint16_t', early[g])
    p('// to the entrances, and for the bosses, by world and dungeon')
    for n, t in (('doors', doors), ('bosses', bosses)): p('static const uint8_t swordless_%s[2][9] = {%s};' % (n, ', '.join('{%s}' % ', '.join(map(str, r)) for r in t)))
    p('#endif')


main()
