"""Hash-consed value terms with a canonical form.

Every value the simulator computes is an interned `T`, so structural
equality is identity. Canonicalization only applies laws that hold exactly
for 32-bit two's-complement integers:

* `lin`: a sum of terms with coefficients plus a constant, modulo 2**32.
  Covers add/sub/inc/dec/neg/lea/shl-by-constant/imul-by-constant and so
  commutative and associative integer addition (SIB operand order, operand
  order of `add`, `lea` versus `add`).
* `mul`, `and`, `or`, `xor`: commutative and associative, flattened and
  sorted; identities and annihilators folded; `x & x = x`, `x ^ x = 0`.
* comparisons become predicates with one canonical orientation:
  `gt(a, b)` is `lt(b, a)`, `not lt(a, b)` is `le(b, a)`, and 32-bit
  equality is `eq0(a - b)` with the sign of the difference normalized.

Floating-point operations are never reassociated: x87 terms keep their
operand order except the exactly commutative two-operand `fadd`/`fmul`.
"""
from __future__ import annotations

MASK = 0xFFFFFFFF


class T:
    __slots__ = ('op', 'args', 'sk', '__weakref__')

    def __repr__(self):
        return show(self)


_TABLE: dict = {}


def _key_of(a):
    return a.sk if isinstance(a, T) else hash(a)


def mk(op: str, *args) -> T:
    key = (op, args)
    t = _TABLE.get(key)
    if t is None:
        t = T()
        t.op, t.args = op, args
        t.sk = hash((op, tuple(_key_of(a) for a in args)))
        _TABLE[key] = t
    return t


_PINNED: list = []


def pin(t: T) -> T:
    """Keep a module-level constant term canonical across `reset`."""
    _PINNED.append(t)
    return t


def reset():
    _TABLE.clear()
    for t in _PINNED:
        _TABLE[(t.op, t.args)] = t


def const(v: int) -> T:
    return mk('c', v & MASK)


def is_const(t: T) -> bool:
    return t.op == 'c'


def cval(t: T) -> int:
    return t.args[0]


def signed(v: int) -> int:
    v &= MASK
    return v - (1 << 32) if v & 0x80000000 else v


# ----- linear integer arithmetic -------------------------------------------

def _lin_parts(t: T):
    if t.op == 'c':
        return t.args[0], {}
    if t.op == 'lin':
        c, terms = t.args
        return c, dict(terms)
    return 0, {t: 1}


def _lin_make(c: int, terms: dict) -> T:
    c &= MASK
    items = [(k, v & MASK) for k, v in terms.items() if v & MASK]
    if not items:
        return const(c)
    if c == 0 and len(items) == 1 and items[0][1] == 1:
        return items[0][0]
    items.sort(key=lambda kv: (kv[0].sk, kv[1]))
    return mk('lin', c, tuple(items))


def add(*xs: T) -> T:
    c, terms = 0, {}
    for x in xs:
        xc, xt = _lin_parts(x)
        c += xc
        for k, v in xt.items():
            terms[k] = terms.get(k, 0) + v
    return _lin_make(c, terms)


def scale(x: T, k: int) -> T:
    c, terms = _lin_parts(x)
    return _lin_make(c * k, {t: v * k for t, v in terms.items()})


def neg(x: T) -> T:
    return scale(x, -1)


def sub(a: T, b: T) -> T:
    return add(a, neg(b))


# ----- commutative/associative bitwise and multiplicative ops ---------------

def _flat(op, xs):
    out = []
    for x in xs:
        if x.op == op:
            out.extend(x.args)
        else:
            out.append(x)
    return out


def mul(*xs: T) -> T:
    k, rest = 1, []
    for x in _flat('mul', xs):
        if x.op == 'c':
            k = (k * x.args[0]) & MASK
        else:
            rest.append(x)
    if not rest:
        return const(k)
    if len(rest) == 1:
        return scale(rest[0], k)
    rest.sort(key=lambda t: t.sk)
    return scale(mk('mul', *rest), k)


