"""Trace VC6 first definitions back to their classes and local users.

    homm3 verify icf-native stock.tsv --objects HEROES3.candidate.objs.rsp --save native.json
    homm3 verify icf-native stock.tsv --load native.json --ilt --save with-ilt.json
    homm3 verify icf-native stock.tsv --load native.json --explain 5222
    homm3 verify icf-native stock.tsv --load native.json --edits campaign.tsv --solve
    homm3 verify icf-native stock.tsv --load native.json --edits campaign.tsv --extra 4 --fuzz 25
    homm3 verify icf-native stock.tsv --load native.json --edits campaign.tsv --domains --solve --case-budget 1000

Capture reads existing COFFs, the source index and debug evidence. Only
capture and --ilt need the checkout. All later searches replay the saved
inputs, retaining the original symbol identities and live fold groups.
"""
from __future__ import annotations

import argparse
from bisect import bisect_left, bisect_right
from collections import Counter, defaultdict, deque
from concurrent.futures import ThreadPoolExecutor
from functools import cache
from itertools import combinations
import hashlib
import json
import os
from pathlib import Path
import random
import re

from homm3.verify import icf_array as model
from homm3.verify import icf_survivors as icf


def normalized(symbol):
    # VC6's anonymous namespace includes the compilation timestamp.
    return re.sub(r"\?%[^@]+@", "??@", symbol)


def chinese(root, ilt, destructors, od_ledger, vectors):
    from homm3.analysis import od_build, od_score
    ledger = od_score.load_ledger(od_ledger or root / "config/od_baseline.tsv")
    if not ledger:
        raise ValueError("no Chinese debug pairings in the selected ledger")
    image = od_build.od_image(root)
    twins = {}
    chains = {}
    inserts = {}
    held = set()
    if ilt:
        from homm3.analysis.od_ilt import Table
        table = Table(image.thunks, ledger)
        twins = table.matched_twins(od_score._od_bodies(root, image))
        if destructors:
            chains, held = table.destructors(image)
        if vectors:
            inserts, disputed = table.vector_insertions(image)
            held.update(disputed)
    by_name = defaultdict(set)
    callers = defaultdict(set)
    for row in ledger.values():
        if (row.unit, row.name) in held:
            continue
        name = row.name.removesuffix("@" + row.unit)
        key = row.unit, name
        if row.state == "paired" or key in twins or key in chains or key in inserts:
            symbol = normalized(name)
            address = inserts.get(key) or chains.get(key) or int(row.od_va, 16)
            by_name[symbol].add((row.unit + ".obj", address, key in twins and key not in inserts,
                                 key in chains, key in inserts))
            callers[address].add((row.unit + ".obj", symbol))
    uses = defaultdict(list)
    for va, body in image.functions.items():
        # Keep unpaired callers by VA. Never give an ambiguous VA a name.
        module, symbol = next(iter(callers[va])) if len(callers[va]) == 1 else ("", "")
        for kind, targets in (("call", body.calls), ("address", body.code_refs)):
            for dest, count in Counter(targets).items():
                uses[dest].append((va, module, symbol, kind, count))
    abi = {va: (f.saves, f.stack_args, f.ret) for va, f in image.functions.items()}
    return by_name, uses, abi


def attach_chinese(root, array, data, ilt, destructors, od_ledger, vectors):
    """Refresh just the Chinese facts without repeating COFF or header capture."""
    od, calls, abi = chinese(root, ilt, destructors, od_ledger, vectors)
    added = 0
    for s, row in zip(array, data["entries"]):
        for field in ("od_module", "od", "od_users", "od_abi", "ilt_twin", "ilt_chain", "ilt_vector"):
            row.pop(field, None)
        if not s.symbol:
            continue
        pairs = od[normalized(s.symbol)]
        local = [p for p in pairs if p[0] == s.module]
        # Snapshot TSVs omit the COFF storage class. Capture builds "sites"
        # only for external definitions, including those with no local users.
        if len(local) == 1 or (len(pairs) == 1 and "sites" in row):
            module, va, twin, chain, vector = next(iter(local or pairs))
            row.update(od_module=module, od=va, od_users=calls[va], od_abi=abi.get(va))
            if twin:
                row["ilt_twin"] = True
            if chain:
                row["ilt_chain"] = True
            if vector:
                row["ilt_vector"] = True
            added += twin or chain or vector
    if ilt:
        print(f"[native] {added} game slots corroborated by the Chinese jump table")


