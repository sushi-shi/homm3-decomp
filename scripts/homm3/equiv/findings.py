"""Every behaviour difference of a non-exact function, not only the first.

The prover (`homm3.equiv.prove`) stops at its first unexplained block, so a
function with one benign residue near its entry hides every later logic
difference. The survey here runs the same cross-side block machine but
never stops:

1. **Alignment.** Block pairs are explored from the entries as in the
   proof. A location that no retail location matches at an edge is *lost*:
   it enters the successor as a wildcard on each side, so one difference
   does not cascade into the rest of the function. A block may pair with
   several blocks of the other side (tail merging and duplication). Where
   the two sides' block shapes disagree, the content of the blocks decides:
   a per-side skeleton of every block (its calls, stores, loads and branch
   condition with registers and slots abstracted) gives a similarity, and
   a block that one side has and the other does not is skipped
   (`extra-` / `missing-condition` and its effects). Blocks the walk never
   reached are paired by similarity at the end and compared with every
   entry value lost.
2. **Classification.** Two terms are compared with lost values as
   wildcards. Their leaf differences are classified: a predicate whose
   relation, polarity or signedness changed, a compared constant, a field
   offset in an address, a different shared operand (another variable,
   argument or pointer base), a different global, a callee, a call
   argument, a returned value. A conditional branch whose predicate agrees
   but whose successors' contents pair the other way round is a negated
   test, or `&&`/`||` structure when the mispaired successor is the other
   test. Effects (calls and stores) one side has and the other lacks are
   `missing-` / `extra-`. Compiler noise (register and slot permutation,
   scheduling, commuted operands, block order, folded reloads, frame layout)
   never produces a finding: it is absorbed by the term canonical form, the
   bijection and the wildcards, exactly as in the proof.

A finding is a lead for a source review, never a verdict: the survey runs
past differences the proof could not explain, and its alignment is a
heuristic where the proof's is checked. Each finding records how its block
pair was reached (`aligned`: by the proof's own pairing; `resync`: after a
skipped block or a content-chosen successor pairing; `unpaired`: blocks
paired only by similarity), and the function rank weighs both.
"""
from __future__ import annotations

import heapq
import math
from collections import Counter
from dataclasses import dataclass, field

from homm3.equiv import prove as P
from homm3.equiv import sig as Sg
from homm3.equiv import term as Tm
from homm3.equiv.sim import (CALLEE_SAVED, ESP0, SAVED, Inconsistent, Unsupported,
                             addr_parts, has_frame)
from homm3.equiv.term import T, mk
from homm3.equiv.x86 import Imm, JCC, DecodeError, decode

# ------------------------------------------------------------------------------
# finding classes

#: Classes that indicate a logic difference, with their ranking weight.
SEMANTIC = {
    'and-or-structure': 6.0,      # a branch skips where the other side falls into the next test
    'negated-test': 5.0,          # same predicate, successors the other way round
    'comparison': 5.0,            # relation changed (< vs <=, reversed, == vs <)
    'signedness': 4.0,            # signed vs unsigned compare, sign vs zero extension
    'compare-constant': 4.0,      # a compared constant differs
    'global': 3.0,                # another global object
    'field': 3.0,                 # another field / offset off the same base
    'call-target': 3.0,           # another callee
    'extra-condition': 2.5,       # a test only ours has
    'missing-condition': 2.5,     # a test only retail has
    'operand': 2.0,               # another variable, argument or pointer base
    'call-argument': 2.0,         # a call argument differs (constant or operand)
    'constant': 2.5,              # a stored, returned or carried constant differs
    'return-value': 2.0,          # the returned value differs
    'width': 1.5,                 # an access or truncation of another width
    'switch': 2.0,                # jump table of another size
    'extra-store': 1.5,
    'missing-store': 1.5,
    'extra-call': 1.0,
    'missing-call': 1.0,
}
#: How a block pair was reached, and how much a finding there counts.
CONFIDENCE = {'aligned': 1.0, 'resync': 0.6, 'unpaired': 0.3}

DESCRIPTION = {
    'and-or-structure': '&&/|| structure: one side branches past the next test where the other falls into it',
    'negated-test': 'the same test with its outcomes swapped (a negated condition)',
    'comparison': 'inverted or changed comparison',
    'signedness': 'signed versus unsigned compare or extension',
    'compare-constant': 'a compared constant differs',
    'global': 'another global object',
    'field': 'another field or offset of the same base',
    'call-target': 'another callee',
    'extra-condition': 'a condition only ours tests',
    'missing-condition': 'a condition only retail tests',
    'operand': 'another operand (variable, argument, pointer base or cell)',
    'call-argument': 'a call argument differs',
    'constant': 'a constant differs',
    'return-value': 'the returned value differs',
    'width': 'an access of another width',
    'switch': 'a jump table of another size',
    'extra-store': 'a store only ours makes',
    'missing-store': 'a store only retail makes',
    'extra-call': 'a call only ours makes',
    'missing-call': 'a call only retail makes',
}

# similarity thresholds (block skeleton Dice coefficients, 0..1)
LOW = 0.35          # a successor pair below this is a resynchronization candidate
HIGH = 0.6          # an alternative pair must reach this
MARGIN = 0.3        # and beat the pair it replaces by this much
#: A pair of terms whose differences cost more than this is not one
#: operation with a changed operand but two different operations.
COST_LIMIT = 4.0


@dataclass
class Finding:
    cls: str
    conf: str                 # aligned | resync | unpaired
    boff: int | None          # our instruction offset
    toff: int | None          # retail instruction offset
    detail: str
    bctx: str = ''
    tctx: str = ''

    @property
    def weight(self) -> float:
        return SEMANTIC.get(self.cls, 1.0) * CONFIDENCE.get(self.conf, 0.3)


@dataclass
class Survey:
    status: str                       # equivalent | surveyed | model
    findings: list = field(default_factory=list)
    note: str = ''
    pairs: int = 0                    # block pairs compared
    blocks: tuple = (0, 0)            # blocks per side

    @property
    def score(self) -> float:
        return rank_score(self.findings)


def rank_score(findings) -> float:
    """Likelihood that a function carries a real logic difference.

    Per class, the strongest finding counts fully and repeats add
    logarithmically (a misalignment repeats one difference many times). A
    function with very many findings has probably lost its alignment, so the
    sum is damped by their number."""
    best: dict[str, list] = {}
    for f in findings:
        best.setdefault(f.cls, []).append(f.weight)
    s = 0.0
    for ws in best.values():
        ws.sort(reverse=True)
        s += ws[0] + 0.5 * math.log2(len(ws)) * (sum(ws) / len(ws))
    n = len(findings)
    return round(s / math.sqrt(1 + max(0, n - 8) / 8), 3)


# ------------------------------------------------------------------------------
# term comparison with wildcards

LEAF_OPS = ('v', 'in', 'undef', 'clob', 'saved', 'mem', 'esp0', 'garbage', 'eh-handler')


def _lost(t) -> bool:
    """A wildcard: a lost value, or bytes of a slot one of which is lost."""
    if not isinstance(t, T):
        return False
    if t.op in ('lost', 'undef', 'garbage'):
        return True
    if t.op == 'join':
        return any(_lost(x) for x in t.args[0]) if t.args and isinstance(t.args[0], tuple) \
            else any(_lost(x) for x in t.args)
    if t.op in ('byte', 'trunc', 'hi8') and t.args:
        return _lost(t.args[0])
    return False


def _size(t: T, memo: dict, cap=24) -> int:
    r = memo.get(id(t))
    if r is not None:
        return r
    n = 1
    for a in t.args:
        if n >= cap:
            break
        if isinstance(a, T):
            n += _size(a, memo, cap)
        elif isinstance(a, tuple):
            for x in a:
                if isinstance(x, tuple) and x and isinstance(x[0], T):
                    x = x[0]            # a linear form's (term, coefficient)
                if isinstance(x, T):
                    n += _size(x, memo, cap)
    n = min(n, cap)
    memo[id(t)] = n
    return n


