#!/usr/bin/env python3
"""homm3.retail_labels.source - per-TU source-claim extraction.

    homm3 labels [--unit U ...] [--all]

The extraction universe is the sorted regular C/C++ files directly under
src/, NOT the manifest (see the package docstring).

EVERY MACRO IS SCANNED BY BALANCED PARENS, never per line (the mechanism
ported from gruntz). DATA_COMPGEN sits in EXPRESSION position, so
clang-format wraps its argument list across lines and may put two on one
line; VA_COMPGEN's four arguments wrap for the same reason. The per-line
regex scan this replaced required a macro's whole argument list on the
head's own line and dropped every wrapped site SILENTLY - 18 addresses,
present, valid and intended, contributing nothing with no error and no
warning. `check_completeness` is the oracle that makes that
unreintroducible, and it carries its own negative control (`selftest`).

Per TU, the mechanisms are otherwise unchanged from the pre-port
homm3.build.labels:

  VA(0xva, size)      lexical scan (comments/strings blanked); the claim's
                      working name derives from the DECLARATOR that follows
                      (source-as-authority). Fatal: an address below the
                      image base or off a carved function entry, and an
                      orphan annotation with no declaration below it (the
                      gruntz orphan-annotation incident).
  VA_COMPGEN          compiler-generated bodies (static-init dispatch,
                      atexit, scalar deleting dtors, ...) - the claim is
                      named __h3cg$<unit>$<kind>$<owner>; unknown kinds die.
  DATA(0xva)          data claim, dense working name data_<rva>. On a
                      HEADER extern it claims retail's own datum, which
                      this build never defines - a different channel; the
                      model gates those, this module does not.
  DATA_COMPGEN(_GUARD) compiler-generated data pins, named
                      __h3cg$<unit>$...$<name>. Repeated expansions of
                      one pooled datum COALESCE - the VALUE is the claim,
                      so only a disagreeing value is a defect - both
                      within a TU (here) and across TUs (the model, on
                      the agreement this module proves).

THE NAME BINDING (extraction's second, join-bearing concern - as in
gruntz). Two mechanisms, in strict precedence:

  src-VA+ir    clang IR (homm3.core.clang). `@llvm.global.annotations`
               pairs the VA() string DIRECTLY with the function's
               MSVC-mangled symbol, so there is no positional join - an
               inline header definition cannot steal a nearby address -
               and no lossy demangle key, so two functions that normalize
               to one spelling cannot swap names. The proposed name is
               then CONFIRMED against cl's own base obj, accepting only
               the compiler-specific anonymous-namespace encoding as an
               alternate spelling. An active inline with an existing banked
               carrier keeps its source identity when no body is emitted.
               cl's object is therefore a
               CONFIRMER, never an answerer - a stale artifact can no
               longer supply a name the current source has stopped
               producing; it can only fail to confirm, which is reported.

  src-VA+base  the lexical declarator + base-obj key join, kept for the
               claims IR structurally cannot reach: the `#if 0 //
               @carcass` claim-only stubs whose real definition lives in
               a header or in the STL (no compiler sees those bodies) and
               any TU clang cannot parse. This is the mechanism the IR
               channel exists to retire, so what it still binds is
               counted and reported rather than assumed sound.

The fragment keeps the RAW declarator name alongside the bound spelling
because the model's scan-order dedup replays over raw names, exactly as
the monolith did.

Fragments (build/gen/claims/<unit>.tsv) are written atomically and
content-idempotently; a stale fragment whose src file vanished is pruned
on a full run. Fragment freshness follows the base objs: run after a
build (the `homm3 delink` chain does).
"""

from __future__ import annotations

import bisect
import hashlib
import itertools
import os
import re
import struct
import sys
from functools import lru_cache
from pathlib import Path

from homm3.core import clang, common, msvc_names
from homm3.core.claim_macros import CLAIM_MACROS, alternation
from homm3.core.tsv import write as write_tsv
from homm3.retail_labels.fragments import FRAGMENTS, HEADER, fragment_path
from homm3.core.images import path as _image_path

SRC_DIR = common.HOMM3_DIR / "src"
SOURCE_SUFFIXES = frozenset({".c", ".cc", ".cpp", ".cxx"})

#: Macro HEADS - the name and its opening paren, nothing more. The
#: argument list is then taken by balanced-paren matching
#: (`macro_invocations`), never by a per-line regex: the argument lists
#: WRAP. Spelled `\s*` between name and paren so the scanner is at least
#: as permissive as `MACRO_SITE_RE`, the completeness sweep's own probe -
#: a site the sweep can see but the scanner cannot reach would make the
#: gate unsatisfiable.
#:
#: VA and VA_COMPGEN stay anchored to the start of a line: they are
#: statement-position attributes that precede a declarator, and the
#: anchor is what keeps the declarator scan meaningful. Anchoring the
#: HEAD costs nothing now that the arguments may wrap past it.
VA_HEAD_RE = re.compile(r"(?m)^[ \t]*VA\s*\(")
VA_COMPGEN_HEAD_RE = re.compile(r"(?m)^[ \t]*VA_COMPGEN\s*\(")
DATA_HEAD_RE = re.compile(r"\bDATA\s*\(")
DATA_COMPGEN_HEAD_RE = re.compile(r"\bDATA_COMPGEN\s*\(")
DATA_COMPGEN_GUARD_HEAD_RE = re.compile(r"\bDATA_COMPGEN_GUARD\s*\(")
#: Claims nothing about the retail image, so it emits no row - indexed
#: only so its own wrapped continuation lines are never mistaken for the
#: declarator a VA() above it is looking for.

#: macro -> (head, arity, prototype). Iteration order is irrelevant; rows
#: come out in TEXT order (see scan_file).
MACRO_HEADS = {
    "VA": (VA_HEAD_RE, 2, "VA(addr, size)"),
    "VA_COMPGEN": (VA_COMPGEN_HEAD_RE, 4,
                   "VA_COMPGEN(addr, size, kind, owner)"),
    "DATA_COMPGEN_GUARD": (DATA_COMPGEN_GUARD_HEAD_RE, 3,
                           "DATA_COMPGEN_GUARD(addr, name, owner)"),
    "DATA_COMPGEN": (DATA_COMPGEN_HEAD_RE, 3,
                     "DATA_COMPGEN(addr, name, value)"),
    "DATA": (DATA_HEAD_RE, 1, "DATA(addr)"),
}

ADDR_ARG_RE = re.compile(r"0x[0-9a-fA-F]+$")
SIZE_ARG_RE = re.compile(r"0x[0-9a-fA-F]+$|\d+$")
IDENT_ARG_RE = re.compile(r"[A-Za-z_]\w*$")
#: A VA_COMPGEN owner may name a datum in a namespace (`SNewCampaignDlgText::
#: kCaptionStr`): its claim name spells the path with `__` separators.
OWNER_ARG_RE = re.compile(r"[A-Za-z_]\w*(?:::[A-Za-z_]\w*)*$")
#: Claim lines a VA's declarator walk steps over (DC_LOC is evidence, no label).
ANNOTATION_RE = re.compile(
    r"^\s*%s\s*\(" % alternation((*CLAIM_MACROS, "DATA")))
#: `VA_AT(image, addr, size)`: where a shared source's definition sits in
#: another image. The game never reads it; that image reads it as its VA.
VA_AT_HEAD_RE = re.compile(r"(?m)^[ \t]*VA_AT\s*\(")
#: `VA_COMPGEN_AT(image, addr, size, kind, owner)`: a shared source's
#: compiler-generated body in another image, which that image reads as its
#: VA_COMPGEN (a static destructor or template instance its placement
#: cannot name).
VA_COMPGEN_AT_HEAD_RE = re.compile(r"(?m)^[ \t]*VA_COMPGEN_AT\s*\(")
#: Each image-scoped head and the game head an image reads it as.
IMAGE_CLAIM_HEADS = ((VA_AT_HEAD_RE, "VA("), (VA_COMPGEN_AT_HEAD_RE, "VA_COMPGEN("))
#: The claims a shared source spells in the game's address space.
GAME_CLAIM_HEADS = (VA_HEAD_RE, VA_COMPGEN_HEAD_RE, DATA_COMPGEN_GUARD_HEAD_RE,
                    DATA_COMPGEN_HEAD_RE, DATA_HEAD_RE)
DECLARATOR_RE = re.compile(r"([~\w:]+(?:<[^<>()]*>)?)\s*\(")
# Deliberately bounded comparison-operator spellings. Generic C++ declarator
# parsing is still outside this scanner's contract, but operator==/operator!=
# are real source identities carried by VC6's ??8/??9 publics and must not
# collapse to a flat return-type-prefixed working label.
OPERATOR_EQUAL_RE = re.compile(
    r"([~\w:]+(?:<[^<>()]*>)?)::operator\s*==\s*\(")
OPERATOR_NOT_EQUAL_RE = re.compile(
    r"([~\w:]+(?:<[^<>()]*>)?)::operator\s*!=\s*\(")
# Written call operators own ordinary VA annotations. Keep the owner in the
# lexical fallback too; they are not compiler-generated functor machinery.
CALL_OPERATOR_RE = re.compile(
    r"(?<![\w:])(?P<owner>[A-Za-z_]\w*(?:::[A-Za-z_]\w*)*)::"
    r"operator\s*\(\s*\)\s*\(")
# Keep value-operator identities distinct from the return type and from each
# other. Only simple member/namespace owners are admitted here; template
# owners still require the IR channel or a dedicated template key.
VALUE_OPERATOR_RE = re.compile(
    r"(?<![\w:])(?:(?P<owner>[A-Za-z_]\w*(?:::[A-Za-z_]\w*)*)::)?"
    r"operator\s*(?P<token>\+=|[+*/<-])\s*\(")
VALUE_OPERATOR_NAMES = {
    "+": "plus", "-": "minus", "*": "multiply", "/": "divide",
    "<": "less", "+=": "plus_assign",
}
VALUE_OPERATOR_CODES = {
    "H": "plus", "G": "minus", "D": "multiply", "K": "divide",
    "M": "less", "Y": "plus_assign",
}
# MSVC special members render with backticks: Cls::`scalar deleting
# destructor'(...), `default constructor closure'(...)
SPECIAL_RE = re.compile(r"([\w:]+)::`([^'`]+)'\s*\(")
# A VA on MFC's BEGIN_MESSAGE_MAP claims the GetMessageMap the macro
# defines first; its working label names that member (the IR channel
# binds the exact symbol, see ir_message_map_names).
MESSAGE_MAP_RE = re.compile(r"^\s*BEGIN_MESSAGE_MAP\s*\(\s*([A-Za-z_]\w*)\s*,")
# ...and one on IMPLEMENT_DYNCREATE claims the CreateObject it defines
# first (its GetRuntimeClass is a RUNTIME_CLASS_GETTER VA_COMPGEN claim).
DYNCREATE_RE = re.compile(r"^\s*IMPLEMENT_DYNCREATE\s*\(\s*([A-Za-z_]\w*)\s*,")
# Template argument list in a source declarator: `vector<int>::begin` ->
# `vector::begin`. Applied to a fixed point so nested lists collapse.
# Template arguments never take part in the join key (the mangled side
# cannot be parsed back to them without a full demangler), so both sides
# normalize them away - see TEMPLATE_MEMBER_RE.
TEMPLATE_ARGS_RE = re.compile(r"<[^<>]*>")
# One MSVC-mangled member of a class template: `?begin@?$vector@HV?$allo
# cator@H@std@@@std@@QAEPAHXZ` -> member `begin`, template `vector`,
# enclosing namespace `std`. The lazy middle skips the argument list
# without parsing it; a shape this does not match simply fails to join
# (a missed rename, never a wrong one).
TEMPLATE_MEMBER_RE = re.compile(r"^\?(\w+)@\?\$(\w+)@.*?@(\w+)@@")
GLOBAL_TEMPLATE_MEMBER_RE = re.compile(r"^\?(\w+)@\?\$(\w+)@.*@@@@")
IDENT_RE = re.compile(r"[^0-9A-Za-z_]+")
#: VC6's builtin-type letters, for the containers whose element is a
#: primitive and therefore carries no class name to key on.
#: The tail of an MSVC COPY constructor: one parameter, `const <self>&`,
#: written as a back-reference to the class's own name (`ABV0` plus the
#: qualifier chain - `ABV0@` unqualified, `ABV01@` inside one namespace).
#: It is what separates a compiler-generated copy ctor from every other
#: ctor in the same overload group; an allocator-taking ctor whose argument
#: is a DIFFERENT class spells its own name after `ABV` and never matches.
COPY_CTOR_TAIL_RE = re.compile(r"@AB[VU]0\d*@@Z$")
DEQUE_PRIMITIVE_ELEMENT = {"C": "signed_char", "D": "char",
                           "E": "unsigned_char", "F": "short",
                           "G": "unsigned_short", "H": "int",
                           "I": "unsigned_int", "J": "long",
                           "K": "unsigned_long",
                           # bool is VC6's two-letter `_N`; only the
                           # vector and scalar-construct matchers below
                           # read it.
                           "_N": "bool"}

#: A deque element code in a mangled name: a builtin's single letter or an
#: enum (`W4SpellID@@`, the army's spell queue).
DEQUE_ELEMENT_CODE = r"([CDEFGHIJK]|W4[A-Za-z_]\w*@@)"


def _deque_element(code: str):
    """The claim owner spelling for a DEQUE_ELEMENT_CODE match."""
    if code.startswith("W4"):
        return code[2:-2].lower()
    return DEQUE_PRIMITIVE_ELEMENT.get(code)
#: Class templates over ONE type argument whose destructor VC6 emits as a
#: COMDAT, and whose `??1` mangling therefore keys to the shared
#: `<template>_<template>@dtor` group for every instantiation at once (the
#: generic dtor arm at the foot of `_demangle_key` keeps only the stable
#: template name). A TU holding two instantiations of one of these gets an
#: ambiguous group the positional zip and `_size_pairing` both fail on, so
#: `_template_element_pairing` splits it by the element the CLAIM names -
#: spelled `<Element>_<template>`, the same two-part owner `hero_vector`
#: established for the shared vector-constructor group.
#: Keys are the LOWERCASED spelling a claim owner carries; values are the
#: template's real casing, which is what the mangled name spells.
#: `CAutoArray` needs both halves - `??1` AND the `??_G` scalar deleting
#: destructor - because its two instantiations are NOT ICF-folded (each
#: stores its own vftable) yet still share one join key.
#: `set` is keyed by its element, its first argument (the comparison and
#: allocator are the defaults): the map editor's MapView.obj and
#: HeroPropsGeneralPage.obj each emit two five-byte `~set` jumps to their
#: trees' destructors.
SINGLE_ARG_TEMPLATE_DTORS = {"auto_ptr": "auto_ptr",
                             "cautoarray": "CAutoArray",
                             "set": "set"}
#: The claim markers a `<Element>_<template>` owner is honoured on, and the
#: mangled prefix each one's symbols carry.
TEMPLATE_DTOR_MARKERS = {"$implicit_dtor$": "??1", "$class_dtor$": "??1",
                         "$scalar_deleting_dtor$": "??_G"}
#: The char-instantiated stream and string members VC6 emits as COMDATs.
#: Every one of these templates exists only as `<char, char_traits<char>,
#: allocator<char>>` in this image, so the instantiation carries no useful
#: owner and they all key "char" - the spelling `stringbuf_overflow` and
#: `basic_string_assign_ptr_size` already established. Entries are
#: (mangled prefix, required mangled suffix or None, key suffix); the
#: suffix is what separates two overloads of one member.
CHAR_STREAM_MEMBERS = (
    ("?_Iput@?$num_put@D", None, "num_put_iput"),
    ("?_Fput@?$num_put@D", None, "num_put_fput"),
    ("?_Rep@?$num_put@D", None, "num_put_rep"),
    # num_put::do_put is SIX overloads separated only by the final
    # parameter letter (_N bool, J long, K unsigned long, N double,
    # O long double, PBX const void*). They share one key deliberately:
    # claimed together they form a six-member overload group, which the
    # join zips by RVA order against COFF order - and the two arms whose
    # sizes are unique (bool 658 B, const void* 448 B) sit at the ends of
    # both orders, which is what confirms the zip.
    ("?do_put@?$num_put@D", None, "num_put_do_put"),
    # numpunct<char>'s three string accessors and their three virtual
    # implementations. All six bodies are near-identical, so the pairing is
    # made on the member offset each `do_` reads (_Gr at +8, _Nf at +0x10,
    # _Nt at +0x14, straight out of VC6's own <xlocnum>) and on the vtable
    # slot each public wrapper calls through (slots 3/4/5 of vtbl_245728).
    # do_decimal_point and do_thousands_sep are slots 1 and 2 of the same
    # vtbl_245728 - `mov al,[ecx+0xc] / ret` and `mov al,[ecx+0xd] / ret`,
    # the `_E _Dp, _Ks` pair <xlocnum> declares right after `char *_Gr`.
    # Without their own arms the generic template tail reduces them to
    # `std_numpunct_do_decimal_point` / `std_numpunct_do_thousands_sep`,
    # spellings no VA_COMPGEN owner can produce.
    ("?do_decimal_point@?$numpunct@D", None, "numpunct_do_decimal_point"),
    ("?do_thousands_sep@?$numpunct@D", None, "numpunct_do_thousands_sep"),
    ("?do_grouping@?$numpunct@D", None, "numpunct_do_grouping"),
    ("?do_falsename@?$numpunct@D", None, "numpunct_do_falsename"),
    ("?do_truename@?$numpunct@D", None, "numpunct_do_truename"),
    ("?grouping@?$numpunct@D", None, "numpunct_grouping"),
    ("?falsename@?$numpunct@D", None, "numpunct_falsename"),
    ("?truename@?$numpunct@D", None, "numpunct_truename"),
    # _Tidyfac's two instantiations share one body shape and are separated by
    # the static `_Ptr` each one writes and clears.
    ("?_Save@?$_Tidyfac@V?$numpunct@D", None, "tidyfac_numpunct_save"),
    ("?_Tidy@?$_Tidyfac@V?$numpunct@D", None, "tidyfac_numpunct_tidy"),
    ("?_Save@?$_Tidyfac@V?$num_put@D", None, "tidyfac_num_put_save"),
    ("?_Tidy@?$_Tidyfac@V?$num_put@D", None, "tidyfac_num_put_tidy"),
    ("?str@?$basic_stringbuf@D", None, "stringbuf_str"),
    ("?seekoff@?$basic_stringbuf@D", None, "stringbuf_seekoff"),
    ("?seekpos@?$basic_stringbuf@D", None, "stringbuf_seekpos"),
    ("?pbackfail@?$basic_stringbuf@D", None, "stringbuf_pbackfail"),
    ("?underflow@?$basic_stringbuf@D", None, "stringbuf_underflow"),
    ("?substr@?$basic_string@D", None, "basic_string_substr"),
    ("?max_size@?$basic_string@D", "QBEIXZ", "basic_string_max_size"),
    ("?_Grow@?$basic_string@D", None, "basic_string_grow"),
    ("?_Copy@?$basic_string@D", "AAEXI@Z", "basic_string_copy"),
    ("?_Tidy@?$basic_string@D", "AAEX_N@Z", "basic_string_tidy"),
    ("?append@?$basic_string@D", "@ABV12@II@Z", "basic_string_append_str"),
    ("?append@?$basic_string@D", "@PBDI@Z", "basic_string_append_ptr"),
    ("?assign@?$basic_string@D", "@ABV12@II@Z",
     "basic_string_assign_str"),
    ("?append@?$basic_string@D", "@ID@Z", "basic_string_append_count"),
    ("?assign@?$basic_string@D", "@ID@Z", "basic_string_assign_count"),
    ("?resize@?$basic_string@D", "QAEXI@Z", "basic_string_resize"),
    ("??A?$basic_string@D", None, "basic_string_subscript"),
    ("?_Split@?$basic_string@D", None, "basic_string_split"),
    ("?erase@?$basic_string@D", None, "basic_string_erase"),
    ("?find@?$basic_string@D", None, "basic_string_find"),
    ("?_Freeze@?$basic_string@D", None, "basic_string_freeze"),
    ("?xsgetn@?$basic_streambuf@D", None, "streambuf_xsgetn"),
    ("?sputc@?$basic_streambuf@D", None, "streambuf_sputc"),
    ("?opfx@?$basic_ostream@D", None, "ostream_opfx"),
    ("??Hstd@@YA?AV?$basic_string@D", None, "basic_string_concat"),
    ("?uflow@?$basic_streambuf@D", None, "streambuf_uflow"),
    # The five remaining DEFAULTED virtuals of the stream base, all kept by
    # bottomviewsubwindow.obj alongside `uflow`, `seekoff` and `seekpos`
    # above. Their prefixes must be spelled out even though `?overflow@` and
    # `?underflow@` already have basic_stringbuf arms: those key on
    # `?$basic_stringbuf@D` and would leave the BASE class's copies at the
    # generic template tail as `std_basic_streambuf_overflow` - a spelling no
    # VA_COMPGEN owner can produce.
    ("?overflow@?$basic_streambuf@D", None, "streambuf_overflow"),
    ("?showmanyc@?$basic_streambuf@D", None, "streambuf_showmanyc"),
    ("?underflow@?$basic_streambuf@D", None, "streambuf_underflow"),
    ("?setbuf@?$basic_streambuf@D", None, "streambuf_setbuf"),
    ("?imbue@?$basic_streambuf@D", None, "streambuf_imbue"),
    ("?setg@?$basic_streambuf@D", None, "streambuf_setg"),
    ("??4?$ostreambuf_iterator@D", None,
     "ostreambuf_iterator_assign"),
    ("?_Decref@facet@locale@std@@", None, "locale_facet_decref"),
    ("?_Incref@facet@locale@std@@", None, "locale_facet_incref"),
    ("??Bid@locale@std@@", None, "locale_id_cast"),
    ("?seekoff@?$basic_streambuf@D", None, "streambuf_seekoff"),
    ("?seekpos@?$basic_streambuf@D", None, "streambuf_seekpos"),
    ("?str@?$basic_ostringstream@D", None, "ostringstream_str"),
    # `operator<<(int)`. The free `operator<<(const char*)` is already an arm
    # of its own above; this is the MEMBER overload, so it keys here.
    ("??6?$basic_ostream@DU?$char_traits@D@std@@@std@@QAEAAV01@H@Z", None,
     "ostream_insert_int"),
    # ...and the two extractions that mirror it: the MEMBER `operator>>(int&)`
    # and the FREE `operator>>(istream&, string&)`. Both key on their whole
    # mangled prefix, since `??5` carries no class of its own.
    ("??5?$basic_istream@DU?$char_traits@D@std@@@std@@QAEAAV01@AAH@Z", None,
     "istream_extract_int"),
    ("??5std@@YAAAV?$basic_istream@DU?$char_traits@D@std@@@0@AAV10@AAV"
     "?$basic_string@D", None, "istream_extract_string"),
    ("?getloc@ios_base@std@@", None, "ios_base_getloc"),
    # --- the INPUT half of the same family -------------------------------
    # num_get<char, istreambuf_iterator<char>>'s nine do_get overloads,
    # separated only by the reference parameter's letter (_N bool, G unsigned
    # short, I unsigned int, J long, K unsigned long, M float, N double,
    # O long double, PAX void*). One key on purpose: nine claims and nine
    # COMDATs zip by RVA against COFF order, and the duplicated-size pattern
    # confirms the zip from inside (positions 4/5 and 7/8 are equal-sized on
    # BOTH sides).
    ("?do_get@?$num_get@D", None, "num_get_do_get"),
    ("?_Getifld@?$num_get@D", None, "num_get_getifld"),
    ("?ipfx@?$basic_istream@D", None, "istream_ipfx"),
    ("?sgetc@?$basic_streambuf@D", None, "streambuf_sgetc"),
    ("?sbumpc@?$basic_streambuf@D", None, "streambuf_sbumpc"),
    ("?setstate@?$basic_ios@D", None, "basic_ios_setstate"),
    ("?clear@?$basic_ios@D", None, "basic_ios_clear"),
    ("?_Peek@?$istreambuf_iterator@D", None, "istreambuf_iterator_peek"),
    ("?_Inc@?$istreambuf_iterator@D", None, "istreambuf_iterator_inc"),
    ("?equal@?$istreambuf_iterator@D", None, "istreambuf_iterator_equal"),
    ("??D?$istreambuf_iterator@D", None, "istreambuf_iterator_deref"),
    # ctype<char>. `is` is unambiguous; tolower/toupper are each a
    # (char) / (const char*, const char*) pair whose bodies are identical
    # apart from the CRT helper they call, so the suffix field separates the
    # four and the retail callee (__Tolower / __Toupper) settles which pair
    # is which.
    ("?is@?$ctype@D", None, "ctype_is"),
    ("?_Term@?$ctype@D@std@@", "KAXXZ", "ctype_term"),
    ("?do_tolower@?$ctype@D", "@MBEDD@Z", "ctype_do_tolower_char"),
    ("?do_tolower@?$ctype@D", "@MBEPBDPADPBD@Z", "ctype_do_tolower_range"),
    ("?do_toupper@?$ctype@D", "@MBEDD@Z", "ctype_do_toupper_char"),
    ("?do_toupper@?$ctype@D", "@MBEPBDPADPBD@Z", "ctype_do_toupper_range"),
    # basic_string's two `compare` overloads - (const string&) and
    # (pos, n, const char*, n) - and the two search/edit members the
    # image-name registry uses.
    ("?compare@?$basic_string@D", "HABV12@@Z", "basic_string_compare_str"),
    ("?compare@?$basic_string@D", "HIIPBDI@Z", "basic_string_compare_substr"),
    ("?replace@?$basic_string@D", None, "basic_string_replace"),
    ("?rfind@?$basic_string@D", None, "basic_string_rfind"),
    # Free functions of the locale machinery. Not templates on `char`, but
    # char-only in this image, so they key with the rest of the family.
    ("?_Maklocstr@std@@", None, "maklocstr"),
    ("?use_facet@std@@YAABV?$ctype@D", None, "use_facet_ctype"),
    ("?use_facet@std@@YAABV?$numpunct@D", None, "use_facet_numpunct"),
    ("?_Save@?$_Tidyfac@V?$ctype@D", None, "tidyfac_ctype_save"),
    ("?_Tidy@?$_Tidyfac@V?$ctype@D", None, "tidyfac_ctype_tidy"),
    ("?_Save@?$_Tidyfac@V?$num_get@D", None, "tidyfac_num_get_save"),
    ("?_Tidy@?$_Tidyfac@V?$num_get@D", None, "tidyfac_num_get_tidy"),
    # --- basic_filebuf<char>, the <fstream> half --------------------------
    # Keyed on the TEMPLATE name for the same reason basic_stringbuf's two
    # members are: basic_streambuf and basic_stringbuf have members of these
    # names too, and all three COMDATs can live in one object.
    ("?overflow@?$basic_filebuf@D", None, "filebuf_overflow"),
    ("?pbackfail@?$basic_filebuf@D", None, "filebuf_pbackfail"),
    ("?underflow@?$basic_filebuf@D", None, "filebuf_underflow"),
    ("?uflow@?$basic_filebuf@D", None, "filebuf_uflow"),
    ("?seekoff@?$basic_filebuf@D", None, "filebuf_seekoff"),
    ("?seekpos@?$basic_filebuf@D", None, "filebuf_seekpos"),
    ("?setbuf@?$basic_filebuf@D", None, "filebuf_setbuf"),
    ("?sync@?$basic_filebuf@D", None, "filebuf_sync"),
    # `close` rides the same rule and needs the key for the same reason the
    # rest of the block does: the generic template tail reduces it to
    # `std_basic_filebuf_close`, which no VA_COMPGEN owner can spell, and
    # `basic_ifstream`/`basic_ofstream` carry a member of the same name.
    ("?close@?$basic_filebuf@D", None, "filebuf_close"),
    ("?_Init@?$basic_filebuf@D", None, "filebuf_init"),
    ("?_Init@?$basic_streambuf@D", None, "streambuf_init"),
    ("?do_length@?$codecvt@DDH", None, "codecvt_do_length"),
    # `logic_error::what`, the one member of the <stdexcept> block
    # that survives as its own COMDAT. Not a char TEMPLATE, but it
    # rides this table for the same reason `_Maklocstr` and the two
    # `use_facet` arms do: one prefix names it image-wide, and the
    # generic tail's `std_logic_error_what` cannot be spelled by a
    # VA_COMPGEN claim.
    ("?what@logic_error@std@@", None, "logic_error_what"),
    # `allocator<char>::deallocate` and `basic_string<char>::_Nullstr`.
    # Both are single-instantiation in this image, so they key `char` with
    # the rest; without a kind neither is spellable, because the generic
    # tail reduces them to `std_allocator_deallocate` and
    # `std_basic_string__nullstr`, which no macro argument can produce.
    ("?deallocate@?$allocator@D", None, "allocator_deallocate"),
    ("?_Nullstr@?$basic_string@D", None, "basic_string_nullstr"),
    # --- the <xlocale> facet block basic_filebuf drags in -----------------
    # `_Initcvt` is what imbues the file buffer with its codecvt facet, and
    # the six members below are everything that conversion reaches:
    # basic_streambuf's `getloc` (whose whole body is locale's COPY
    # constructor expanded - the `_Lockit` scope plus the saturating refcount
    # increment), the `_Addfac`/`_Tidyfac` pair that installs the facet in a
    # locale and tears it down at exit, and the facet's own virtuals.
    # `codecvt<char,char,int>` converts nothing, so FOUR of those virtuals
    # are constant returns that /OPT:ICF folded in PAIRS - do_encoding with
    # do_max_length (both `return 1`), do_in with do_out (both `return
    # noconv` after copying the two range pointers back). Each pair therefore
    # keys as ONE member, and `_icf_group_pairing` binds the single retail
    # row to the first COFF spelling with the other recorded as its alias.
    ("?_Initcvt@?$basic_filebuf@D", None, "filebuf_initcvt"),
    ("?getloc@?$basic_streambuf@D", None, "streambuf_getloc"),
    ("?_Save@?$_Tidyfac@V?$codecvt@D", None, "tidyfac_codecvt_save"),
    ("?_Tidy@?$_Tidyfac@V?$codecvt@D", None, "tidyfac_codecvt_tidy"),
    ("?_Addfac@std@@YI?AVlocale@1@V21@PAV?$codecvt@D", None,
     "locale_addfac_codecvt"),
    ("?do_always_noconv@codecvt_base@std@@", None,
     "codecvt_base_do_always_noconv"),
    ("?do_encoding@codecvt_base@std@@", None, "codecvt_base_do_encoding"),
    ("?do_max_length@codecvt_base@std@@", None, "codecvt_base_do_encoding"),
    ("?do_in@?$codecvt@D", None, "codecvt_do_in"),
    ("?do_out@?$codecvt@D", None, "codecvt_do_in"),
)


