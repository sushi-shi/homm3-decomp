"""Checked semantic domains over the game compiler's declaration graph.

A type or field in the review table starts a domain. A plain integer copy
inherits it only when every observed writer agrees. A cast, address escape
or unknown writer stops that inference. Crossings remain visible even if
the target needs a particular representation for the file format or ABI.
"""
from __future__ import annotations

import argparse
from collections import Counter, defaultdict
import csv
import json
from pathlib import Path
import re
import sys
from typing import NamedTuple

from homm3.analysis.type_flow_scan import COPY, Decl, Edge, extract, fits


class Contract(NamedTuple):
    domain: str
    declaration: str
    storage: str
    value: str
    extent: str
    indices: str
    reason: str


class Boundary(NamedTuple):
    domain: str
    rule: str
    path: str
    source: str
    target: str
    conversion: str
    context: str


class Review(NamedTuple):
    count: int
    reason: str


def rows(path, fields, *, allow_empty=False):
    with path.open(encoding="utf-8", newline="") as stream:
        table = csv.reader(stream, delimiter="\t")
        if next(table, None) != list(fields):
            raise ValueError(f"{path}: expected columns {', '.join(fields)}")
        for line, row in enumerate(table, 2):
            if len(row) != len(fields) or (not allow_empty and not all(item.strip() for item in row)):
                raise ValueError(f"{path}:{line}: expected {len(fields)} valid fields")
            yield row


def contracts(path):
    result = {}
    for row in rows(path, Contract._fields):
        contract = Contract(*row)
        if contract.declaration in result:
            raise ValueError(f"{path}: duplicate declaration {contract.declaration}")
        if contract.declaration.startswith("enum "):
            if not contract.storage.isdecimal() or contract.extent != "-" or contract.value != "-":
                raise ValueError(f"{path}: expected an enum width for {contract.declaration}")
        if contract.value != "-" and not re.fullmatch(r"-?\d+", contract.value):
            raise ValueError(f"{path}: expected a decimal constant value for {contract.declaration}")
        if "[" in contract.storage and contract.extent == "-":
            raise ValueError(f"{path}: missing array bound for {contract.declaration}")
        if contract.extent != "-" and not any(c in contract.storage for c in "[<"):
            raise ValueError(f"{path}: unexpected array or template bound for {contract.declaration}")
        if contract.indices != "-":
            dimensions = contract.storage.count("[") or int(contract.storage.endswith("*"))
            if len(contract.indices.split(",")) != dimensions:
                raise ValueError(f"{path}: wrong number of index domains for {contract.declaration}")
        result[contract.declaration] = contract
    if not result:
        raise ValueError(f"{path}: empty type inventory")
    domains = {c.domain for c in result.values()}
    for contract in result.values():
        for index in contract.indices.split(","):
            if index != "-" and set(index.split("|")) - domains:
                raise ValueError(f"{path}: unknown index domain {index} for {contract.declaration}")
    return result


def reviews(path):
    result = {}
    for row in rows(path, Boundary._fields + Review._fields):
        key = Boundary(*row[:-2])
        if key in result or not row[-2].isdecimal() or int(row[-2]) < 1:
            raise ValueError(f"{path}: duplicate boundary or invalid count for {key}")
        result[key] = Review(int(row[-2]), row[-1])
    return result


def compatible(left, right):
    """Only the leading extent may be omitted on an extern declaration."""
    if left == right:
        return True
    if "[]" in right:
        left, right = right, left
    return "[]" in left and re.sub(r"\[\d+\]", "[]", right, count=1) == left


def spelling(casts):
    return " -> ".join(layer.spelling for layer in casts)


def route(*domains):
    """Keep the ordered domain changes, including a detour through an enum."""
    steps = []
    for domain in domains:
        if domain and (not steps or steps[-1] != domain):
            steps.append(domain)
    return "/".join(steps)


def conversion_risks(start, layers):
    """Check each conversion, even if a later promotion widens again."""
    narrow = sign = False
    previous = start
    for layer in layers:
        if not layer.scalar:
            continue
        after = layer.enum_base or layer.scalar
        if start.value is not None:
            narrow |= not fits(start.value, after, layer.bits)
        else:
            narrow |= start.bits > layer.bits or (layer.scalar == "bool" and start.scalar != "bool")
            # Widening a byte to int can hide a later change of sign
            # when converting back to a byte. Check its original range too.
            for source in (previous, start):
                before = source.enum_base or source.scalar
                if {before, after} == {"signed", "unsigned"}:
                    sign |= source.bits == layer.bits or (before == "signed" and source.bits < layer.bits)
        previous = layer
    return narrow, sign


