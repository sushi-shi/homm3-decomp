"""Make the same random maps in the original ERA and in the port, and compare the files.

    python3 era/tests/oracle/random_maps.py                 all maps of the list below
    python3 era/tests/oracle/random_maps.py '252-*' '*-2-*'   those with such a name
    ... --seeds 5                                           five maps of each kind
    ... --seeds 2 --verify-river-fault                      check the river interruption separately
    ... --summary build/generated.json                      record compared outputs, inputs and hashes
    ... --original                                          record the original only
    ... --summary after.json --compare before.json --recordings-from ../reference/build
    ... --changes era/fixes/generation/map.json              approve specific changed maps with --compare
    ... --dwellings 36-1-dry-1                              add two dwelling types from JSON
    ... --banks 36-1-dry-1                                  add a creature bank from JSON
    ... --wog-objects 36-1-dry-1                            compare two WoG objects gated by option ID

The original makes each map with its own random numbers, which original/generator.c keeps with the
address of each call. The port regenerates and checks these numbers (port/generator.cpp, target
EraGenerator). Each number has to be asked for by the same function, so the first one that is not
says where the two part. The unpacked .h3m must then be equal byte for byte, including the seed in the description.

It also compares what the two choose from: the list of treasures with their values, and the table
of objects.
"""
import argparse
from collections import Counter
import difflib
import fnmatch
import gzip
import hashlib
import itertools
import json
from pathlib import Path
import re
import shutil
import struct
import subprocess

import oracle
from oracle import Problem, ROOT, WORK
import sandbox

HERE = Path(__file__).resolve().parent
FOLDER = WORK / "random-maps"
EXTRA_OBJECTS = {
    "dwellings": (HERE / "dwellings.json", "dwelling", (("17", "301"), ("20", "302"))),
    "banks": (HERE / "banks/extra.json", "bank", (("16", "303"),)),
    "wog-objects": (HERE / "wog-objects.json", "WoG object", (("63", "4"),)),
}
SIZES = (36, 72, 108, 144, 180, 216, 252)
WATER = ("dry", "coast", "islands")
POOL = struct.Struct("<8i")  # draw, zone, min, max, flags, definition, value, weight
ANSWERS = ("made", "cannot open its file", "cannot write its file", "made no map")


def requests(seeds):
    """{name: the line for both games}. People, computers and guards change from map to map."""
    result = {}
    kinds = itertools.product(range(seeds), SIZES, (1, 2), range(len(WATER)))
    for number, (seed, size, levels, water) in enumerate(kinds):
        most = 4 if size < 72 else 8
        humans = 1 + number % 3
        computers = min(1 + number * 5 % 7, most - humans)
        teams = 1 + number % computers if number % 4 == 0 else computers    # alliances in each fourth
        name = f"{size}-{levels}-{WATER[water]}-{seed + 1}"
        result[name] = f"{name} {1000 * seed + number + 1} {size} {levels} {humans} {humans} {computers} {teams}" \
                       f" {water} {number % 3 - 1}"
    return result


# ----- playing ----------------------------------------------------------------

def build_plugin():
    source, target = HERE / "original/generator.c", WORK / "generator.era"
    if not target.exists() or target.stat().st_mtime < source.stat().st_mtime:
        gcc, *libraries = oracle.compiler()
        subprocess.run([gcc, "-O1", "-Wall", "-Wextra", "-Wno-cast-function-type", "-shared", "-static-libgcc",
                        "-Wl,--no-insert-timestamp", "-o", str(target), str(source), *libraries], check=True)
    return target