class Diff:
    """Compare two terms: lost values are wildcards. `diffs` gets
    (kind, ours, retail, ctx) leaves; `cost` grows with their number and
    size."""

    def __init__(self):
        self.sizes = {}

    def __call__(self, a: T, b: T, ctx='value'):
        self.diffs = []
        self.cost = 0.0
        self.agree = 0
        self._seen = {}
        ok = self._c(a, b, ctx, 0)
        return ok, self.cost, self.diffs

    def credible(self) -> bool:
        """The last comparison matched enough structure outside its
        wildcards for its differences to mean something: two unrelated
        terms whose agreement is only lost values are no evidence."""
        real = [d for d in self.diffs if d[0] != 'frame-offset']
        if any(d[0] == 'constant-test' for d in real):
            return True
        if real and all(d[3] == 'callee' for d in real):
            return True
        return self.agree >= 1 + len(real)

    def _leaf(self, kind, a, b, ctx, cost=1.0):
        self.diffs.append((kind, a, b, ctx))
        self.cost += cost

    def _c(self, a, b, ctx, depth) -> bool:
        if a is b:
            if not _lost(a):
                self.agree += min(_size(a, self.sizes), 4)
            return True
        if _lost(a) or _lost(b):
            return True
        if depth > 40 or self.cost > 2 * COST_LIMIT:
            self.cost += COST_LIMIT
            return False
        key = (id(a), id(b), ctx)
        if key in self._seen:
            return self._seen[key]
        self._seen[key] = True
        xa, xb = _absolute_of(a), _absolute_of(b)
        if xa is not None and xa == xb:
            # an object by retail address plus an offset, and the bare
            # address it reaches (one past an object, or a placeholder)
            self.agree += 1
            self._seen[key] = True
            return True
        if a.op == b.op:
            self.agree += 1
        if a.op == b.op == 'tbl':
            # a jump-table index read from each side's own bytes: the bytes
            # run on into the body, so only the size and the index compare
            r = self._c(a.args[2], b.args[2], ctx, depth + 1)
            self._seen[key] = r
            return r
        r = self._c1(a, b, ctx, depth)
        self._seen[key] = r
        return r

    def _operand(self, a, b, ctx):
        sa = _size(a, self.sizes)
        sb = _size(b, self.sizes)
        self._leaf('operand', a, b, ctx, 1.0 + (min(sa, sb) - 1) / 3.0)
        return True

    def _c1(self, a: T, b: T, ctx, depth) -> bool:
        oa, ob = a.op, b.op
        if oa == 'c' and ob == 'c':
            self._leaf('constant', a, b, ctx)
            return True
        if oa == 'sym' and ob == 'sym':
            if not same_entity(a.args[0], b.args[0]):
                self._leaf('symbol', a, b, ctx)
            return True
        if oa in P.PREDICATES or ob in P.PREDICATES or a in (Tm.TRUE, Tm.FALSE) \
                or b in (Tm.TRUE, Tm.FALSE):
            return self._pred(a, b, depth)
        if oa in ('zx', 'sx') and ob in ('zx', 'sx'):
            if oa != ob:
                self._leaf('signedness', a, b, ctx)
            if a.args[1] != b.args[1]:
                self._leaf('width', a, b, ctx)
            return self._c(a.args[0], b.args[0], ctx, depth + 1)
        if oa == 'load' and ob == 'load':
            if a.args[0] != b.args[0]:
                self._leaf('width', a, b, ctx)
            return self._c(a.args[1], b.args[1], 'addr', depth + 1)
        if oa in ('call', 'tail') and ob in ('call', 'tail'):
            return self._call(a, b, depth)
        if oa == 'clob' and ob == 'clob':
            if a.args[0] != b.args[0]:
                return self._operand(a, b, ctx)
            return self._c(a.args[1], b.args[1], ctx, depth + 1)
        if oa == 'st' and ob == 'st':
            if a.args[0] != b.args[0]:
                self._leaf('width', a, b, 'value')
            ok1 = self._c(a.args[1], b.args[1], 'addr', depth + 1)
            ok2 = self._c(a.args[2], b.args[2], 'value', depth + 1)
            return ok1 and ok2
        if oa == 'lin' and ob == 'lin':
            return self._lin(a, b, ctx, depth)
        if oa == 'lin' or ob == 'lin':
            # base + k against a bare base: an offset of zero on one side
            la = a if oa == 'lin' else mk('lin', 0, ((a, 1),))
            lb = b if ob == 'lin' else mk('lin', 0, ((b, 1),))
            if len(la.args[1]) == len(lb.args[1]):
                return self._lin(la, lb, ctx, depth)
            return self._operand(a, b, ctx)
        if oa == 'trunc' and ob == 'trunc':
            if a.args[1] != b.args[1]:
                self._leaf('width', a, b, ctx)
            return self._c(a.args[0], b.args[0], ctx, depth + 1)
        if oa in LEAF_OPS or ob in LEAF_OPS or oa != ob or len(a.args) != len(b.args):
            return self._operand(a, b, ctx)
        if oa in ('mul', 'and', 'or', 'xor'):
            return self._bag(a, b, list(a.args), list(b.args), ctx, depth)
        ok = True
        for x, y in zip(a.args, b.args):
            if isinstance(x, T) and isinstance(y, T):
                ok &= self._c(x, y, ctx, depth + 1)
            elif isinstance(x, tuple) and isinstance(y, tuple):
                if _deps(x) or _deps(y):
                    continue        # earlier effects a read depends on: order, not value
                if len(x) != len(y):
                    return self._operand(a, b, ctx)
                for p, q in zip(x, y):
                    if isinstance(p, T) and isinstance(q, T):
                        ok &= self._c(p, q, ctx, depth + 1)
                    elif p != q:
                        return self._operand(a, b, ctx)
            elif x != y:
                if isinstance(x, int) and isinstance(y, int) and oa in ('trunc', 'byte', 'hi8'):
                    self._leaf('width', a, b, ctx)
                else:
                    return self._operand(a, b, ctx)
        return ok

    def _call(self, a, b, depth) -> bool:
        ok = self._c(a.args[0], b.args[0], 'callee', depth + 1)
        for x, y in ((a.args[1], b.args[1]), (a.args[2], b.args[2])):
            if len(x) != len(y):
                self._leaf('operand', a, b, 'arg', 2.0)
                continue
            for p, q in zip(x, y):
                ok &= self._c(p, q, 'arg', depth + 1)
        return ok

    def _lin(self, a, b, ctx, depth) -> bool:
        ca, ia = a.args
        cb, ib = b.args
        pa, pb = _address_item(ia), _address_item(ib)
        if pa is not None and pb is not None:
            # an object by retail address plus the constant against a bare
            # address: compare the addresses they reach, then the rest
            (xa, ka), (xb, kb) = pa, pb
            if (xa + ca) & 0xFFFFFFFF == (xb + cb) & 0xFFFFFFFF:
                self.agree += 1
            else:
                self._leaf('symbol', ka, kb, ctx)
            ra = tuple(it for it in ia if it[0] is not ka)
            rb = tuple(it for it in ib if it[0] is not kb)
            if not ra and not rb:
                return True
            return self._lin(mk('lin', 0, ra), mk('lin', 0, rb), ctx, depth + 1)
        frame = any(k is ESP0 for k, _ in ia) or any(k is ESP0 for k, _ in ib)
        if ca != cb:
            self._leaf('frame-offset' if frame else 'constant', Tm.const(ca), Tm.const(cb),
                       'addr' if ctx == 'addr' else ctx, 0.0 if frame else 1.0)
        ra, rb = list(ia), list(ib)
        # identical items, then items equal up to wildcards
        for x in list(ra):
            if x in rb:
                ra.remove(x)
                rb.remove(x)
        for x in list(ra):
            for y in rb:
                if x[1] == y[1] and self._quiet(x[0], y[0]):
                    ra.remove(x)
                    rb.remove(y)
                    break
        if len(ra) != len(rb):
            if not ra or not rb:
                extra = ra or rb
                self._leaf('operand', a, b, ctx, 1.0 + len(extra))
                return True
            return self._operand(a, b, ctx)
        ra.sort(key=lambda kv: (_skel_key(kv[0]), kv[1]))
        rb.sort(key=lambda kv: (_skel_key(kv[0]), kv[1]))
        ok = True
        for (ka, va), (kb, vb) in zip(ra, rb):
            if va != vb:
                self._leaf('constant', Tm.const(va), Tm.const(vb), 'scale' if ctx == 'addr' else ctx)
            ok &= self._c(ka, kb, ctx, depth + 1)
        return ok

    def _bag(self, a, b, ra, rb, ctx, depth) -> bool:
        """Operands of a commutative operation, paired regardless of order:
        identical ones, then equal up to wildcards, then by shape."""
        for x in list(ra):
            if x in rb:
                ra.remove(x)
                rb.remove(x)
        for x in list(ra):
            for y in rb:
                if self._quiet(x, y):
                    ra.remove(x)
                    rb.remove(y)
                    break
        ra.sort(key=_skel_key)
        rb.sort(key=_skel_key)
        ok = True
        for x, y in zip(ra, rb):
            ok &= self._c(x, y, ctx, depth + 1)
        return ok

    def _quiet(self, a, b) -> bool:
        """a and b equal up to wildcards (no difference at all)."""
        saved = self.diffs, self.cost, dict(self._seen), self.agree
        self.diffs, self.cost = [], 0.0
        ok = self._c(a, b, 'value', 0) and not self.diffs
        self.diffs, self.cost, self._seen, self.agree = saved
        return ok

    def _pred(self, a, b, depth) -> bool:
        if a in (Tm.TRUE, Tm.FALSE) or b in (Tm.TRUE, Tm.FALSE):
            self._leaf('constant-test', a, b, 'cond', 2.0)
            return True
        na, ia = (True, a.args[0]) if a.op == 'not' else (False, a)
        nb, ib = (True, b.args[0]) if b.op == 'not' else (False, b)
        if ia.op not in P.PREDICATES or ib.op not in P.PREDICATES:
            return self._operand(a, b, 'cond')
        if ia.op in ('lts', 'ltu') and ib.op in ('lts', 'ltu'):
            wa, xa, ya = ia.args
            wb, xb, yb = ib.args
            if wa != wb:
                self._leaf('width', a, b, 'cond')
            if ia.op != ib.op:
                self._leaf('signedness', a, b, 'cond')
            straight = self._probe(xa, xb, ya, yb)
            crossed = self._probe(xa, yb, ya, xb)
            if crossed < straight:
                # the operands trade places: < against > or <= against >=
                # (with the polarity: < against >= is the same relation)
                self._leaf('crossed', a, b, 'cond')
                return self._c(xa, yb, 'cond', depth + 1) & self._c(ya, xb, 'cond', depth + 1)
            if na != nb:
                self._leaf('negated', a, b, 'cond')
            return self._c(xa, xb, 'cond', depth + 1) & self._c(ya, yb, 'cond', depth + 1)
        if ia.op == ib.op == 'eq0':
            # d == 0 and -d == 0 are one equality: its sign is picked by
            # structural key, which a differing operand can flip
            if na != nb:
                self._leaf('negated', a, b, 'cond')
            da, db = ia.args[0], ib.args[0]
            if self._probe(da, db, Tm.const(0), Tm.const(0)) > \
                    self._probe(da, Tm.neg(db), Tm.const(0), Tm.const(0)):
                db = Tm.neg(db)
            return self._c(da, db, 'cond', depth + 1)
        if ia.op == ib.op:
            if na != nb:
                self._leaf('negated', a, b, 'cond')
            ok = True
            for x, y in zip(ia.args, ib.args):
                if isinstance(x, T) and isinstance(y, T):
                    ok &= self._c(x, y, 'cond', depth + 1)
                elif x != y:
                    self._leaf('width', a, b, 'cond')
            return ok
        # equality against an ordered compare
        self._leaf('relation', a, b, 'cond')
        oa = _pred_operands(ia)
        ob = _pred_operands(ib)
        if len(oa) == len(ob):
            ok = True
            for x, y in zip(oa, ob):
                ok &= self._c(x, y, 'cond', depth + 1)
            return ok
        return True

    def _probe(self, xa, xb, ya, yb) -> float:
        saved = self.diffs, self.cost, dict(self._seen), self.agree
        self.diffs, self.cost = [], 0.0
        self._c(xa, xb, 'cond', 0)
        self._c(ya, yb, 'cond', 0)
        c = self.cost
        self.diffs, self.cost, self._seen, self.agree = saved
        return c


