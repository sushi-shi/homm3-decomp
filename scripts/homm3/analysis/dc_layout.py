"""Dreamcast class layouts against the authored records (size, members, bases, vtables).

`homm3 dreamcast layout` joins every complete NB11 class/struct/union record to
the authored record of the same (qualified, case/underscore-folded) name, read
through libclang under each game unit's profile, and compares:

- the class size;
- each data member: name correlation (exact, owning `Before normalization`
  comment, docs/reference/original-member-names.tsv, scope/Hungarian folding),
  then its byte offset, bit-field position and storage size; a pair whose
  exact spelling differs is listed as `spelling` (the original spelling wins);
- direct base classes, their order and offsets;
- the virtual-function table: the slot each introducing virtual method
  occupies (CodeView records it as a byte offset) against the slot the
  authored declaration order gives it;
- user-declared special members: CodeView marks implicitly generated
  constructors, destructors and `operator=` `compgenx`, so a destructor or
  assignment the class declares, and its constructor arities, are positive
  facts (a member the DC build never generated is simply absent).

SH4 and x86 agree on the sizes and alignment of every scalar the game uses
(4-byte pointers, int and long, natural alignment), so a layout difference is
a source difference between RoE Dreamcast and our Complete reconstruction:
either Complete changed the class (retail field offsets decide: record why
beside the class) or the source is wrong. Member names without any
correlation that sit at the same offset as an unmatched authored member of
the same size are reported as rename leads. Read-only; nothing is edited.
"""
from __future__ import annotations

from collections import Counter, defaultdict
import csv
import json
from pathlib import Path
import sys

from homm3.analysis.source_facts import name_key, semantic_name_key

SCHEMA = "homm3.dreamcast-layout.v1"
INTRODUCING = ("introducing virtual", "pure introducing virtual")
VIRTUAL = ("virtual", "pure virtual") + INTRODUCING


# --- Dreamcast ----------------------------------------------------------------

def dc_records(types) -> dict[str, dict]:
    """Fullest complete definition per class name, decoded for comparison."""
    best: dict[str, tuple[int, dict]] = {}
    for index in sorted(types.records):
        item = types.get(index)
        if item.get("kind") not in ("class", "struct", "union") or item.get("forward"):
            continue
        name = item.get("name", "")
        if not name or name.startswith(("cv_type_", "<unnamed", "__unnamed")) or "<" in name:
            continue
        fields = types.fields(item.get("fields", 0))
        score = len(fields)
        if name not in best or score > best[name][0]:
            best[name] = (score, {"index": index, "item": item, "fields": fields})
    out = {}
    for name, (_score, entry) in best.items():
        item, fields = entry["item"], entry["fields"]
        members, bases, slots, statics, nested = [], [], [], [], []
        special = {"ctors": [], "implicit": []}
        short = name.rsplit("::", 1)[-1]
        vfptr = False
        for field in fields:
            kind = field["kind"]
            if kind == "method":
                generated = bool(field["attributes"] >> 8 & 1)  # CV fldattr compgenx
                role = special_role(field["name"], short)
                if role and generated:
                    special["implicit"].append(role)
                elif role == "ctor":
                    function = types.get(field["type"])
                    arguments = [t for t in types.get(function.get("arguments", 0)).get("types", [])
                                 if t]
                    # The SH compiler does not mark an implicit copy constructor
                    # compgenx, so copy constructors are not compared at all.
                    if not (len(arguments) == 1 and copy_parameter(types.declaration(arguments[0]),
                                                                   short)):
                        special["ctors"].append(len(arguments))
                elif role:
                    special[role] = "user"
            if kind == "member":
                target = types.get(field["type"])
                bit = None
                if target.get("kind") == "bitfield":
                    bit = (target["position"], target["length"])
                    storage = types.size(target["target"])
                else:
                    storage = types.size(field["type"])
                members.append({"name": field["name"], "offset": field["offset"],
                                "bit": bit, "size": storage,
                                "type": types.declaration(field["type"])})
            elif kind == "base":
                bases.append({"name": types.get(field["type"]).get("name", ""),
                              "offset": field["offset"]})
            elif kind == "vfptr":
                vfptr = True
            elif kind == "method" and field.get("property") in INTRODUCING:
                function = types.get(field["type"])
                arguments = types.get(function.get("arguments", 0)).get("types", [])
                slots.append({"name": field["name"], "slot": field.get("vtable_offset", 0) // 4,
                              "arity": len([t for t in arguments if t])})
            elif kind == "static_member":
                statics.append(field["name"])
            elif kind == "nested_type":
                nested.append(field["name"])
        out[name] = {"name": name, "kind": item["kind"], "size": item.get("size"),
                     "type_index": entry["index"], "members": members, "bases": bases,
                     "vfptr": vfptr, "slots": sorted(slots, key=lambda s: s["slot"]),
                     "special": special,
                     "statics": statics, "nested": nested}
    return out


