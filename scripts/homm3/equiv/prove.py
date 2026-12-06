"""Translation validation of our function against retail's.

The proof is a simulation relation with a cut point at every basic block:

1. Per side (`analyze`): merge straight-line block chains, run the block
   machine once over the CFG with opaque block-entry values, settle the
   stack depth at every block, each call's arguments and callee-pop amount,
   frame escapes and callee-saved preservation, and compute liveness of
   registers, flag bits and frame slots.
2. Cross side (`compare`): pair the entry blocks, give every live-in pair
   of mapped locations one shared fresh value, execute both blocks, and
   require equal terminator conditions (or negated with the successors
   swapped), equal memory effects in an order that differs only between
   non-conflicting effects, equal outputs at `ret`, and for every successor
   pair a bijection between live-in locations whose outgoing values are
   identical terms. A pair met again must satisfy its existing bijection.

Any shortfall is `unknown`, never `equivalent`. A shortfall whose two terms
have the same shape and differ only in constants, symbols, a predicate or
a call target is reported `different` with what changes.
"""
from __future__ import annotations

from dataclasses import dataclass, field

from homm3.equiv import sig as Sg
from homm3.equiv import term as Tm
from homm3.equiv.sim import (ARITH, CALLEE_SAVED, ESP0, SAVED, CallInfo, Inconsistent,
                             Machine, State, Unsupported, condition, conflicts,
                             frame_offset, has_frame)
from homm3.equiv.term import T, mk, const
from homm3.equiv.x86 import Imm, Label, Mem, Reg, JCC, Function, decode, DecodeError

ENTRY_REGS = ('eax', 'ecx', 'edx', 'ebx', 'esi', 'edi', 'ebp')


@dataclass
class Verdict:
    verdict: str                      # equivalent | different | unknown
    rewrites: list = field(default_factory=list)
    where: str = ''                   # first unexplained instruction(s)
    detail: str = ''
    assumptions: list = field(default_factory=list)


class Mismatch(Exception):
    def __init__(self, kind, detail, boff=None, toff=None, a=None, b=None):
        super().__init__(detail)
        self.kind, self.detail, self.boff, self.toff, self.a, self.b = kind, detail, boff, toff, a, b


# ------------------------------------------------------------------------------
# per-side structure

@dataclass
class MBlock:
    start: int
    insns: list
    succs: list          # merged-block starts in terminator order


def _forward(fn: Function) -> dict[int, int]:
    """Blocks that hold nothing but `jmp L` (layout glue) forward to L."""
    fwd = {}
    for start, b in fn.blocks.items():
        if start != fn.entry and len(b.insns) == 1 and b.insns[0].mnem == 'jmp' \
                and b.insns[0].targets and not b.insns[0].table:
            fwd[start] = b.succs[0]

    def follow(x, seen=()):
        while x in fwd and x not in seen:
            seen = seen + (x,)
            x = fwd[x]
        return x
    return {k: follow(k) for k in fwd}


def merge_blocks(fn: Function) -> dict[int, MBlock]:
    fwd = _forward(fn)
    fn.forwarded = {fn.blocks[k].insns[0].off for k in fwd}
    blocks = {}
    from homm3.equiv.x86 import Block
    for start, b in fn.blocks.items():
        if start in fwd:
            continue
        blocks[start] = Block(start, b.insns, [fwd.get(x, x) for x in b.succs])
    fn = Function(fn.name, fn.insns, blocks, fn.entry, fn.body)
    preds: dict[int, int] = {s: 0 for s in fn.blocks}
    for b in fn.blocks.values():
        for s in set(b.succs):
            preds[s] = preds.get(s, 0) + 1
    out = {}
    absorbed = set()
    for start in sorted(fn.blocks):
        if start in absorbed:
            continue
        b = fn.blocks[start]
        insns = list(b.insns)
        succs = list(b.succs)
        while len(succs) == 1:
            last = insns[-1]
            nxt = succs[0]
            if last.mnem in JCC or last.table or nxt == fn.entry or preds.get(nxt, 0) != 1 \
                    or nxt in absorbed or nxt == start or nxt not in fn.blocks:
                break
            if nxt < start and nxt in out:
                break
            nb = fn.blocks[nxt]
            absorbed.add(nxt)
            insns.extend(nb.insns)
            succs = list(nb.succs)
        out[start] = MBlock(start, insns, succs)
    # a block absorbed after it was emitted as its own head: drop it
    for a in absorbed:
        out.pop(a, None)
    return out


def rpo(blocks: dict[int, MBlock], entry: int) -> list[int]:
    seen, order = set(), []
    stack = [(entry, iter(blocks[entry].succs))]
    seen.add(entry)
    while stack:
        node, it = stack[-1]
        for s in it:
            if s not in seen and s in blocks:
                seen.add(s)
                stack.append((s, iter(blocks[s].succs)))
                break
        else:
            order.append(node)
            stack.pop()
    return order[::-1]


class SideMachine(Machine):
    """Per-side pass: fresh opaque values per block entry, recorded accesses."""

    def __init__(self, fn, tag, **kw):
        super().__init__(fn, **kw)
        self.tag = tag
        self.block = None

    def fresh(self, st, loc):
        if loc[0] == 'r' and loc[1] == 'esp':
            raise Inconsistent("ESP unknown at a block entry")
        if self.block == 0 and self.tag is not None:
            v = entry_value(loc)
        else:
            v = mk('v', self.tag, self.block, loc)
        if loc[0] == 'r':
            st.regs[loc[1]] = v
        elif loc[0] == 'f':
            st.flags[loc[1]] = v
        else:
            st.slots[loc] = v
        return v


def entry_value(loc):
    if loc[0] == 'r':
        return mk('in', loc[1])
    if loc[0] == 's':
        if loc[1] <= 0:
            # below the return address: garbage the function never wrote
            return mk('in', loc)
        return mk('in', loc)
    if loc[0] == 'f':
        return mk('in', loc)
    raise Inconsistent(f"entry value of {loc}")


@dataclass
class Side:
    fn: Function
    blocks: dict
    order: list
    preds: dict
    entry_carry: dict        # block -> {loc: concrete value}
    entry_fpu: dict          # block -> fpu depth
    entry_pushes: dict
    live_in: dict
    calls: dict              # insn off -> CallInfo
    escapes: list
    regions: list | None     # escaped frame ranges [lo, hi) compared as memory
    assumptions: list


def _union(a, b):
    return sorted(set(a) | set(b), key=lambda k: k[1])


def _constant(v: T) -> bool:
    """An integer or a link-time address constant (symbols plus a constant)."""
    if v.op in ('c', 'sym'):
        return True
    if v.op == 'lin':
        return all(k.op == 'sym' for k, _ in v.args[1])
    return False