def _deps(xs) -> bool:
    return any(isinstance(x, T) and x.op in ('st', 'call', 'tail') for x in xs)


def _entity_key(name: str) -> str | None:
    """An address-free key for a function or object name: `?f@C@@...`
    gives `cf`, a retail label `C_f` gives `cf`."""
    import re
    name = str(name)
    if name.startswith(('D:', 'A:', '?', '$', '.')) is False and re.fullmatch(r'[A-Za-z_]\w*', name):
        return re.sub(r'[^0-9a-z]', '', name.lower())
    m = re.match(r'\?([A-Za-z_]\w*)@([A-Za-z_]\w*)@@', name)
    if m:
        return re.sub(r'[^0-9a-z]', '', (m.group(2) + m.group(1)).lower())
    m = re.match(r'\?([A-Za-z_]\w*)@@', name)
    if m:
        return re.sub(r'[^0-9a-z]', '', m.group(1).lower())
    return None


def _address_item(items):
    """(address, term) of the single retail-address symbol among a linear
    form's items with coefficient 1, else None."""
    hits = [(k, v) for k, v in items if k.op == 'sym' and v == 1 and
            _address(k.args[0]) is not None]
    if len(hits) != 1:
        return None
    return _address(hits[0][0].args[0]), hits[0][0]


def _absolute_of(t) -> int | None:
    """The retail address a symbol (plus a constant) names, if any."""
    if not isinstance(t, T):
        return None
    if t.op == 'sym':
        return _address(t.args[0])
    if t.op == 'lin':
        c, items = t.args
        if len(items) == 1 and items[0][1] == 1 and items[0][0].op == 'sym':
            x = _address(items[0][0].args[0])
            return None if x is None else (x + c) & 0xFFFFFFFF
    return None


def _address(name) -> int | None:
    name = str(name)
    if name.startswith(('D:', 'A:')):
        try:
            return int(name[2:], 16)
        except ValueError:
            return None
    return None


def same_entity(x: str, y: str) -> bool:
    """Two spellings of one function: a mangled name and the retail label
    built from its scope and name (`?f@C@@QAEXXZ` and `C_f`)."""
    if x == y:
        return True
    ax, ay = _address(x), _address(y)
    if ax is not None and ay is not None:
        return ax == ay         # an object by retail address and its bare address
    if str(x).startswith('?') == str(y).startswith('?'):
        return False
    kx, ky = _entity_key(x), _entity_key(y)
    return kx is not None and kx == ky


def _pred_operands(p: T):
    if p.op in ('lts', 'ltu'):
        return [p.args[1], p.args[2]]
    if p.op == 'eq':
        return [p.args[1], p.args[2]]
    if p.op == 'eq0':
        d = p.args[0]
        c, items = Tm._lin_parts(d)
        if len(items) == 2:
            (x, _), (y, _) = items.items()
            return [x, y]
        if len(items) == 1:
            (x, _), = items.items()
            return [x, Tm.const(c)]
        return [d]
    return list(a for a in p.args if isinstance(a, T))


def classify(kind: str, ctx: str, a=None, b=None) -> str | None:
    """The finding class of one leaf difference; None for layout noise."""
    if kind == 'frame-offset':
        return None
    if kind == 'negated':
        return 'negated-test'
    if kind in ('relation', 'crossed'):
        return 'comparison'
    if kind in ('signedness', 'width'):
        return kind
    if kind == 'constant-test':
        return 'signedness' if _extension_test(a, b) else 'compare-constant'
    if kind == 'constant':
        return {'addr': 'field', 'scale': 'field', 'cond': 'compare-constant',
                'arg': 'call-argument', 'callee': 'call-target',
                'ret': 'return-value'}.get(ctx, 'constant')
    if kind == 'symbol':
        return 'call-target' if ctx == 'callee' else 'global'
    if kind == 'operand':
        return {'arg': 'call-argument', 'callee': 'call-target',
                'ret': 'return-value'}.get(ctx, 'operand')
    return 'operand'


def _extension_test(a, b) -> bool:
    """One side's test is constant and the other is a narrow equality with
    a constant whose top bit is set: the other side extended the narrow
    value with the other signedness (`movsx; cmp r,-1` folds to false after
    `movzx`)."""
    p = b if a in (Tm.TRUE, Tm.FALSE) else a
    if p.op == 'not':
        p = p.args[0]
    if p.op != 'eq':
        return False
    w, x, y = p.args
    k = x if x.op == 'c' else y if y.op == 'c' else None
    return k is not None and w in (8, 16) and k.args[0] >> (w - 1) & 1


# ------------------------------------------------------------------------------
# skeletons and block similarity

def skel(t, depth=3):
    """A register- and slot-free shape of a term: non-constant leaves are
    `?`, load dependences and memory versions are dropped."""
    if not isinstance(t, T):
        return t
    op = t.op
    if op == 'c':
        return ('c', t.args[0])
    if op == 'sym':
        return ('sym', t.args[0])
    if op in LEAF_OPS or op == 'lost' or depth <= 0:
        return '?'
    if op == 'load':
        return ('load', t.args[0], skel(t.args[1], depth - 1))
    if op in ('call', 'tail'):
        return (op, skel(t.args[0], 1), tuple(skel(x, depth - 1) for x in t.args[2]))
    if op == 'lin':
        c, items = t.args
        frame = any(k is ESP0 for k, _ in items)
        return ('lin', 'F' if frame else c,
                tuple(sorted((repr(skel(k, depth - 1)), v) for k, v in items)))
    if op == 'not':
        return skel(t.args[0], depth)
    out = [op]
    for a in t.args:
        if isinstance(a, T):
            out.append(skel(a, depth - 1))
        elif isinstance(a, tuple):
            out.append(tuple(skel(x, depth - 1) for x in a))
        elif isinstance(a, (int, str)):
            out.append(a)
    if op in ('lts', 'ltu', 'eq'):
        out[2:] = sorted(out[2:], key=repr)
    return tuple(out)


