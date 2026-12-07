"""homm3.vc6.color_trace - C2's global register assignment, decision by decision.

`homm3 vc6 color-trace SELECTOR` replays one frozen front-end capture of the
function's unit through the trace shim and reads C2's global coloring
(`0x245c3`, logged at `0x24748`; docs/vc6/regalloc.md section 3b): for each
live-range group, in C2's processing order, its priority (`group+0x0c`), its
eligible registers (`group+0x20`), the signed per-register cost array
(`0x9d868`) and the register chosen. The choice is the eligible register of
lowest cost, ties in the preference-table order EAX, ECX, EDX, ESI, EDI, EBX,
EBP; every row is checked against that rule.

The groups carry no source names. `--probe` identifies each one by its
footprint: the decision is forced to its next eligible register (a choice C2
itself allowed) and the instructions that change are the group's. With
`--retail` (default with `--probe`) each forced alternative is also scored
against retail's strict instruction stream, so the decisions retail made the
other way stand out.

Forcing never changes source or TU state and is not a fix: the report names
which group took which register and at what cost, so a source hypothesis can
target the priority or cost that differs. `--save NAME` keeps the report;
`--compare A B` lines two saved reports up by footprint (an edited source is
re-traced with the same selector and saved under another name).
"""
from __future__ import annotations

import difflib
import json
import re
from pathlib import Path

from homm3.vc6 import _common, _selection, inline_force

REGISTERS = {1: "eax", 2: "ecx", 3: "edx", 4: "ebx", 6: "ebp", 7: "esi", 8: "edi"}
# C2's constant preference table {1,2,3,7,8,4,6} (regalloc.md section 2).
PREFERENCE = (1, 2, 3, 7, 8, 4, 6)
REGISTER_PATTERN = re.compile(r"\b(e?[abcd]x|[abcd]l|[abcd]h|e?si|e?di|e?bp)\b")
SAVE_ROOT = _common.REPO / "build/vc6/color-trace"


def expected_choice(eligible: list[int], cost: list[int]) -> int:
    """C2's rule at 0x245c3: lowest signed cost among the eligible registers,
    ties broken by the preference table."""
    candidates = [reg for reg in PREFERENCE if reg in eligible]
    if not candidates:
        return 0
    return min(candidates, key=lambda reg: (cost[reg - 1], candidates.index(reg)))


def alternative(decision: dict) -> int:
    """The next eligible register after the chosen one in preference order."""
    order = [reg for reg in PREFERENCE if reg in decision["eligible"]]
    if decision["chosen"] not in order or len(order) < 2:
        return 0
    return order[(order.index(decision["chosen"]) + 1) % len(order)]


def footprint(base: list[str], forced: list[str], chosen: int, other: int) -> dict:
    """Instructions whose operands change when one group's register moves."""
    old, new = REGISTERS.get(chosen, "?"), REGISTERS.get(other, "?")
    matcher = difflib.SequenceMatcher(None, base, forced, autojunk=False)
    rows, moved = [], 0
    for tag, i1, i2, j1, j2 in matcher.get_opcodes():
        if tag == "equal":
            continue
        for offset in range(max(i2 - i1, j2 - j1)):
            left = base[i1 + offset] if i1 + offset < i2 else ""
            right = forced[j1 + offset] if j1 + offset < j2 else ""
            rows.append((i1 + offset, left, right))
            if old in left and new in right:
                moved += 1
    first = rows[0] if rows else None
    moved_rows = [(index, left, right) for index, left, right in rows
                  if old in left and new in right]
    return dict(changed=len(rows), moved=moved, rows=moved_rows[:12],
                first_index=first[0] if first else None,
                first_base=first[1] if first else "",
                first_forced=first[2] if first else "",
                signature=_signature(first[1]) if first else "")


def _signature(row: str) -> str:
    """A register-free shape of an instruction, to align groups across sources."""
    return REGISTER_PATTERN.sub("R", row)