def definitions(root, array, target, symbols):
    from homm3.analysis.dc_extract import corpus_rows
    from homm3.core import undname
    from homm3.match import source_ownership as source
    entries, errors, _ = source.collect(root)
    if errors:
        raise ValueError("source index: " + ", ".join(errors[:3]))
    procedures, _ = corpus_rows(symbols)
    locations = {}
    native_names = defaultdict(set)
    for r in procedures:
        location = source.source_file(r["file"]), int(r["line"] or 0)
        locations[int(r["offset"], 16)] = location
        native_names[r["name"]].add(location)
    by_name = defaultdict(list)
    headers = defaultdict(set)
    header_methods = []
    for d in entries:
        if d.mangled:
            by_name[normalized(d.mangled)].append(d)
        if d.member and d.file.startswith("include/"):
            headers[source.family_name(d.name).rpartition("::")[0]].add(d.file)
            if d.dc_offset and d.origin_line and int(d.dc_offset, 16) in locations:
                file, _ = locations[int(d.dc_offset, 16)]
                header_methods.append(dict(name=d.name, file=d.file, line=d.line, offset=d.offset,
                                           dc_file=file, dc_line=d.origin_line,
                                           owner=d.name.rpartition("::")[0]))
    names = undname.qualified_names(s.symbol for s in array if s.symbol and s.selection == 2)
    result = {}
    for i, s in enumerate(array):
        if not s.symbol:
            continue
        hits = by_name.get(normalized(s.symbol), ())
        local = [d for d in hits if (d.va is not None and d.va == target.get(s.ident))
                 or Path(d.file).stem + ".obj" == s.module]
        if len(local) == 1:
            d = local[0]
        elif len(hits) == 1 and (hits[0].inline or hits[0].file.startswith("include/")):
            d = hits[0]
        else:
            if s.symbol in names:
                name = names[s.symbol]
                result[i] = dict(owner=source.family_name(name).rpartition("::")[0], decoded=name)
                if len(native_names[name]) == 1:
                    result[i]["dc_hint"] = next(iter(native_names[name]))
            continue
        # A trailing comment after DC_LOC can be a note such as "DC stub".
        # Use the actual CodeView file when an address is available.
        file, line = locations.get(int(d.dc_offset, 16), ("", 0)) if d.dc_offset else ("", 0)
        result[i] = dict(file=d.file, line=d.line, name=d.name,
                         owner=d.name.rpartition("::")[0] if d.member else "",
                         inline=d.inline, template=d.template, dc_file=file or d.origin_file,
                         dc_line=d.origin_line or line, mac=d.mac_offset)
    return result, {k: sorted(v) for k, v in headers.items()}, header_methods


def include_orders(root, modules):
    """First expansion in the current preprocessor, independently per TU.
    The DC line table records attribution, not include order.
    """
    from homm3.analysis import dc_includes
    commands = dc_includes.game_commands(root)

    @cache
    def include_name(file):
        # Follow the path clang opened. Resolving the mirror's symlinks
        # loses SDK headers such as xmemory and bitset on Linux.
        path = Path(os.path.abspath(file))
        if path.is_relative_to(root / "include"):
            return str(path.relative_to(root))
        if "msvc-include" in path.parts:
            return "vc6/" + path.name.lower()

    def visit(name):
        command = commands.get(Path(name).stem.lower())
        if not command:
            return []
        headers = {}
        for file in dc_includes.closure(command["arguments"]):
            if h := include_name(file):
                headers.setdefault(h, None)
        return list(headers)

    with ThreadPoolExecutor(max_workers=6) as pool:
        return dict(zip(modules, pool.map(visit, modules)))


def locate_classes(array, data, declarations):
    """Separate the class declaration from the method body. In particular,
    a class with only compiler-generated methods has no body to index.
    Find the actual enclosing definition in the emitting units. Keep
    template argument classes as weaker clues to instantiation order.
    """
    index = defaultdict(set)
    for d in declarations:
        if d.role == "definition" and not d.local:
            index[d.name].add((d.path, d.line))
    for s, row in zip(array, data["entries"]):
        if s.selection != 2:
            continue
        modules = {site["module"] for site in row.get("sites", ()) if "section" in site}
        modules.add(s.module)

        def visible(path):
            if path.startswith("include/"):
                return all(path in data["includes"][m] for m in modules)
            return modules == {Path(path).stem + ".obj"}

        def definition(name):
            candidates = [(p, line) for p, line in index.get(name, ()) if visible(p)]
            if len(candidates) == 1:
                return candidates[0]

        owner = row.get("owner", "")
        # Undecorating operator>> can retain the result and calling convention.
        if " __" in owner:
            owner = re.split(r" __(?:thiscall|cdecl|fastcall|stdcall) ", owner)[-1]
        if "?%" in (s.symbol or "") and ".cpp" in owner:
            scope = s.symbol.split("?%", 1)[1].split("@@", 1)[0].split("@")[1:]
            prefix = "::".join([*reversed(scope), "{anonymous}", ""])
            owner = re.sub(r"^.*?\.cpp\d+::", lambda _: prefix, owner)
        if loc := definition(owner):
            row["class_location"] = [owner, *loc]
        if owner.startswith("std::"):
            # Several nested containers can mention the same value type.
            args = re.findall(r"\b(?:class|struct) ([\w:]+)", row.get("decoded", ""))
            hints = [[name, *loc] for name in dict.fromkeys(args)
                     if (loc := definition(name))]
            if hints:
                row["argument_locations"] = hints


def local_facts(path, module, mapped, symbols):
    """Follow relocations through aliases, vtables and cleanup records.
    Report incoming uses even in units without a definition of their own.
    A path from a mapped section is positive evidence to keep a copy.
    Absence of such a path does not prove that the copy can be omitted.
    """
    from homm3.compare.canonicalize import CoffObject
    obj = CoffObject(path.read_bytes())
    parents = {s.index: s.assoc for s in module.sections if s.assoc}
    names = {s.index: s.symbol for s in module.sections if s.symbol}
    outgoing, incoming = defaultdict(set), defaultdict(set)
    references = Counter()
    for r in obj.relocations:
        x = obj.symbols[r.symbol_index]
        name = module.weak.get(x.name, x.name)
        source = parents.get(r.section, r.section)
        dest = x.section if x.section > 0 else module.defined.get(name)
        if dest:
            outgoing[source].add(parents.get(dest, dest))
        # SECREL references from a section's own debug records and
        # recursive calls cannot establish an independent user.
        if name in symbols and source != dest:
            incoming[name].add(source)
            references[name] += 1
    reached = {i: i for i in sorted(mapped)}
    queue = deque(reached)
    while queue:
        i = queue.popleft()
        for j in sorted(outgoing[i]):
            if j not in reached:
                reached[j] = reached[i]
                queue.append(j)

    copies = {s.symbol: dict(section=s.index) for s in module.sections
              if s.storage == icf.EXTERNAL and s.symbol in symbols}
    rows = {}
    for name in incoming.keys() | copies.keys():
        users = sorted(incoming[name])
        roots = sorted({reached[i] for i in users if i in reached
                        and reached[i] != module.defined.get(name)})
        rows[name] = dict(module=module.name, references=references[name], **copies.get(name, {}),
                          users=[[i, names.get(i, obj.sections[i - 1].name)] for i in users],
                          roots=[[i, names.get(i)] for i in roots])
    return rows