def copy_parameter(declaration: str, short: str) -> bool:
    text = declaration.replace("const ", "").replace("struct ", "").replace("class ", "").strip()
    return text.rstrip("& ").rsplit("::", 1)[-1] == short and text.endswith("&")


def special_role(method: str, short: str) -> str | None:
    if method == short:
        return "ctor"
    if method == "~" + short:
        return "dtor"
    if method == "operator=":
        return "assign"
    return None


# --- authored -----------------------------------------------------------------

def member_aliases(root: Path) -> dict[tuple[str, str], set[str]]:
    """(class key, current member key) -> Dreamcast spellings from the reviewed TSV."""
    path = root / "docs/reference/original-member-names.tsv"
    out: dict[tuple[str, str], set[str]] = defaultdict(set)
    if not path.exists():
        return out
    rows = (line for line in path.read_text().splitlines() if line and not line.startswith("#"))
    for row in csv.DictReader(rows, delimiter="\t"):
        out[(name_key(row["class"]), name_key(row["current_member"]))].add(
            name_key(row["dreamcast_member"]))
    return out


def collect_authored(ci, commands, root: Path, mirror: Path, wanted: set[str]):
    from homm3.analysis.access_facts import is_project_file, owning_member_keys, qualified_owner
    from homm3.core import clang
    record_kinds = (ci.CursorKind.CLASS_DECL, ci.CursorKind.STRUCT_DECL, ci.CursorKind.UNION_DECL)
    index = ci.Index.create()
    records: dict[str, dict] = {}
    variants: dict[str, set] = defaultdict(set)
    sources: dict[Path, str] = {}
    failures = []
    for n, row in enumerate(commands, 1):
        src = Path(row["file"])
        print(f"# [{n}/{len(commands)}] {src.name}", file=sys.stderr)
        args = [a for a in row["arguments"][1:] if a != "/c" and Path(a).resolve() != src.resolve()]
        args = ["--driver-mode=cl", "-fsyntax-only", "-ferror-limit=0"] + args
        try:
            tu = clang.parse_source(index, src, args,
                                    options=ci.TranslationUnit.PARSE_SKIP_FUNCTION_BODIES)
        except ci.TranslationUnitLoadError as exc:
            failures.append({"file": str(src), "error": str(exc)})
            continue
        pending = list(tu.cursor.get_children())
        while pending:
            cursor = pending.pop()
            loc = cursor.location.file
            if loc is None or not is_project_file(Path(loc.name), root, mirror):
                continue
            if cursor.kind == ci.CursorKind.NAMESPACE:
                pending.extend(cursor.get_children())
                continue
            if cursor.kind not in record_kinds or not cursor.is_definition():
                continue
            pending.extend(c for c in cursor.get_children() if c.kind in record_kinds)
            owner = qualified_owner(cursor, ci)
            name = f"{owner}::{cursor.spelling}" if owner else cursor.spelling
            if not cursor.spelling or name_key(name) not in wanted:
                continue
            size = cursor.type.get_size()
            if size < 0:
                continue
            path = Path(loc.name)
            if path not in sources:
                sources[path] = path.read_text()
            record = {"name": name, "size": size, "file": str(path.relative_to(root)),
                      "line": cursor.location.line, "members": [], "bases": [],
                      "virtuals": [], "special": {"ctors": []}}
            for child in cursor.get_children():
                if child.kind == ci.CursorKind.CONSTRUCTOR:
                    arguments = list(child.get_arguments())
                    if not (len(arguments) == 1 and copy_parameter(
                            arguments[0].type.spelling, cursor.spelling)):
                        record["special"]["ctors"].append(len(arguments))
                elif child.kind == ci.CursorKind.DESTRUCTOR:
                    record["special"]["dtor"] = "user"
                elif child.kind == ci.CursorKind.CXX_METHOD and child.spelling == "operator=":
                    record["special"]["assign"] = "user"
                if child.kind == ci.CursorKind.FIELD_DECL:
                    offset = child.get_field_offsetof()
                    bit = (offset % 8, child.get_bitfield_width()) if child.is_bitfield() else None
                    keys = owning_member_keys(sources[path], child.extent.start.offset,
                                              name, child.spelling)
                    record["members"].append({
                        "name": child.spelling, "keys": keys,
                        "offset": offset // 8 if not child.is_bitfield() else None,
                        "bit_offset": offset, "bit": bit,
                        "size": child.type.get_size(), "type": child.type.spelling})
                elif child.kind == ci.CursorKind.CXX_BASE_SPECIFIER:
                    base = child.type.get_declaration()
                    base_owner = qualified_owner(base, ci)
                    try:
                        offset = child.get_base_offsetof(cursor) // 8
                    except Exception:  # noqa: BLE001 - virtual bases have no static offset
                        offset = None
                    record["bases"].append({
                        "name": f"{base_owner}::{base.spelling}" if base_owner else base.spelling,
                        "offset": offset})
                elif (child.kind in (ci.CursorKind.CXX_METHOD, ci.CursorKind.DESTRUCTOR)
                      and child.is_virtual_method()):
                    record["virtuals"].append({
                        "name": child.spelling, "destructor": child.kind == ci.CursorKind.DESTRUCTOR,
                        "signature": ([a.type.get_canonical().spelling for a in child.get_arguments()],
                                      child.is_const_method())})
            for member in record["members"]:
                if member["offset"] is None:
                    member["offset"] = member["bit_offset"] // 8
            variants[name].add((size, tuple((m["name"], m["bit_offset"]) for m in record["members"])))
            records.setdefault(name, record)
    return records, {"failures": failures,
                     "variants": {k: len(v) for k, v in variants.items() if len(v) > 1}}