class Graph:
    def __init__(self):
        self.decls: dict[str, Decl] = {}
        self.edges: set[Edge] = set()
        self.uses: set[tuple] = set()
        self.blocked: set[str] = set()
        self.sources: set[str] = set()
        self.errors: set[str] = set()
        self.variants = defaultdict(set)
        self.array_bounds = defaultdict(set)
        self.scope_types = defaultdict(set)
        self.anchors = {}
        self.indices = {}
        self.local_number = {}
        self.enum_domains = {}
        self.copies = set()

    def add(self, source, facts):
        self.sources.add(source)
        self.errors.update(f"{source}: {error}" for error in facts["errors"])
        self.edges.update(facts["edges"])
        self.uses.update(facts["uses"])
        self.blocked.update(facts["blocked"])
        for scope, signature in facts.get("scope_types", ()):
            self.scope_types[scope].add(signature)
        for key, path, line, names, storage in facts.get("array_bounds", ()):
            self.array_bounds[key].add((path, line, names, storage))
        for key, node in facts["decls"].items():
            old = self.decls.get(key)
            if old is not None and (not compatible(old.canonical, node.canonical)
                                    or old.bits != node.bits
                                    or (old.value is not None and node.value is not None
                                        and old.value != node.value)):
                self.variants[key].update((old, node))
            if old is None or node.order() < old.order():
                self.decls[key] = node

    def roots(self, inventory, partial=False):
        """Resolve written names once. Keep overloads and shadowed locals apart."""
        matches = defaultdict(set)
        domains, errors = {}, []
        self.anchors.clear()
        self.indices.clear()
        self.enum_domains = {name[5:]: item.domain for name, item in inventory.items()
                             if name.startswith("enum ")}
        locals_by_name = defaultdict(list)
        for key, node in self.decls.items():
            if node.kind == "local":
                locals_by_name[node.path, node.name].append((node.line, node.column, key))
        # A local name may occur several times even in one function. Use
        # declaration order within the name, so line-only edits stay stable.
        self.local_number = {k: i for group in locals_by_name.values() if len(group) > 1
                             for i, (_, _, k) in enumerate(sorted(group), 1)}
        for key, node in self.decls.items():
            for name in node.names():
                if name in inventory:
                    matches[name].add(key)
            if (alias := self.selector(key)) in inventory:
                matches[alias].add(key)
            if node.enum_name in self.enum_domains:
                selector = f"enum {node.enum_name}"
                domains[key] = inventory[selector].domain
                self.anchors[key] = inventory[selector]
        explicit = {}
        for name, contract in inventory.items():
            keys = matches[name]
            if not keys:
                if not partial:
                    errors.append(f"{name}: declaration missing")
                continue
            if name.startswith("enum "):
                widths = {self.decls[k].bits for k in keys if self.decls[k].kind == "enumerator"}
                if widths != {int(contract.storage)} and (widths or not partial):
                    errors.append(f"{name}: expected {contract.storage} bits, found {sorted(widths)}")
                continue
            if len(keys) != 1:
                errors.append(f"{name}: ambiguous ({len(keys)} declarations)")
                continue
            key, = keys
            node = self.decls[key]
            if key in explicit:
                errors.append(f"{name}: already named by {explicit[key]}")
            explicit[key] = name
            domains[key] = contract.domain
            self.anchors[key] = contract
            if contract.indices != "-":
                self.indices[key] = contract.indices.split(",")
            # A partial scan may lack the defining TU. Still check every
            # template argument and array bound written in the extern.
            unsized = partial and "[]" in node.canonical and compatible(node.canonical, contract.storage)
            if node.canonical != contract.storage and not unsized:
                errors.append(f"{node.path}:{node.line}: {name} is {node.canonical}, "
                              f"expected {contract.storage}")
            if contract.value != "-" and node.value != int(contract.value):
                errors.append(f"{node.path}:{node.line}: {name} is {node.value}, "
                              f"expected {contract.value}")
            if contract.extent != "-":
                expected = contract.extent.split(",")
                bounds = self.array_bounds.get(key) or {(node.path, node.line, node.bounds, node.canonical)}
                for path, line, actual, storage in sorted(bounds):
                    # C++ accepts differing outer parameter bounds after
                    # decay. Check the original spelling at each declaration.
                    if storage != node.canonical and not compatible(storage, contract.storage):
                        errors.append(f"{path}:{line}: {name} is {storage}, expected {contract.storage}")
                    if len(actual) != len(expected) or any(
                            size not in ("[]", want) for size, want in zip(actual, expected)):
                        errors.append(f"{path}:{line}: {name} bound by "
                                      f"{','.join(actual) or '<none>'}, expected {contract.extent}")
        for key in explicit:
            element = "E:" + key
            if element in self.decls and element not in explicit:
                domains[element] = domains[key]
                self.anchors[element] = self.anchors[key]
        for key, variants in self.variants.items():
            if key in domains or any(d.enum_name in self.enum_domains for d in variants):
                locations = ", ".join(f"{d.path}:{d.line} {d.canonical}" +
                                      (f" = {d.value}" if d.value is not None else "")
                                      for d in sorted(variants, key=Decl.order))
                errors.append(f"{self.selector(key)}: incompatible declarations in different "
                              f"translation units ({locations})")
        return domains, sorted(errors)

    def selector(self, key):
        if key.startswith("E:") and key[2:] in self.decls:
            return self.selector(key[2:]) + "[]"
        name = self.decls[key].name
        return f"{name}@{self.local_number[key]}" if key in self.local_number else name

    def expected_index(self, edge):
        axes = self.indices.get(edge.target, ())
        if edge.role == "index" and 0 <= edge.dimension < len(axes):
            domain = axes[edge.dimension]
            if domain != "-":
                return domain
        return ""

    def copy_sources(self, roots):
        """Candidates for inference and for following the same transfers."""
        writers = defaultdict(set)
        blocked = set(self.blocked)
        for e in self.edges:
            if e.role not in COPY:
                continue
            if e.cast or e.right_cast:
                blocked.add(e.target)
            writers[e.target].add(e.source)
        for key, sources in writers.items():
            target = self.decls[key]
            if key in roots or key in blocked:
                continue
            if (target.kind in ("parameter", "local", "result")
                    and target.scalar in ("signed", "unsigned") and "[" not in target.canonical):
                yield key, sources
            elif (target.kind == "local" and target.canonical.endswith(" *")
                  and "E:" + key not in roots
                  and all(self.decls[s].canonical == target.canonical for s in sources)):
                # The copied pointer names the same storage. Only *p inherits
                # the element domain, so a write of &p still transfers a pointer.
                yield "E:" + key, {s if s in roots else "E:" + s for s in sources}

    def propagate(self, roots):
        """Least fixed point of unambiguous copies, with no cycle guesses."""
        domains = dict(roots)
        pending = dict(self.copy_sources(roots))
        parents = defaultdict(set)
        while pending:
            ready = {}
            for key, sources in pending.items():
                values = {domains.get(k) for k in sources}
                if len(values) == 1 and None not in values:
                    ready[key] = values.pop()
            if not ready:
                break
            domains.update(ready)
            for key in ready:
                for source in pending.pop(key):
                    if source in self.decls:
                        parents[key].add(source)
                    else:
                        # A pointer in the middle of a chain need never be
                        # dereferenced. Link the two visible element IDs.
                        parents[key].update(parents[source])
        self.copies = {(src, dst) for dst, sources in parents.items() if dst in self.decls
                       for src in sources}
        return {key: domain for key, domain in domains.items() if key in self.decls}

    def boundaries(self, roots, domains):
        """Reviewed transfers. Values used as subscripts are never element writes."""
        result = defaultdict(list)
        writers = defaultdict(set)
        for edge in self.edges:
            if (edge.role in COPY and edge.source in domains and edge.target not in domains
                    and self.decls[edge.source].scalar and self.decls[edge.target].scalar):
                writers[edge.target].add(domains[edge.source])

        def context(edge, src, dst):
            role = f"index {edge.dimension}" if edge.role == "index" else edge.role
            text = f"{role} in {edge.scope}"
            for label, key, node in (("from", edge.source, src), ("to", edge.target, dst)):
                while key.startswith("E:") and key[2:] in self.decls:
                    key = key[2:]
                    node = self.decls[key]
                if node.signature:
                    fn = node.name.rpartition("#")[0] if node.kind == "parameter" else node.name[:-2]
                    if len(self.scope_types[fn]) > 1:
                        text += f" {label} {node.signature}"
                if key in self.local_number:
                    text += f" {label} local {self.local_number[key]}"
            if edge.scope_type and len(self.scope_types[edge.scope]) > 1:
                text += f" overload {edge.scope_type}"
            # A narrowing conversion can outlive the inference that justified
            # it. Losing either endpoint's domain invalidates that review.
            if edge.role in COPY or edge.role in ("compare", "bitwise"):
                if edge.source not in domains and src.kind != "literal":
                    text += " (untyped source)"
                if edge.target not in domains and dst.kind != "literal":
                    text += " (untyped target)"
            return text

        def cast_domains(casts):
            return tuple(self.enum_domains[t.enum_name] for t in casts if t.enum_name in self.enum_domains)

        for e in self.edges:
            if e.role in ("read", "write"):
                domain = domains.get(e.target if e.role == "read" else e.source)
                if domain:
                    src, dst = self.decls[e.source], self.decls[e.target]
                    size = byte_size(e.byte_count)
                    conversion = (f"{size} -> {dst.canonical}" if e.role == "read"
                                  else f"{src.canonical} -> {size}")
                    key = Boundary(domain, "io", e.path, src.name, dst.name, conversion,
                                   context(e, src, dst))
                    result[key].append(e)
                continue
            if e.role == "index":
                index = domains.get(e.source)
                expected = self.expected_index(e)
                through = cast_domains(e.cast)
                src, dst = self.decls[e.source], self.decls[e.target]
                conflict = expected and any(d not in expected.split("|") for d in (index, *through))
                outside = (e.target in roots and e.index_limit >= 0 and not e.cast
                           and src.value is not None and not 0 <= src.value < e.index_limit)
                if outside or conflict or (index and any(conversion_risks(src, e.cast))):
                    conversion = " -> ".join(filter(None, (src.canonical, spelling(e.cast), expected)))
                    domain = route(index, *through, expected)
                    rule = "index" if index else "untyped-index"
                    if outside:
                        domain = domain or roots[e.target]
                        rule = rule + "+range" if conflict and src.kind != "literal" else "index-range"
                        conversion += f", {src.value} outside [0, {e.index_limit})"
                    key = Boundary(domain, rule, e.path, src.name, dst.name,
                                   conversion, context(e, src, dst))
                    result[key].append(e)
                continue
            if e.role not in COPY and e.role not in ("compare", "bitwise"):
                continue
            a, b = domains.get(e.source), domains.get(e.target)
            left_domains, right_domains = cast_domains(e.cast), cast_domains(e.right_cast)
            if not (a or b or left_domains or right_domains):
                continue
            src, dst = self.decls[e.source], self.decls[e.target]
            if not src.scalar or not dst.scalar:
                continue
            if e.role in COPY and src.kind == "literal" and e.target not in roots:
                continue
            pair = route(a, *left_domains, *reversed(right_domains), b)
            if e.role in ("compare", "bitwise"):
                # Testing an ID against a count or mixing a flag with a
                # mask can be legitimate. Neither implies a shared domain.
                if ("/" in pair or (left_domains and not a) or (right_domains and not b)
                        or any(conversion_risks(src, e.cast))
                        or any(conversion_risks(dst, e.right_cast))):
                    left = " -> ".join(filter(None, (src.canonical, spelling(e.cast))))
                    right = " -> ".join(filter(None, (dst.canonical, spelling(e.right_cast))))
                    key = Boundary(pair, e.role, e.path, src.name, dst.name,
                                   f"{left} {e.operator} {right}", context(e, src, dst))
                    result[key].append(e)
                continue
            rules = []
            if "/" in pair:
                rules.append("domain")
            # A cast on the left of '=' changes the access width, even
            # though the underlying declaration still has its original type.
            access = e.right_cast[-1] if e.right_cast else dst
            loses_bits, sign = conversion_risks(src, (*e.cast, access))
            if loses_bits:
                rules.append("narrow")
            if sign:
                rules.append("sign")
            integers = ("signed", "unsigned")
            if (((a and src.scalar == "enum") or left_domains)
                    and access.scalar in integers and e.target not in roots):
                rules.append("erased")
            if (src.scalar in integers and not a
                    and ((b and access.scalar == "enum") or left_domains or right_domains)):
                rules.append("ordinal")
            # Conflicting same-width copies stop inference. Keep every
            # typed writer visible, including the ones that would otherwise
            # be silent when a second meaning reaches a shared integer.
            if not rules and a and len(writers.get(e.target, ())) > 1:
                rules.append("mixed")
            # Width alone cannot distinguish an object slot from a town
            # ID. A plain integer outside the inferred set still needs a
            # declared meaning or a decision at the point of transfer.
            if not rules and not a:
                rules.append("untyped-source")
            if not rules and not b:
                rules.append("untyped-target")
            if not rules:
                continue
            storage = f"{spelling(e.right_cast)} ({dst.canonical} storage)" if e.right_cast else dst.canonical
            conversion = " -> ".join(filter(None, (src.canonical, spelling(e.cast), storage)))
            # A mixed numeric table can have hundreds of rows in the same
            # representation. Review one transfer per enum family and table.
            # Keep each enumerator in the index, and any lossy value separate.
            source = src.name
            if (e.role == "init" and src.kind == "enumerator" and src.enum_name
                    and "[" in dst.canonical and rules == ["erased"]):
                source = f"enum {src.enum_name}"
            key = Boundary(pair, "+".join(rules), e.path, source, dst.name, conversion,
                           context(e, src, dst))
            result[key].append(e)
        return {key: sorted(result[key]) for key in sorted(result)}