# Signatures that need a complete match rather than an overload-family prefix.
# The retained quickherowindow body takes (streambuf<char>*, bool), unlike
# the one-argument stream constructors and ios_base::_Init it can resemble.
CHAR_STREAM_EXACT_MEMBERS = {
    "?_Eos@?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@AAEXI@Z": "basic_string_eos",
    "?_Refcnt@?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@AAEAAEPBD@Z": "basic_string_refcnt",
    "?assign@?$char_traits@D@std@@SAXAADABD@Z": "char_traits_assign",
    "?init@?$basic_ios@DU?$char_traits@D@std@@@std@@IAEXPAV"
    "?$basic_streambuf@DU?$char_traits@D@std@@@2@_N@Z": "basic_ios_init",
}
CHAR_STREAM_MEMBER_KINDS = (
    {member for _p, _s, member in CHAR_STREAM_MEMBERS}
    | set(CHAR_STREAM_EXACT_MEMBERS.values()))


COMPGEN_KINDS = {"STATIC_INIT_DISPATCH", "STATIC_ATEXIT", "STATIC_DTOR",
                 "STATIC_CTOR", "SCALAR_DELETING_DTOR",
                 "VECTOR_DELETING_DTOR", "DEFAULT_CTOR_CLOSURE",
                 "VECTOR_DTOR", "VECTOR_SIZE", "VECTOR_BEGIN", "VECTOR_END",
                 "VECTOR_CAPACITY",
                 "VECTOR_CONSTRUCTOR_ITERATOR",
                 "VECTOR_RESIZE", "VECTOR_INSERT", "VECTOR_INSERT_SINGLE",
                 "VECTOR_INSERT_COUNT", "VECTOR_ERASE",
                 "VECTOR_DESTROY", "VECTOR_UCOPY", "VECTOR_UFILL",
                 "VECTOR_COPY_ASSIGN", "VECTOR_COPY_CTOR",
                 "LIST_DTOR", "QUEUE_LIST_DTOR", "LIST_INSERT_SINGLE", "LIST_ERASE_ITERATOR",
                 "LIST_ERASE_RANGE", "LIST_BUYNODE",
                 "BITSET_TIDY", "BITSET_CTOR",
                 "BITSET_SUBSCRIPT", "BITSET_REFERENCE_ASSIGN",
                 "BITSET_AND_ASSIGN", "BITSET_OR",
                 "BITSET_FLIP",
                 "BITSET_COUNT", "BITSET_ANY", "BITSET_SET",
                 "BITSET_TEST", "BITSET_XRAN", "BITSET_XINV",
                 "ISTREAM_EXTRACT_BITSET", "TREE_MIN",
                 "TREE_INSERT", "TREE_NODE_INSERT",
                 "TREE_CONST_ITERATOR_DEC", "TREE_CONST_ITERATOR_INC",
                 "TREE_COPY", "TREE_COPY_NODE", "TREE_ERASE",
                 "TREE_BUYNODE", "TREE_INIT", "TREE_CTOR", "TREE_COPY_ASSIGN",
                 "TREE_BEGIN",
                 "STRINGBUF_OVERFLOW", "STRINGBUF_INIT",
                 "DEQUE_FREEFRONT", "DEQUE_FREEBACK", "DEQUE_BUYBACK",
                 "BASIC_STRING_ASSIGN_PTR_SIZE",
                 "OSTREAM_PUT", "OSTREAM_INSERT_CSTR",
                 "INSERTION_SORT_1",
                 "STD_SORT", "STD_SORT_0", "STD_MEDIAN",
                 "STD_UNGUARDED_PARTITION", "STD_UNGUARDED_INSERT",
                 "STD_COPY_BACKWARD", "STD_FILL",
                 "TREE_ERASE_ITERATOR", "TREE_ERASE_RANGE", "TREE_ERASE_KEY",
                 "TREE_LBOUND", "TREE_UBOUND", "TREE_FIND",
                 "DEQUE_ERASE", "DEQUE_DTOR", "VECTOR_RESERVE", "VECTOR_CLEAR",
                 "VECTOR_PUSH_BACK",
                 "EXCEPTION_DORAISE",
                 "DEQUE_ITERATOR_ADD_ASSIGN",
                 "DEQUE_CONST_ITERATOR_ADD",
                 "DEQUE_ITERATOR_INC", "DEQUE_ITERATOR_DEC",
                 "DEQUE_PUSH_BACK", "DEQUE_GROWMAP",
                 "DEQUE_CONST_ITERATOR_CTOR",
                 "DEQUE_CONST_ITERATOR_CTOR_NODE",
                 "TREE_CONST_ITERATOR_CTOR",
                 "TREE_ITERATOR_EQUAL", "TREE_LOWER_BOUND", "TREE_UPPER_BOUND",
                 "TREE_CONST_END",
                 "TREE_EQUAL_RANGE", "MAP_INSERT", "MAP_FIND",
                 "STREAMBUF_XSPUTN",
                 "PAIR_CONST_INT_DTOR", "PAIR_CONST_ENUM_DTOR", "PAIR_CTOR",
                 "STD_CONSTRUCT", "STD_COPY",
                 "STD_DISTANCE", "STD_DISTANCE_TAGGED",
                 "LOCAL_STATIC_DTOR",
                 "CLASS_CTOR",
                 "CLASS_NONCOPY_CTOR", "CLASS_DTOR", "VBASE_DTOR",
                 "IMPLICIT_COPY_CTOR", "IMPLICIT_COPY_ASSIGN",
                 "IMPLICIT_DTOR",
                 "RUNTIME_CLASS_GETTER"}
COMPGEN_KINDS |= {member.upper() for member in CHAR_STREAM_MEMBER_KINDS}
#: The kinds that name NO pre-existing COFF symbol - MSVC's anonymous
#: static-initialization thunks, which the canonicalizer RENAMES rather
#: than joins. Every other kind claims a symbol cl already emitted, so
#: every other kind takes part in join_unit's name-authority join; the
#: markers are derived here rather than restated there, because the
#: restatement was a silent opt-out: a kind missing from it reached the
#: join as an unjoinable row that banks 0.0000 with the ratchet clean.
#: (`homm3.build.canonicalize_data_symbols.DIRECT_SYMBOL_COMPGEN_KINDS`
#: is the same partition seen from the other side, and the test pins them
#: equal.)
ANONYMOUS_COMPGEN_KINDS = {"STATIC_INIT_DISPATCH", "STATIC_ATEXIT",
                           "STATIC_DTOR", "STATIC_CTOR"}
JOINED_COMPGEN_MARKERS = tuple(
    sorted(f"${kind.lower()}$"
           for kind in COMPGEN_KINDS - ANONYMOUS_COMPGEN_KINDS))


def mask_lexical_noise(blob: str) -> str:
    """Blank comments and string/char literals byte-for-byte (newlines
    kept) so the macro regexes can never fire inside them. Ported from
    homm2's annotated_data._mask_lexical_noise."""
    out = list(blob)
    i, n = 0, len(blob)
    state = None  # None | "line" | "block" | '"' | "'"
    while i < n:
        c = blob[i]
        if state is None:
            if c == "/" and i + 1 < n and blob[i + 1] == "/":
                state = "line"
                out[i] = out[i + 1] = " "
                i += 2
                continue
            if c == "/" and i + 1 < n and blob[i + 1] == "*":
                state = "block"
                out[i] = out[i + 1] = " "
                i += 2
                continue
            if c == '"':
                state = c
                i += 1
                continue
            if c == "'":
                # enter char-literal state only when it closes nearby: the
                # carcass carries MSVC `scalar deleting destructor' names
                # whose lone apostrophe would otherwise swallow the file
                closer = blob.find("'", i + 1, i + 5)
                if closer != -1 and "\n" not in blob[i:closer]:
                    state = c
                i += 1
                continue
            i += 1
            continue
        if state == "line":
            if c == "\n":
                state = None
            else:
                out[i] = " "
            i += 1
            continue
        if state == "block":
            if c == "*" and i + 1 < n and blob[i + 1] == "/":
                out[i] = out[i + 1] = " "
                state = None
                i += 2
                continue
            if c != "\n":
                out[i] = " "
            i += 1
            continue
        # string/char literal
        if c == "\\" and i + 1 < n:
            out[i] = out[i + 1] = " "
            i += 2
            continue
        if c == state:
            state = None
        elif c != "\n":
            out[i] = " "
        i += 1
    return "".join(out)


def _skip_quote(text: str, i: int) -> int:
    """Index just past the literal opening at `text[i]` (escapes
    honoured). `mask_lexical_noise` already blanks literal BODIES, so on
    masked text this only steps over an empty pair - it is kept so the
    scanner is correct on raw text too, and so a future change to the
    masker cannot silently turn a `,` or `)` inside a string literal into
    an argument separator."""
    quote, n = text[i], len(text)
    i += 1
    while i < n and text[i] != quote:
        i += 2 if text[i] == "\\" else 1
    return i + 1


def _split_top_level(body: str) -> list[str]:
    """`body` split on its TOP-LEVEL commas - a nested call keeps its
    own (`DATA_COMPGEN(0x.., n, f(a, b))` is three arguments, not four),
    exactly as the preprocessor counts them."""
    parts, depth, start, i = [], 0, 0, 0
    while i < len(body):
        c = body[i]
        if c in "\"'":
            i = _skip_quote(body, i)
            continue
        if c == "(":
            depth += 1
        elif c == ")":
            depth -= 1
        elif c == "," and depth == 0:
            parts.append(body[start:i])
            start = i + 1
        i += 1
    parts.append(body[start:])
    return [p.strip() for p in parts]


def macro_invocations(text: str, head: re.Pattern,
                      raw: str | None = None) -> list[tuple]:
    """[(start, end, args, raw_args)] for every invocation of one macro
    over ALREADY-MASKED text; `end` is the offset of the closing paren,
    or None when the parens never close.

    `args` come from the MASKED text, so a comment written inside an
    argument list is blanked and an identifier argument stays clean.
    `raw_args` come from `raw` at the SAME offsets - masking is
    length-preserving, it only overwrites bytes with spaces - and are the
    only place a string literal's BODY survives. The pooled-datum
    agreement check needs that body: masked, `"%s %s"` and `"%d %d"` are
    both six blanks between quotes, so comparing masked values would call
    two different literals equal.

    Balanced-paren and quote-aware, NEVER line-based - the mechanism
    ported from gruntz's retail_labels.source. DATA_COMPGEN sits in
    EXPRESSION position, so clang-format wraps it across lines and may
    put two of them on one line; VA_COMPGEN's four arguments wrap for the
    same reason. The per-line regexes this replaces required a macro's
    whole argument list on the head's own line, so every wrapped site was
    dropped SILENTLY - a macro that is present, valid and intended
    contributing nothing, with no error and no warning. That is the worst
    failure class a label pipeline has, and `check_completeness` is the
    oracle that now makes it impossible to reintroduce.
    """
    raw = text if raw is None else raw
    out = []
    for m in head.finditer(text):
        depth, j, n = 1, m.end(), len(text)
        while j < n and depth:
            c = text[j]
            if c in "\"'":
                j = _skip_quote(text, j)
                continue
            if c == "(":
                depth += 1
            elif c == ")":
                depth -= 1
            j += 1
        if depth:
            out.append((m.start(), None, [], []))
            continue
        out.append((m.start(), j - 1,
                    _split_top_level(text[m.end():j - 1]),
                    _split_top_level(raw[m.end():j - 1])))
    return out


def _line_starts(text: str) -> list[int]:
    starts = [0]
    for i, ch in enumerate(text):
        if ch == "\n":
            starts.append(i + 1)
    return starts


def _macro_args(args, arity: int, prototype: str, where: str) -> list[str]:
    """The invocation's arguments, or death. An arity the preprocessor
    itself would reject can only mean a malformed source line, and a
    malformed line that merely produced no row is exactly the silent loss
    this module exists to prevent."""
    if len(args) != arity:
        common.die(f"{where}: {prototype} takes {arity} argument(s); this "
                   f"invocation has {len(args)} ({args!r})")
    return args


def _arg(value: str, pattern: re.Pattern, what: str, where: str) -> str:
    if not pattern.match(value):
        common.die(f"{where}: {what} {value!r} is malformed")
    return value


def rva_of(addr_text: str, where: str) -> int:
    value = int(addr_text, 16)
    if value < common.IMAGE_BASE:
        common.die(f"{where}: address {addr_text} below image base - the "
                   "v2 contract uses ABSOLUTE VAs")
    return value - common.IMAGE_BASE


def _blank(text: str, start: int, end: int) -> str:
    """Overwrite text[start:end] with spaces, keeping its line breaks."""
    return text[:start] + re.sub(r"[^\n]", " ", text[start:end]) + text[end:]


def unknown_image_claims(raw: str) -> list[tuple[int, str]]:
    """(offset, key) of each VA_AT/VA_COMPGEN_AT naming no other pinned
    image: a misspelt key would be read by no image and blanked by all."""
    from homm3.core import images
    known = set(images.images(common.HOMM3_DIR)) - {images.DEFAULT_IMAGE}
    masked = mask_lexical_noise(raw)
    return sorted((start, args[0].strip() if args else '')
                  for head, _game_head in IMAGE_CLAIM_HEADS
                  for start, end, args, _raw in macro_invocations(masked, head)
                  if end is not None and (not args or args[0].strip() not in known))


def image_view(raw: str, image: str) -> str:
    """A shared source as another image reads it, offsets unchanged: each
    `VA_AT(image, addr, size)` becomes that image's `VA(addr, size)`, each
    `VA_COMPGEN_AT(image, ...)` its `VA_COMPGEN(...)`, and every claim
    spelling the game's (or a third image's) addresses is blanked. The game
    reads the file as written and never sees either. A claim naming no
    pinned image is an error, never blanked."""
    unknown = unknown_image_claims(raw)
    if unknown:
        offset, key = unknown[0]
        raise ValueError(f"line {raw.count(chr(10), 0, offset) + 1}: image-scoped claim "
                         f"names {key!r}, which is not another pinned image")
    masked = mask_lexical_noise(raw)
    spans = []
    for head in GAME_CLAIM_HEADS:
        spans += [(start, end) for start, end, _a, _r in macro_invocations(masked, head)
                  if end is not None]
    for image_head, game_head in IMAGE_CLAIM_HEADS:
        for start, end, args, _raw in macro_invocations(masked, image_head):
            if end is None:
                continue
            if args and args[0].strip() == image:
                # `VA_AT(image,` -> `VA(` padded: the address keeps its offset.
                comma = masked.index(",", masked.index("(", start))
                pad = " " * (comma + 1 - start - len(game_head))
                raw = raw[:start] + game_head + pad + raw[comma + 1:]
                masked = masked[:start] + game_head + pad + masked[comma + 1:]
            else:
                spans.append((start, end))
    for start, end in spans:
        raw = _blank(raw, start, end + 1)
    return raw


def shared_image_source(path) -> bool:
    """Whether another image is extracting a shared source (one it compiles
    but the game or a third image owns) for its VA_AT claims."""
    from homm3.core import paths as image_paths
    if image_paths.is_game():
        return False
    try:
        relative = Path(path).resolve().relative_to(common.HOMM3_DIR.resolve()).as_posix()
    except ValueError:
        return False
    return relative in _game_sources() or relative in _borrowed_sources(image_paths.image_key())


@lru_cache(maxsize=4)
def _borrowed_sources(image: str) -> frozenset:
    """The sources `image` compiles from another image's tree (the campaign
    editor's src/Editor/TownTypeTraits.cpp, the map editor's file). Their
    VA()/DATA() spell that image's addresses; only VA_AT/VA_COMPGEN_AT
    claims for `image` are its own."""
    from homm3 import manifest
    from homm3.core import images
    from homm3.core import paths as image_paths
    return frozenset(u["source"] for u in manifest.units(image_paths.manifest(image))
                     if images.is_source(u["source"])
                     and images.foreign(common.HOMM3_DIR / u["source"], common.HOMM3_DIR, image))


@lru_cache(maxsize=1)
def _game_sources() -> frozenset:
    """The sources the game owns: its manifest's, less those in another
    image's tree. The game links the map editor's
    src/Editor/random_object_placer.cpp as a compile-only, functionless
    object; the file's VA() claims stay the map editor's, and the map editor
    extracts it as its own source, not as a shared one."""
    from homm3 import manifest
    from homm3.core import images
    from homm3.core import paths as image_paths
    return frozenset(
        u["source"] for u in manifest.units(image_paths.manifest("game"))
        if not images.foreign(common.HOMM3_DIR / u["source"], common.HOMM3_DIR,
                              images.DEFAULT_IMAGE))


def scan_file(path, functions: set[int],
              problems: list[str] | None = None) -> list[dict]:
    """All annotation rows of one src file, in scan (TEXT) order. Names
    are the RAW pre-join spellings; `channel` is the pre-join
    provenance.

    Every macro is taken by `macro_invocations`, so a wrapped argument
    list is read exactly like a single-line one. Row order is the order
    the invocations START in the file, which for unwrapped macros is the
    line order the fragment contract and the model's scan-order dedup
    require.

    REPEATED EXPANSIONS COALESCE (the gruntz rule). DATA_COMPGEN and
    DATA_COMPGEN_GUARD sit in expression position: one pooled literal is
    referenced from as many sites as the source needs it, and each site
    writes the macro again. They are one datum, so they are one row - the
    VALUE is the claim, and only a disagreeing value is a defect. (The
    per-line scanner this replaces never had to decide, because it was
    dropping the wrapped repeats; the moment they became visible the
    model's duplicate-rva gate fired on all 14 of them.)"""
    unit = path.stem
    if problems is None:
        problems = []
    raw = path.read_text(errors="replace")
    for offset, key in unknown_image_claims(raw):
        common.die(f"{path.name}:{raw.count(chr(10), 0, offset) + 1}: image-scoped claim "
                   f"names {key!r}, which is not another pinned image")
    if shared_image_source(path):
        from homm3.core import paths as image_paths
        raw = image_view(raw, image_paths.image_key())
    text = mask_lexical_noise(raw)
    lines = text.splitlines()
    line_starts = _line_starts(text)

    def line_of(offset: int) -> int:
        return bisect.bisect_right(line_starts, offset)

    found = []
    for macro, (head, arity, prototype) in MACRO_HEADS.items():
        for start, end, args, raw_args in macro_invocations(text, head, raw):
            if end is None:
                common.die(f"{path.name}:{line_of(start)}: {macro}( is "
                           "never closed - unbalanced parentheses")
            found.append((start, macro, end, arity, prototype, args,
                          raw_args))
    found.sort(key=lambda f: f[0])

    # A wrapped invocation's CONTINUATION lines carry no declarator, so a
    # VA() above one must look past them. (No VA site wraps today; the
    # skip is what keeps that from silently becoming an orphan-annotation
    # death the day clang-format decides one should.)
    continuation = set()
    for start, _macro, end, _arity, _proto, _args, _raw in found:
        continuation.update(range(line_of(start) + 1, line_of(end) + 1))
    for match in re.finditer(r'\bDC_ADDRESS\s*\([^)]*\)', text):
        continuation.update(range(line_of(match.start()) + 1, line_of(match.end() - 1) + 1))

    rows = []
    coalesced: dict[tuple, tuple] = {}     # (macro, rva) -> (payload, where)
    for start, macro, end, arity, prototype, args, raw_args in found:
        where = f"{path.name}:{line_of(start)}"
        args = _macro_args(args, arity, prototype, where)
        rva = rva_of(_arg(args[0], ADDR_ARG_RE, "address", where), where)

        if macro in ("DATA_COMPGEN", "DATA_COMPGEN_GUARD"):
            # args[1] names the datum; raw_args[2] is what allocates it -
            # the pooled literal, or the guard's owner. The value is the
            # claim, so it is what decides whether two sites are one datum.
            payload = (args[1], raw_args[2])
            first = coalesced.get((macro, rva))
            if first is not None:
                seen, first_where = first
                if seen[1] != payload[1]:
                    problems.append(
                        f"{unit}: {macro}(0x{rva + common.IMAGE_BASE:08x}) at "
                        f"{where} pins {payload[1]!r} but {first_where} pins "
                        f"{seen[1]!r} - one address, two values")
                elif seen[0] != payload[0]:
                    problems.append(
                        f"{unit}: {macro}(0x{rva + common.IMAGE_BASE:08x}) at "
                        f"{where} names the datum {payload[0]!r} but "
                        f"{first_where} names it {seen[0]!r}; the value "
                        f"agrees, so cl pooled one literal for both roles - "
                        f"{seen[0]!r} wins (first in scan order)")
                continue
            coalesced[(macro, rva)] = (payload, where)

        if macro == "VA":
            if rva not in functions:
                common.die(f"{where}: VA {args[0]} is not a carved "
                           "function entry")
            declared = int(_arg(args[1], SIZE_ARG_RE, "size", where), 0)
            follower = None
            for lineno in range(line_of(end) + 1, len(lines) + 1):
                if lineno > len(lines):
                    break
                candidate = lines[lineno - 1]
                if (lineno in continuation or not candidate.strip()
                        or ANNOTATION_RE.match(candidate)):
                    continue
                follower = candidate
                break
            if follower is None:
                common.die(f"{where}: orphan VA annotation - no "
                           "declaration follows")
            sm = SPECIAL_RE.search(follower)
            mm = MESSAGE_MAP_RE.match(follower)
            dm = DYNCREATE_RE.match(follower)
            om = OPERATOR_EQUAL_RE.search(follower)
            nom = OPERATOR_NOT_EQUAL_RE.search(follower)
            call_operator = CALL_OPERATOR_RE.search(follower)
            value_operator = VALUE_OPERATOR_RE.search(follower)
            if sm:
                raw = f"{sm.group(1)}__{sm.group(2)}"
            elif mm:
                raw = f"{mm.group(1)}::GetMessageMap"
            elif dm:
                raw = f"{dm.group(1)}::CreateObject"
            elif om:
                raw = f"{om.group(1)}::operator_equal"
            elif nom:
                raw = f"{nom.group(1)}::operator_not_equal"
            elif call_operator:
                raw = f"{call_operator.group('owner')}::operator_call"
            elif value_operator:
                owner = value_operator.group("owner")
                operation = VALUE_OPERATOR_NAMES[value_operator.group("token")]
                raw = f"{owner}::" if owner else ""
                raw += f"operator_{operation}"
            else:
                # full C++ declarator parsing is a tar pit (templates,
                # most operators, MSVC spellings); everything before the
                # first paren is a stable working label until a
                # clang-IR channel binds real mangled names
                raw = follower.split("(", 1)[0]
                # `std::vector<int>::begin` -> `std::vector::begin`:
                # without this the `<int>` breaks the qualified-name
                # run and only `::begin` survives, which no mangled
                # key can join.
                while TEMPLATE_ARGS_RE.search(raw):
                    raw = TEMPLATE_ARGS_RE.sub("", raw)
                last = DECLARATOR_RE.findall(raw + "(")
                raw = last[-1] if last else raw
                # A NESTED class's constructor or destructor is spelled
                # `Outer::Inner::Inner`, but MSVC mangles it `??0Inner@Outer@@`
                # and _demangle_key keys that as `inner_inner` - so the
                # three-component declarator never joins and the claim keeps a
                # flat carve name forever. Drop the enclosing qualifiers for
                # exactly this shape (last two components equal modulo the
                # destructor tilde); every other declarator is untouched.
                parts = raw.split("::")
                if len(parts) > 2 and parts[-1].lstrip("~") == parts[-2]:
                    raw = "::".join(parts[-2:])
            name = IDENT_RE.sub("_", raw).strip("_")[:64]
            if not name:
                name = f"fn_{rva:x}"
            rows.append({"rva": rva, "unit": unit, "size": declared,
                         "kind": "func", "name": name,
                         "channel": "src-VA",
                         # ctors and dtors collapse to the same
                         # class_class label; the tilde in the
                         # declarator is the only discriminator left
                         "dtor": "~" in raw})
            # Claim-only declarations can describe an instantiated ordinary
            # function template which clang cannot see inside #if 0. Keep
            # the actual vector-reference type for that narrow overload
            # family: equal body lengths or COFF order cannot distinguish
            # point/long ICF twins from the university writer beside them.
            declaration_lines = []
            for line in lines[lineno - 1:]:
                stop = re.search(r"[;{]", line)
                declaration_lines.append(line[:stop.start()] if stop else line)
                if stop:
                    break
            declaration = " ".join(declaration_lines)
            signature = _vector_helper_signature(declaration, source=True)
            if signature is not None:
                rows[-1]["vector_helper_signature"] = signature
        elif macro == "VA_COMPGEN":
            kind = _arg(args[2], IDENT_ARG_RE, "kind", where)
            owner = _arg(args[3], OWNER_ARG_RE, "owner", where)
            if kind == "BITSET_ITERATOR_DEREF":
                common.die(f"{where}: BITSET_ITERATOR_DEREF is a written function; "
                           "put VA and a VA instance selector on its generic header definition")
            if kind == "FUNCTOR_CALL":
                common.die(f"{where}: FUNCTOR_CALL is a written function; "
                           "put VA on its operator() definition")
            if kind not in COMPGEN_KINDS:
                common.die(f"{where}: unknown VA_COMPGEN kind {kind}")
            rows.append({"rva": rva, "unit": unit,
                         "size": int(_arg(args[1], SIZE_ARG_RE, "size",
                                          where), 0),
                         "kind": "func",
                         "name": f"__h3cg${unit}${kind.lower()}${owner.replace('::', '__')}",
                         "channel": "src-VA_COMPGEN",
                         "ckind": kind, "owner": owner})
        elif macro == "DATA_COMPGEN_GUARD":
            name = _arg(args[1], IDENT_ARG_RE, "name", where)
            # VC6 local-static guards are unsigned char (the emitted $S
            # symbols end in @4EA). Retail byte accesses and the adjacent
            # herodefs guards at 0x698b98/99/9a independently confirm this.
            rows.append({"rva": rva, "unit": unit, "size": 1,
                         "kind": "data",
                         "name": f"__h3cg${unit}$static_init_guard${name}",
                         "channel": "src-DATA_COMPGEN_GUARD"})
        elif macro == "DATA_COMPGEN":
            name = _arg(args[1], IDENT_ARG_RE, "name", where)
            rows.append({"rva": rva, "unit": unit, "size": "",
                         "kind": "data",
                         "name": f"__h3cg${unit}$data${name}",
                         "channel": "src-DATA_COMPGEN"})
        else:                                              # DATA
            rows.append({"rva": rva, "unit": unit, "size": "",
                         "kind": "data", "name": f"data_{rva:x}",
                         "channel": "src-DATA"})
    _number_repeated_static_dtors(rows)
    return rows