# --- comparison ---------------------------------------------------------------

def introduced_virtuals(name: str, records: dict[str, dict], cache: dict) -> tuple[int, list]:
    """(inherited slot count, introduced method names) along the primary-base chain."""
    if name in cache:
        return cache[name]
    cache[name] = (0, [])
    record = records.get(name)
    if record is None:
        return cache[name]
    inherited: list = []
    if record["bases"]:
        base = record["bases"][0]["name"]
        count, _own = introduced_virtuals(base, records, cache)
        inherited = list(cache.get(("keys", base), []))
    keys = list(inherited)
    introduced = []
    for method in record["virtuals"]:
        key = ("~",) if method["destructor"] else (method["name"], tuple(method["signature"][0]),
                                                   method["signature"][1])
        if key not in keys:
            keys.append(key)
            introduced.append("~" if method["destructor"] else method["name"])
    cache[("keys", name)] = keys
    cache[name] = (len(inherited), introduced)
    return cache[name]


def slot_key(name: str) -> str:
    # The SH compiler names a virtual destructor's slot __vecDelDtor.
    return "~" if name.startswith("~") or name == "__vecDelDtor" else name_key(name)


def compare_slots(dc: dict, ours: dict, records: dict, cache: dict) -> tuple[list, list]:
    """Compare this class's own vtable additions: first slot and relative order.

    Destructor slots are left out on both sides: every Dreamcast class with a
    vfptr lists its compiler-generated `__vecDelDtor` as introducing slot 0.
    """
    dc_slots = [s for s in dc["slots"] if slot_key(s["name"]) != "~"]
    if not dc_slots:
        return [], []
    inherited, introduced = introduced_virtuals(ours["name"], records, cache)
    authored = [(inherited + i, slot_key(n), n) for i, n in enumerate(introduced)
                if slot_key(n) != "~"]
    findings, rows = [], []
    dc_first = dc_slots[0]["slot"]
    our_first = authored[0][0] if authored else None
    if our_first is not None and dc_first != our_first:
        findings.append({"kind": "vtable-base-count", "dc": dc_first, "authored": our_first})
    authored_keys = list(dict.fromkeys(key for _slot, key, _name in authored))
    position = {key: slot for slot, key, _name in reversed(authored)}
    dc_keys = list(dict.fromkeys(slot_key(s["name"]) for s in dc_slots))
    common_dc = [k for k in dc_keys if k in position]
    common_ours = [k for k in authored_keys if k in set(dc_keys)]
    kept = set(longest_common_subsequence(common_dc, common_ours))
    seen = set()
    for slot in dc_slots:
        key = slot_key(slot["name"])
        if key in seen:  # overloads share a name; order among them is not compared
            continue
        seen.add(key)
        status = "missing" if key not in position else "agree" if key in kept else "moved"
        rows.append({"name": slot["name"], "dc": slot["slot"], "status": status,
                     "authored": position.get(key)})
    moved = [r["name"] for r in rows if r["status"] == "moved"]
    if moved:
        findings.append({"kind": "vtable-order", "methods": moved,
                         "dc": common_dc, "authored": common_ours})
    missing = [r["name"] for r in rows if r["status"] == "missing"]
    if missing:
        findings.append({"kind": "vtable-missing", "methods": missing})
    extra = [name for _slot, key, name in authored if key not in seen]
    if extra:
        findings.append({"kind": "vtable-extra", "methods": extra})
    return findings, rows