def _skel_key(t) -> str:
    return repr(skel(t, 2))


def dice(a: Counter, b: Counter) -> float:
    na, nb = sum(a.values()), sum(b.values())
    if not na and not nb:
        return 1.0
    return 2.0 * sum((a & b).values()) / (na + nb)


@dataclass
class Summary:
    effects: list
    eff_off: list
    term: tuple | None
    loads: list
    feats: Counter
    error: str = ''


def _features(effects, term, loads) -> Counter:
    c = Counter()
    for e in effects:
        if e.op in ('call', 'tail'):
            c[('call', repr(skel(e.args[0], 1)))] += 3
            c[('callargs', repr(skel(e, 2)))] += 1
        elif e.op == 'st' and not has_frame(e.args[1]):
            c[('st', repr(skel(e, 3)))] += 2
    if term is None:
        c[('term', 'none')] += 1
    else:
        c[('term', term[0])] += 1
        if term[0] == 'cond':
            p = term[1]
            c[('cond', repr(skel(p, 3)))] += 2
            for k in _consts(p):
                c[('k', k)] += 1
        elif term[0] == 'ret':
            c[('ret', term[1])] += 1
    for v in loads:
        if not has_frame(v.args[1]):
            c[('ld', repr(skel(v.args[1], 2)))] += 1
    return c


def _consts(t, out=None, depth=0):
    out = [] if out is None else out
    if not isinstance(t, T) or depth > 6:
        return out
    if t.op == 'c':
        out.append(t.args[0])
        return out
    if t.op == 'load':
        return out
    for a in t.args:
        if isinstance(a, T):
            _consts(a, out, depth + 1)
    return out


# ------------------------------------------------------------------------------
# the survey machine

class SurveyMachine(P.CrossMachine):
    """The cross-side machine with every load it builds recorded."""
    loads = None

    def load(self, st, a, size):
        v = super().load(st, a, size)
        if self.loads is not None and isinstance(v, T) and v.op == 'load':
            self.loads.append((v, self.cur.off if self.cur else None))
        return v