def _number_repeated_static_dtors(rows: list[dict]) -> None:
    """Give same-owner STATIC_DTOR claims their source ordinals.

    A macro that defines one function-local static per expansion gives
    every datum the same name (MapEditorText's INITIALIZE_TEXT `apBuffer`,
    one per editor.txt group). Their claims follow the definitions' source
    order, and the k-th takes the name suffix `$k`: the canonicalizer binds
    it to the teardown its function registers k-th
    (`homm3.compare.canonicalize.REPEATED_OWNER_ORDINAL_RE`). A unique
    owner keeps its plain name.
    """
    groups: dict[str, list[dict]] = {}
    for row in rows:
        if row.get("ckind") == "STATIC_DTOR":
            groups.setdefault(row["owner"], []).append(row)
    for group in groups.values():
        if len(group) < 2:
            continue
        for ordinal, row in enumerate(group, 1):
            row["name"] = f"{row['name']}${ordinal}"


# --- the IR channel ---------------------------------------------------
# `@llvm.global.annotations` is an appending array of tuples whose first
# two members are the annotated symbol and the annotation string; the
# strings themselves are `@.str* = ... c"..."` constants above it.
IR_STR_DEF_RE = re.compile(r'^(@[\w.$"]+)\s*=.*?\bc"((?:[^"\\]|\\.)*)"', re.M)
IR_ANN_TUPLE_RE = re.compile(
    r'\{\s*ptr\s+(@(?:"[^"]+"|[\w.$]+))\s*,\s*ptr\s+(@(?:"[^"]+"|[\w.$]+))\s*,')
IR_VA_ANN_RE = re.compile(r"^va:(0x[0-9a-fA-F]+) size:(?:0x[0-9a-fA-F]+|\d+)$")
IR_VA_AT_ANN_RE = re.compile(r"^va_at:(\w+) (0x[0-9a-fA-F]+) size:(?:0x[0-9a-fA-F]+|\d+)$")


def _unescape_ir_cstr(text: str) -> str:
    out = bytearray()
    i = 0
    while i < len(text):
        if (text[i] == "\\" and len(text) - i >= 3
                and all(c in "0123456789abcdefABCDEF"
                        for c in text[i + 1:i + 3])):
            out.append(int(text[i + 1:i + 3], 16))
            i += 3
        else:
            out.append(ord(text[i]))
            i += 1
    if out and out[-1] == 0:
        out.pop()
    return out.decode("utf-8", "replace")


def _ir_symbol_name(ref: str) -> str:
    """`@"?Value@Widget@@QBEHH@Z"` / `@_foo` -> the bare symbol. A `\\01`
    prefix means clang already wrote the final object name. A C-linkage
    cdecl name (`@foo`, from a C source such as Victor's victor.c) takes
    the i386 COFF global prefix the object spells (`_foo`)."""
    ref = ref[1:]
    if ref.startswith('"') and ref.endswith('"'):
        ref = ref[1:-1]
    if ref.startswith("\\01"):
        return ref[3:]
    return ref if ref.startswith("?") else "_" + ref


def ir_va_names(ir: str, image: str | None = None) -> dict:
    """{rva: mangled name} from the TU's IR - each pair produced by the
    compiler itself, never by a scan of the text around the macro. With
    `image`, a shared source's VA_AT claims for that image instead."""
    strings = {m.group(1): _unescape_ir_cstr(m.group(2))
               for m in IR_STR_DEF_RE.finditer(ir)}
    out = {}
    for line in ir.splitlines():
        if "@llvm.global.annotations" not in line:
            continue
        for sym_ref, str_ref in IR_ANN_TUPLE_RE.findall(line):
            annotation = strings.get(str_ref)
            if annotation is None:
                continue
            if image is None:
                m = IR_VA_ANN_RE.match(annotation)
                address = m.group(1) if m else None
            else:
                m = IR_VA_AT_ANN_RE.match(annotation)
                address = m.group(2) if m and m.group(1) == image else None
            if address:
                rva = int(address, 16) - common.IMAGE_BASE
                name = _ir_symbol_name(sym_ref)
                # Clang copies a virtual destructor's annotation onto its
                # generated deleting wrappers. VA identifies the written body.
                if not name.startswith(("??_G", "??_E")):
                    out[rva] = name
    return out


#: A VA directly above an MFC message map, and the IR's defined functions.
MESSAGE_MAP_CLAIM_RE = re.compile(
    r"^VA\((0x[0-9a-fA-F]+),[^)\n]*\)[^\n]*\n\s*BEGIN_MESSAGE_MAP\s*\(\s*([A-Za-z_]\w*)\s*,",
    re.M)
IR_DEFINE_RE = re.compile(r'^define [^@\n]*(@(?:"[^"]+"|[\w.$]+))\(', re.M)


def ir_message_map_names(ir: str, text: str) -> dict:
    """{rva: mangled} for the message maps the annotations miss.

    BEGIN_MESSAGE_MAP's first definition is the class's GetMessageMap.
    Clang emits it for an anonymous-namespace class only from the vtable,
    deferred, and then without the definition's annotate attribute, so
    the claim's identity is read from the class's one defined
    GetMessageMap instead."""
    defined = {}
    for match in IR_DEFINE_RE.finditer(ir):
        name = _ir_symbol_name(match.group(1))
        owner = re.match(r"\?GetMessageMap@([A-Za-z_]\w*)@", name)
        if owner:
            defined.setdefault(owner.group(1), []).append(name)
    out = {}
    for match in MESSAGE_MAP_CLAIM_RE.finditer(text):
        names = defined.get(match.group(2), [])
        if len(names) == 1:
            out[int(match.group(1), 16) - common.IMAGE_BASE] = names[0]
    return out


def unit_ir_names(path, profiles=None) -> dict | None:
    """The unit's IR name map, or None when clang could not read the TU
    (no toolchain, or a source construct cl accepts and clang does not).
    None is always reported by the caller - a silent empty map would look
    exactly like a TU with no claims."""
    ir = clang.emit_ir(path, profiles=profiles)
    if ir is None:
        return None
    if shared_image_source(path):
        from homm3.core import paths as image_paths
        return ir_va_names(ir, image_paths.image_key())
    names = ir_va_names(ir)
    text = Path(path).read_text()
    for rva, name in ir_message_map_names(ir, text).items():
        names.setdefault(rva, name)
    # The staged afxmsg_.h reads message-map handlers as null, so a dialog
    # reached only from another class's handler (TSelectSpellDlg from
    # TSpellsDlg::OnAddButton) is never used and Clang emits none of its
    # members. Ask Clang for every declaration only when such a map is left.
    claimed = {int(match.group(1), 16) - common.IMAGE_BASE
               for match in MESSAGE_MAP_CLAIM_RE.finditer(text)}
    if claimed - names.keys():
        every = clang.emit_ir(path, ["-Xclang", "-femit-all-decls"],
                              profiles=profiles)
        if every is not None:
            for rva, name in ir_message_map_names(every, text).items():
                names.setdefault(rva, name)
    return names


def _template_width(mangled: str, template_name: str) -> int | None:
    """Decode VC6's non-type argument in a one-width class template."""
    match = re.search(
        rf"\?\${re.escape(template_name)}@\$0([0-9A-P]+)@", mangled)
    if not match:
        return None
    encoded = match.group(1)
    if len(encoded) == 1 and encoded.isdigit():
        return int(encoded) + 1
    value = 0
    for digit in encoded:
        if digit < "A" or digit > "P":
            return None
        value = value * 16 + ord(digit) - ord("A")
    return value


def _bitset_width(mangled: str) -> int | None:
    return _template_width(mangled, "bitset")


#: The `std::` sequence algorithms VC6 emits as ordinary COMDATs. Each is
#: keyed on the CONTAINER ELEMENT plus the comparison predicate, because a
#: single unit routinely emits several instantiations of one of them (in
#: ai_player: `_Sort` over type_creature_value with `greater`, over
#: type_creature_value with the default, and over `long`) and the member
#: name alone cannot tell them apart.
STD_ALGORITHMS = {"_Sort": "std_sort", "_Sort_0": "std_sort_0",
                  "_Median": "std_median",
                  "_Unguarded_partition": "std_unguarded_partition",
                  "_Unguarded_insert": "std_unguarded_insert",
                  "_Insertion_sort_1": "insertion_sort_1",
                  "copy_backward": "std_copy_backward",
                  "fill": "std_fill"}
STD_ALGORITHM_RE = re.compile(
    r"^\?(" + "|".join(sorted(STD_ALGORITHMS, key=len, reverse=True))
    + r")@std@@YI(.*)$")
#: A trailing `U<Name>@@` that is not the element is the predicate; a
#: `greater<T>` arrives as a template and is named for its template.
STD_PREDICATE_RE = re.compile(r"U([A-Za-z_]\w*)@@")


def _std_algorithm_element(rest: str):
    """(element, pointer_depth) for the first real type in a mangled
    argument list, or None. `rest` is everything after `YI`: a void return
    (`X`), a by-value return (`?A<T>`) and any number of `PA`/`PB`
    pointer prefixes are stripped first, so `_Median`'s by-value element
    and `_Sort`'s `T*` first parameter decode the same way."""
    if rest.startswith("X"):
        rest = rest[1:]
    elif rest.startswith("?A"):
        rest = rest[2:]
    depth = 0
    while rest[:2] in ("PA", "PB"):
        rest = rest[2:]
        depth += 1
    if rest.startswith("V?$basic_string@D"):
        return "string", max(0, depth - 1)
    # A vector-of-vector algorithm: the element is itself `vector<T>`, whose
    # mangling starts `?$` and so cannot reach the class-name match below.
    # The `<T>_vector` spelling is the one VECTOR_INSERT already uses for
    # these containers (`hero_vector`, `type_artifact_vector`).
    vector_element = re.match(r"V\?\$vector@[VU]([A-Za-z_]\w*)@", rest)
    if vector_element:
        return vector_element.group(1) + "_vector", max(0, depth - 1)
    # Enum-valued ranges retain their source type (W4), just as class and
    # struct elements do. Do not collapse them into the underlying int key.
    match = re.match(r"(?:[VU]|W4)([A-Za-z_]\w*)@", rest)
    if match:
        return match.group(1), max(0, depth - 1)
    if rest[:1] in DEQUE_PRIMITIVE_ELEMENT:
        return DEQUE_PRIMITIVE_ELEMENT[rest[0]], max(0, depth - 1)
    return None


def _std_algorithm_key(mangled: str):
    """`<element>[_ptr][_<predicate>]@<member>` for one of the sequence
    algorithms above, or None. Returns None rather than a partial key when
    the element cannot be decoded, so an unmodelled instantiation stays
    unclaimed instead of colliding with a modelled one."""
    match = STD_ALGORITHM_RE.match(mangled)
    if not match:
        return None
    member, rest = match.group(1), match.group(2)
    decoded = _std_algorithm_element(rest)
    if not decoded:
        return None
    element, depth = decoded
    owner = element.lower() + "_ptr" * depth
    if element.endswith("_vector"):
        # The element's own `U<Element>@@` would otherwise be read as a
        # predicate; a vector-of-vector instantiation carries none here.
        return f"{owner}@{STD_ALGORITHMS[member]}"
    if "U?$greater@" in mangled:
        owner += "_greater"
    else:
        predicate = next(
            (name for name in STD_PREDICATE_RE.findall(rest)
             if name.lower() != element.lower()), None)
        if predicate:
            owner += "_" + predicate.lower()
    return f"{owner}@{STD_ALGORITHMS[member]}"


def _vector_owner(mangled: str):
    """The element spelling `std::vector`'s member keys are built from, or
    None when the name is not a vector member. Extracted from
    `_demangle_key` so the join can read a mangled name's element WITHOUT
    the key that hides it: every vector CONSTRUCTOR keys to the shared
    `vector_vector` group (the generic `??0` arm keeps only the stable
    template name, and a lexical `std::vector<T>::vector` declarator
    reduces to exactly that spelling), so the element is the only thing
    left that can tell two ctors in that group apart."""
    if re.match(r"^\?\??\w*@?\?\$vector@PAV\?\$vector@PADV\?\$allocator@PAD@std@@", mangled):
        # TSpreadsheetResource::TArray holds pointers to vector<char*> rows.
        return "char_ptr_vector_ptr"
    vector_string_element = "?$vector@V?$basic_string@D" in mangled
    #: `vector<std::string *>` - a POINTER to the string, which the
    #: class regex below cannot reach either (`PAV?$basic_string` has
    #: no plain identifier after the pointer prefix).
    vector_string_ptr_element = ("?$vector@PAV?$basic_string@D"
                                 in mangled)
    #: A vector over a BUILTIN element carries no class name at all - VC6
    #: spells the type as a single letter with no `@` terminator - so the
    #: class regex below cannot reach it. Decoded like deque's.
    vector_primitive = re.match(
        r"^\?\??\w*@?\?\$vector@([CDEFGHIJK]|_N)V\?\$allocator@", mangled)
    vector_element = re.search(
        r"\?\$vector@(?:(?:P[AB][VU])|(?:V|U|W4))?"
        r"([A-Za-z_]\w*)@", mangled)
    nested_vector_element = re.search(
        r"\?\$vector@V\?\$vector@(?:V|U)([A-Za-z_]\w*)@", mangled)
    return (
        f"{nested_vector_element.group(1).lower()}_vector"
        if nested_vector_element else
        "string_ptr" if vector_string_ptr_element else
        "string" if vector_string_element else
        DEQUE_PRIMITIVE_ELEMENT[vector_primitive.group(1)]
        if vector_primitive else
        vector_element.group(1).lower() if vector_element else None)