def _carried(v: T) -> bool:
    """Values each side carries into a block by itself instead of through the
    cross-side bijection: frame addresses, callee-saved entry values and
    constants (per-side constant propagation), when every predecessor agrees."""
    if _constant(v):
        return True
    if v.op in ('byte', 'trunc', 'hi8'):
        v = v.args[0]
    return frame_offset(v) is not None or (v.op == 'in' and v.args[0] in CALLEE_SAVED) \
        or v is SAVED


def analyze(fn: Function, tag: str, regions=None) -> Side:
    blocks = merge_blocks(fn)
    order = rpo(blocks, fn.entry)
    preds = {b: [] for b in blocks}
    for b in order:
        for s in blocks[b].succs:
            if s in preds:
                preds[s].append(b)
    escaped = bool(regions)
    nocarry: dict[int, set] = {}      # block -> locations whose carried value varies
    pushcut: dict[int, list] = {}     # block -> settled outgoing pushes
    for _round in range(8):
        calls: dict[int, CallInfo] = {}
        uses, defs = {}, {}
        entry_carry = {fn.entry: {('r', 'esp'): ESP0}}
        entry_fpu = {fn.entry: 0}
        entry_pushes = {fn.entry: ([], [], {})}
        outs = {}
        mach = SideMachine(fn, tag, escaped=escaped,
                           memory_frame=_in_regions(regions) if escaped else None,
                           calls=calls, self_data=fn.body.data, own_name=fn.name)
        mach.escapes = []
        unstable = False
        for b in order:
            if b not in entry_carry:
                continue        # unreachable from the processed predecessors
            st = State()
            for loc, v in entry_carry[b].items():
                if loc[0] == 'r':
                    st.regs[loc[1]] = v
                elif loc[0] == 's':
                    st.slots[loc] = v
            st.fpu = [mk('v', tag, b, ('x', i)) for i in range(entry_fpu[b])]
            st.pushes = list(entry_pushes[b][0])
            st.since_call = list(entry_pushes[b][1])
            st.reserved = dict(entry_pushes[b][2])
            st.mem0 = mk('mem', tag, b)
            u, d = [], set()
            def rec(kind, loc, u=u, d=d):
                if kind == 'r':
                    if loc not in d:
                        u.append(loc)
                else:
                    d.add(loc)
            mach.record = rec
            mach.block = b
            if b == fn.entry:
                for r in ENTRY_REGS:
                    st.regs.setdefault(r, mk('in', r))
            for ins in blocks[b].insns:
                if ins.mnem == 'call' and ins.off not in calls:
                    info = mach.call_info(st, ins, Sg.of(ins.ops[0].sym if isinstance(ins.ops[0], Imm) else None))
                    calls[ins.off] = info
                mach.step(st, ins)
            uses[b], defs[b] = set(u), d
            outs[b] = st
            for s in blocks[b].succs:
                if s not in blocks:
                    raise Inconsistent(f"successor {s:#x} outside the body")
                bad = nocarry.setdefault(s, set())
                carry = {('r', r): v for r, v in st.regs.items()
                         if r != '_fsw' and _carried(v) and ('r', r) not in bad}
                carry.update({k: v for k, v in st.slots.items() if _carried(v) and k not in bad})
                # argument candidates and reserved space merge by union (the
                # superset is what keeps unknown-argument calls sound); the
                # pop heuristic's pushes-since-call merge by intersection
                pushes = (sorted(set(st.pushes), key=lambda k: k[1]),
                          sorted(set(st.since_call), key=lambda k: k[1]), dict(st.reserved))
                if s in pushcut:
                    cut = pushcut[s]
                    pushes = (_union(cut[0], pushes[0]), [p for p in pushes[1] if p in cut[1]],
                              {**cut[2], **pushes[2]})
                if s not in entry_carry:
                    entry_carry[s] = carry
                    entry_fpu[s] = len(st.fpu)
                    entry_pushes[s] = pushes
                else:
                    old = entry_carry[s]
                    if old.get(('r', 'esp')) is not carry.get(('r', 'esp')):
                        raise Inconsistent(f"stack depth differs at block {s:#x}: "
                                           f"{Tm.show(old.get(('r', 'esp')))} vs "
                                           f"{Tm.show(carry.get(('r', 'esp')))} from {b:#x}")
                    if entry_fpu[s] != len(st.fpu):
                        raise Inconsistent(f"x87 depth differs at block {s:#x}")
                    drop = {k for k, v in old.items() if carry.get(k) is not v}
                    if drop:
                        bad |= drop
                        entry_carry[s] = {k: v for k, v in old.items() if k not in drop}
                        unstable = True
                    if entry_pushes[s] != pushes:
                        old_p = entry_pushes[s]
                        merged = (_union(old_p[0], pushes[0]),
                                  [p for p in old_p[1] if p in pushes[1]],
                                  {**old_p[2], **pushes[2]})
                        if merged != old_p:
                            entry_pushes[s] = pushcut[s] = merged
                            unstable = True
        if not unstable:
            break
    else:
        raise Inconsistent("per-side frame facts did not settle")
    # callee-saved preservation and stack balance at every return
    assumptions = sorted({f"{i.assumed}" for i in calls.values() if i.assumed})
    for b in order:
        last = blocks[b].insns[-1]
        tail = last.mnem == 'jmp' and not last.targets and not last.table
        if (last.mnem == 'ret' or tail) and b in outs:
            st = outs[b]
            if frame_offset(st.regs.get('esp')) != 0:
                raise Inconsistent(f"stack not balanced at ret {last.off:#x}")
            for r in CALLEE_SAVED:
                v = st.regs.get(r)
                if v is not None and v is not mk('in', r):
                    raise Inconsistent(f"{r} not preserved at ret {last.off:#x}: {Tm.show(v)} carry={ {k:Tm.show(x) for k,x in entry_carry.get(b,{}).items()} }")
    # liveness
    live_in = {b: set() for b in order}
    changed = True
    while changed:
        changed = False
        for b in reversed(order):
            if b not in uses:
                continue
            out = set()
            for s in blocks[b].succs:
                out |= live_in.get(s, set())
            new = uses[b] | (out - defs[b])
            if new != live_in[b]:
                live_in[b] = new
                changed = True
    escapes = list(mach.escapes)
    side = Side(fn, blocks, order, preds, entry_carry, entry_fpu, entry_pushes, live_in,
                calls, escapes, regions, assumptions)
    side.saves = set(mach.saves)
    return side


# ------------------------------------------------------------------------------
# cross-side comparison

class CrossMachine(Machine):
    def fresh(self, st, loc):
        raise Mismatch('liveness', f"{loc} read with no value", self.cur.off if self.cur else None)


def _shape_diff(a: T, b: T, out: list, depth=0, seen=None) -> bool:
    """True when a and b have the same shape; leaf differences go to out."""
    if a is b:
        return True
    if seen is None:
        seen = {}
    key = (id(a), id(b))
    if key in seen:
        return seen[key]
    seen[key] = True
    r = _shape_diff1(a, b, out, depth, seen)
    seen[key] = r
    return r