def object_sites(array, target, rsp):
    """Read the exact pass-1 input and incoming relocations, including
    uses in sections that will later be discarded."""
    modules = []
    paths = {}
    for line in rsp.read_text().splitlines():
        if not line.strip('"').lower().endswith(".obj"):
            continue
        path = Path(icf._unwine(line.strip('"')))
        module = icf.read_module(path.name, path.read_bytes())
        if module:
            if path.name in paths:
                raise ValueError(f"duplicate object {path.name}")
            paths[path.name] = path
            modules.append(module)
    prefix = icf.icf_array(modules)
    end = next((i for i, s in enumerate(array) if ".lib(" in s.module.lower()), len(array))

    def identity(s):
        return s.ident, s.symbol, s.key, s.selection, s.assoc

    if list(map(identity, prefix)) != list(map(identity, array[:end])):
        raise ValueError("the objects do not reproduce the snapshot's pass-1 input")

    sites = {s.symbol: i for i, s in enumerate(prefix) if s.storage == icf.EXTERNAL}
    mapped = defaultdict(set)
    for module, index in target:
        mapped[module].add(index)
    uses = defaultdict(list)
    for m in modules:
        for name, row in local_facts(paths[m.name], m, mapped[m.name], sites).items():
            uses[sites[name]].append(row)
    return prefix, paths, uses


def capture(root, array, target, rsp):
    from homm3.analysis import class_keys
    from homm3.analysis.dc_includes import module_files, classify
    from homm3.core import inputs
    prefix, paths, uses = object_sites(array, target, rsp)
    symbols = inputs.dreamcast_symbols()
    dc = module_files(symbols)
    headers = {m: [key for path in dc.get(Path(m).stem.lower(), ())
                   for kind, key in [classify(path, Path(m).stem.lower())] if kind in ("header", "library")]
               for m in paths}
    source, classes, methods = definitions(root, prefix, target, symbols)
    entries = []
    for i in range(len(prefix)):
        info = source.get(i, {})
        if i in uses:
            info["sites"] = uses[i]
        entries.append(info)
    data = dict(entries=entries, includes=include_orders(root, list(paths)),
                dc_headers=headers, classes=classes, header_methods=methods)
    locate_classes(prefix, data, class_keys.scan_tree(root))
    return data


def ordinary(s, row):
    return (s.selection == 1 and "file" in row and not row["inline"]
            and not row["template"] and not row["file"].startswith("include/"))


def unit_bounds(array, info):
    """Constrain original /Od units by monotone ordinary addresses.
    The baseline's unit is the owner in our /Od build. An original
    address between two modules can belong to either or any unit
    between them. Only an interior address pins a single module.
    """
    modules = list(dict.fromkeys(s.module for s in array[:len(info)]))
    indices = {m: i for i, m in enumerate(modules)}
    anchors = sorted((r["od"], indices[s.module]) for s, r in zip(array, info)
                     if ordinary(s, r) and r.get("od_module") == s.module)
    if not anchors or any(x > y or (a == b and x != y)
                          for (a, x), (b, y) in zip(anchors, anchors[1:])):
        raise ValueError("ordinary SoD addresses do not establish a consistent unit order")

    @cache
    def interval(va):
        j = bisect_left(anchors, (va, -1))
        k = bisect_right(anchors, (va, len(modules)))
        lo = anchors[k - 1][1] if k else 0
        hi = anchors[j][1] if j < len(anchors) else len(modules) - 1
        return modules[lo:hi + 1]

    def placed(va, claimed):
        units = interval(va)
        if len(units) == 1:
            return units[0]
        if claimed in units:
            return claimed

    # A template can follow the last ordinary function of a unit.
    # Use first copies shared by both reconstructed builds to bracket that tail. Never
    # extend these ranges recursively using their own predictions.
    support = defaultdict(list)
    for s, row in zip(array, info):
        if ("od" in row and row["od_module"] == s.module
                and s.module in interval(row["od"])):
            support[s.module].append(row["od"])
    spans = {m: (min(v), max(v)) for m, v in support.items()}

    def inferred(va, claimed):
        unit = placed(va, claimed)
        if unit:
            return unit
        candidates = [m for m in interval(va) if m in spans and spans[m][0] < va < spans[m][1]]
        if len(candidates) == 1:
            return candidates[0]

    total = outside = pinned = bracketed = leads = 0
    for s, row in zip(array, info):
        if "od" not in row:
            continue
        units = interval(row["od"])
        row["units"] = units
        row["placement"] = inferred(row["od"], row["od_module"])
        row["callers"] = [inferred(u[0], u[1]) for u in row["od_users"]]
        if not row["placement"]:
            users = set(row["callers"]) | {s["module"] for s in row.get("sites", ()) if s["users"]}
            candidates = users.intersection(units)
            if len(candidates) == 1:
                row["user_unit"] = candidates.pop()
                leads += 1
        # A caller inferred only from the same template span is not
        # independent evidence for a new first copy in this unit.
        row["local_users"] = {m for va, owner, *_ in row["od_users"] if (m := placed(va, owner))}
        if s.selection == 2:
            total += 1
            outside += row["od_module"] not in units
            pinned += len(units) == 1
            bracketed += len(units) > 1 and row["od_module"] not in units and bool(row["placement"])
    print(f"[native] {len(anchors):,} SoD anchors in {len(set(m for _, m in anchors))} units,"
          f" {total:,} paired inlines, {pinned} pinned by address, {outside} debug owners outside bounds")
    print(f"  {bracketed} provisional intervals between matching copies, {leads} further leads from users")