class Surveyor(P.Comparison):
    machine = SurveyMachine

    def __init__(self, base, target, own, known=None, calls=frozenset()):
        super().__init__(base, target, own)
        self.known = known
        self.callnames = calls
        self.diff = Diff()
        self.findings: list[Finding] = []
        self.seen: set = set()
        self.conf: dict = {}
        self.paired_b: dict = {}
        self.paired_t: dict = {}
        self.partners_b: dict = {}
        self.partners_t: dict = {}
        self.carry: dict = {}
        self.incoming: dict = {}
        self.done: set = set()
        self.skipped_b: set = set()
        self.skipped_t: set = set()
        self.notes: list = []
        self.sum_b: dict = {}
        self.sum_t: dict = {}
        self._region = {}
        self.npairs = 0

    # ----- per-side summaries -------------------------------------------------
    def _summaries(self, side: P.Side, mach, tag) -> dict:
        out = {}
        for b in side.order:
            if b not in side.blocks:
                continue
            mach.fresh = lambda st, loc, b=b: self._lost_value(st, loc, ('S', tag, b))
            depth = side.entry_fpu.get(b, 0)
            fv = [mk('lost', 'S', tag, b, ('x', i)) for i in range(depth)]
            st = self._entry_state(side, b, {}, None, fv)
            st.mem0 = mk('mem', 'S', tag, b)
            before = (dict(st.regs), dict(st.slots))
            mach.loads = []
            term, err = None, ''
            try:
                term = self._exec(mach, st, side.blocks[b])
            except (Unsupported, Inconsistent, P.Mismatch, RecursionError) as e:
                err = str(e)[:120]
            loads = [v for v, _o in mach.loads]
            feats = _features(st.effects, term, loads)
            # the values the block leaves in registers and slots (where they
            # live is allocation; what they are is not)
            for now, old in ((st.regs, before[0]), (st.slots, before[1])):
                for loc, v in now.items():
                    if loc != 'esp' and isinstance(v, T) and old.get(loc) is not v \
                            and v.op not in ('lost', 'byte'):
                        feats[('w', repr(skel(v, 2)))] += 1
            out[b] = Summary(list(st.effects), list(st.eff_off), term, loads, feats, err)
            mach.loads = None
        return out

    @staticmethod
    def _lost_value(st, loc, tag):
        v = mk('lost', tag, loc)
        if loc[0] == 'r':
            st.regs[loc[1]] = v
        elif loc[0] == 'f':
            st.flags[loc[1]] = v
        else:
            st.slots[loc] = v
        return v

    def region(self, side, sums, b) -> Counter:
        key = (id(side), b)
        r = self._region.get(key)
        if r is None:
            r = Counter()
            frontier, seen = [b], {b}
            for _depth in range(3):
                nxt = []
                for x in frontier:
                    if x in sums:
                        r.update(sums[x].feats)
                    for s in side.blocks[x].succs if x in side.blocks else ():
                        if s not in seen:
                            seen.add(s)
                            nxt.append(s)
                frontier = nxt
            self._region[key] = r
        return r

    def sim(self, b, t) -> float:
        """Content similarity of two blocks, looking through a block of
        register moves on either side (a join's landing pad)."""
        best = self._sim(b, t)
        gb = self._glue(self.b, b) and b in self.b.blocks
        gt = self._glue(self.t, t) and t in self.t.blocks
        if gb:
            best = max(best, self._sim(self.b.blocks[b].succs[0], t))
        if gt:
            best = max(best, self._sim(b, self.t.blocks[t].succs[0]))
        return best

    def _sim(self, b, t) -> float:
        if b not in self.sum_b or t not in self.sum_t:
            return 0.0
        d0 = dice(self.sum_b[b].feats, self.sum_t[t].feats)
        d1 = dice(self.region(self.b, self.sum_b, b), self.region(self.t, self.sum_t, t))
        return 0.6 * d0 + 0.4 * d1

    # ----- findings -----------------------------------------------------------
    def _ctx(self, side, off, n=3) -> str:
        if off is None:
            return ''
        fn = side.fn
        offs = sorted(fn.insns)
        i = next((k for k, o in enumerate(offs) if o == off), None)
        if i is None:
            return ''
        lo = max(0, i - n + 1)
        return ' | '.join(f"{o:#x}: {fn.insns[o].text or fn.insns[o]}" for o in offs[lo:i + 1])

    def add(self, cls, conf, boff, toff, detail):
        if cls is None:
            return
        key = (cls, boff, toff)
        if key in self.seen:
            return
        self.seen.add(key)
        self.findings.append(Finding(cls, conf, boff, toff, detail,
                                     self._ctx(self.b, boff), self._ctx(self.t, toff)))

    def _symbol_known(self, x: T, y: T) -> bool:
        if self.known is None:
            return True
        return all(P._resolved(n.args[0], self.callnames, self.known) for n in (x, y))

    def report(self, diffs, conf, boff, toff, what):
        for kind, a, b, ctx in diffs:
            cls = classify(kind, ctx, a, b)
            if cls is None:
                continue
            c = conf
            if kind == 'symbol' and not self._symbol_known(a, b):
                # a static spelled differently on each side, or a callee whose
                # unit is not built, may be one entity: no evidence (as in
                # the proof)
                continue
            self.add(cls, c, boff, toff,
                     f"{what}: {Tm.show(a, limit=160)} vs retail {Tm.show(b, limit=160)}")

    # ----- the walk -----------------------------------------------------------
    def run(self):
        self.sum_b = self._summaries(self.b, self.mb, 'b')
        self.sum_t = self._summaries(self.t, self.mt, 't')
        self.rpo_b = {b: i for i, b in enumerate(self.b.order)}
        self.rpo_t = {t: i for i, t in enumerate(self.t.order)}
        b0, t0 = self.b.fn.entry, self.t.fn.entry
        self.maps[(b0, t0)] = None
        self.conf[(b0, t0)] = 'aligned'
        self.partners_b[b0], self.partners_t[t0] = {t0}, {b0}
        self._walk([(b0, t0)])
        self._pair_leftovers()

    def _walk(self, start):
        """Pairs in reverse postorder of our blocks (then retail's), so every
        forward edge into a pair is known before the pair's entry values are
        settled; back edges are checked against them afterwards."""
        heap = []
        for bp in start:
            heapq.heappush(heap, self._prio(bp))
        while heap:
            *_rank, b, t = heapq.heappop(heap)
            bp = (b, t)
            if bp in self.done:
                continue
            self.done.add(bp)
            self.paired_b.setdefault(b, set()).add(t)
            self.paired_t.setdefault(t, set()).add(b)
            self.npairs += 1
            try:
                self._settle_entry(b, t)
                succ = self._sblock(b, t)
            except (Unsupported, Inconsistent, P.Mismatch, RecursionError) as e:
                self.notes.append(f"{b:#x}/{t:#x}: {str(e)[:100]}")
                succ = self._fallback(b, t)
            for sp in succ:
                if sp not in self.done:
                    heapq.heappush(heap, self._prio(sp))

    def _prio(self, bp):
        b, t = bp
        return (self.rpo_b.get(b, 1 << 30), self.rpo_t.get(t, 1 << 30), b, t)

    def _fallback(self, b, t):
        """Successors of a pair the machine could not execute: by position
        when both ends agree in number, with every value lost."""
        bs, ts = self.b.blocks[b].succs, self.t.blocks[t].succs
        out = []
        if len(bs) == len(ts):
            for x, y in zip(bs, ts):
                if not self._admit(x, y):
                    continue
                if (x, y) not in self.maps and (x, y) not in self.incoming:
                    self.maps[(x, y)] = {}
                    self.conf[(x, y)] = 'resync'
                out.append((x, y))
        return out

    def _states(self, b, t):
        mapping = self.maps[(b, t)]
        if mapping is None:
            bst = self._entry_state(self.b, b, {}, None, [])
            tst = self._entry_state(self.t, t, {}, None, [])
            for r in P.ENTRY_REGS:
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
                tvals[lt] = Tm.add(v, Tm.const(offs[lb])) if lb in offs else v
            db, dt = self.b.entry_fpu.get(b, 0), self.t.entry_fpu.get(t, 0)
            if db == dt:
                fb = ft = [mk('v', b, t, ('x', i)) for i in range(db)]
            else:
                fb = [mk('lost', 'b', b, t, ('x', i)) for i in range(db)]
                ft = [mk('lost', 't', b, t, ('x', i)) for i in range(dt)]
            cb, ct = self.carry.get((b, t), ({}, {}))
            bst = self._entry_state(self.b, b, {**cb, **bvals}, None, fb)
            tst = self._entry_state(self.t, t, {**ct, **tvals}, None, ft)
            self.mb.fresh = lambda st, loc: self._lost_value(st, loc, ('b', b, t))
            self.mt.fresh = lambda st, loc: self._lost_value(st, loc, ('t', b, t))
        mem0 = mk('mem', b, t)
        bst.mem0 = tst.mem0 = mem0
        return bst, tst

    def _sblock(self, b, t):
        conf = self.conf.get((b, t), 'resync')
        bst, tst = self._states(b, t)
        bblk, tblk = self.b.blocks[b], self.t.blocks[t]
        self.mb.loads, self.mt.loads = [], []
        try:
            bterm = self._exec(self.mb, bst, bblk)
            tterm = self._exec(self.mt, tst, tblk)
        finally:
            lb, lt = self.mb.loads or [], self.mt.loads or []
            self.mb.loads = self.mt.loads = None
        self._effects(bst, tst, conf)
        succ_pairs = self._terms(bterm, tterm, bst, tst, bblk, tblk, conf)
        self._loads(lb, lt, conf)
        out = []
        cond = bterm is not None and tterm is not None and bterm[0] == tterm[0] == 'cond' \
            and bterm[2] != bterm[3] and tterm[2] != tterm[3]
        for sb, stt, sconf in succ_pairs:
            bs, ts = bst, tst
            if cond:
                # what the branch taken to each successor says about a value
                bs = _assume(bs, bterm[1], sb == bterm[2])
                ts = _assume(ts, tterm[1], stt == tterm[2])
            sb, stt, bs, ts, sconf = self._resync(sb, stt, bs, ts, sconf)
            if sb is None:
                continue
            if self._glue(self.b, sb) != self._glue(self.t, stt):
                try:
                    if self._glue(self.b, sb):
                        self.skipped_b.add(sb)
                        bs, sb = self._absorb(self.mb, self.b, bs, sb)
                    else:
                        self.skipped_t.add(stt)
                        ts, stt = self._absorb(self.mt, self.t, ts, stt)
                except (Unsupported, Inconsistent, P.Mismatch):
                    pass
            if not self._admit(sb, stt):
                continue
            self._sedge(bs, ts, sb, stt, bblk, tblk, sconf)
            out.append((sb, stt))
        return out

    # ----- effects ------------------------------------------------------------
    def _effects(self, bst, tst, conf):
        eb = list(zip(bst.effects, bst.eff_off))
        et = list(zip(tst.effects, tst.eff_off))
        free_t = list(range(len(et)))
        rest = []
        for e, o in eb:
            j = next((j for j in free_t if et[j][0] is e), None)
            if j is None:
                rest.append((e, o))
            else:
                free_t.remove(j)
        rest2 = []
        for e, o in rest:
            j = next((j for j in free_t if et[j][0].op == e.op
                      and self._quiet(e, et[j][0])), None)
            if j is None:
                rest2.append((e, o))
            else:
                free_t.remove(j)
        leftover = []
        for e, o in rest2:
            best = None
            for j in free_t:
                f = et[j][0]
                if not _same_kind(e, f):
                    continue
                ok, cost, diffs = self.diff(e, f)
                cred = self.diff.credible()
                if cred and (best is None or cost < best[1]):
                    best = (j, cost, diffs)
            if best is not None and best[1] <= COST_LIMIT:
                j, _cost, diffs = best
                free_t.remove(j)
                if not _frame_store(e):
                    self.report(diffs, conf, o, et[j][1], _effect_name(e))
            else:
                leftover.append((e, o))
        for e, o in leftover:
            if e.op in ('call', 'tail'):
                self.add('extra-call', _call_conf(e, conf), o, None,
                         f"ours calls {_callee(e)} where retail has no counterpart")
            elif e.op == 'st' and not _frame_store(e):
                self.add('extra-store', conf, o, None,
                         f"ours stores {Tm.show(e, limit=200)}")
        for j in free_t:
            e, o = et[j]
            if e.op in ('call', 'tail'):
                self.add('missing-call', _call_conf(e, conf), None, o,
                         f"retail calls {_callee(e)} where ours has no counterpart")
            elif e.op == 'st' and not _frame_store(e):
                self.add('missing-store', conf, None, o,
                         f"retail stores {Tm.show(e, limit=200)}")

    def _quiet(self, a, b) -> bool:
        ok, cost, diffs = self.diff(a, b)
        return ok and not [d for d in diffs if d[0] != 'frame-offset']

    # ----- loads --------------------------------------------------------------
    def _loads(self, lb, lt, conf):
        """Reads of another field off the same shared base that no effect or
        condition of the pair already explained (a value read only to feed a
        call's out-of-line copy, an address computation inlined on one side)."""
        def keyed(loads):
            out = {}
            for v, off in loads:
                base, k = addr_parts(v.args[1])
                if base is None or has_frame(v.args[1]) or base.op == 'lost' \
                        or base.op not in ('v', 'in', 'sym', 'clob'):
                    continue
                out.setdefault(base, {}).setdefault((k, v.args[0]), off)
            return out
        kb, kt = keyed(lb), keyed(lt)
        for base in kb.keys() & kt.keys():
            ob, ot = kb[base], kt[base]
            only_b = sorted(set(ob) - set(ot))
            only_t = sorted(set(ot) - set(ob))
            if only_b and only_t and len(only_b) <= 2 and len(only_t) <= 2:
                for (k1, s1), (k2, s2) in zip(only_b, only_t):
                    boff, toff = ob[(k1, s1)], ot[(k2, s2)]
                    if any(f.boff == boff or f.toff == toff for f in self.findings):
                        continue
                    self.add('field', 'resync' if conf == 'aligned' else 'unpaired', boff, toff,
                             f"reads {Tm.show(base, limit=60)}+{k1:#x} ({s1} bytes) where retail "
                             f"reads +{k2:#x} ({s2} bytes) of the same base")

    # ----- terminators --------------------------------------------------------
    def _terms(self, bt, tt, bst, tst, bblk, tblk, conf):
        if bt is None or tt is None:
            return []
        kb, kt = bt[0], tt[0]
        if kb == kt == 'cond':
            return self._cond(bt, tt, conf)
        if kb == kt == 'goto':
            return [(bt[1], tt[1], conf)]
        if kb == kt == 'switch':
            ok, cost, diffs = self.diff(bt[1], tt[1], 'cond')
            if cost <= COST_LIMIT and self.diff.credible():
                self.report(diffs, conf, bt[-1], tt[-1], 'switch index')
            if len(bt[2]) != len(tt[2]):
                self.add('switch', conf, bt[-1], tt[-1],
                         f"jump table of {len(bt[2])} entries vs retail {len(tt[2])}")
            return [(x, y, conf) for x, y in dict.fromkeys(zip(bt[2], tt[2]))]
        if kb == kt == 'ret':
            self._ret(bt, tt, bst, tst, conf)
            return []
        if kb == kt == 'noreturn':
            return []
        # one side tests where the other goes on: an extra or missing condition
        if kb == 'cond' and kt == 'goto':
            pick = max((bt[2], bt[3]), key=lambda s: self.sim(s, tt[1]))
            self.add('extra-condition', _lower(conf), bt[-1], tt[-1],
                     f"ours tests {Tm.show(bt[1], limit=200)}; retail goes straight on")
            return [(pick, tt[1], _lower(conf))]
        if kt == 'cond' and kb == 'goto':
            pick = max((tt[2], tt[3]), key=lambda s: self.sim(bt[1], s))
            self.add('missing-condition', _lower(conf), bt[-1], tt[-1],
                     f"retail tests {Tm.show(tt[1], limit=200)}; ours goes straight on")
            return [(bt[1], pick, _lower(conf))]
        self.notes.append(f"block ends differ: {kb} vs retail {kt} at {bt[-1]:#x}/{tt[-1]:#x}")
        return []

    def _ret(self, bt, tt, bst, tst, conf):
        from homm3.equiv.sim import ret_regs
        if bt[1] != tt[1]:
            self.add('return-value', conf, bt[-1], tt[-1], f"ret {bt[1]} vs retail ret {tt[1]}")
        for r in ret_regs(self.own):
            vb, vt = bst.regs.get(r), tst.regs.get(r)
            if vb is None or vt is None or vb is vt:
                continue
            ok, cost, diffs = self.diff(vb, vt, 'ret')
            if cost <= COST_LIMIT and self.diff.credible():
                self.report(diffs, conf, bt[-1], tt[-1], f"returned {r}")

    def _cond(self, bt, tt, conf):
        pb, pt = bt[1], tt[1]
        b1, b2, t1, t2 = bt[2], bt[3], tt[2], tt[3]
        direct = [(b1, t1), (b2, t2)]
        swapped = [(b1, t2), (b2, t1)]
        s_dir = [self.sim(x, y) for x, y in direct]
        s_swp = [self.sim(x, y) for x, y in swapped]
        # the orientation the predicates give
        related = True
        if pb is pt:
            orient = 'direct'
        elif pb is Tm.pnot(pt):
            orient = 'swapped'
        else:
            ok1, c1, d1 = self.diff(pb, pt, 'cond')
            d1, cr1 = list(d1), self.diff.credible()
            ok2, c2, d2 = self.diff(pb, Tm.pnot(pt), 'cond')
            d2, cr2 = list(d2), self.diff.credible()
            if abs(c1 - c2) < 1e-9:
                pick_direct = sum(s_dir) >= sum(s_swp)
            else:
                pick_direct = c1 < c2
            orient, diffs, cost, cred = ('direct', d1, c1, cr1) if pick_direct else \
                ('swapped', d2, c2, cr2)
            if cost > COST_LIMIT or not cred:
                # two unrelated tests: only the contents can pair the successors
                related = False
                orient = 'direct' if sum(s_dir) >= sum(s_swp) else 'swapped'
                self.notes.append(f"conditions unrelated at {bt[-1]:#x}/{tt[-1]:#x}")
            else:
                # a negation found in the chosen orientation is the orientation itself
                diffs = [d for d in diffs if d[0] != 'negated']
                if all(d[0] == 'crossed' for d in diffs) and \
                        self._select(self.b, b1, b2) and self._select(self.t, t1, t2):
                    # `a < b ? a : b` against `b < a ? b : a`: a min/max whose
                    # operands were written the other way round
                    diffs = []
                self.report(diffs, conf, bt[-1], tt[-1],
                            f"condition {Tm.show(pb, limit=160)} vs retail {Tm.show(pt, limit=160)}")
        sem, s_sem = (direct, s_dir) if orient == 'direct' else (swapped, s_swp)
        alt, s_alt = (swapped, s_swp) if orient == 'direct' else (direct, s_dir)
        if b1 == b2 or t1 == t2 or not related:
            return [(x, y, conf) for x, y in sem]
        if max(s_alt) >= 0.85 and max(s_sem) < HIGH and sum(s_alt) > sum(s_sem) + MARGIN:
            # the successors' contents pair the other way round: the test is
            # negated, or a branch skips the next test where the other side
            # falls into it
            cond_b = {x for x in (b1, b2) if self._is_test(self.sum_b, x)}
            cond_t = {y for y in (t1, t2) if self._is_test(self.sum_t, y)}
            andor = any(x in cond_b and y in cond_t for (x, y), s in zip(alt, s_alt) if s >= HIGH)
            cls = 'and-or-structure' if andor else 'negated-test'
            self.add(cls, conf, bt[-1], tt[-1],
                     f"condition {Tm.show(pb, limit=140)} vs retail {Tm.show(pt, limit=140)}: the "
                     f"predicates pair the successors {orient}, their contents the other way "
                     f"(similarity {sum(s_sem):.2f} vs {sum(s_alt):.2f})")
            return [(x, y, _lower(conf)) for (x, y), s in zip(alt, s_alt) if s >= LOW]
        return [(x, y, conf) for x, y in sem]

    def _is_test(self, sums, b) -> bool:
        """A block that only tests: a conditional end and no call or store."""
        s = sums.get(b)
        return s is not None and s.term is not None and s.term[0] == 'cond' and not any(
            e.op in ('call', 'tail') or (e.op == 'st' and not _frame_store(e)) for e in s.effects)

    def _select(self, side, x, y) -> bool:
        """Successors x and y form a value select: one is a block of moves
        that falls into the other, or both are and meet at one block."""
        gx, gy = self._glue(side, x), self._glue(side, y)
        sx = side.blocks[x].succs if x in side.blocks else []
        sy = side.blocks[y].succs if y in side.blocks else []
        return (gx and sx == [y]) or (gy and sy == [x]) or (gx and gy and sx == sy)

    def _admit(self, sb, stt) -> bool:
        """A new pair for a block that already has a partner must agree in
        content: tail merging pairs one block with several, a misalignment
        would pair it with everything."""
        if (sb, stt) in self.maps:
            return True
        pb = self.partners_b.setdefault(sb, set())
        pt = self.partners_t.setdefault(stt, set())
        if (pb or pt) and (self.sim(sb, stt) < HIGH or len(pb) >= 3 or len(pt) >= 3):
            return False
        pb.add(stt)
        pt.add(sb)
        return True

    # ----- resynchronization ----------------------------------------------------
    def _resync(self, sb, stt, bs, ts, conf):
        """A successor pair whose contents disagree, where skipping one block
        on one side gives a pair that agrees: that block is extra (ours) or
        missing (retail)."""
        here = self.sim(sb, stt)
        if here >= LOW:
            return sb, stt, bs, ts, conf
        best = None
        for s in self.b.blocks[sb].succs if sb in self.b.blocks else ():
            v = self.sim(s, stt)
            if best is None or v > best[0]:
                best = (v, 'b', s)
        for s in self.t.blocks[stt].succs if stt in self.t.blocks else ():
            v = self.sim(sb, s)
            if best is None or v > best[0]:
                best = (v, 't', s)
        if best is None or best[0] < HIGH or best[0] - here < MARGIN:
            return sb, stt, bs, ts, conf
        _v, which, s = best
        side, mach, st = (self.b, self.mb, bs) if which == 'b' else (self.t, self.mt, ts)
        start = sb if which == 'b' else stt
        st = st.copy()
        st.effects, st.eff_off = [], []
        try:
            term = self._exec(mach, st, side.blocks[start])
        except (Unsupported, Inconsistent, P.Mismatch, RecursionError):
            return sb, stt, bs, ts, conf
        conf2 = _lower(conf)
        tag = 'extra' if which == 'b' else 'missing'
        who = 'ours' if which == 'b' else 'retail'
        if term is not None and term[0] == 'cond':
            off = term[-1]
            self.add(f'{tag}-condition', conf2, off if which == 'b' else None,
                     off if which == 't' else None,
                     f"{who} tests {Tm.show(term[1], limit=200)} with no counterpart")
        for e, o in zip(st.effects, st.eff_off):
            if e.op in ('call', 'tail'):
                self.add(f'{tag}-call', _call_conf(e, conf2), o if which == 'b' else None,
                         o if which == 't' else None, f"{who} calls {_callee(e)} in a block with "
                         "no counterpart")
            elif e.op == 'st' and not _frame_store(e):
                self.add(f'{tag}-store', conf2, o if which == 'b' else None,
                         o if which == 't' else None, f"{who} stores {Tm.show(e, limit=160)} "
                         "in a block with no counterpart")
        (self.skipped_b if which == 'b' else self.skipped_t).add(start)
        if which == 'b':
            return s, stt, st, ts, conf2
        return sb, s, bs, st, conf2

    # ----- edges ----------------------------------------------------------------
    @staticmethod
    def _outval(st, loc, tag):
        if loc[0] == 'r':
            v = st.regs.get(loc[1])
        elif loc[0] == 'f':
            v = st.flags.get(loc[1])
        else:
            v = st.slots.get(loc)
        return v if v is not None else mk('lost', tag, loc)

    @staticmethod
    def _read_out(st, loc, mach):
        if loc[0] == 'r':
            v = st.regs.get(loc[1])
        elif loc[0] == 'f':
            v = st.flags.get(loc[1])
        else:
            v = st.slots.get(loc)
        if v is None:
            try:
                v = mach.fresh(st, loc)
            except Exception:
                v = mk('lost', 'out', loc)
        return v

    def _sedge(self, bst, tst, sb, stt, bblk, tblk, conf):
        """Record an edge into (sb, stt); once the pair has been entered, an
        edge must agree with the values it was entered with."""
        key = (sb, stt)
        if key in self.done:
            mapping = self.maps.get(key)
            if not mapping:
                return
            boff, toff = bblk.insns[-1].off, tblk.insns[-1].off
            for lb, lt in mapping.items():
                vb = self._read_out(bst, lb, self.mb)
                vt = self._read_out(tst, lt, self.mt)
                d = self.offsets.get(key, {}).get(lb, 0)
                if d or vb is vt:
                    continue
                self._edge_value(vb, vt, lb, lt, sb, conf, boff, toff)
            return
        # the values leaving the predecessor, read now: a location the block
        # never touched holds the predecessor pair's own entry value
        bvals = {lb: self._read_out(bst, lb, self.mb) for lb in self._live(self.b, sb)}
        tvals = {lt: self._read_out(tst, lt, self.mt) for lt in self._live(self.t, stt)}
        self.incoming.setdefault(key, []).append((bvals, tvals, bblk, tblk, conf))
        rank = list(CONFIDENCE)
        old = self.conf.get(key)
        if old is None or rank.index(conf) < rank.index(old):
            self.conf[key] = conf

    def _settle_entry(self, sb, stt):
        """Entry values of a pair from every forward edge into it: a location
        pair is shared when each edge carries one value in both (a phi of
        matching values on every edge is one shared value); a location of
        one side alone keeps its expression when every edge agrees on it."""
        key = (sb, stt)
        if key in self.maps:
            return
        incs = self.incoming.get(key, [])
        if not incs:
            self.maps[key] = {}
            return
        bl = self._live(self.b, sb)
        tl = self._live(self.t, stt)
        edges = [self._edge_map(inc, bl, tl, sb, stt) for inc in incs]
        common = dict(edges[0][0])
        offs = dict(edges[0][1])
        for cands, o, _bv, _tv in edges[1:]:
            for lb in list(common):
                common[lb] = common[lb] & cands.get(lb, set())
                if not common[lb]:
                    del common[lb]
            for lb in list(offs):
                if o.get(lb) != offs[lb]:
                    del offs[lb]
        mapping, used = {}, set()
        for lb in sorted(common, key=lambda x: (len(common[x]), str(x))):
            opts = [lt for lt in common[lb] if lt not in used]
            if not opts:
                continue
            pick = lb if lb in opts else sorted(opts, key=str)[0]
            mapping[lb] = pick
            used.add(pick)
        offs = {lb: d for lb, d in offs.items() if lb in mapping}
        self.maps[key] = mapping
        if offs:
            self.offsets[key] = offs
        cb, ct = None, None
        for _c, _o, bvals, tvals in edges:
            rb = {bvals[lb]: mk('v', sb, stt, lb) for lb in mapping}
            rt = {tvals[lt]: mk('v', sb, stt, lb) for lb, lt in mapping.items() if lb not in offs}
            eb = {lb: _subst(v, rb, {}) for lb, v in bvals.items()
                  if lb not in mapping and _carry(v, self.diff.sizes)}
            et = {lt: _subst(v, rt, {}) for lt, v in tvals.items()
                  if lt not in used and _carry(v, self.diff.sizes)}
            if cb is None:
                cb, ct = eb, et
            else:
                cb = {k: v for k, v in cb.items() if eb.get(k) is v}
                ct = {k: v for k, v in ct.items() if et.get(k) is v}
        self.carry[key] = (cb or {}, ct or {})

    def _edge_map(self, inc, bl, tl, sb, stt):
        """One edge's candidate location pairs: identical values (up to
        wildcards), an induction value at a constant offset, or (reported) a
        value that differs only in constants or symbols."""
        bvals, tvals, bblk, tblk, conf = inc
        boff, toff = bblk.insns[-1].off, tblk.insns[-1].off
        free = [lt for lt in tl if not _lost(tvals[lt]) and tvals[lt].op != 'undef']
        cands, offs, pending = {}, {}, []
        for lb in bl:
            vb = bvals[lb]
            if _lost(vb) or vb.op == 'undef':
                continue
            cs = {lt for lt in free if tvals[lt] is vb}
            if not cs:
                cs = {lt for lt in free if self._quiet(vb, tvals[lt])}
            if not cs and vb.op != 'c':
                for lt in free:
                    if lt[0] == lb[0]:
                        dd = Tm.sub(tvals[lt], vb)
                        if dd.op == 'c' and dd.args[0] and tvals[lt].op != 'c':
                            offs[lb] = Tm.signed(dd.args[0])
                            cs = {lt}
                            break
            if cs:
                cands[lb] = cs
            else:
                pending.append((lb, vb))
        # a live value whose only counterpart differs in constants or symbols:
        # paired (so the difference is reported once) and reported here
        taken = set().union(*cands.values()) if cands else set()
        for lb, vb in pending:
            best = None
            for lt in free:
                if lt in taken:
                    continue
                ok, cost, diffs = self.diff(vb, tvals[lt])
                if diffs and all(d[0] in ('constant', 'symbol') for d in diffs) and cost <= 2 \
                        and self.diff.credible():
                    rank = (cost, lt != lb)
                    if best is None or rank < best[0]:
                        best = (rank, lt, diffs)
            if best is not None:
                _r, lt, diffs = best
                cands[lb] = {lt}
                taken.add(lt)
                self.report(diffs, _lower(conf), boff, toff,
                            f"value of {_loc(lb)} entering block {sb:#x}")
        return cands, offs, bvals, tvals

    def _edge_value(self, vb, vt, lb, lt, sb, conf, boff, toff):
        ok, cost, diffs = self.diff(vb, vt)
        if diffs and all(d[0] in ('constant', 'symbol') for d in diffs) and cost <= 2 \
                and self.diff.credible():
            self.report(diffs, _lower(conf), boff, toff,
                        f"value of {_loc(lb)} entering block {sb:#x} (another path)")

    # ----- blocks the walk never reached ------------------------------------------
    def _pair_leftovers(self):
        for _round in range(4):
            ub = [b for b in self.b.order if b not in self.paired_b and b not in self.skipped_b
                  and b in self.sum_b and _substantial(self.sum_b[b])]
            ut = [t for t in self.t.order if t not in self.paired_t and t not in self.skipped_t
                  and t in self.sum_t and _substantial(self.sum_t[t])]
            if not ub or not ut:
                break
            cands = sorted(((self.sim(b, t), b, t) for b in ub for t in ut), reverse=True)
            used_b, used_t, start = set(), set(), []
            for s, b, t in cands:
                if s < 0.55:
                    break
                if b in used_b or t in used_t:
                    continue
                used_b.add(b)
                used_t.add(t)
                self.maps.setdefault((b, t), {})
                self.partners_b.setdefault(b, set()).add(t)
                self.partners_t.setdefault(t, set()).add(b)
                self.conf[(b, t)] = 'unpaired'
                start.append((b, t))
            if not start:
                break
            self._walk(start)
        for b in self.b.order:
            if b in self.paired_b or b in self.skipped_b or b not in self.sum_b:
                continue
            for e, o in zip(self.sum_b[b].effects, self.sum_b[b].eff_off):
                if e.op in ('call', 'tail'):
                    self.add('extra-call', 'unpaired', o, None,
                             f"ours calls {_callee(e)} in a block with no counterpart")
        for t in self.t.order:
            if t in self.paired_t or t in self.skipped_t or t not in self.sum_t:
                continue
            for e, o in zip(self.sum_t[t].effects, self.sum_t[t].eff_off):
                if e.op in ('call', 'tail'):
                    self.add('missing-call', 'unpaired', None, o,
                             f"retail calls {_callee(e)} in a block with no counterpart")