def _resolved(name: str, calls: set, known: set) -> bool:
    """A relocation target whose identity is settled independently of its
    spelling: a retail data address, a callee whose body this tree built
    (so ICF twins are already folded), or a literal named by its contents."""
    name = str(name)
    if name.startswith(('D:', 'A:', '??_C@', '__real@')):
        return True
    return name in calls and name in known


def _free(x: T, entry_mem: T) -> bool:
    """x can take every value of its width: an entry input, or a load of
    the function's entry memory that no earlier effect may alias, through an
    address that is not a fixed symbol (constant data is not arbitrary)."""
    if x.op == 'in':
        return True
    if x.op != 'load' or x.args[2] is not entry_mem or x.args[3]:
        return False
    addr = x.args[1]
    return addr.op != 'sym' and not Tm.is_const(addr) and not (
        addr.op == 'lin' and all(k.op == 'sym' for k, _ in addr.args[1]))


def _contingent(p: T, entry_mem: T) -> bool:
    """p is true for some entry state and false for another: a (negated)
    narrow equality of a free value with a constant."""
    if p.op == 'not':
        p = p.args[0]
    if p.op != 'eq':
        return False
    _w, x, y = p.args
    if Tm.is_const(x):
        x, y = y, x
    return Tm.is_const(y) and _free(x, entry_mem)


PREDICATES = ('lts', 'ltu', 'eq', 'eq0', 'not')


def _shape_diff1(a: T, b: T, out: list, depth, seen) -> bool:
    if depth > 60 or len(out) > 50:
        return False
    if a.op == 'c' and b.op == 'c':
        out.append(('constant', a, b))
        return True
    if a.op == 'sym' and b.op == 'sym':
        out.append(('symbol', a, b))
        return True
    if a.op in PREDICATES and b.op in PREDICATES and a.op != b.op:
        # a different predicate over the same operands (polarity, signedness
        # or relation); the operands themselves must still have one shape
        ia = a.args[0] if a.op == 'not' else a
        ib = b.args[0] if b.op == 'not' else b
        if ia.op == ib.op:
            out.append(('predicate', a, b))
            return _shape_diff(ia, ib, out, depth + 1, seen)
        if ia.op in ('lts', 'ltu', 'eq') and ib.op in ('lts', 'ltu', 'eq') \
                and ia.args[0] == ib.args[0]:
            out.append(('predicate', a, b))
            return all(_shape_diff(x, y, out, depth + 1, seen)
                       for x, y in zip(ia.args[1:], ib.args[1:]))
        return False
    if a.op == 'lin' and b.op == 'lin':
        ca, ia = a.args
        cb, ib = b.args
        if len(ia) != len(ib):
            return False
        if ca != cb:
            frame = any(k is ESP0 for k, _ in ia) or any(k is ESP0 for k, _ in ib)
            out.append(('frame-offset' if frame else 'constant', const(ca), const(cb)))
        for (ka, va), (kb, vb) in zip(ia, ib):
            if va != vb:
                out.append(('constant', const(va), const(vb)))
            if not _shape_diff(ka, kb, out, depth + 1, seen):
                return False
        return True
    if a.op != b.op or len(a.args) != len(b.args):
        return False
    for x, y in zip(a.args, b.args):
        if isinstance(x, T) and isinstance(y, T):
            if not _shape_diff(x, y, out, depth + 1, seen):
                return False
        elif isinstance(x, tuple) and isinstance(y, tuple):
            if len(x) != len(y):
                return False
            for p, q in zip(x, y):
                if isinstance(p, T) and isinstance(q, T):
                    if not _shape_diff(p, q, out, depth + 1, seen):
                        return False
                elif p != q:
                    return False
        elif x != y:
            return False
    return True


def _norm_saved(v: T) -> T:
    if v.op == 'in' and v.args[0] in CALLEE_SAVED:
        return SAVED
    if v.op == 'byte':
        return Tm.byte(_norm_saved(v.args[0]), v.args[1], v.args[2])
    if v.op == 'trunc' and v.args[1] == 8:
        return Tm.trunc(_norm_saved(v.args[0]), 8)
    if v.op == 'hi8':
        return Tm.high8(_norm_saved(v.args[0]))
    return v


#: Base of the escaped frame objects' address space in the cross-side run:
#: far below any real frame offset, and its image of an escaped argument
#: area [k, ARGS_TOP) stays below every real offset too.
VSPACE = -0x20000000
#: The top of an escaped argument area (no caller frame is this large).
ARGS_TOP = 0x10000000


def _shifted(shift: dict):
    return [(lo + d, hi + d) for (lo, hi), d in shift.items()]


def _shift_k(k: int, shift: dict) -> int:
    for (lo, hi), d in shift.items():
        if lo <= k < hi:
            return k + d
    return k