def band(*xs: T) -> T:
    k, rest = MASK, []
    for x in _flat('and', xs):
        if x.op == 'c':
            k &= x.args[0]
        else:
            rest.append(x)
    # bits above the mask do not matter: a partial-register value whose
    # replaced low part covers the mask is just that part, zero-extended
    if k != MASK:
        rest = [zx(x.args[1], x.args[3]) if x.op == 'ins' and x.args[2] == 0
                and k <= WIDTH_MASK.get(x.args[3], MASK) else x for x in rest]
    rest = sorted(set(rest), key=lambda t: t.sk)
    if k == 0:
        return const(0)
    if not rest:
        return const(k)
    if k != MASK:
        rest.append(const(k))
    if len(rest) == 1:
        return rest[0]
    return mk('and', *rest)


def bor(*xs: T) -> T:
    k, rest = 0, []
    for x in _flat('or', xs):
        if x.op == 'c':
            k |= x.args[0]
        else:
            rest.append(x)
    rest = sorted(set(rest), key=lambda t: t.sk)
    if k == MASK:
        return const(MASK)
    if not rest:
        return const(k)
    if k:
        rest.append(const(k))
    if len(rest) == 1:
        return rest[0]
    return mk('or', *rest)


def bxor(*xs: T) -> T:
    k, counts = 0, {}
    for x in _flat('xor', xs):
        if x.op == 'c':
            k ^= x.args[0]
        else:
            counts[x] = counts.get(x, 0) ^ 1
    rest = sorted((t for t, n in counts.items() if n), key=lambda t: t.sk)
    if not rest:
        return const(k)
    if k:
        rest.append(const(k))
    if len(rest) == 1:
        return rest[0]
    return mk('xor', *rest)


def bnot(x: T) -> T:
    # ~x == -x - 1 exactly in two's complement
    return add(neg(x), const(-1))


# ----- partial registers ------------------------------------------------------

WIDTH_MASK = {8: 0xFF, 16: 0xFFFF, 32: MASK}


