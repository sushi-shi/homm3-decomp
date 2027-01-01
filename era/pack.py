"""Build a closed, strictly typed rule pack. Use the same linker as the DLL."""
import argparse
import json
from pathlib import Path
import re
import shutil
import tempfile

from compiler import Compiler
import domains
import events
import messages
import rule_names
import schema
import world

ROOT = Path(__file__).resolve().parent / "rules"
DEVELOPMENT = ROOT.parent / "development"
ID = re.compile(r"[a-z][a-zA-Z_0-9]{0,31}")
FILE = re.compile(r"[a-z][a-z_0-9]{0,63}")
MAX_SOURCE = 1024 * 1024
PRESETS = ("Era", "WoG", "AdvancedClasses")
# A bare number in place of a name stops the build. Without this it only says
# how many there are.
REFUSE = True
# These are ordinary source modules bundled once, even with multiple add-ons.
LIBRARIES = ("artifacts", "career", "combat", "hex", "numbers", "options", "origins", "site", "state", "towns")
# So is the generated catalog, for the functions of its parts.
BUNDLED = (*LIBRARIES, "catalog")


def require(ok, message):
    if not ok:
        raise ValueError(message)


def unique(pairs):
    result = {}
    for key, value in pairs:
        require(key not in result, f"duplicate field {key}")
        result[key] = value
    return result


def read(path):
    require(path.is_file() and not path.is_symlink() and path.stat().st_size <= MAX_SOURCE,
            f"expected a regular file of at most one MiB at {path}")
    return path.read_bytes()


def data(path):
    try:
        return json.loads(read(path).decode("utf-8"), object_pairs_hook=unique)
    except ValueError as exc:
        raise ValueError(f"{path} {exc}") from exc


def literal(value, depth=0):
    """The native linker reads a return literal through Luau's parser, without running it."""
    require(depth < 24, "content nesting limit")
    if type(value) is str:
        require(value.isprintable(), "control character in a content name")
        return json.dumps(value, ensure_ascii=False)
    if type(value) is int:
        require(-2147483648 <= value <= 2147483647, "content integer out of range")
        return str(value)
    if type(value) is bool:
        return "true" if value else "false"
    if type(value) is list:
        return "{" + ",".join(literal(v, depth+1) for v in value) + "}"
    require(type(value) is dict, "only finite integer, boolean, string and table data is allowed")
    return "{" + ",".join(f"[{literal(k, depth+1)}]={literal(v, depth+1)}" for k, v in sorted(value.items())) + "}"


def union(names):
    return " | ".join(json.dumps(s) for s in names) or "never"


def additions(modules, domain, section, capacity):
    """Match the native linker's pack-wide order, independent of feature selection."""
    names = set()
    for feature, module in modules.items():
        definitions = module.get("definitions", {})
        if section not in definitions:
            continue
        rows = definitions[section]
        require(type(rows) is dict and rows, f"{feature} needs named {section} entries")
        for key, row in rows.items():
            require(type(row) is dict, f"{feature} invalid {section} entry {key}")
            if domain is domains.BANK and "kind" in row:
                continue  # Replacements name an existing encounter.
            require(ID.fullmatch(key) and events.field(key) == key and key not in domain.names and key not in names,
                    f"{feature} invalid or duplicate {domain.table} {key}")
            names.add(key)
    require(len(names) + domain.names["count"] <= capacity, f"too many {domain.plural}")
    return sorted(names)


def roster_names(modules):
    return additions(modules, domains.CREATURE, "roster", domains.CREATURE_ROWS)


def bank_names(modules):
    # A square keeps the site's subtype in a signed short.
    return additions(modules, domains.BANK, "banks", 32768)


def bank_ids(modules):
    first = domains.BANK.names["count"]
    return {name: first + i for i, name in enumerate(bank_names(modules))}


def landmark_names(modules):
    return additions(modules, domains.LANDMARK, "landmarks", 32768)