def play(folder, who, lines, files, exe):
    """Has a game make the maps. One that ends in the middle of a map begins again with the next."""
    left, records = dict(lines), []
    inventory = None
    while left:
        (folder / "maps.txt").write_text("\n".join(left.values()) + "\n")
        (folder / "records.txt").unlink(missing_ok=True)
        sandbox.run(folder, files, exe=exe)
        path = folder / "records.txt"
        text = path.read_text("cp1251", errors="replace") if path.exists() else ""
        found = [line.split("\t") for line in text.splitlines()]
        if failure := next((" ".join(row[1:]) for row in found if row[0] == "fail"), ""):
            raise Problem(f"{who}: {failure}\n  see {folder}")
        done = [row[1] for row in found if row[0] == "map"]
        # A restarted game writes its own full definitions again, including
        # legitimate duplicate rows. Keep their order and multiplicity.
        tables = ("treasure", "prototype")
        choice = [row for row in found if row[0] in tables]
        faults = {row[1]: row for row in found if row[0] == "fault" and row[1] not in done}
        if done or faults:
            if inventory is None:
                inventory = choice
                records.extend(choice)
            elif inventory != choice:
                raise Problem(f"{who}: generator definitions changed after a restart")
        records.extend(row for row in found if row[0] not in tables)
        # Compare addresses with the modules of this process only. The
        # same address can denote another plugin after a restart.
        modules = [(row[1], int(row[2]), int(row[3])) for row in found if row[0] == "module"]
        if modules:
            for name in [*done, *faults]:
                draws = folder / f"{name}.draws"
                if name in faults:
                    fault = faults[name]
                    if not draws.exists() or draws.stat().st_size != int(fault[4]) * 8:
                        continue
                    draws.with_suffix(".fault").write_text("\t".join(fault[2:]))
                name_callers(draws, modules)
        rest = [name for name in left if name not in done]
        if ["end", "0"] in found:
            if rest:
                raise Problem(f"{who}: no result for {rest[0]} before a clean exit")
            break
        if not any(row[0] == "begin" for row in found):
            raise Problem(f"{who} did not get to its first map; see {folder}")
        if not rest:
            raise Problem(f"{who} did not finish after its last map; see {folder}")
        reason = next((" ".join(row) for row in reversed(found)
                       if row[0] in ("crash", "stuck", "fault") and row[1] == rest[0]), "without a record")
        print(f"{who} stopped in map {rest[0]}: {reason}", flush=True)
        left = {name: left[name] for name in rest[1:]}
    return records


def play_original(lines, *, fixture=None):
    """Records the maps that are not there yet, and returns the folder."""
    root = FOLDER / fixture if fixture else FOLDER
    folder, plugin = root / "original", build_plugin()
    folder.mkdir(parents=True, exist_ok=True)
    game, harness = sandbox.game_id(WORK), plugin.read_bytes()
    files = {"Mods/list.txt": folder / "list.txt", "Mods/Generator/EraPlugins/generator.era": plugin}
    if fixture:
        files[f"Mods/WoG/lang/check-{fixture}.json"] = EXTRA_OBJECTS[fixture][0]
        harness += EXTRA_OBJECTS[fixture][0].read_bytes()
    keys = {name: oracle.digest(game, line, harness, oracle.RELEASED) for name, line in lines.items()}

    def fresh(name):
        path = folder / f"{name}.key"
        if not path.is_file() or path.read_text() != keys[name] or not (folder / "choice.tsv").is_file():
            return False
        answer = path.with_suffix(".answer")
        if not answer.is_file() or not path.with_suffix(".plugins").is_file():
            return False
        fields = answer.read_text().split("\t")
        draws = path.with_suffix(".draws")
        pool = path.with_suffix(".pool")
        return (len(fields) >= 3 and fields[1].isdigit() and draws.is_file()
                and pool.is_file() and pool.stat().st_size % POOL.size == 0
                and draws.stat().st_size == int(fields[1]) * 8
                and (fields[0] != "0" or path.with_suffix(".h3m").is_file()))

    missing = {name: line for name, line in lines.items() if not fresh(name)}
    if not missing:
        return folder
    for path in [folder / f"{name}.{kind}" for name in missing for kind in ("key", "h3m", "draws", "answer", "pool", "fault", "plugins")]:
        path.unlink(missing_ok=True)
    (folder / "list.txt").write_bytes("".join(mod + "\r\n" for mod in [*oracle.RELEASED, "Generator"]).encode())
    records = play(folder, "the original", missing, files, "h3era.exe")
    if sandbox.game_id(WORK) != game:
        raise Problem(f"staged game changed during map generation, see {folder}")
    choice = [row for row in records if row[0] in ("treasure", "prototype")]
    if choice:
        (folder / "choice.tsv").write_text("".join("\t".join(row) + "\n" for row in choice))
    elif any(row[0] == "map" for row in records):
        raise Problem("the original recorded no generator definitions")
    for row in records:
        if row[0] == "map":
            (folder / f"{row[1]}.answer").write_text("\t".join(row[2:]))
            (folder / f"{row[1]}.key").write_text(keys[row[1]])
    return folder


