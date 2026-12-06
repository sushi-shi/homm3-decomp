"""Symbolic execution of one basic block over value terms.

A `State` holds registers, flag bits, frame slots (non-escaped stack
locations named by their offset from the entry ESP), the x87 stack and the
block's ordered memory effects. Loads become `load(size, addr, mem0, deps)`
where `deps` is the set of earlier same-block effects that may alias, so two
blocks that read the same address under the same aliasing stores read the
same value regardless of how independent stores were scheduled.

Unsupported instructions raise `Unsupported`; the prover turns that into an
`unknown` verdict. Nothing is guessed silently.
"""
from __future__ import annotations

from dataclasses import dataclass, field

from homm3.equiv import term as Tm
from homm3.equiv.term import T, mk, const
from homm3.equiv.x86 import Imm, Insn, Label, Mem, Reg, JCC
from homm3.equiv import sig as Sg

FLAGS = ('CF', 'PF', 'AF', 'ZF', 'SF', 'OF', 'DF')
ARITH = ('CF', 'PF', 'AF', 'ZF', 'SF', 'OF')
CALLEE_SAVED = ('ebx', 'esi', 'edi', 'ebp')
ESP0 = Tm.pin(mk('esp0'))
RET_INDEX: dict = {}        # callee name -> retail `ret N` (set by the prover)
SAVED = Tm.pin(mk('saved'))
GARBAGE = Tm.pin(mk('garbage'))
EH_HANDLER = Tm.pin(mk('eh-handler'))        # a callee-saved register's entry value (cross-side)


class Unsupported(Exception):
    pass


class Inconsistent(Exception):
    """The body itself is outside the model (unbalanced stack, x87 underflow)."""


@dataclass
class CallInfo:
    """Per-call facts settled by the per-side pass."""
    pops: int                 # bytes the callee removes
    args: tuple               # slot keys read as stack arguments
    sig: Sg.Sig
    assumed: str | None = None   # how `pops` was inferred when not from a signature


@dataclass
class State:
    regs: dict = field(default_factory=dict)
    flags: dict = field(default_factory=dict)
    slots: dict = field(default_factory=dict)
    fpu: list = field(default_factory=list)
    effects: list = field(default_factory=list)
    eff_off: list = field(default_factory=list)       # instruction offset per effect
    mem0: T | None = None
    pushes: list = field(default_factory=list)        # live outgoing-argument slots
    fpu_base: int = 0
    since_call: list = field(default_factory=list)    # pushes since the previous call
    reserved: dict = field(default_factory=dict)      # byte -> reserved argument slot
    stored: dict = field(default_factory=dict)        # effect -> value when it shows another

    def copy(self):
        return State(dict(self.regs), dict(self.flags), dict(self.slots), list(self.fpu),
                     list(self.effects), list(self.eff_off), self.mem0, list(self.pushes),
                     self.fpu_base, list(self.since_call), dict(self.reserved),
                     dict(self.stored))


def frame_offset(addr: T):
    """k when addr is exactly esp0 + k, else None."""
    if addr is ESP0:
        return 0
    if addr.op == 'lin':
        c, items = addr.args
        if len(items) == 1 and items[0][0] is ESP0 and items[0][1] == 1:
            return Tm.signed(c)
    return None


def has_frame(t: T, _seen=None) -> bool:
    if t is ESP0:
        return True
    if t.op == 'lin':
        return any(k is ESP0 for k, _ in t.args[1])
    return False


def translator(sigma: dict):
    """tau for a base-side frame renaming: every frame address esp0 + k with
    k inside an escaped region [lo, hi) becomes esp0 + k + delta, rebuilt
    wherever it occurs inside a term."""
    memo = {}

    def shift(c):
        k = Tm.signed(c)
        for (lo, hi), d in sigma.items():
            if lo <= k < hi:
                return k + d
        return k

    def walk(t):
        if not isinstance(t, T):
            return t
        r = memo.get(id(t))
        if r is not None:
            return r
        if t.op == 'lin' and any(k is ESP0 and v == 1 for k, v in t.args[1]):
            c, items = t.args
            rest = [walk(k) if k is not ESP0 else k for k, _ in items]
            r = Tm.add(*(Tm.scale(k, v) for k, (_, v) in zip(rest, items)), const(shift(c)))
        elif t.op in ('c', 'in', 'v', 'sym', 'mem', 'esp0', 'saved'):
            r = t
        else:
            args = tuple(walk(a) if isinstance(a, T) else
                         tuple(walk(x) for x in a) if isinstance(a, tuple) else a
                         for a in t.args)
            r = t if all(x is y for x, y in zip(args, t.args)) else mk(t.op, *args)
        memo[id(t)] = r
        return r
    return walk


def ret_regs(sig) -> tuple:
    """Registers a return hands back for the function's return type."""
    return {'void': (), 'int': ('eax',), 'int64': ('eax', 'edx'), 'float': (),
            'aggregate': ('eax',)}.get(sig.ret, ('eax', 'edx'))


def _constant(v: T) -> bool:
    if v.op in ('c', 'sym'):
        return True
    return v.op == 'lin' and all(k.op == 'sym' for k, _ in v.args[1])


def frame_k(t: T) -> int:
    """The constant frame offset carried by a frame-derived value."""
    if t is ESP0:
        return 0
    if t.op == 'lin':
        return Tm.signed(t.args[0])
    return 0


def addr_parts(addr: T):
    """(base, constant) with base the non-constant part of a linear address."""
    if addr.op == 'c':
        return None, Tm.signed(addr.args[0])
    if addr.op == 'lin':
        c, items = addr.args
        base = items[0][0] if len(items) == 1 and items[0][1] == 1 else mk('lin', 0, items)
        return base, Tm.signed(c)
    return addr, 0


def _syms(base):
    """Symbols that identify an object (absolute `A:` addresses do not)."""
    if base is None:
        return set()
    if base.op == 'sym':
        return {base} if not str(base.args[0]).startswith('A:') else set()
    if base.op == 'lin':
        return {k for k, v in base.args[1] if k.op == 'sym' and v == 1
                and not str(k.args[0]).startswith('A:')}
    return set()


def _absolute(base, c):
    if base is not None and base.op == 'sym' and str(base.args[0]).startswith('A:'):
        return int(base.args[0][2:], 16) + c
    return None