def byte_size(count):
    if count < 0:
        return "variable bytes"
    return "1 byte" if count == 1 else f"{count} bytes"


def review_delta(boundaries, decisions):
    """Keep the CLI failures and the per-caller review queue in lockstep."""
    for key in sorted(boundaries.keys() | decisions.keys()):
        sites = boundaries.get(key, [])
        expected = decisions.get(key)
        if expected is None or len(sites) != expected.count:
            yield key, sites, expected


def assess(boundaries, decisions):
    problems = []
    for key, sites, expected in review_delta(boundaries, decisions):
        label = f"[{key.domain}] {key.source} -> {key.target} ({key.conversion}, {key.context})"
        if not sites:
            problems.append(f"{key.path}: stale {key.rule} review for {label}")
        else:
            unit = "site" if len(sites) == 1 else "sites"
            counts = f"{len(sites)} {unit}, {expected.count if expected else 0} reviewed"
            problems.append(f"{key.path}:{sites[0].line}: {key.rule} {label}, {counts}")
    return problems


def analyse(graph, inventory, decisions, partial=False):
    roots, errors = graph.roots(inventory, partial)
    domains = graph.propagate(roots)
    boundaries = graph.boundaries(roots, domains)
    errors.extend(sorted(graph.errors))
    if not graph.sources:
        errors.append("no game translation units selected")
    subscripts = [e for e in graph.edges if graph.expected_index(e)]
    report = {
        "scope": "partial" if partial else "game",
        "units": len(graph.sources),
        "declarations": len(graph.decls),
        "uses": len(graph.uses),
        "flows": len(graph.edges),
        "buffer_transfers": sum(e.role in ("read", "write") for e in graph.edges),
        "contracts": len(inventory),
        "roots": len(roots),
        "propagated": len(domains) - len(roots),
        "copies": len(graph.copies),
        "typed_subscripts": sum(e.source in domains for e in subscripts),
        "unknown_subscripts": sum(e.source not in domains for e in subscripts),
        "domains": dict(sorted(Counter(domains.values()).items())),
        "groups": len(boundaries),
        "sites": sum(map(len, boundaries.values())),
        "rules": dict(sorted(Counter(key.rule for key in boundaries).items())),
        "errors": errors,
        "review_changes": None if partial else assess(boundaries, decisions),
    }
    return roots, domains, boundaries, report