def name_callers(path, modules):
    """Plugins have another place in memory in each run. Their calls become numbers from
    0x80000000 on, which the first line of NAME.plugins names."""
    data, names = bytearray(path.read_bytes()), {}
    for at in range(0, len(data), 8):
        caller = struct.unpack_from("<I", data, at)[0]
        if 0x401000 <= caller < 0x7A0000:
            continue
        if caller not in names:
            module = next((f"{name}+{caller - base:x}" for name, base, size in modules if base <= caller < base + size),
                          f"{caller:x}")
            names[caller] = 0x80000000 + len(names), module
        struct.pack_into("<I", data, at, names[caller][0])
    path.write_bytes(data)
    path.with_suffix(".plugins").write_text("\n".join(module for _, module in names.values()))


def functions():
    """({call: index of its functions}, [functions]) of original/generator.tsv."""
    calls, sets = {}, []
    for line in (HERE / "original/generator.tsv").read_text().splitlines():
        if line.startswith(("#", "calls\t")):
            continue
        places, names = line.split("\t")
        for place in places.split():
            calls[place] = len(sets)
        sets.append(names)
    return calls, sets


class Callers:
    """The functions of the port for the calls in a file of draws."""
    def __init__(self, path):
        self.calls, self.sets = functions()
        self.plugins = path.with_suffix(".plugins").read_text().splitlines()
        # RMG_CustomizeObjectProperties.era moves the call at 5353f6 into a
        # per-run stub (registration +33746, handler +333c0). Scroll selection
        # follows createTreasureObject's draw at 546979. Never give an unrelated
        # plugin, mixed stream or second unidentified call that identity.
        unknown = [i for i, site in enumerate(self.plugins) if re.fullmatch("[0-9a-f]+", site)]
        if len(unknown) == 1:
            token = 0x80000000 + unknown[0]
            previous = None
            for caller, _ in struct.iter_unpack("<2I", path.read_bytes()):
                if caller == 0x5353F6 + 5 or (caller == token and previous != 0x546979 + 5):
                    break
                previous = caller
            else:
                self.plugins[unknown[0]] = "5353f6"

    def place(self, caller):
        return self.plugins[caller - 0x80000000] if caller >= 0x80000000 else f"{caller - 5:x}"

    def index(self, caller):
        place = self.place(caller)
        if place not in self.calls:
            raise Problem(f"original/generator.tsv does not have the call of rand() at {place}")
        return self.calls[place]


def play_port(lines, original, *, after_fault=False, fixture=None):
    root = FOLDER / fixture if fixture else FOLDER
    folder = root / ("port-after-fault" if after_fault else "port")
    program = WORK / "port"
    shutil.rmtree(folder, ignore_errors=True)
    folder.mkdir(parents=True)
    files = {"EraGenerator.exe": program / "EraGenerator.exe", "EraGenerator.map": program / "EraGenerator.map",
             "EraLuau.dll": ROOT / "build/src/Game/EraLuau.dll", "era.pack": Path(oracle.Scenario.pack)}
    for path in files.values():
        if not path.is_file():
            raise Problem(f"no {path}; build the target EraGenerator first")
    oracle.same_build(files["EraGenerator.exe"], files["EraLuau.dll"], files["era.pack"])
    modules = dict(entry.partition(" ")[::2] for entry in oracle.launcher_preset("Released"))
    for module, unless in oracle.everywhere():
        if not any(other in modules for other in unless):
            modules.setdefault(module, "")
    (folder / "era.cfg").write_text(
        "".join(f"{module} {value or oracle.default_setting(module)}\n" for module, value in modules.items()))
    (folder / "functions.txt").write_text("\n".join(functions()[1]) + "\n")
    for name in lines:
        draws = original / f"{name}.draws"
        callers, known = Callers(draws), {}
        data = bytearray()
        for caller, value in struct.iter_unpack("<2I", draws.read_bytes()):
            if caller not in known:
                known[caller] = callers.index(caller)
            data += struct.pack("<2I", value, known[caller])
        (folder / f"{name}.feed").write_bytes(data)
    if fixture:
        files[f"Mods/WoG/lang/check-{fixture}.json"] = EXTRA_OBJECTS[fixture][0]
    records = play(folder, "the port", lines, {**files, "era.cfg": folder / "era.cfg"}, "EraGenerator.exe")
    return folder, records


