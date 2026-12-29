"""Inputs and provenance for the offline ERA 2.306 comparisons.

Expected outputs must come from the reference VM. Keep the case list here
so dropping, duplicating or reordering a failing row cannot make a pass.
"""
import csv
from itertools import product
from pathlib import Path
from typing import NamedTuple

HERE = Path(__file__).resolve().parent
ERA = HERE.parents[1]
REVISION = "a7e29ec3258c34e0750dd2654514a0845c085f91"
FIXTURE = HERE / "era-2.306.tsv"

# Load these functions alongside First Money. For the battle-only inputs
# and observation points see capture.install_drivers.
FUNCTIONS = {
    "wog_first_money": (),  # the entire startup script
    "es_achievements": ("ES_760_GetCurrentRank", "ES_760_GetEffect"),
    "wog_specialization": ("WOG_39_GetSpellBySkill", "WOG_39_GetCastedSpell",
                           "WOG_39_Hero_GetSpecMonsterStats", "WOG_Hero_GetSpecMonster"),
    "wog_sorcery": ("WOG_23_CalculateResourceBonus",),
    "wog_artillery": ("WOG_207_GetManaPercentage", "WOG_207_SetUpMysticismManaReduction",
                      "WOG_202_CalcCounterSpellChance", "7015", "WOG_204_FirstAidAfterBattle", "7004"),
    "advanced_classes": ("ACM_Warmachine_Efficiency", "ACM_Calc_Ballista_Shots",
                         "Count_Set_Pieces", "acm_Hero_GetArtilleryMinMaxDamage",
                         "ACM_GetNativeMonSpecBonus", "ACM_GetSpecMonsterStats",
                         "Magic_Artillery_Shoot1", "Plunder_Ability"),
    "wog_henchmen": ("hench_GetHenchLevelRate", "hench_GetHenchLevelDetails",
                     "hench_GetHenchAdditionalStats", "hench_CheckIfHenchIsEligible"),
    "wog_eagle_eye_i": ("WOG_103_Hero_GetMaxSpellLevel",),
    "wog_living_scrolls": ("WOG_33_CheckSpellIsValid", "WOG_33_GetSpellTargetSide",
                           "OnBattleRound", "WOG_33_CastSpellProcedure", "WOG_33_CastSpellAtRandomPos"),
    "wogify": ("WOG_195_CalcReplaceChance",),
    "wog_castle_upgrading": ("WOG_45_GetTownSpecialResource",),
    "wog_week_of_monsters": ("WOG_20_SetMonsterParameters",),
    "wog": ("WOG_Town_GetCreatureID", "WOG_Creature_GetCost",
            "WOG_GetRandomSeedByCoord", "WOG_SafeRand"),
    "framework": ("SplitMix32", "Array_Copy", "Array_Clone", "Array_Sort", "Array_SortedUnique"),
}


class Group(NamedTuple):
    command: int
    inputs: str
    outputs: str
    state: str = ""  # other inputs observed on the reference hero or creature


GROUPS = {
    "start": Group(0, "player", "wood mercury ore sulfur crystal gems gold"),
    "rank": Group(28101, "fight", "rank"),
    "effect": Group(28102, "kind rank", "effect"),
    "specialty": Group(28103, "skill", "spell friendly"),
    "resource": Group(28104, "level mastery resource", "bonus"),
    "mysticism": Group(28105, "mastery mana", "remaining"),
    "creature": Group(28107, "unit level", "attack defense damage hpPercent", "tier baseAttack baseDefense"),
    "movement": Group(28108, "cost", "minimum maximum"),
    "magic": Group(28109, "eagle power ballistics", "minimum maximum"),
    "artillery": Group(28106, "hero level artillery ballistics upgrade",
                       "efficiency shots minimum maximum", "attack ability subject"),
    "eagle": Group(28110, "wisdom eagle", "maximum"),
    "scroll": Group(28111, "spell", "valid side", "flags karma"),
    "investment": Group(28112, "town mithril", "resource", "mercury sulfur crystal gems"),
    "companion": Group(28113, "unit heroLevel day earned",
                       "rate experience level attack defense low high health speed",
                       "fight ai baseAttack baseDefense baseLow baseHigh baseHealth baseSpeed"),
    "eligibility": Group(28114, "count other reserve", "eligible"),
    "living": Group(28115, "seed x y z round actor hero scrolls", "chance index"),
    "earthquake": Group(28119, "actor hero round first second third fourth fifth", "spell"),
    "hex": Group(28117, "seed x y z round hero chance targets", "selected"),
    "placement": Group(28118, "scale object subtype site base", "accepted"),
    "troop": Group(28124, "unit level", "damage hp", "tier health"),
    "automatic": Group(28120, "original", "cast interval", "level flags castLevel castFlags"),
    "counter": Group(28121, "rank artifacts", "chance"),
    "study": Group(28122, "spell wisdom scholar known", "eligible", "level banned"),
    "aid": Group(28123, "unit level rank ammo roll losses", "revived", "health"),
    "week": Group(28116, "unit", "attack defense low high health speed growth place",
                  "baseAttack baseDefense baseLow baseHigh baseHealth baseSpeed baseGrowth fight danger"),
}