def parse_priority(text: str, symbol: str) -> dict[str, list[dict]]:
    """C2's priority accumulation (0x22463) for the root: per symbol (the
    coloring group pointer), its contribution in each basic block, in block
    order. A referenced block adds mult x refs, a live-through block
    subtracts mult (docs/vc6/regalloc.md section 3b)."""
    roots = inline_force._root_addresses(text, symbol)
    blocks: dict[str, int] = {}
    rows: dict[str, list[dict]] = {}
    for line in text.splitlines():
        if not line.startswith("prio "):
            continue
        fields = dict(word.split("=", 1) for word in line.split()[1:])
        if fields["root"] not in roots:
            continue
        index = blocks.setdefault(fields["block"], len(blocks))
        mult, refs = int(fields["mult"]), int(fields["refs"])
        referenced = fields["kind"] == "ref"
        symbol_rows = rows.setdefault(fields["sym"], [])
        # C2 can walk a symbol again (a later class pass, or after a split);
        # a walk restarts when the block order goes back. Keep the last walk
        # and the value it started from.
        if symbol_rows and index <= symbol_rows[-1]["block"]:
            symbol_rows.clear()
        symbol_rows.append(dict(
            block=index, depth=int(fields["depth"]), mult=mult, refs=refs,
            referenced=referenced, delta=mult * refs if referenced else -mult,
            before=int(fields.get("before", 0))))
    return rows


def priority_sum(rows: list[dict]) -> int:
    """The priority one walk produces: its starting value plus each block's term."""
    if not rows:
        return 0
    return rows[0]["before"] + sum(row["delta"] for row in rows)


def trace(selector: str, *, probe: bool = False, retail: bool = True,
          only: set[int] | None = None, priority: bool = False) -> dict:
    selected = _selection.retail(selector)
    session = inline_force.Session.open(selected.unit, selected.name)
    session.trace_priority = priority
    retail_strict = None
    if probe and retail:
        retail_text, _label = _selection.reference_text(selector)
        retail_strict = inline_force.strict_stream(retail_text)
    with inline_force.forcing_shim():
        inline_force.gate_inert(session)
        data, _ = session.force([])
        base = inline_force.strict_stream(session.text(data))
        decisions = [dict(row) for row in session.last_colors]
        if priority:
            contributions = parse_priority(session.last_log, selected.name)
            for decision in decisions:
                rows = contributions.get(decision.get("group"), [])
                decision["contributions"] = rows
                decision["priority_sum"] = priority_sum(rows)
        session.trace_priority = False
        base_score = (inline_force.similarity(base, retail_strict)
                      if retail_strict is not None else None)
        for decision in decisions:
            if "cost" in decision:
                decision["rule"] = expected_choice(decision["eligible"], decision["cost"])
            other = alternative(decision) if probe and decision["chosen"] else 0
            if only and decision["k"] not in only:
                other = 0
            if not other:
                continue
            forced, _ = session.force([], {decision["k"]: other})
            forced_rows = inline_force.strict_stream(session.text(forced))
            decision["probe"] = dict(register=other, **footprint(base, forced_rows,
                                                                 decision["chosen"], other))
            if retail_strict is not None:
                score = inline_force.similarity(forced_rows, retail_strict)
                decision["probe"]["retail_delta"] = round(score - base_score, 6)
    return dict(selector=selector, unit=selected.unit, symbol=selected.name,
                base_similarity=round(base_score, 6) if base_score is not None else None,
                decisions=decisions, replays=session.runs)


def _costs(decision: dict) -> str:
    if "cost" not in decision:
        return "-"
    return " ".join(f"{REGISTERS[reg]}={decision['cost'][reg - 1]}"
                    for reg in PREFERENCE if reg in decision["eligible"])