# ----- comparing ----------------------------------------------------------------

def text_at(data, at):
    size = struct.unpack_from("<I", data, at)[0]
    return data[at + 4:at + 4 + size], at + 4 + size


class Chart:
    """An unpacked map. The rules after the description have to be equal in both."""
    def __init__(self, path):
        self.data = gzip.decompress(path.read_bytes())
        self.version, self.has_players, self.size, self.deep = struct.unpack_from("<IBIB", self.data)
        self.name, at = text_at(self.data, 10)
        self.text, self.start = text_at(self.data, at)
        self.rest = self.data[self.start:]


def table_end(data, at):
    """The end of a table of objects that begins here, or None if there is none."""
    count = struct.unpack_from("<I", data, at)[0]
    at += 4
    if not 2 <= count < 5000:
        return None
    for _ in range(count):
        size = struct.unpack_from("<I", data, at)[0]
        if not 4 <= size < 40:
            return None
        at += 4 + size + 42         # masks, grounds, type, subtype, group, below others, nothing
        if at > len(data) - 4:
            return None
    return at


class Parts:
    """What stands where in a map of the port."""
    def __init__(self, chart, path):
        self.objects = [tuple(map(int, line.split())) for line in path.read_text().splitlines()]
        self.chart, data = chart, chart.data
        self.first = len(data) - 4 - sum(part[0] for part in self.objects)
        squares = chart.size * chart.size * (1 + chart.deep) * 7
        self.ground = next((at for at in range(chart.start, self.first - squares)
                            if table_end(data, at + squares) == self.first - 4), None)
        self.table = self.ground + squares if self.ground is not None else self.first

    def at(self, offset):
        """What a byte belongs to; it counts from the start of the rules."""
        offset += self.chart.start
        if offset >= self.first:
            at = self.first
            for size, kind, subtype, x, y, z in self.objects:
                if offset < at + size:
                    return f"object {kind}/{subtype} at {x} {y} {z}, byte {offset - at} of it"
                at += size
            return "the events after the objects"
        if offset >= self.table:
            return f"byte {offset - self.table} of the table of objects"
        if self.ground is not None and offset >= self.ground:
            square, part = divmod(offset - self.ground, 7)
            size = self.chart.size
            what = ("ground", "picture of the ground", "river", "picture of the river", "road", "picture of the road",
                    "mirrors")[part]
            return f"the {what} at {square % size} {square // size % size} {square // size // size}"
        return f"byte {offset} of the head"


def compare_maps(name, original, port):
    """The differences between the two files of a map."""
    ours = Chart(port / f"{name}.port.h3m")
    theirs, parts = Chart(original / f"{name}.h3m"), Parts(ours, port / f"{name}.parts")
    result = []
    for what in ("version", "has_players", "size", "deep", "name", "text"):
        a, b = getattr(theirs, what), getattr(ours, what)
        if a != b:
            result.append(f"the {what}: {a!r} in the original, {b!r} in the port")
    a, b = theirs.rest, ours.rest
    if a == b:
        return result
    if len(a) != len(b):
        result.append(f"{len(a)} bytes in the original, {len(b)} in the port")
        at = next((i for i, (x, y) in enumerate(zip(a, b)) if x != y), min(len(a), len(b)))
        result.append(f"first at {parts.at(at)}: {a[at:at + 8].hex(' ')} in the original, {b[at:at + 8].hex(' ')} in the port")
        return result
    places = [i for i, (x, y) in enumerate(zip(a, b)) if x != y]
    result.append(f"{len(places)} bytes differ")
    return result + [f"  {parts.at(i)}: {a[i]} in the original, {b[i]} in the port" for i in places[:10]]