def order_report(array, target, info, show):
    """Compare only like units. A definition line in a header is not a
    position in the including .cpp. A fold loser has no RVA of its own.
    """
    counts = Counter(target.values())
    groups = defaultdict(list)
    for i, row in enumerate(info):
        s = array[i]
        if not ordinary(s, row):
            continue
        if row["dc_line"] and row["dc_file"]:
            groups["DC_LOC", s.module, row["file"], row["dc_file"]].append((i, row["dc_line"]))
        if row.get("od_module") == s.module:
            groups["SoD", s.module].append((i, row["od"]))
        if counts[target.get(s.ident)] == 1:
            groups["Complete", s.module].append((i, target[s.ident]))
    stats = defaultdict(Counter)
    affected = defaultdict(Counter)
    examples = defaultdict(list)
    for group, rows in groups.items():
        key = group[0]
        if key == "DC_LOC":
            rows.sort(key=lambda pair: info[pair[0]]["line"])
        for (i, a), (j, b) in combinations(rows, 2):
            x, y = info[i]["owner"], info[j]["owner"]
            kind = "same class" if x and x == y else "other class" if x and y else "free involved"
            status = "ordered" if a < b else "tied" if a == b else "reversed"
            stats[key, kind][status] += 1
            if a > b and kind == "same class":
                affected[key].update((i, j))
            if a > b and len(examples[key, kind]) < show:
                examples[key, kind].append((i, j, a, b))
    for (key, kind), n in sorted(stats.items()):
        print(f"  {key:9} {kind:13} {n['ordered']:,} ordered, {n['reversed']:,} reversed, {n['tied']} tied")
        for i, j, a, b in examples[key, kind]:
            where = f"{a} > {b}" if key == "DC_LOC" else f"{a:#x} > {b:#x}"
            print(f"    {array[i].module} {i} {info[i]['name']} before {j} {info[j]['name']} ({where})")
            if key == "SoD":
                for slot in (i, j):
                    if info[slot].get("od_abi"):
                        print(f"      {slot} {od_shape(info[slot])}")
        if kind == "same class" and show:
            for slot, n in affected[key].most_common(show):
                if n > 1:
                    print(f"    {slot} {info[slot]['name']} occurs in {n} reversed pairs")


def header_order(methods, info, show):
    """Include definitions VC6 completely expanded. Compare source
    offsets inside a header, independent of any object's section order."""
    groups = defaultdict(list)
    for r in methods:
        if r["dc_file"].endswith((".h", ".hpp", ".inl")):
            groups[r["file"], r["dc_file"], r["owner"]].append(r)
    counts = Counter()
    emitted = Counter()
    retained = {(r["file"], r["line"]) for r in info if "file" in r}
    examples = []
    for rows in groups.values():
        for a, b in combinations(sorted(rows, key=lambda x: x["offset"]), 2):
            if a["offset"] == b["offset"]:
                continue
            x, y = a["dc_line"], b["dc_line"]
            status = "ordered" if x < y else "tied" if x == y else "reversed"
            counts[status] += 1
            if (a["file"], a["line"]) in retained and (b["file"], b["line"]) in retained:
                emitted[status] += 1
            if x > y and len(examples) < show:
                examples.append((a, b))
    print(f"  DC header same class    {counts['ordered']:,} ordered, {counts['reversed']:,} reversed, "
          f"{counts['tied']} tied ({sum(map(len, groups.values()))} methods)")
    print(f"    both indexed in array: {emitted['ordered']:,} ordered, {emitted['reversed']:,} reversed, "
          f"{emitted['tied']} tied")
    for a, b in examples:
        print(f"    {a['file']} {a['name']} before {b['name']} "
              f"({a['dc_file']} {a['dc_line']} > {b['dc_line']})")


def od_shape(row):
    saves, args, pop = row["od_abi"]
    return (f"SoD ECX spill {'observed' if saves else 'unseen'}, "
            f"stack argument extent {args} words, return pop {pop}")


def body_header(row):
    """Known definition headers of the VC6 templates in the search.
    A specialization can be activated by a later class header."""
    if "file" in row:
        return row["file"]
    if "class_location" in row:
        return row["class_location"][1]
    owner = row.get("owner", "")
    if owner.startswith("std::"):
        cls = owner.split("::")[1]
        if cls in ("vector", "deque", "list", "map", "set", "bitset"):
            return "vc6/" + cls
        if cls in ("basic_string", "_Tree"):
            return "vc6/xstring" if cls == "basic_string" else "vc6/xtree"
    return {"std::_Construct": "vc6/xmemory", "std::copy": "vc6/xutility"}.get(row.get("decoded"))


