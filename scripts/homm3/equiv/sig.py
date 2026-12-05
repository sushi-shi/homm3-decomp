"""Calling-convention facts for callees and for the function itself.

`llvm-undname` decodes C++ names; C names carry their convention in the
decoration (`_f` cdecl, `_f@8` stdcall, `@f@8` fastcall). Every fact is
optional: `None` means unknown and the simulator falls back to its
conservative treatment (all of EAX, ECX and EDX read; the outgoing pushes as
arguments; a callee-pops amount inferred and verified against the frame).
"""
from __future__ import annotations

import re
import shutil
import subprocess
from dataclasses import dataclass
from functools import lru_cache

_CC = re.compile(r"\b(__cdecl|__stdcall|__thiscall|__fastcall)\b")


@dataclass(frozen=True)
class Sig:
    conv: str | None            # cdecl stdcall thiscall fastcall, or None
    arg_bytes: int | None       # stack argument bytes (incl. a hidden return pointer)
    ret: str | None             # 'void' 'int' 'int64' 'float' 'aggregate', or None
    variadic: bool = False

    @property
    def reg_args(self) -> tuple[str, ...]:
        if self.conv == 'thiscall':
            return ('ecx',)
        if self.conv == 'fastcall':
            return ('ecx', 'edx')
        if self.conv in ('cdecl', 'stdcall'):
            return ()
        return ('eax', 'ecx', 'edx')

    @property
    def callee_pops(self) -> int | None:
        if self.conv and self.conv.startswith('helper'):
            return 0
        if self.conv == 'cdecl' or self.variadic:
            return 0
        if self.conv in ('stdcall', 'thiscall', 'fastcall'):
            return self.arg_bytes
        return None


UNKNOWN = Sig(None, None, None)

# C runtime and compiler helpers whose ABI is not in their decoration.
_HELPERS = {
    '__ftol': Sig('helper-ftol', 0, 'int64'),
    '__chkstk': Sig('helper-chkstk', 0, 'void'),
    '__EH_prolog': Sig('helper-ehprolog', 0, 'void'),
    '__alloca_probe': Sig('helper-chkstk', 0, 'void'),
    '__allmul': Sig('stdcall', 16, 'int64'),
    '__alldiv': Sig('stdcall', 16, 'int64'),
    '__aulldiv': Sig('stdcall', 16, 'int64'),
    '__allrem': Sig('stdcall', 16, 'int64'),
    '__aullrem': Sig('stdcall', 16, 'int64'),
    '__allshl': Sig('helper-shift', 0, 'int64'),
    '__allshr': Sig('helper-shift', 0, 'int64'),
    '__aullshr': Sig('helper-shift', 0, 'int64'),
}
_FLOAT_C = {'_atof', '_floor', '_ceil', '_pow', '_sqrt', '_sin', '_cos', '_tan',
            '_atan', '_atan2', '_exp', '_log', '_log10', '_fabs', '_fmod',
            '_strtod', '_modf', '_ldexp', '_frexp', '_acos', '_asin', '_rand_float'}


def _split_params(text: str) -> list[str]:
    out, depth, cur = [], 0, ''
    for ch in text:
        if ch in '<([':
            depth += 1
        elif ch in '>)]':
            depth -= 1
        if ch == ',' and depth == 0:
            out.append(cur.strip())
            cur = ''
        else:
            cur += ch
    if cur.strip():
        out.append(cur.strip())
    return out


def _param_size(p: str) -> int | None:
    p = p.strip()
    if p.endswith('const'):
        p = p[:-5].strip()
    if p.endswith('volatile'):
        p = p[:-8].strip()
    if '(' in p:                   # function pointer or pointer to member
        return 4 if '*' in p or '&' in p else None
    if p.endswith('*') or p.endswith('&') or p.endswith('* const') or '*' in p.split()[-1]:
        return 4
    if p.endswith('&&'):
        return 4
    words = p.replace('unsigned', '').replace('signed', '').split()
    if not words:
        return 4
    if p.startswith(('class ', 'struct ', 'union ')):
        return None
    if p.startswith('enum '):
        return 4
    base = ' '.join(words)
    if base in ('double', 'long double', '__int64'):
        return 8
    if base in ('char', 'short', 'int', 'long', 'bool', 'float', 'wchar_t',
                '__int8', '__int16', '__int32'):
        return 4
    return None