def compare_pool(name, original, port):
    """Report the earliest change inside a run of calls to the same random function."""
    paths = [root / f"{name}.pool" for root in (original, port)]
    for path in paths:
        if not path.is_file() or path.stat().st_size % POOL.size:
            return [f"incomplete treasure trace at {path}"]
    with paths[0].open("rb") as a, paths[1].open("rb") as b:
        while True:
            x, y = a.read(POOL.size), b.read(POOL.size)
            if x != y:
                break
            if not x:
                return []
    definitions = [line.split("\t")[1:3] for line in (original / "choice.tsv").read_text().splitlines()
                   if line.startswith("treasure\t")]

    def show(data):
        if not data:
            return "end of choices"
        draw, zone, low, high, flags, index, value, weight = POOL.unpack(data)
        item = "weighted selection"
        if index >= 0:
            kind = "/".join(definitions[index]) if index < len(definitions) else "unknown"
            item = f"definition {index} ({kind}) value {value}"
        return f"draw {draw} zone {zone} range {low}..{high} flags {flags} {item} weight {weight}"

    return [f"first treasure difference in original: {show(x)}", f"                          in port: {show(y)}"]


def describe_break(name, index, function, original):
    """Where the two parted: the draws of the original around it, by the port's functions."""
    path = original / f"{name}.draws"
    callers, data = Callers(path), path.read_bytes()
    draws = list(itertools.islice(struct.iter_unpack("<2I", data), max(0, index - 4), index + 4))
    lines = [f"number {index} of {len(data) // 8}: the port asks in {function}"]
    for i, (caller, value) in enumerate(draws, max(0, index - 4)):
        lines.append(f"  {'>' if i == index else ' '} {i} {callers.place(caller)} "
                     f"{callers.sets[callers.index(caller)]}: {value}")
    return lines


def compare_choice(original, records):
    """What the two generators choose from."""
    theirs = (original / "choice.tsv").read_text().splitlines()
    ours = ["\t".join(row) for row in records if row[0] in ("treasure", "prototype")]
    same = True
    for kind, columns in (("treasure", "type subtype value density"),
                          ("prototype", "type subtype passable(2) trigger(2) grounds chosen-on group below")):
        a, b = [[line for line in side if line.startswith(kind)] for side in (theirs, ours)]
        found = [line for line in difflib.unified_diff(a, b, "original", "port", lineterm="", n=0) if line[0] in "+-"][2:]
        if not a or not b:
            same = False
            print(f"FAIL missing {kind}s: {len(a)} in the original, {len(b)} in the port")
        elif found:
            same = False
            print(f"FAIL {kind}s: {len(a)} in the original, {len(b)} in the port ({columns})")
            print("\n".join("  " + line for line in found[:60]) + (f"\n  and {len(found) - 60} more" if len(found) > 60 else ""))
        else:
            print(f"ok   {len(a)} {kind}s, the same in both")
    return same


def compare(lines, original, port, records):
    good, left = compare_choice(original, records), Counter()
    for text in dict.fromkeys(" ".join(row[1:]) for row in records if row[0] == "say"):
        print(f"FAIL the port shows a message: {text}")
        good = False
    completed = [row for row in records if row[0] == "map"]
    answers = {row[1]: [int(n) for n in row[2:]] for row in completed}
    if len(answers) != len(completed) or answers.keys() - lines.keys():
        raise Problem("duplicate or unrequested map in the port's results")
    breaks = {row[1]: (int(row[2]), row[3]) for row in records if row[0] == "break"}
    rolls = {row[1]: row[2:] for row in records if row[0] == "different"}
    for name in lines:
        if not (original / f"{name}.answer").exists():
            print(f"     {name}: the original did not end")
            good = False
            left["without an original"] += 1
            continue
        theirs = (original / f"{name}.answer").read_text().split("\t")
        differences = []
        if name not in answers:
            differences.append("the port did not end")
        else:
            answer, used, count, seedings, spent = answers[name]
            if count != int(theirs[1]):
                differences.append(f"the draw trace has {count} numbers, the original asked for {theirs[1]}")
            if seedings != 1:
                differences.append(f"the port seeded the generator {seedings} times")
            if name in rolls:
                i, value, actual = rolls[name]
                differences.append(f"draw {int(i)+1}: original {value}, port {actual}")
            if answer != int(theirs[0]):
                differences.append(f"the original {ANSWERS[int(theirs[0])]}, the port {ANSWERS[answer]}")
            differences += compare_pool(name, original, port)
            if name in breaks:
                differences += describe_break(name, *breaks[name], original)
            elif used != count:
                differences.append(f"the port asks for {used} numbers, the original for {count}")
            if answer == 0 and not int(theirs[0]) and name not in breaks and used == count:
                differences += compare_maps(name, original, port)
        good = good and not differences
        left["different" if differences else "equal"] += 1
        told = f"{ANSWERS[int(theirs[0])]}, {theirs[1]} numbers, {theirs[2]} ms" + (f" and {spent}" if name in answers else "")
        print(f"{'FAIL' if differences else 'ok  '} {name}: {told}" + "".join("\n     " + line for line in differences))
    print(", ".join(f"{count} maps {what}" for what, count in left.items()))
    return good