def include_rank(row, includes):
    """The later of the template header and the visible argument classes.
    A forward declaration can suffice, so use the rank only to break ties."""
    paths = [body_header(row)] + [h for _, h, _ in row.get("argument_locations", ())]
    return max((includes.index(h) for h in paths if h in includes), default=None)


def shared_headers(data, row, modules):
    """Rank only class or definition headers visible to all these units."""
    orders = [data["includes"][m] for m in modules]
    if not orders:
        return []
    dc = row.get("dc_file") or row.get("dc_hint", [""])[0]
    body = body_header(row)
    family = data["classes"].get(row.get("owner"), ())
    evidence = []
    for h in set(orders[0]).intersection(*orders[1:]):
        authored = body == h
        native = Path(h).name.lower() == dc
        if not (authored or native or h in family):
            continue
        ranks = [o.index(h) + 1 for o in orders]
        hits = sum(Path(h).name.lower() in data["dc_headers"][m] for m in modules)
        evidence.append((not native, not authored, -hits, max(ranks), h))
    return sorted(evidence)


def class_context(info, row):
    owner = row.get("owner")
    if not owner or owner == "std" or owner.startswith("std::"):
        return
    methods = [r for r in info if r.get("owner") == owner and "file" in r]
    for path, n in Counter(r["file"] for r in methods).most_common():
        print(f"  {n} indexed {owner} methods in {path}")
    file, line = row.get("dc_hint", (row.get("dc_file"), row.get("dc_line")))
    if file and line:
        near = [(r["dc_line"], r["name"]) for r in methods
                if r.get("dc_file") == file and r.get("dc_line")]
        previous = max((x for x in near if x[0] < line), default=None)
        following = min((x for x in near if x[0] > line), default=None)
        for side, entry in (("preceding", previous), ("following", following)):
            if entry:
                print(f"  {side} DC method {file}:{entry[0]} {entry[1]}")


def explain(array, data, info, i):
    if not 0 <= i < len(info):
        raise ValueError(f"{i}: expected a game slot")
    s, row = array[i], info[i]
    print(f"[native] {i} {s.module} section {s.index} {s.symbol}")
    if "name" in row:
        print(f"  {row['name']} at {row['file']}:{row['line']}")
        if row["dc_line"]:
            print(f"  DC_LOC {row['dc_file']}:{row['dc_line']}")
    elif "decoded" in row:
        print(f"  decoded {row['decoded']}")
        if "dc_hint" in row:
            file, line = row["dc_hint"]
            print(f"  DC name match {file}:{line}")
    if "class_location" in row:
        name, file, line = row["class_location"]
        print(f"  class {name} defined in {file}:{line}")
    for name, file, line in row.get("argument_locations", ()):
        print(f"  template argument {name} defined in {file}:{line}")
    class_context(info, row)
    if row.get("od"):
        print(f"  SoD {row['od']:#x}, reconstructed /Od owner {row['od_module']}")
        if row.get("ilt_twin"):
            print("  Only this byte twin also matches the Chinese jump table")
        if row.get("ilt_chain"):
            print("  The deleting destructor and its callee agree on this class")
        if row.get("ilt_vector"):
            print("  The vector insertion overloads agree on the specialization")
        print("  SoD address bounds", *row["units"])
        if row["od_module"] not in row["units"]:
            print("  debug owner excluded, proposed unit", row["placement"] or "unknown")
            if "user_unit" in row:
                print("  only unit with a known user in bounds", row["user_unit"])
        if row.get("od_abi"):
            print(f"  {od_shape(row)}")
        for (va, _, caller, kind, n), module in zip(row["od_users"], row["callers"]):
            print(f"    {kind} x{n} at caller {va:#x} {module or '?'} {caller}".rstrip())
    sites = row.get("sites", [])
    modules = [site["module"] for site in sites]
    headers = shared_headers(data, row, modules)
    for _, _, hits, rank, path in headers:
        print(f"  common {path}, DC attribution in {-hits}/{len(modules)}, latest include #{rank}")
        callers = set(row.get("callers", ())) - {None}
        if callers:
            missing = sorted(m for m in callers if path not in data["includes"][m])
            print(f"    visible in {len(callers) - len(missing)}/{len(callers)} inferred SoD caller units")
            if missing:
                print("    outside current includes", *missing)
    for unit in row.get("units", ()):
        if unit not in modules:
            for *_, path in shared_headers(data, row, modules + [unit]):
                order = data["includes"][unit]
                print(f"  visible in {unit} at #{order.index(path) + 1} {path}")
    for site in sites:
        name = site["module"]
        order = data["includes"][name]
        pos = f"include #{order.index(headers[0][-1]) + 1} {headers[0][-1]}" if headers else ""
        for _, h, _ in row.get("argument_locations", ()):
            if h in order:
                pos += f" argument #{order.index(h) + 1} {h}"
        copy = f"section {site['section']}" if "section" in site else "reference only"
        print(f"  {name} {copy} {pos}".rstrip())
        for section, symbol in site["users"]:
            print(f"    use {section} {symbol}")
        for section, symbol in site["roots"]:
            print(f"    mapped ancestor {section} {symbol}")


