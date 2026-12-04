"""Shared compiler-name normalization for Gruntz's model on VC6 inputs.

VC6 keeps Clang's array Q spelling and emits file statics with their COFF
name (without VC5's extra $S wrapper). Volatile ordinals in emitted local
statics still normalize for joins. Source declarations own identities.
"""

from __future__ import annotations

import functools
import hashlib
import re

#: clang's top-level-array storage class, at the mangled storage-class digit.
ARRAY_STORAGE = re.compile(r"@@([0-9])Q")
#: cl's per-object CodeView counter on a TU-local datum. Every occurrence is
#: volatile, not just the trailing one (a function-local static's guard byte is
#: spelled `?$S<n>@?<scope>??<fn>@4EA$S<n>`). A name that is NOTHING BUT `$S<n>`
#: is not this: that is the rva-keyed spelling `discriminate` produces.
STATIC_ORDINAL = re.compile(r"(?<=.)\$S[0-9]+(?=@|$)")
#: cl's lexical-scope number in a function-local static's mangled name. MSVC
#: spells 1..10 as the digits `0`..`9` and larger values in hex as `A..P@`.
LOCAL_STATIC_SCOPE = re.compile(r"@\?(?:[0-9]|[A-P]+@)\?\?")
#: the scope spelling both sides agree on - clang's, for the one scope we model.
CANONICAL_SCOPE = "@?1??"
# VC5 encodes a source-file anonymous namespace as ?%<absolute cpp path><nonce>@.
# Only a namespace declared in a repository .cpp can be identified from this
# spelling alone. A header path does NOT identify its instantiating TU.
ANONYMOUS_NAMESPACE = re.compile(r"\?%([^@]+?\.(?:cpp|cxx|cc))([0-9]+)@")


def _inferred_sources() -> dict[str, str]:
    from homm3.core import common
    return _inferred_sources_at(common.HOMM3_DIR)


# Keyed on the checkout: tests point common.HOMM3_DIR at temporary roots, and
# a table cached from one root must not answer for another.
@functools.lru_cache(maxsize=4)
def _inferred_sources_at(root) -> dict[str, str]:
    from homm3.core import retail_source
    return retail_source.inferred_sources(root)


def _is_source(relative: str) -> bool:
    from homm3.core import images
    return images.is_source(relative)


def _tree_identity(path: str) -> str | None:
    """The checkout-relative path of a source spelled with its checkout
    (`.../src/Game/hero.cpp`, `.../vendor/victor/victor.cpp`): from its last
    `src` or reconstructed vendor directory on. None for any other path."""
    from homm3.core import images
    padded = "/" + path
    at = max(padded.rfind("/" + tree + "/") for tree in ("src", *images.RECONSTRUCTED))
    return padded[at + 1:] if at >= 0 else None


def anonymous_namespaces(name: str) -> str:
    """Stable TU identity for source-file anonymous namespaces, never headers.

    Keep the source path below src/, discarding only the checkout prefix and
    compiler nonce; a path the build presents the source under instead
    (retail's directory, homm3.core.retail_source) names the same source. Standard MSVC anonymous-namespace syntax carries the hash.
    This is a comparison/claim spelling; the linker consumes the untouched obj.
    """
    def replace(match: re.Match) -> str:
        path = re.sub(r"/+", "/", match[1].replace("\\", "/"))
        identity = _tree_identity(path)
        if identity is None:
            # A unit compiled from an inferred retail directory
            # (config/retail/[<image>/]compile-paths.tsv) is still that
            # repository source.
            identity = _inferred_sources().get(match[1].lower())
            if identity is None or not _is_source(identity):
                return match[0]
        digest = hashlib.sha256(identity.encode("utf-8")).hexdigest()[:16]
        return "?A0x" + digest + "@"
    return ANONYMOUS_NAMESPACE.sub(replace, name)


#: a virtual-call thunk named as a template argument: Clang qualifies it with
#: its class (`??_9CDC@@$BCM@AE`), VC6 does not (`??_9@$BCM@AE`).
VCALL_THUNK = re.compile(r"\?\?_9(?:[A-Za-z_]\w*@)+@\$B")


def vcall_thunks(name: str) -> str:
    """VC6's spelling of the virtual-call thunks a Clang name mentions."""
    return VCALL_THUNK.sub("??_9@$B", name)


def decorate(name: str) -> str:
    """The i386 COFF global prefix LLVM applies to a name it did not mangle."""
    return name if name.startswith("?") else "_" + name


def mask(name: str) -> str:
    """`name` with every volatile cl ordinal reduced to its canonical form."""
    name = re.sub(r"\$RVA[0-9a-f]+$", "", name)
    if re.fullmatch(r'_?\$S[0-9]+', name):
        return name
    return LOCAL_STATIC_SCOPE.sub(
        CANONICAL_SCOPE, STATIC_ORDINAL.sub("$S", anonymous_namespaces(name)))


def func(name: str, *, decorated: bool = False) -> str:
    """cl 5.0's spelling for a clang-proposed FUNCTION name."""
    out = ARRAY_STORAGE.sub(r"@@\1P", name)
    return mask(out if decorated else decorate(out))


#: A namespace-scope or static-member REFERENCE variable: the storage digit
#: (`0`..`2` static member by access, `3` global), the reference type code
#: `A` and its own cv modifier. Clang writes the referent's cv as the
#: trailing storage class (`const T (&x)[N]` -> `...@@B`); cl 12.00 writes
#: `A` for every reference, in the defining and the consuming objects alike
#: (`?g_spellTraits@@3AAY0FB@$$CBUSSpellTraits@@A`).
REFERENCE_DATA = re.compile(r"^(\?[^@].*?@@[0-3]A[A-D].*)[B-D]$")


def data(name: str, *, internal: bool, decorated: bool = False) -> str:
    """VC6 DATA spelling from a Clang declaration; linkage needs no wrapper."""
    out = name if decorated else decorate(name)
    out = REFERENCE_DATA.sub(r"\1A", out)
    if internal and out.startswith("?") and LOCAL_STATIC_SCOPE.search(out):
        out = "_" + out
    return mask(out)


def vc5_data(name: str, *, internal: bool) -> str:
    """cl 11's spelling of a `data()` name, for units compiled by VC5.

    VC5 spells an array's storage `P` where cl 12 and Clang write `Q`, and
    gives a file-static datum its C name plus a `$S<n>` ordinal, masked here
    to the `$S` family (pinned by victor.obj's g_victorLeadingBits and
    g_victorJpegZigzagOrder).
    """
    out = ARRAY_STORAGE.sub(r"@@\1P", name)
    if internal and not out.startswith("?") and not out.endswith("$S"):
        out += "$S"
    return out


def namespace_static(identifier: str) -> str:
    """cl 12 spells explicit namespace statics as C names, `_identifier`.
    This includes named namespaces and header definitions redeclared extern.
    Without `static`, cl mangles an anonymous scope as `?%<path>@`, while
    Clang mangles both as `?A0x<hash>@`. Retail-pinned by rmg.obj's
    g_rmgLandRiverDeltaIndex, g_rmgTownNativeTerrains and g_rmg*Names."""
    return "_" + identifier


def discriminate(name: str, rva: int, *, internal: bool = False) -> str | None:
    """`name` respelled for one rva, or None when the family has no room.

    Only the `$S` family carries a discriminator: the ordinal slot cl fills
    with a per-object counter takes the retail rva instead, so the spelling is
    unique image-wide and `mask` still folds it onto the shared family.
    """
    if internal:
        return f"{name}$RVA{rva:x}"
    return f"{name}{rva}" if name.endswith("$S") else None
