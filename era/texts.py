"""Generate the Luau text tables from the original English texts.

    python3 era/texts.py "$ERA_2306"           rewrite era/scripts/text_*.luau
    python3 era/texts.py "$ERA_2306" --check   fail if one is out of date
    python3 era/texts.py "$ERA_2306" --unused  list texts no port asks for

Each original script with texts gets one library. It holds the script's own
.ert strings under their numbers, and the language file entries and foreign
.ert strings its code names. `text.luau` fills the placeholders.
"""
import argparse
import csv
import json
from pathlib import Path
import re

from parity import LEDGERS, sources

ROOT = Path(__file__).resolve().parent
KEY = re.compile(r"%T\(((?:[^()]|\([^()]*\))+)\)|(?<![A-Za-z%])(?:T|F\^trStatic\^/)\^([^^\n;]+)\^")
# A name put together in a variable first: !!VR(key:z):S^Diff_Mod.StackCount.Preset%(preset)^.
STORED = re.compile(r":S\^([A-Za-z_]\w*\.[\w.%()-]+)\^")
NUMBER = re.compile(r"\bz(\d{4,7})\b", re.I)
# The texts of the "Data/Buttons/*.btn" files of the mods, which are not in the
# checkout of the scripts, and of the button that 53 wog adds to the options (line 1242).
BUTTONS = ["sss.scroll_up", "sss.scroll_down", "gem.battle.AllwaitDescr", "gem.battle.AlldefDescr",
           "gem.town.menurmb", "gem_plugin.town_upgrade.button_help", "gem_plugin.town_upgrade.button_hint",
           "gem_plugin.town_upgrade.confirmation", "gem_plugin.town_upgrade.nothing_to_upgrade",
           "es.785.button", "opt760.button", "es.795.assassins.plurName", "opt724.button",
           "wog.185.buttonName", "wog.185.buttonHint"]
PREFIX = {"ac": "ac", "human_ai": "ai", "difficulty": "dm", "easy_cheats": "cheats",
          "henchmen": "hench", "framework": "fw", "gem": "gem", "mixed": "mix",
          "quick_savings": "saves", "scrolling": "scroll", "trainer": "tx",
          "portraits": "hc", "wog": "wog"}


def lenient(text):
    """The files hold comments, trailing commas and raw line breaks."""
    string = r'("(?:\\.|[^"\\])*")'
    keep = lambda match: match.group(1) or ""
    text = re.sub(string + r"|//[^\n]*|/\*.*?\*/", keep, text, flags=re.S)
    text = re.sub(string + r"|,(?=\s*[}\]])", keep, text, flags=re.S)
    # One file misses a comma between two entries.
    text = re.sub(string + r'(\s*\n\s*)(?=")', r"\1,\2", text)
    return json.loads(text, strict=False)


def flatten(node, path=()):
    if isinstance(node, dict):
        for name, child in node.items():
            yield from flatten(child, path + (name,))
    elif isinstance(node, list):
        for index, child in enumerate(node):
            yield from flatten(child, path + (str(index),))
    else:
        yield ".".join(path), str(node)


# Corrections to the supplied English strings. Keep the numeric and named
# substitutions, spacing and formatting of all unaffected lines intact.
CORRECTIONS = {
    "AC_Warmachine.upgrades.5.levels.3.description": (
        ("+3 maximum damage", "+3 minimum and maximum damage"),
        ("Max damage: +{3}", "Min and max damage: +{3}"),
    ),
    "AC_Warmachine.upgrades.14.levels.1.description": (("Scaling: (20%)", "Scaling: (25%)"),),
    "AC_Warmachine.upgrades.14.levels.2.description": (("Scaling: (25%)", "Scaling: (50%)"),),
    "AC_Warmachine.upgrades.14.levels.3.description": (("Scaling: (33%)", "Scaling: (100%)"),),
    "AC_Warmachine.upgrades.16.levels.3.description": (("Amount: {+25}", "Amount: {+30}"),),
    "es.733.names.24": (("Elemetalist", "Elementalist"),),
    "es.740.spec": (
        ("attack skill for every even level", "attack skill for every odd level"),
        ("defense skill for every odd level", "defense skill for every even level"),
    ),
}


def language(reference):
    entries = {}
    for path in sorted((reference / "Mods").glob("*/[Ll]ang/*.json")):
        try:
            node = lenient(path.read_text("utf-8-sig"))
        except ValueError as error:
            raise SystemExit(f"{path}: {error}")
        for key, text in flatten(node):
            for old, new in CORRECTIONS.get(key, ()):
                text = text.replace(old, new)
            entries.setdefault(key, text)
    return entries


def strings(path):
    """Number, tab, text, tab, remarks, as the game reads a table (0x777030, TSpreadsheetResource).

    A row ends with a carriage return, so a text may have line breaks of its own, and a last row
    without one does not count. Remove an outer pair of quotes only from a properly quoted
    cell. Ordinary dialogue can start and even end with a quotation mark.
    """
    data = path.read_bytes().decode("cp1252", "replace")
    found = {}
    for row in re.split(r"\r.?", data, flags=re.S)[:-1]:
        cells = row.split("\t")
        number = re.match(r"\s*(\d+)", cells[0])
        if not number or not int(number[1]) or len(cells) < 2:
            continue
        text = cells[1]
        if re.fullmatch(r'"(?:[^"]|"")*"', text):
            text = text[1:-1].replace('""', '"')
        found[int(number[1])] = text
    return found