def _subst(t, rep: dict, memo: dict):
    """t with every subterm found in rep replaced (load dependences kept)."""
    if not isinstance(t, T):
        return t
    r = rep.get(t)
    if r is not None:
        return r
    r = memo.get(id(t))
    if r is not None:
        return r
    op = t.op
    if op in LEAF_OPS or op in ('c', 'sym', 'lost'):
        r = t
    elif op == 'lin':
        c, items = t.args
        r = Tm.add(*(Tm.scale(_subst(k, rep, memo), v) for k, v in items), Tm.const(c))
    elif op == 'load':
        a = _subst(t.args[1], rep, memo)
        r = t if a is t.args[1] else mk('load', t.args[0], a, t.args[2], t.args[3])
    else:
        args = tuple(_subst(a, rep, memo) if isinstance(a, T) else
                     tuple(_subst(x, rep, memo) for x in a) if isinstance(a, tuple) else a
                     for a in t.args)
        r = t if all(x is y for x, y in zip(args, t.args)) else mk(op, *args)
    memo[id(t)] = r
    return r


def _fact(p: T, truth: bool):
    """(x, k) when predicate p having value `truth` means x == k."""
    if p.op == 'not':
        p, truth = p.args[0], not truth
    if not truth:
        return None
    if p.op == 'eq0':
        c, items = Tm._lin_parts(p.args[0])
        if len(items) == 1:
            (x, k), = items.items()
            if k == 1:
                return x, Tm.const(-c)
            if k == Tm.MASK:
                return x, Tm.const(c)
        return None
    if p.op == 'eq':
        _w, x, y = p.args
        if y.op == 'c' and x.op != 'c':
            return x, y
        if x.op == 'c' and y.op != 'c':
            return y, x
    return None