@lru_cache(maxsize=8192)
def _demangle_key(mangled: str):
    """Normalized join key for one MSVC public name: ?Method@Class@@... ->
    class_method, matching scan_file's declarator spelling (:: -> _).
    Ctors (??0) key as class_class - the same collapse the declarator
    scan produces for `armyGroup::armyGroup`; dtors (??1) key as
    class_class@dtor so an overloaded-ctor group never absorbs its
    dtor. Assignment (??4) keys to the declarator scanner's stable
    `Class_Class_operator` spelling. Equality (??8) keys to the bounded
    `Class_operator_equal` / `Class_operator_not_equal` spellings. The four
    arithmetic operators keep their operation and simple qualified owner;
    other special operators return None."""
    # VC6 gives a function-local static's registered teardown a named `$A`
    # function symbol derived from the datum and its containing function.
    # Keep the datum name as the semantic owner; the ordinary STATIC_DTOR
    # path is reserved for anonymous `$E<n>` compiler thunks.
    local_static_dtor = re.match(
        r"^\?([A-Za-z_]\w*)@\?1\?\?.+@\$[A-Z]V", mangled)
    if local_static_dtor:
        return f"{local_static_dtor.group(1).lower()}@local_static_dtor"
    # The queue owns its list member's teardown. Keep that emitted wrapper
    # distinct from list::~list, even when its expanded instructions agree.
    # Admit only the evidenced list/default-allocator specialization.
    queue_list_dtor = re.match(
        r"^\?\?1\?\$queue@(?P<element>[UV](?P<owner>[A-Za-z_]\w*)@@)"
        r"V\?\$list@(?P=element)V\?\$allocator@(?P=element)"
        r"@std@@@std@@@std@@QAE@XZ$", mangled)
    if queue_list_dtor:
        return f"{queue_list_dtor.group('owner').lower()}@queue_list_dtor"
    # RMG's branch queue retains ordinary Dinkumware list<TPoint> members.
    # Public erase overloads have the same owner and iterator result: the
    # argument suffix, not size or emission order, distinguishes the range.
    # Keep this admission bounded to class/struct values with their matching
    # default allocator; nested and non-default allocator lists need evidence.
    list_member = re.match(
        r"^(?P<member>\?\?1|\?(?:insert|erase|_Buynode)@)\?\$list@"
        r"(?P<element>[UV](?P<owner>[A-Za-z_]\w*)@@)"
        r"V\?\$allocator@(?P=element)@std@@@std@@(?P<signature>.+)$",
        mangled)
    if list_member:
        member = list_member.group("member")
        signature = list_member.group("signature")
        kind = {
            ("??1", "QAE@XZ"): "list_dtor",
            ("?_Buynode@", "IAEPAU_Node@12@PAU312@0@Z"): "list_buynode",
            ("?erase@", "QAE?AViterator@12@V312@@Z"): "list_erase_iterator",
            ("?erase@", "QAE?AViterator@12@V312@0@Z"): "list_erase_range",
            ("?insert@", "QAE?AViterator@12@V312@AB"
             + list_member.group("element") + "@Z"): "list_insert_single",
        }.get((member, signature))
        if kind:
            return f"{list_member.group('owner').lower()}@{kind}"

    tree_value = re.search(
        r"\?\$_Tree@(?P<key>H|W4[A-Za-z_]\w*@@)[VU]\?\$pair@\$\$CB(?P=key)"
        r"(?:P[AB])?[VU](?P<value>[A-Za-z_]\w*)@",
        mangled)
    # Maps whose key is a class encode that key immediately after `_Tree@`.
    # Keep the mapped value as owner for maps with int or enum keys,
    # and use the named key as the stable owner for maps such as the resource
    # cache (`_Tree@UTCacheMapKey@ResourceManager@@...`).
    tree_named_owner = re.search(
        r"\?\$_Tree@(?:V|U)([A-Za-z_]\w*)@", mangled)
    # A concrete specialization is its own owner; never erase the primitive
    # argument or reuse a typedef spelling that the object cannot establish.
    tree_template_owner = re.search(
        r"\?\$_Tree@(?:V|U)\?\$([A-Za-z_]\w*)@([CDEFGHIJK])@@", mangled)
    tree_pointer_owner = re.search(
        r"\?\$_Tree@P(?:A|B)?(?:V|U)([A-Za-z_]\w*)@", mangled)
    tree_string_owner = re.search(
        r"\?\$_Tree@V\?\$basic_string@D", mangled)
    # `set<primitive>`'s members. The optional `const_iterator@` segment is
    # what lets the nested iterator's `_Inc`/`_Dec` reach this arm: the
    # class-keyed trees below use `re.search` and never noticed, but this one
    # is anchored, so without it `?_Dec@const_iterator@?$_Tree@HH...` fell out
    # of the whole function as None and banked an unjoined 0.0000 row.
    tree_set_primitive = re.match(
        r"^\?\w+@(?:const_iterator@)?\?\$_Tree@([CDEFGHIJK])\1U_Kfn@"
        r"\?\$set@\1", mangled)
    # `set<enum>`'s members: the element `W4Name@@` repeats as the name
    # backreference `W4<n>@`, and the enum's own name is the owner.
    tree_set_enum = re.match(
        r"^\?\w+@(?:const_iterator@)?\?\$_Tree@W4([A-Za-z_]\w*)@@W4\d@"
        r"U_Kfn@\?\$set@W4\1@@", mangled)
    tree_owner = ((DEQUE_PRIMITIVE_ELEMENT[tree_set_primitive.group(1)]
                   + "_set") if tree_set_primitive else
                  (tree_set_enum.group(1) + "_set") if tree_set_enum else
                  tree_value.group("value") if tree_value else
                  tree_named_owner.group(1) if tree_named_owner else
                  (tree_template_owner.group(1) + '_' +
                   DEQUE_PRIMITIVE_ELEMENT[tree_template_owner.group(2)])
                  if tree_template_owner else
                  tree_pointer_owner.group(1) if tree_pointer_owner else
                  "string" if tree_string_owner else None)
    if mangled.startswith("?_Min@?$_Tree@") and tree_value:
        return f"{tree_value.group('value').lower()}@tree_min"
    if mangled.startswith("?insert@?$_Tree@") and tree_owner:
        return f"{tree_owner.lower()}@tree_insert"
    if mangled.startswith("?_Insert@?$_Tree@") and tree_owner:
        return f"{tree_owner.lower()}@tree_node_insert"
    if mangled.startswith("?find@?$_Tree@") and tree_owner:
        return f"{tree_owner.lower()}@tree_find"
    # Const lookup retains this hidden-result wrapper in GetDisplayFace.
    # Keep its const iterator result distinct from mutable end(), including
    # when both overloads emit the same fifteen-byte body.
    if (mangled.startswith("?end@?$_Tree@") and tree_owner
            and mangled.endswith("QBE?AVconst_iterator@12@XZ")):
        return f"{tree_owner.lower()}@tree_const_end"
    if mangled.startswith("?_Dec@const_iterator@?$_Tree@") and tree_owner:
        return f"{tree_owner.lower()}@tree_const_iterator_dec"
    if mangled.startswith("?_Inc@const_iterator@?$_Tree@") and tree_owner:
        return f"{tree_owner.lower()}@tree_const_iterator_inc"
    # The nested iterators' remaining surface. All three keep the tree
    # owner rather than the generic tail's spelling, which cannot tell one
    # tree from another: `??0const_iterator@...` reduces to
    # `const_iterator_const_iterator` - a key deque's own nested iterator
    # produces too - and `??8iterator@...` to `iterator_operator_equal`.
    if mangled.startswith("??0const_iterator@?$_Tree@") and tree_owner:
        return f"{tree_owner.lower()}@tree_const_iterator_ctor"
    if mangled.startswith("??8iterator@?$_Tree@") and tree_owner:
        return f"{tree_owner.lower()}@tree_iterator_equal"
    # ...and the PUBLIC bound search, whose `_Lbound` half already keys
    # above: it is a separate kind rather than a group member because the
    # two live in one object and are 23 and 73 bytes here against 23 and 73
    # in retail, which the size oracle can read only when both are claimed.
    if mangled.startswith("?lower_bound@?$_Tree@") and tree_owner:
        return f"{tree_owner.lower()}@tree_lower_bound"
    if mangled.startswith("?upper_bound@?$_Tree@") and tree_owner:
        return f"{tree_owner.lower()}@tree_upper_bound"
    if mangled.startswith("?equal_range@?$_Tree@") and tree_owner:
        return f"{tree_owner.lower()}@tree_equal_range"
    # The resource cache retains both map::find and _Tree::find. Key the
    # public layer on its named key as well; its const overload and the
    # hinted/range insert overloads have different machine interfaces.
    named_map = re.match(r"^\?(find|insert)@\?\$map@(?:(?:V|U)([A-Za-z_]\w*)@|V\?\$basic_string@D)",
                         mangled)
    if named_map:
        member, owner = named_map.groups()
        owner = owner or "string"
        if (member == "find"
                and "@@QAE?AViterator@?$_Tree@" in mangled):
            return f"{owner.lower()}@map_find"
        if (member == "insert"
                and "@@QAE?AU?$pair@Viterator@?$_Tree@" in mangled):
            return f"{owner.lower()}@map_insert"
    # A cache insertion also retains pair<const char*, resource*>'s
    # two-reference constructor. A generic CLASS_CTOR(pair) becomes
    # ambiguous when the map's iterator/bool result constructor is emitted.
    cstr_pointer_pair = re.fullmatch(
        r"\?\?0\?\$pair@PBDPA(?P<tag>V|U)(?P<owner>[A-Za-z_]\w*)"
        r"@@@std@@QAE@ABQBDABQA(?P=tag)(?P=owner)@@@Z", mangled)
    if cstr_pointer_pair:
        return f"cstr_{cstr_pointer_pair.group('owner').lower()}_pair@pair_ctor"
    # _Tree's two _Copy overloads and its node eraser. `_Copy` is
    # overloaded on the SAME class, so the two arms are separate kinds
    # rather than one two-member group: the node form is the one whose
    # return type is `_Node*` (`IAEPAU_Node@`), the whole-tree form takes
    # `const _Tree&` and returns void.
    if mangled.startswith("?_Copy@?$_Tree@") and tree_owner:
        if "IAEPAU_Node@" in mangled:
            return f"{tree_owner.lower()}@tree_copy_node"
        return f"{tree_owner.lower()}@tree_copy"
    # `_Tree::begin()`, which returns `iterator(_Head->_Left)` through a
    # hidden pointer and therefore IS a real COMDAT rather than an inlined
    # load. Without its own arm it falls out on TEMPLATE_MEMBER_RE as
    # `std__tree_begin` - a spelling no VA_COMPGEN owner can produce, and one
    # every tree instantiation in the image would share.
    if mangled.startswith("?begin@?$_Tree@") and tree_owner:
        return f"{tree_owner.lower()}@tree_begin"
    if mangled.startswith("?_Buynode@?$_Tree@") and tree_owner:
        return f"{tree_owner.lower()}@tree_buynode"
    if mangled.startswith("?_Erase@?$_Tree@") and tree_owner:
        return f"{tree_owner.lower()}@tree_erase"
    # `_Tree::_Init` and `_Tree::operator=`, keyed on the tree owner like
    # every member above rather than through the generic template arms at
    # the foot of this function. Neither generic spelling can be named by a
    # claim: `_Init` lands on TEMPLATE_MEMBER_RE's `std__tree__init`, which
    # collides with basic_streambuf's and basic_filebuf's own nullary
    # `_Init`, and `??4` splits the mangled class on `@@` - a separator a
    # template ARGUMENT LIST already carries - producing the unusable
    # `?$_tree_?$_tree_operator`.
    if mangled.startswith("?_Init@?$_Tree@") and tree_owner:
        return f"{tree_owner.lower()}@tree_init"
    # The constructor `map`'s own constructor calls when it keeps it out of
    # line (GameMap's TCappedObjectTypeInfoMap, h3maped 0x42db19). The
    # generic `??0` arm keys every instantiation as `_tree__tree`, a group
    # whose same-length bodies no oracle can split.
    if mangled.startswith("??0?$_Tree@") and tree_owner:
        return f"{tree_owner.lower()}@tree_ctor"
    if mangled.startswith("??4?$_Tree@") and tree_owner:
        return f"{tree_owner.lower()}@tree_copy_assign"
    # Dinkumware's bidirectional `distance` path retains both the public
    # three-argument wrapper and the tag-dispatched overload.  They have the
    # same algorithm and tree owner, but the extra iterator-category argument
    # removes one otherwise-redundant parameter store in VC6, so keep separate
    # keys rather than relying on link order to identify the 43/40-byte pair.
    if mangled.startswith("?_Distance@std@@") and tree_owner:
        member = ("std_distance_tagged"
                  if "Ubidirectional_iterator_tag@" in mangled
                  else "std_distance")
        return f"{tree_owner.lower()}@{member}"
    # The two bound searches. Same class, same 73-byte shape, and they
    # differ only in which way round the key compare runs, so they are
    # separate kinds for the same reason `_Copy` and `erase` are: a
    # two-member group would have to be told apart by size alone, and
    # here the sizes are equal.
    if mangled.startswith("?_Lbound@?$_Tree@") and tree_owner:
        return f"{tree_owner.lower()}@tree_lbound"
    if mangled.startswith("?_Ubound@?$_Tree@") and tree_owner:
        return f"{tree_owner.lower()}@tree_ubound"
    # Public erase has three overloads: key returns unsigned size_type and
    # takes a const reference (QAEIAB...), while range and single-iterator
    # forms return an iterator. Keep all three apart from private _Erase;
    # neither the return ABI nor the operation can be inferred from size.
    if mangled.startswith("?erase@?$_Tree@") and tree_owner:
        if re.search(r"@@QAEIAB.+@Z$", mangled):
            return f"{tree_owner.lower()}@tree_erase_key"
        if mangled.endswith("V312@0@Z"):
            return f"{tree_owner.lower()}@tree_erase_range"
        return f"{tree_owner.lower()}@tree_erase_iterator"
    # basic_stringbuf's two out-of-line members. Keyed on the TEMPLATE
    # name, not on `_Init` alone: basic_streambuf has a nullary `_Init` of
    # its own and both COMDATs can live in one object.
    if mangled.startswith("?overflow@?$basic_stringbuf@D"):
        return "char@stringbuf_overflow"
    if mangled.startswith("?_Init@?$basic_stringbuf@D"):
        return "char@stringbuf_init"
    # deque's two block-freeing helpers. Its element is a PRIMITIVE here
    # (`?$deque@H` is deque<int>), which the class-name regexes above
    # cannot reach - VC6 spells builtin types as a single letter with no
    # `@` terminator - so the code is decoded directly. The owner spelling
    # follows the one std::copy's int arms already use.
    # deque over a POINTER element - `?$deque@PAV<Class>@@`. The primitive
    # table below cannot reach these, and the two members claimed so far are
    # the message queue's push_back and its map growth helper.
    deque_dtor = re.match(r"^\?\?1\?\$deque@PA[VU]([A-Za-z_]\w*)@@", mangled)
    if deque_dtor:
        return f"{deque_dtor.group(1).lower()}_ptr@deque_dtor"
    deque_pointer = re.match(
        r"^\?(push_back|_Growmap)@\?\$deque@P[AB](?:V|U)([A-Za-z_]\w*)@",
        mangled)
    if deque_pointer:
        member = deque_pointer.group(1).lstrip("_").lower()
        return f"{deque_pointer.group(2).lower()}_ptr@deque_{member}"
    deque_primitive_push = re.match(
        r"^\?push_back@\?\$deque@" + DEQUE_ELEMENT_CODE + r"V\?\$allocator@\1"
        r"@std@@@std@@QAEXAB\1@Z$", mangled)
    if deque_primitive_push:
        owner = _deque_element(deque_primitive_push.group(1))
        return f"{owner}@deque_push_back"
    deque_primitive_grow = re.match(
        r"^\?_Growmap@\?\$deque@" + DEQUE_ELEMENT_CODE + r"V\?\$allocator@\1"
        r"@std@@@std@@IAEPAPA\1I@Z$", mangled)
    if deque_primitive_grow:
        owner = _deque_element(deque_primitive_grow.group(1))
        return f"{owner}@deque_growmap"
    # deque's nested `const_iterator`'s default constructor, over the same
    # POINTER element the two members above key on. The generic `??0` arm
    # reduces it to `const_iterator_const_iterator`, which _Tree's own
    # nested iterator produces as well, so it needs the element back.
    deque_const_iterator = re.match(
        r"^\?\?0const_iterator@\?\$deque@P[AB](?:V|U)([A-Za-z_]\w*)@",
        mangled)
    if deque_const_iterator:
        # Two overloads share this spelling and one object emits both, so
        # the ARITY separates them the way it separates basic_string's
        # append/assign pairs: the nullary form ends `QAE@XZ`, the
        # `(cur, node)` form carries its two pointer arguments. Left as one
        # group they would have to be told apart by length alone.
        member = ("deque_const_iterator_ctor"
                  if mangled.endswith("@XZ")
                  else "deque_const_iterator_ctor_node")
        return f"{deque_const_iterator.group(1).lower()}_ptr@{member}"
    deque_primitive = re.match(
        r"^\?(_Free(?:front|back))@\?\$deque@" + DEQUE_ELEMENT_CODE + r"V\?\$allocator@",
        mangled)
    if deque_primitive:
        element = _deque_element(deque_primitive.group(2))
        if element:
            member = deque_primitive.group(1).lstrip("_").lower()
            return f"{element}@deque_{member}"
    # The protected void _Add retains no iterator-reference return. Retail
    # 0x4491c0 is this body, not the enclosing public operator+=; both use
    # identical arithmetic but have different return-value obligations.
    deque_const_add = re.match(
        r"^\?_Add@const_iterator@\?\$deque@" + DEQUE_ELEMENT_CODE + r"V\?\$allocator@\1"
        r"@std@@@std@@IAEXH@Z$", mangled)
    if deque_const_add:
        element = _deque_element(deque_const_add.group(1))
        return f"{element}@deque_const_iterator_add"
    deque_iterator = re.match(
        r"^\?\?Yiterator@\?\$deque@" + DEQUE_ELEMENT_CODE + r"V\?\$allocator@", mangled)
    if deque_iterator:
        element = _deque_element(deque_iterator.group(1))
        if element:
            return f"{element}@deque_iterator_add_assign"
    deque_erase = re.match(
        r"^\?erase@\?\$deque@" + DEQUE_ELEMENT_CODE + r"V\?\$allocator@", mangled)
    if deque_erase:
        element = _deque_element(deque_erase.group(1))
        if element:
            return f"{element}@deque_erase"
    # ...and the block-BUYING half, whose deque element here is an
    # ordinary pointer-to-class, so the usual `P[AB](V|U)<Name>@` shape
    # names it.
    deque_class = re.match(
        r"^\?(_Buyback)@\?\$deque@(?:P[AB])?(?:V|U)([A-Za-z_]\w*)@",
        mangled)
    if deque_class:
        member = deque_class.group(1).lstrip("_").lower()
        return f"{deque_class.group(2).lower()}@deque_{member}"
    vector_owner = _vector_owner(mangled)
    if mangled.startswith("??1?$vector@") and vector_owner:
        return f"{vector_owner}@vector_dtor"
    if mangled.startswith("??_H@"):
        # MSVC's array/vector constructor iterator is type-erased in its
        # public name: the element constructor arrives as a function-pointer
        # argument.  There can be only one ??_H COMDAT spelling in a TU, so
        # its claim key is intentionally independent of the descriptive
        # source owner.
        return "vector_constructor_iterator"
    if mangled.startswith("?size@?$vector@") and vector_owner:
        return f"{vector_owner}@vector_size"
    # The mutable, parameterless iterator getters return a raw pointer in
    # VC6's vector. Keep const overloads and other container families apart.
    if (vector_owner and re.search(r"@std@@QAEP[AB].+XZ$", mangled)):
        for member in ("begin", "end"):
            if mangled.startswith(f"?{member}@?$vector@"):
                return f"{vector_owner}@vector_{member}"
    if mangled.startswith("?capacity@?$vector@") and vector_owner:
        return f"{vector_owner}@vector_capacity"
    if mangled.startswith("?clear@?$vector@") and vector_owner:
        return f"{vector_owner}@vector_clear"
    if mangled.startswith("?push_back@?$vector@") and vector_owner:
        return f"{vector_owner}@vector_push_back"
    if mangled.startswith("?reserve@?$vector@") and vector_owner:
        return f"{vector_owner}@vector_reserve"
    if mangled.startswith("?resize@?$vector@") and vector_owner:
        return f"{vector_owner}@vector_resize"
    if mangled.startswith("?insert@?$vector@") and vector_owner:
        return f"{vector_owner}@vector_insert"
    if mangled.startswith("?erase@?$vector@") and vector_owner:
        return f"{vector_owner}@vector_erase"
    if mangled.startswith("?_Destroy@?$vector@") and vector_owner:
        return f"{vector_owner}@vector_destroy"
    if mangled.startswith("?_Ucopy@?$vector@") and vector_owner:
        return f"{vector_owner}@vector_ucopy"
    if mangled.startswith("?_Ufill@?$vector@") and vector_owner:
        return f"{vector_owner}@vector_ufill"
    if mangled.startswith("??4?$vector@") and vector_owner:
        return f"{vector_owner}@vector_copy_assign"
    bitset_width = _bitset_width(mangled)
    if bitset_width is not None:
        if mangled.startswith("??0?$bitset@"):
            return f"bitset{bitset_width}@bitset_ctor"
        if mangled.startswith("??A?$bitset@"):
            return f"bitset{bitset_width}@bitset_subscript"
        if mangled.startswith("??4reference@?$bitset@"):
            return f"bitset{bitset_width}@bitset_reference_assign"
        if mangled.startswith("??_4?$bitset@"):
            return f"bitset{bitset_width}@bitset_and_assign"
        if mangled.startswith("??U@"):
            return f"bitset{bitset_width}@bitset_or"
        for member in (
                "_Tidy", "_Xran", "_Xinv", "flip", "count", "any", "set",
                "test"):
            if mangled.startswith(f"?{member}@?$bitset@"):
                return (f"bitset{bitset_width}@bitset_"
                        f"{member.lstrip('_').lower()}")
    # `operator>>(basic_istream<char>&, bitset<N>&)` - a free function, so it
    # carries no class to key on; the WIDTH is the only thing separating this
    # image's two instantiations, exactly as it does for the members above.
    if bitset_width is not None and mangled.startswith(
            "??5@YIAAV?$basic_istream@DU?$char_traits@D@std@@@std@@AAV01@"
            "AAV?$bitset@"):
        return f"bitset{bitset_width}@istream_extract_bitset"
    deque_iterator = re.match(
        r"^\?\?([EF])iterator@\?\$deque@" + DEQUE_ELEMENT_CODE + r"V\?\$allocator@",
        mangled)
    if deque_iterator:
        element = _deque_element(deque_iterator.group(2))
        member = "inc" if deque_iterator.group(1) == "E" else "dec"
        return f"{element}@deque_iterator_{member}"
    iterator_width = _template_width(mangled, "bitset_iterator")
    if iterator_width is not None and mangled.startswith(
            "??D?$bitset_iterator@"):
        return f"bitset{iterator_width}@bitset_iterator_deref"
    if mangled.startswith("?_Construct@std@@YIXPAV?$basic_string@D"):
        return "string@std_construct"
    # Scalar placement construction has no class identifier. Require the
    # destination and const-reference source to carry the same builtin type;
    # a conversion overload must not borrow this source claim's identity.
    construct_scalar = re.fullmatch(
        r"\?_Construct@std@@Y[AI]XPA([CDEFGHIJK]|_N)AB\1@Z", mangled)
    if construct_scalar:
        return (f"{DEQUE_PRIMITIVE_ELEMENT[construct_scalar.group(1)]}"
                "@std_construct")
    # For a scoped enum the const-reference argument repeats the enum and
    # scope as 2 and 3; ResourceManager's anonymous t_lod_id adds VC6's
    # `?%` scope between them, repeated as 2, 3 and 4.
    construct_enum = re.fullmatch(
        r"\?_Construct@std@@Y[AI]XPAW4([A-Za-z_]\w*)@"
        r"(?:[A-Za-z_]\w*@@ABW423|\?%[^@]+@[A-Za-z_]\w*@@ABW4234)@@Z", mangled)
    if construct_enum:
        return f"{construct_enum.group(1).lower()}@std_construct"
    # A map with an int or enum key constructs pair<const Key, T>.
    # Match the mapped type T with the _pair suffix.
    construct_pair = re.match(
        r"^\?_Construct@std@@YIXPAU\?\$pair@\$\$CB(?:H|W4[A-Za-z_]\w*@@)[VU]([A-Za-z_]\w*)@",
        mangled)
    if construct_pair:
        return f"{construct_pair.group(1).lower()}_pair@std_construct"
    # ...and the same value_type over a map whose KEY is a POINTER, which
    # mangles as `QAV<T>@@` rather than `$$CBH` and so cannot reach the arm
    # above. Without it the whole spelling falls through to the generic tail
    # as `std__construct`, which no VA_COMPGEN owner can produce.
    # _Construct(T**, T* const&), e.g. the game window's widget list.
    construct_ptr = re.fullmatch(
        r"\?_Construct@std@@Y[AI]XPAPA(?P<tag>[VU])([A-Za-z_]\w*)@@ABQA(?P=tag)2@@Z", mangled)
    if construct_ptr:
        return f"{construct_ptr.group(2).lower()}_ptr@std_construct"
    construct_ptr_pair = re.match(
        r"^\?_Construct@std@@YIXPAU\?\$pair@QA(?:V|U)([A-Za-z_]\w*)@",
        mangled)
    if construct_ptr_pair:
        return f"{construct_ptr_pair.group(1).lower()}_pair@std_construct"
    #: `_Construct<vector<T>>` - the element is itself a template, which
    #: the identifier regex below cannot reach. Keyed `<t>_vector` like
    #: nested_vector_element above, so it reads with its siblings.
    #: `_Construct<pair<const basic_string<char>, int>>` - the map<string,int>
    #: value type. The pair arm below keys on an INT first member, which this
    #: one inverts, so it needs its own spelling.
    if (mangled.startswith(
            "?_Construct@std@@YIXPAU?$pair@$$CBV?$basic_string@D")
            and mangled.endswith("H@1@ABU21@@Z")):
        return "string_int_pair@std_construct"
    #: ...and TUniqueSet<string>'s map<string, size_t> value type.
    if (mangled.startswith(
            "?_Construct@std@@YIXPAU?$pair@$$CBV?$basic_string@D")
            and mangled.endswith("I@1@ABU21@@Z")):
        return "string_uint_pair@std_construct"
    construct_vector = re.match(
        r"^\?_Construct@std@@YIXPAV\?\$vector@(?:V|U)([A-Za-z_]\w*)@",
        mangled)
    if construct_vector:
        return f"{construct_vector.group(1).lower()}_vector@std_construct"
    construct_owner = re.match(
        r"^\?_Construct@std@@YIXPA(?:V|U)([A-Za-z_]\w*)@", mangled)
    if construct_owner:
        return f"{construct_owner.group(1).lower()}@std_construct"
    # std::copy over vector<T> values uses the same nested-element owner
    # spelling as _Construct<vector<T>> and vector<vector<T>> members.
    copy_vector = re.match(
        r"^\?copy@std@@YIPAV\?\$vector@(?:V|U)([A-Za-z_]\w*)@", mangled)
    if copy_vector:
        return f"{copy_vector.group(1).lower()}_vector@std_copy"
    copy_owner = re.match(
        r"^\?copy@std@@YI(?:PA|PB)(?:V|U)([A-Za-z_]\w*)@", mangled)
    if copy_owner:
        return f"{copy_owner.group(1).lower()}@std_copy"
    if mangled.startswith("?copy@std@@YIPAHPAH"):
        return "int@std_copy"
    if mangled.startswith("?copy@std@@YIPAHPBH"):
        return "const_int@std_copy"
    if mangled.startswith(
            "?put@?$basic_ostream@DU?$char_traits@D@std@@@std@@"):
        return "char@ostream_put"
    if mangled.startswith(
            "??6std@@YAAAV?$basic_ostream@DU?$char_traits@D@std@@") \
            and mangled.endswith("@PBD@Z"):
        return "char@ostream_insert_cstr"
    if (mangled.startswith("?_Insertion_sort_1@std@@")
            and "CampaignHeaderPointerLess" in mangled):
        return "campaignheaderpointerless@insertion_sort_1"
    # The spellbook's own list sort. Named explicitly beside the campaign
    # one rather than generalized: the two instantiations put DIFFERENT
    # things in the mangling (that one names its predicate, this one its
    # element), so no single extraction covers both.
    if (mangled.startswith("?_Insertion_sort_1@std@@")
            and "TSpellbookEntry" in mangled):
        return "tspellbookentry@insertion_sort_1"
    algorithm_key = _std_algorithm_key(mangled)
    if algorithm_key:
        return algorithm_key
    exact_stream_member = CHAR_STREAM_EXACT_MEMBERS.get(mangled)
    if exact_stream_member:
        return f"char@{exact_stream_member}"
    for prefix, suffix, member in CHAR_STREAM_MEMBERS:
        if mangled.startswith(prefix) and (suffix is None
                                           or mangled.endswith(suffix)):
            return f"char@{member}"
    if mangled.startswith(
            "?xsputn@?$basic_streambuf@DU?$char_traits@D@std@@@std@@"):
        return "char@streambuf_xsputn"
    if (mangled.startswith("?assign@?$basic_string@D")
            and mangled.endswith("@PBDI@Z")):
        return "char@basic_string_assign_ptr_size"
    doraise = re.match(r"^\?_Doraise@([A-Za-z_]\w*)@std@@", mangled)
    if doraise:
        return f"{doraise.group(1).lower()}@exception_doraise"
    call_operator = re.match(
        r"^\?\?R((?:[A-Za-z_]\w*@)+)@[A-Z]", mangled)
    if call_operator:
        owner = "_".join(reversed(call_operator.group(1).strip("@").split("@")))
        return f"{owner}_operator_call".lower()
    if mangled.startswith("??_G"):
        # scalar deleting destructor - joined by the VA_COMPGEN
        # SCALAR_DELETING_DTOR claims (owner = the class)
        owner = mangled[4:]
        if owner.startswith("?$"):
            # A class-template owner starts `?$Class@...`; only the stable
            # template name joins, exactly as the ??_D arm below already does
            # (pairs CAutoArray<T> scalar-deleting-dtors in dxplay/mpw).
            cls = owner[2:].split("@", 1)[0]
        else:
            cls = owner.split("@@", 1)[0].split("@")[0]
        return f"{cls}_{cls}".lower() + "@gdtor"
    if mangled.startswith("??_E"):
        # vector deleting destructor - another real named COFF public,
        # distinct from both ??_G and std::vector<T>::~vector.
        cls = mangled[4:].split("@@", 1)[0].split("@")[0]
        return f"{cls}_{cls}".lower() + "@vdtor"
    if mangled.startswith("??_F"):
        # MSVC's `default constructor closure'. The first admitted case is
        # vector<CObjectType>; VA_COMPGEN's identifier-only owner names the
        # element class, which is stable even though the full template type
        # cannot be a macro argument without exposing its comma list.
        # The INNERMOST class name, deliberately: this arm predates
        # `_vector_owner`'s composite spellings and keeps its own regex so
        # a nested element still keys the way the admitted claim spells it.
        vector_element = re.search(
            r"\?\$vector@(?:(?:P[AB][VU])|(?:V|U|W4))?"
            r"([A-Za-z_]\w*)@", mangled)
        if vector_element:
            return f"{vector_element.group(1).lower()}@fctor"
        owner = mangled[4:]
        cls = (owner[2:].split("@", 1)[0] if owner.startswith("?$") else
               owner.split("@@", 1)[0].split("@")[0])
        return f"{cls.lower()}@fctor" if cls else None
    pair_dtor = re.match(
        r"^\?\?1\?\$pair@\$\$CB(H|W4[A-Za-z_]\w*@@)[VU]([A-Za-z_]\w*)@"
        r"(?:[A-Za-z_]\w*@)*@@std@@", mangled)
    if pair_dtor:
        key = "int" if pair_dtor.group(1) == "H" else "enum"
        return f"{pair_dtor.group(2).lower()}@pair_const_{key}_dtor"
    # ...and the map<string,int> value_type's two-argument constructor,
    # which the generic `??0` arm below reduces to the useless `pair_pair` -
    # a key EVERY pair constructor in a TU shares, including the
    # `pair<iterator, bool>` that `_Tree::insert` returns. Keyed
    # `string_int_pair`, the spelling `_Construct`'s own arm above already
    # uses for the same value type.
    if (mangled.startswith("??0?$pair@$$CBV?$basic_string@D")
            and mangled.endswith("@ABH@Z")):
        return "string_int_pair@pair_ctor"
    if (mangled.startswith("??0?$pair@$$CBV?$basic_string@D")
            and mangled.endswith("@ABI@Z")):
        return "string_uint_pair@pair_ctor"
    if mangled.startswith("??_D"):
        # MSVC's virtual-base destructor closure, distinct from both the
        # ordinary and deleting destructors for this class.
        owner = mangled[4:]
        if owner.startswith("?$"):
            # A class-template owner starts `?$Class@...`; only the stable
            # template name participates in the source join, just as it does
            # for ordinary template members below.
            cls = owner[2:].split("@", 1)[0]
        else:
            cls = owner.split("@@", 1)[0].split("@")[0]
        return f"{cls}__vbase_destructor".lower()
    if mangled.startswith("??0") or mangled.startswith("??1"):
        owner = mangled[3:]
        if owner.startswith("?$"):
            # Ordinary ctors/dtors of a global class template use
            # `??[01]?$Class@...`; retain only the stable template name,
            # exactly as the member and deleting-dtor arms above do.
            cls = owner[2:].split("@", 1)[0]
        else:
            cls = owner.split("@@", 1)[0].split("@")[0]
        key = f"{cls}_{cls}".lower()
        return f"{key}@dtor" if mangled.startswith("??1") else key
    if mangled.startswith("??4"):
        cls = mangled[3:].split("@@", 1)[0].split("@")[0]
        return f"{cls}_{cls}_operator".lower()
    if mangled.startswith("??8"):
        cls = mangled[3:].split("@@", 1)[0].split("@")[0]
        return f"{cls}_operator_equal".lower() if cls else None
    if mangled.startswith("??9"):
        cls = mangled[3:].split("@@", 1)[0].split("@")[0]
        return f"{cls}_operator_not_equal".lower() if cls else None
    value_operator = re.match(
        r"^\?\?([DGHKMY])((?:[A-Za-z_]\w*@)*)@[A-Z]", mangled)
    if value_operator:
        owner = "_".join(reversed(value_operator.group(2).strip("@").split("@")))
        operation = VALUE_OPERATOR_CODES[value_operator.group(1)]
        return f"{owner + '_' if owner else ''}operator_{operation}".lower()
    m = GLOBAL_TEMPLATE_MEMBER_RE.match(mangled)
    if m:
        # member of a global class template: template_member. Global owners
        # end in four @ characters; there is no namespace component between
        # the template argument list and the member-function type.
        return f"{m.group(2)}_{m.group(1)}".lower()
    m = TEMPLATE_MEMBER_RE.match(mangled)
    if m:
        # member of a class template: namespace_template_member, the same
        # spelling scan_file derives from `std::vector<int>::begin`
        # once TEMPLATE_ARGS_RE has dropped the argument list
        return f"{m.group(3)}_{m.group(2)}_{m.group(1)}".lower()
    if not mangled.startswith("?") or mangled.startswith("??"):
        # C-mangled stdcall/fastcall publics: _name@N / @name@N -> name
        # (extern "C" __stdcall in a game TU; first hit _WinMain@16).
        # Plain cdecl _name is left alone - no claim needs it yet.
        m = re.match(r"^[_@]([A-Za-z_$][\w$]*)@\d+$", mangled)
        if m:
            return m.group(1).lower()
        return None
    components = mangled[1:].split("@@", 1)[0].split("@")
    qualified = list(reversed(components[1:])) + [components[0]]
    return "_".join(qualified).lower()


def _base_authority_names(unit: str) -> dict:
    """The `key -> [(mangled, content_size)...]` half of the base-obj scan;
    see `_base_authority_scan`."""
    return _base_authority_scan(unit)[0]


def _base_authority_digests(unit: str) -> dict:
    """`mangled -> sha1 of the symbol's section content AND its relocation
    stream`, the side channel the ICF oracle reads.

    The relocations are load-bearing and were a real defect when they were
    left out: remote.obj's `??_G?$CAutoArray@VCDPlaySession@@` and
    `??_G?$CAutoArray@VCDPlayPlayer@@` have IDENTICAL section bytes,
    because the one thing that separates them - the vftable each stores -
    is a relocation, and a relocation's field is zero in the object. They
    are NOT folded in retail: the two vftables 0x6400d8 and 0x640f24 differ
    in exactly one slot, their own `??_G`, which is what keeps the bodies
    (and therefore the tables) distinct. Digesting content alone read them
    as twins and bound the claim to a spelling already proven at another
    address, which the delinker refused - correctly."""
    return _base_authority_scan(unit)[1]


def _base_authority_scan(unit: str) -> tuple:
    """key -> [(mangled, content_size)...] defined text symbols (external
    or file-static function) of the
    unit's compiled base obj, each key's list in DEFINITION order (COFF
    section order - VC6 emits one COMDAT per function in source order,
    so an overload group's order matches the claims' rva order).
    content_size is the symbol's section raw size minus the trailing
    0x90 COMDAT-alignment fill (same rule the comparison normalization
    applies) - the discriminator for overload groups that carry
    unclaimed members retail dropped."""
    obj = common.HOMM3_DIR / _image_path(f"build/objdiff/base/{unit}.obj")
    if not obj.is_file():
        return {}, {}
    # Read on every lookup: rebuilds/merges may preserve size and timestamps.
    # Only parsing is reused, keyed by the complete object bytes. Return private
    # containers so callers cannot mutate the cached authority for later joins.
    groups, digests = _parse_base_authority(obj.read_bytes())
    return {key: list(group) for key, group in groups.items()}, dict(digests)


def _icf_digests(bodies: dict, relocs: dict) -> dict:
    """`name -> digest` of each function's bytes and relocations, with a
    relocation to another function of the same object read the way
    /OPT:ICF compares it: through that function's own digest. Two
    instantiations that differ only in WHICH identical helper they call
    (CampaignDoc's two TChoice vectors: `_Construct`, `_Ufill` and `_Ucopy`
    of either element) are one body; bodies whose targets really differ
    (remote's two `CAutoArray` vftables, which are data) stay apart.

    `bodies`: name -> section bytes (None: no body, digest ""); `relocs`:
    name -> [(offset, type, target name)]. Partition refinement: round 0
    digests each body with its in-object code targets blanked, and every
    round appends the targets' previous digests, until a round splits no
    class. Each round is linear in the relocations and the rounds are
    bounded by the number of functions, so call chains and cycles cost
    what their edges cost (a recursive expansion was exponential)."""
    local = {name for name, body in bodies.items() if body is not None}
    base = {}
    for name in local:
        stream = hashlib.sha1(bodies[name])
        for offset, kind, target in relocs.get(name, ()):
            shown = "=" if target in local else target
            stream.update(f"|{offset:x},{kind:x},{shown}".encode())
        base[name] = stream.hexdigest()
    edges = {name: [target for _o, _k, target in relocs.get(name, ())
                    if target in local] for name in local}
    labels = dict(base)
    classes = len(set(labels.values()))
    for _round in range(len(local)):
        refined = {}
        for name in local:
            stream = hashlib.sha1(base[name].encode())
            for target in edges[name]:
                stream.update(b"|" + labels[target].encode())
            refined[name] = stream.hexdigest()
        count = len(set(refined.values()))
        labels = refined
        if count == classes:
            break
        classes = count
    digests = {name: "" for name, body in bodies.items() if body is None}
    digests.update(labels)
    return digests


@lru_cache(maxsize=256)
def _parse_base_authority(data: bytes) -> tuple:
    """Parse symbol authority once per distinct COFF object in this process."""
    nsec, = struct.unpack_from("<H", data, 2)
    section_sizes = {}
    section_bytes = {}
    section_relocs = {}
    section_code = {}
    for index in range(nsec):
        header = 20 + index * 40
        raw_size, raw_offset = struct.unpack_from("<II", data, header + 16)
        content = raw_size
        raw = b""
        if raw_offset:
            raw = data[raw_offset:raw_offset + raw_size]
            run = 0
            while run < len(raw) and run < 15 and raw[len(raw) - 1 - run] == 0x90:
                run += 1
            content = raw_size - run
        section_sizes[index + 1] = content
        section_code[index + 1] = bool(struct.unpack_from("<I", data, header + 36)[0] & 0x20)
        reloc_offset, = struct.unpack_from("<I", data, header + 24)
        reloc_count, = struct.unpack_from("<H", data, header + 32)
        section_relocs[index + 1] = [
            struct.unpack_from("<IIH", data, reloc_offset + entry * 10)
            for entry in range(reloc_count)] if reloc_offset else []
        section_bytes[index + 1] = raw[:content]
    symoff, nsyms = struct.unpack_from("<II", data, 8)
    strtab = symoff + nsyms * 18
    def symname(o):
        if struct.unpack_from("<I", data, o)[0] == 0:
            so = struct.unpack_from("<I", data, o + 4)[0]
            return data[strtab + so:data.index(b"\0", strtab + so)].decode(
                errors="replace")
        return data[o:o + 8].rstrip(b"\0").decode(errors="replace")
    ordered = []
    o, i = symoff, 0
    while i < nsyms:
        section = struct.unpack_from("<h", data, o + 12)[0]
        storage = data[o + 16]
        # Defined externals, plus file-static FUNCTIONS (storage 3 with
        # a C++-mangled name; first: monframeinfo's static
        # InitializeCreatureAnimationTraits, which retail keeps static -
        # the mangled spelling is still the true pairing name). Static
        # DATA never mangles (`_name`), so _demangle_key drops it.
        if storage in (2, 3) and section > 0:
            name = symname(o)
            key = _demangle_key(name)
            if key:
                ordered.append((section, key, name,
                                section_sizes.get(section, 0)))
            elif name.startswith("??") or "@?%" in name:
                # The IR join already has the exact Clang-mangled spelling;
                # keep other C++ operators, and members of classes in an
                # anonymous namespace (VC6's `?%<file><n>@` scope), in the
                # authority set even when the weaker lexical-key join has
                # no safe key for them.
                ordered.append((section, "@mangled:" + name, name,
                                section_sizes.get(section, 0)))
            elif (section_code.get(section)
                  and re.fullmatch(r"_[A-Za-z_]\w*(@\d+)?", name)):
                # A C-linkage function (Victor's C members, and the
                # functions their extern "C" header declares to C++): the
                # IR join's spelling is the object's `_name` / `_name@N`.
                # A C file-static function (savepcx.c's kernels) has the
                # same spelling with static storage.
                ordered.append((section, "@mangled:" + name, name,
                                section_sizes.get(section, 0)))
        aux = data[o + 17]
        o += 18 * (1 + aux)
        i += 1 + aux
    groups, sections = {}, {}
    for section, key, name, content in sorted(ordered):
        groups.setdefault(key, []).append((name, content))
        sections[name] = section
    bodies = {name: section_bytes.get(section) for name, section in sections.items()}
    relocs = {name: [(offset, kind, symname(symoff + symbol_index * 18))
                     for offset, symbol_index, kind in section_relocs.get(section, ())]
              for name, section in sections.items()}
    digests = _icf_digests(bodies, relocs)
    return groups, digests