def landmark_ids(modules):
    first = domains.LANDMARK.names["count"]
    return {name: first + i for i, name in enumerate(landmark_names(modules))}


def roster_ids(modules):
    """Use the same link order for asset compilers and for the generated catalogue."""
    first = domains.CREATURE.names["count"]
    return {key: first + i for i, key in enumerate(roster_names(modules))}


def roster_table(modules):
    """The names and map graphics assigned by this particular build."""
    ids = roster_ids(modules)
    rows = {name: unit for module in modules.values()
            for name, unit in module.get("definitions", {}).get("roster", {}).items()}
    entries = ["creature\tid\tadventure\n"]
    for key, number in ids.items():
        picture = rows[key]["appearance"]["adventure"]
        entries.append(f"{key}\t{number}\t{picture}\n")
    return "".join(entries).encode("ascii")


def types(creatures=()):
    """The kinds that a definition or a term calls by a word."""
    sdk = ["--!strict", "-- Generated by era/pack.py from era/domains.py."]
    usual = {}
    for domain in (domains.RESOURCE, domains.SKILL, domains.CREATURE, domains.ITEM, domains.SPELL):
        ids = [domain.called(number)[0] for number in range(max(domain.names.values()) + 1)]
        if creatures and domain is domains.CREATURE:
            ids[domain.names["count"]:] = creatures
        require(all(ID.fullmatch(call) for call in ids), f"invalid {domain.name} entries")
        # Luau bounds the length of one type expression. Keep precise
        # singleton names even with hundreds of additions to a catalogue.
        def choices(keys):
            return "\n    | ".join(union(keys[i:i+5]) for i in range(0, len(keys), 5))

        if len(ids) <= 256:
            sdk.append(f"export type {domain.name} =\n    " + choices(ids))
        else:
            parts = []
            for start in range(0, len(ids), 128):
                part = f"{domain.name}Part{len(parts)}"
                parts.append(part)
                sdk.append(f"type {part} =\n    " + choices(ids[start:start+128]))
            sdk.append(f"export type {domain.name} = " + " | ".join(parts))
        usual[domain.name] = ids
    # Sequences let authors walk finite maps in native identity order.
    sdk.extend(["", "local skills: {Skill} = " + literal(usual["Skill"])])
    if creatures:
        # A long table literal can cause Luau to widen the names to string.
        # Check each element against the full union without a type cast.
        sdk.append("local creatures: {Creature} = {}")
        sdk.extend(f"creatures[{i}] = {literal(name)}" for i, name in enumerate(usual["Creature"], 1))
    else:
        sdk.append("local creatures: {Creature} = " + literal(usual["Creature"]))
    sdk.append("return table.freeze({skills = table.freeze(skills), creatures = table.freeze(creatures)})")
    return ("\n".join(sdk) + "\n").encode()


def subscriptions(feature, table):
    """Expand short event bindings to one unambiguous representation in the pack."""
    require(type(table) is dict and table, f"{feature} needs named events")
    entries = []
    for channel, binding in table.items():
        require(channel in schema.events and channel != "EditDialog", f"{feature} invalid event {channel}")
        for value in (binding if type(binding) is list else [binding]):
            row = {"rule": value} if type(value) is str else value
            require(type(row) is dict and "rule" in row and row.keys() <= {"rule", "priority", "when"},
                    f"{feature} invalid {channel} listener")
            require(type(row["rule"]) is str and type(row.get("priority", 0)) is int,
                    f"{feature} expected an event function and integer priority")
            require("when" not in row or (type(row["when"]) is dict and row["when"]),
                    f"{feature} needs fields of {channel} in its condition")
            entries.append({"on": channel, **row})
    require(0 < len(entries) <= 256, f"{feature} invalid event count")
    return entries


