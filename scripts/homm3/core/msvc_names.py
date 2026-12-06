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
#: the same, capturing the encoded number.
_SCOPE_NUMBER = re.compile(r"@\?([0-9]|[A-P]+@)\?\?")
#: the scope spelling both sides agree on - clang's, for the one scope we model.
CANONICAL_SCOPE = "@?1??"
#: A function-local static's declaration rank among the same-named statics of
#: its function, when it is not the first (`?x@?1??f@@YAXXZ@4HA$DECL2`).
#:
#: The two compilers number the scope differently (docs/vc6/data-layout.md,
#: "Function-local static names"): cl writes how many scopes the function has
#: opened so far, so the number never decreases in declaration order but its
#: value moves with every block above it, and two statics can even tie; clang
#: numbers the same-named statics of a function 1, 2, 3 in declaration order.
#: The rank is the identity both share. The first keeps CANONICAL_SCOPE alone,
#: so a name without a same-named sibling is spelled as it always was.
DECL_RANK = re.compile(r"\$DECL([0-9]+)(?=(?:\$S[0-9]*)?(?:\$RVA[0-9a-f]+)?$)")
#: the suffixes a rank precedes: VC5's file-static `$S<n>` and the model's
#: `$RVA` discriminator (`discriminate`).
_RANK_TAIL = re.compile(r"(?:\$S[0-9]*)?(?:\$RVA[0-9a-f]+)?$")
#: a function-local static's guard byte (`?$S27@?1??f@@...@4EA`): named by
#: cl's own counter, outside the ranking.
_GUARD = re.compile(r"_?\?\$S[0-9]*@")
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
    (`.../src/Game/hero.cpp`, `.../vendor/victor-4.12/victor.cpp`): from its last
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


def scope_number(name: str) -> int | None:
    """The decoded number of the first local-static scope in `name` (its own
    scope: the function's, for a static of a local class's method), or None.
    MSVC encodes 1..10 as `0`..`9` and other values as hex digits `A`..`P`
    closed by `@`."""
    match = _SCOPE_NUMBER.search(name)
    if match is None:
        return None
    token = match[1]
    if token.isdigit():
        return int(token) + 1
    value = 0
    for character in token[:-1]:
        value = value * 16 + ord(character) - ord("A")
    return value


def decl_rank(name: str) -> int:
    """The declaration rank a canonical spelling carries (1 without one)."""
    match = DECL_RANK.search(name)
    return int(match[1]) if match else 1


def with_rank(name: str, rank: int) -> str:
    """`name` carrying declaration rank `rank`, ahead of any `$S`/`$RVA` tail;
    rank 1 is the bare spelling."""
    name = DECL_RANK.sub("", name)
    if rank <= 1:
        return name
    tail = _RANK_TAIL.search(name)
    return f"{name[:tail.start()]}$DECL{rank}{name[tail.start():]}"


def rankable(name: str) -> bool:
    """A raw function-local static (or local-class member) spelling that has
    no declaration rank yet. Guard bytes stay outside: cl's `$S` counter names
    them and the guard machinery binds them by body."""
    return (LOCAL_STATIC_SCOPE.search(name) is not None
            and DECL_RANK.search(name) is None and "$RVA" not in name
            and not _GUARD.match(name))