_ANONYMOUS_ORIGIN = re.compile(r"(.+\.(?:cpp|cxx|cc|c|h|hpp|inl))\d+", re.I)


@lru_cache(maxsize=None)
def _retail_source_paths() -> dict[str, str]:
    """Source paths presented to VC6 for this image, keyed by unit."""
    from homm3.core import retail_source
    table = common.HOMM3_DIR / _image_path(retail_source.COMPILE_TABLE)
    paths = {unit.lower(): path.lower()
             for unit, (path, _) in retail_source.read_compile_paths(table).items()}
    paths.update({unit.lower(): row.path.lower()
                  for unit, row in retail_source.load(common.HOMM3_DIR).items()})
    return paths


def own_anonymous_scope(scope: str, unit: str) -> bool:
    """Whether VC6's anonymous scope `<path><n>` (the text between `?%` and
    `@`) is declared by `unit`'s own source or header.

    A checkout path names the unit by its stem. A different stem requires
    the exact configured path for this unit and image. For example,
    rmg_terrain uses the proven Editor\\TerrainPlacement.cpp in the map
    editor and the inferred Game\\TerrainPlacement.cpp in the game."""
    origin = _ANONYMOUS_ORIGIN.fullmatch(scope)
    if not origin:
        return False
    if Path(origin.group(1).replace('\\', '/')).stem.lower() == unit.lower():
        return True
    return _retail_source_paths().get(unit.lower()) == origin.group(1).lower()


def vc6_function_name(mangled: str, candidates, unit: str) -> str | None:
    """Resolve validated compiler-specific spellings without changing the ABI.

    Clang hashes the namespace; VC6 embeds its first declaration's filename
    and a number. That declaration can be in the owning module's header.
    Keep the entire class/member/signature suffix and require one symbol in
    the owning object's source module. A member-template constructor or a
    free less-than template over one or two primitive types has its own
    narrow VC6 spelling bridge below.
    Other names remain exact matches.
    """
    if mangled in candidates:
        return mangled
    # VC6 omits the function-template argument list from a member-template
    # constructor or a free operator template (`??$?0H@` -> `??0`, `??$?MII@@`
    # -> `??M@`), while Clang keeps it. Confirm each primitive argument in a
    # concrete class specialization of the signature and retain the complete
    # scope/calling/signature suffix. A member operator template deduced from
    # its last const-reference parameter (RawStream.h's `TRawOStream::
    # operator<< <long>(const long&)`, `??$?6J@...ABJ@Z` -> `??6...ABJ@Z`)
    # carries its one primitive argument as that parameter's type instead.
    template = re.fullmatch(r'\?\?\$\?([0-9M])([CDEFGHIJK]{1,2})@(.+)', mangled)
    if template and (all(re.search(
            r'\?\$[A-Za-z_]\w*@' + argument + r'@@', template.group(3))
            for argument in template.group(2))
            or (len(template.group(2)) == 1
                and template.group(3).endswith('AB' + template.group(2) + '@Z'))):
        spelling = '??' + template.group(1) + template.group(3)
        if spelling in candidates:
            return spelling
    # ...and a free function template's (`??$writeContainer@VTRumor@@@@YAX`
    # -> `?writeContainer@@YAX`, RawStream.h). Confirm each deduced class or
    # enum in the signature. For a primitive instance like t_limit<int>,
    # the return and every parameter are const T& (0 repeats parameter 1).
    free = re.fullmatch(r'\?\?\$([A-Za-z_]\w*)@(.+?)@@(Y[A-Z].+)', mangled)
    if free:
        name, types, signature = free.groups()
        arguments = re.findall(r'([VU]|W4)([A-Za-z_]\w*(?:@[A-Za-z_]\w*)*)@@', types)
        named_types = (''.join(f'{kind}{arg}@@' for kind, arg in arguments) == types
                       and all(any(f'{spelled}{arg}@' in signature
                                   for spelled in (('W4',) if kind == 'W4' else ('V', 'U')))
                               for kind, arg in arguments))
        same_ref = (re.fullmatch(r'[CDEFGHIJK]', types)
                    and re.fullmatch(rf'Y[A-Z]AB{types}AB{types}0*@Z', signature))
        spelling = '?' + name + '@@' + signature
        if (named_types or same_ref) and spelling in candidates:
            return spelling
    clang_anon = re.compile(r"@\?A0x[0-9A-Fa-f]+@")
    if not clang_anon.search(mangled):
        return None
    expected = clang_anon.sub("@?anonymous@", mangled)
    # In a constructor of an anonymous-namespace class, a nested parameter
    # type can reuse both enclosing names. Clang repeats the namespace hash
    # after class back-reference 0; VC6 reuses the namespace at slot 1.
    ctor = re.match(r"^\?\?0\w+@(\?A0x[0-9A-Fa-f]+@)@", mangled)
    if ctor:
        expected = expected.replace("@0" + ctor[1] + "@", "@01@")
    # In a simple member the function and class take slots 0 and 1.
    # A repeated parameter type can reuse both its name and its namespace.
    # VC6 stores the namespace at 2, shifting subsequent names by one
    # (pickTransitionTile's TFlippedState*: PAU3?A0x...@@ -> PAU42@).
    member = re.match(r"^\?\w+@\w+@(\?A0x[0-9A-Fa-f]+@)@", mangled)
    repeated = re.search(r"(?:[VU]|W4)[2-8]\?A0x", mangled) if member else None
    if member and repeated:
        scope = re.escape(member[1]) + "@"
        signature = re.sub(
            r"([VU]|W4)([2-8])" + scope,
            lambda m: m[1] + str(int(m[2]) + 1) + "2@",
            mangled[member.end():])
        expected = (clang_anon.sub("@?anonymous@", member[0])
                    + signature.replace("@" + member[1] + "@", "@2@"))
    # VC6 counts its `?%` scope as a name for back-references and Clang does
    # not count `?A0x`, so a later class name reused in the signature can
    # carry a different back-reference digit (`ABV2@` against `ABV1@`).
    backref = re.compile(r"(?<=[VU])\d(?=@)|(?<=W4)\d(?=@)")

    # VC6 also back-references its `?%` scope where it recurs in the
    # signature (a class of the same anonymous namespace: `VTClass@1@`);
    # Clang spells the hashed namespace out again (`VTClass@?A0x..@@`).
    def scope_recurrence(name: str) -> str:
        head, scope, tail = name.partition("@?anonymous@")
        return head + scope + re.sub(r"@(?:\?anonymous@|\d)@", "@#@", tail)
    exact, masked = [], []
    for candidate in candidates:
        anon = re.search(r"@\?%([^@]+)@", candidate)
        if not anon:
            continue
        if not own_anonymous_scope(anon.group(1), unit):
            continue
        spelled = candidate[:anon.start()] + "@?anonymous@" + candidate[anon.end():]
        if spelled == expected:
            exact.append(candidate)
        elif repeated:
            continue  # Both back-references are known.
        elif backref.sub("#", spelled) == backref.sub("#", expected):
            masked.append(candidate)
        elif scope_recurrence(spelled) == scope_recurrence(expected):
            masked.append(candidate)
    if exact:
        return exact[0] if len(exact) == 1 else None
    return masked[0] if len(masked) == 1 else None


def vc6_data_name(mangled: str, candidates, unit: str) -> str | None:
    """VC6's emitted spelling of a clang-typed DATA declaration, or None.

    Clang hashes an anonymous namespace (`?A0x<hash>@`) where VC6 embeds the
    declaring file (`?%<path><n>@`), the two number a function-local
    static's lexical scope differently (`?1??` versus `?BC@??`), VC6
    gives a reference to a const object the const storage class, and VC6
    emits a namespace-scope const object (internal linkage) under its bare
    C name. Everything
    else must agree exactly, an anonymous scope must come from the owning
    unit's own source file, and exactly one emitted name may match.
    """
    if mangled in candidates:
        return mangled
    # a reference to a const object: VC6 gives the variable the referent's
    # const storage class (`?k@@3ABQBDB`), clang none (`...A`)
    if re.search(r"@3AB.*A$", mangled) and mangled[:-1] + "B" in candidates:
        return mangled[:-1] + "B"
    # The claim spells its anonymous namespace as clang's hash (`?A0x..@`)
    # or, once retail_labels.data.own_anonymous_namespace has respelled a
    # TU's own namespace, as a reviewed retail scope (`?%<path><n>@`) - at
    # every occurrence, the recurrence in the datum's type included, where
    # VC6 back-references the scope (`VTPattern@2@B`).
    clang_anon = re.compile(r"\?A0x[0-9A-Fa-f]+@|\?%[^@]+@")
    # a namespace-scope const object has internal linkage, and VC6 emits it
    # under its bare C name (`_castleGenerator2`), whatever its namespace
    internal = re.fullmatch(r"\?(\w+)@(?:\?A0x[0-9A-Fa-f]+@|\?%[^@]+@)?@3.*B", mangled)
    if internal and "_" + internal.group(1) in candidates:
        return "_" + internal.group(1)
    if not (clang_anon.search(mangled) or msvc_names.LOCAL_STATIC_SCOPE.search(mangled)):
        return None

    # VC6 names a function-local class in a local static's type without its
    # scope (`UTBuildingTextRef@@A`), clang with it (`...@?1??1@YAXXZ@A`).
    # A member function's signature back-references classes (`ABEPBV3@XZ`).
    local_type = re.compile(r"@\?(?:[0-9]|[A-P]+@)\?\?(?:[0-9]+@|[^@]+@@)"
                            r"(?:[A-Z0-9_$]|[0-9]@)*@(?=[AB]$)")
    # ...and within a member function, by back-references to that function's
    # own class scope (`UTSprites@23@A` in TGUITown::_getPSprite).
    member_local_type = re.compile(r"([UV][A-Za-z_$][\w$]*)@[0-9]+@(?=[AB]$)")

    def key(name: str) -> str:
        return msvc_names.LOCAL_STATIC_SCOPE.sub(msvc_names.CANONICAL_SCOPE,
                                                 local_type.sub("@@", name))
    expected = key(clang_anon.sub("?anonymous@", mangled))
    matches, masked, inline_masked, member_local = [], [], [], []
    local_typed = bool(local_type.search(clang_anon.sub("?anonymous@", mangled)))
    vc6_anon = re.compile(r"\?%([^@]+)@")
    # VC6 back-references its `?%` scope where it recurs in the datum's
    # type (`VTClass@1@`); Clang spells the hashed namespace out again.
    backref = re.compile(r"@\d@")
    anon_backref = re.compile(r"@\?anonymous@@(?=A$|B$)")
    # A class of the anonymous namespace recurring in the type (a pointer to
    # its member): VC6 back-references the class and its `?%` scope (`12@`),
    # Clang back-references the class and spells the namespace (`1?A0x..@@`).
    scope_backref = re.compile(r"(?<=\d)\d@")
    anon_scope = re.compile(r"(?<=\d)\?anonymous@@")

    # A static of an inline function is a COMDAT VC6 names without the
    # local static's `_` (`?s@?1??f@...`), and its type back-references the
    # function's anonymous scope (`@4V32@B`) where Clang spells it out
    # (`@4V2?A0x..@@B`): mask the scope spellings and back-reference digits.
    # A back-reference is a digit opening a name fragment (after `@`, a
    # class/enum code or another back-reference); a digit inside an
    # identifier (`akGenerator1Patterns`) stays part of the name.
    def inline_static(name: str) -> str:
        name = (name[1:] if name.startswith("_?") else name).replace("?anonymous@", "#")
        masked = []
        for i, character in enumerate(name):
            opens = (i > 0 and (name[i - 1] in "@VU?#" or name[i - 2:i] == "W4"
                                or masked[-1] == "#" and name[i - 1].isdigit()))
            masked.append("#" if character.isdigit() and opens else character)
        return "".join(masked)
    for candidate in candidates:
        if not all(own_anonymous_scope(m.group(1), unit)
                   for m in vc6_anon.finditer(candidate)):
            continue
        spelled = key(vc6_anon.sub("?anonymous@", candidate))
        if spelled == expected:
            matches.append(candidate)
        elif backref.sub("@#@", spelled) == anon_backref.sub("@#@", backref.sub("@#@", expected)):
            masked.append(candidate)
        elif scope_backref.sub("#@", spelled) == anon_scope.sub("#@", expected):
            masked.append(candidate)
        elif inline_static(spelled) == inline_static(expected):
            inline_masked.append(candidate)
        elif local_typed and member_local_type.sub(r"\1@@", spelled) == expected:
            member_local.append(candidate)
    if matches:
        return matches[0] if len(matches) == 1 else None
    if masked:
        return masked[0] if len(masked) == 1 else None
    if inline_masked:
        return inline_masked[0] if len(inline_masked) == 1 else None
    return member_local[0] if len(member_local) == 1 else None


def ir_bind(unit: str, rows: list[dict], ir_names: dict,
            problems: list[str], banked_unemitted: dict | None = None) -> set:
    """Bind VA() claims to the mangled names clang paired them with, in
    place; returns the mangled names taken (which the lexical join must
    then leave alone).

    cl's own obj CONFIRMS the proposed name, with only the validated
    anonymous-namespace spelling conversion below. An already banked inline
    may keep its active source identity without an emitted body. Otherwise,
    confirmation is what makes the mirror and the
    two compilers' manglers self-checking - and it is one-directional, so
    a stale obj can only fail to confirm, never answer with a name the
    source has stopped producing."""
    content = {name: size
               for group in _base_authority_names(unit).values()
               for name, size in group}
    taken = set()
    for row in rows:
        if row["channel"] != "src-VA":
            continue
        mangled = ir_names.get(row["rva"])
        if mangled is None:
            continue          # not compiled here (a `#if 0` carcass stub)
        confirmed = vc6_function_name(mangled, content, unit)
        if content and confirmed is None:
            if (banked_unemitted or {}).get(row['rva']) == mangled:
                row['joined'] = mangled
                row['channel'] = 'src-VA+ir'
                taken.add(mangled)
                problems.append(
                    f"{unit}: VA(0x{row['rva'] + common.IMAGE_BASE:08x}) - "
                    f"no retained {mangled!r}; keeping its active canonical "
                    "source identity and banked carrier to report the missing body")
                continue
            # The obj contradicts the compiler's own pairing, so it is the
            # LAST thing that may name this claim: handing the row to the
            # lexical key join would let that same disputed object answer
            # by a weaker match. The claim keeps its raw declarator label
            # and the disagreement is stated.
            row["ir_unconfirmed"] = True
            problems.append(
                f"{unit}: VA(0x{row['rva'] + common.IMAGE_BASE:08x}) - clang "
                f"names it {mangled!r}, which {unit}.obj does not define; "
                f"the object may be stale, or the two manglers disagree. "
                f"Claim left UNJOINED on its raw declarator label.")
            continue
        mangled = confirmed or mangled
        row["joined"] = mangled
        row["channel"] = "src-VA+ir"
        taken.add(mangled)
        _report_size_mismatch(unit, row, mangled, content, problems)
    return taken


#: A claim whose retail extent dwarfs the compiled body of the symbol the
#: annotation actually landed on. Measured spread over the 1396 bound
#: claims: 1240 are size-EQUAL (the byte-exact ones) and the widest
#: legitimate gap is 2.2x (`game::Save`, a reconstruction still short of
#: retail). 4x is therefore comfortably outside the real distribution and
#: far below a mis-binding: the mapcell incident of 2026-08-20 put a
#: 0x1e3-byte claim on a small local helper, ~10x.
SIZE_MISMATCH_RATIO = 4


def _report_size_mismatch(unit, row, mangled, content, problems) -> None:
    """The cross-check the IR channel makes possible at all.

    Knowing WHICH symbol the annotation landed on lets us ask cl how big
    that symbol's body is. It catches the one mis-binding IR cannot
    prevent: a definition written BETWEEN the VA() line and the declarator
    it was meant to annotate. A leading `__attribute__` binds to the next
    declaration, so clang attaches the annotation to the intervening
    definition exactly as the lexical follower scan does - the source
    genuinely says the helper is annotated, and no reader can know
    otherwise. The retail extent can: a claim sized for a real function
    does not fit a helper."""
    compiled = content.get(mangled)
    if not compiled or not isinstance(row["size"], int):
        return
    if row["size"] < compiled * SIZE_MISMATCH_RATIO:
        return
    problems.append(
        f"{unit}: VA(0x{row['rva'] + common.IMAGE_BASE:08x}) claims "
        f"0x{row['size']:x} retail bytes but the symbol it annotates, "
        f"{mangled!r}, compiles to only 0x{compiled:x} - "
        f"{row['size'] / compiled:.0f}x. Check for a definition written "
        f"between the VA() line and its intended declarator (the "
        f"annotation binds to whatever declaration FOLLOWS it).")


#: Widest overload group the size oracle brute-forces. Real groups hold
#: two or three members; the guard exists so a pathological key can never
#: cost a factorial.
MAX_SIZE_PAIRING_GROUP = 6


def _size_pairing(by_rva: list[dict], mangled_group: list) -> list | None:
    """The one assignment of claims to base symbols in which EVERY claim's
    retail extent equals its symbol's compiled content size, or None when
    there is no such assignment or more than one.

    The positional zip below rests on "COFF section order == claim rva
    order", which holds for definitions the SOURCE writes: cl emits one
    COMDAT per definition in source order, and the linker keeps that order
    inside a TU. It does NOT hold once a COMPILER-GENERATED member joins
    the group - cl emits an implicit copy ctor/assign/dtor where it is
    first needed, not where the class is written - and the zip then swaps
    the whole group silently, because both spellings are real names of
    real symbols and nothing downstream can tell they were exchanged.
    That is exactly what happened to `TGzInflateBuf::TDataError`: retail's
    175-byte default ctor at 0x4d65e0 (no `[ebp+8]`, calls
    `exception(const char* const&)`) took the copy ctor's mangled name and
    its 343-byte copy ctor at 0x4d6690 took the default's, and 518 banked
    bytes read 31.78 and 0.00 with the ratchet clean.

    Sizes are the stronger evidence whenever they decide: a byte-exact
    claim and its base symbol are the SAME length, so a group whose sizes
    admit exactly one perfect matching has named its own pairing. Anything
    less - a claim no symbol's length fits, two symbols of one length -
    is ambiguous and falls back to the definition-order assumption.

    Pure in (by_rva, mangled_group) so the negative control can drive it.
    """
    if not 0 < len(by_rva) <= MAX_SIZE_PAIRING_GROUP:
        return None
    names = [name for name, _content in mangled_group]
    sizes = [content for _name, content in mangled_group]
    found = None
    for order in itertools.permutations(range(len(names))):
        if any(by_rva[i]["size"] != sizes[j] for i, j in enumerate(order)):
            continue
        if found is not None:
            return None                 # ambiguous: the zip keeps the group
        found = [names[j] for j in order]
    return found


def _element_pairing(candidates: list[dict], mangled_group: list) -> dict:
    """{claim rva -> mangled} for the group members a claim's OWNER names
    outright - the strongest oracle in the join, because it appeals to
    neither definition order nor length.

    `std::vector`'s constructors all share the `vector_vector` key: the
    generic `??0` arm keeps only a class template's stable name, and a
    lexical `std::vector<T>::vector` declarator reduces to exactly the same
    spelling. So one group holds every element's ctors at once, and the
    two weaker oracles both fail on it. The positional zip is wrong because
    a COPY ctor is compiler-generated - cl emits it where it is first
    NEEDED, not where the class is written - and `_size_pairing` cannot
    separate two elements whose bodies are the same length.
    singleselectionwindow is both cases: its five element copy ctors sit in
    COFF order hero, int, vector<hero>, vector<type_artifact>,
    CampaignScenarioInfo against an rva order that leads with int, and the
    two nested-vector ones are 108 bytes on BOTH sides.

    A `VECTOR_COPY_CTOR` claim carries the element in its own owner, and
    the mangled name spells it out, so the pairing is forced whenever the
    element names exactly one free symbol. Claims of every other kind, and
    elements naming two symbols, are left to the oracles below.

    Pure in (candidates, mangled_group) so the negative control can drive
    it."""
    by_element = {}
    for name, _content in mangled_group:
        if not name.startswith("??0") or not COPY_CTOR_TAIL_RE.search(name):
            continue
        element = _vector_owner(name)
        if element:
            by_element.setdefault(element, []).append(name)
    out = {}
    for row in candidates:
        if "$vector_copy_ctor$" not in row["name"]:
            continue
        names = by_element.get(row["name"].rsplit("$", 1)[1].lower(), ())
        if len(names) == 1:
            out[row["rva"]] = names[0]
    return out


def _scope_pairing(candidates, mangled_group):
    """{claim rva: mangled} for the scalar deleting destructors whose claim
    names the nested class's whole scope (`Outer__Inner`): the one
    `??_GInner@Outer@@` of the group."""
    out = {}
    for row in candidates:
        scope = row.get("scope")
        if not scope:
            continue
        prefix = "??_G" + "@".join(reversed(scope)) + "@@"
        fits = [name for name, _content in mangled_group if name.startswith(prefix)]
        if len(fits) == 1:
            out[row["rva"]] = fits[0]
    return out


def _template_dtor_owner(owner: str):
    """`(element, template)` for a two-part `<Element>_<template>` compgen
    owner naming one instantiation of a SINGLE_ARG_TEMPLATE_DTORS class,
    else None. Both halves come back lowercased, the spelling every join
    key in this module uses."""
    lowered = owner.lower()
    for template in SINGLE_ARG_TEMPLATE_DTORS:
        tail = f"_{template}"
        if lowered.endswith(tail) and len(lowered) > len(tail):
            return lowered[:-len(tail)], template
    return None


def _mangled_template_element(mangled: str, template: str,
                              prefix: str = "??1"):
    """The lowercased type argument of a `??1?$<template>@<Arg>@std@@`
    destructor, or None when the name is not that template's dtor. Class,
    struct, enum and pointer-to-class arguments all carry a plain
    identifier; a BUILTIN argument is a single letter with no `@`
    terminator, decoded through DEQUE_PRIMITIVE_ELEMENT exactly as deque's
    and vector's primitive elements are."""
    spelling = SINGLE_ARG_TEMPLATE_DTORS.get(template, template)
    head = re.escape(f"{prefix}?${spelling}@")
    primitive = re.match(f"^{head}([CDEFGHIJK])@std@@", mangled)
    if primitive:
        return DEQUE_PRIMITIVE_ELEMENT[primitive.group(1)]
    named = re.match(
        f"^{head}(?:P[AB])?(?:V|U|W4)([A-Za-z_]\\w*)@", mangled)
    return named.group(1).lower() if named else None


def _template_element_pairing(candidates: list[dict],
                              mangled_group: list) -> dict:
    """{claim rva -> mangled} for the members of a shared single-argument
    TEMPLATE DESTRUCTOR group that a claim's owner names outright - the
    `_element_pairing` idea applied to the other group `_demangle_key`
    shares by construction.

    Every `??1?$auto_ptr@T@std@@` keys to `auto_ptr_auto_ptr@dtor`, so one
    group holds every instantiation a TU emits, and both weaker oracles
    fail on it exactly as they do on the vector-constructor group:
    forcefeedback's `~auto_ptr<CImmEnclosure>` and `~auto_ptr<CImmMouse>`
    are the SAME 19 bytes (`cmpb $0,(%ecx)` / load / virtual `delete`), so
    `_size_pairing` finds two perfect matchings and declines, and the
    positional zip has nothing to appeal to because retail ICF-folded the
    twins onto one row - there are four base COMDATs against three retail
    bodies, which is a count mismatch, not an order question.

    The claim carries the element in its own two-part owner, so the
    pairing is forced whenever that element names exactly one free symbol
    in the group. Anything less declines and the group stays labeled.

    Pure in (candidates, mangled_group) so the negative control can drive
    it."""
    out = {}
    for row in candidates:
        prefix = next((mangled_prefix
                       for marker, mangled_prefix in
                       TEMPLATE_DTOR_MARKERS.items()
                       if marker in row["name"]), None)
        if prefix is None:
            continue
        split = _template_dtor_owner(row["name"].rsplit("$", 1)[1])
        if split is None:
            continue
        element, template = split
        names = [name for name, _content in mangled_group
                 if _mangled_template_element(name, template, prefix)
                 == element]
        if len(names) == 1:
            out[row["rva"]] = names[0]
    return out


def _icf_group_pairing(candidates: list[dict], mangled_group: list,
                       digests: dict) -> dict:
    """{claim rva -> mangled} for a group whose remaining base symbols are
    BYTE-IDENTICAL to one another - the twins /OPT:ICF folded onto ONE
    retail row - against exactly one remaining claim.

    This is the shape no other oracle can reach, and it is not rare: a
    class template whose body does not depend on its argument emits one
    COMDAT per instantiation, all with the same content, and the retail
    link keeps one. remote.obj emits `??_G?$CAutoArray@VCDPlaySession@@`
    and `??_G?$CAutoArray@VCDPlayPlayer@@` at the same 112 bytes with the
    same instructions; retail carries a single 108-byte row for both.
    - the positional zip cannot run: two names against one claim is a
      count mismatch, not an order question;
    - `_size_pairing` never sees it for the same reason, and could not
      split it anyway - identical bodies are identical lengths;
    - the count-mismatch fallback needs an EXACT content match unique in
      both directions, and both names fit or neither does.
    So the claim banked 0.0000 with the ratchet clean, and a note in
    remote.cpp recorded the row as unclaimable.

    When the twins are genuinely identical the question the other oracles
    are trying to answer does not exist: the row IS both functions, and
    every candidate name labels the same bytes. One claim therefore binds
    it, deterministically to the first name in the group's COFF order,
    with the rest recorded as aliases in `row["icf_aliases"]` so the label
    join can still say what else the row is called.

    Deliberately narrow. It requires ONE unbound claim and TWO OR MORE
    names, every one of them sharing a single digest: a group holding two
    DIFFERENT bodies is a real ambiguity and still declines, which is what
    keeps this from becoming a blind first-name fallback.

    Pure in (candidates, mangled_group, digests) so the negative control
    can drive it."""
    if len(candidates) != 1 or len(mangled_group) < 2:
        return {}
    names = [name for name, _content in mangled_group]
    seen = {digests.get(name) for name in names}
    if len(seen) != 1 or not next(iter(seen)):
        return {}
    row = candidates[0]
    row["icf_aliases"] = names[1:]
    return {row["rva"]: names[0]}


def _ctor_kind_compatible(row: dict, name: str) -> bool:
    """Constructor kind is evidence, not a hint overridden by size/order."""
    if "$implicit_copy_ctor$" in row["name"]:
        return name.startswith("??0") and bool(COPY_CTOR_TAIL_RE.search(name))
    if "$class_noncopy_ctor$" in row["name"]:
        return name.startswith("??0") and not COPY_CTOR_TAIL_RE.search(name)
    return True


def _ctor_kind_pairing(candidates: list[dict], mangled_group: list,
                       used: set | None = None) -> dict:
    """{claim rva -> mangled} for the constructor halves a group's CLAIM
    KIND names uniquely - decided without any appeal to length.

    A count mismatch between a claim group and its base object's mangled
    names normally means the base emits overloads retail dropped, and
    `join_unit` settles those by EXACT content size. That oracle cannot
    reach the commonest shape in this tree: a class whose default ctor and
    whose compiler-generated copy ctor share one `Class_Class` key, where
    the linker took retail's default ctor from ANOTHER compiland, so this
    unit's retail band contains only the copy. The sizes decide nothing
    there because a claim's retail extent and our COMDAT's length are not
    equal for an unmatched reconstruction - singleselectionwindow's
    `NewSMapHeader` copy ctor is 426 B in retail against 462 B here.

    The kinds decide it instead. `IMPLICIT_COPY_CTOR` and `CLASS_CTOR` say
    which half a CLAIM is; `ABV0<n>` at the end of the mangled name - a
    back-reference to the class's own name - says which half a SYMBOL is.
    Where each half holds exactly one of each, the pairing is forced.
    Anything less declines and the group stays labeled.

    `used` names are already spoken for by the size pass and never offered
    twice. Pure in (candidates, mangled_group, used) so the negative
    control can drive it."""
    used = used or set()
    free = [name for name, _content in mangled_group
            if name not in used and name.startswith("??0")]
    halves = ((("$implicit_copy_ctor$",),
               [n for n in free if COPY_CTOR_TAIL_RE.search(n)]),
              (("$class_ctor$", "$class_noncopy_ctor$"),
               [n for n in free if not COPY_CTOR_TAIL_RE.search(n)]))
    out = {}
    for markers, names in halves:
        rows = [r for r in candidates
                if any(marker in r["name"] for marker in markers)
                and r["channel"] != "src-VA+base"]
        if len(rows) == 1 and len(names) == 1:
            out[rows[0]["rva"]] = names[0]
    return out