def alias(a1: T, s1: int, a2: T, s2: int, escaped: bool) -> str:
    """'same', 'no' or 'may' for two memory accesses."""
    sp1 = a1.op == 'fs'
    sp2 = a2.op == 'fs'
    if sp1 != sp2:
        return 'no'
    if sp1:
        a1, a2 = a1.args[0], a2.args[0]
    b1, c1 = addr_parts(a1)
    b2, c2 = addr_parts(a2)
    if b1 is b2:
        if c1 == c2 and s1 == s2:
            return 'same'
        if c1 + s1 <= c2 or c2 + s2 <= c1:
            return 'no'
        return 'may'
    x1, x2 = _absolute(b1, c1), _absolute(b2, c2)
    if x1 is not None and x2 is not None:
        if x1 == x2 and s1 == s2:
            return 'same'
        return 'no' if (x1 + s1 <= x2 or x2 + s2 <= x1) else 'may'
    f1, f2 = b1 is ESP0, b2 is ESP0
    y1, y2 = _syms(b1), _syms(b2)
    pure1 = b1 is not None and b1.op == 'sym'
    pure2 = b2 is not None and b2.op == 'sym'
    if (f1 and (pure2 or b2 is None)) or (f2 and (pure1 or b1 is None)):
        return 'no'
    if (f1 or f2) and not escaped:
        return 'no'
    if y1 and y2 and not (y1 & y2) and len(y1) == 1 and len(y2) == 1:
        return 'no'
    if b1 is None and b2 is None:
        return 'no' if (c1 + s1 <= c2 or c2 + s2 <= c1) else ('same' if c1 == c2 and s1 == s2 else 'may')
    return 'may'


def _eff_addr(e: T):
    if e.op == 'st':
        return e.args[1], e.args[0]
    return None


def conflicts(e1: T, e2: T, escaped: bool) -> bool:
    a1, a2 = _eff_addr(e1), _eff_addr(e2)
    if a1 is None or a2 is None:
        return True
    return alias(a1[0], a1[1], a2[0], a2[1], escaped) != 'no'


# --------------------------------------------------------------------------------

CC_BITS = {'e': ('ZF',), 'ne': ('ZF',), 'b': ('CF',), 'ae': ('CF',), 'a': ('CF', 'ZF'),
           'be': ('CF', 'ZF'), 'l': ('SF', 'OF'), 'ge': ('SF', 'OF'),
           'g': ('ZF', 'SF', 'OF'), 'le': ('ZF', 'SF', 'OF'), 's': ('SF',),
           'ns': ('SF',), 'o': ('OF',), 'no': ('OF',), 'p': ('PF',), 'np': ('PF',)}
CC_ALIAS = {'z': 'e', 'nz': 'ne', 'c': 'b', 'nae': 'b', 'nc': 'ae', 'nb': 'ae',
            'nbe': 'a', 'na': 'be', 'nge': 'l', 'nl': 'ge', 'nle': 'g', 'ng': 'le',
            'pe': 'p', 'po': 'np'}


def _cc(name):
    return CC_ALIAS.get(name, name)


def condition(flags, cc: str) -> T:
    """The canonical predicate of condition code cc; flags maps a bit name to
    its value (a dict, or a reader that records the access)."""
    cc = _cc(cc)
    bits = CC_BITS[cc]
    get = flags if callable(flags) else flags.get
    vals = [get(b) for b in bits]
    if any(v is None for v in vals):
        raise Inconsistent(f"flag {bits} read before any write")
    srcs = {v.args[1] if v.op == 'flag' else None for v in vals}
    if len(srcs) == 1 and None not in srcs:
        src = srcs.pop()
        p = _canon_cond(src, cc)
        if p is not None:
            return p
    return mk('cc', cc, *vals)


def _canon_cond(src: T, cc: str):
    kind = src.op
    if kind == 'fsub':
        w, a, b = src.args
        if b.op == 'c' and b.args[0] == 0:
            return _logic_cond(w, a, cc)
        table = {
            'e': lambda: Tm.eq(a, b, w), 'ne': lambda: Tm.ne(a, b, w),
            'b': lambda: Tm.lt(a, b, w, False), 'ae': lambda: Tm.pnot(Tm.lt(a, b, w, False)),
            'a': lambda: Tm.lt(b, a, w, False), 'be': lambda: Tm.pnot(Tm.lt(b, a, w, False)),
            'l': lambda: Tm.lt(a, b, w, True), 'ge': lambda: Tm.pnot(Tm.lt(a, b, w, True)),
            'g': lambda: Tm.lt(b, a, w, True), 'le': lambda: Tm.pnot(Tm.lt(b, a, w, True)),
        }
        f = table.get(cc)
        return f() if f else None
    if kind == 'flogic':
        w, r = src.args
        return _logic_cond(w, r, cc)
    if kind in ('fadd', 'finc', 'fdec', 'fneg'):
        w, r = src.args[0], src.args[-1]
        if cc in ('e', 'ne', 's', 'ns'):
            return {'e': lambda: Tm.eq(r, const(0), w), 'ne': lambda: Tm.ne(r, const(0), w),
                    's': lambda: Tm.lt(r, const(0), w, True),
                    'ns': lambda: Tm.pnot(Tm.lt(r, const(0), w, True))}[cc]()
        if kind == 'fneg' and cc in ('b', 'ae'):
            a = src.args[1]
            return Tm.ne(a, const(0), w) if cc == 'b' else Tm.eq(a, const(0), w)
    return None


def _logic_cond(w, r, cc):
    z = const(0)
    table = {
        'e': lambda: Tm.eq(r, z, w), 'ne': lambda: Tm.ne(r, z, w),
        's': lambda: Tm.lt(r, z, w, True), 'ns': lambda: Tm.pnot(Tm.lt(r, z, w, True)),
        'l': lambda: Tm.lt(r, z, w, True), 'ge': lambda: Tm.pnot(Tm.lt(r, z, w, True)),
        'le': lambda: Tm.pnot(Tm.lt(z, r, w, True)), 'g': lambda: Tm.lt(z, r, w, True),
        'b': lambda: Tm.FALSE, 'ae': lambda: Tm.TRUE,
        'a': lambda: Tm.ne(r, z, w), 'be': lambda: Tm.eq(r, z, w),
        'o': lambda: Tm.FALSE, 'no': lambda: Tm.TRUE,
    }
    f = table.get(cc)
    return f() if f else None


