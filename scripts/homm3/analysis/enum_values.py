"""Group named integers by value and show where their actual uses meet.

The block census relates *all* members of an enum to a field that uses
one of them. Here a name has to reach the same declaration with the same
value in the same image. Never infer a use from a spelling or from a use
of a different member.
"""
from __future__ import annotations

from collections import defaultdict
import csv
import json
import sys
from typing import NamedTuple


class Member(NamedTuple):
    kind: str
    path: str
    line: int
    name: str
    column: int
    scope: str
    value: int

    @property
    def domain(self):
        scope = self.scope
        if self.kind != "enum":
            scope = (scope + "::" if scope else "") + f"<{self.kind}>"
        return f"{self.path}:{scope}"

    @property
    def label(self):
        # Local constants in disjoint scopes can share both spelling
        # and line. Keep each declaration's use sites in its own row.
        return f"{self.domain}:{self.line}:{self.column}::{self.name}"


def _place(path, line, column, role):
    return f"{role}@{path}:{line}:{column}"


class ValueMap:
    def __init__(self):
        self.units = defaultdict(set)          # Member -> (image, unit)
        self.named = defaultdict(lambda: defaultdict(set))
        self.literals = defaultdict(set)
        self.domains = defaultdict(set)        # (image, destination) -> domains
        self.contexts = defaultdict(set)       # Member -> (image, destination)

    def add(self, data, image):
        """Join uses *before* merging units. A header can change value by profile."""
        from homm3.analysis.enum_contexts import is_evidence, pair_key

        unit = (image, data.get("source", ""))
        declarations = {}
        for row in data.get("definitions", ()):
            member = Member(*row)
            self.units[member].add(unit)
            macro_value = member.value if member.kind == "define" else None
            declarations[member[:5], macro_value] = member
        for ref in data["refs"]:
            kind, path, number, name, file, line, col, role, key, _, _, column, macro_value = ref
            if kind == "local":
                kind = "const"
            member = declarations.get(((kind, path, number, name, column), macro_value))
            pair = pair_key(role, key)
            if member is None or not is_evidence(pair):
                continue
            self.named[member.value, image, pair][member].add(_place(file, line, col, role))
            self.domains[image, pair].add(member.domain)
            self.contexts[member].add((image, pair))
        for value, path, line, col, role, key, *_ in data["literals"]:
            pair = pair_key(role, key)
            if is_evidence(pair):
                self.literals[value, image, pair].add(_place(path, line, col, role))

    def inventory(self, entries):
        """Keep known lexical-only definitions visible, without assigning uses."""
        active = {m[:4] for m in self.units}
        first = {}
        for e in entries:
            if e.origin != "tree" or e.kind == "array-length":
                continue
            path, line = e.where.rsplit(":", 1)
            kind = "enum" if e.kind == "enumerator" else e.kind
            key = kind, path, int(line), e.name
            scope = e.scope
            if kind == "enum" and e.block.endswith("|"):
                name = first.setdefault((path, e.block), e.name)
                scope = (scope + "::" if scope else "") + f"<{name}>"
            if key not in active and e.value is not None:
                yield Member(*key, 0, scope, e.value)

    def groups(self, entries, display, transport_blocks):
        """One record per value. Site lists are deduplicated across includes."""
        groups = defaultdict(list)
        for member in self.units:
            groups[member.value].append(member)
        for member in self.inventory(entries):
            groups[member.value].append(member)

        collisions = defaultdict(list)
        for (value, image, pair), by_member in sorted(self.named.items()):
            named = len({m.domain for m in by_member}) > 1
            literals = self.literals.get((value, image, pair), ())
            if not (named or literals):
                continue
            collisions[value].append({
                "image": image, "context": display(pair), "key": pair,
                "transport": len(self.domains[image, pair]) > transport_blocks,
                "shared_named": named,
                "references": {m.label: sorted(sites) for m, sites in sorted(by_member.items())},
                "literals": sorted(literals),
            })
        result = []
        for value, members in groups.items():
            uses = collisions[value]
            result.append({
                "value": value,
                "domains": len({m.domain for m in members}),
                "shared_named_contexts": sum(r["shared_named"] for r in uses),
                "shared_literal_contexts": sum(bool(r["literals"]) for r in uses),
                "members": [{
                    "kind": m.kind, "domain": m.domain, "name": m.name,
                    "where": f"{m.path}:{m.line}" + (f":{m.column}" if m.column else ""),
                    "units": [f"{im}:{src}" for im, src in sorted(self.units.get(m, ()))],
                    "contexts": [f"{im}:{display(pair)}" for im, pair in
                                 sorted(self.contexts.get(m, ()))],
                } for m in sorted(members, key=lambda x: (x.domain, x.name, x.line, x.column))],
                "collisions": uses,
            })
        return sorted(result, key=lambda g: (-g["domains"], g["value"]))


