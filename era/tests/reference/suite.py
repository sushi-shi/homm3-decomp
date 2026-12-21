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

# Only these functions and their callees are loaded alongside First Money.
# Their complete bodies are taken from ports.tsv's original files at capture.
FUNCTIONS = {
    "wog_first_money": (),  # the entire startup script
    "es_achievements": ("ES_760_GetCurrentRank", "ES_760_GetEffect"),
    "wog_specialization": ("WOG_39_GetSpellBySkill",),
    "wog_sorcery": ("WOG_23_CalculateResourceBonus",),
    "wog_artillery": ("WOG_207_GetManaPercentage", "WOG_207_SetUpMysticismManaReduction"),
    "advanced_classes": ("ACM_Warmachine_Efficiency", "ACM_Calc_Ballista_Shots",
                         "Count_Set_Pieces", "acm_Hero_GetArtilleryMinMaxDamage",
                         "ACM_GetNativeMonSpecBonus", "ACM_GetSpecMonsterStats",
                         "Magic_Artillery_Shoot1", "Plunder_Ability"),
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
    for name in ("start", "resource", "mysticism", "creature", "movement", "magic", "artillery"):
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