class Comparison:
    machine = CrossMachine

    def __init__(self, base: Side, target: Side, own: Sg.Sig, sigma=None):
        self.b, self.t, self.own = base, target, own
        self.sigma = dict(sigma or {})
        escaped_b = bool(base.regions)
        escaped_t = bool(target.regions)
        # Escaped frame objects live in a separate address space on both
        # sides (VSPACE below the frame), retail's at its own offsets and ours
        # renamed by sigma, so a renamed object of ours can never meet one of
        # our plain slots and the memory test is the same on both sides.
        shift_b = {r: self.sigma.get(r, 0) + VSPACE for r in _disjoint(base.regions or [])}
        shift_t = {r: VSPACE for r in _disjoint(target.regions or [])}
        mf_b = _in_regions(_shifted(shift_b)) if escaped_b else None
        mf_t = _in_regions(_shifted(shift_t)) if escaped_t else None
        self.mb = self.machine(base.fn, escaped=escaped_b, memory_frame=mf_b, calls=base.calls,
                               self_data=base.fn.body.data, own_name=base.fn.name)
        self.mt = self.machine(target.fn, escaped=escaped_t, memory_frame=mf_t, calls=target.calls,
                               self_data=target.fn.body.data, own_name=target.fn.name)
        self.escaped = escaped_b or escaped_t
        from homm3.equiv.sim import translator
        for mach, side, shift in ((self.mb, base, shift_b), (self.mt, target, shift_t)):
            mach.eh_handler_slots = {_shift_k(k + 4, shift) for _o, why, k in side.escapes
                                     if why == 'exception registration'}
            if shift:
                mach.tau = translator(shift)
        self.pairs: dict[int, int] = {}
        self.rpairs: dict[int, int] = {}
        self.maps: dict[tuple, dict] = {}
        self.features: set = set()
        self.covered: set = set()
        self.garbage: dict = {}
        self.offsets: dict = {}      # (b, t) -> {base loc: d} with retail = ours + d

    def run(self):
        b0, t0 = self.b.fn.entry, self.t.fn.entry
        self._pair(b0, t0)
        self.maps[(b0, t0)] = None       # entry: identical entry values
        work = [(b0, t0)]
        done = set()
        while work:
            bp = work.pop(0)
            if bp in done:
                continue
            done.add(bp)
            for succ in self._block(*bp):
                if succ not in done:
                    work.append(succ)

    def _pair(self, b, t):
        if self.pairs.get(b, t) != t or self.rpairs.get(t, b) != b:
            raise Mismatch('cfg', f"block {b:#x} pairs with both {self.pairs.get(b, 0):#x} and {t:#x}",
                           b, t)
        self.pairs[b] = t
        self.rpairs[t] = b

    def _entry_state(self, side: Side, b: int, values: dict, tag, fpuvals) -> State:
        st = State()
        for loc, v in side.entry_carry.get(b, {}).items():
            v = _norm_saved(v)
            if loc[0] == 'r':
                st.regs[loc[1]] = v
            else:
                st.slots[loc] = v
        for loc, v in values.items():
            if loc[0] == 'r':
                st.regs[loc[1]] = v
            elif loc[0] == 'f':
                st.flags[loc[1]] = v
            else:
                st.slots[loc] = v
        st.fpu = list(fpuvals)
        st.pushes = list(side.entry_pushes.get(b, ([], [], {}))[0])
        return st

    def _block(self, b, t):
        mapping = self.maps[(b, t)]
        if mapping is None:
            bvals, tvals = {}, {}
            bst = self._entry_state(self.b, b, {}, None, [])
            tst = self._entry_state(self.t, t, {}, None, [])
            for r in ENTRY_REGS:
                v = mk('in', r) if r not in CALLEE_SAVED else SAVED
                bst.regs.setdefault(r, v)
                tst.regs.setdefault(r, v)
            self.mb.fresh = lambda st, loc: self._entry_fresh(st, loc, 'b')
            self.mt.fresh = lambda st, loc: self._entry_fresh(st, loc, 't')
        else:
            bvals, tvals = {}, {}
            offs = self.offsets.get((b, t), {})
            for lb, lt in mapping.items():
                v = mk('v', b, t, lb)
                bvals[lb] = v
                tvals[lt] = Tm.add(v, const(offs[lb])) if lb in offs else v
            depth = self.b.entry_fpu.get(b, 0)
            fv = [mk('v', b, t, ('x', i)) for i in range(depth)]
            bst = self._entry_state(self.b, b, bvals, None, fv)
            tst = self._entry_state(self.t, t, tvals, None, fv)
            gb, gt = self.garbage.get((b, t), (set(), set()))
            self.mb.fresh = lambda st, loc: self._no_value(st, loc, 'b', gb, b, t)
            self.mt.fresh = lambda st, loc: self._no_value(st, loc, 't', gt, b, t)
        mem0 = mk('mem', b, t)
        bst.mem0 = tst.mem0 = mem0
        bblk, tblk = self.b.blocks[b], self.t.blocks[t]
        bterm = self._exec(self.mb, bst, bblk)
        tterm = self._exec(self.mt, tst, tblk)
        self._compare_effects(bst, tst, b, t)
        succ_pairs = self._compare_terms(bterm, tterm, bst, tst, bblk, tblk)
        out = []
        for sb, stt in succ_pairs:
            bs, ts = bst, tst
            if self._glue(self.b, sb) != self._glue(self.t, stt):
                # a block of register moves on one side only (a join's
                # landing pad) runs as part of this edge
                if self._glue(self.b, sb):
                    bs, sb = self._absorb(self.mb, self.b, bst, sb)
                else:
                    ts, stt = self._absorb(self.mt, self.t, tst, stt)
            self._pair(sb, stt)
            self._edge(bs, ts, sb, stt, bblk, tblk)
            out.append((sb, stt))
        return out

    @staticmethod
    def _glue(side, start):
        """A block with no memory effect or call that ends by falling or
        jumping to one successor."""
        blk = side.blocks.get(start)
        if blk is None or len(blk.succs) != 1 or start == side.fn.entry:
            return False
        for ins in blk.insns:
            if ins.mnem in ('call', 'ret') or ins.mnem in JCC or ins.table:
                return False
            if ins.mnem.startswith(('rep', 'movs', 'stos', 'push', 'pop', 'f')):
                return False
            if ins.ops and isinstance(ins.ops[0], Mem) and ins.mnem not in ('cmp', 'test'):
                return False
        return True

    def _absorb(self, mach, side, st, start):
        st = st.copy()
        blk = side.blocks[start]
        self._exec(mach, st, blk)
        if len(st.effects) != len(st.eff_off):
            raise Inconsistent("absorbed block changed memory")
        self.features.add('landing-pad block absorbed into an edge')
        return st, blk.succs[0]

    def _entry_fresh(self, st, loc, side):
        v = entry_value(loc)
        if loc[0] == 'r' and loc[1] in CALLEE_SAVED:
            v = SAVED
        if loc[0] == 'r':
            st.regs[loc[1]] = v
        elif loc[0] == 'f':
            st.flags[loc[1]] = v
        else:
            if loc[1] <= 0:
                # an uninitialized local: garbage private to this side, so
                # nothing that depends on it can ever compare equal
                v = mk('undef', side, loc)
            st.slots[loc] = v
        return v

    def _no_value(self, st, loc, side, garbage, b, t):
        if loc in garbage:
            v = mk('undef', side, b, t, loc)
            if loc[0] == 'r':
                st.regs[loc[1]] = v
            elif loc[0] == 'f':
                st.flags[loc[1]] = v
            else:
                st.slots[loc] = v
            return v
        raise Mismatch('liveness', f"{loc} live but unmapped at block entry")

    def _exec(self, mach, st, blk):
        term = None
        for ins in blk.insns:
            last = ins is blk.insns[-1]
            self.covered.add((id(mach), ins.off))
            if ins.mnem in JCC:
                if not last:
                    raise Inconsistent(f"conditional branch inside a block at {ins.off:#x}")
                cond = mach.step(st, ins)
                term = ('cond', cond, blk.succs[0], blk.succs[1], ins.off)
                continue
            if ins.mnem == 'jmp':
                r = mach.step(st, ins)
                if ins.table:
                    if not last:
                        raise Inconsistent(f"switch inside a block at {ins.off:#x}")
                    term = ('switch', r, [l.offset for l in ins.table], ins.off)
                elif not ins.targets:
                    term = ('noreturn', ins.off)      # tail transfer, compared as an effect
                elif last:
                    term = ('goto', blk.succs[0], ins.off)
                continue
            if ins.mnem in ('jecxz', 'loop'):
                raise Unsupported(ins.mnem)
            mach.step(st, ins)
            if last:
                if ins.mnem == 'ret':
                    n = ins.ops[0].value if ins.ops else 0
                    term = ('ret', n, ins.off)
                elif ins.noreturn:
                    term = ('noreturn', ins.off)
                elif ins.mnem == 'int3':
                    term = ('noreturn', ins.off)
                else:
                    term = ('goto', blk.succs[0], ins.off)
        return term

    def _compare_effects(self, bst, tst, b, t):
        eb, et = bst.effects, tst.effects
        if len(eb) != len(et):
            nb = sum(e.op == 'call' for e in eb)
            nt = sum(e.op == 'call' for e in et)
            if nb != nt:
                raise Mismatch('call-count', f"{nb} calls against retail's {nt}", b, t)
        # occurrence matching
        pos_t = {}
        for i, e in enumerate(et):
            pos_t.setdefault(e, []).append(i)
        used = {}
        perm = []
        for i, e in enumerate(eb):
            k = used.get(e, 0)
            lst = pos_t.get(e, [])
            if k >= len(lst):
                self._explain_effect(e, eb, et, bst, tst, i)
            perm.append(lst[k])
            used[e] = k + 1
        if len(eb) != len(et):
            j = next(j for j in range(len(et)) if j not in set(perm))
            raise Mismatch('effect', f"retail has an extra effect: {Tm.show(et[j])}",
                           None, tst.eff_off[j], None, et[j])
        if perm != sorted(perm):
            self.features.add('reordering of independent memory effects')
            for i in range(len(eb)):
                for j in range(i + 1, len(eb)):
                    if perm[i] > perm[j] and conflicts(eb[i], eb[j], self.escaped):
                        raise Mismatch('order', f"conflicting effects reordered: "
                                       f"{Tm.show(eb[i])} / {Tm.show(eb[j])}",
                                       bst.eff_off[i], tst.eff_off[perm[i]], eb[i], et[perm[i]])

    def _explain_effect(self, e, eb, et, bst, tst, i):
        boff = bst.eff_off[i]
        # pair the unmatched effects of both sides in order; only a same-shape
        # partner at the same unmatched position explains a difference
        un_b = [x for x in eb if x not in et]
        un_t = [x for x in et if x not in eb]
        cands = []
        if len(un_b) == len(un_t) and len(eb) == len(et):
            cands = [un_t[un_b.index(e)]]
        best = None
        for c in cands:
            diffs = []
            if c.op == e.op and _shape_diff(e, c, diffs):
                best = (c, diffs)
                break
        frame_store = e.op == 'st' and has_frame(e.args[1])
        if best and not frame_store and \
                all(d[0] in ('constant', 'symbol', 'predicate') for d in best[1]):
            c, diffs = best
            toff = tst.eff_off[et.index(c)]
            kinds = sorted({d[0] for d in diffs})
            raise Mismatch('different-' + '+'.join(kinds),
                           f"{e.op}: " + '; '.join(f"{d[0]} {Tm.show(d[1])} vs retail {Tm.show(d[2])}"
                                                   for d in diffs[:4]),
                           boff, toff, e, c)
        c = cands[0] if cands else None
        toff = tst.eff_off[et.index(c)] if c is not None else None
        raise Mismatch('effect', f"no retail counterpart for {Tm.show(e)}"
                       + (f"; nearest {Tm.show(c)}" if c is not None else ''), boff, toff, e, c)

    def _compare_terms(self, bt, tt, bst, tst, bblk, tblk):
        if bt[0] != tt[0]:
            raise Mismatch('cfg', f"block ends differ: {bt[0]} vs retail {tt[0]}", bt[-1], tt[-1])
        kind = bt[0]
        if kind == 'cond':
            pb, pt = bt[1], tt[1]
            if pb is pt:
                return [(bt[2], tt[2]), (bt[3], tt[3])]
            if pb is Tm.pnot(pt):
                self.features.add('branch inversion')
                return [(bt[2], tt[3]), (bt[3], tt[2])]
            for cand in (pt, Tm.pnot(pt)):
                diffs = []
                if _shape_diff(pb, cand, diffs) and diffs and \
                        all(d[0] in ('constant', 'symbol', 'predicate') for d in diffs):
                    raise Mismatch('different-condition',
                                   f"condition {Tm.show(pb)} vs retail {Tm.show(pt)}",
                                   bt[-1], tt[-1], pb, pt)
            fixed = [p for p in (pb, pt) if p is Tm.TRUE or p is Tm.FALSE]
            entry = mk('mem', self.b.fn.entry, self.t.fn.entry)
            if len(fixed) == 1 and _contingent(pt if fixed[0] is pb else pb, entry):
                raise Mismatch('different-condition',
                               f"condition {Tm.show(pb)} vs retail {Tm.show(pt)} (one side "
                               "is constant, the other depends on an unconstrained entry value)",
                               bt[-1], tt[-1], pb, pt)
            raise Mismatch('condition', f"condition {Tm.show(pb)} vs retail {Tm.show(pt)}",
                           bt[-1], tt[-1], pb, pt)
        if kind == 'goto':
            return [(bt[1], tt[1])]
        if kind == 'switch':
            if bt[1] is not tt[1]:
                raise Mismatch('condition', f"switch index {Tm.show(bt[1])} vs retail {Tm.show(tt[1])}",
                               bt[-1], tt[-1], bt[1], tt[1])
            if len(bt[2]) != len(tt[2]):
                raise Mismatch('different-switch', f"jump table of {len(bt[2])} entries vs retail {len(tt[2])}",
                               bt[-1], tt[-1])
            return list(dict.fromkeys(zip(bt[2], tt[2])))
        if kind == 'ret':
            if bt[1] != tt[1]:
                raise Mismatch('different-ret', f"ret {bt[1]} vs retail ret {tt[1]}", bt[-1], tt[-1])
            self._compare_return(bst, tst, bt[-1], tt[-1])
            return []
        if kind == 'noreturn':
            return []
        raise Unsupported(f"terminator {kind}")

    def _compare_return(self, bst, tst, boff, toff):
        ret = self.own.ret
        from homm3.equiv.sim import ret_regs
        regs = ret_regs(self.own)
        for r in regs:
            vb, vt = bst.regs.get(r), tst.regs.get(r)
            if vb is None or vt is None:
                raise Mismatch('liveness', f"return register {r} not set", boff, toff)
            if vb is not vt:
                self._value_mismatch(f"return value in {r}", vb, vt, boff, toff)
        if ret == 'float' or ret is None:
            if len(bst.fpu) != len(tst.fpu):
                raise Mismatch('return', "x87 stack depth at return differs", boff, toff)
            for x, y in zip(bst.fpu, tst.fpu):
                if x is not y:
                    self._value_mismatch("x87 return value", x, y, boff, toff)
        elif bst.fpu or tst.fpu:
            raise Inconsistent("x87 stack not empty at return")

    def _value_mismatch(self, what, vb, vt, boff, toff):
        diffs = []
        if _shape_diff(vb, vt, diffs) and diffs and \
                all(d[0] in ('constant', 'symbol', 'predicate') for d in diffs):
            kinds = sorted({d[0] for d in diffs})
            raise Mismatch('different-' + '+'.join(kinds),
                           f"{what}: " + '; '.join(f"{d[0]} {Tm.show(d[1])} vs retail {Tm.show(d[2])}"
                                                   for d in diffs[:4]), boff, toff, vb, vt)
        raise Mismatch('value', f"{what}: {Tm.show(vb)} vs retail {Tm.show(vt)}", boff, toff, vb, vt)

    def _live(self, side, blk_start):
        carry = side.entry_carry.get(blk_start, {})
        return sorted((l for l in side.live_in.get(blk_start, ()) if l not in carry
                       and l != ('r', 'esp')), key=str)

    def _edge(self, bst, tst, sb, stt, bblk, tblk):
        bl = self._live(self.b, sb)
        tl = self._live(self.t, stt)
        if self.b.entry_fpu.get(sb, 0) != self.t.entry_fpu.get(stt, 0):
            raise Mismatch('x87', "x87 depth differs at a block edge", bblk.insns[-1].off, tblk.insns[-1].off)
        if bst.fpu != tst.fpu:
            raise Mismatch('x87', "x87 stack values differ at a block edge", bblk.insns[-1].off,
                           tblk.insns[-1].off)

        def outval(st, loc, mach):
            if loc[0] == 'r':
                v = st.regs.get(loc[1])
            elif loc[0] == 'f':
                v = st.flags.get(loc[1])
            else:
                v = st.slots.get(loc)
            if v is None:
                v = mach.fresh(st, loc)
            return v

        key = (sb, stt)
        mapping_offset = self.offsets.get(key, {})
        if key in self.maps:
            mapping = self.maps[key]
            if mapping is None:
                raise Mismatch('cfg', "edge back into the entry block", bblk.insns[-1].off, tblk.insns[-1].off)
            for lb, lt in mapping.items():
                vb, vt = outval(bst, lb, self.mb), outval(tst, lt, self.mt)
                d = mapping_offset.get(lb, 0)
                if vb is not (vt if not d else Tm.sub(vt, const(d))):
                    raise Mismatch('value', f"value of {lb} (retail {lt}) entering block {sb:#x}: "
                                   f"{Tm.show(vb)} vs retail {Tm.show(vt)}",
                                   bblk.insns[-1].off, tblk.insns[-1].off, vb, vt)
            return
        mapping = {}
        tvals = {lt: outval(tst, lt, self.mt) for lt in tl}
        gt = {lt for lt, v in tvals.items() if v.op == 'undef'}
        free = set(tl) - gt
        gb = set()
        for lb in bl:
            vb = outval(bst, lb, self.mb)
            if vb.op == 'undef':
                gb.add(lb)        # garbage: left unmapped, private in the successor
                continue
            cands = [lt for lt in tl if lt in free and tvals[lt] is vb]
            offs = {}
            if not cands and vb.op != 'c':
                # an induction value kept at a constant offset (a pointer
                # strength-reduced from the other end): the invariant
                # retail = ours + d is checked on every edge like equality
                for lt in tl:
                    if lt in free and lt[0] == lb[0]:
                        d = Tm.sub(tvals[lt], vb)
                        if d.op == 'c' and d.args[0] and tvals[lt].op != 'c':
                            cands.append(lt)
                            offs[lt] = Tm.signed(d.args[0])
            if not cands:
                same = lb if lb in tvals else None
                raise Mismatch('value', f"live {lb} entering block {sb:#x} holds {Tm.show(vb)}"
                               + (f", retail's holds {Tm.show(tvals[same])}" if same else
                                  ", which no live retail location holds"),
                               bblk.insns[-1].off, tblk.insns[-1].off, vb,
                               tvals[same] if same else None)
            pick = lb if lb in cands else cands[0]
            if pick != lb:
                if lb[0] == 'r':
                    self.features.add('register renaming')
                elif lb[0] == 's':
                    self.features.add('stack-slot bijection')
            mapping[lb] = pick
            if pick in offs:
                self.offsets.setdefault(key, {})[lb] = offs[pick]
                self.features.add('induction value at a constant offset')
            free.discard(pick)
        if free:
            lt = sorted(free, key=str)[0]
            raise Mismatch('value', f"retail reads {lt} entering block {stt:#x} "
                           f"({Tm.show(tvals[lt])}) with no counterpart in ours",
                           bblk.insns[-1].off, tblk.insns[-1].off, None, tvals[lt])
        self.maps[key] = mapping
        self.garbage[key] = (gb, gt)