def write_reports(groups, out):
    out.mkdir(parents=True, exist_ok=True)
    with (out / "constant_values.json").open("w", encoding="utf-8") as f:
        json.dump(groups, f, indent=1)
        f.write("\n")
    with (out / "constant_values.tsv").open("w", encoding="utf-8", newline="") as f:
        table = csv.writer(f, delimiter="\t", lineterminator="\n")
        table.writerow(["value", "domains", "kind", "domain", "name", "where", "units", "contexts"])
        for g in groups:
            for m in g["members"]:
                table.writerow([g["value"], g["domains"], m["kind"], m["domain"], m["name"],
                                m["where"], " ".join(m["units"]) or "inventory-only",
                                " | ".join(m["contexts"])])
    with (out / "enum_value_collisions.tsv").open("w", encoding="utf-8", newline="") as f:
        table = csv.writer(f, delimiter="\t", lineterminator="\n")
        table.writerow(["value", "image", "context", "key", "transport", "shared_named",
                        "shared_literal", "references", "literals"])
        for g in groups:
            for r in g["collisions"]:
                refs = " | ".join(f"{name} {' '.join(sites)}"
                                  for name, sites in r["references"].items())
                table.writerow([g["value"], r["image"], r["context"], r["key"],
                                int(r["transport"]), int(r["shared_named"]),
                                int(bool(r["literals"])), refs, " ".join(r["literals"])])


def show(groups, args):
    selected = [g for g in groups if (not args.value or g["value"] in args.value)
                and (not args.duplicates or g["domains"] > 1)]
    if args.json:
        print(json.dumps(selected, indent=1))
        return
    inventory = sum(not m["units"] for g in selected for m in g["members"])
    print(f"{len(selected)} values, {sum(len(g['members']) for g in selected)} declarations "
          f"({inventory} inventory-only), "
          f"{sum(g['shared_named_contexts'] for g in selected)} shared named contexts, "
          f"{sum(g['shared_literal_contexts'] for g in selected)} shared literal contexts")
    if args.summary:
        return
    for g in selected:
        print(f"{g['value']}  {g['domains']} domains  "
              f"{g['shared_named_contexts']} shared named  "
              f"{g['shared_literal_contexts']} shared literal")
        for m in g["members"]:
            images = sorted({u.partition(':')[0] for u in m["units"]})
            print(f"  {m['domain']}::{m['name']}  {m['where']}  "
                  f"{','.join(images) or 'inventory-only'}")
        if args.value:
            for r in g["collisions"]:
                note = " [transport]" if r["transport"] else ""
                print(f"  {r['image']}  {r['context']}{note}")
                for name, sites in r["references"].items():
                    print(f"    {name}  {sites[0]}  ({len(sites)} uses)")
                if sites := r["literals"]:
                    print(f"    literal  {sites[0]}  ({len(sites)} uses)")


def run(root, args):
    from homm3.analysis import constants, enum_census, enum_contexts

    values = ValueMap()
    facts = enum_contexts.load(root, values=values)
    if not facts or facts.stale or facts.missing:
        print(f"[enums] value map needs fresh facts ({len(facts.stale)} stale, "
              f"{len(facts.missing)} missing). Run homm3 enums --resolve --by-value",
              file=sys.stderr)
        return 2
    if facts.errors:
        print(f"[enums] partial value map, {facts.errors} Clang errors", file=sys.stderr)
    index = constants.build_index(root, use_cache=not args.no_cache, dreamcast=False)
    groups = values.groups(index.entries, facts.display, enum_census.TRANSPORT_BLOCKS)
    write_reports(groups, root / enum_census.REPORT_DIR)
    show(groups, args)
    return int(bool(facts.errors))
