"""The claim macros of include/Game/va.h, defined once for every scanner.

A claim block is the run of claim-macro lines directly above a definition,
one macro per line, in this order (each optional):

    VA(addr, size)                Windows retail claim
    VA_AT(image, addr, size)      the same body in another image
    DC_ADDRESS(offset, size)      Dreamcast procedure (repeatable)
    DC_LOC(line, size)               Dreamcast source position and extent
    MAC_ADDRESS(offset, size)     Classic Mac body
    OD_ADDRESS(addr, size)        the /Od SoD 3.1 game's body (homm3 odbuild claims)

plus the compiler-generated forms (VA_COMPGEN, VA_COMPGEN_AT,
MAC_COMPGEN_ADDRESS). ``DC_LOC`` is evidence, not an address: it names no
target, so it never pairs, labels or fingerprints anything. Scanners that
walk a block must step over it; scanners that strip annotations before
hashing or comparing source must strip it too.
"""
from __future__ import annotations

import re

#: Address claims on functions (and their compiler-generated forms).
ADDRESS_MACROS = ("VA", "VA_AT", "VA_COMPGEN", "VA_COMPGEN_AT", "DC_ADDRESS",
                  "MAC_ADDRESS", "MAC_COMPGEN_ADDRESS")
#: Claim lines that carry evidence but no address.
EVIDENCE_MACROS = ("DC_LOC", "OD_ADDRESS")
#: Every macro a function's claim block may contain.
CLAIM_MACROS = ADDRESS_MACROS + EVIDENCE_MACROS
#: Claims after a VA that name other targets or evidence, never the Windows
#: implementation: a ledger fingerprint starts after them.
NON_WINDOWS_MACROS = ("DC_ADDRESS", "DC_LOC", "MAC_ADDRESS", "MAC_COMPGEN_ADDRESS",
                      "OD_ADDRESS")
#: Data claims, which also stand above the declaration they annotate.
DATA_MACROS = ("DATA", "DATA_COMPGEN_GUARD")


def alternation(names) -> str:
    """A regex group matching any of `names` as a whole identifier."""
    return r"(?:%s)" % "|".join(sorted(names, key=len, reverse=True))


#: ``DC_LOC(line, size)`` with its two decimal arguments.
LOC_RE = re.compile(r"\bLOC\s*\(\s*(\d+)\s*,\s*(\d+)\s*\)")
#: A whole ``DC_LOC`` line, optionally with a trailing comment.
LOC_LINE_RE = re.compile(r"^[ \t]*DC_LOC\s*\(\s*(\d+)\s*,\s*(\d+)\s*\)[ \t]*(?://[^\n]*)?$",
                         re.M)
_LOC_LINES = re.compile(r"^[ \t]*DC_LOC\s*\(\s*\d+\s*,\s*\d+\s*\)[^\n]*(?:\n|\Z)", re.M)


def strip_loc(text: str) -> str:
    """`text` without its DC_LOC lines: what a source fingerprint hashes, so a
    DC_LOC added, moved or corrected never changes a score row's identity."""
    return _LOC_LINES.sub("", text) if "DC_LOC" in text else text


#: A line that opens with a function claim macro (address or evidence).
CLAIM_LINE_RE = re.compile(r"^\s*%s\s*\(" % alternation(CLAIM_MACROS))
#: Line prefixes (after `strip()`) of every function claim macro.
CLAIM_LINE_PREFIXES = tuple(f"{name}(" for name in CLAIM_MACROS)
