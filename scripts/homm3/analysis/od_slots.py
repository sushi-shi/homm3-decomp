"""homm3.analysis.od_slots - where VC6 `/Od` puts each local in the frame.

Two rules, told apart by one flag (measured with the pinned VC6 SP3 on
scratch units, 2026-12-09; the probes are this module's tests):

  /Od, /Od /Zi, /Od /Z7   the name-hash buckets. Each scope's locals go
      into a 16-bucket table keyed by the front end's identifier check
      (`homm3.verify.bss_order.name_check(name) % 16`); the frame takes the
      buckets in ascending order, the later declaration first within a
      bucket; nested blocks follow their enclosing scope, and `this` comes
      after every named local. This is the model the homm2 project
      reverse-engineered for MSVC 4.2 (homm2/core/od_slots.py: C1XX's
      identifier lexer and C2's per-scope symbol table) and validated on
      VC6; behavior catalog E1, docs/vc6/eh-cleanup.md for the funclet
      offsets that follow it at /O2. Such a frame encodes the locals' NAMES.

  /Od /ZI   declaration order. Edit and continue keeps a frame it can
      append to: `this` first, then every local as declared, a nested
      block's locals in place. Such a frame encodes the declaration ORDER
      and nothing of the names.

The unoptimized Simplified Chinese SoD 3.1 game is /ZI (0x40 spare frame
bytes, ebx/esi/edi always saved, and thousands of bodies byte-equal to ours
compiled /Od /ZI, offsets included): `homm3 odbuild frames` counts the
functions whose frame would differ under the bucket rule. So its frames
give the original declaration order (`odbuild diff`), not names.

Sizes are rounded up to 4; the first local sits below the saved registers
of the prologue: -4, or -0x10 behind the /GX record (fs:[0] link, handler
and state at -0xc..-4).
"""
from __future__ import annotations

from dataclasses import dataclass, field

from homm3.verify.bss_order import name_check


def bucket(name: str) -> int:
    """The 16-bucket table slot of a local's name."""
    return name_check(name) % 16


@dataclass
class Scope:
    """One block's locals in declaration order, (name, size in bytes), and
    the blocks nested in it. `after` is how many of its own locals are
    declared ahead of each nested block (for the /ZI rule, which keeps a
    nested block's locals in place)."""
    locals: list[tuple[str, int]]
    nested: list["Scope"] = field(default_factory=list)
    after: list[int] = field(default_factory=list)


def _round(size: int) -> int:
    return (size + 3) & ~3


def bucket_frame(scope: Scope, *, eh: bool = False, this: bool = False) -> dict[str, int]:
    """Frame offsets under the bucket rule (no /ZI)."""
    out: dict[str, int] = {}
    at = -0xc if eh else 0

    def walk(s: Scope):
        nonlocal at
        order = sorted(range(len(s.locals)), key=lambda i: (bucket(s.locals[i][0]), -i))
        for i in order:
            name, size = s.locals[i]
            at -= _round(size)
            out[name] = at
        for inner in s.nested:
            walk(inner)
    walk(scope)
    if this:
        out["this"] = at - 4
    return out


def zi_frame(scope: Scope, *, eh: bool = False, this: bool = False) -> dict[str, int]:
    """Frame offsets under /ZI: declaration order."""
    out: dict[str, int] = {}
    at = -0xc if eh else 0
    if this:
        at -= 4
        out["this"] = at

    def walk(s: Scope):
        nonlocal at
        after = list(s.after) + [len(s.locals)] * (len(s.nested) - len(s.after))
        for i, (name, size) in enumerate(s.locals):
            for k, inner in enumerate(s.nested):
                if after[k] == i:
                    walk(inner)
            at -= _round(size)
            out[name] = at
        for k, inner in enumerate(s.nested):
            if after[k] >= len(s.locals):
                walk(inner)
    walk(scope)
    return out


def slot_order(names: list[str]) -> list[str]:
    """One scope's names, given in declaration order, in bucket-rule frame
    order (highest address first)."""
    return [names[i] for i in sorted(range(len(names)), key=lambda i: (bucket(names[i]), -i))]


def rule_of(declared: list[str], observed: list[str]) -> str:
    """Which rule put one scope's locals (declared in `declared` order) in
    the `observed` frame order: "zi", "bucket", "both" or "neither"."""
    zi = observed == declared
    hashed = observed == slot_order(declared)
    return "both" if zi and hashed else "zi" if zi else "bucket" if hashed else "neither"