def native_gaps(array, labels, possible, data, info, *, paired, extra, tails, later=False,
                domains=False):
    """Offer earlier first copies and optional delays within one run. Keep the mapped core,
    the only eligible copy of a fold and even ambiguous winners in place.
    An /Od interval is a hypothesis about *emission* in another build.
    """
    by_unit = defaultdict(list)
    for i, row in enumerate(info):
        if row.get("placement") == array[i].module or (tails and row.get("user_unit") == array[i].module):
            by_unit[array[i].module].append((row["od"], i))
    reasons = Counter()
    choices = {}
    for i, row in enumerate(info):
        s = array[i]
        if not i or s.selection != 2 or i in possible.get(labels.get(i), ()):
            continue
        m = row.get("placement") or (row.get("user_unit") if tails else None)
        if not m or not by_unit[m]:
            reasons["unplaced"] += 1
            continue
        va = row["od"]
        lower = max(((addr, j) for addr, j in by_unit[m] if addr < va), default=None)
        upper = min(((addr, j) for addr, j in by_unit[m] if addr > va), default=None)
        if tails and lower and not upper and row.get("user_unit") == m:
            # A final inline can have its next ordinary address in the
            # following unit. Require that boundary to follow immediately.
            j = lower[1] + 1
            while j < len(info) and array[j].selection == icf.SELECT_ASSOCIATIVE:
                j += 1
            if (j < len(info) and array[j].module != m and ordinary(array[j], info[j])
                    and info[j].get("od", 0) > va):
                upper = info[j]["od"], j
        if not lower or not upper or lower[1] >= upper[1]:
            reasons["no ordered interval"] += 1
            continue
        lo, hi = lower[1], upper[1]
        if hi >= i:
            # A different order in the queue of inline emissions can
            # delay a family. Do not move it beyond a new ordinary caller.
            if (not later or m != s.module or (i >= lo and not domains)
                    or any(array[j].module != m or array[j].selection not in (2, icf.SELECT_ASSOCIATIVE)
                           for j in range(i + 1, hi))):
                reasons["outside allowed range"] += 1
                continue
        gaps = [j for j in range(lo + 1, hi + 1) if array[j].selection != icf.SELECT_ASSOCIATIVE]
        if domains and i in gaps:
            # The current position already satisfies the bracket, but other
            # unanchored families in it could have been emitted either side.
            gaps.remove(i)
            if len(gaps) == 1:
                continue
        if len(gaps) > extra + 1 or any(array[j].selection != 2 for j in gaps[:-1]):
            reasons["wide or crosses ordinary body"] += 1
            continue
        direct = any(site["module"] == m and site["users"] for site in row.get("sites", ()))
        if not paired and not (m in row["local_users"] or direct):
            reasons["no local user"] += 1
            continue
        file = body_header(row)
        if s.module != m and file and file not in data["includes"][m]:
            reasons["definition outside unit"] += 1
            continue
        headers = shared_headers(data, row, [m, s.module])
        if s.module != m and not file and not headers:
            reasons["no shared class header"] += 1
            continue
        # Compare header expansion ranks only for otherwise unresolved gaps.
        # Neither the include sequence nor a DC line number is an RVA.
        includes = data["includes"][m]
        if headers and len(gaps) > 1:
            rank = include_rank(row, includes)
            if rank is None:
                rank = includes.index(headers[0][-1])

            def inversions(dst):
                lines = includes_before = 0
                for j in range(lo + 1, hi):
                    other = info[j]
                    other_rank = include_rank(other, includes)
                    if other_rank is not None and other_rank != rank:
                        includes_before += (j < dst) != (other_rank < rank)
                    if (row.get("dc_line") and other.get("dc_line")
                            and row["dc_file"] == other["dc_file"] and row["owner"] == other["owner"]
                            and row["dc_line"] != other["dc_line"]):
                        lines += (j < dst) != (other["dc_line"] < row["dc_line"])
                return lines, includes_before

            gaps.sort(key=inversions)
        if domains:
            gaps = [j for j in gaps if j < i or any(array[k].selection == 2 for k in range(i + 1, j))]
            if not gaps:
                continue
        choices[i] = gaps
    if later and not domains:
        # A two-parent reversal can be expressed in either direction.
        # Keep the earlier move if no third family can enter either gap.
        arrivals = Counter(j for gaps in choices.values() for j in gaps)
        for i, gaps in list(choices.items()):
            if (gaps == [i + 2] and choices.get(i + 1) == [i]
                    and arrivals[i] == arrivals[i + 2] == 1 and not arrivals[i + 1]):
                del choices[i]
                reasons["same adjacent swap"] += 1
    return choices, reasons


def batches(choices, count, width, seed):
    """Each batch admits the saved and one alternative position per
    selected family. The first uses the preferred header ranks."""
    rng = random.Random(seed)
    slots = list(choices)
    seen = set()
    for _ in range(count * 4):
        chosen = slots if len(slots) <= width else rng.sample(slots, width)
        moves = tuple(sorted((i, rng.choice(choices[i]) if seen else choices[i][0]) for i in chosen))
        if moves not in seen:
            yield moves
            seen.add(moves)
            if len(seen) == count:
                break
        if len(slots) <= width and all(len(v) == 1 for v in choices.values()):
            break