def declarations(modules):
    # Check each function that the features name against its type.
    checks = []
    needs_events = needs_rules = False
    for name, content in modules.items():
        for event in content.get("events", []):
            path, dot, member = event["rule"].partition(".")
            require(dot and ID.fullmatch(member),
                    f"{name} unknown event function {event['rule']}")
            needs_events = True
            view, draft = schema.events[event["on"]]
            checks.extend([f"-- {name}", "do", f'    local source = require("./{path.split("/", 1)[1]}")',
                           f'    local _callback: (E.{view}, E.{draft}) -> () = source["{member}"]', "end"])
        for rule in content["bindings"]:
            if "rule" not in rule:
                continue
            path, dot, member = rule["rule"].partition(".")
            require(not dot or ID.fullmatch(member), f"{name} unknown rule {rule['rule']}")
            needs_rules = True
            checks.extend([f"-- {name}", "do", f'    local source = require("./{path.split("/", 1)[1]}")',
                           f"    local _contract: G.Rule = source{dot}{member}", "end"])
    header = ["--!strict"]
    if needs_rules:
        header.append('local G = require("./api/game")')
    if needs_events:
        header.append('local E = require("./api/events")')
    return "\n".join(header + checks) + "\n"


def attach(features, areas, sources):
    """Link author-facing references inside one add-on. Its root on disk is
    irrelevant to both the pack and saves, as is the order of --add flags."""
    scope = min(features)
    by_name = {}
    for path in sources:
        by_name.setdefault(path.split("/")[1], []).append(path)
    for name, content in features.items():
        for row in [*content["bindings"], *content.get("events", [])]:
            if "rule" not in row:
                continue
            reference = row["rule"]
            require(type(reference) is str, f"{name} expected a rule name")
            path, dot, member = reference.partition(".")
            if "/" not in path:
                local = f"{areas[name]}/{path}"
                if local in sources:
                    path = local
                else:
                    matches = by_name.get(path, [])
                    require(len(matches) == 1, f"{name} unknown or ambiguous rule {reference}, use area/file")
                    path = matches[0]
            require(path in sources, f"{name} unknown rule {reference}")
            row["rule"] = f"{scope}/{path}{dot}{member}"
    return scope