_MIRROR = {'jl': 'jg', 'jg': 'jl', 'jle': 'jge', 'jge': 'jle', 'jb': 'ja', 'ja': 'jb',
           'jbe': 'jae', 'jae': 'jbe'}
_COMM = ('cmp', 'test', 'add', 'imul', 'and', 'or', 'xor')


def _shape(ins, regs=True, slots=True):
    ops = []
    for o in ins.ops:
        if isinstance(o, Reg) and not regs:
            ops.append('R' + o.part)
        elif isinstance(o, Mem):
            base = 'R' if (o.base and not regs and o.base.fam not in ('esp', 'ebp')) else str(o.base)
            index = 'R' if (o.index and not regs) else str(o.index)
            disp = o.disp
            if o.base and o.base.fam in ('esp', 'ebp') and not slots:
                disp = 'S'
            ops.append(f"m{o.size}[{base}+{index}*{o.scale}+{o.sym}+{disp}]")
        elif isinstance(o, Label):
            ops.append('L')
        else:
            ops.append(str(o))
    return (ins.mnem, tuple(ops))


def _block_features(bi, ti):
    feats = set()
    if [_shape(i) for i in bi] == [_shape(i) for i in ti]:
        return feats
    for regs, slots in ((False, True), (True, False), (False, False)):
        if [_shape(i, regs, slots) for i in bi] == [_shape(i, regs, slots) for i in ti]:
            if not regs:
                feats.add('register renaming')
            if not slots:
                feats.add('stack-slot bijection')
            return feats
    a = [_shape(i, False, False) for i in bi]
    b = [_shape(i, False, False) for i in ti]
    if sorted(a) == sorted(b):
        return {'reordering of independent instructions'}

    def comm(seq):
        out = []
        for m, ops in seq:
            if m in _COMM and len(ops) == 2:
                ops = tuple(sorted(ops))
            out.append((_MIRROR.get(m, m) if m in _MIRROR and False else m, ops))
        return out
    ca, cb = comm(a), comm(b)
    if sorted(ca) == sorted(cb) or sorted((m if m not in _MIRROR else 'jcc', o) for m, o in ca) == \
            sorted((m if m not in _MIRROR else 'jcc', o) for m, o in cb):
        feats.add('commutative operand swap')
        if ca != cb:
            feats.add('reordering of independent instructions')
        return feats
    return {'equivalent instruction selection'}