def format_report(report: dict, verbose: bool = False) -> str:
    lines = [f"[color-trace] {report['symbol']} ({report['unit']}): "
             f"{len(report['decisions'])} global decisions in C2 order"]
    if report.get("base_similarity") is not None:
        lines.append(f"[retail] strict similarity {report['base_similarity']:.4f}")
    for d in report["decisions"]:
        chosen = REGISTERS.get(d["chosen"], "spill" if not d["chosen"] else str(d["chosen"]))
        rule = d.get("rule")
        flag = "" if rule in (None, d["chosen"]) or not d["chosen"] else \
            f"  !! rule picks {REGISTERS.get(rule, rule)}"
        label = f" h{d['handle']:x}/t{d['tie']:x}" if "handle" in d and "tie" in d else ""
        lines.append(f"  k={d['k']:>3} prio={d['priority']:>6}{label} -> {chosen:<5} "
                     f"costs: {_costs(d)}{flag}")
        if "contributions" in d:
            check = "" if d["priority_sum"] == d["priority"] else \
                f"  !! sum {d['priority_sum']}"
            terms = " ".join(f"b{r['block']}:{'+%dx%d' % (r['mult'], r['refs']) if r['referenced'] else '-%d' % r['mult']}"
                             for r in d["contributions"])
            lines.append(f"        blocks: {terms}{check}")
        p = d.get("probe")
        if p:
            delta = p.get("retail_delta")
            mark = "" if delta is None else f"  retail {delta:+.4f}" + ("  <<<" if delta > 0 else "")
            lines.append(f"        as {REGISTERS[p['register']]}: {p['changed']} rows "
                         f"({p['moved']} moved), first #{p['first_index']}: "
                         f"{p['first_base']}{mark}")
            if verbose:
                for index, left, right in p.get("rows", []):
                    lines.append(f"          #{index:<4} {left:<40} -> {right}")
    return "\n".join(lines) + "\n"


def compare(a: dict, b: dict) -> str:
    """Line two reports up by footprint signature (then by order)."""
    lines = [f"[compare] A={a['selector']} ({len(a['decisions'])})  "
             f"B={b['selector']} ({len(b['decisions'])})"]
    used = set()
    for da in a["decisions"]:
        signature = (da.get("probe") or {}).get("signature")
        match = None
        for i, db in enumerate(b["decisions"]):
            if i in used:
                continue
            if signature and (db.get("probe") or {}).get("signature") == signature:
                match = i
                break
        if match is None and da["k"] - 1 < len(b["decisions"]) and da["k"] - 1 not in used:
            match = da["k"] - 1
        db = b["decisions"][match] if match is not None else None
        if match is not None:
            used.add(match)
        left = f"k={da['k']:>3} p={da['priority']:>6} {REGISTERS.get(da['chosen'], '-'):<4}"
        right = (f"k={db['k']:>3} p={db['priority']:>6} {REGISTERS.get(db['chosen'], '-'):<4}"
                 if db else "(none)")
        differs = "  <<" if db and (db["chosen"] != da["chosen"] or db["priority"] != da["priority"]
                                    or db.get("cost") != da.get("cost")) else ""
        lines.append(f"  {left} | {right}{differs}   "
                     f"{(da.get('probe') or {}).get('first_base', '')}")
        if differs and db:
            lines.append(f"        A costs {_costs(da)}")
            lines.append(f"        B costs {_costs(db)}")
    return "\n".join(lines) + "\n"


def run(args) -> int:
    if args.compare:
        a, b = (json.loads(_saved(name).read_text()) for name in args.compare)
        print(compare(a, b), end="")
        return 0
    if not args.target and not args.show:
        _common.die("color-trace needs a selector (or --compare A B)")
    if args.show:
        print(format_report(json.loads(_saved(args.show).read_text()), verbose=True), end="")
        return 0
    only = {int(k) for k in args.only.split(",")} if args.only else None
    report = trace(args.target, probe=args.probe or bool(only), retail=not args.no_retail,
                   only=only, priority=args.priority)
    print(format_report(report, verbose=args.verbose), end="")
    if args.save:
        path = _saved(args.save)
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(json.dumps(report, indent=1) + "\n")
        print(f"[saved] {path}")
    return 0


def _saved(name: str) -> Path:
    path = Path(name)
    if path.suffix == ".json" and path.exists():
        return path
    return SAVE_ROOT / f"{name}.json"