VECTOR_INSERT_SIGNATURE_KINDS = ("vector_insert_single", "vector_insert_count")


def _vector_helper_signature(declaration: str, *, source=False) -> tuple | None:
    """A bounded ordinary ``bool helper(Stream*, vector<Element>&)`` ABI.

    Source parameters may carry names and omit the default allocator.
    Authority declarations come from llvm-undname and must be fastcall.
    Element and stream types are simple (possibly qualified) names. This
    is not a general C++ parser; pointer/const vectors, other return types,
    custom allocators and unrecognised signatures deliberately do not join.
    """
    declaration = re.sub(r"\b(?:class|struct)\s+", "", declaration)
    atom = r"[A-Za-z_]\w*(?:::[A-Za-z_]\w*)*"
    parameter_name = r"\s*(?:[A-Za-z_]\w*)?\s*" if source else r"\s*"
    convention = "" if source else r"__fastcall\s+"
    allocator = (r"(?:\s*,\s*std::allocator\s*<\s*(?P=element)\s*>\s*)?"
                 if source else r"\s*,\s*std::allocator\s*<\s*(?P=element)\s*>\s*")
    pattern = (r"\s*bool\s+" + convention + r"(?P<function>[A-Za-z_]\w*)\s*\(\s*"
               + r"(?P<stream>" + atom + r")\s*\*" + parameter_name
               + r",\s*std::vector\s*<\s*(?P<element>" + atom + r")"
               + allocator + r"\s*>\s*&" + parameter_name + r"\)\s*")
    match = re.fullmatch(pattern, declaration)
    if match is None:
        return None
    return (match["function"], match["stream"], match["element"])


def _bind_vector_helper_signatures(candidates: list[dict],
                                   mangled_group: list) -> tuple[list, list]:
    """Bind source-owned vector helper types before any size/order fallback.

    Missing/ambiguous requested instances stay unjoined. An unclaimed ICF
    twin may remain in the authority group, but cannot take the declared
    instance's identity merely because its bytes or size happen to agree.
    """
    from homm3.core import undname

    requested = {}
    for row in candidates:
        if "vector_helper_signature" in row:
            requested.setdefault(row["vector_helper_signature"], []).append(row)
    if not requested:
        return candidates, mangled_group
    signatures = {
        name: _vector_helper_signature(declaration)
        for name, declaration in undname.demangle(n for n, _ in mangled_group).items()}
    for signature, rows in requested.items():
        names = [n for n, _ in mangled_group if signatures.get(n) == signature]
        if len(rows) == 1 and len(names) == 1:
            rows[0]["joined"] = names[0]
            rows[0]["channel"] = "src-VA+base"
    return ([r for r in candidates if "vector_helper_signature" not in r],
            [(n, c) for n, c in mangled_group if signatures.get(n) not in requested])


def _vector_insert_signature(declaration: str) -> str | None:
    """Identify VC6 vector's single-element or count overload after demangling.

    The iterator-range overload is also void and takes three arguments, so
    arity alone is insufficient. Nested template commas are not parameters.
    Unrecognised signatures must not fall back to a positional name join.
    """
    prefix, separator, arguments = declaration.rpartition("::insert(")
    result, convention, owner = prefix.partition(" __thiscall ")
    if not (separator and convention and owner.startswith("std::vector<")
            and arguments.endswith(")")):
        return None
    arguments = arguments[:-1]
    params, depth, start = [], 0, 0
    for i, char in enumerate(arguments):
        if char in "<([":
            depth += 1
        elif char in ">)]":
            depth -= 1
        elif char == "," and depth == 0:
            params.append(arguments[start:i].strip())
            start = i + 1
    params.append(arguments[start:].strip())
    if depth or not params[0].endswith("*") or not params[-1].endswith("&"):
        return None
    if len(params) == 2 and result.endswith("*"):
        return "vector_insert_single"
    if (len(params) == 3 and params[1] == "unsigned int"
            and result == "public: void"):
        return "vector_insert_count"
    return None


def _bind_vector_insert_signatures(candidates: list[dict],
                                   mangled_group: list) -> tuple[list, list]:
    """Bind explicit overload claims; return only the untyped remainder.

    A missing or ambiguous requested overload stays unjoined, even when one
    other symbol has the claim's size. Reserve its signature before offering
    the remaining names to legacy VECTOR_INSERT's weaker pairing oracles.
    """
    from homm3.core import undname

    requested = {
        kind: [r for r in candidates if f"${kind}$" in r["name"]]
        for kind in VECTOR_INSERT_SIGNATURE_KINDS}
    requested = {kind: rows for kind, rows in requested.items() if rows}
    if not requested:
        return candidates, mangled_group
    signatures = {
        name: _vector_insert_signature(declaration)
        for name, declaration in undname.demangle(
            n for n, _ in mangled_group if n.startswith("?insert@?$vector@")
        ).items()}
    # One claim against several names of its overload stays in the group
    # with exactly those names: only the last oracle, `_icf_group_pairing`,
    # can bind it, and only when the names are byte-identical twins that
    # /OPT:ICF folded onto the one retail row (CampaignDoc's two TChoice
    # vectors). Different bodies still decline there.
    twins, twin_rows = set(), []
    for kind, rows in requested.items():
        names = [n for n, _ in mangled_group if signatures.get(n) == kind]
        if len(rows) == 1 and len(names) == 1:
            rows[0]["joined"] = names[0]
            rows[0]["channel"] = "src-VA+base"
        elif len(rows) == 1 and len(names) > 1:
            twins.update(names)
            twin_rows.extend(rows)
    return (
        [r for r in candidates
         if not any(f"${kind}$" in r["name"] for kind in requested)] + twin_rows,
        [(n, c) for n, c in mangled_group
         if signatures.get(n) not in requested or n in twins])


def join_unit(unit: str, rows: list[dict], taken: set | None = None) -> None:
    """The base-obj name-authority join, in place: a compiled unit's public
    symbols carry the TRUE MSVC spellings; uniquely-joined claims adopt
    them (channel src-VA+base). Keys are built from RAW names - equivalent
    to the monolith's post-dedup key stripping, since a `_<rva>` suffix
    always stripped back to the raw spelling before keying.

    Runs only over what the IR channel did not bind. `taken` names are
    removed from the authority groups: a symbol clang already paired with
    its own claim must not also be offered to a second, weaker key match."""
    taken = taken or set()
    unit_rows = [r for r in rows
                 if not r.get("ir_unconfirmed")
                 and (r["channel"] == "src-VA"
                      or (r["channel"] == "src-VA_COMPGEN"
                          and any(marker in r["name"]
                                  for marker in JOINED_COMPGEN_MARKERS)))]
    if not unit_rows:
        return
    groups, digests = _base_authority_scan(unit)
    authority = {key: [(n, c) for n, c in group if n not in taken]
                 for key, group in groups.items()}
    authority = {key: group for key, group in authority.items() if group}
    if not authority:
        return
    dtor_rvas = {r["rva"] for r in rows if r.get("dtor")}
    claim_keys = {}
    for row in unit_rows:
        if "$scalar_deleting_dtor$" in row["name"]:
            # ??_G claims join the base publics like source functions do
            owner = row["name"].rsplit("$", 1)[1].lower()
            # ...and a `<Element>_<template>` owner keys the shared
            # template group, exactly as the `??1` branch below does:
            # `_demangle_key`'s ??_G arm keeps only the stable template
            # name, so every instantiation a TU emits lands in one group.
            # A class whose own name ends in a template's spelling is not
            # that template's element when the base emits its own ??_G.
            split = _template_dtor_owner(owner)
            if split is not None and f"{owner}_{owner}@gdtor" not in authority:
                template = split[1]
                claim_keys.setdefault(f"{template}_{template}@gdtor",
                                      []).append(row)
                continue
            # A nested class spells its owner `Outer__Inner`: it keys with
            # the other `Inner`s of the unit and binds by its whole scope
            # (_scope_pairing), as the three placement operations'
            # `TAbstractMap`s in rmg.cpp do.
            scope = row["name"].rsplit("$", 1)[1].split("__")
            if len(scope) > 1:
                row["scope"] = scope
                owner = scope[-1].lower()
            claim_keys.setdefault(f"{owner}_{owner}@gdtor",
                                  []).append(row)
            continue
        if "$runtime_class_getter$" in row["name"]:
            # MFC's IMPLEMENT_DYNAMIC/IMPLEMENT_DYNCREATE define the class's
            # GetRuntimeClass inside the macro, after the runtime class
            # (DYNAMIC) or CreateObject (DYNCREATE) a VA or DATA above the
            # macro already claims; it keys like a written member
            owner = row["name"].rsplit("$", 1)[1].lower()
            claim_keys.setdefault(f"{owner}_getruntimeclass", []).append(row)
            continue
        if "$vector_deleting_dtor$" in row["name"]:
            owner = row["name"].rsplit("$", 1)[1].lower()
            claim_keys.setdefault(f"{owner}_{owner}@vdtor",
                                  []).append(row)
            continue
        if "$default_ctor_closure$" in row["name"]:
            owner = row["name"].rsplit("$", 1)[1].lower()
            claim_keys.setdefault(f"{owner}@fctor", []).append(row)
            continue
        if "$vector_dtor$" in row["name"]:
            owner = row["name"].rsplit("$", 1)[1].lower()
            claim_keys.setdefault(f"{owner}@vector_dtor", []).append(row)
            continue
        if "$vector_size$" in row["name"]:
            owner = row["name"].rsplit("$", 1)[1].lower()
            claim_keys.setdefault(f"{owner}@vector_size", []).append(row)
            continue
        if "$vector_capacity$" in row["name"]:
            owner = row["name"].rsplit("$", 1)[1].lower()
            claim_keys.setdefault(f"{owner}@vector_capacity", []).append(row)
            continue
        if "$vector_copy_ctor$" in row["name"]:
            # std::vector's copy ctor shares the `vector_vector` key with
            # every other vector ctor - both the mangled spelling and a
            # lexical `std::vector<T>::vector` declarator reduce to it - so
            # the claim keys there too and `_element_pairing` reads the
            # element out of the claim's own OWNER.
            claim_keys.setdefault("vector_vector", []).append(row)
            continue
        if "$vector_constructor_iterator$" in row["name"]:
            claim_keys.setdefault("vector_constructor_iterator", []).append(row)
            continue
        simple = next(
            (kind for kind in ("vector_clear", "vector_push_back",
                               "vector_begin", "vector_end",
                               "exception_doraise",
                               "functor_call", "deque_iterator_add_assign",
                               "deque_const_iterator_add")
             if f"${kind}$" in row["name"]), None)
        if simple is not None:
            owner = row["name"].rsplit("$", 1)[1].lower()
            claim_keys.setdefault(f"{owner}@{simple}", []).append(row)
            continue
        if "$vector_reserve$" in row["name"]:
            owner = row["name"].rsplit("$", 1)[1].lower()
            claim_keys.setdefault(f"{owner}@vector_reserve", []).append(row)
            continue
        if "$vector_resize$" in row["name"]:
            owner = row["name"].rsplit("$", 1)[1].lower()
            claim_keys.setdefault(f"{owner}@vector_resize", []).append(row)
            continue
        if any(f"${kind}$" in row["name"] for kind in (
                "vector_insert", *VECTOR_INSERT_SIGNATURE_KINDS)):
            owner = row["name"].rsplit("$", 1)[1].lower()
            claim_keys.setdefault(f"{owner}@vector_insert", []).append(row)
            continue
        if "$vector_erase$" in row["name"]:
            owner = row["name"].rsplit("$", 1)[1].lower()
            claim_keys.setdefault(f"{owner}@vector_erase", []).append(row)
            continue
        if "$vector_destroy$" in row["name"]:
            owner = row["name"].rsplit("$", 1)[1].lower()
            claim_keys.setdefault(f"{owner}@vector_destroy", []).append(row)
            continue
        if "$vector_ucopy$" in row["name"]:
            owner = row["name"].rsplit("$", 1)[1].lower()
            claim_keys.setdefault(f"{owner}@vector_ucopy", []).append(row)
            continue
        if "$vector_ufill$" in row["name"]:
            owner = row["name"].rsplit("$", 1)[1].lower()
            claim_keys.setdefault(f"{owner}@vector_ufill", []).append(row)
            continue
        if "$vector_copy_assign$" in row["name"]:
            owner = row["name"].rsplit("$", 1)[1].lower()
            claim_keys.setdefault(f"{owner}@vector_copy_assign", []).append(row)
            continue
        if "$bitset_tidy$" in row["name"]:
            owner = row["name"].rsplit("$", 1)[1].lower()
            claim_keys.setdefault(f"{owner}@bitset_tidy", []).append(row)
            continue
        bitset_member = next((member for member in (
            "ctor", "subscript", "reference_assign", "and_assign", "or", "flip", "count",
            "any", "set", "test", "xran", "xinv")
            if f"$bitset_{member}$" in row["name"]), None)
        if bitset_member is not None:
            owner = row["name"].rsplit("$", 1)[1].lower()
            claim_keys.setdefault(
                f"{owner}@bitset_{bitset_member}", []).append(row)
            continue
        if "$istream_extract_bitset$" in row["name"]:
            owner = row["name"].rsplit("$", 1)[1].lower()
            claim_keys.setdefault(
                f"{owner}@istream_extract_bitset", []).append(row)
            continue
        if "$tree_min$" in row["name"]:
            owner = row["name"].rsplit("$", 1)[1].lower()
            claim_keys.setdefault(f"{owner}@tree_min", []).append(row)
            continue
        if "$tree_begin$" in row["name"]:
            owner = row["name"].rsplit("$", 1)[1].lower()
            claim_keys.setdefault(f"{owner}@tree_begin", []).append(row)
            continue
        if "$tree_insert$" in row["name"]:
            owner = row["name"].rsplit("$", 1)[1].lower()
            claim_keys.setdefault(f"{owner}@tree_insert", []).append(row)
            continue
        if "$tree_buynode$" in row["name"]:
            owner = row["name"].rsplit("$", 1)[1].lower()
            claim_keys.setdefault(f"{owner}@tree_buynode", []).append(row)
            continue
        if "$tree_node_insert$" in row["name"]:
            owner = row["name"].rsplit("$", 1)[1].lower()
            claim_keys.setdefault(f"{owner}@tree_node_insert", []).append(row)
            continue
        if "$tree_const_iterator_dec$" in row["name"]:
            owner = row["name"].rsplit("$", 1)[1].lower()
            claim_keys.setdefault(
                f"{owner}@tree_const_iterator_dec", []).append(row)
            continue
        if "$tree_const_iterator_inc$" in row["name"]:
            owner = row["name"].rsplit("$", 1)[1].lower()
            claim_keys.setdefault(
                f"{owner}@tree_const_iterator_inc", []).append(row)
            continue
        tree_extra = next((member for member in (
            "copy_node", "copy", "erase")
            if f"$tree_{member}$" in row["name"]), None)
        if tree_extra is not None:
            owner = row["name"].rsplit("$", 1)[1].lower()
            claim_keys.setdefault(f"{owner}@tree_{tree_extra}",
                                  []).append(row)
            continue
        deque_member = next((member for member in ("freefront", "freeback", "dtor",
                                                   "buyback", "push_back",
                                                   "growmap", "iterator_inc",
                                                   "iterator_dec")
                             if f"$deque_{member}$" in row["name"]), None)
        if deque_member is not None:
            owner = row["name"].rsplit("$", 1)[1].lower()
            claim_keys.setdefault(f"{owner}@deque_{deque_member}",
                                  []).append(row)
            continue
        stringbuf_member = next((member for member in ("overflow", "init")
                                 if f"$stringbuf_{member}$" in row["name"]),
                                None)
        if stringbuf_member is not None:
            owner = row["name"].rsplit("$", 1)[1].lower()
            claim_keys.setdefault(f"{owner}@stringbuf_{stringbuf_member}",
                                  []).append(row)
            continue
        if "$basic_string_assign_ptr_size$" in row["name"]:
            owner = row["name"].rsplit("$", 1)[1].lower()
            claim_keys.setdefault(
                f"{owner}@basic_string_assign_ptr_size", []).append(row)
            continue
        if "$ostream_put$" in row["name"]:
            owner = row["name"].rsplit("$", 1)[1].lower()
            claim_keys.setdefault(f"{owner}@ostream_put", []).append(row)
            continue
        if "$ostream_insert_cstr$" in row["name"]:
            owner = row["name"].rsplit("$", 1)[1].lower()
            claim_keys.setdefault(
                f"{owner}@ostream_insert_cstr", []).append(row)
            continue
        if "$insertion_sort_1$" in row["name"]:
            owner = row["name"].rsplit("$", 1)[1].lower()
            claim_keys.setdefault(
                f"{owner}@insertion_sort_1", []).append(row)
            continue
        algorithm = next(
            (kind for kind in ("std_sort_0", "std_sort", "std_median",
                               "std_unguarded_partition",
                               "std_unguarded_insert",
                               "std_copy_backward", "std_fill",
                               "std_distance", "std_distance_tagged")
             if f"${kind}$" in row["name"]), None)
        if algorithm is not None:
            owner = row["name"].rsplit("$", 1)[1].lower()
            claim_keys.setdefault(f"{owner}@{algorithm}", []).append(row)
            continue
        list_member = next(
            (kind for kind in ("list_dtor", "queue_list_dtor", "list_insert_single",
                               "list_erase_iterator", "list_erase_range",
                               "list_buynode")
             if f"${kind}$" in row["name"]), None)
        if list_member is not None:
            owner = row["name"].rsplit("$", 1)[1].lower()
            claim_keys.setdefault(f"{owner}@{list_member}", []).append(row)
            continue
        tree_or_deque = next(
            (kind for kind in ("tree_erase_iterator", "tree_erase_range",
                               "tree_erase_key",
                               "tree_lbound", "tree_ubound", "tree_find",
                               "tree_const_end",
                               "tree_init", "tree_ctor", "tree_copy_assign",
                               "tree_const_iterator_ctor",
                               "tree_iterator_equal", "tree_lower_bound",
                               "tree_upper_bound", "tree_equal_range",
                               "deque_const_iterator_ctor_node",
                               "deque_const_iterator_ctor",
                               "deque_erase")
             if f"${kind}$" in row["name"]), None)
        if tree_or_deque is not None:
            owner = row["name"].rsplit("$", 1)[1].lower()
            claim_keys.setdefault(f"{owner}@{tree_or_deque}", []).append(row)
            continue
        map_member = next((kind for kind in ("map_insert", "map_find")
                           if f"${kind}$" in row["name"]), None)
        if map_member is not None:
            owner = row["name"].rsplit("$", 1)[1].lower()
            claim_keys.setdefault(f"{owner}@{map_member}", []).append(row)
            continue
        char_member = next(
            (member for member in CHAR_STREAM_MEMBER_KINDS
             if f"${member}$" in row["name"]), None)
        if char_member is not None:
            owner = row["name"].rsplit("$", 1)[1].lower()
            claim_keys.setdefault(f"{owner}@{char_member}", []).append(row)
            continue
        if "$streambuf_xsputn$" in row["name"]:
            owner = row["name"].rsplit("$", 1)[1].lower()
            claim_keys.setdefault(
                f"{owner}@streambuf_xsputn", []).append(row)
            continue
        if "$pair_const_int_dtor$" in row["name"] or "$pair_const_enum_dtor$" in row["name"]:
            kind, owner = row["name"].rsplit("$", 2)[-2:]
            claim_keys.setdefault(f"{owner.lower()}@{kind}", []).append(row)
            continue
        if "$pair_ctor$" in row["name"]:
            owner = row["name"].rsplit("$", 1)[1].lower()
            claim_keys.setdefault(f"{owner}@pair_ctor", []).append(row)
            continue
        if "$std_construct$" in row["name"]:
            owner = row["name"].rsplit("$", 1)[1].lower()
            claim_keys.setdefault(f"{owner}@std_construct", []).append(row)
            continue
        if "$std_copy$" in row["name"]:
            owner = row["name"].rsplit("$", 1)[1].lower()
            claim_keys.setdefault(f"{owner}@std_copy", []).append(row)
            continue
        if "$local_static_dtor$" in row["name"]:
            owner = row["name"].rsplit("$", 1)[1].lower()
            claim_keys.setdefault(
                f"{owner}@local_static_dtor", []).append(row)
            continue
        if ("$class_ctor$" in row["name"]
                or "$class_noncopy_ctor$" in row["name"]):
            owner = row["name"].rsplit("$", 1)[1].lower()
            claim_keys.setdefault(f"{owner}_{owner}", []).append(row)
            continue
        if "$implicit_copy_ctor$" in row["name"]:
            owner = row["name"].rsplit("$", 1)[1].lower()
            claim_keys.setdefault(f"{owner}_{owner}", []).append(row)
            continue
        if "$implicit_copy_assign$" in row["name"]:
            owner = row["name"].rsplit("$", 1)[1].lower()
            claim_keys.setdefault(f"{owner}_{owner}_operator", []).append(row)
            continue
        if "$vbase_dtor$" in row["name"]:
            owner = row["name"].rsplit("$", 1)[1].lower()
            claim_keys.setdefault(f"{owner}__vbase_destructor", []).append(row)
            continue
        if "$implicit_dtor$" in row["name"] or "$class_dtor$" in row["name"]:
            owner = row["name"].rsplit("$", 1)[1].lower()
            # A `<Element>_<template>` owner names ONE instantiation of a
            # single-argument class template whose `??1` mangling keys to
            # the shared `<template>_<template>@dtor` group; it keys there
            # too, and `_template_element_pairing` reads the element back
            # out of the owner. A class whose own name ends in a template's
            # spelling (seerhuttext's `type_quest_text_set`) is not that
            # template's element: when the base emits the owner's own
            # `??1`, that group takes the claim.
            split = _template_dtor_owner(owner)
            if split is not None and f"{owner}_{owner}@dtor" not in authority:
                template = split[1]
                claim_keys.setdefault(f"{template}_{template}@dtor",
                                      []).append(row)
                continue
            claim_keys.setdefault(f"{owner}_{owner}@dtor", []).append(row)
            continue
        key = row["name"].lower()
        if row["rva"] in dtor_rvas:
            key = f"{key}@dtor"
        claim_keys.setdefault(key, []).append(row)
    for key, mangled_group in authority.items():
        candidates = claim_keys.get(key)
        if not candidates:
            continue  # unimplemented group: leave labeled
        candidates, mangled_group = _bind_vector_helper_signatures(
            candidates, mangled_group)
        if not candidates or not mangled_group:
            continue
        if key.endswith("@vector_insert"):
            candidates, mangled_group = _bind_vector_insert_signatures(
                candidates, mangled_group)
            if not candidates or not mangled_group:
                continue
        # The element-named members bind FIRST and leave the group: an
        # owner that names its instantiation cannot be mis-paired, and
        # taking both sides out keeps the weaker oracles below honest
        # about what is left. Empty for every group but the two
        # `_demangle_key` shares by construction - the vector constructors
        # and the single-argument template destructors - where they are the
        # only oracles that work.
        bound = dict(_element_pairing(candidates, mangled_group))
        bound.update(_template_element_pairing(candidates, mangled_group))
        bound.update(_scope_pairing(candidates, mangled_group))
        if bound:
            for row in candidates:
                mangled = bound.get(row["rva"])
                if mangled is not None:
                    row["joined"] = mangled
                    row["channel"] = "src-VA+base"
            candidates = [r for r in candidates if r["rva"] not in bound]
            mangled_group = [(n, c) for n, c in mangled_group
                             if n not in set(bound.values())]
            if not candidates or not mangled_group:
                continue
        if len(candidates) == len(mangled_group):
            # overload groups zip in order: claims by rva (link
            # order), mangled names by COFF section (definition
            # order) - the same order for a VC6 TU, EXCEPT where the
            # group holds a compiler-generated member (see
            # _size_pairing): there the sizes settle it instead.
            by_rva = sorted(candidates, key=lambda r: r["rva"])
            pairing = _size_pairing(by_rva, mangled_group)
            if pairing is None:
                pairing = [name for name, _content in mangled_group]
            for row, mangled in zip(by_rva, pairing):
                if not _ctor_kind_compatible(row, mangled):
                    continue
                row["joined"] = mangled
                row["channel"] = "src-VA+base"
            continue
        # count mismatch: the base emits overloads retail dropped
        # (/Ob2 keeps every definition, OPT:REF discarded the
        # unreferenced ones). Pair by EXACT content size, and only
        # when the assignment is unambiguous both ways.
        for row in candidates:
            fits = [name for name, content in mangled_group
                    if content == row["size"] and _ctor_kind_compatible(row, name)]
            if len(fits) != 1:
                continue
            mangled = fits[0]
            claim_fits = [r for r in candidates
                          if _ctor_kind_compatible(r, mangled)
                          and any(c == r["size"]
                                 for n, c in mangled_group
                                 if n == mangled)]
            if len(claim_fits) != 1:
                continue
            row["joined"] = mangled
            row["channel"] = "src-VA+base"
        # ...and where the LENGTHS decide nothing, the claim kind still
        # can: a default ctor sitting beside its compiler-generated copy
        # ctor is one group whose two halves both sides can name.
        pairing = _ctor_kind_pairing(
            candidates, mangled_group,
            {r.get("joined") for r in candidates
             if r["channel"] == "src-VA+base"})
        for row in candidates:
            mangled = pairing.get(row["rva"])
            if mangled is not None:
                row["joined"] = mangled
                row["channel"] = "src-VA+base"
        # ...and last, the case where the group is not ambiguous at all
        # because its members are the SAME BYTES: /OPT:ICF folded them onto
        # one retail row, so one claim names it however many spellings the
        # base object emits.
        unbound = [r for r in candidates if r["channel"] != "src-VA+base"]
        free = [(n, c) for n, c in mangled_group
                if n not in {r.get("joined") for r in candidates}]
        pairing = _icf_group_pairing(unbound, free, digests)
        for row in unbound:
            mangled = pairing.get(row["rva"])
            if mangled is not None and _ctor_kind_compatible(row, mangled):
                row["joined"] = mangled
                row["channel"] = "src-VA+base"


def _fragment_rows(rows: list[dict]) -> list[list[str]]:
    out = []
    for r in rows:
        size = r["size"]
        out.append([f"0x{r['rva']:x}",
                    f"0x{size:x}" if isinstance(size, int) else "",
                    r.get("joined", r["name"]), r["kind"], r["channel"],
                    r["name"], "1" if r.get("dtor") else "",
                    r.get("ckind", ""), r.get("owner", ""),
                    r.get("type", ""), r.get("defined", ""), r.get("source", ""), r.get("internal", "")])
    return out


def image_owned_sources() -> list:
    """Another image's claim space: the sources of its manifest units that
    neither the game nor another image owns (src/Editor/... for the map
    editor). Their VA()/DATA() spell that image's addresses; shared sources
    keep spelling their owner's."""
    from homm3 import manifest
    from homm3.core import images
    from homm3.core import paths as image_paths
    game = _game_sources()
    return sorted(common.HOMM3_DIR / u["source"]
                  for u in manifest.units(image_paths.manifest())
                  if u["source"] not in game and images.is_source(u["source"])
                  and not images.foreign(common.HOMM3_DIR / u["source"], common.HOMM3_DIR))


def image_shared_sources() -> list:
    """The shared sources (the game's, or another image's it also compiles)
    that carry `VA_AT(image, ...)` or `VA_COMPGEN_AT(image, ...)` claims for
    the selected image: bodies it compiles differently, or keeps where the
    owner's link drops them."""
    from homm3 import manifest
    from homm3.core import images
    from homm3.core import paths as image_paths
    image = image_paths.image_key()
    shared = _game_sources() | _borrowed_sources(image)
    out = []
    for u in manifest.units(image_paths.manifest()):
        path = common.HOMM3_DIR / u["source"]
        if (u["source"] in shared and images.is_source(u["source"])
                and path.is_file()):
            masked = mask_lexical_noise(path.read_text(errors="replace"))
            if any(args and args[0].strip() == image
                   for head, _game_head in IMAGE_CLAIM_HEADS
                   for _s, _e, args, _r in macro_invocations(masked, head)):
                out.append(path)
    return sorted(out)