def search(array, target, info, data, args):
    labels = {i: target[s.ident] for i, s in enumerate(array) if s.ident in target}
    layers, possible = model.longest(labels)
    counts = Counter(labels.values())
    if len(layers) != len(counts):
        raise ValueError(f"{len(layers)}/{len(counts)} ordered addresses, supply feasible inline --edits")
    folded = {va for va, n in counts.items() if n > 1}
    choices, skipped = native_gaps(array, labels, possible, data, info,
                                   paired=args.paired, extra=args.extra, tails=args.tails,
                                   later=args.later)
    delayed = sum(gaps[0] > i for i, gaps in choices.items())
    print(f"[native] {len(layers):,} ordered addresses, {len(choices) - delayed} earlier candidates,"
          f" {delayed} later in the same inline run")
    print("  excluded", ", ".join(f"{key} {n}" for key, n in sorted(skipped.items())))
    if args.proposals:
        for i, gaps in choices.items():
            r = info[i]
            print(f"  {i} {array[i].module} -> {r['placement'] or r['user_unit']} before {','.join(map(str, gaps))}"
                  f"  {r['od']:#x} {r.get('name') or r.get('decoded') or array[i].symbol}")
    if not (args.solve or args.fuzz):
        return
    if args.solve and any(len(g) > 1 for g in choices.values()):
        raise ValueError("use --fuzz for intervals with multiple possible gaps")
    tested = replays = full = runs = 0
    excluded = defaultdict(Counter)
    for moves in batches(choices, args.fuzz or 1, len(choices) if args.solve else args.width, args.seed):
        # Multiple bodies entering one gap keep their relative SoD order.
        before = [f"{i}:{dst}" for i, dst in sorted(moves, key=lambda x: (x[1], info[x[0]]["od"]))]
        result = model.solve(array, labels, layers, folded, 0, (), 0, args.save_solution, before,
                             quiet=True, case_budget=args.case_budget)
        if result is None:
            return
        runs += 1
        trials, partial, entire, failures = result
        tested += trials
        replays += partial
        full += entire
        for slot, n in failures.items():
            excluded[slot].update(n)
    deferred = sum(counts.pop("deferred", 0) for counts in excluded.values())
    if deferred:
        print(f"[native] partial search, {deferred:,} of {tested:,} subsets still open")
    print(f"[native] no solution in {runs} {'batch' if runs == 1 else 'batches'}, {tested - deferred:,} subset trials"
          f"{' including overlap' if runs > 1 else ''}, {replays:,} partial and {full:,} full array replays")
    for slot, conflicts in sorted(excluded.items()):
        if conflicts:
            va, n = conflicts.most_common(1)[0]
            key = "complete order" if va is None else f"{va:#x}"
            print(f"  pivot {slot} {array[slot].key}, {sum(conflicts.values()):,} trials,"
                  f" top rejection {key} ({n:,})")


def run(args):
    if args.objects or args.ilt:
        from homm3.core.common import HOMM3_DIR
    array, target = model.read_array(args.array)
    digest = hashlib.sha256(args.array.read_bytes()).hexdigest()
    if args.load:
        data = json.loads(args.load.read_text())
        if data.get("snapshot") != digest:
            raise ValueError("the evidence was captured against a different ICF array")
    else:
        data = capture(HOMM3_DIR, array, target, args.objects)
        data["snapshot"] = digest
    if args.objects or args.ilt:
        attach_chinese(HOMM3_DIR, array, data, args.ilt, args.destructors, args.od_ledger, args.vectors)
        if args.save:
            args.save.write_text(json.dumps(data))
    info = data["entries"]
    if args.edits:
        # Even exploratory overrides may only move inline sections.
        entries = {s.ident: r for s, r in zip(array, info)}
        allowed = {s.ident for s in array[1:len(info)] if s.selection == 2}
        edits = args.edits.read_text().splitlines()
        for line in edits:
            if line.strip() and not line.startswith("#"):
                op, module, section, _ = line.split("\t")
                if op != "move" or (module, int(section)) not in allowed:
                    raise ValueError(f"{line}: only inline game sections may move")
        edited = icf.apply_edits(array, edits)
        if edited[0] != array[0]:
            raise ValueError("edits must preserve slot zero")
        array = edited
        info = [entries[s.ident] for s in edited[:len(info)]]
    # Check the exception records even when only reporting the evidence.
    parent = None
    for i, s in enumerate(array[:len(info)]):
        if s.selection != icf.SELECT_ASSOCIATIVE:
            parent = s.ident
        elif (s.module, s.assoc) != parent:
            raise ValueError(f"{i}: separated exception code")
    counts = Counter(target.values())
    first = []
    for i, row in enumerate(info):
        if array[i].selection != 2 or counts[target.get(array[i].ident)] < 2:
            continue
        emitted = [s for s in row.get("sites", ()) if "section" in s]
        if len(emitted) > 1:
            first.append(emitted[0])
    print(f"[native] {len(info):,} game entries, {len(first)} folded symbols emitted in multiple units,"
          f" {sum(bool(s['roots']) for s in first)} first copies with another mapped ancestor")
    unit_bounds(array, info)
    if args.explain:
        for i in args.explain:
            explain(array, data, info, i)
    if args.domains:
        from homm3.verify import icf_domains
        icf_domains.run(array, target, info, data, args)
    elif args.proposals or args.solve or args.fuzz:
        search(array, target, info, data, args)
    elif not args.explain:
        order_report(array, target, info, args.examples)
        if "header_methods" in data:
            header_order(data["header_methods"], info, args.examples)