def _instruction_features(b: Side, t: Side, cmp: Comparison):
    feats = set(cmp.features)
    for bb, tt in cmp.pairs.items():
        feats |= _block_features(b.blocks[bb].insns, t.blocks[tt].insns)
    return sorted(feats)


def _alias(body, aliases, amap=None, demangled=None):
    """Canonical relocation targets: an ICF twin becomes its canonical name; a
    data symbol with a known retail address becomes `D:<rva>` inside its
    object or the absolute `A:<address>` outside it (so a one-past-the-end
    pointer equals the next object's placeholder); two C++
    names that demangle to the same entity become that entity. Returns the
    body and the set of names whose canonical form came from ICF."""
    from dataclasses import replace as _replace
    from homm3.equiv.loader import Reloc, data_rva
    renamed = set()
    rel = {}
    respell = {}
    if demangled and amap is not None:
        by_text = {}
        for n, text in demangled.items():
            if data_rva(n, amap) is not None:
                by_text.setdefault(text, n)
        respell = {n: by_text[text] for n, text in demangled.items()
                   if data_rva(n, amap) is None and text in by_text}
    for site, r in body.relocs.items():
        name, addend = r.symbol, r.addend
        name = respell.get(name, name)
        a = aliases.get(name) if aliases else None
        if a and a != name:
            renamed.add(name)
            name = a
        hit = data_rva(name, amap) if amap is not None and name != '.self' else None
        if hit is not None:
            rva, size = hit
            if size is not None and 0 <= addend < max(size, 1):
                # inside its object: the object (by retail address) keeps its
                # identity for alias analysis whatever its spelling
                name = f"D:{rva:x}"
            else:
                # an address-named placeholder or a pointer outside its object
                # (one past the end): an absolute address with no object identity
                name, addend = f"A:{rva + addend:x}", 0
        elif demangled and name in demangled and r.kind != 0x14:
            name = 'cxx:' + demangled[name]
        rel[site] = Reloc(r.site, r.kind, name, addend)
    return _replace(body, relocs=rel), renamed