def src_files() -> list:
    """The extraction universe: regular C/C++ files, one unit per stem.
    A stem collision would silently merge two files' claims into one
    fragment - fatal, has never existed. Directories such as a transient
    ``src/.codex`` workspace must never enter the source universe.
    Another image extracts only the sources it alone compiles."""
    from homm3.core import paths as image_paths
    if image_paths.is_game():
        # Every source below src/ but the other images' own files, and the
        # reconstructed vendor sources (Victor's): a unit's file stands in
        # its project's directory, wherever that is.
        from homm3.core import images
        roots = [SRC_DIR, *(SRC_DIR.parent / tree for tree in images.RECONSTRUCTED)]
        paths = sorted(p for root in roots if root.is_dir() for p in root.rglob("*")
                       if p.is_file() and p.suffix.lower() in SOURCE_SUFFIXES
                       and not any(part.startswith(".")
                                   for part in p.relative_to(root).parts)
                       and not images.foreign(p, common.HOMM3_DIR))
    else:
        paths = image_owned_sources() + image_shared_sources()
    stems = [p.stem for p in paths]
    for stem in stems:
        if stems.count(stem) > 1:
            common.die(f"src/ stem collision: two files share unit {stem!r}")
    return paths


def _extract_one(path, functions: set, ir_names: dict | None,
                 problems: list[str], banked_unemitted: dict | None = None) -> list[dict]:
    """One unit's rows, IR-bound where clang reached the TU and lexically
    joined for the rest."""
    unit = path.stem
    rows = scan_file(path, functions, problems)
    taken = set()
    if ir_names is not None:
        taken = ir_bind(unit, rows, ir_names, problems, banked_unemitted)
    join_unit(unit, rows, taken)
    return rows


def ast_names(path: Path, definitions, ir_names: dict | None,
              problems: list[str]) -> dict:
    """Recover annotations omitted by LLVM for source-local inline bodies."""
    from homm3.match.source_ownership import claim_definitions
    names = dict(ir_names or {})
    relative = path.relative_to(common.HOMM3_DIR).as_posix()
    shared = shared_image_source(path)
    if shared:
        from homm3.core import paths as image_paths
        image = image_paths.image_key()
    for definition in claim_definitions(definitions):
        if definition.file != relative or not definition.mangled:
            continue
        if shared:
            # a shared source's VA spells the game's address; this image
            # reads only its own VA_AT claims
            here = [va for key, va, _size in definition.va_at if key == image]
            va = here[0] if len(here) == 1 else None
        else:
            va = definition.va
        if va is None:
            continue
        rva = va - common.IMAGE_BASE
        if rva in names and names[rva] != definition.mangled:
            problems.append(f'{relative}: AST/IR identity conflict at {hex(va)} '
                            f'({definition.mangled!r} vs {names[rva]!r}) (FATAL)')
        else:
            names[rva] = definition.mangled
    return names


def banked_unemitted_names(path: Path, definitions, banked: set) -> dict:
    """Keep the identity of an active body VC6 may legitimately not emit.

    Explicit inline bodies and ordinary file-static helpers can both disappear
    after all calls expand. External ordinary functions must still emit and
    therefore do not receive this fallback.
    """
    from homm3.match.source_ownership import claim_definitions
    if shared_image_source(path):
        return {}       # a shared source's banked identities are the game's
    relative = path.relative_to(common.HOMM3_DIR).as_posix()
    return {d.va - common.IMAGE_BASE: d.mangled
            for d in claim_definitions(definitions)
            if d.file == relative and (d.inline or d.internal)
            and d.va is not None and d.mangled
            and (path.stem, d.va - common.IMAGE_BASE) in banked}


def unknown_units(names: list[str], known: set[str], units: list[dict]) -> list[str]:
    """The requested names that are no unit at all.

    `known` is the extraction universe (`src_files`). Another image compiles
    shared sources that carry no claim for it (the campaign editor's
    Libraries members, bitmap816, font): they have no fragment to extract,
    but they are units of the image, and `homm3 --image K delink --unit X`
    must still refresh X's targets from the image's placements. A name is
    therefore known when it is a unit of the selected image's manifest, by
    unit name or by source stem."""
    compiled = {u["unit"] for u in units} | {Path(u["source"]).stem for u in units}
    return [name for name in names if name not in known and name not in compiled]


def run(only_units: list[str] | None = None,
        jobs: int | None = None, *, policy) -> tuple[list[str], list[str], list[str]]:
    """Extract fragments; returns (changed units, pruned fragments,
    problems). Fragment writes are content-idempotent so an unchanged TU
    never dirties downstream freshness probes.

    The clang probes are independent per TU and each costs about 0.4 s, so
    they run in a thread pool; everything after them is per-unit local."""
    from concurrent.futures import ThreadPoolExecutor

    paths = src_files()
    known = {p.stem for p in paths}
    if only_units is not None:
        from homm3 import manifest
        from homm3.core import paths as image_paths
        for name in unknown_units(only_units, known, manifest.units(image_paths.manifest())):
            raise SystemExit(f"[labels] unknown unit {name!r} - units "
                             f"are src/ file stems, e.g. 'advmgr'")
    functions = {r["rva"] for r in _census_functions()}
    from homm3.retail_labels import headers
    header_paths = headers.claim_files()
    # A header body may be emitted by several TUs. Resolve its annotation
    # tree-wide, even when the caller requested a single source fragment.
    todo = [p for p in paths
            if only_units is None or p.stem in only_units or header_paths]
    changed, pruned, problems = [], [], []
    if not todo and not header_paths:
        # Another image that compiles no source of its own yet: its claims
        # are its placements, and no fragment survives.
        if only_units is None and FRAGMENTS.is_dir():
            for stale in sorted(FRAGMENTS.glob("*.tsv")):
                stale.unlink()
                pruned.append(stale.stem)
        return changed, pruned, problems

    if clang.clang_bin() is None:
        problems.append("clang is not on PATH and $HOMM3_CLANG is unset - "
                        "every claim falls back to the lexical declarator "
                        "join; run inside `nix develop`")
        ir_maps = [None] * len(todo)
    else:
        from homm3.core.compiler_profile import Profiles
        from homm3.core.project import Project
        from functools import partial
        profiles = Profiles(Project(common.HOMM3_DIR))
        workers = jobs or min(16, (os.cpu_count() or 4))
        with ThreadPoolExecutor(max_workers=workers) as pool:
            ir_maps = list(pool.map(partial(unit_ir_names, profiles=profiles), todo))

    no_ir = []
    rows_by_unit = {}
    from homm3.match.source_ownership import collect
    definitions, errors, _reached = collect()
    problems.extend(f'{error} (FATAL)' for error in errors)
    banked = frozenset(policy.bindings)
    for path, ir_names in zip(todo, ir_maps):
        if ir_names is None:
            no_ir.append(path.stem)
        ir_names = ast_names(path, definitions, ir_names, problems)
        rows_by_unit[path.stem] = _extract_one(
            path, functions, ir_names, problems,
            banked_unemitted_names(path, definitions, banked))
    headers.project(header_paths, functions,
                    {p.stem: names for p, names in zip(todo, ir_maps)},
                    rows_by_unit, problems, policy=policy, ownership=(definitions, errors, _reached))
    from homm3.retail_labels import data as data_labels
    from homm3.core.compiler_profile import Profiles
    from homm3.core.project import Project
    data_profiles = Profiles(Project(common.HOMM3_DIR))
    # Reparse stale declaration caches in processes first; enrich then reads them.
    data_labels.prime([path for path in todo if data_labels.data_rows(rows_by_unit[path.stem])],
                      data_profiles)
    with ThreadPoolExecutor(max_workers=jobs or min(8, os.cpu_count() or 4)) as pool:
        data_errors = list(pool.map(
            lambda path: data_labels.enrich(path, rows_by_unit[path.stem], data_profiles), todo))
    issues_path = common.HOMM3_DIR / _image_path('build/gen/data_extraction_issues.tsv')
    retained_issues = []
    if only_units is not None and issues_path.is_file():
        import csv
        selected_units = {path.stem for path in todo}
        with issues_path.open() as stream:
            retained_issues = [[row['unit'], row['issue']] for row in csv.DictReader(
                (line for line in stream if not line.startswith('#')), delimiter='\t')
                if row['unit'] not in selected_units]
    write_tsv(common.HOMM3_DIR / _image_path('build/gen/data_extraction_issues.tsv'),
              ['# GENERATED: explicit data type coverage gaps, not matched bytes.'],
              ['unit', 'issue'],
              retained_issues + [[path.stem, error] for path, errors in zip(todo, data_errors)
               for error in errors])
    for path in todo:
        rows = sorted(rows_by_unit[path.stem], key=lambda r: (r['rva'], r['kind']))
        banner = [f"# GENERATED claim fragment for unit {path.stem} - the "
                  f"macros in src/{path.name} are the storage; do not edit."]
        if write_tsv(fragment_path(path.stem), banner, HEADER,
                     _fragment_rows(rows)):
            changed.append(path.stem)
    if no_ir:
        problems.append(
            f"{len(no_ir)} TU(s) clang could not read, so their claims keep "
            f"the lexical declarator join: {', '.join(sorted(no_ir))}")
    # A fragment whose unit is no longer one of the image's sources is stale
    # whichever units were asked for: kept, its claims would collide with the
    # unit that now owns its addresses (duplicate-rva claims).
    pruned.extend(prune_stale_fragments(FRAGMENTS, known))
    return changed, pruned, problems


def prune_stale_fragments(directory: Path, known: set[str]) -> list[str]:
    """Delete the fragments of units outside `known`; return their stems."""
    pruned = []
    if directory.is_dir():
        for stale in sorted(directory.glob("*.tsv")):
            if stale.stem not in known:
                stale.unlink()
                pruned.append(stale.stem)
    return pruned


MACRO_SITE_RE = re.compile(
    r"\b(VA_COMPGEN|DATA_COMPGEN_GUARD|DATA_COMPGEN|VA|DATA)"
    r"\s*\(\s*(0x[0-9a-fA-F]+)")


def sweep_sites() -> dict:
    """Tree-wide macro-site census over src/ + include/ (comments blanked,
    va.h's own #defines excluded): {macro: {rva: ['file:line', ...]}}."""
    out: dict = {}
    from homm3.core import paths as image_paths
    from homm3.core import images
    if image_paths.is_game():
        files = [path for base in images.claim_roots(common.HOMM3_DIR)
                 for path in sorted(base.rglob("*"))
                 if not images.foreign(path, common.HOMM3_DIR)]
    else:
        # another image's claim space: its own sources and their headers
        files = list(image_owned_sources())
        files += images.own_files(common.HOMM3_DIR, "include")
    shared = set() if image_paths.is_game() else set(image_shared_sources())
    files += sorted(shared)
    for path in files:
        if path.suffix not in (".c", ".cpp", ".cxx", ".h") \
                or path.name == "va.h":
            continue
        raw = path.read_text(errors="replace")
        if path in shared:
            # its VA_AT(image, ...) sites, read as this image's VA()
            raw = image_view(raw, image_paths.image_key())
        text = mask_lexical_noise(raw)
        for m in MACRO_SITE_RE.finditer(text):
            lineno = text.count("\n", 0, m.start()) + 1
            rva = int(m.group(2), 16) - common.IMAGE_BASE
            out.setdefault(m.group(1), {}).setdefault(rva, []).append(
                f"{path.relative_to(common.HOMM3_DIR)}:{lineno}")
    return out


#: What each macro claims, and which fragment `kind` must carry it.
SITE_KINDS = (("VA", "func"), ("VA_COMPGEN", "func"), ("DATA", "data"),
              ("DATA_COMPGEN", "data"), ("DATA_COMPGEN_GUARD", "data"))

#: The enumerated floor: header VA() sites this sweep reports as standing
#: DEBT instead of a fatal loss. One entry, keyed on rva, each with the
#: reason it is still open. Any OTHER header VA() is fatal; a floor entry
#: whose site has gone is reported as stale, so the floor cannot quietly
#: outlive its cause. It is code, not a config table, because a single
#: entry's justification is prose that belongs beside the rule.
HEADER_VA_FLOOR = {}


def pooled_sites() -> dict:
    """{(macro, rva): {unit: (name, value, 'file:line')}} - the FIRST
    site per unit of every pooled compgen macro in src/*.c*.

    Within-unit repeats are already adjudicated by `scan_file`; this is
    the CROSS-unit view, which no single fragment can see."""
    out: dict = {}
    for path in src_files():
        raw = path.read_text(errors="replace")
        text = mask_lexical_noise(raw)
        line_starts = _line_starts(text)
        for macro in ("DATA_COMPGEN", "DATA_COMPGEN_GUARD"):
            head, arity, _proto = MACRO_HEADS[macro]
            for start, end, args, raw_args in macro_invocations(
                    text, head, raw):
                if end is None or len(args) != arity \
                        or not ADDR_ARG_RE.match(args[0]):
                    continue          # scan_file owns the fatal for these
                rva = int(args[0], 16) - common.IMAGE_BASE
                where = (f"{path.name}:"
                         f"{bisect.bisect_right(line_starts, start)}")
                out.setdefault((macro, rva), {}).setdefault(
                    path.stem, (args[1], raw_args[2], where))
    return out


def pooled_agreement_problems(sites: dict) -> list[str]:
    """Cross-TU disagreements over the pooled compiler-generated data.

    The model COALESCES these claims - one pooled literal is a single
    image-wide allocation that every TU spelling it claims - and it does
    so blind, because a fragment carries no value. That coalesce is only
    honest if somebody proves the claims agree, and this is that
    somebody: extraction is the one stage that can still see the values.
    Two units pinning one address to two different VALUES is a defect the
    model would otherwise swallow silently."""
    problems = []
    for (macro, rva), by_unit in sorted(sites.items()):
        if len(by_unit) < 2:
            continue
        units = sorted(by_unit)      # all_claims() reads units stem-sorted,
        owner = units[0]             # so the first one is what the model keeps
        name, value, where = by_unit[owner]
        va = rva + common.IMAGE_BASE
        for unit in units[1:]:
            other_name, other_value, other_where = by_unit[unit]
            if other_value != value:
                problems.append(
                    f"{macro}(0x{va:08x}) pins {other_value!r} at "
                    f"{other_where} but {value!r} at {where} - one address, "
                    f"two values; the model coalesces these claims and "
                    f"cannot see the disagreement (FATAL)")
            elif other_name != name:
                problems.append(
                    f"{macro}(0x{va:08x}) is {other_name!r} in {unit} and "
                    f"{name!r} in {owner}; the value agrees, so one pooled "
                    f"literal serves both roles - {name!r} wins ({owner} is "
                    f"first in scan order)")
    return problems


def completeness_problems(sites: dict, have: dict,
                          floor: dict | None = None) -> list[str]:
    """The oracle OVER extraction, as a pure function of (macro-site
    census, fragment coverage) so the selftest can drive it.

    `sites` is `sweep_sites()`; `have` is {kind: {rva}} over every
    fragment claim. Returns the problems; a line tagged (FATAL) is a lost
    label.

    TWO CHANNELS, and the split is the whole point of this gate:

    src/*.c* SITES belong to EXTRACTION. Every one must reach a fragment.
    A macro that is present, valid and intended but reaches nothing is
    the failure this gate exists for - it was real (18 rvas, wrapped by
    clang-format across lines, dropped by a per-line regex scan) and it
    was silent.

    HEADER SITES belong to a different channel, and are enumerated here
    rather than counted as losses:

      DATA() on a header extern is a DECLARATION-SITE annotation. The
      datum is retail's, not this build's - none of the 100 such externs
      has a definition anywhere in src/, because our source only
      REFERENCES them - so there is no storage for extraction to own and
      no TU to own it. Nor would extraction improve them: the src-DATA
      channel names every claim `data_<rva>`, the same grade of dense
      working label these addresses already carry from the reloc-target
      channel, and a worse spelling for the .rdata ones (`const_<rva>` is
      section-correct). Their real channel is the INVENTORY, so the model
      owns their gate - `homm3.model` fails if a header DATA() address
      reaches no data row - and this sweep leaves them alone. Measured
      2026-08-20: 101 header DATA() addresses, 101 already carried
      (99 reloc-target, 1 reloc-alias, 1 src-DATA_COMPGEN).

      VA() on a canonical header body must reach a comparison fragment.
      Header projection obtains its annotated identity from Clang and selects
      a VC6 emitter, or retains the banked comparison carrier when no object
      emits the body. Missing output is measured; missing claims remain fatal.
      The comparison carrier does not own the source definition. The legacy
      empty `floor` argument is retained for completeness negative controls.
    """
    floor = HEADER_VA_FLOOR if floor is None else floor
    problems = []
    seen_floor = set()
    for macro, kind in SITE_KINDS:
        for rva, wheres in sorted(sites.get(macro, {}).items()):
            if rva in have.get(kind, set()):
                continue
            header_only = all(":" in w and w.split(":")[0].endswith(".h")
                              for w in wheres)
            if macro == "DATA" and header_only:
                continue                  # the model's gate, by doctrine
            va = rva + common.IMAGE_BASE
            if header_only and rva in floor:
                seen_floor.add(rva)
                problems.append(
                    f"{macro}(0x{va:08x}) at {wheres[0]} is in a HEADER and "
                    f"names nothing - KNOWN, enumerated: {floor[rva]}")
            elif header_only:
                problems.append(
                    f"{macro}(0x{va:08x}) at {wheres[0]} is in a HEADER, "
                    f"but no annotated active definition reached a comparison "
                    f"fragment (FATAL)")
            else:
                problems.append(
                    f"{macro}(0x{va:08x}) at {wheres[0]} is in NO fragment - "
                    f"a present, valid, intended macro that contributed "
                    f"nothing (FATAL)")
    for rva in sorted(set(floor) - seen_floor):
        problems.append(
            f"0x{rva + common.IMAGE_BASE:08x} is enumerated in "
            f"HEADER_VA_FLOOR but no header site claims it any more - the "
            f"debt is paid, delete the entry")
    return problems


def check_completeness() -> list[str]:
    """`completeness_problems` + `pooled_agreement_problems` over the
    real tree."""
    from homm3.retail_labels.fragments import all_claims
    have: dict = {}
    for claim in all_claims():
        have.setdefault(claim.kind, set()).add(claim.rva)
    return (completeness_problems(sweep_sites(), have)
            + pooled_agreement_problems(pooled_sites()))


# --- the embedded negative control ------------------------------------

#: One synthetic TU carrying, in order: an unwrapped DATA_COMPGEN, the
#: SAME claim wrapped the way clang-format wraps it, a wrapped
#: DATA_COMPGEN_GUARD, a wrapped VA_COMPGEN, and two decoys - a macro
#: inside a block comment and one inside a string literal. Every wrapped
#: form here is copied from a real site the per-line scanner dropped
#: (advmgr.cpp:919, herodefs.cpp:78, cmbtmgr.cpp:483).
_SELFTEST_TU = '''
    sprintf(gText, DATA_COMPGEN(0x00660000, flat, "%s, %s"), a, b);
    sprintf(gText, DATA_COMPGEN(
        0x00660004, wrapped, "%s, %s"),
        a, b);
    DATA_COMPGEN_GUARD(0x00660008, guard,
                      owner)
    VA_COMPGEN(0x0040100c, 0x10,
               STATIC_INIT_DISPATCH,
               someOwner)
    /* DATA_COMPGEN(0x00660010, inComment, "x") */
    puts("DATA_COMPGEN(0x00660014, inString, \\"x\\")");
'''