def matching(candidates, name):
    exact, partial = set(), set()
    for key, selector, node in candidates:
        if not name or key == name or selector == name or name in node.names():
            exact.add(key)
        elif name.lower() in node.name.lower():
            partial.add(key)
    return exact or partial


def accepts_index(axes, domain):
    """Match one exact alternative on any axis, including axes without observed uses."""
    return not domain or any(axis != "-" and domain in axis.split("|") for axis in axes)


def select(graph, domains, name, domain, indexed_by=None):
    return matching(((k, graph.selector(k), node) for k, node in graph.decls.items()
                     if (not domain or domains.get(k) == domain)
                     and accepts_index(graph.indices.get(k, ()), indexed_by)), name)


def follow(copies, keys, upstream=False):
    """Follow just the copies that actually participated in inference."""
    links = defaultdict(set)
    for source, target in copies:
        if upstream:
            source, target = target, source
        links[source].add(target)
    found = set(keys)
    pending = list(found)
    while pending:
        for target in links[pending.pop()] - found:
            found.add(target)
            pending.append(target)
    return found


def declaration(graph, roots, domains, key):
    node = graph.decls[key]
    anchor = graph.anchors.get(key)
    origin = "root" if key in roots else "propagated" if key in domains else ""
    return {"id": key, "selector": graph.selector(key), **node._asdict(), "bounds": ",".join(node.bounds),
            "domain": domains.get(key, ""), "indices": ",".join(graph.indices.get(key, ())), "origin": origin,
            "anchor": anchor.declaration if anchor else "", "reason": anchor.reason if anchor else ""}