RIVER = "252-2-dry-1"


def check_river_fault(original, lines):
    """Only the seed 40 predecessor fault can replace a complete map comparison."""
    missing = {name for name in lines if not (original / f"{name}.answer").exists()}
    path = original / f"{RIVER}.fault"
    if missing != {RIVER} or not path.is_file() or path.read_text().split() != ["C0000005", "00549BD8", "1323268"]:
        raise Problem(f"expected only the river access violation after draw 1323268 of {RIVER}, "
                      f"unfinished maps: {sorted(missing)}, see {original}")


def after_fault(name, line, original, *, fixture=None):
    """Check survival separately. There is no final original map for comparison."""
    fault = original / f"{name}.fault"
    if (original / f"{name}.answer").exists() or not fault.exists():
        raise Problem(f"{name}: expected an interrupted original with complete recorded draws")
    code, pc, count = fault.read_text().split("\t")
    if int(count) <= 0 or (original / f"{name}.draws").stat().st_size != 8 * int(count):
        raise Problem(f"{name}: missing or incomplete random draws at the fault")
    port, records = play_port({name: line}, original, after_fault=True, fixture=fixture)
    for row in records:
        if row[0] == "different":
            raise Problem(f"{name}: draw {int(row[2])+1}: original {row[3]}, port {row[4]}")
        if row[0] == "break" and (row[1] != name or row[2] != count):
            raise Problem(f"{name}: {row[3]} diverged on draw {int(row[2]) + 1} of {count}, see {port}")
        if row[0] == "say":
            raise Problem(f"{name}: unexpected message: {row[1:]}")
    answers = [r for r in records if r[0] == "map"]
    if len(answers) != 1 or answers[0][1] != name:
        raise Problem(f"{name}: expected one completed map, got {len(answers)}, see {port}")
    result, used, total, seedings = answers[0][2:6]
    if seedings != "1":
        raise Problem(f"{name}: expected one seed, got {seedings}")
    if result != "0" or used != count or total != count:
        raise Problem(f"{name}: port result {result}, used {used} of {total} draws, expected {count}, see {port}")
    if not compare_choice(original, records):
        raise Problem(f"{name}: changed generator definitions")
    choices = (original / f"{name}.pool").read_bytes()
    with (port / f"{name}.pool").open("rb") as stream:
        if not choices or len(choices) % POOL.size or stream.read(len(choices)) != choices:
            raise Problem(f"{name}: treasure choices differ before the original fault")
    finished = completed_map(name, line, port)
    print(f"{name}: original {code} at {pc}, matched {count} draws up to the fault. "
          f"The port finished with {finished['objects']} objects. No original map to compare.")
    return port