def main(argv=None):
    ap = argparse.ArgumentParser(prog="homm3 verify icf-native", description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("array", type=Path)
    evidence = ap.add_mutually_exclusive_group(required=True)
    evidence.add_argument("--objects", type=Path, help="stock .objs.rsp with existing objects")
    evidence.add_argument("--load", type=Path, help="reuse saved native evidence")
    ap.add_argument("--save", type=Path, help="cache evidence for this exact input")
    ap.add_argument("--ilt", action="store_true",
                    help="refresh SoD facts including uniquely corroborated byte twins")
    ap.add_argument("--destructors", action="store_true",
                    help="include --ilt and class identities from deleting destructor calls")
    ap.add_argument("--vectors", action="store_true",
                    help="include --ilt and identify vector specializations from their call chains")
    ap.add_argument("--od-ledger", type=Path,
                    help="use the debug pairing ledger corresponding to this snapshot")
    ap.add_argument("--examples", type=int, default=2, help="reversed pairs per category")
    ap.add_argument("--explain", nargs="+", type=int, help="show users and header evidence by slot")
    ap.add_argument("--edits", type=Path, help="apply inline moves before numbering slots")
    ap.add_argument("--proposals", action="store_true", help="show inferred earlier copies")
    mode = ap.add_mutually_exclusive_group()
    mode.add_argument("--solve", action="store_true", help="search placement assignments")
    mode.add_argument("--fuzz", type=int, metavar="N", help="try up to N batches of placements")
    ap.add_argument("--case-budget", type=int, metavar="N",
                    help="leave cases needing more than N side replays or rank branches open")
    ap.add_argument("--domains", action="store_true",
                    help="propagate address bounds across all inline positions, including potential winners")
    ap.add_argument("--rank-bounds", type=int, metavar="SPAN",
                    help="with --domains --solve, bound winners over local permutations of up to SPAN"
                         " projected slots, leaving unproved branches open")
    ap.add_argument("--joint-keys", type=int, metavar="N",
                    help="with --rank-bounds, check the nearest N distinct fold keys on the projected"
                         " side, requiring simultaneous winners within each key")
    ap.add_argument("--all-copies", action="store_true",
                    help="also consider recorded copies beyond the Chinese unit bounds")
    ap.add_argument("--reference-bounds", choices=("counts", "templates"),
                    help="keep counts of local references to each mapped fold. 'templates' also"
                         " keeps the callee if all local uses come from identified STL instances")
    ap.add_argument("--typed-references", action="append", default=[], metavar="MODULE:VA",
                    help="with --reference-bounds, keep the callee types of all reviewed local"
                         " references to this folded address in this object (repeatable)")
    ap.add_argument("--save-domains", type=Path, help="write the supported positions and their evidence")
    ap.add_argument("--max-changes", type=int, help="consider up to N changed source decisions together")
    ap.add_argument("--width", type=int, default=18, help="maximum families per fuzz batch")
    ap.add_argument("--seed", type=int, default=0, help="repeatable fuzz seed")
    ap.add_argument("--extra", type=int, help="max intervening inline parents (all with --domains, otherwise zero)")
    ap.add_argument("--relax-order", action="store_true", help="allow crossing agreeing SoD and COFF anchors")
    ap.add_argument("--independent", action="store_true", help="relax the inferred class and caller groups")
    ap.add_argument("--paired", action="store_true", help="also try placements without a local user")
    ap.add_argument("--tails", action="store_true", help="also use the only unit with a user in bounds")
    ap.add_argument("--later", action="store_true",
                    help="allow SoD-supported later positions within the same inline run")
    ap.add_argument("--save-solution", type=Path, help="write the first feasible array")
    args = ap.parse_args(argv)
    if args.extra is None:
        args.extra = float("inf") if args.domains else 0
    if args.domains and args.fuzz:
        ap.error("--domains considers the whole array together, use --solve")
    if args.reference_bounds and not args.domains:
        ap.error("--reference-bounds needs --domains")
    if args.typed_references and not args.reference_bounds:
        ap.error("--typed-references needs --reference-bounds")
    if args.joint_keys is not None and (args.rank_bounds is None or args.joint_keys < 1):
        ap.error("--joint-keys needs --rank-bounds and a positive key count")
    if args.rank_bounds is not None:
        if not (args.domains and args.solve and args.rank_bounds > 0):
            ap.error("--rank-bounds needs --domains --solve and a positive span")
        if args.save_solution:
            ap.error("--rank-bounds only excludes layouts, omit --save-solution")
    if args.max_changes is not None and (not args.domains or not args.solve or args.max_changes < 0):
        ap.error("--max-changes needs --domains --solve and a nonnegative limit")
    if (args.all_copies or args.save_domains or args.relax_order or args.independent) and not args.domains:
        ap.error("--all-copies, --independent, --relax-order and --save-domains need --domains")
    if args.destructors or args.od_ledger or args.vectors:
        args.ilt = True
    if args.save and args.load and not args.ilt:
        ap.error("--save needs --objects or --ilt")
    if min(args.examples, args.extra) < 0 or args.width < 1 or (args.fuzz is not None and args.fuzz < 1):
        ap.error("expected nonnegative examples and extra, positive width and batch count")
    if args.save_solution and not (args.solve or args.fuzz):
        ap.error("--save-solution needs --solve or --fuzz")
    if args.case_budget is not None and (args.case_budget < 0 or not args.solve):
        ap.error("--case-budget needs --solve and a nonnegative limit")
    try:
        run(args)
    except (OSError, ValueError, RuntimeError, StopIteration) as exc:
        ap.error(str(exc) or "missing section")
    return 0
