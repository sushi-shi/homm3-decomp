"""Compare hot seat games of the port with those of the original.

    python3 era/tests/hotseat/hotseat.py [CASES.txt...] [--second] [--case PART]

Players 0 and 1 are people at the same computer. "seats N" sets the
number of people from 2 through 8. The field map adds a town and a hero
for each. "endturn" passes control to the next person. Visiting the tile
of an enemy hero starts a battle. The port's side
is the CMake target EraHotseat, and the results are in build/hotseat.

--second changes places in the cases: the turn of the first person ends, and
the second one does what the case says. It is for the oracle's own cases on
"map field", so everything that runs there for one person runs here for a
player who is neither the first one nor number 0.
"""
from pathlib import Path
import re
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "oracle"))
import oracle  # noqa: E402

# Hero, town, colour and coordinates on the two-player map built by field.py.
HERO = {"0": "48", "48": "0", "*": "48"}
COLOR = {"0": "1", "1": "0"}
# Number of fields per hero in the corresponding saved script state.
HERO_WIDTH = {"HenchState": 8, "SpyRecord": 5, "CareerState": 512, "HermitWealth": 1}
PLACES = {"14/14/0": "50/14/0", "50/14/0": "14/14/0", "12/12/0": "52/12/0", "52/12/0": "12/12/0"}


def swap_erm(text, spies):
    receiver = text[:2]
    if receiver in ("HE", "CO", "EX", "IF"):
        text = re.sub(r"^((?:HE|CO|EX)|IF:W)(0|48|\*)(?=[:/ ]|$)", lambda m: m[1] + HERO[m[2]], text)
    if receiver in ("FU", "SN"):
        # Advanced Classes stores two fields of this commander in ERM
        # and names the hero once as an argument and once in the key.
        text = re.sub(r"^(FU\(ACM_SetCommanderClass\):P|SN:W\^Commander_Kill_Counter_)(0|48)(?=/|\^)",
                      lambda m: m[1] + HERO[m[2]], text)
    if receiver in ("HE", "CA"):
        text = re.sub(r"([: ]O)([01])\b", lambda m: m[1] + COLOR[m[2]], text)
    if receiver == "OW":
        text = re.sub(r"([: ]R)([01])/", lambda m: m[1] + COLOR[m[2]] + "/", text)
    if receiver == "UN":
        text = re.sub(r"^(UN:S\d+/\d+/\d+/)([01])/", lambda m: m[1] + COLOR[m[2]] + "/", text)
    if receiver in ("CA", "HE", "UN"):
        text = re.sub(r"(CA|[: ]P|UN:S)(\d+/\d+/\d+)\b", lambda m: m[1] + PLACES.get(m[2], m[2]), text)
    if spies and text in ("VRw57:S12", "VRw57:S52"):  # x coordinate of the target town
        return "VRw57:S52" if text.endswith("12") else "VRw57:S12"
    return text


def swap(line, spies=False):
    """Change references to a person in command operands. Keep text and troop stacks intact."""
    word, _, rest = line.partition(" ")
    if word == "setup":
        return "setup " + swap(rest, spies)
    if word == "erm":
        return "erm " + swap_erm(rest, spies)
    args = rest.split()
    if word in ("heroscreen", "select", "experience", "aivisit", "luck", "morale", "rank", "meet"):
        for i in range(2 if word == "meet" else 1):
            args[i] = HERO.get(args[i], args[i])
    elif word == "townscreen":
        args[0] = COLOR.get(args[0], args[0])
    elif word == "port" and args[:1] == ["spy"]:
        args[1] = HERO.get(args[1], args[1])
    elif word == "port" and len(args) == 4 and args[0] == "state" and args[1] in HERO_WIDTH:
        width = HERO_WIDTH[args[1]]
        hero, field = divmod(int(args[2]), width)
        args[2] = str(int(HERO.get(str(hero), hero)) * width + field)
        if args[1] == "SpyRecord" and field == 0:  # duties name towns as +/- (town + 2)
            args[3] = {"-2": "-3", "-3": "-2", "2": "3", "3": "2"}.get(args[3], args[3])
    elif word not in ("visit", "click", "hover", "view"):
        return line
    if word in ("visit", "click", "hover", "view", "aivisit"):
        start = 1 if word == "aivisit" else 0
        place = "/".join(args[start:start + 3])
        if len(args) >= start + 3 and place in PLACES:
            args[start:start + 3] = PLACES[place].split("/")
    return " ".join([word, *args])


def as_second(path):
    """Expand includes while they are still relative to the source file."""
    lines = [line for _, line in oracle.lines_of(path) if line]
    if [line for line in lines if line.startswith("map ")] != ["map field"]:
        raise oracle.Problem(f"{path}: --second requires map field")
    result, handover = [], False
    spies = False
    for line in lines:
        word, _, rest = line.partition(" ")
        if word == "case":
            handover = rest.strip() != oracle.START
            spies = False
        elif line.startswith("setup erm VRw51:"):
            spies = True
        elif handover and word in oracle.BOTH:
            result.append("endturn")
            handover = False
        if word == "endturn":
            # A day on the source map returns control to its only human.
            # Pass through seat zero to keep later moves with seat one.
            result.append("endturn")
        result.append(swap(line, spies))
    target = oracle.WORK / "second" / ("second-" + path.name)
    target.parent.mkdir(parents=True, exist_ok=True)
    target.write_text("\n".join(result) + "\n", encoding="utf-8")
    return target


def main():
    # The worker must also use the hot-seat plugin and EraHotseat executable.
    oracle.WORK = oracle.ROOT / "build/hotseat"
    oracle.FIELDS = oracle.WORK / "fields.tsv"
    oracle.HOTSEAT_PLUGIN = HERE / "original.c"
    oracle.main(runner=Path(__file__).resolve(), as_second=as_second, description=__doc__)


if __name__ == "__main__":
    main()