def local_static_ranks(entries) -> tuple[dict, set]:
    """Declaration ranks of one object's function-local statics.

    `entries` holds `(key, raw name, tie order)` for the object's symbols;
    the tie order is the definition order of statics whose names are equal
    (VC6 lays `.data`/`.rdata` out in definition order), or None where the
    object does not record it (`.bss`, an undefined symbol). Names that `mask`
    folds together form one function's family; ordered by cl's scope number,
    which never decreases in declaration order, the n-th member has rank n.
    Returns ({key: rank}, keys whose rank a tie left undecided). A name that
    is not `rankable` takes no rank.
    """
    families: dict[str, list] = {}
    for key, name, order in entries:
        if rankable(name):
            families.setdefault(mask(name), []).append((scope_number(name), name, order, key))
    ranks, ambiguous = {}, set()
    for members in families.values():
        if len(members) == 1:
            ranks[members[0][3]] = 1
            continue
        groups: dict[int, list] = {}
        for member in members:
            groups.setdefault(member[0], []).append(member)
        rank = 0
        for number in sorted(groups):
            tied = groups[number]
            if len(tied) > 1 and len({name for _n, name, _o, _k in tied}) == len(tied):
                # distinct spellings at one scope number differ by cl's `$S`
                # counter alone, which counts in definition order
                tied.sort(key=lambda m: ([int(n) for n in re.findall(r"\$S([0-9]+)", m[1])],
                                         m[1]))
            elif len(tied) > 1:
                if any(order is None for _n, _name, order, _k in tied):
                    ambiguous.update(key for _n, _name, _o, key in tied)
                tied.sort(key=lambda m: (m[2] is None, m[2] if m[2] is not None else 0))
            for member in tied:
                rank += 1
                ranks[member[3]] = rank
    return ranks, ambiguous


def mask_names(names) -> dict[str, str]:
    """{name: masked identity} for the names ONE object defines.

    `mask` alone folds the same-named statics of one function together
    (the scope number is all that tells them apart, and its value is cl's);
    here each keeps its declaration rank (`with_rank`). Equal raw spellings
    are one name, so a set cannot hold a tie (`local_static_ranks`)."""
    names = set(names)
    ranks, _ambiguous = local_static_ranks((name, name, None) for name in names)
    return {name: with_rank(mask(name), ranks[name]) if name in ranks else mask(name)
            for name in names}


def func(name: str, *, decorated: bool = False) -> str:
    """cl 5.0's spelling for a clang-proposed FUNCTION name."""
    out = ARRAY_STORAGE.sub(r"@@\1P", name)
    return mask(out if decorated else decorate(out))


#: A namespace-scope or static-member REFERENCE variable: the storage digit
#: (`0`..`2` static member by access, `3` global), the reference type code
#: `A` and its own cv modifier. cl 12.00 repeats that modifier as the
#: trailing storage class, in the defining and the consuming objects alike:
#: a reference to an array of const elements is `AA`, storage `A`
#: (`?g_spellTraits@@3AAY0FB@$$CBUSSpellTraits@@A`), a reference to a const
#: pointer `AB`, storage `B` (`?kCaptionStr@SNewCampaignDlgText@@3ABQBDB`).
#: Clang writes the referent's own cv instead (`const T (&x)[N]` -> `...@@B`).
#: Only the variable's own `@@` counts (the first one): a function-local
#: static's name carries its function's signature, whose `@@0AB...` must
#: not be taken for a reference (`?defense_estimates@?1??AI_value_of_combat@@
#: YIJPBVhero@@0ABVarmyGroup@@...@4PANA` keeps its `A`).
REFERENCE_DATA = re.compile(r"^(\?[^@](?:(?!@@).)*@@[0-3]A([A-D]).*)[A-D]$")


def data(name: str, *, internal: bool, decorated: bool = False,
         rank: int | None = None) -> str:
    """VC6 DATA spelling from a Clang declaration; linkage needs no wrapper.

    A function-local static carries its declaration `rank` (DECL_RANK):
    given, or else read from clang's scope number. Clang's code generator
    writes the rank there; libclang's cursor mangling writes `?1?` for every
    static, so a cursor's caller counts it
    (`retail_labels.data.static_local_ranks`)."""
    out = name if decorated else decorate(name)
    out = REFERENCE_DATA.sub(r"\1\2", out)
    if internal and out.startswith("?") and LOCAL_STATIC_SCOPE.search(out):
        out = "_" + out
    if rank is None:
        # clang's emitted scope number is the declaration rank plus one
        number = scope_number(out)
        rank = number - 1 if number else 1
    return with_rank(mask(out), rank) if LOCAL_STATIC_SCOPE.search(out) else mask(out)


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