def transfer(graph, domains, edge, reviews_by_edge):
    row = {**edge._asdict(), "cast": spelling(edge.cast), "right_cast": spelling(edge.right_cast),
           "from_name": graph.selector(edge.source), "to_name": graph.selector(edge.target),
           "from_domain": domains.get(edge.source, ""), "to_domain": domains.get(edge.target, "")}
    rule, reason = reviews_by_edge.get(edge, ("", ""))
    return {**row, "expected_index": graph.expected_index(edge), "rule": rule, "reason": reason}


def site_reviews(boundaries, decisions):
    result = {}
    for key, sites in boundaries.items():
        review = decisions.get(key)
        reason = review.reason if review and len(sites) == review.count else ""
        for edge in sites:
            result[edge] = key.rule, reason
    return result


DECLARATIONS = ("id", "selector", *Decl._fields, "domain", "indices", "origin", "anchor", "reason")
FLOWS = (*Edge._fields, "from_name", "to_name", "from_domain", "to_domain", "expected_index", "rule", "reason")
USES = ("id", "path", "line", "column")
COPIES = ("source", "target", "domain", "from_name", "to_name")


def ordered_edges(graph):
    return sorted(graph.edges, key=lambda e: (e.path, e.line, e.column, e))


def propagation(graph, domains):
    for source, target in sorted(graph.copies):
        yield source, target, domains[target], graph.selector(source), graph.selector(target)