def _assume(st, p: T, truth: bool):
    """The state on the edge where predicate p is `truth`: a value the
    branch pins to a constant becomes that constant (a null test makes the
    tested pointer zero on its taken edge, as the other side may have
    materialized it)."""
    f = _fact(p, truth)
    if f is None or _lost(f[0]):
        return st
    rep, memo = {f[0]: f[1]}, {}
    st = st.copy()
    st.regs = {k: _subst(v, rep, memo) if isinstance(v, T) else v for k, v in st.regs.items()}
    st.slots = {k: _subst(v, rep, memo) if isinstance(v, T) else v for k, v in st.slots.items()}
    return st


def _substantial(summary) -> bool:
    """A block with something to compare: an effect or a condition."""
    return bool(summary.effects) or (summary.term is not None and summary.term[0] in
                                     ('cond', 'switch', 'ret'))


def _carry(v, sizes) -> bool:
    return not _lost(v) and v.op != 'undef' and _size(v, sizes, 41) <= 40


def _lower(conf: str) -> str:
    return {'aligned': 'resync'}.get(conf, conf)


def _same_kind(e: T, f: T) -> bool:
    if e.op in ('call', 'tail') and f.op in ('call', 'tail'):
        return True
    return e.op == f.op


def _frame_store(e: T) -> bool:
    return e.op == 'st' and has_frame(e.args[1])