# --------------------------------------------------------------------------------

class Machine:
    """Executes instructions of one side. Hooks let the per-side pass record
    location reads/writes and let the comparison pass supply call facts."""

    def __init__(self, fn, *, escaped: bool = False, memory_frame=None, calls=None,
                 self_data: bytes = b'', record=None, own_name: str = ''):
        self.fn = fn
        self.escaped = escaped
        # frame offsets that live in memory rather than as slot locations
        self.memory_frame = memory_frame or (lambda off: False)
        self.calls = calls if calls is not None else {}
        self.self_data = self_data
        self.record = record          # callable(kind, loc) or None
        self.escapes = []             # (insn offset, why, frame offset)
        self.saves = set()            # frame offsets of callee-saved register saves
        self.calls_seen = False
        self.eh_handler_slots = set()  # frame offsets of exception-handler pointers
        self.assumed = set()
        self.own_name = own_name
        self.cur = None
        self.tau = None               # escaped-frame translation (cross side)
        self.ret_regs = ret_regs(Sg.of(own_name)) if own_name else ('eax', 'edx')

    # ----- location access ---------------------------------------------------
    def _rd(self, st, loc):
        if loc[0] == 's' and loc[2] != 1:
            return Tm.join([self._rd(st, ('s', loc[1] + i, 1)) for i in range(loc[2])])
        if self.record:
            self.record('r', loc)
        kind = loc[0]
        if kind == 'r':
            v = st.regs.get(loc[1])
        elif kind == 'f':
            v = st.flags.get(loc[1])
        else:
            v = st.slots.get(loc)
        if v is None:
            v = self.fresh(st, loc)
        return v

    def fresh(self, st, loc):
        raise Inconsistent(f"location {loc} has no value")

    def _wr(self, st, loc, v):
        if self.tau is not None and loc != ('r', 'esp'):
            # the stack pointer is the frame's own coordinate, never an
            # escaped object's address (it may point into one only as the
            # top of an allocation)
            v = self.tau(v)
        if loc[0] == 's' and loc[2] != 1:
            for i in range(loc[2]):
                self._wr(st, ('s', loc[1] + i, 1), Tm.byte(v, i, loc[2]))
            return
        if self.record:
            self.record('w', loc)
        kind = loc[0]
        if kind == 'r':
            st.regs[loc[1]] = v
        elif kind == 'f':
            st.flags[loc[1]] = v
        else:
            st.slots[loc] = v
            key = st.reserved.pop(loc[1], None) if st.reserved else None
            if key is not None:
                slot = key[:3]
                if slot not in st.pushes:
                    st.pushes.append(slot)
                if key[3] and slot not in st.since_call:
                    st.since_call.append(slot)

    def reg(self, st, r: Reg) -> T:
        v = self._rd(st, ('r', r.fam))
        if r.part == '32':
            return v
        if r.part == '16':
            return Tm.trunc(v, 16)
        if r.part == 'l8':
            return Tm.trunc(v, 8)
        return Tm.high8(v)

    def set_reg(self, st, r: Reg, val: T):
        if r.part == '32':
            if r.fam == 'esp' and frame_offset(val) is None:
                raise Unsupported("ESP set to a non-frame value")
            self._wr(st, ('r', r.fam), val)
            return
        old = self._rd(st, ('r', r.fam))
        lo, w = {'16': (0, 16), 'l8': (0, 8), 'h8': (8, 8)}[r.part]
        self._wr(st, ('r', r.fam), Tm.insert(old, val, lo, w))

    def setflags(self, st, src: T, bits=ARITH, undefined=()):
        for b in bits:
            self._wr(st, ('f', b), mk('flag', b, src))
        for b in undefined:
            self._wr(st, ('f', b), mk('uflag', b, src))

    # ----- addresses and memory ----------------------------------------------
    def address(self, st, m: Mem) -> T:
        parts = []
        if m.base:
            parts.append(self.reg(st, m.base))
        if m.index:
            parts.append(Tm.scale(self.reg(st, m.index), m.scale))
        if m.sym:
            parts.append(mk('sym', m.sym))
        parts.append(const(m.disp))
        a = Tm.add(*parts)
        if self.tau is not None:
            a = self.tau(a)
        if m.seg == 'fs':
            a = mk('fs', a)
        return a

    def _slot(self, a: T, size: int):
        off = frame_offset(a)
        if off is None or self.memory_frame(off):
            return None
        return ('s', off, size)

    def load(self, st, a: T, size: int) -> T:
        loc = self._slot(a, size)
        if loc is not None:
            return self._rd(st, loc)
        if a.op != 'fs' and has_frame(a) and frame_offset(a) is None and not self.escaped:
            self.escapes.append((self.cur.off, 'indexed frame access', frame_k(a)))
        selfv = self._self_load(a, size)
        if selfv is not None:
            return selfv
        deps = []
        for e in reversed(st.effects):
            if e.op == 'st':
                rel = alias(a, size, e.args[1], e.args[0], self.escaped)
                if rel == 'same':
                    if not deps:
                        return st.stored.get(e, e.args[2])
                    deps.append(e)
                    break
                if rel == 'may':
                    deps.append(e)
            else:
                deps.append(e)
        deps = tuple(sorted(set(deps), key=lambda t: t.sk))
        return mk('load', size, a, st.mem0, deps)

    def _self_load(self, a: T, size: int):
        base, c = addr_parts(a)
        if base is None or a.op == 'fs':
            return None
        syms = _syms(base)
        selfsym = mk('sym', '.self')
        if selfsym not in syms:
            return None
        if base is selfsym:
            if not 0 <= c <= len(self.self_data) - size:
                raise Unsupported("constant read outside the body")
            return const(int.from_bytes(self.self_data[c:c + size], 'little'))
        # an indexed table in the function's own bytes: name it by contents
        rest = Tm.sub(Tm.add(base, const(c)), selfsym)
        rb, rc = addr_parts(rest)
        idx = rb
        start = c
        data = self.self_data[start:]
        return mk('tbl', size, data, idx, const(0))

    def store(self, st, a: T, size: int, v: T):
        loc = self._slot(a, size)
        if loc is not None:
            self._wr(st, loc, v)
            return
        if a.op != 'fs' and has_frame(a) and frame_offset(a) is None and not self.escaped:
            self.escapes.append((self.cur.off, 'indexed frame access', frame_k(a)))
        if self.tau is not None:
            v = self.tau(v)
        if has_frame(v) and not (a.op == 'fs'):
            self.escapes.append((self.cur.off, 'frame address stored to memory', frame_k(v)))
        elif has_frame(v):
            self.escapes.append((self.cur.off, 'exception registration', frame_k(v)))
            k = frame_offset(v)
            if k is not None:
                # the registration record (previous handler, handler, state)
                # was pushed as frame, not as a callee's arguments
                rec = {('s', k + i, 4) for i in (0, 4, 8)}
                st.pushes = [p for p in st.pushes if p not in rec]
                st.since_call = [p for p in st.since_call if p not in rec]
        shown = v
        if v.op == 'undef':
            # storing garbage leaves garbage: the effect matches any garbage
            # store to the same place, while a later load still reads this
            # side's private garbage (st.stored keeps the real value)
            shown = GARBAGE
        elif a.op != 'fs' and frame_offset(a) in self.eh_handler_slots and _constant(v):
            # the frame's exception handler stub: assumed equivalent (the
            # exception tables themselves are not compared)
            shown = EH_HANDLER
            self.assumed.add('exception handler stubs assumed equivalent')
        e = mk('st', size, a, shown)
        if shown is not v:
            st.stored[e] = v
        st.effects.append(e)
        st.eff_off.append(self.cur.off)

    # ----- operands -------------------------------------------------------------
    def read(self, st, op, size=None) -> T:
        if isinstance(op, Reg):
            return self.reg(st, op)
        if isinstance(op, Imm):
            if op.sym:
                return Tm.add(mk('sym', op.sym), const(op.value))
            v = op.value
            if size and size < 4:
                v &= Tm.WIDTH_MASK[size * 8]
            return const(v)
        if isinstance(op, Mem):
            return self.load(st, self.address(st, op), op.size)
        raise Unsupported(f"operand {op}")

    def write(self, st, op, v: T):
        if isinstance(op, Reg):
            self.set_reg(st, op, v)
        elif isinstance(op, Mem):
            self.store(st, self.address(st, op), op.size, v)
        else:
            raise Unsupported(f"write to {op}")

    @staticmethod
    def width(op) -> int:
        if isinstance(op, Reg):
            return {'32': 32, '16': 16, 'l8': 8, 'h8': 8}[op.part]
        if isinstance(op, Mem):
            return op.size * 8
        return 32

    # ----- stack ------------------------------------------------------------------
    def esp(self, st) -> int:
        v = self._rd(st, ('r', 'esp'))
        off = frame_offset(v)
        if off is None:
            raise Unsupported("ESP is not a frame address")
        return off

    def _stack_addr(self, off: int) -> T:
        """The address of the stack slot at `off`, renamed as every other
        frame address of this side is (an escaped object's slot moves)."""
        a = Tm.add(ESP0, const(off))
        return self.tau(a) if self.tau is not None else a

    def push(self, st, v: T, arg=True):
        off = self.esp(st) - 4
        self._wr(st, ('r', 'esp'), Tm.add(ESP0, const(off)))
        if has_frame(v):
            self.escapes.append((self.cur.off, 'frame address pushed', frame_k(v)))
        a = self._stack_addr(off)
        if self.memory_frame(frame_offset(a)):
            self.store(st, a, 4, v)
        else:
            self._wr(st, ('s', off, 4), v)
        if not arg and (v is SAVED or v.op == 'in' and v.args[0] in CALLEE_SAVED):
            self.saves.add(off)
        if arg:
            st.pushes.append(('s', off, 4))
            st.since_call.append(('s', off, 4))

    def pop(self, st) -> T:
        off = self.esp(st)
        a = self._stack_addr(off)
        if self.memory_frame(frame_offset(a)):
            v = self.load(st, a, 4)
        else:
            v = self._rd(st, ('s', off, 4))
        self._wr(st, ('r', 'esp'), Tm.add(ESP0, const(off + 4)))
        self._drop_pushes(st)
        return v

    def _drop_pushes(self, st):
        off = self.esp(st)
        if st.reserved:
            st.reserved = {b: k for b, k in st.reserved.items() if b >= off}
        st.pushes = [p for p in st.pushes if p[1] >= off]
        st.since_call = [p for p in st.since_call if p[1] >= off]

    # ----- x87 ----------------------------------------------------------------------
    def fpush(self, st, v):
        if len(st.fpu) >= 8:
            raise Inconsistent("x87 stack overflow")
        st.fpu.append(v)

    def fpop(self, st):
        if not st.fpu:
            raise Inconsistent("x87 stack underflow")
        return st.fpu.pop()

    def fst(self, st, i):
        if i >= len(st.fpu):
            raise Inconsistent("x87 stack underflow")
        return st.fpu[-1 - i]

    def fset(self, st, i, v):
        if i >= len(st.fpu):
            raise Inconsistent("x87 stack underflow")
        st.fpu[-1 - i] = v

    # ----- the instruction set ---------------------------------------------------
    def step(self, st: State, ins: Insn):
        self.cur = ins
        m = ins.mnem
        ops = ins.ops
        h = getattr(self, 'i_' + m.replace(' ', '_'), None)
        if h is not None:
            return h(st, ins, ops)
        if m in JCC:
            return self.cond(st, m[1:])
        if m.startswith('set'):
            return self._setcc(st, ins, ops)
        if m.startswith('cmov'):
            raise Unsupported(m)
        if m.startswith('f'):
            return self._x87(st, ins, ops)
        raise Unsupported(f"instruction {ins.text}")

    def i_nop(self, st, ins, ops):
        pass

    def i_mov(self, st, ins, ops):
        d, s = ops
        if isinstance(d, Mem) and d.seg == 'fs' or isinstance(s, Mem) and s.seg == 'fs':
            pass
        self.write(st, d, self.read(st, s, getattr(d, 'size', None) or self.width(d) // 8))

    def i_movzx(self, st, ins, ops):
        d, s = ops
        self.write(st, d, Tm.zx(self.read(st, s), self.width(s)) if self.width(d) == 32
                   else Tm.trunc(Tm.zx(self.read(st, s), self.width(s)), self.width(d)))

    def i_movsx(self, st, ins, ops):
        d, s = ops
        v = Tm.sx(self.read(st, s), self.width(s))
        self.write(st, d, v if self.width(d) == 32 else Tm.trunc(v, self.width(d)))

    def i_lea(self, st, ins, ops):
        d, s = ops
        a = self.address(st, s)
        if a.op == 'fs':
            raise Unsupported("lea with fs")
        self.set_reg(st, d, Tm.trunc(a, self.width(d)))

    def _arith(self, st, ins, ops, kind):
        d, s = ops
        w = self.width(d)
        a = self.read(st, d)
        b = self.read(st, s, w // 8)
        if kind == 'add':
            r = Tm.trunc(Tm.add(a, b), w)
            src = mk('fadd', w, *sorted((a, b), key=lambda t: t.sk), r)
        elif kind in ('sub', 'cmp'):
            r = Tm.trunc(Tm.sub(a, b), w)
            src = mk('fsub', w, a, b)
        elif kind in ('and', 'test'):
            r = Tm.trunc(Tm.band(a, b), w) if w < 32 else Tm.band(a, b)
            src = mk('flogic', w, r)
        elif kind == 'or':
            r = Tm.bor(a, b)
            src = mk('flogic', w, r)
        elif kind == 'xor':
            r = Tm.bxor(a, b)
            src = mk('flogic', w, r)
        if kind in ('and', 'test', 'or', 'xor'):
            self.setflags(st, src, ('CF', 'PF', 'ZF', 'SF', 'OF'), ('AF',))
        else:
            self.setflags(st, src)
        if kind not in ('cmp', 'test'):
            if d.fam == 'esp' if isinstance(d, Reg) else False:
                before = self.esp(st)
                self.set_reg(st, d, r)
                after = self.esp(st)
                if kind == 'sub' and 0 < before - after <= 16:
                    # reserved outgoing space: an argument once written. After
                    # the prologue (a register save or a call seen) it also
                    # counts toward an indirect callee's popped bytes.
                    arg_space = bool(self.saves) or self.calls_seen
                    for o in range(after, before, 4):
                        for b in range(4):
                            st.reserved[o + b] = ('s', o, 4, arg_space)
                self._drop_pushes(st)
            else:
                self.write(st, d, r)

    def i_add(self, st, ins, ops):
        self._arith(st, ins, ops, 'add')

    def i_sub(self, st, ins, ops):
        self._arith(st, ins, ops, 'sub')

    def i_cmp(self, st, ins, ops):
        self._arith(st, ins, ops, 'cmp')

    def i_and(self, st, ins, ops):
        self._arith(st, ins, ops, 'and')

    def i_or(self, st, ins, ops):
        self._arith(st, ins, ops, 'or')

    def i_xor(self, st, ins, ops):
        self._arith(st, ins, ops, 'xor')

    def i_test(self, st, ins, ops):
        self._arith(st, ins, ops, 'test')

    def _carry(self, st, ins, ops, kind):
        d, s = ops
        w = self.width(d)
        a = self.read(st, d)
        b = self.read(st, s, w // 8)
        cf = self._rd(st, ('f', 'CF'))
        r = mk(kind, w, a, b, cf)
        self.setflags(st, mk('f' + kind, w, a, b, cf))
        self.write(st, d, r)

    def i_adc(self, st, ins, ops):
        self._carry(st, ins, ops, 'adc')

    def i_sbb(self, st, ins, ops):
        d, s = ops
        if isinstance(d, Reg) and isinstance(s, Reg) and d == s:
            cf = self._rd(st, ('f', 'CF'))
            w = self.width(d)
            r = Tm.trunc(Tm.neg(mk('bit', cf)), w)
            self.setflags(st, mk('fsbbself', w, cf))
            self.write(st, d, r)
            return
        self._carry(st, ins, ops, 'sbb')

    def i_inc(self, st, ins, ops):
        d, = ops
        w = self.width(d)
        r = Tm.trunc(Tm.add(self.read(st, d), const(1)), w)
        self.setflags(st, mk('finc', w, r), ('PF', 'AF', 'ZF', 'SF', 'OF'))
        self.write(st, d, r)

    def i_dec(self, st, ins, ops):
        d, = ops
        w = self.width(d)
        r = Tm.trunc(Tm.sub(self.read(st, d), const(1)), w)
        self.setflags(st, mk('fdec', w, r), ('PF', 'AF', 'ZF', 'SF', 'OF'))
        self.write(st, d, r)

    def i_neg(self, st, ins, ops):
        d, = ops
        w = self.width(d)
        a = self.read(st, d)
        r = Tm.trunc(Tm.neg(a), w)
        self.setflags(st, mk('fneg', w, a, r))
        self.write(st, d, r)

    def i_not(self, st, ins, ops):
        d, = ops
        w = self.width(d)
        self.write(st, d, Tm.trunc(Tm.bnot(self.read(st, d)), w))

    def _shift(self, st, ins, ops, kind):
        d = ops[0]
        w = self.width(d)
        a = self.read(st, d)
        if len(ops) == 1:
            n = const(1)
        else:
            n = self.read(st, ops[1], 1)
            if not (isinstance(ops[1], Imm) or ops[1] == Reg('ecx', 'l8')):
                raise Unsupported(f"shift count {ops[1]}")
        if n.op == 'c':
            k = n.args[0] & 31
            if k == 0:
                return          # flags and destination unchanged
            if kind == 'shl' and w == 32:
                r = Tm.scale(a, 1 << k)
            else:
                r = mk(kind, w, a, const(k))
        else:
            r = mk(kind, w, a, n)
        if kind in ('rol', 'ror'):
            self.setflags(st, mk('f' + kind, w, a, n), ('CF',), ('OF',))
        else:
            self.setflags(st, mk('f' + kind, w, a, n, r), ('CF', 'PF', 'ZF', 'SF', 'OF'), ('AF',))
        self.write(st, d, r)

    def i_shl(self, st, ins, ops):
        self._shift(st, ins, ops, 'shl')

    i_sal = i_shl

    def i_shr(self, st, ins, ops):
        self._shift(st, ins, ops, 'shr')

    def i_sar(self, st, ins, ops):
        self._shift(st, ins, ops, 'sar')

    def i_rol(self, st, ins, ops):
        self._shift(st, ins, ops, 'rol')

    def i_ror(self, st, ins, ops):
        self._shift(st, ins, ops, 'ror')

    def i_shld(self, st, ins, ops):
        d, s, n = ops
        a, b, k = self.read(st, d), self.read(st, s), self.read(st, n, 1)
        r = mk('shld', self.width(d), a, b, k)
        self.setflags(st, mk('fshld', a, b, k), ARITH)
        self.write(st, d, r)

    def i_shrd(self, st, ins, ops):
        d, s, n = ops
        a, b, k = self.read(st, d), self.read(st, s), self.read(st, n, 1)
        r = mk('shrd', self.width(d), a, b, k)
        self.setflags(st, mk('fshrd', a, b, k), ARITH)
        self.write(st, d, r)

    def i_imul(self, st, ins, ops):
        if len(ops) == 1:
            s, = ops
            w = self.width(s)
            if w != 32:
                raise Unsupported("narrow one-operand imul")
            a = self._rd(st, ('r', 'eax'))
            b = self.read(st, s)
            x, y = sorted((a, b), key=lambda t: t.sk)
            self.set_reg(st, Reg('eax', '32'), Tm.mul(a, b))
            self.set_reg(st, Reg('edx', '32'), mk('imulhi', x, y))
            self.setflags(st, mk('fimul', x, y), ('CF', 'OF'), ('PF', 'AF', 'ZF', 'SF'))
            return
        if len(ops) == 2:
            d, s = ops
            a, b = self.read(st, d), self.read(st, s)
        else:
            d, s, k = ops
            a, b = self.read(st, s), self.read(st, k)
        w = self.width(d)
        r = Tm.trunc(Tm.mul(a, b), w)
        x, y = sorted((a, b), key=lambda t: t.sk)
        self.setflags(st, mk('fimul', w, x, y), ('CF', 'OF'), ('PF', 'AF', 'ZF', 'SF'))
        self.write(st, d, r)

    def i_mul(self, st, ins, ops):
        s, = ops
        if self.width(s) != 32:
            raise Unsupported("narrow mul")
        a = self._rd(st, ('r', 'eax'))
        b = self.read(st, s)
        x, y = sorted((a, b), key=lambda t: t.sk)
        self.set_reg(st, Reg('eax', '32'), Tm.mul(a, b))
        self.set_reg(st, Reg('edx', '32'), mk('mulhi', x, y))
        self.setflags(st, mk('fmul', x, y), ('CF', 'OF'), ('PF', 'AF', 'ZF', 'SF'))

    def _div(self, st, ins, ops, kind):
        s, = ops
        if self.width(s) != 32:
            raise Unsupported("narrow divide")
        lo = self._rd(st, ('r', 'eax'))
        hi = self._rd(st, ('r', 'edx'))
        d = self.read(st, s)
        self.set_reg(st, Reg('eax', '32'), mk(kind + 'q', hi, lo, d))
        self.set_reg(st, Reg('edx', '32'), mk(kind + 'r', hi, lo, d))
        self.setflags(st, mk('f' + kind, hi, lo, d), (), ARITH)

    def i_idiv(self, st, ins, ops):
        self._div(st, ins, ops, 'idiv')

    def i_div(self, st, ins, ops):
        self._div(st, ins, ops, 'div')

    def i_cdq(self, st, ins, ops):
        a = self._rd(st, ('r', 'eax'))
        self.set_reg(st, Reg('edx', '32'), mk('sign', a))

    def i_cwde(self, st, ins, ops):
        a = self._rd(st, ('r', 'eax'))
        self.set_reg(st, Reg('eax', '32'), Tm.sx(Tm.trunc(a, 16), 16))

    def i_cbw(self, st, ins, ops):
        a = self._rd(st, ('r', 'eax'))
        self.set_reg(st, Reg('eax', '16'), Tm.trunc(Tm.sx(Tm.trunc(a, 8), 8), 16))

    def i_xchg(self, st, ins, ops):
        a, b = ops
        if isinstance(a, Mem) or isinstance(b, Mem):
            raise Unsupported("xchg with memory")
        va, vb = self.read(st, a), self.read(st, b)
        self.write(st, a, vb)
        self.write(st, b, va)

    def cond(self, st, cc):
        return condition(lambda b: self._rd(st, ('f', b)), cc)

    def _setcc(self, st, ins, ops):
        cc = ins.mnem[3:]
        p = self.cond(st, cc)
        self.write(st, ops[0], mk('bool', p))

    def i_push(self, st, ins, ops):
        s, = ops
        v = self.read(st, s, 4)
        if isinstance(s, Imm) and not s.sym and s.value < 0x80 and s.value >= -0x80:
            v = const(s.value)
        self.push(st, v, arg=self.push_is_arg(st, s, v))

    def push_is_arg(self, st, s, v):
        return not (v.op == 'in' and v.args[0] in CALLEE_SAVED) and v is not SAVED

    def i_pop(self, st, ins, ops):
        d, = ops
        v = self.pop(st)
        self.write(st, d, v)

    def i_leave(self, st, ins, ops):
        self.set_reg(st, Reg('esp', '32'), self.reg(st, Reg('ebp', '32')))
        self._drop_pushes(st)
        self.write(st, Reg('ebp', '32'), self.pop(st))

    def i_cld(self, st, ins, ops):
        self._wr(st, ('f', 'DF'), const(0))

    def i_sahf(self, st, ins, ops):
        ah = Tm.high8(self._rd(st, ('r', 'eax')))
        for b in ('SF', 'ZF', 'AF', 'PF', 'CF'):
            self._wr(st, ('f', b), mk('sahf', b, ah))

    def i_wait(self, st, ins, ops):
        pass

    i_fwait = i_wait

    # rep string operations: one opaque memory effect over every input
    def _string(self, st, ins, ops):
        m = ins.mnem
        rep = m.startswith('rep')
        base = m.split()[-1]
        df = st.flags.get('DF')
        ins_in = []
        for r in ('ecx', 'esi', 'edi', 'eax'):
            ins_in.append(self._rd(st, ('r', r)))
        for v in ins_in:
            if has_frame(v):
                self.escapes.append((ins.off, 'string operation on the frame', frame_k(v)))
        deps = tuple(sorted(set(st.effects), key=lambda t: t.sk))
        e = mk('string', m, *ins_in, df if df is not None else mk('df?'), st.mem0, deps)
        writes = base.startswith('movs') or base.startswith('stos')
        if writes:
            st.effects.append(e)
            st.eff_off.append(ins.off)
        for i, r in enumerate(('ecx', 'esi', 'edi')):
            self._wr(st, ('r', r), mk('strout', r, e))
        if base.startswith('scas') or base.startswith('cmps'):
            self.setflags(st, mk('fstring', e))
        if base.startswith('lods'):
            self._wr(st, ('r', 'eax'), mk('strout', 'eax', e))

    def i_call(self, st, ins, ops):
        tgt_op, = ops
        info = self.calls.get(ins.off)
        name = tgt_op.sym if isinstance(tgt_op, Imm) else None
        sig = info.sig if info else Sg.of(name)
        if isinstance(tgt_op, Imm):
            tgt = mk('sym', tgt_op.sym) if tgt_op.sym else const(tgt_op.value)
            if tgt_op.sym and tgt_op.value not in (0, -4):
                tgt = Tm.add(tgt, const(tgt_op.value))
        elif isinstance(tgt_op, Label):
            raise Unsupported("call to a local label")
        else:
            tgt = self.read(st, tgt_op)
        esp = self.esp(st)
        if sig.conv == 'helper-ehprolog':
            # VC6 __EH_prolog: the frame `push ebp; mov ebp, esp; push -1;
            # push eax; push fs:[0]; mov fs:[0], esp` built from the call site
            handler = self._rd(st, ('r', 'eax'))
            old_ebp = self._rd(st, ('r', 'ebp'))
            self.push(st, old_ebp, arg=False)
            self._wr(st, ('r', 'ebp'), Tm.add(ESP0, const(self.esp(st))))
            self.push(st, const(-1), arg=False)
            self.push(st, handler, arg=False)
            prev = self.load(st, mk('fs', const(0)), 4)
            self.push(st, prev, arg=False)
            self.store(st, mk('fs', const(0)), 4, Tm.add(ESP0, const(self.esp(st))))
            self._wr(st, ('r', 'eax'), mk('clob', 'eax', mk('ehprolog', handler)))
            return
        if sig.conv == 'helper-chkstk':
            n = self._rd(st, ('r', 'eax'))
            if n.op != 'c':
                raise Unsupported("variable __chkstk size")
            self._wr(st, ('r', 'esp'), Tm.add(ESP0, const(esp - Tm.signed(n.args[0]))))
            return
        regs = tuple(self._rd(st, ('r', r)) for r in sig.reg_args) \
            if sig.conv not in ('helper-ftol', 'helper-shift') else ()
        if sig.conv == 'helper-shift':
            regs = tuple(self._rd(st, ('r', r)) for r in ('eax', 'edx', 'ecx'))
        fin = ()
        if sig.conv == 'helper-ftol':
            fin = (self.fpop(st),)
        if info is None:
            info = self.call_info(st, ins, sig)
        args = tuple(self.load(st, self._stack_addr(k[1]), k[2]) for k in info.args)
        for v in args + regs:
            if has_frame(v):
                self.escapes.append((ins.off, 'frame address passed to a call', frame_k(v)))
        self.calls_seen = True
        deps = tuple(sorted(set(st.effects), key=lambda t: t.sk))
        e = mk('call', tgt, regs, args, fin, info.pops, st.mem0, deps)
        st.effects.append(e)
        st.eff_off.append(ins.off)
        self._wr(st, ('r', 'esp'), Tm.add(ESP0, const(esp + info.pops)))
        self._drop_pushes(st)
        st.since_call = []
        for k in info.args:
            if k[1] >= esp + info.pops and \
                    not self.memory_frame(frame_offset(self._stack_addr(k[1]))):
                self._wr(st, k, mk('clob', k, e))
        self._wr(st, ('r', 'eax'), mk('ret', 'eax', e))
        self._wr(st, ('r', 'edx'), mk('ret', 'edx', e))
        self._wr(st, ('r', 'ecx'), mk('clob', 'ecx', e))
        for b in FLAGS:
            if b == 'DF':
                continue
            self._wr(st, ('f', b), mk('clob', b, e))
        if sig.ret == 'float':
            self.fpush(st, mk('ret', 'st0', e))

    def call_info(self, st, ins, sig):
        """Callee facts when the per-side pass has not supplied them.

        Pops: the decoded signature, else the callee's own retail `ret N`,
        else (indirect calls) the bytes pushed since the previous call, an
        assumption the per-side pass verifies against every join and return.
        Arguments: exactly the signature's or `ret N`'s bytes, else every live
        outgoing push (a superset, so nothing the callee reads is ignored)."""
        pops = sig.callee_pops
        esp = self.esp(st)
        op = ins.ops[0]
        name = op.sym if isinstance(op, Imm) else None
        retn = RET_INDEX.get(name) if name else None
        if name and name.startswith('__imp_') and retn is None:
            retn = RET_INDEX.get(name[6:])
        assumed = None
        if sig.arg_bytes is not None and not sig.variadic:
            args = tuple(('s', esp + i, 4) for i in range(0, sig.arg_bytes, 4))
        elif retn and sig.conv in ('thiscall', 'stdcall', 'fastcall', None) and not sig.variadic:
            args = tuple(('s', esp + i, 4) for i in range(0, retn, 4))
        else:
            args = tuple(sorted(st.pushes, key=lambda k: k[1]))
        if pops is None and retn is not None:
            pops = retn
        if pops is None:
            pops = sum(k[2] for k in st.pushes if k in st.since_call)
            assumed = 'an indirect callee pops the bytes pushed since the previous call'
        return CallInfo(pops, args, sig, assumed)

    def i_ret(self, st, ins, ops):
        for r in self.ret_regs:
            self._rd(st, ('r', r))

    def i_jmp(self, st, ins, ops):
        if ins.table:
            return self.reg(st, ops[0].index)
        if not ins.targets:
            # a tail transfer: the callee inherits registers, stack and memory
            op = ops[0]
            if isinstance(op, Imm):
                tgt = mk('sym', op.sym) if op.sym else const(op.value)
            else:
                tgt = self.read(st, op)
            regs = tuple(self._rd(st, ('r', r)) for r in ('eax', 'ecx', 'edx'))
            if self.esp(st) != 0:
                raise Unsupported(f"tail jump with a live frame at {ins.off:#x}")
            args = tuple(sorted(((k, v) for k, v in st.slots.items() if k[1] >= 4),
                                key=lambda kv: kv[0][1]))
            deps = tuple(sorted(set(st.effects), key=lambda t: t.sk))
            e = mk('tail', tgt, regs, tuple(v for _k, v in args),
                   tuple(k[1] for k, _v in args), st.mem0, deps)
            st.effects.append(e)
            st.eff_off.append(ins.off)
            return e

    def i_int3(self, st, ins, ops):
        pass

    # x87 ------------------------------------------------------------------------------
    def _x87(self, st, ins, ops):
        m = ins.mnem
        def opv(op):
            if isinstance(op, tuple) and op[0] == 'st':
                return self.fst(st, op[1])
            if isinstance(op, Mem):
                v = self.read(st, op)
                return mk('fload', op.size, v)
            raise Unsupported(f"x87 operand {op}")
        if m in ('fld',):
            src = ops[0]
            if isinstance(src, Mem):
                self.fpush(st, mk('fload', src.size, self.read(st, src)))
            else:
                self.fpush(st, self.fst(st, src[1]))
            return
        if m in ('fild',):
            self.fpush(st, mk('fild', ops[0].size, self.read(st, ops[0])))
            return
        if m == 'fldz':
            self.fpush(st, mk('f0'))
            return
        if m == 'fld1':
            self.fpush(st, mk('f1'))
            return
        if m in ('fst', 'fstp'):
            d = ops[0]
            v = self.fst(st, 0)
            if isinstance(d, Mem):
                self.write(st, d, mk('fstore', d.size, v))
            else:
                self.fset(st, d[1], v)
            if m == 'fstp':
                self.fpop(st)
            return
        if m in ('fist', 'fistp'):
            d = ops[0]
            v = self.fst(st, 0)
            self.write(st, d, mk('fist', d.size, v, st.flags.get('fpucw') or mk('cw?')))
            if m == 'fistp':
                self.fpop(st)
            return
        if m == 'fxch':
            i = ops[0][1] if ops else 1
            a, b = self.fst(st, 0), self.fst(st, i)
            self.fset(st, 0, b)
            self.fset(st, i, a)
            return
        if m in ('fchs', 'fabs', 'fsqrt', 'frndint', 'fsin', 'fcos'):
            self.fset(st, 0, mk(m, self.fst(st, 0)))
            return
        base = m.rstrip('p') if m not in ('fcomp', 'fucomp', 'fcompp', 'fucompp') else m
        arith = {'fadd': 'add', 'fsub': 'sub', 'fsubr': 'subr', 'fmul': 'mul',
                 'fdiv': 'div', 'fdivr': 'divr', 'fiadd': 'add', 'fisub': 'sub',
                 'fisubr': 'subr', 'fimul': 'mul', 'fidiv': 'div', 'fidivr': 'divr'}
        if base in arith or m in arith:
            kind = arith.get(m) or arith[base]
            pop = m.endswith('p') and m not in arith
            if m.startswith('fi'):
                src = mk('fild', ops[0].size, self.read(st, ops[0]))
                di, dv = 0, self.fst(st, 0)
            elif len(ops) == 1:          # memory operand: st0 op= m
                src = opv(ops[0])
                di, dv = 0, self.fst(st, 0)
            elif len(ops) == 2:
                a, b = ops
                di = a[1]
                dv = self.fst(st, a[1])
                src = opv(b)
            else:                        # faddp with no operands: st1 op= st0, pop
                di, dv, src = 1, self.fst(st, 1), self.fst(st, 0)
            if kind == 'subr':
                r = mk('fsub', src, dv)
            elif kind == 'divr':
                r = mk('fdiv', src, dv)
            elif kind in ('add', 'mul'):
                x, y = sorted((dv, src), key=lambda t: t.sk)
                r = mk('f' + kind, x, y)
            else:
                r = mk('f' + kind, dv, src)
            self.fset(st, di, r)
            if pop:
                self.fpop(st)
            return
        if m in ('fcom', 'fcomp', 'fcompp', 'fucom', 'fucomp', 'fucompp', 'ficom', 'ficomp'):
            a = self.fst(st, 0)
            if m.startswith('fi'):
                b = mk('fild', ops[0].size, self.read(st, ops[0]))
            elif ops:
                b = opv(ops[0])
            else:
                b = self.fst(st, 1)
            st.regs['_fsw'] = mk('fcmp', m.startswith('fu'), a, b)
            if m.endswith('pp'):
                self.fpop(st)
                self.fpop(st)
            elif m.endswith('p'):
                self.fpop(st)
            return
        if m == 'fnstsw':
            fsw = st.regs.get('_fsw') or mk('fsw?')
            self.write(st, ops[0], mk('fswval', fsw))
            return
        if m == 'fnstcw':
            self.write(st, ops[0], mk('fpucw', st.flags.get('fpucw') or mk('cw0')))
            return
        if m == 'fldcw':
            st.flags['fpucw'] = self.read(st, ops[0])
            return
        raise Unsupported(f"x87 instruction {ins.text}")

    # string mnemonics as capstone spells them
    def __getattr__(self, name):
        if name.startswith('i_'):
            m = name[2:]
            for p in ('rep_', 'repne_', 'repe_', ''):
                if m.startswith(p) and m[len(p):].rstrip('bwd') in ('movs', 'stos', 'scas', 'cmps', 'lods') \
                        and m[len(p):][:4] in ('movs', 'stos', 'scas', 'cmps', 'lods'):
                    return self._string
        raise AttributeError(name)