def prove(base_body, target_body, name: str, ret_index=None, aliases=None,
          amap=None, known=None, frame=None) -> Verdict:
    """`frame`: our named frame objects as entry-ESP [lo, hi) spans
    (homm3.equiv.frame), bounding our escaped objects; retail's escaped
    objects take the translated extent of the object of ours they meet."""
    Tm.reset()
    from homm3.equiv import sim as _sim
    _sim.RET_INDEX = ret_index or {}
    icf = []
    if aliases or amap is not None:
        names = {r.symbol for bd in (base_body, target_body) for r in bd.relocs.values()}
        bnames = {r.symbol for r in base_body.relocs.values()}
        tnames = {r.symbol for r in target_body.relocs.values()}
        odd = sorted(n for n in (bnames ^ tnames) if n.startswith('?'))
        demangled = Sg.demangle(odd) if odd else {}
        base_body, rb = _alias(base_body, aliases, amap, demangled)
        target_body, rt = _alias(target_body, aliases, amap, demangled)
        bsyms = {r.symbol for r in base_body.relocs.values()}
        tsyms = {r.symbol for r in target_body.relocs.values()}
        icf = sorted(n for n in rb ^ rt if aliases[n] in bsyms & tsyms)
    try:
        fb = decode(base_body)
        ft = decode(target_body)
    except DecodeError as e:
        return Verdict('unknown', where='decode', detail=str(e))
    fb.name = ft.name = name
    own = Sg.of(name)
    names = [i.ops[0].sym for f in (fb, ft) for i in f.insns.values()
             if i.mnem == 'call' and i.ops and isinstance(i.ops[0], Imm) and i.ops[0].sym]
    Sg.prime(names)
    try:
        sb = _settle(fb, 'b', frame)
        typed_b = _typed_regions(sb, frame)
        if frame:
            # a first renaming guess pairs the escaped objects of both sides in
            # the order their addresses escape; the proof checks it, and a
            # failed guess is retried without it
            st0 = _settle(ft, 't', _translate(frame, {}))
            guess = _guess_sigma(sb, st0, frame)
            starts = [guess, {}] if guess else [{}]
        else:
            starts = [{}]
        for n, sigma in enumerate(starts):
            st_ = _settle(ft, 't', _translate(frame, sigma) if frame else None)
            try:
                cmp, sigma = _run(sb, st_, ft, own, sigma, frame)
                st_ = cmp.t
                break
            except Mismatch:
                if n + 1 == len(starts):
                    raise
        assumptions = sorted(set(sb.assumptions) | set(st_.assumptions))
        if typed_b:
            assumptions.append("escaped frame objects bounded by our debug information "
                               "(no access beyond them): " + ', '.join(
                                   f"[{lo:#x},{hi:#x})" for lo, hi in typed_b))
        for tag, side in (('ours', sb), ('retail', st_)):
            if side.regions:
                assumptions.append(f"escaped frame ({tag}): " + ', '.join(
                    f"[{lo:#x},{hi:#x})" for lo, hi in side.regions) + " compared as memory")
        assumptions.extend(sorted(cmp.mb.assumed | cmp.mt.assumed))
        if sigma:
            assumptions.append("escaped frame objects renamed: " + ', '.join(
                f"[{lo:#x},{hi:#x})->{d:+#x}" for (lo, hi), d in sorted(sigma.items())))
    except Mismatch as m:
        verdict = 'different' if m.kind.startswith('different') else 'unknown'
        if verdict == 'different' and known is not None \
                and m.a is not None and m.b is not None:
            diffs = []
            for cand in ((m.b, Tm.pnot(m.b)) if m.kind == 'different-condition' else (m.b,)):
                found = []
                if _shape_diff(m.a, cand, found):
                    diffs += found
            calls = {r.symbol for bd in (base_body, target_body) for r in bd.relocs.values()
                     if r.kind == 0x14}
            unresolved = sorted({n for kind, x, y in diffs if kind == 'symbol'
                                 for n in (x.args[0], y.args[0])
                                 if not _resolved(n, calls, known)})
            if unresolved:
                verdict = 'unknown'
                m.detail += (" (symbol identity unresolved: " + ', '.join(unresolved[:3])
                             + " has no retail address or built body, so it may be the"
                             " same entity under another name)")
        where = f"ours {m.boff:#x}" if m.boff is not None else ''
        if m.toff is not None:
            where += (' / ' if where else '') + f"retail {m.toff:#x}"
        return Verdict(verdict, where=where, detail=f"[{m.kind}] {m.detail}")
    except Unsupported as e:
        return Verdict('unknown', where='model', detail=f"unsupported: {e}")
    except Inconsistent as e:
        return Verdict('unknown', where='model', detail=f"outside the model: {e}")
    except RecursionError:
        return Verdict('unknown', where='model', detail="term depth")
    # every instruction of both sides must have been executed and compared
    for side, mach in ((sb, cmp.mb), (st_, cmp.mt)):
        missing = [i.off for blk in side.blocks.values() for i in blk.insns
                   if (id(mach), i.off) not in cmp.covered]
        counted = sum(len(b.insns) for b in side.blocks.values()) + len(side.fn.forwarded)
        if missing or len(side.fn.insns) != counted:
            return Verdict('unknown', where='coverage',
                           detail=f"instructions not compared: {[hex(x) for x in missing[:4]]}")
    # every block of both sides must be paired
    unb = [b for b in sb.order if b not in cmp.pairs]
    unt = [t for t in st_.order if t not in cmp.rpairs]
    if unb or unt:
        return Verdict('unknown', where='cfg', detail=f"unpaired blocks ours {unb[:3]} retail {unt[:3]}")
    feats = _instruction_features(sb, st_, cmp)
    if icf:
        feats = sorted(set(feats) | {'ICF-identical callee (' + ', '.join(icf) + ')'})
    return Verdict('equivalent', rewrites=feats, assumptions=assumptions)


