"""Read cc_wrap's compile receipts against a unit's manifest flags.

cc_wrap appends the precompiled-header file to a /YX, /Yc or /Yu compile
(`/Fp<obj>.pch`, or a header's shared `.pch`: cc_wrap.precompiled_header)
and records the flags it ran. A verifier knows the unit's manifest flags,
so comparing them exactly judged every precompiled-header object stale.
This lives outside compile_receipt.py on purpose: that module (like
cc_wrap.py) is an input of every receipt, and editing it recompiles every
object.
"""
from __future__ import annotations

import json
from pathlib import Path

from homm3.core import compile_receipt


def same_flags(recorded, expected) -> bool:
    """Whether recorded compile flags are `expected` as cc_wrap ran them:
    equal once the /Fp file cc_wrap added is set aside."""
    expected = list(expected)
    return [flag for flag in recorded
            if not (flag.upper().startswith('/FP') and flag not in expected)] == expected


def current(out, *, flags, required, hashes=None):
    """compile_receipt.current for an object compiled with manifest `flags`."""
    found = compile_receipt.current(out, flags=flags, required=required, hashes=hashes)
    if found is not None:
        return found
    try:
        recorded = json.loads(Path(str(out) + '.inputs.json').read_text())['flags']
    except (OSError, ValueError, KeyError, TypeError):
        return None
    if (not isinstance(recorded, list) or recorded == list(flags)
            or not same_flags(recorded, flags)):
        return None
    return compile_receipt.current(out, flags=recorded, required=required, hashes=hashes)
