"""Read the replacement tables of WoG script 78 and what the port makes of them."""
import re
from collections import defaultdict
from fractions import Fraction

FOOTPRINTS = ("single", "left", "right", "both", "dreams", "academy")
# WoG option -> module, and the bit of a module with several options.
OPTIONS = {
    104: ("wog_arcane_tower", 0), 110: ("wog_magic_mushrooms", 0), 12: ("wog_living_skull", 0),
    17: ("wog_potion_fountains", 0), 18: ("wog_alms_house", 0), 70: ("wog_death_chamber", 0),
    140: ("wog_world", 1), 137: ("wog_world", 2), 138: ("wog_world", 4), 165: ("wog_world", 8),
    141: ("wog_world", 1024),
    108: ("wog_junk_merchant", 0), 15: ("wog_mysterious_dwelling", 0), 30: ("wog_adventure_cave", 0),
    26: ("wog_artificer", 0), 21: ("wog_freelancers", 0), 28: ("wog_school_of_wizardry", 0),
    44: ("wog_emerald_tower", 0), 76: ("wog_commander_sanctuary", 0), 14: ("wog_transformation_altar", 0),
    13: ("wog_tavern_gambling", 0), 11: ("wog_palace_of_dreams", 0), 16: ("wog_battle_academy", 0),
    32: ("wog_summoning_stones", 0), 52: ("wog_mirror", 0), 29: ("wog_chest", 0), 31: ("wog_chest_ii", 0),
    27: ("wog_spellbook", 0), 60: ("wog_forgotten_shrine", 0), 196: ("stones", 0),
}
NAMES = {"OBJ_SEA_CHEST": 82, "OBJ_DRAGON_UTOPIA": 25}


def number(text):
    return NAMES[text[1:-1]] if text.startswith("(") else int(text)


def tables(script, placed=False):
    """All passes: ([(object, subtype, percent, scaled)], [(option, site)])."""
    body = script.split("** TABLE of Y OBJECTS **", 1)[1].split("** convert some artifacts", 1)[0]
    # Lines starting with "*!" are switched off.
    lines = [line.strip() for line in body.splitlines() if line.strip().startswith("!!")]
    passes, option, chance = [], None, {}
    depth, skip = 0, None       # inside "if tempIsRandomMap = 0"
    for line in lines:
        if line.startswith("!!if"):
            depth += 1
            if placed and line.startswith("!!if&i^wog_tempIsRandomMap^=0;"):
                skip = depth
            elif skip is None and line.startswith("!!if&y20>0;") and passes[-1][0]:
                # Another use without a reset of y20 retains the preceding table.
                passes.append(([], passes[-1][1].copy()))
        elif line.startswith("!!en"):
            if skip == depth:
                skip = None
            depth -= 1
        elif skip is not None:
            continue
        elif line.startswith("!!VRy20:S0;"):
            passes.append(([], []))
        elif m := re.match(r"!!UN:P(\d+)/\?y3;", line):
            option = int(m[1])
        elif m := re.match(r"!!VRvy10(?:&y3=1)?:C([-/ \d]+);", line):
            kind, sub, shape, *rest = map(int, m[1].split("/"))
            passes[-1][1].append((option, (kind, sub, FOOTPRINTS[shape], *rest)))
        elif m := re.match(r"!!FU\(WOG_195_CalcReplaceChance\):P(\d+)/\?(y3\d);", line):
            chance[m[2]] = int(m[1])
        elif m := re.match(r"!!FU671(?:&y20>0)?:P([^/]+)/(-?\d+)/\d/y20/(\w+);", line):
            rate = m[3]
            passes[-1][0].append((number(m[1]), int(m[2]), chance[rate] if rate[0] == "y" else int(rate),
                                  rate[0] == "y"))
        else:
            assert "FU671" not in line and "vy10" not in line, line
    # An earlier table can grow before its use. Tables without a use were moved out.
    return [p for p in passes if p[0]]


def original(script):
    return tables(script)


def expected(script, on, frequency, placed=False):
    """The passes with these options, as the port should return them."""
    # On a generated map script 78 retained the option 76 table, then
    # reused it for Temples. Those sites belong to the generator too.
    for sources, table in tables(script, placed):
        sites = [site for option, site in table if option in on and not (placed and option == 76)
                 and (frequency is not None or option == 165)]
        if sites:
            yield ([(kind, sub, rate * (100 if frequency is None else frequency) // 100 if scaled else rate)
                    for kind, sub, rate, scaled in sources], sites)


def actual(vm, records, stones, placed=False):
    passes, step = [], 0
    while (r := vm.send("ConversionPass", records["ConversionPass"](step, stones, placed))).run:
        sources = [(s.object, s.subtype, s.chance) for s in r.sources if s.object]
        sites = [(s.object, s.subtype, FOOTPRINTS[s.footprint], s.terrain, s.wall, s.dx, s.dy)
                 for s in r.sites if s.object]
        # The new chests are filled right after their own pass.
        assert r.seedChests == (step == 11)
        if sites:
            passes.append((sources, sites))
        else:
            assert not sources
        step += 1
    assert step == 16
    return passes


def distribution(passes, ground):
    """What becomes of an object that is not the first of its kind, on good ground.

    ground: object -> terrain. A pick that needs other terrain changes nothing.
    """
    result = defaultdict(dict)
    for kind in {(k, s) for sources, _ in passes for k, s, _ in sources}:
        left = Fraction(1)
        for sources, sites in passes:
            for obj, sub, chance in sources:
                if obj != kind[0] or sub not in (-1, kind[1]):
                    continue
                part = left * Fraction(min(chance, 100), 100) / len(sites)
                for site in sites:
                    if site[3] in (-1, ground(kind[0])):
                        key = site[:2]
                        result[kind][key] = result[kind].get(key, 0) + part
                        left -= part
    return result


def shares(script):
    """The profile of checkWogify uses wog_world 79, without Sphinxes (bit 1024)."""
    rows = []
    passes = list(expected(script, set(OPTIONS) - {141}, 100))
    result = distribution(passes, lambda kind: 8 if kind == 82 else 2)
    for (kind, sub), targets in sorted(result.items()):
        groups = [Fraction(0)] * 4
        for (obj, _), share in targets.items():
            groups[{63: 0, 17: 1, 16: 2}.get(obj, 3)] += share
        rows.append((kind, max(sub, 0), *(round(10000 * share) for share in groups)))
    return rows


def written_shares(header):
    table = header.split("conversionShares[] = {", 1)[1].split("};", 1)[0]
    return [tuple(map(int, row.split(","))) for row in re.findall(r"\{([\d, ]+)\}", table)]
