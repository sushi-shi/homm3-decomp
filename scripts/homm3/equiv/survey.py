"""Leads for review in functions the prover could not decide.

A proof stops at its first unexplained block, so an `unknown` says nothing
about the rest of the body. The survey compares what no compiler choice can
change, over the whole body, as multisets: the called functions, the
referenced symbols (with addends), and the immediate constants of non-stack
operations (stack adjustments and frame displacements are layout). A
difference is a lead to read against the source, never a verdict.
"""
from __future__ import annotations

from collections import Counter

from homm3.equiv import x86
from homm3.equiv.x86 import Imm, Mem, Reg


def facts(body) -> dict[str, Counter]:
    fn = x86.decode(body)
    calls, syms, consts = Counter(), Counter(), Counter()
    for ins in fn.insns.values():
        if ins.mnem == 'call':
            op = ins.ops[0]
            if isinstance(op, Imm) and op.sym:
                calls[op.sym] += 1
            else:
                calls['<indirect>'] += 1
            continue
        if ins.mnem in x86.JCC or ins.mnem in ('jmp', 'ret'):
            continue
        stack = any(isinstance(o, Reg) and o.fam == 'esp' for o in ins.ops)
        for o in ins.ops:
            if isinstance(o, Imm):
                if o.sym:
                    if o.sym != '.self':
                        syms[f"{o.sym}+{o.value:#x}"] += 1
                elif not stack:
                    consts[o.value & 0xFFFFFFFF] += 1
            elif isinstance(o, Mem) and o.sym and o.sym != '.self':
                syms[f"{o.sym}+{o.disp:#x}"] += 1
    return {'calls': calls, 'symbols': syms, 'constants': consts}


def leads(base_body, target_body, aliases=None) -> list[str]:
    a, b = facts(base_body), facts(target_body)
    out = []
    for kind in ('calls', 'symbols', 'constants'):
        ca, cb = a[kind], b[kind]
        if aliases and kind == 'calls':
            ca = Counter({aliases.get(k, k): v for k, v in ca.items()})
            cb = Counter({aliases.get(k, k): v for k, v in cb.items()})
        only_a, only_b = ca - cb, cb - ca
        if kind == 'constants':
            # a constant that moved between an immediate and a register
            # (xor r,r for 0; a repeated constant kept in a register) is
            # compiler choice: only report values absent from the other side
            only_a = Counter({k: v for k, v in only_a.items() if k not in cb})
            only_b = Counter({k: v for k, v in only_b.items() if k not in ca})
            fmt = lambda k: hex(k)
        else:
            fmt = str
        if only_a or only_b:
            out.append(f"{kind}: ours " + ', '.join(f"{fmt(k)} x{v}" for k, v in only_a.items())
                       + " | retail " + ', '.join(f"{fmt(k)} x{v}" for k, v in only_b.items()))
    return out