def quoted(text):
    out = []
    for char in text:
        if char in '"\\':
            out.append("\\" + char)
        elif char == "\n":
            out.append("\\n")
        elif " " <= char <= "~":
            out.append(char)
        else:
            # The game's fonts use the Windows code page.
            out.append("".join(f"\\x{b:02x}" for b in char.encode("cp1252", "replace")))
    return '"' + "".join(out) + '"'


def slug(ledger, script):
    stem = Path(script).stem.lower()
    number = re.match(r"(?:option )?(-?\d+)", stem)
    if ledger == "es" and number:
        return "es" + number[1]
    name = number[1] if ledger == "wog" and number and number[1] != "9000" else stem
    name = re.sub(r"[^a-z0-9]+", "_", name).strip("_")
    return name if ledger == "es" else f"{PREFIX[ledger]}_{name}"


def tables(reference):
    entries = language(reference)
    files = {str(p.relative_to(reference)).lower(): p for p in (reference / "Mods").rglob("*.ert")}
    own = {path: strings(path) for path in files.values()}
    everywhere = {}
    for path in sorted(own):
        for number, text in own[path].items():
            everywhere.setdefault(number, text)
    missing = []
    for mod, script, code in sources(reference):
        found = {}
        companion = files.get(f"mods/{mod}/data/s/{script}".lower().removesuffix(".erm") + ".ert")
        if companion:
            found.update(own[companion])
        for number in map(int, NUMBER.findall(code)):
            if number in everywhere:
                found.setdefault(number, everywhere[number])
        for match in [*KEY.finditer(code), *STORED.finditer(code)]:
            key = next(filter(None, match.groups()))
            # Option 795:957 asks for a nonexistent cancel key. The bundled
            # refusal story is named fail in both language packs.
            if key == "es.795.events.9.cancel":
                key = "es.795.events.9.fail"
            if mod == "WoG Scripts" and script == "22 wog - metamorphs.erm" and key == "wog.58.transform.2":
                # Option 56 owns the two verb forms and the message template.
                for part in range(3):
                    name = f"wog.56.transform.{part}"
                    found[name] = entries[name]
                continue
            # A computed part, as in es.762.battleLog%(isPlural), matches any name.
            pattern = re.sub(r"%[A-Za-z]?\\\((?:[^()]|\\\(.*?\\\))*?\\\)|%V[f-t](?![A-Za-z])|%[A-Za-z]-?\d*", "[^.]*",
                             re.escape(key).replace(r"\%", "%").replace(r"\-", "-"))
            hits = [key] if key in entries else [k for k in entries if re.fullmatch(pattern, k)]
            if not hits and match.re is KEY:
                missing.append(f"{mod}/{script}: {key}")
            found.update((hit, entries[hit]) for hit in hits)
        if found:
            yield "text_" + slug(LEDGERS[mod], script), f"{mod}/{script}", found
    missing += [f"buttons: {key}" for key in BUTTONS if key not in entries]
    yield "text_buttons", "the button files of the mods", {k: entries[k] for k in BUTTONS if k in entries}
    if missing:
        print(f"{len(set(missing))} names without an English text:")
        print("\n".join("  " + m for m in sorted(set(missing))))


def render(script, found):
    numbers = sorted(k for k in found if isinstance(k, int))
    names = sorted(k for k in found if isinstance(k, str))
    lines = ["--!strict", "--@library", f"-- Generated by era/texts.py from {script}.",
             'return {say = require("./text").bind({']
    for key in numbers + names:
        lines.append(f'    ["{key}"] = {quoted(found[key])},')
    return "\n".join(lines + ["})}", ""])


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("reference", type=Path, help="checkout of ERA Project 2.306")
    parser.add_argument("--check", action="store_true")
    parser.add_argument("--unused", action="store_true")
    args = parser.parse_args()
    outputs, texts = {}, {}
    for name, script, found in tables(args.reference):
        if name in outputs:
            raise SystemExit(f"two scripts map to {name}")
        outputs[name], texts[name] = render(script, found), found
    folder = ROOT / "scripts"
    if args.unused:
        for name, found in texts.items():
            users = [p.read_text("utf-8") for p in folder.glob("*.luau") if f'"./{name}"' in p.read_text("utf-8")]
            unused = [k for k in found if not any(str(k) in user for user in users)]
            print(f"{name:40}{len(found):5} texts {len(unused):5} not named by a port")
        return
    stale = []
    for path in folder.glob("text_*.luau"):
        if path.stem not in outputs:
            stale.append(path.name)
            if not args.check:
                path.unlink()
    for name, source in outputs.items():
        path = folder / f"{name}.luau"
        if not path.exists() or path.read_text("utf-8") != source:
            stale.append(path.name)
            if not args.check:
                path.write_text(source, "utf-8")
    print(f"{len(outputs)} tables, {sum(map(len, texts.values()))} texts, {len(stale)} "
          + ("out of date" if args.check else "rewritten"))
    if args.check and stale:
        raise SystemExit(1)


if __name__ == "__main__":
    main()