def collect(roots, *, development=False, packages=None):
    programs, modules = {}, {}
    for root in roots:
        require(root.is_dir() and not root.is_symlink(), f"expected content directory {root}")
        editor = root.resolve() == DEVELOPMENT
        require(not editor or development, "use --development to include editor tools")
        local_features = []
        sources, owners = {}, {}
        shared = {}
        areas = []
        for area in sorted(root.iterdir()):
            if area.name == "api" or area.name.startswith("."):
                continue
            require(not area.is_symlink(), f"expected local files in {root}")
            if area.is_dir():
                require(FILE.fullmatch(area.name), f"invalid rule directory {area}")
                areas.append(area)
        for path in (p for area in areas for p in sorted(area.glob("*.luau"))):
            require(FILE.fullmatch(path.stem), f"invalid behavior {path}")
            src = read(path)
            require(src.startswith((b"--!strict\n", b"--!strict\r\n")) and b"\0" not in src, f"{path} requires strict Luau")
            sources[f"{path.parent.name}/{path.stem}"] = src
        for path in (p for area in areas for p in sorted(area.glob("*.json"))):
            group = data(path)
            require(type(group) is dict and group, f"{path} must contain named features")
            for key, content in group.items():
                require(FILE.fullmatch(key) and key not in modules and key != "contracts", f"invalid or duplicate feature {key}")
                require(type(content) is dict and "description" in content
                        and content.keys() <= {"description", "bindings", "exclusive", "media", "group",
                                              "definitions", "messages", "events", "attributes", "setting",
                                              "shared", "tool"}, f"{key} feature fields")
                require(key.startswith("development_") == editor, "reserved editor feature " + key)
                if "tool" in content:
                    require(editor and content["tool"] is True, "only developer tools may open the editor")
                if "events" in content:
                    content["events"] = subscriptions(key, content["events"])
                if "shared" in content:
                    members = content.pop("shared")
                    require((members is True or (type(members) is list and members and
                            all(type(item) is str for item in members) and len(members) == len(set(members))))
                            and (content.get("events") or content.get("definitions") or content.get("attributes"))
                            and len(key) <= 56
                            and content.keys() <= {"description", "messages", "events", "attributes",
                                                   "bindings", "definitions", "exclusive"},
                            f"{key} shared rules need events, definitions or attributes and owning features or true")
                    shared[key] = members
                else:
                    local_features.append(key)
                if "definitions" in content:
                    require(type(content["definitions"]) is dict and content["definitions"], f"{key} empty definitions")
                if "bindings" in content:
                    require(type(content["bindings"]) is list and content["bindings"], f"{key} empty bindings")
                content.setdefault("bindings", [])
                content.setdefault("group", path.stem.replace("_", " ").capitalize())
                messages.compile_feature(key, content)
                modules[key] = content
                owners[key] = path.parent.name
        # One group can serve several selectable options. It owns the state,
        # attribute bindings and role once, regardless of how many are on.
        switches = set()
        for key, members in shared.items():
            active = local_features if members is True else members
            require(active and set(active) <= set(local_features),
                    f"{key} must accompany features from its own content root")
            if members is not True:
                switches.update(active)
            modules[key]["with"] = sorted(active)
        for key in local_features:
            content = modules[key]
            require(key in switches or content["bindings"] or content.get("definitions") or content.get("events")
                    or content.get("tool") or "setting" in content or "attributes" in content,
                    f"{key} needs a rule or shared implementation")
        for key in owners:
            content = modules[key]
            if "exclusive" not in content:
                continue
            role = content["exclusive"]
            require(type(role) is str and ID.fullmatch(role), f"{key} invalid exclusive role")
            for owner in content.get("with", [key]):
                provides = modules[owner].setdefault("providers", {})
                require(role not in provides, f"{owner} selects two providers for {role}")
                provides[role] = key
        require(owners or not sources, f"no feature declarations for scripts in {root}")
        if owners:
            features = {key: modules[key] for key in owners}
            scope = attach(features, owners, sources)
            programs.update({f"{scope}/{path}": src for path, src in sources.items()})
            if packages is not None:
                packages[scope] = features
    require(0 < len(modules) <= 512 and len(modules) + len(programs) + len(BUNDLED) <= 1024, "pack feature limit")
    return dict(sorted(programs.items())), dict(sorted(modules.items()))


def presets(base, modules):
    result = {}
    if (base / "profiles.json").exists():
        result = data(base / "profiles.json")
        require(type(result) is dict and result.keys() <= set(PRESETS), "invalid profiles")
        for profile, enabled in result.items():
            require(type(enabled) is list and enabled and len(enabled) == len(set(enabled)) and
                    set(enabled) <= modules.keys(), f"unknown or duplicate rule in {profile}")
            roles = {}
            for key in enabled:
                for role, provider in modules[key].get("providers", {}).items():
                    require(roles.setdefault(role, provider) == provider,
                            f"conflicting {role} providers in {profile}")
    return result


def metadata(name, mod, profiles):
    # The launcher reads only this comment and the byte-counted record headers.
    text, group = mod["description"], mod["group"]
    for field, value, limit in (("description", text, 220), ("group", group, 48)):
        require(type(value) is str and value.isprintable() and value.strip() == value and
                0 < len(value.encode()) <= limit, f"{name} {field}")
    require("media" not in mod or mod["media"] == "wog", f"{name} media")
    info = {"description": text, "group": group,
            "presets": sorted(p for p, ids in profiles.items() if name in ids)}
    for label in ("media", "providers"):
        if label in mod:
            info[label] = mod[label]
    header = json.dumps(info, separators=(",", ":"), sort_keys=True)
    require(len(header) <= 2048, f"{name} feature metadata exceeds two KiB")
    return "--@feature " + header


def profile_text(names):
    return ("# Enable one feature per line. Order is immaterial.\n"
            + "".join(f"# {name}\n" for name in names)).encode()