def selftest() -> list[str]:
    """Synthetic defects that MUST be detected + clean samples that MUST
    pass. Runs on every gate invocation: the gate proves it can still
    fail before it judges the tree (this repo's rule - a gate shipping
    without a negative control proves nothing)."""
    failures = []
    masked = mask_lexical_noise(_SELFTEST_TU)

    def calls(macro):
        head, _arity, _proto = MACRO_HEADS[macro]
        return macro_invocations(masked, head, _SELFTEST_TU)

    # 1. the defect this gate exists for: a WRAPPED macro must be read
    #    exactly like the flat one. A per-line regex scan finds only the
    #    flat site, so a scanner that regressed to one scores 1 here.
    dc = calls("DATA_COMPGEN")
    if len(dc) != 2:
        failures.append(f"wrapped DATA_COMPGEN not scanned "
                        f"({len(dc)} of 2 sites found)")
    else:
        # masked args carry the address and the name; the VALUE survives
        # only in the raw ones (see macro_invocations)
        got = [(a[0], a[1], r[2]) for _s, _e, a, r in dc]
        if got != [("0x00660000", "flat", '"%s, %s"'),
                   ("0x00660004", "wrapped", '"%s, %s"')]:
            failures.append(f"wrapped DATA_COMPGEN differs from the flat "
                            f"spelling: {got}")
    if len(calls("DATA_COMPGEN_GUARD")) != 1:
        failures.append("wrapped DATA_COMPGEN_GUARD not scanned")
    if len(calls("VA_COMPGEN")) != 1:
        failures.append("wrapped VA_COMPGEN not scanned")

    # 2. the decoys stay invisible - blanking must survive the rewrite
    if any("inComment" in a or "inString" in a
           for _s, _e, args, _r in dc for a in args):
        failures.append("a macro in a comment or string literal was scanned")

    # 3. argument splitting is structural, not textual
    if _split_top_level('0x1, n, f(a, b)') != ["0x1", "n", "f(a, b)"]:
        failures.append("a comma inside a nested call split an argument")
    if _split_top_level('0x1, n, "a, b"') != ["0x1", "n", '"a, b"']:
        failures.append("a comma inside a string literal split an argument")

    # Special-name joins used by claim-only compiler-generated rows. In
    # particular, ??_D is MSVC's vbase destructor rather than an ordinary
    # destructor (??1), so collapsing the two loses the ostrstream closure.
    if _demangle_key("??_Dostrstream@std@@QAEXXZ") != \
            "ostrstream__vbase_destructor":
        failures.append("MSVC vbase destructor did not get its distinct key")
    if _demangle_key(
            "??_D?$basic_ostringstream@DU?$char_traits@D@std@@"
            "V?$allocator@D@2@@std@@QAEXXZ") != \
            "basic_ostringstream__vbase_destructor":
        failures.append("template vbase destructor owner was not normalized")
    if _demangle_key(
            "?GetCount@?$CAutoArray@VCDPlayAddressElement@@@@UAEKXZ") != \
            "cautoarray_getcount":
        failures.append("global class-template member key regressed")
    if _demangle_key(
            "??0?$CAutoArray@VCDPlayAddressElement@@@@QAE@XZ") != \
            "cautoarray_cautoarray":
        failures.append("global class-template constructor key regressed")
    if _demangle_key(
            "??1?$CAutoArray@VCDPlayAddressElement@@@@UAE@XZ") != \
            "cautoarray_cautoarray@dtor":
        failures.append("global class-template destructor key regressed")
    if _demangle_key("??_Gios_base@std@@UAEPAXI@Z") != \
            "ios_base_ios_base@gdtor":
        failures.append("MSVC scalar deleting destructor key regressed")
    if _demangle_key("??_ENewmapCell@@QAEPAXI@Z") != \
            "newmapcell_newmapcell@vdtor":
        failures.append("MSVC vector deleting destructor key regressed")
    if _demangle_key(
            "??_F?$vector@VCObjectType@@V?$allocator@VCObjectType@@@std@@"
            "@std@@QAEXXZ") != "cobjecttype@fctor":
        failures.append("MSVC default constructor closure key regressed")
    if _demangle_key(
            "??_F?$vector@PAVtype_artifact_effect@@"
            "V?$allocator@PAVtype_artifact_effect@@@std@@@std@@QAEXXZ") \
            != "type_artifact_effect@fctor":
        failures.append(
            "MSVC pointer-vector constructor closure key regressed")
    if _demangle_key(
            "??1?$vector@VBlackBoxData@@V?$allocator@VBlackBoxData@@@std@@"
            "@std@@QAE@XZ") != "blackboxdata@vector_dtor":
        failures.append("MSVC vector destructor key regressed")
    if _demangle_key(
            "??1?$pair@$$CBHUtype_map_hero_info@@@std@@QAE@XZ") != \
            "type_map_hero_info@pair_const_int_dtor":
        failures.append("MSVC pair<const int, T> destructor key regressed")
    if _demangle_key(
            "?size@?$vector@VCObjectType@@V?$allocator@VCObjectType@@@std@@"
            "@std@@QBEIXZ") != "cobjecttype@vector_size":
        failures.append("MSVC vector size key regressed")
    if _demangle_key(
            "?resize@?$vector@VTSeerHut@@V?$allocator@VTSeerHut@@@std@@"
            "@std@@QAEXIABVTSeerHut@@@Z") != "tseerhut@vector_resize":
        failures.append("MSVC vector resize key regressed")
    if _demangle_key(
            "?insert@?$vector@VBlackBoxData@@V?$allocator@VBlackBoxData@@"
            "@std@@@std@@QAEXPAVBlackBoxData@@IABV3@@Z") != \
            "blackboxdata@vector_insert":
        failures.append("MSVC vector insert key regressed")
    if _demangle_key(
            "?erase@?$vector@VTQuestGuard@@V?$allocator@VTQuestGuard@@@std"
            "@@@std@@QAEPAVTQuestGuard@@PAV3@0@Z") != \
            "tquestguard@vector_erase":
        failures.append("MSVC vector erase key regressed")
    if _demangle_key(
            "?erase@?$vector@V?$vector@Vhero@@V?$allocator@Vhero@@@std@@"
            "@std@@V?$allocator@V?$vector@Vhero@@V?$allocator@Vhero@@"
            "@std@@@std@@@2@@std@@") != "hero_vector@vector_erase":
        failures.append("MSVC nested-vector erase key regressed")
    if _demangle_key(
            "?size@?$vector@V?$vector@Vhero@@V?$allocator@Vhero@@@std@@"
            "@std@@V?$allocator@V?$vector@Vhero@@V?$allocator@Vhero@@"
            "@std@@@std@@@2@@std@@QBEIXZ") != \
            "hero_vector@vector_size":
        failures.append("MSVC nested-vector size key regressed")
    if _demangle_key(
            "?insert@?$vector@V?$vector@Utype_artifact@@"
            "V?$allocator@Utype_artifact@@@std@@@std@@"
            "V?$allocator@V?$vector@Utype_artifact@@"
            "V?$allocator@Utype_artifact@@@std@@@std@@@2@@std@@"
            "QAEXPAV?$vector@Utype_artifact@@"
            "V?$allocator@Utype_artifact@@@std@@@2@IABV32@@Z") != \
            "type_artifact_vector@vector_insert":
        failures.append("MSVC nested-vector insert key regressed")
    if _demangle_key(
            "?capacity@?$vector@USecondarySkillData@@V?$allocator@USecondarySkillData@@"
            "@std@@@std@@QBEIXZ") != "secondaryskilldata@vector_capacity":
        failures.append("MSVC vector capacity key regressed")
    if _demangle_key("??_H@YGXPAXIHP6EX0@Z@Z") != \
            "vector_constructor_iterator":
        failures.append("MSVC vector constructor iterator key regressed")
    if _demangle_key("?_Tidy@?$bitset@$09@std@@AAEXK@Z") != \
            "bitset10@bitset_tidy":
        failures.append("MSVC bitset<10> _Tidy key regressed")
    bitset_cases = {
        "??0?$bitset@$0BM@@std@@QAE@K@Z": "bitset28@bitset_ctor",
        "??A?$bitset@$0JB@@std@@QAE?AVreference@01@I@Z":
            "bitset145@bitset_subscript",
        "??D?$bitset_iterator@$0JB@@@QBE?AVreference@?$bitset@$0JB@@std@@XZ":
            "bitset145@bitset_iterator_deref",
        "??4reference@?$bitset@$04@std@@QAEAAV012@_N@Z":
            "bitset5@bitset_reference_assign",
        "??_4?$bitset@$03@std@@QAEAAV01@ABV01@@Z":
            "bitset4@bitset_and_assign",
        "??U@YI?AV?$bitset@$0DA@@std@@ABV01@0@Z":
            "bitset48@bitset_or",
        "?flip@?$bitset@$0BM@@std@@QAEAAV12@XZ":
            "bitset28@bitset_flip",
        "?count@?$bitset@$0BM@@std@@QBEIXZ": "bitset28@bitset_count",
        "?any@?$bitset@$0BM@@std@@QBE_NXZ": "bitset28@bitset_any",
        "?set@?$bitset@$0JB@@std@@QAEAAV12@I_N@Z":
            "bitset145@bitset_set",
        "?test@?$bitset@$07@std@@QBE_NI@Z": "bitset8@bitset_test",
        "?_Xran@?$bitset@$0BM@@std@@ABEXXZ": "bitset28@bitset_xran",
    }
    for mangled, expected in bitset_cases.items():
        if _demangle_key(mangled) != expected:
            failures.append(f"MSVC {expected} key regressed")
    # NEGATIVE CONTROL for the set<primitive> arm: the backreference in
    # `([CDEFGHIJK])\1U_Kfn@...set@\1` must keep rejecting a name whose
    # three element letters do not agree, with or without the nested
    # `const_iterator@` segment the arm now tolerates.
    for bad in ("?_Dec@const_iterator@?$_Tree@HDU_Kfn@?$set@H"
                "U?$less@H@std@@@std@@QAEXXZ",
                "?_Dec@?$_Tree@HHU_Kfn@?$set@DU?$less@D@std@@@std@@QAEXXZ"):
        key = _demangle_key(bad)
        if key is not None and key.startswith(("int@", "int_set@",
                                               "char@", "char_set@")):
            failures.append("MSVC set<primitive> element backreference "
                            "stopped rejecting a mismatched key")
    if _demangle_key(
            "?_Min@?$_Tree@HU?$pair@$$CBHUtype_map_hero_info@@@std@@"
            "U_Kfn@?$map@HUtype_map_hero_info@@U?$less@H@std@@"
            "V?$allocator@Utype_map_hero_info@@@3@@2@U?$less@H@2@"
            "V?$allocator@Utype_map_hero_info@@@2@@std@@KAPAU_Node@12@"
            "PAU312@@Z") != "type_map_hero_info@tree_min":
        failures.append("MSVC map tree _Min key regressed")
    tree_member_cases = {
        # set<int>: the nested const_iterator's members key like the flat
        # ones. NEGATIVE CONTROL below - the backreference must still reject
        # a mangled name whose key and value letters disagree.
        "?_Dec@const_iterator@?$_Tree@HHU_Kfn@?$set@HU?$less@H@std@@"
        "V?$allocator@H@2@@std@@U?$less@H@3@V?$allocator@H@3@@std@@QAEXXZ":
            "int_set@tree_const_iterator_dec",
        "?_Insert@?$_Tree@HHU_Kfn@?$set@HU?$less@H@std@@"
        "V?$allocator@H@2@@std@@U?$less@H@3@V?$allocator@H@3@@std@@":
            "int_set@tree_node_insert",
        "?insert@?$_Tree@W4THeroID@@W41@U_Kfn@?$set@W4THeroID@@"
        "U?$less@W4THeroID@@@std@@V?$allocator@W4THeroID@@@3@@std@@"
        "U?$less@W4THeroID@@@4@V?$allocator@W4THeroID@@@4@@std@@QAE":
            "theroid_set@tree_insert",
        "?insert@?$_Tree@HU?$pair@$$CBHUtype_map_hero_info@@@std@@":
            "type_map_hero_info@tree_insert",
        "?_Insert@?$_Tree@HU?$pair@$$CBHUtype_map_hero_info@@@std@@":
            "type_map_hero_info@tree_node_insert",
        "?_Dec@const_iterator@?$_Tree@HU?$pair@$$CBHUtype_map_hero_info@@@std@@":
            "type_map_hero_info@tree_const_iterator_dec",
        "?_Inc@const_iterator@?$_Tree@HU?$pair@$$CBHUtype_map_hero_info@@@std@@":
            "type_map_hero_info@tree_const_iterator_inc",
        "?_Inc@const_iterator@?$_Tree@UTCacheMapKey@ResourceManager@@"
        "U?$pair@$$CBUTCacheMapKey@ResourceManager@@PAVresource@@@std@@":
            "tcachemapkey@tree_const_iterator_inc",
        "?_Inc@const_iterator@?$_Tree@UTPoint@@UTPoint@@":
            "tpoint@tree_const_iterator_inc",
        "?_Inc@const_iterator@?$_Tree@V?$basic_string@D"
        "U?$char_traits@D@std@@V?$allocator@D@2@@std@@V12@":
            "string@tree_const_iterator_inc",
        "?_Inc@const_iterator@?$_Tree@PAVCImmEnclosure@@"
        "U?$pair@QAVCImmEnclosure@@UtagRECT@@@std@@":
            "cimmenclosure@tree_const_iterator_inc",
        # The three arms added with the enclosure map's remaining surface.
        # Each one exists because the generic tail collapses the owner away:
        # `??0const_iterator@` -> `const_iterator_const_iterator` (a key
        # deque's nested iterator produces as well), `??8iterator@` ->
        # `iterator_operator_equal`, and `?lower_bound@` -> a
        # TEMPLATE_MEMBER_RE spelling shared by every tree in the image.
        "??0const_iterator@?$_Tree@PAVCImmEnclosure@@"
        "U?$pair@QAVCImmEnclosure@@UtagRECT@@@std@@QAE@PAU_Node@12@@Z":
            "cimmenclosure@tree_const_iterator_ctor",
        "??8iterator@?$_Tree@PAVCImmEnclosure@@"
        "U?$pair@QAVCImmEnclosure@@UtagRECT@@@std@@QBE_NABV012@@Z":
            "cimmenclosure@tree_iterator_equal",
        "?lower_bound@?$_Tree@PAVCImmEnclosure@@"
        "U?$pair@QAVCImmEnclosure@@UtagRECT@@@std@@"
        "QAE?AViterator@12@ABQAVCImmEnclosure@@@Z":
            "cimmenclosure@tree_lower_bound",
        "?upper_bound@?$_Tree@PAVCImmEnclosure@@"
        "U?$pair@QAVCImmEnclosure@@UtagRECT@@@std@@"
        "QAE?AViterator@12@ABQAVCImmEnclosure@@@Z":
            "cimmenclosure@tree_upper_bound",
        # ...and the same three over a map keyed by VALUE, to prove the
        # owner is read and not hardcoded to the pointer arm.
        "??0const_iterator@?$_Tree@HU?$pair@$$CBH"
        "Utype_map_hero_info@@@std@@QAE@PAU_Node@12@@Z":
            "type_map_hero_info@tree_const_iterator_ctor",
    }
    for mangled, expected in tree_member_cases.items():
        if _demangle_key(mangled) != expected:
            failures.append(f"MSVC {expected} key regressed")
    if _demangle_key(
            "?put@?$basic_ostream@DU?$char_traits@D@std@@@std@@"
            "QAEAAV12@D@Z") != "char@ostream_put":
        failures.append("MSVC basic_ostream<char>::put key regressed")
    if _demangle_key(
            "??6std@@YAAAV?$basic_ostream@DU?$char_traits@D@std@@@0@"
            "AAV10@PBD@Z") != "char@ostream_insert_cstr":
        failures.append("MSVC ostream<char> c-string insertion key regressed")
    if _demangle_key(
            "?_Insertion_sort_1@std@@YIXPAPAX0V"
            "CampaignHeaderPointerLess@@0@Z") != \
            "campaignheaderpointerless@insertion_sort_1":
        failures.append("MSVC campaign pointer insertion-sort key regressed")
    if _demangle_key(
            "?xsputn@?$basic_streambuf@DU?$char_traits@D@std@@@std@@"
            "MAEHPBDH@Z") != "char@streambuf_xsputn":
        failures.append("MSVC basic_streambuf<char>::xsputn key regressed")
    if _demangle_key(
            "?assign@?$basic_string@DU?$char_traits@D@std@@"
            "V?$allocator@D@2@@std@@QAEAAV12@PBDI@Z") != \
            "char@basic_string_assign_ptr_size":
        failures.append("MSVC basic_string<char>::assign(ptr,size) key regressed")
    unrelated_tree_key = _demangle_key(
        "?_Erase@?$_Tree@HU?$pair@$$CBHUtype_map_hero_info@@@std@@")
    if unrelated_tree_key in tree_member_cases.values():
        failures.append("uncontracted MSVC tree member gained a tree key")
    # NEGATIVE CONTROLS for the three nested-iterator arms above. The two
    # containers' nested `const_iterator` constructors are DIFFERENT
    # functions that the generic `??0` tail spells identically, so each
    # arm must claim only its own container...
    deque_iterator_ctor = _demangle_key(
        "??0const_iterator@?$deque@PAVCNetMsg@@"
        "V?$allocator@PAVCNetMsg@@@std@@@std@@QAE@XZ")
    if deque_iterator_ctor != "cnetmsg_ptr@deque_const_iterator_ctor":
        failures.append("MSVC deque const_iterator ctor key regressed")
    if deque_iterator_ctor in tree_member_cases.values():
        failures.append("a deque nested iterator reached a _Tree key")
    # ...and a deque over a PRIMITIVE element carries no class name for the
    # pointer arm to read, so it must decline rather than key on a letter.
    for bad in ("??0const_iterator@?$deque@HV?$allocator@H@std@@@std@@QAE@XZ",
                "??0iterator@?$deque@PAVCNetMsg@@"
                "V?$allocator@PAVCNetMsg@@@std@@@std@@QAE@XZ"):
        if _demangle_key(bad) == "cnetmsg_ptr@deque_const_iterator_ctor":
            failures.append("the deque const_iterator arm stopped rejecting "
                            f"{bad!r}")
    # ...and the NODE overload of the same constructor must key apart from
    # the nullary one: remote.obj emits both and a single group would have
    # to be split by length alone.
    node_ctor = _demangle_key(
        "??0const_iterator@?$deque@PAVCNetMsg@@"
        "V?$allocator@PAVCNetMsg@@@std@@@std@@QAE@PAPAVCNetMsg@@"
        "PAPAPAV3@@Z")
    if node_ctor != "cnetmsg_ptr@deque_const_iterator_ctor_node":
        failures.append("MSVC deque const_iterator(cur, node) key regressed")
    if node_ctor == deque_iterator_ctor:
        failures.append("the deque const_iterator overloads share one key")
    # The two single-instantiation library members that ride
    # CHAR_STREAM_MEMBERS beside `logic_error::what`. Their negative
    # controls are the OTHER instantiations of the same templates, which
    # this image does not carry and a widened prefix would swallow.
    if _demangle_key("?deallocate@?$allocator@D@std@@QAEXPAXI@Z") \
            != "char@allocator_deallocate":
        failures.append("MSVC allocator<char>::deallocate key regressed")
    if _demangle_key(
            "?_Nullstr@?$basic_string@DU?$char_traits@D@std@@"
            "V?$allocator@D@2@@std@@CAPBDXZ") \
            != "char@basic_string_nullstr":
        failures.append("MSVC basic_string<char>::_Nullstr key regressed")
    for bad, arm in (("?deallocate@?$allocator@H@std@@QAEXPAXI@Z",
                      "char@allocator_deallocate"),
                     ("?allocate@?$allocator@D@std@@QAEPAXII@Z",
                      "char@allocator_deallocate"),
                     ("?_Nullstr@?$basic_string@GU?$char_traits@G@std@@"
                      "V?$allocator@G@2@@std@@CAPBGXZ",
                      "char@basic_string_nullstr")):
        if _demangle_key(bad) == arm:
            failures.append(f"the {arm} arm stopped rejecting {bad!r}")
    # Public map lookup/insertion and the underlying tree are distinct
    # retained functions even when their machine bodies are identical.
    # Complete symbols emitted by VC6 SP3 /Ob0 from std::map calls.
    # Include const lookup, hinted insertion and range insertion as controls.
    map_cases = (
        (
            '?insert@?$map@UTCacheMapKey@ResourceManager@@PAVresource@@U?$less@UTCacheMa'
            'pKey@ResourceManager@@@std@@V?$allocator@PAVresource@@@5@@std@@QAE?AU?$pair'
            '@Viterator@?$_Tree@UTCacheMapKey@ResourceManager@@U?$pair@$$CBUTCacheMapKey'
            '@ResourceManager@@PAVresource@@@std@@U_Kfn@?$map@UTCacheMapKey@ResourceMana'
            'ger@@PAVresource@@U?$less@UTCacheMapKey@ResourceManager@@@std@@V?$allocator'
            '@PAVresource@@@5@@4@U?$less@UTCacheMapKey@ResourceManager@@@4@V?$allocator@'
            'PAVresource@@@4@@std@@_N@2@ABU?$pair@$$CBUTCacheMapKey@ResourceManager@@PAV'
            'resource@@@2@@Z',
            'tcachemapkey@map_insert'),
        (
            '?insert@?$map@UTCacheMapKey@ResourceManager@@PAVresource@@U?$less@UTCacheMa'
            'pKey@ResourceManager@@@std@@V?$allocator@PAVresource@@@5@@std@@QAE?AViterat'
            'or@?$_Tree@UTCacheMapKey@ResourceManager@@U?$pair@$$CBUTCacheMapKey@Resourc'
            'eManager@@PAVresource@@@std@@U_Kfn@?$map@UTCacheMapKey@ResourceManager@@PAV'
            'resource@@U?$less@UTCacheMapKey@ResourceManager@@@std@@V?$allocator@PAVreso'
            'urce@@@5@@4@U?$less@UTCacheMapKey@ResourceManager@@@4@V?$allocator@PAVresou'
            'rce@@@4@@2@V342@ABU?$pair@$$CBUTCacheMapKey@ResourceManager@@PAVresource@@@'
            '2@@Z',
            None),
        (
            '?insert@?$map@UTCacheMapKey@ResourceManager@@PAVresource@@U?$less@UTCacheMa'
            'pKey@ResourceManager@@@std@@V?$allocator@PAVresource@@@5@@std@@QAEXPBU?$pai'
            'r@$$CBUTCacheMapKey@ResourceManager@@PAVresource@@@2@0@Z',
            None),
        (
            '?find@?$map@UTCacheMapKey@ResourceManager@@PAVresource@@U?$less@UTCacheMapK'
            'ey@ResourceManager@@@std@@V?$allocator@PAVresource@@@5@@std@@QAE?AViterator'
            '@?$_Tree@UTCacheMapKey@ResourceManager@@U?$pair@$$CBUTCacheMapKey@ResourceM'
            'anager@@PAVresource@@@std@@U_Kfn@?$map@UTCacheMapKey@ResourceManager@@PAVre'
            'source@@U?$less@UTCacheMapKey@ResourceManager@@@std@@V?$allocator@PAVresour'
            'ce@@@5@@4@U?$less@UTCacheMapKey@ResourceManager@@@4@V?$allocator@PAVresourc'
            'e@@@4@@2@ABUTCacheMapKey@ResourceManager@@@Z',
            'tcachemapkey@map_find'),
        (
            '?find@?$map@UTCacheMapKey@ResourceManager@@PAVresource@@U?$less@UTCacheMapK'
            'ey@ResourceManager@@@std@@V?$allocator@PAVresource@@@5@@std@@QBE?AVconst_it'
            'erator@?$_Tree@UTCacheMapKey@ResourceManager@@U?$pair@$$CBUTCacheMapKey@Res'
            'ourceManager@@PAVresource@@@std@@U_Kfn@?$map@UTCacheMapKey@ResourceManager@'
            '@PAVresource@@U?$less@UTCacheMapKey@ResourceManager@@@std@@V?$allocator@PAV'
            'resource@@@5@@4@U?$less@UTCacheMapKey@ResourceManager@@@4@V?$allocator@PAVr'
            'esource@@@4@@2@ABUTCacheMapKey@ResourceManager@@@Z',
            None),
        (
            '?insert@?$map@V?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@'
            '@HU?$less@V?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@@2@'
            'V?$allocator@H@2@@std@@QAE?AU?$pair@Viterator@?$_Tree@V?$basic_string@DU?$c'
            'har_traits@D@std@@V?$allocator@D@2@@std@@U?$pair@$$CBV?$basic_string@DU?$ch'
            'ar_traits@D@std@@V?$allocator@D@2@@std@@H@2@U_Kfn@?$map@V?$basic_string@DU?'
            '$char_traits@D@std@@V?$allocator@D@2@@std@@HU?$less@V?$basic_string@DU?$cha'
            'r_traits@D@std@@V?$allocator@D@2@@std@@@2@V?$allocator@H@2@@2@U?$less@V?$ba'
            'sic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@@2@V?$allocator@H@'
            '2@@std@@_N@2@ABU?$pair@$$CBV?$basic_string@DU?$char_traits@D@std@@V?$alloca'
            'tor@D@2@@std@@H@2@@Z',
            'string@map_insert'),
        (
            '?find@?$map@V?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@H'
            'U?$less@V?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@@2@V?'
            '$allocator@H@2@@std@@QAE?AViterator@?$_Tree@V?$basic_string@DU?$char_traits'
            '@D@std@@V?$allocator@D@2@@std@@U?$pair@$$CBV?$basic_string@DU?$char_traits@'
            'D@std@@V?$allocator@D@2@@std@@H@2@U_Kfn@?$map@V?$basic_string@DU?$char_trai'
            'ts@D@std@@V?$allocator@D@2@@std@@HU?$less@V?$basic_string@DU?$char_traits@D'
            '@std@@V?$allocator@D@2@@std@@@2@V?$allocator@H@2@@2@U?$less@V?$basic_string'
            '@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@@2@V?$allocator@H@2@@2@ABV?$'
            'basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@2@@Z',
            'string@map_find'),
    )
    for symbol, expected in map_cases:
        key = _demangle_key(symbol)
        if expected is not None and key != expected:
            failures.append("native map identity regressed: " + symbol)
        if expected is None and key in {"tcachemapkey@map_find", "tcachemapkey@map_insert"}:
            failures.append("distinct map overload collapsed: " + symbol)
    for member, kind in (("find", "map_find"), ("insert", "map_insert")):
        facade = "?" + member + "@TCacheMap@ResourceManager@@"
        if _demangle_key(facade) == "tcachemapkey@" + kind:
            failures.append("cache facade accepted as a map: " + member)
    if _demangle_key("?find@?$_Tree@UTCacheMapKey@ResourceManager@@") != \
            "tcachemapkey@tree_find":
        failures.append("map find absorbed underlying tree find")
    # Obstacle helpers belong to the real library, not the removed facade.
    for member, key in (("_Ucopy", "vector_ucopy"), ("_Ufill", "vector_ufill"),
                        ("size", "vector_size")):
        native = "?" + member + "@?$vector@UTObstacle@combatManager@@"
        if _demangle_key(native) != "tobstacle@" + key:
            failures.append("canonical obstacle vector key regressed: " + member)
        for spelling in (member, member.lstrip("_").lower()):
            facade = "?" + spelling + "@TObstacleVector@combatManager@@"
            if _demangle_key(facade) == "tobstaclevector@" + key:
                failures.append("removed obstacle facade accepted as STL: " + spelling)
    # `logic_error::what` rides CHAR_STREAM_MEMBERS; its sibling
    # `runtime_error` and the ctor of the same class must not follow it.
    if _demangle_key("?what@logic_error@std@@UBEPBDXZ")             != "char@logic_error_what":
        failures.append("MSVC logic_error::what key regressed")
    for bad in ("?what@runtime_error@std@@UBEPBDXZ",
                "??0logic_error@std@@QAE@ABV?$basic_string@D"
                "U?$char_traits@D@std@@V?$allocator@D@2@@1@@Z"):
        if _demangle_key(bad) == "char@logic_error_what":
            failures.append("the logic_error::what arm stopped rejecting "
                            f"{bad!r}")
    if _demangle_key(
            "?_Destroy@?$vector@VTTimedEvent@@V?$allocator@VTTimedEvent@@"
            "@std@@@std@@IAEXPAVTTimedEvent@@0@Z") != \
            "ttimedevent@vector_destroy":
        failures.append("MSVC vector _Destroy key regressed")
    if _demangle_key(
            "?_Ucopy@?$vector@VTSeerHut@@V?$allocator@VTSeerHut@@@std@@"
            "@std@@IAEPAVTSeerHut@@PBV3@0PAV3@@Z") != \
            "tseerhut@vector_ucopy":
        failures.append("MSVC vector _Ucopy key regressed")
    if _demangle_key(
            "?_Ufill@?$vector@VTQuestGuard@@V?$allocator@VTQuestGuard@@"
            "@std@@@std@@IAEXPAVTQuestGuard@@IABV3@@Z") != \
            "tquestguard@vector_ufill":
        failures.append("MSVC vector _Ufill key regressed")
    if _demangle_key(
            "??4?$vector@W4TArtifact@@V?$allocator@W4TArtifact@@@std@@@std"
            "@@QAEAAV01@ABV01@@Z") != "tartifact@vector_copy_assign":
        failures.append("MSVC vector copy-assignment key regressed")
    if _demangle_key(
            "?_Construct@std@@YIXPAVMonsterData@@ABV2@@Z") != \
            "monsterdata@std_construct":
        failures.append("MSVC std::_Construct key regressed")
    if _demangle_key(
            "?copy@std@@YIPAUtype_university@@PAU2@00@Z") != \
            "type_university@std_copy":
        failures.append("MSVC std::copy key regressed")
    if _demangle_key("?copy@std@@YIPAHPAH00@Z") != "int@std_copy":
        failures.append("MSVC std::copy<int> key regressed")
    if _demangle_key("?copy@std@@YIPAHPBH0PAH@Z") != \
            "const_int@std_copy":
        failures.append("MSVC std::copy<const int> key regressed")
    if _demangle_key("??4MonsterData@@QAEAAV0@ABV0@@Z") != \
            "monsterdata_monsterdata_operator":
        failures.append("MSVC implicit copy-assignment key regressed")
    source_equal = OPERATOR_EQUAL_RE.search(
        "bool type_point::operator==(const type_point& arg) const")
    if source_equal is None:
        failures.append("source operator== declarator was not recognized")
    else:
        source_equal_key = IDENT_RE.sub(
            "_", f"{source_equal.group(1)}::operator_equal").strip("_")
        if source_equal_key.lower() != "type_point_operator_equal":
            failures.append("source operator== key regressed")
    if _demangle_key("??8type_point@@QBE_NABU0@@Z") != \
            "type_point_operator_equal":
        failures.append("MSVC operator== key regressed")
    source_not_equal = OPERATOR_NOT_EQUAL_RE.search(
        "bool type_point::operator!=(const type_point& arg) const")
    if source_not_equal is None:
        failures.append("source operator!= declarator was not recognized")
    else:
        source_not_equal_key = IDENT_RE.sub(
            "_", f"{source_not_equal.group(1)}::operator_not_equal").strip("_")
        if source_not_equal_key.lower() != "type_point_operator_not_equal":
            failures.append("source operator!= key regressed")
    if OPERATOR_EQUAL_RE.search(
            "type_point& type_point::operator=(const type_point& arg)"):
        failures.append("source operator= was confused with operator==")
    if _demangle_key("??9type_point@@QBE_NABU0@@Z") != \
            "type_point_operator_not_equal":
        failures.append("MSVC operator!= key regressed")
    if OPERATOR_NOT_EQUAL_RE.search(
            "type_point& type_point::operator=(const type_point& arg)"):
        failures.append("source operator= was confused with operator!=")
    if _demangle_key("??8other_point@@QBE_NABU0@@Z") == \
            "type_point_operator_equal":
        failures.append("MSVC operator== key ignored its owning class")
    if _demangle_key(
            "??0logic_error@std@@QAE@ABV?$basic_string@DU?$char_traits@D@"
            "std@@V?$allocator@D@2@@1@@Z") != "logic_error_logic_error":
        failures.append("MSVC named class constructor key regressed")
    if _demangle_key("??1TreasureData@@QAE@XZ") != \
            "treasuredata_treasuredata@dtor":
        failures.append("MSVC implicit destructor key regressed")

    # 4. raw arguments must survive masking: two DIFFERENT literals of
    #    equal length mask to the same blanks, so a pooled-agreement
    #    check reading masked values would call them equal
    pair = '''DATA_COMPGEN(0x00660018, a, "%s %s")
              DATA_COMPGEN(0x00660018, b, "%d %d")'''
    head, _arity, _proto = MACRO_HEADS["DATA_COMPGEN"]
    got = macro_invocations(mask_lexical_noise(pair), head, pair)
    if len({r[2] for _s, _e, _a, r in got}) != 2:
        failures.append("masked values hid two different string literals")

    # 5. the completeness oracle, driven directly
    src_site = {"DATA_COMPGEN": {0x260000: ["src/t.cpp:1"]}}
    if completeness_problems(src_site, {"data": {0x260000}}, floor={}):
        failures.append("clean sample did not pass")
    if not any("FATAL" in p for p in
               completeness_problems(src_site, {"data": set()}, floor={})):
        failures.append("a lost src site was not detected")
    header_va = {"VA": {0xbbb60: ["include/Game/game.h:753"]}}
    if not any("FATAL" in p for p in completeness_problems(
            header_va, {"func": set()}, floor={})):
        failures.append("a header VA site was not detected")
    # the enumerated floor: reported as debt, never fatal, never silent
    got = completeness_problems(header_va, {"func": set()},
                                floor={0xbbb60: "known"})
    if not got or any("FATAL" in p for p in got):
        failures.append("a floored header VA must be reported, and not fatal")
    if not completeness_problems({}, {}, floor={0xbbb60: "known"}):
        failures.append("a stale floor entry was not detected")
    if any("FATAL" in p for p in completeness_problems(
            header_va, {"func": {0xbbb60}}, floor={})):
        failures.append("a header VA already carried was wrongly fatal")
    if completeness_problems({"DATA": {0x298b20: ["include/Game/hero.h:916"]}},
                             {"data": set()}, floor={}):
        failures.append("a header DATA site was wrongly reported as lost")
    if not any("FATAL" in p for p in completeness_problems(
            {"DATA": {0x298b20: ["include/Game/hero.h:916", "src/Game/hero.cpp:12"]}},
            {"data": set()}, floor={})):
        failures.append("a src DATA site was excused by a header twin")

    # 6. pooled agreement - the fact the model's coalesce rests on
    agree = {("DATA_COMPGEN", 0x260000): {
        "advmgr": ("x", '"%s %s"', "advmgr.cpp:1"),
        "events": ("x", '"%s %s"', "events.cpp:2")}}
    if pooled_agreement_problems(agree):
        failures.append("agreeing pooled claims were reported")
    clash = {("DATA_COMPGEN", 0x260000): {
        "advmgr": ("x", '"%s %s"', "advmgr.cpp:1"),
        "events": ("x", '"%d %d"', "events.cpp:2")}}
    if not any("FATAL" in p for p in pooled_agreement_problems(clash)):
        failures.append("two values on one pooled address not detected")
    renamed = {("DATA_COMPGEN", 0x260000): {
        "advmgr": ("x", '"%s %s"', "advmgr.cpp:1"),
        "events": ("y", '"%s %s"', "events.cpp:2")}}
    got = pooled_agreement_problems(renamed)
    if not got or any("FATAL" in p for p in got):
        failures.append("a pooled rename must be reported, and not fatal")
    return failures


def _census_functions():
    from homm3.retail_labels import censuses
    return censuses.functions()


def main(argv=None) -> int:
    import argparse
    ap = argparse.ArgumentParser(
        prog="homm3 labels", description=__doc__,
        formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--unit", action="append",
                    help="extract one unit (repeatable)")
    ap.add_argument("--all", action="store_true",
                    help="extract every src/ unit")
    ap.add_argument("-j", "--jobs", type=int, default=None,
                    help="clang probe parallelism (default: cpu count)")
    ap.add_argument("--selftest", action="store_true",
                    help="run the completeness gate's negative control "
                         "and exit")
    a = ap.parse_args(argv)
    if a.selftest:
        broken = selftest()
        for line in broken:
            print(f"SELFTEST BROKEN: {line}", file=sys.stderr)
        print("selftest OK" if not broken else "selftest FAILED")
        return 2 if broken else 0
    if not a.unit and not a.all:
        ap.error("pick --unit U or --all")
    return extract(a.unit if not a.all else None, a.jobs)


def extract(only_units=None, jobs=None) -> int:
    from homm3.model import carrier_policy
    from homm3.match.status import load_baseline
    from homm3.manifest import header_comparisons
    policy = carrier_policy(load_baseline(), reviewed=header_comparisons())
    changed, pruned, problems = run(only_units, jobs, policy=policy)
    from homm3.core import paths as image_paths
    # The completeness gate judges the game tree (every src/ file a unit,
    # every header claim parsed); another image's claim space is its own.
    if only_units is None and image_paths.is_game():
        # The gate proves it can fail before it judges the tree.
        broken = selftest()
        if broken:
            problems = problems + [f"(FATAL) completeness SELFTEST BROKEN: {b}"
                                   for b in broken]
        else:
            problems = problems + check_completeness()
    fatal = [p for p in problems if "FATAL" in p]
    for problem in problems:
        print(f"[labels] {problem}", file=sys.stderr)
    if fatal:
        print(f"[labels] {len(fatal)} fatal label gate problem(s)", file=sys.stderr)
        return 1
    print(f"[labels] {len(changed)} fragment(s) changed"
          + (f", {len(pruned)} pruned" if pruned else "")
          + f" -> {FRAGMENTS.relative_to(common.HOMM3_DIR)}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