def longest_common_subsequence(a: list, b: list) -> list:
    table = [[0] * (len(b) + 1) for _ in range(len(a) + 1)]
    for i in range(len(a) - 1, -1, -1):
        for j in range(len(b) - 1, -1, -1):
            table[i][j] = (table[i + 1][j + 1] + 1 if a[i] == b[j]
                           else max(table[i + 1][j], table[i][j + 1]))
    out, i, j = [], 0, 0
    while i < len(a) and j < len(b):
        if a[i] == b[j]:
            out.append(a[i])
            i, j = i + 1, j + 1
        elif table[i + 1][j] >= table[i][j + 1]:
            i += 1
        else:
            j += 1
    return out


def correlate_members(dc: dict, ours: dict, aliases) -> tuple[list, list, list]:
    """Pair DC members with authored ones; return pairs, DC-only, ours-only."""
    class_key = name_key(dc["name"])
    remaining = list(ours["members"])
    pairs, dc_only = [], []
    for member in dc["members"]:
        key = name_key(member["name"])
        hit = next((m for m in remaining if key in m["keys"]
                    or key in aliases.get((class_key, name_key(m["name"])), ())), None)
        if hit is None:
            semantic = semantic_name_key(member["name"])
            matches = [m for m in remaining if semantic_name_key(m["name"]) == semantic]
            hit = matches[0] if len(matches) == 1 else None
        if hit is None:
            dc_only.append(member)
        else:
            remaining.remove(hit)
            pairs.append((member, hit))
    return pairs, dc_only, remaining


def library_type(text: str) -> bool:
    return text.replace("const ", "").startswith("std::")