def bundle(programs, modules, profiles):
    header = schema.generate()["era_schema.h"]
    version = int(re.search(r"schemaId = 0x([0-9a-f]+)", header)[1], 16)
    pack = bytearray(f"ERA-LUAU-2 {version}\n".encode())

    def append(kind, name, src):
        require(0 < len(src) <= MAX_SOURCE, f"size limit for {name}")
        pack.extend(f"{kind} {name} 1 {len(src)}\n".encode())
        pack.extend(src)
        require(len(pack) <= 24 * MAX_SOURCE, "pack exceeds 24 MiB")

    for name, src in programs.items():
        append("lib", name, src)
    for name, mod in modules.items():
        linked = {k: v for k, v in mod.items() if k not in ("description", "media", "group", "providers") and v != []}
        if "with" in linked:
            append("lib", "_shared_" + name, ("--!strict\nreturn " + literal(linked) + "\n").encode())
            continue
        info = metadata(name, mod, profiles)
        append("mod", name, ("--!strict\n" + info + "\nreturn " + literal(linked) + "\n").encode())
    return bytes(pack)


def sdk_sources(modules):
    creatures = roster_names(modules)
    files = {
        "game": read(ROOT / "api/game.luau"),
        "ids": types(creatures),
        "catalog": events.catalogue(creatures, bank_names(modules), landmark_names(modules)).encode(),
        "events": events.declarations().encode(),
        "world": world.declarations().encode(),
        "text": messages.declarations(modules).encode(),
    }
    for name in LIBRARIES:
        files[name] = read(ROOT / "api" / (name + ".luau"))
    return files


def write_sdk(roots, files):
    # Editors resolve imports from the author's source directory. Additional
    # roots get their own view of the combined pack, leaving stock types alone.
    for root in roots[1:] or roots:
        for name, source in files.items():
            publish(root / "api" / (name + ".luau"), source)


def stage(staged, additions=(), *, compiler=None, base=ROOT, sdk=False, development=False, export_roster=False):
    roots = [base, *additions]
    if development:
        require(base == ROOT and not sdk, "editor tools require the engine source and a separate pack")
        roots.append(DEVELOPMENT)
    packages = {}
    programs, modules = collect(roots, development=development, packages=packages)
    selectable = {name: m for name, m in modules.items() if "with" not in m}
    profiles = presets(base, selectable)
    generated = sdk_sources(modules)
    for scope, features in packages.items():
        folder = staged / scope
        (folder / "api").mkdir(parents=True)
        for name, source in generated.items():
            (folder / "api" / (name + ".luau")).write_bytes(source)
        (folder / "contracts.luau").write_text(declarations(features), encoding="utf-8")
    for name, src in programs.items():
        path = staged / (name + ".luau")
        path.parent.mkdir(exist_ok=True)
        path.write_bytes(src)
    (staged / "subscriptions.json").write_text(json.dumps(rule_names.subscriptions(modules)), encoding="utf-8")
    if compiler:
        compiler.analyze(staged)
        compiler.names(staged, REFUSE)
    for name in BUNDLED:
        programs[f"sdk/api/{name}"] = generated[name]
    pack = bundle(programs, modules, profiles)
    if compiler:
        checked = staged / "era.pack"
        checked.write_bytes(pack)
        # Opening a disabled pack checks individual bindings. The selected
        # set can also introduce cross-feature cycles or inconsistent sites.
        for profile, enabled in [("pack", []), *profiles.items()]:
            compiler.link(checked, profile, enabled)
    if export_roster and not (compiler and compiler.plan):
        (staged / "roster.tsv").write_bytes(roster_table(modules))
    if sdk and not (compiler and compiler.plan):
        write_sdk(roots, generated)
    return pack, list(selectable)