def trunc(x: T, w: int) -> T:
    """The low w bits of x (as a w-bit value)."""
    if w == 32:
        return x
    if x.op == 'c':
        return const(x.args[0] & WIDTH_MASK[w])
    if x.op in ('zx', 'sx') and x.args[1] == w:
        return x.args[0]
    if x.op in ('zx', 'sx') and x.args[1] < w:
        return mk(x.op, x.args[0], x.args[1]) if w == 32 else mk('trunc', x, w)
    if x.op == 'trunc':
        inner, iw = x.args
        return trunc(inner, min(iw, w)) if iw >= w else mk('trunc', inner, w)
    if x.op == 'ins':        # ins(old, val, lo, width): bits replaced
        old, val, lo, vw = x.args
        if lo == 0 and vw == w:
            return val
        if lo == 0 and vw > w:
            return trunc(val, w)
        if lo >= w:
            return trunc(old, w)
    if x.op == 'bool':
        return x                 # 0 or 1 at every width
    if x.op == 'join' and w % 8 == 0 and w // 8 <= len(x.args):
        return join(x.args[:w // 8])
    if x.op == 'and' and x.args[-1].op == 'c':
        k = x.args[-1].args[0]
        if k & WIDTH_MASK[w] == WIDTH_MASK[w]:
            rest = x.args[:-1]
            return trunc(rest[0] if len(rest) == 1 else mk('and', *rest), w)
    return mk('trunc', x, w)


def high8(x: T) -> T:
    """Bits 8..15 of x as an 8-bit value."""
    if x.op == 'c':
        return const((x.args[0] >> 8) & 0xFF)
    if x.op == 'ins':
        old, val, lo, vw = x.args
        if lo == 8 and vw == 8:
            return val
        if lo == 0 and vw == 8:
            return high8(old)
    if x.op == 'zx' and x.args[1] == 8:
        return const(0)
    return mk('hi8', x)


def zx(x: T, w: int) -> T:
    """Zero-extend a w-bit value to 32 bits."""
    if x.op == 'bool':
        return x
    if x.op == 'c':
        return const(x.args[0] & WIDTH_MASK[w])
    if x.op == 'trunc':
        inner, iw = x.args
        if iw == w:
            return band(inner, const(WIDTH_MASK[w]))
    return mk('zx', x, w)


def sx(x: T, w: int) -> T:
    if x.op == 'c':
        v = x.args[0] & WIDTH_MASK[w]
        if v & (1 << (w - 1)):
            v -= 1 << w
        return const(v)
    return mk('sx', x, w)


def insert(old: T, val: T, lo: int, w: int) -> T:
    """old with bits lo..lo+w-1 replaced by the w-bit value val."""
    if old.op == 'c' and val.op == 'c':
        m = WIDTH_MASK[w] << lo
        return const((old.args[0] & ~m) | ((val.args[0] & WIDTH_MASK[w]) << lo))
    if old.op == 'ins' and old.args[2] == lo and old.args[3] == w:
        old = old.args[0]
    if old.op == 'c' and old.args[0] == 0 and lo == 0 and w < 32:
        # `xor r,r; mov rl, v` is `movzx r, v`
        return zx(val, w)
    return mk('ins', old, val, lo, w)


# ----- predicates ---------------------------------------------------------------

TRUE = pin(mk('true'))
FALSE = pin(mk('false'))


def _orient_diff(d: T) -> T:
    """d and -d express the same equality; pick one by structural key."""
    nd = neg(d)
    return d if (d.sk, d.op) <= (nd.sk, nd.op) else nd


def _extended_eq(d: T):
    """`ext(x) == k` for d = ±ext(x) - ±k, ext a zero or sign extension of a
    w-bit x: the w-bit equality `x == k` when k is in the extension's range,
    else FALSE. So `movsx`/`movzx` then a 32-bit compare equals a narrow
    compare (and each other) exactly where they agree."""
    c, terms = _lin_parts(d)
    if len(terms) != 1:
        return None
    (x, k), = terms.items()
    if x.op not in ('zx', 'sx') or k not in (1, MASK):
        return None
    inner, w = x.args
    target = signed(-c if k == 1 else c)      # ext(x) == target
    if x.op == 'zx':
        ok = 0 <= target < (1 << w)
    else:
        ok = -(1 << (w - 1)) <= target < (1 << (w - 1))
    if not ok:
        return FALSE
    return eq(inner, const(target & WIDTH_MASK[w]), w)


def eq(a: T, b: T, w: int = 32) -> T:
    for x, y in ((a, b), (b, a)):
        if x.op == 'bool' and y.op == 'c':
            if y.args[0] == 0:
                return pnot(x.args[0])
            if y.args[0] == 1:
                return x.args[0]
    if w == 32:
        d = sub(a, b)
        if d.op == 'c':
            return TRUE if d.args[0] == 0 else FALSE
        narrow = _extended_eq(d)
        if narrow is not None:
            return narrow
        return mk('eq0', _orient_diff(d))
    if a.op == 'c' and b.op == 'c':
        return TRUE if a.args[0] == b.args[0] else FALSE
    x, y = sorted((a, b), key=lambda t: t.sk)
    return mk('eq', w, x, y)


def ne(a: T, b: T, w: int = 32) -> T:
    return pnot(eq(a, b, w))


def lt(a: T, b: T, w: int, signed_: bool) -> T:
    if a.op == 'c' and b.op == 'c':
        x, y = a.args[0] & WIDTH_MASK[w], b.args[0] & WIDTH_MASK[w]
        if signed_:
            x = x - (1 << w) if x >> (w - 1) else x
            y = y - (1 << w) if y >> (w - 1) else y
        return TRUE if x < y else FALSE
    if not signed_ and b.op == 'c' and b.args[0] == 0:
        return FALSE
    return mk('lts' if signed_ else 'ltu', w, a, b)


def le(a: T, b: T, w: int, signed_: bool) -> T:
    return pnot(lt(b, a, w, signed_))


def pnot(p: T) -> T:
    if p is TRUE:
        return FALSE
    if p is FALSE:
        return TRUE
    if p.op == 'not':
        return p.args[0]
    if p.op in ('lts', 'ltu'):
        w, a, b = p.args
        return mk('not', mk(p.op, w, a, b))
    return mk('not', p)


def show(t, depth=0, limit=400) -> str:
    """A readable rendering, cut at about `limit` characters."""
    out = []
    budget = [limit]

    def emit(x):
        if budget[0] > 0:
            out.append(x)
            budget[0] -= len(x)

    def walk(t, d):
        if budget[0] <= 0:
            return
        if not isinstance(t, T):
            emit(str(t))
            return
        if d > 8:
            emit('...')
            return
        if t.op == 'c':
            v = t.args[0]
            emit(hex(signed(v)) if v & 0x80000000 else hex(v))
            return
        if t.op == 'lin':
            c, items = t.args
            emit('(')
            for i, (k, v) in enumerate(items):
                if i:
                    emit(' + ')
                sv = signed(v)
                if sv != 1:
                    emit(f"{sv}*")
                walk(k, d + 1)
            if c:
                emit(' + ' + hex(signed(c)))
            emit(')')
            return
        if t.op in ('in', 'v', 'sym'):
            emit(f"{t.op}:{'.'.join(map(str, t.args))}")
            return
        emit(t.op + '(')
        for i, a in enumerate(t.args):
            if i:
                emit(', ')
            if isinstance(a, tuple) and a and isinstance(a[0], T):
                emit('(')
                for j, x in enumerate(a):
                    if j:
                        emit(', ')
                    walk(x, d + 1)
                emit(')')
            else:
                walk(a, d + 1)
        emit(')')
    walk(t, depth)
    s = ''.join(out)
    return s if budget[0] > 0 else s[:limit] + '...'


# ----- frame bytes --------------------------------------------------------------

def byte(v: T, i: int, n: int) -> T:
    """Byte i of the n-byte value v (frame slots are byte locations)."""
    if n == 1:
        return v
    if v.op == 'c':
        return const((v.args[0] >> (8 * i)) & 0xFF) if i < 4 else const(0)
    if v.op == 'join' and len(v.args) == n:
        return v.args[i]
    if n <= 4 and i == 0:
        return trunc(v, 8)
    if n <= 4 and i == 1:
        return high8(v)
    return mk('byte', v, i, n)


def _part(p: T):
    if p.op == 'byte':
        return p.args[0], p.args[1], p.args[2]
    if p.op == 'trunc' and p.args[1] == 8:
        return p.args[0], 0, None
    if p.op == 'hi8':
        return p.args[0], 1, None
    return None


def join(parts) -> T:
    """The little-endian value of consecutive frame bytes."""
    parts = list(parts)
    if len(parts) == 1:
        return parts[0]
    if all(p.op == 'c' for p in parts) and len(parts) <= 4:
        v = 0
        for i, p in enumerate(parts):
            v |= (p.args[0] & 0xFF) << (8 * i)
        return const(v)
    info = [_part(p) for p in parts]
    if all(x is not None for x in info):
        v = info[0][0]
        if all(x[0] is v and x[1] == i for i, x in enumerate(info)):
            sizes = {x[2] for x in info if x[2] is not None}
            k = len(parts)
            if sizes == {k}:
                return v
            if not sizes or max(sizes) > k:
                if k == 2:
                    return trunc(v, 16)
    return mk('join', *parts)