def locations(sites):
    return ",".join(f"{line}:{column}" for line, column in sorted((e.line, e.column) for e in sites))


def write_index(directory, graph, roots, domains, boundaries, decisions, report):
    """Emit normalized tables. Keep USRs as join keys, never as review entries."""
    directory.mkdir(parents=True, exist_ok=True)

    def table(name, header, rows):
        with (directory / name).open("w", encoding="utf-8", newline="") as stream:
            writer = csv.writer(stream, delimiter="\t", lineterminator="\n")
            writer.writerow(header)
            writer.writerows(rows)

    annotations = site_reviews(boundaries, decisions)
    table("declarations.tsv", DECLARATIONS,
          (declaration(graph, roots, domains, k).values() for k in sorted(graph.decls)))
    table("uses.tsv", USES, sorted(graph.uses))
    table("propagation.tsv", COPIES, propagation(graph, domains))
    table("flows.tsv", FLOWS, (transfer(graph, domains, e, annotations).values() for e in ordered_edges(graph)))
    table("boundaries.tsv", (*Boundary._fields, *Review._fields, "locations"),
          ((*key, len(sites), annotations[sites[0]][1], locations(sites))
           for key, sites in boundaries.items()))
    # A partial scan cannot establish that a transfer is missing or its count changed.
    delta = () if report.get("scope") == "partial" else review_delta(boundaries, decisions)
    table("review-queue.tsv", ("status", *Boundary._fields, "current_count", "reviewed_count",
                               "locations", "previous_reason"),
          (("stale" if not sites else "changed" if expected else "new", *key,
            len(sites), expected.count if expected else 0, locations(sites),
            expected.reason if expected else "") for key, sites, expected in delta))
    (directory / "summary.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")


def expand(report, keys, copies, upstream):
    links = list(copies)
    keys = follow(((r[0], r[1]) for r in links), keys, upstream)
    report["propagation"] = [dict(zip(COPIES, row)) for row in links if row[0] in keys and row[1] in keys]
    return keys