def compare_class(dc: dict, ours: dict, records: dict, aliases, cache: dict) -> dict:
    findings = []
    if dc["size"] != ours["size"]:
        findings.append({"kind": "size", "dc": dc["size"], "ours": ours["size"]})
    pairs, dc_only, ours_only = correlate_members(dc, ours, aliases)
    pairs.sort(key=lambda pair: (pair[0]["offset"], pair[0]["bit"] or (0, 0)))
    delta, previous, same_offset = 0, None, 0
    for d, o in pairs:
        if d["bit"] is not None or o["bit"] is not None:
            # CodeView: storage-unit offset plus bit position; clang: absolute bits.
            dc_bit = None if d["bit"] is None else (d["offset"] * 8 + d["bit"][0], d["bit"][1])
            our_bit = None if o["bit"] is None else (o["bit_offset"], o["bit"][1])
            if dc_bit is None or our_bit is None or (our_bit[0] - dc_bit[0], our_bit[1]) != \
                    (delta * 8, dc_bit[1]):
                findings.append({"kind": "bitfield", "member": d["name"], "ours": o["name"],
                                 "dc": dc_bit, "authored": our_bit})
            previous = (d, o)
            continue
        here = o["offset"] - d["offset"]
        if here == 0:
            same_offset += 1
        if here != delta:
            # Attribute the change to what lies between this pair and the last.
            cause = "unpaired members or padding"
            between_dc = [m["name"] for m in dc_only
                          if (previous is None or m["offset"] > previous[0]["offset"])
                          and m["offset"] < d["offset"]]
            between_ours = [m["name"] for m in ours_only
                            if (previous is None or m["offset"] > previous[1]["offset"])
                            and m["offset"] < o["offset"]]
            if previous is not None and not between_dc and not between_ours:
                pd, po = previous
                grown = (po["size"] or 0) - (pd["size"] or 0)
                if grown == here - delta:
                    cause = ("library type size" if library_type(pd["type"]) or
                             library_type(po["type"]) else "member size")
            findings.append({"kind": "shift", "member": d["name"], "ours": o["name"],
                             "by": here - delta, "dc": d["offset"], "authored": o["offset"],
                             "cause": cause, "dc_between": between_dc,
                             "authored_between": between_ours})
            delta = here
        if d["size"] is not None and o["size"] > 0 and d["size"] != o["size"]:
            findings.append({"kind": "member-size", "member": d["name"], "ours": o["name"],
                             "dc": d["size"], "authored": o["size"],
                             "library": library_type(d["type"]) or library_type(o["type"]),
                             "dc_type": d["type"], "authored_type": o["type"]})
        previous = (d, o)
    # Name folding and the rename tables only correlate: the Dreamcast
    # spelling is the original one and wins over the project convention.
    spellings = [{"dc": d["name"], "ours": o["name"], "offset": d["offset"]}
                 for d, o in pairs if d["name"] != o["name"]]
    renames = []
    for d in list(dc_only):
        same = [o for o in ours_only if o["offset"] == d["offset"] and o["bit"] is None
                and d["bit"] is None and o["size"] == d["size"]]
        if len(same) == 1:
            renames.append({"dc": d["name"], "ours": same[0]["name"], "offset": d["offset"],
                            "dc_type": d["type"], "authored_type": same[0]["type"]})
    dc_bases = [name_key(b["name"]) for b in dc["bases"]]
    our_bases = [name_key(b["name"]) for b in ours["bases"]]
    if dc_bases != our_bases:
        findings.append({"kind": "bases", "dc": [b["name"] for b in dc["bases"]],
                         "authored": [b["name"] for b in ours["bases"]]})
    else:
        for d, o in zip(dc["bases"], ours["bases"]):
            if o["offset"] is not None and d["offset"] != o["offset"]:
                findings.append({"kind": "base-offset", "base": d["name"],
                                 "dc": d["offset"], "authored": o["offset"]})
    for role in ("dtor", "assign"):
        dc_user = dc["special"].get(role) == "user"
        our_user = ours["special"].get(role) == "user"
        if dc_user != our_user:
            findings.append({"kind": f"special-{role}",
                             "dc": "user" if dc_user else
                             ("implicit" if role in dc["special"]["implicit"] else "absent"),
                             "authored": "user" if our_user else "absent"})
    dc_ctors = sorted(dc["special"]["ctors"])
    our_ctors = sorted(ours["special"]["ctors"])
    if dc_ctors != our_ctors:
        findings.append({"kind": "special-ctors", "dc": dc_ctors, "authored": our_ctors,
                         "dc_implicit": "ctor" in dc["special"]["implicit"]})
    slot_findings, slot_rows = compare_slots(dc, ours, records, cache)
    findings.extend(slot_findings)
    return {"name": dc["name"], "dc_size": dc["size"], "size": ours["size"],
            "file": ours["file"], "line": ours["line"],
            "members": {"dc": len(dc["members"]), "authored": len(ours["members"]),
                        "paired": len(pairs), "same_offset": same_offset,
                        "dc_only": [m["name"] for m in dc_only],
                        "authored_only": [m["name"] for m in ours_only]},
            "rename_leads": renames, "spelling_differs": spellings, "slots": slot_rows,
            "findings": findings}


def summarize(classes: list[dict], dc: dict, authored: dict) -> dict:
    kinds = Counter(f["kind"] for c in classes for f in c["findings"])
    causes = Counter(f["cause"] for c in classes for f in c["findings"] if f["kind"] == "shift")
    slots = Counter(s["status"] for c in classes for s in c["slots"])
    library = sum(1 for c in classes for f in c["findings"]
                  if f["kind"] == "member-size" and f["library"])
    return {
        "dc_classes": len(dc), "correlated_classes": len(classes),
        "uncorrelated_dc_classes": len(dc) - len(classes),
        "identical_layout": sum(1 for c in classes if not c["findings"]
                                and not c["members"]["dc_only"] and not c["members"]["authored_only"]),
        "size_agree": sum(1 for c in classes if c["dc_size"] == c["size"]),
        "size_differ": kinds["size"],
        "dc_members_in_correlated": sum(c["members"]["dc"] for c in classes),
        "members_paired": sum(c["members"]["paired"] for c in classes),
        "members_at_same_offset": sum(c["members"]["same_offset"] for c in classes),
        "offset_shifts": dict(causes),
        "member_size_differ": {"library": library, "other": kinds["member-size"] - library},
        "bitfields_differ": kinds["bitfield"],
        "dc_members_unpaired": sum(len(c["members"]["dc_only"]) for c in classes),
        "authored_members_unpaired": sum(len(c["members"]["authored_only"]) for c in classes),
        "rename_leads": sum(len(c["rename_leads"]) for c in classes),
        "member_spelling_differs": sum(len(c.get("spelling_differs", ())) for c in classes),
        "base_lists_differ": kinds["bases"], "base_offsets_differ": kinds["base-offset"],
        "special_members_differ": {k.removeprefix("special-"): v for k, v in kinds.items()
                                   if k.startswith("special-")},
        "vtable_slots": dict(slots),
        "vtable_findings": {k: v for k, v in kinds.items() if k.startswith("vtable")},
    }