def completed_map(name, request, port):
    """Fingerprint the playable map independently of gzip headers and profiling time."""
    chart = Chart(port / f"{name}.port.h3m")
    size, levels = map(int, request.split()[2:4])
    parts = Parts(chart, port / f"{name}.parts")
    if not chart.has_players or (chart.size, chart.deep) != (size, levels - 1) or parts.ground is None:
        raise Problem(f"{name}: bad map header or no tile and object tables")
    if struct.unpack_from("<I", chart.data, parts.first - 4)[0] != len(parts.objects):
        raise Problem(f"{name}: object count does not match the recorded objects")
    rolls = port / f"{name}.rolls"
    size = rolls.stat().st_size
    if not size or size % 4:
        raise Problem(f"{name}: missing or incomplete port draws")
    return {"map": hashlib.sha256(chart.data).hexdigest(), "objects": len(parts.objects),
            "draws": size // 4, "rolls": oracle.file_hash(rolls), "pool": oracle.file_hash(port / f"{name}.pool")}


def map_evidence(name, request, original, port, *, interrupted=False, review=False):
    """One verified result. An interrupted original has no final map or complete pool."""
    before = {"pool": oracle.file_hash(original / f"{name}.pool")}
    if interrupted:
        code, address, count = (original / f"{name}.fault").read_text().split()
        before["fault"] = {"code": code, "address": address}
    else:
        result, count, _ = (original / f"{name}.answer").read_text().split()
        if result != "0":
            raise Problem(f"{name}: original did not make a map")
        before["map"] = hashlib.sha256(Chart(original / f"{name}.h3m").data).hexdigest()
    before["draws"] = int(count)
    # The feed is the comparison input, with each recorded caller resolved to
    # a function list. The original process's plugin addresses can relocate.
    feed = port / f"{name}.feed"
    if feed.stat().st_size != int(count) * 8:
        raise Problem(f"{name}: missing or incomplete original draws")
    before["feed"] = oracle.file_hash(feed)
    # Discard the function-set index in every other word. This second check
    # covers each generated number independently of the observer's cursor.
    expected = memoryview(feed.read_bytes()).cast("I")[::2].tobytes()
    before["rolls"] = hashlib.sha256(expected).hexdigest()
    finished = completed_map(name, request, port)
    actual = (port / f"{name}.rolls").read_bytes()
    if review and not interrupted:
        # A reviewed choice can change the number of draws, never their values.
        common = min(len(actual), len(expected))
        actual, expected = actual[:common], expected[:common]
    if actual[:len(expected)] != expected or (not interrupted and len(actual) != len(expected)):
        raise Problem(f"{name}: independent roll trace differs from the original")
    return {"request": request, "original": before, "port": finished}


def map_summary(path, selected, original, port, fixture, interrupted, *,
                reference=None, changes=None, generator=None, records=None):
    """Save only complete, successful comparisons, including a checked fault prefix."""
    outputs, first = {}, {}
    if reference:
        import map_outcomes
        active = {name: line for name, line in selected.items() if name not in interrupted}
        callers = map_outcomes.check_run(active, records, port)
        for name, caller in callers.items():
            first[name] = {"caller": caller}
    for name, request in selected.items():
        folder = interrupted.get(name, port)
        row = map_evidence(name, request, original, folder, interrupted=name in interrupted, review=reference)
        if name not in interrupted:
            pool = folder / f"{name}.pool"
            if pool.stat().st_size % POOL.size:
                raise Problem(f"{name}: partial treasure trace")
            if reference and row["port"]["pool"] != row["original"]["pool"]:
                first.setdefault(name, {})["pool"] = compare_pool(name, original, port)
            if not reference and any(row["port"][k] != row["original"][k] for k in ("map", "pool")):
                raise Problem(f"{name}: map or candidate pool changed during comparison")
        outputs[name] = row
    if not outputs:
        raise Problem("no maps to record")
    files = [WORK / "port/EraGenerator.exe", ROOT / "build/src/Game/EraLuau.dll",
             Path(oracle.Scenario.pack), generator or WORK / "generator.era", port / "functions.txt"]
    info = {"fixture": fixture, "definitions": oracle.file_hash(original / "choice.tsv"),
            "sha256": {file.name: oracle.file_hash(file) for file in files}, "maps": outputs}
    if reference:
        info["first"] = first
        map_outcomes.compare(reference, info, path, changes)
    path.parent.mkdir(parents=True, exist_ok=True)
    pending = path.with_suffix(path.suffix + ".tmp")
    pending.write_text(json.dumps(info, indent=2) + "\n")
    pending.replace(path)
    print(f"Recorded {len(outputs)} generated maps in {path}, {len(interrupted)} after a fault")


def check_objects(original, fixture):
    """Two equal generators that both ignored the fixture would tell us nothing."""
    _, label, objects = EXTRA_OBJECTS[fixture]
    path = original / "choice.tsv"
    if not path.is_file():
        raise Problem(f"no generator definitions for the added {fixture} in {original}")
    rows = {tuple(line.split("\t")[:3]) for line in path.read_text().splitlines()}
    for kind in ("prototype", "treasure"):
        for key in objects:
            if (kind, *key) not in rows:
                raise Problem(f"the original did not register the {kind} for {label} {'/'.join(key)}, see {path}")
    if fixture == "wog-objects":
        if ("prototype", "63", "5") not in rows or ("treasure", "63", "5") in rows:
            raise Problem(f"the original must have a picture but no treasure for option 0 at 63/5, see {path}")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("names", nargs="*", default=["*"], help="patterns of SIZE-LEVELS-WATER-NUMBER")
    parser.add_argument("--seeds", type=int, default=1, help="maps of each kind")
    objects = parser.add_mutually_exclusive_group()
    objects.add_argument("--dwellings", dest="fixture", action="store_const", const="dwellings",
                         help="add single and four-unit dwellings with high subtypes")
    objects.add_argument("--banks", dest="fixture", action="store_const", const="banks",
                         help="add a creature bank with a high subtype")
    objects.add_argument("--wog-objects", dest="fixture", action="store_const", const="wog-objects",
                         help="give two WoG objects the same settings except their option IDs")
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--original", action="store_true", help="record the original only")
    mode.add_argument("--after-fault", action="store_true",
                      help="check the recorded prefix of one interrupted map and completion in the port")
    mode.add_argument("--verify-river-fault", action="store_true",
                      help=f"require the known river fault in {RIVER}, check its prefix and compare all other maps")
    parser.add_argument("--summary", type=Path, help="write the verified map and object counts and hashes as JSON")
    parser.add_argument("--compare", type=Path, help="frozen --summary for the identical input and seed set")
    parser.add_argument("--changes", type=Path, help="per-map before/after hashes and reasons")
    parser.add_argument("--recordings-from", type=Path, help="read-only reference build containing oracle/random-maps")
    args = parser.parse_args()
    if args.compare and not args.summary:
        parser.error("--compare needs --summary")
    if not args.compare and (args.changes or args.recordings_from):
        parser.error("--changes and --recordings-from require --compare")
    if args.compare and args.summary.resolve() in {p.resolve() for p in (args.compare, args.changes) if p}:
        parser.error("--summary cannot overwrite the reference or approvals")
    if args.summary and (args.original or args.after_fault):
        parser.error("--summary needs a comparison, use --verify-river-fault to include the known fault")
    lines = {name: line for name, line in requests(args.seeds).items()
             if any(fnmatch.fnmatch(name, pattern) for pattern in args.names)}
    if not lines:
        parser.error("no map has such a name")
    if args.after_fault and len(lines) != 1:
        parser.error("--after-fault needs a single map")
    if args.verify_river_fault and (args.fixture or RIVER not in lines or len(lines) < 2):
        parser.error(f"--verify-river-fault needs standard maps including {RIVER} and at least one other")
    selected = dict(lines)
    interrupted = {}
    generator = None
    if args.recordings_from:
        work = args.recordings_from / "oracle"
        original = work / "random-maps" / (args.fixture or "") / "original"
        generator = work / "generator.era"
        if not original.is_dir() or not generator.is_file():
            raise Problem(f"no generator recordings in {work}")
    else:
        original = play_original(lines, fixture=args.fixture)
    if args.verify_river_fault:
        check_river_fault(original, lines)
        interrupted[RIVER] = after_fault(RIVER, lines.pop(RIVER), original)
    if args.fixture:
        check_objects(original, args.fixture)
    if args.after_fault:
        name, line = next(iter(lines.items()))
        after_fault(name, line, original, fixture=args.fixture)
        return
    known = {name: line for name, line in lines.items() if (original / f"{name}.answer").exists()}
    if not known:
        raise Problem("the original completed no map")
    if args.original:
        if len(known) < len(lines):
            raise Problem(f"the original missed {len(lines) - len(known)} maps")
        return
    port, records = play_port(known, original, fixture=args.fixture)
    if args.compare:
        if known.keys() != lines.keys() or not compare_choice(original, records):
            raise Problem("incomplete original maps or changed generator definitions")
    elif not compare(lines, original, port, records):
        raise SystemExit(1)
    if args.summary:
        map_summary(args.summary, selected, original, port, args.fixture, interrupted, reference=args.compare,
                    changes=args.changes, generator=generator, records=records)


if __name__ == "__main__":
    main()