def saved_query(args):
    """Query an explicit snapshot. Never consult or validate the current checkout."""
    directory = args.from_index
    summary = directory / "summary.json"
    report = json.loads(summary.read_text(encoding="utf-8"))
    required = ("scope", "units", "declarations", "uses", "flows", "contracts", "roots", "domains",
                "propagated", "copies", "typed_subscripts", "unknown_subscripts", "groups", "sites",
                "review_changes", "errors")
    if not isinstance(report, dict) or not all(k in report for k in required):
        raise ValueError(f"{summary}: incomplete index, regenerate with --out")
    report["snapshot"] = str(directory)
    if not args.query:
        return report

    def read(name, header, count):
        path = directory / name
        n = 0
        for n, row in enumerate(rows(path, header, allow_empty=True), 1):
            yield row
        if n != report[count]:
            raise ValueError(f"{path}: expected {report[count]} rows, found {n}")

    def record(header, row, numbers):
        fields = dict(zip(header, row))
        for field in numbers:
            fields[field] = int(fields[field])
        return fields

    matches = {}

    def candidates():
        for row in read("declarations.tsv", DECLARATIONS, "declarations"):
            fields = record(DECLARATIONS, row, ("bits", "line", "column", "arity"))
            fields["value"] = int(fields["value"]) if fields["value"] else None
            matches[fields["id"]] = fields
            if args.domain and fields["domain"] != args.domain:
                continue
            if not accepts_index(fields["indices"].split(","), args.indexed_by):
                continue
            bounds = tuple(fields["bounds"].split(",")) if fields["bounds"] else ()
            node = Decl._make(bounds if k == "bounds" else fields[k] for k in Decl._fields)
            yield fields["id"], fields["selector"], node

    keys = matching(candidates(), args.show)
    if len(matches) != report["declarations"]:
        raise ValueError(f"{directory}: duplicate declaration IDs")
    if args.follow or args.upstream:
        keys = expand(report, keys, read("propagation.tsv", COPIES, "copies"), args.upstream)
        if not keys <= matches.keys():
            raise ValueError(f"{directory}: inconsistent propagation and declaration tables")
    report["matches"] = [matches[k] for k in sorted(keys)]
    numbers = ("line", "column", "dimension", "byte_count", "right_line", "right_column", "index_limit")
    report["transfers"] = [record(FLOWS, row, numbers) for row in read("flows.tsv", FLOWS, "flows")
                           if row[0] in keys or row[1] in keys]
    if args.locations:
        report["locations"] = [(k, path, int(line), int(col))
                               for k, path, line, col in read("uses.tsv", USES, "uses") if k in keys]
    return report


def display(report):
    if "snapshot" in report:
        print(f"Saved index {report['snapshot']} (current sources unchecked)")
    print(f"{report['scope']}  {report['units']} units, {report['declarations']} declarations, "
          f"{report['uses']} uses, {report['flows']} flows")
    print(f"{report['contracts']} contracts, {len(report['domains'])} domains, "
          f"{report['roots']} roots, {report['propagated']} propagated declarations")
    print(f"{report['typed_subscripts']} typed subscripts, "
          f"{report['unknown_subscripts']} with unknown index domain")
    changes = report["review_changes"]
    review = "partial scan, reviews unchecked" if changes is None else f"{len(changes)} review changes"
    print(f"{report['groups']} groups at {report['sites']} sites, {review}, "
          f"{len(report['errors'])} errors")
    for problem in report["errors"] + (changes or []):
        print(f"  {problem}")
    explained = set()
    for node in report.get("matches", []):
        origin = f" [{node['domain']}, {node['origin']}]" if node["domain"] else ""
        axes = f" indexed by {node['indices']}" if node["indices"] else ""
        value = f" = {node['value']}" if node["value"] is not None else ""
        print(f"{node['path']}:{node['line']}  {node['selector']}  {node['canonical']}{value}{origin}{axes}")
        if node["anchor"] and node["anchor"] not in explained:
            print(f"  {node['reason']}")
            explained.add(node["anchor"])
    for link in report.get("propagation", []):
        print(f"  inferred {link['domain']}  {link['from_name']} -> {link['to_name']}")
    for edge in report.get("transfers", []):
        cast = f" -> {edge['cast']}" if edge["cast"] else ""
        right_cast = f" -> {edge['right_cast']}" if edge["right_cast"] else ""
        op = edge["operator"] or "->"
        if edge["role"] in ("read", "write"):
            cast = f" ({byte_size(edge['byte_count'])})"
        rule = f" [{edge['rule']}] {edge['reason']}".rstrip() if edge["rule"] else ""
        print(f"  {edge['path']}:{edge['line']}  {edge['role']}  "
              f"{edge['from_name']}{cast} {op} {edge['to_name']}{right_cast}{rule}")
    selectors = {m["id"]: m["selector"] for m in report.get("matches", [])}
    for key, path, line, column in report.get("locations", []):
        print(f"  {path}:{line}:{column}  {selectors[key]}")