def publish(path, data):
    if path.is_file() and path.read_bytes() == data:
        return
    path.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=path.parent) as tmp:
        pending = Path(tmp) / path.name
        pending.write_bytes(data)
        pending.replace(path)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--analyzer", default="luau-analyze")
    parser.add_argument("--linker", default=str(ROOT.parents[1] / "build/runtime/EraLink"))
    parser.add_argument("--add", action="append", type=Path, default=[], metavar="DIR")
    parser.add_argument("--source", type=Path, default=ROOT)
    parser.add_argument("--sdk", action="store_true",
                        help="write editor declarations to api/ in each --add directory, or --source")
    parser.add_argument("--development", action="store_true", help="include local scenario editor features")
    parser.add_argument("--output", type=Path)
    parser.add_argument("--profile", type=Path)
    parser.add_argument("--roster", type=Path, metavar="FILE.tsv",
                        help="write the names, pack IDs and map sprites of the additional creatures")
    parser.add_argument("--preset", choices=PRESETS, help="write a playable --profile instead of a commented template")
    parser.add_argument("--enable", default=[], action="append", metavar="FEATURE",
                        help="include one feature in --profile, alone or with a preset, repeatable")
    parser.add_argument("--plan", action="store_true", help="show pending build steps without running or publishing")
    parser.add_argument("--verbose", action="store_true", help="show build keys and cache hits")
    args = parser.parse_args()
    try:
        if args.roster:
            require(args.output and args.roster.suffix.lower() == ".tsv", "--roster needs --output and a .tsv file")
            require(all(args.roster.resolve() != path.resolve() for path in (args.output, args.profile) if path),
                    "roster, output and profile need separate paths")
        if args.sdk and not (args.output or args.profile or args.preset or args.enable):
            require(not args.development, "the public SDK excludes editor tools")
            roots = [args.source.resolve(), *args.add]
            _, modules = collect(roots)
            files = sdk_sources(modules)
            if not args.plan:
                write_sdk(roots, files)
            return
        tools = []
        for cmd in (args.analyzer, args.linker):
            path = shutil.which(cmd)
            require(path, f"missing {cmd}")
            tools.append(Path(path).resolve())
        compiler = Compiler(*tools, plan=args.plan, verbose=args.verbose)
        require(not args.output or not args.profile or args.output.resolve() != args.profile.resolve(),
                "output and profile need separate paths")
        for path in (args.output, args.profile, args.roster):
            require(not path or path.suffix.lower() not in (".luau", ".json"), f"refusing to overwrite source {path}")
            require(not path or not path.exists() or path.is_file(), f"expected a destination file at {path}")
        require(not (args.preset or args.enable) or args.profile, "selection needs a --profile destination")
        require(all(FILE.fullmatch(key) for key in args.enable), "invalid feature name")
        with tempfile.TemporaryDirectory() as tmp:
            pack, modules = stage(Path(tmp), args.add, compiler=compiler, base=args.source.resolve(),
                                  sdk=args.sdk, development=args.development, export_roster=args.roster)
            template = profile_text(modules)
            if args.preset or args.enable:
                enabled = list(args.enable)
                if args.preset:
                    profiles = data(args.source / "profiles.json")
                    require(args.preset in profiles, f"source has no {args.preset} preset")
                    enabled.extend(profiles[args.preset])
                require(len(set(enabled)) == len(enabled), "duplicate feature selection")
                require(not set(enabled).difference(modules), "unknown feature selection")
                if args.enable:
                    compiler.link(Path(tmp) / "era.pack", "profile", enabled)
                template = "".join(f"{name} 1\n" for name in sorted(enabled)).encode()
            if args.roster and not compiler.plan:
                roster = (Path(tmp) / "roster.tsv").read_bytes()
        if compiler.plan:
            return
        if args.profile:
            publish(args.profile, template)
        if args.roster:
            publish(args.roster, roster)
        if args.output:
            publish(args.output, pack)
        print(f"Strict Luau and native linking passed for {len(modules)} rule features")
    except (ValueError, KeyError, TypeError, AttributeError, OSError) as exc:
        parser.error(str(exc))


if __name__ == "__main__":
    main()