def _callee(e: T) -> str:
    tgt = e.args[0]
    if tgt.op == 'sym':
        return str(tgt.args[0])
    return Tm.show(tgt, limit=80)


def _library(name: str) -> bool:
    return '@std@@' in name or name.startswith(('??2@', '??3@', '__', '_'))


def _call_conf(e: T, conf: str) -> str:
    """A library or runtime call on one side only is usually an inlining
    decision, not logic: it counts as unpaired."""
    return 'unpaired' if _library(_callee(e)) else conf


def _effect_name(e: T) -> str:
    if e.op in ('call', 'tail'):
        return f"call {_callee(e)}"
    return 'store'


def _loc(loc) -> str:
    if loc[0] == 'r':
        return loc[1]
    if loc[0] == 's':
        return f"slot {loc[1]:+#x}"
    return str(loc)


# ------------------------------------------------------------------------------
# entry point

def _unify_labels(base_body, target_body):
    """Retail relocations to a label built from a function's scope and
    name (`C_f`) take our mangled name for it when exactly one of ours
    matches: the same callee, so the same signature and argument model."""
    from dataclasses import replace as _replace
    from homm3.equiv.loader import Reloc
    ours = {}
    for r in base_body.relocs.values():
        if str(r.symbol).startswith('?'):
            k = _entity_key(r.symbol)
            if k:
                ours.setdefault(k, set()).add(r.symbol)
    tsyms = {r.symbol for r in target_body.relocs.values()}
    rename = {}
    for name in tsyms:
        if str(name).startswith('?') or name in ours:
            continue
        k = _entity_key(name)
        hit = ours.get(k) if k else None
        if hit and len(hit) == 1:
            rename[name] = next(iter(hit))
    if not rename:
        return target_body
    rel = {site: Reloc(r.site, r.kind, rename.get(r.symbol, r.symbol), r.addend)
           for site, r in target_body.relocs.items()}
    return _replace(target_body, relocs=rel)


def _relocation_names(sv, fb, ft, base_body, target_body):
    """Relocations aligned in instruction order by their normalized
    names: a replaced run of equal length pairs one to one, and a pair whose
    two names each have an identity of their own (a retail data address, a
    built callee, a named literal) but differ is another global or callee.
    The scorer masks relocation fields, so such a difference costs nothing
    in the score; this finds it even where the block alignment is lost."""
    import difflib

    def seq(fn, body):
        starts = sorted(fn.insns)
        out = []
        for site in sorted(body.relocs):
            r = body.relocs[site]
            if r.symbol == '.self':
                continue
            import bisect
            k = bisect.bisect_right(starts, site) - 1
            off = starts[k] if k >= 0 else site
            ins = fn.insns.get(off)
            if ins is not None and (ins.mnem in JCC or ins.mnem == 'jmp' and ins.table):
                continue
            name = r.symbol
            addr = _address(name)
            if addr is not None:
                # an object by retail address plus its addend, or a bare
                # address: compared as the address they reach
                name = f"A:{addr + (r.addend if str(r.symbol).startswith('D:') else 0):x}"
            out.append((off, name, r.kind, f"{r.symbol}+{r.addend:#x}" if r.addend else r.symbol))
        return out
    sb, st = seq(fb, base_body), seq(ft, target_body)
    key = lambda x: _entity_key(x[1]) or str(x[1])
    sm = difflib.SequenceMatcher(None, [key(x) for x in sb], [key(x) for x in st],
                                 autojunk=False)
    for tag, i1, i2, j1, j2 in sm.get_opcodes():
        if tag != 'replace' or i2 - i1 != j2 - j1:
            continue
        for (bo, bn, bk, bshow), (to, tn, tk, tshow) in zip(sb[i1:i2], st[j1:j2]):
            if same_entity(bn, tn) or bk != tk:
                continue
            if not all(P._resolved(n, sv.callnames, sv.known) if sv.known is not None
                       else True for n in (bn, tn)):
                continue
            if any(f.cls in ('global', 'call-target') and (f.boff == bo or f.toff == to)
                   for f in sv.findings):
                continue
            cls = 'call-target' if bk == 0x14 else 'global'
            sv.add(cls, 'resync', bo, to,
                   f"relocation names {bshow} where retail names {tshow} (instruction order)")


def survey(base_body, target_body, name: str, ret_index=None, aliases=None,
           amap=None, known=None) -> Survey:
    """Every classified difference of our body against retail's."""
    Tm.reset()
    from homm3.equiv import sim as _sim
    _sim.RET_INDEX = ret_index or {}
    if aliases or amap is not None:
        bnames = {r.symbol for r in base_body.relocs.values()}
        tnames = {r.symbol for r in target_body.relocs.values()}
        odd = sorted(n for n in (bnames ^ tnames) if n.startswith('?'))
        demangled = Sg.demangle(odd) if odd else {}
        base_body, _rb = P._alias(base_body, aliases, amap, demangled)
        target_body, _rt = P._alias(target_body, aliases, amap, demangled)
    target_body = _unify_labels(base_body, target_body)
    try:
        fb = decode(base_body)
        ft = decode(target_body)
    except DecodeError as e:
        return Survey('model', note=f"decode: {e}")
    fb.name = ft.name = name
    own = Sg.of(name)
    names = [i.ops[0].sym for f in (fb, ft) for i in f.insns.values()
             if i.mnem == 'call' and i.ops and isinstance(i.ops[0], Imm) and i.ops[0].sym]
    Sg.prime(names)
    try:
        sb = P._settle(fb, 'b')
        st_ = P._settle(ft, 't')
    except (Unsupported, Inconsistent, RecursionError) as e:
        return Survey('model', note=f"per-side analysis: {e}")
    calls = {r.symbol for bd in (base_body, target_body) for r in bd.relocs.values()
             if r.kind == 0x14}
    sv = Surveyor(sb, st_, own, known, calls)
    try:
        sv.run()
    except RecursionError:
        return Survey('model', note='term depth')
    _relocation_names(sv, fb, ft, base_body, target_body)
    findings = sorted(sv.findings, key=lambda f: (-f.weight, f.toff if f.toff is not None
                                                   else f.boff or 0))
    return Survey('surveyed', findings, '; '.join(sv.notes[:6]), sv.npairs,
                  (len(sb.blocks), len(st_.blocks)))