def list_contracts(inventory, args):
    """Make the hand-reviewed list usable without staging a toolchain."""
    items = sorted(c for c in inventory.values() if (not args.domain or c.domain == args.domain)
                   and accepts_index(c.indices.split(","), args.indexed_by))
    if args.show:
        items = ([c for c in items if args.show == c.declaration]
                 or [c for c in items if args.show.lower() in c.declaration.lower()])
    counts = dict(sorted(Counter(c.domain for c in items).items()))
    if args.json:
        print(json.dumps({"scope": "inventory", "contracts": len(items), "domains": counts,
                          "matches": [c._asdict() for c in items]}, indent=2))
    elif not items:
        print("No matching type contracts.", file=sys.stderr)
    elif args.query:
        table = csv.writer(sys.stdout, delimiter="\t", lineterminator="\n")
        table.writerow(Contract._fields)
        table.writerows(items)
    else:
        print("domain\tcontracts")
        for domain, count in counts.items():
            print(f"{domain}\t{count}")
    return int(not items)


def current_query(args, root):
    files = root / "config/reviews"
    inventory = contracts(files / "type-domains.tsv")
    decisions = reviews(files / "type-boundaries.tsv")
    graph = Graph()
    for source, facts in extract(root, "game", args.jobs or 4, args.unit, args.refresh):
        graph.add(source, facts)
    roots, domains, boundaries, report = analyse(graph, inventory, decisions, bool(args.unit))
    if args.out:
        write_index(args.out, graph, roots, domains, boundaries, decisions, report)
    if args.query:
        keys = select(graph, domains, args.show, args.domain, args.indexed_by)
        if args.follow or args.upstream:
            keys = expand(report, keys, propagation(graph, domains), args.upstream)
        report["matches"] = [declaration(graph, roots, domains, k) for k in sorted(keys)]
        annotations = site_reviews(boundaries, decisions)
        report["transfers"] = [transfer(graph, domains, e, annotations) for e in ordered_edges(graph)
                               if e.source in keys or e.target in keys]
        if args.locations:
            report["locations"] = sorted(row for row in graph.uses if row[0] in keys)
    return report


def main(argv=None):
    from homm3.core import common
    cli = argparse.ArgumentParser(prog="homm3 type-flow", description=__doc__)
    cli.add_argument("--list", action="store_true", help="list domains or matching contracts without Clang")
    cli.add_argument("--check", action="store_true", help="fail on any unreviewed or stale transfer")
    cli.add_argument("--show", help="declaration name, substring or ID")
    cli.add_argument("--domain", help="show declarations belonging to this domain")
    cli.add_argument("--indexed-by", metavar="DOMAIN", help="find tables accepting this index on any axis")
    direction = cli.add_mutually_exclusive_group()
    direction.add_argument("--follow", action="store_true", help="also show inferred downstream copies")
    direction.add_argument("--upstream", action="store_true", help="trace inferred copies back to their roots")
    cli.add_argument("--locations", action="store_true", help="include all reference sites for the query")
    cli.add_argument("--unit", action="append", default=[], help="explore only this unit (repeatable)")
    cli.add_argument("--out", type=Path, help="write the complete scanned index as TSV and JSON")
    cli.add_argument("--from-index", type=Path, metavar="DIR", help="query a saved index without scanning")
    cli.add_argument("--json", action="store_true", help="print machine-readable results")
    cli.add_argument("--jobs", type=int, help="parallel Clang processes (default 4)")
    cli.add_argument("--refresh", action="store_true", help="reparse even fresh units")
    args = cli.parse_args(argv)
    args.query = args.show or args.domain or args.indexed_by
    if common.IMAGE != "game":
        cli.error("the reviewed inventory belongs to --image game")
    if args.jobs is not None and args.jobs < 1:
        cli.error("--jobs must be positive")
    scan = args.unit or args.check or args.out or args.refresh or args.jobs
    details = args.locations or args.follow or args.upstream
    if args.from_index and (scan or args.list):
        cli.error("--from-index reads a saved index and cannot be combined with --list or scan options")
    if args.list and (scan or details):
        cli.error("--list reads only the review table, use --show, --domain, --indexed-by or --json")
    if args.unit and args.check:
        cli.error("checking requires the entire game manifest, omit --unit")
    if details and not args.query:
        cli.error("--locations, --follow and --upstream require --show, --domain or --indexed-by")
    try:
        if args.list:
            return list_contracts(contracts(common.HOMM3_DIR / "config/reviews/type-domains.tsv"), args)
        report = saved_query(args) if args.from_index else current_query(args, common.HOMM3_DIR)
        if args.query and not report["matches"]:
            report["errors"].append("no declarations matched this query")
    except (OSError, ValueError, csv.Error) as exc:
        cli.error(str(exc))
    if args.json:
        print(json.dumps(report, indent=2))
    else:
        display(report)
    return int(bool(report["errors"] or (args.check and report["review_changes"])))


if __name__ == "__main__":
    sys.exit(main())