def cases():
    yield "start", (0,)
    for fight in (0, 1, *(20000 * 2**i + delta for i in range(10) for delta in (-1, 0, 1))):
        yield "rank", (fight,)
    for args in product(range(15), range(10)):
        yield "effect", args
    for skill in range(28):
        yield "specialty", (skill,)
    for args in product((1, 3, 4, 5, 6, 7, 11, 12, 13, 30, 75), range(4), range(7)):
        yield "resource", args
    for args in product(range(4), (0, 1, 2, 3, 4, 5, 7, 9, 10, 11, 49, 50, 51, 99, 100, 101, 999)):
        yield "mysticism", args
    for args in product(range(112), (1, 2, 6, 7, 10, 19, 20, 21, 30, 40, 50, 73, 100)):
        yield "creature", args
    for cost in (1, 50, 75, 99, 100, 101, 125, 148, 149, 150, 151, 152, 199, 200, 201, 251, 499):
        yield "movement", (cost,)
    for args in product(range(1, 6), (1, 2, 13, 30, 99), (0, 1, 2, 3)):
        yield "magic", args
    # Compare damage bounds for regular heroes, creature specialists and the
    # four heroes with special shot or efficiency rules. Include both sides
    # of each level breakpoint and each nonzero mastery of Artillery.
    for hero, level, rank in product((0, 1, 6, 54, 81, 97),
                                     (1, 19, 20, 39, 40, 59, 60, 79, 80, 99, 100), range(1, 6)):
        yield "artillery", (hero, level, rank, 0, 0)
    for args in product((0, 6, 81), (1, 40, 100), (1, 3, 5), (1, 3, 4, 5), (0, 1, 2, 3)):
        yield "artillery", args
    for args in product(range(4), range(1, 4)):
        yield "eagle", args
    for spell in range(70):
        yield "scroll", (spell,)
    for args in product(range(9), range(2)):
        yield "investment", args
    # Standard units (omit the four duplicate elemental IDs), plus WoG
    # creatures. Exclude machines, emissaries and unused creature slots.
    units = [i for i in range(197) if i not in (122, 124, 126, 128)
             and not (145 <= i <= 149 or 160 <= i <= 163 or 174 <= i <= 191)]
    for unit in units:
        for inputs in ((1, 1, 0), (1, 2, 1), (3, 5, 0), (10, 11, 150),
                       (21, 51, 750), (60, 120, 3100), (100, 365, 5000)):
            yield "companion", (unit, *inputs)
    for args in product((0, 1, 2, 20), (1, 160, 161, 162, 163), (0, 1, 10)):
        yield "eligibility", args
    for position, turn, scrolls in product(((11, 0, 0, 0), (29, 6, 8, 1), (55, 142, 143, 0)),
                                            ((0, 0, 0), (0, 1, 17), (1, 21, 12), (9, 41, 143)),
                                            range(1, 6)):
        yield "living", (*position, *turn, scrolls)
    # A neutral army has no walls. Exercise the original retry on mixed
    # lists, including several Earthquakes and duplicate alternative spells.
    for slot, spells in product(range(42), ((14, 15, 17, 18, 19), (17, 18, 14, 15, 17),
                                             (14, 14, 15, 14, 17), (14, 14, 14, 14, 14),
                                             (64, 15, 14, 14, 17), (14, 42, 45, 54, 15))):
        yield "earthquake", (slot, (slot * 17) % 156, slot % 9, *spells)
    for position, state, size in product(((11, 0, 0, 0), (23, 12, 8, 1), (55, 142, 143, 0)),
                                         ((0, 0, 20), (0, 1, 100), (1, 17, 40), (9, 143, 120)),
                                         (1, 2, 3, 5, 6, 9, 27, 38, 97, 115, 165)):
        yield "hex", (*position, *state, size)
    # From the FU671 calls in WoG 195. Give each source exactly one
    # eligible destination when comparing its threshold with the port.
    replacements = ((88, 0, 9, 60), (100, 0, 9, 20), (113, 0, 9, 15), (112, 0, 9, 10),
                    (16, 1, 57, 80), (55, 0, 57, 80), (84, 0, 57, 80),
                    (16, 3, 62, 70), (16, 2, 62, 70), (64, 0, 62, 75), (23, 0, 62, 25),
                    (16, 4, 20, 70), (16, 0, 20, 70), (16, 5, 20, 70),
                    (96, 0, 20, 75), (106, 0, 20, 75), (28, 0, 20, 75), (14, 0, 20, 80),
                    (25, 0, 33, 40), (107, 0, 21, 60), (101, 0, 0, 50),
                    (89, 0, 22, 40), (90, 0, 22, 40), (38, 0, 22, 50))
    for scale, row in product((0, 1, 7, 25, 33, 50, 67, 99, 100, 101, 150, 1000), replacements):
        yield "placement", (scale, *row)
    for unit, level in product((*range(112), 146), (1, 2, 4, 6, 9, 10, 16, 21, 26, 36, 53, 74, 100)):
        yield "troop", (unit, level)
    for spell in range(70):
        yield "automatic", (spell,)
    for args in product(range(4), range(8)):
        yield "counter", args
    for args in product(range(70), range(4), (1, 2, 3), (0, 1)):
        yield "study", args
    for unit in units:
        for inputs in ((1, 0, 0, 1, 1), (10, 1, 0, 50, 5), (21, 2, 1, 30, 200),
                       (31, 3, 0, 17, 200), (74, 3, 1, 50, 10)):
            yield "aid", (unit, *inputs)
    # This function modifies the creature table. Invoke it once per unit
    # after observations that need the original base stats.
    for unit in units:
        yield "week", (unit,)