def _run(sb, st_, ft, own, sigma, frame):
    """Compare, learning the escaped-frame renaming from mismatches that
    only frame offsets explain. Returns the comparison and the renaming."""
    for _attempt in range(12):
        cmp = Comparison(sb, st_, own, sigma)
        try:
            cmp.run()
            return cmp, sigma
        except Mismatch as m:
            learned = _learn_sigma(m, sb, st_, sigma)
            if learned is None:
                raise
            sigma = learned
            if frame:
                st_ = _settle(ft, 't', _translate(frame, sigma))
    raise Mismatch('frame', "escaped frame renaming did not settle")


def _guess_sigma(sb: Side, st_: Side, frame) -> dict:
    """Pair the i-th escaped frame address of ours with retail's i-th (by
    instruction order) and move the typed region of ours that holds it."""
    def order(side):
        seen = []
        for _off, why, k in sorted(side.escapes, key=lambda e: e[0]):
            if why != 'exception registration' and k not in seen:
                seen.append(k)
        return seen
    regions = _disjoint(sb.regions or [])
    sigma = {}
    for kb, kt in zip(order(sb), order(st_)):
        if kb == kt:
            continue
        r = next(((lo, hi) for lo, hi in regions if lo <= kb < hi), None)
        if r is None or _typed_object(kb, frame) is None:
            continue
        d = kt - kb
        if sigma.get(r, d) != d:
            return {}
        sigma[r] = d
    spans = sorted((lo + sigma.get((lo, hi), 0), hi + sigma.get((lo, hi), 0))
                   for lo, hi in regions)
    if any(b0 < a1 for (_a0, a1), (b0, _b1) in zip(spans, spans[1:])):
        return {}
    return sigma


def _learn_sigma(m: Mismatch, sb: Side, st_: Side, sigma: dict):
    """A mismatch explained only by frame offsets inside escaped regions
    extends the base-to-retail frame renaming; None when it is not."""
    if m.a is None or m.b is None or not sb.regions or not st_.regions:
        return None
    diffs = []
    if not _shape_diff(m.a, m.b, diffs) or not diffs:
        return None
    if any(d[0] != 'frame-offset' for d in diffs):
        return None
    new = dict(sigma)
    for _kind, cb, ct in diffs:
        kb, kt = Tm.signed(cb.args[0]), Tm.signed(ct.args[0])
        # escaped objects' addresses are in the separate space on both sides
        if kb >= VSPACE // 2 or kt >= VSPACE // 2:
            return None
        kb, kt = kb - VSPACE, kt - VSPACE
        # kb is already translated by its region's delta
        region = None
        for (lo, hi) in _disjoint(sb.regions):
            d = sigma.get((lo, hi), 0)
            if lo + d <= kb < hi + d:
                region = (lo, hi)
                break
        if region is None or not any(lo <= kt < hi for lo, hi in st_.regions):
            return None
        d = kt - (kb - sigma.get(region, 0))
        if region in new and new[region] != d:
            return None
        new[region] = d
    if new == sigma:
        return None
    # translated base regions must stay disjoint (a renaming, not a merge)
    spans = sorted((lo + new.get((lo, hi), 0), hi + new.get((lo, hi), 0))
                   for lo, hi in _disjoint(sb.regions))
    for (a0, a1), (b0, b1) in zip(spans, spans[1:]):
        if b0 < a1:
            return None
    return new


def _slot_offsets(side: Side) -> set:
    out = set()
    for live in side.live_in.values():
        out |= {l[1] for l in live if l[0] == 's'}
    for carry in side.entry_carry.values():
        out |= {l[1] for l in carry if l[0] == 's'}
    return out


def _disjoint(regions):
    """Regions as maximal disjoint ranges (nested escapes share one object)."""
    out = []
    for lo, hi in sorted(regions):
        if out and lo < out[-1][1]:
            out[-1] = (out[-1][0], max(hi, out[-1][1]))
        else:
            out.append((lo, hi))
    return out


def _in_regions(regions):
    return lambda off: any(lo <= off < hi for lo, hi in regions)


def _regions(side: Side, typed=None):
    """Frame ranges whose addresses escape. An exception registration
    escapes exactly its record (saved ESP, next, handler, state). Another
    escaped object is the union of the typed objects (`typed`: [lo, hi)
    spans from debug information, overlapping where scopes share slots)
    that contain its address; without one it extends at most to the next
    callee-saved register save, exception record or the return address
    above it (a compiler never overlaps a live local with those); an
    escaped argument to the top."""
    eh = []
    others = []
    for _off, why, k in side.escapes:
        if why == 'exception registration':
            eh.append((k - 4, k + 12))
        else:
            others.append(k)
    bounds = sorted(set(side.saves) | {lo for lo, _ in eh} | {0})
    out = list(eh)
    for k in others:
        obj = _typed_object(k, typed) if typed else None
        if obj is not None:
            out.append(obj)
            continue
        if k >= 0:
            out.append((k, ARGS_TOP))
            continue
        hi = next((b for b in bounds if b > k), 0)
        out.append((k, hi))
    return sorted(set(out)) or None


def _typed_regions(side, typed):
    """Our escaped regions that came from typed objects."""
    if not typed or not side.regions:
        return []
    return sorted(r for r in side.regions if r == _typed_object(r[0], typed))


def _translate(spans, sigma):
    """Retail spans: each typed object of ours, moved by the renaming of the
    escaped region of ours that holds it."""
    out = []
    for lo, hi in spans:
        d = next((dd for (a, b), dd in sigma.items() if a <= lo and hi <= b), 0)
        out.append((lo + d, hi + d))
    return out


def _typed_object(k, typed):
    """The union of the typed spans containing k, closed under overlap."""
    hit = [sp for sp in typed if sp[0] <= k < sp[1]]
    if not hit:
        return None
    lo, hi = min(a for a, _ in hit), max(b for _, b in hit)
    grown = True
    while grown:
        grown = False
        for a, b in typed:
            if a < hi and lo < b and (a < lo or b > hi):
                lo, hi = min(lo, a), max(hi, b)
                grown = True
    return lo, hi


def _settle(fn, tag, typed=None):
    regions = None
    for _ in range(4):
        side = analyze(fn, tag, regions)
        new = _regions(side, typed)
        if new is None or (regions and set(new) <= set(regions)):
            return side
        regions = sorted(set(regions or []) | set(new))
    raise Inconsistent("escaped frame regions did not settle")