def run(args) -> int:
    from homm3.analysis.access_facts import load_cindex
    from homm3.analysis.dc_includes import game_commands
    from homm3.core import clang, common, inputs
    from homm3.core.nb11_types import Types
    root = common.HOMM3_DIR
    dc = dc_records(Types.from_symbols(inputs.dreamcast_symbols()))
    if args.class_:
        keys = {name_key(c) for c in args.class_}
        dc = {k: v for k, v in dc.items() if name_key(k) in keys}
    wanted = {name_key(name) for name in dc}
    commands = list(game_commands(root).values())
    if args.unit:
        units = {u.lower() for u in args.unit}
        commands = [row for row in commands if Path(row["file"]).stem.lower() in units]
    ci = load_cindex()
    authored, parsing = collect_authored(ci, commands, root, clang.mirror(), wanted)
    by_key = {name_key(name): record for name, record in authored.items()}
    aliases = member_aliases(root)
    cache: dict = {}
    classes = [compare_class(record, by_key[name_key(name)], authored, aliases, cache)
               for name, record in sorted(dc.items()) if name_key(name) in by_key]
    payload = {"schema": SCHEMA, "summary": summarize(classes, dc, authored),
               "parse_failures": parsing["failures"], "odr_variants": parsing["variants"],
               "classes": classes}
    if args.json:
        json.dump(payload, sys.stdout, indent=2, sort_keys=True)
        print()
        return 0
    render(payload, verbose=args.verbose)
    return 0


def render(payload: dict, verbose: bool = False, out=sys.stdout) -> None:
    summary = payload["summary"]
    print("Dreamcast class layouts against authored records", file=out)
    for key, value in summary.items():
        print(f"  {key:<28} {value}", file=out)
    for c in payload["classes"]:
        if not c["findings"] and not c["rename_leads"] and not c.get("spelling_differs") \
                and not verbose:
            continue
        print(f"\n{c['name']}  dc {c['dc_size']} / ours {c['size']}  ({c['file']}:{c['line']})",
              file=out)
        for f in c["findings"]:
            detail = {k: v for k, v in f.items() if k != "kind"}
            print(f"    {f['kind']:<15} {detail}", file=out)
        for r in c["rename_leads"]:
            print(f"    rename-lead     +{r['offset']:#x} dc {r['dc']} ({r['dc_type']}) / "
                  f"ours {r['ours']} ({r['authored_type']})", file=out)
        for r in c.get("spelling_differs", ()):
            print(f"    spelling        +{r['offset']:#x} dc {r['dc']} / ours {r['ours']}", file=out)
        if verbose and c["members"]["dc_only"]:
            print(f"    dc-only         {', '.join(c['members']['dc_only'])}", file=out)
        if verbose and c["members"]["authored_only"]:
            print(f"    authored-only   {', '.join(c['members']['authored_only'])}", file=out)


def add_parser(sub) -> None:
    parser = sub.add_parser("layout", help="class sizes, member offsets, bases and vtable slots")
    parser.add_argument("--class", dest="class_", action="append", metavar="NAME",
                        help="restrict to one Dreamcast class name; repeatable")
    parser.add_argument("--unit", action="append", metavar="UNIT",
                        help="parse only these game units; repeatable (default all)")
    parser.add_argument("--verbose", action="store_true",
                        help="also list agreeing classes and unpaired members")
    parser.add_argument("--json", action="store_true", help="machine-readable output")