def _ret_kind(text: str) -> str | None:
    t = re.sub(r"^(?:public|protected|private): ", "", text.strip())
    t = re.sub(r"\b(?:virtual|static)\b", "", t).strip()
    if t == '':
        return 'ctor'            # constructors/destructors: no return type spelled
    if t.endswith('*') or t.endswith('&'):
        return 'int'
    t = t.replace('const', '').replace('volatile', '').strip()
    words = t.replace('unsigned', '').replace('signed', '').split()
    base = ' '.join(words)
    if base == 'void':
        return 'void'
    if base in ('float', 'double', 'long double'):
        return 'float'
    if base == '__int64':
        return 'int64'
    if base in ('char', 'short', 'int', 'long', 'bool', 'wchar_t') or t.startswith('enum '):
        return 'int'
    if t.startswith(('class ', 'struct ', 'union ')):
        return 'aggregate'
    return None


def parse_demangled(name: str, text: str) -> Sig:
    m = _CC.search(text)
    if not m:
        return UNKNOWN
    conv = m.group(1)[2:]
    head = text[:m.start()]
    tail = text[m.end():]
    # parameter list: the last top-level parenthesised group
    depth, end = 0, None
    for i in range(len(tail) - 1, -1, -1):
        if tail[i] == ')':
            if depth == 0 and end is None:
                end = i
            depth += 1
        elif tail[i] == '(':
            depth -= 1
            if depth == 0 and end is not None:
                start = i
                break
    else:
        return Sig(conv, None, _ret_kind(head))
    params = _split_params(tail[start + 1:end])
    variadic = '...' in params
    params = [p for p in params if p not in ('void', '...')]
    sizes = [_param_size(p) for p in params]
    ret = _ret_kind(head)
    if ret == 'ctor':
        # constructors return `this`; destructors return nothing observable
        ret = 'void' if '::~' in tail or name.startswith('??1') else 'int'
    total = None if None in sizes else sum(sizes)
    if conv == 'fastcall' and total is not None:
        # the first two dword-or-smaller integral arguments travel in ECX and
        # EDX; floating-point arguments always go on the stack
        regs, stack = 0, 0
        for p, s in zip(params, sizes):
            if s == 4 and regs < 2 and p.strip() not in ('float', 'float const'):
                regs += 1
            else:
                stack += s
        total = stack
    if ret == 'aggregate':
        total = None             # hidden return pointer or EDX:EAX: size unknown
    return Sig(conv, total, ret, variadic)


@lru_cache(maxsize=None)
def _demangle_one(name: str) -> str | None:
    return demangle([name]).get(name)


def demangle(names) -> dict[str, str]:
    wanted = [n for n in dict.fromkeys(names) if n.startswith('?')]
    if not wanted or not shutil.which('llvm-undname'):
        return {}
    out = {}
    for name in wanted:
        res = subprocess.run(['llvm-undname', name], capture_output=True, text=True)
        lines = [ln for ln in res.stdout.splitlines() if ln.strip()]
        if res.returncode == 0 and len(lines) >= 2 and not lines[-1].startswith('error'):
            out[name] = lines[-1].strip()
    return out


_CACHE: dict[str, Sig] = {}


def prime(names) -> None:
    """Batch-decode names into the cache (one llvm-undname run)."""
    wanted = [n for n in dict.fromkeys(names) if n not in _CACHE and n.startswith('?')]
    if not wanted or not shutil.which('llvm-undname'):
        return
    res = subprocess.run(['llvm-undname'], input='\n'.join(wanted) + '\n',
                         capture_output=True, text=True)
    lines = [ln for ln in res.stdout.splitlines() if ln.strip()]
    i = 0
    for name in wanted:
        while i < len(lines) and lines[i].strip() != name:
            i += 1
        if i + 1 < len(lines) and not lines[i + 1].startswith('?'):
            _CACHE[name] = parse_demangled(name, lines[i + 1].strip())
            i += 2
        else:
            _CACHE[name] = UNKNOWN
            i += 1


def of(name: str | None) -> Sig:
    if not name:
        return UNKNOWN
    if name in _CACHE:
        return _CACHE[name]
    if name.startswith('__imp_'):
        sig = of(name[6:])
    elif name in _HELPERS:
        sig = _HELPERS[name]
    elif name.startswith('?'):
        prime([name])
        return _CACHE.get(name, UNKNOWN)
    elif name.startswith('@') and re.fullmatch(r"@\w+@\d+", name):
        sig = Sig('fastcall', max(0, int(name.rsplit('@', 1)[1]) - 8), None)
        # fastcall decoration counts register arguments too: unknown split
        sig = Sig('fastcall', None, None)
    elif re.fullmatch(r"_\w+@\d+", name):
        sig = Sig('stdcall', int(name.rsplit('@', 1)[1]), None)
    elif re.fullmatch(r"_[A-Za-z_][A-Za-z0-9_]*", name) and not name.startswith('__h3cg'):
        sig = Sig('cdecl', None, 'float' if name in _FLOAT_C else None)
    else:
        sig = UNKNOWN
    _CACHE[name] = sig
    return sig