def sources():
    with (ERA / "ports.tsv").open(encoding="utf-8") as f:
        rows = list(csv.DictReader(f, delimiter="\t"))
    for name in FUNCTIONS:
        row, = (r for r in rows if r["implementation"] == name and
                (name != "advanced_classes" or r["source"].endswith("/advanced classes skills.erm")))
        yield name, row["source"], row["git_blob"]


def header():
    yield f"# era-project-eng\t{REVISION}"
    for name, _, blob in sources():
        yield f"# {name}\t{blob}"
    for name, group in GROUPS.items():
        inputs = (group.inputs + " " + group.state).strip()
        yield f"# {name}\t{inputs}\t{group.outputs}"


def read(path=FIXTURE):
    """Read the whole capture, including rows outside a requested subset."""
    with path.open(encoding="ascii") as f:
        lines = iter(f.read().splitlines())
    for line in header():
        if next(lines, None) != line:
            raise ValueError(f"{path}: stale provenance or columns, expected {line!r}")
    rows = []
    for name, args in cases():
        line = next(lines, "")
        fields = line.split("\t")
        if len(fields) != 3 or fields[0] != name:
            raise ValueError(f"{path}: expected {name} {args}, found {line!r}")
        inputs = tuple(map(int, fields[1].split()))
        result = tuple(map(int, fields[2].split()))
        if inputs[:len(args)] != args or len(inputs) != len(args) + len(GROUPS[name].state.split()):
            raise ValueError(f"{path}: expected {name} {args}, found {line!r}")
        if len(result) != len(GROUPS[name].outputs.split()):
            raise ValueError(f"{path}: wrong result width in {line!r}")
        rows.append((name, inputs, result))
    if next(lines, None) is not None:
        raise ValueError(f"{path}: unexpected extra rows")
    return rows


def native_header(target):
    """Expose the same integer observations to the VC6 game integration tests."""
    rows = read()
    lines = ["// Generated by tests/reference/suite.py", "namespace Recorded {"]
    first = len(list(header())) + 1
    for name in ("start", "resource", "mysticism", "creature", "movement", "magic", "artillery",
                 "companion", "earthquake", "scroll", "week", "counter", "study", "aid",
                 "automatic", "troop"):
        group = GROUPS[name]
        fields = (group.inputs + " " + group.state + " " + group.outputs).split()
        type_name = name.capitalize()
        lines.append("struct %s { int line, %s; };" % (type_name, ", ".join(fields)))
        lines.append(f"static const {type_name} {name}[] = {{")
        for line, (key, args, data) in enumerate(rows, first):
            if key == name:
                lines.append("    {" + ", ".join(map(str, (line, *args, *data))) + "},")
        lines.append("};")
    lines.append("}")
    target.write_text("\n".join(lines) + "\n", encoding="ascii")


if __name__ == "__main__":
    import sys
    native_header(Path(sys.argv[1]))
