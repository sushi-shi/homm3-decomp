/* va.h - the annotation contract, v2 (port plan P0.2; homm2-decomp
 * vocabulary adopted per the delink lessons, decision log 2026-08-04).
 *
 * Two arms. Under clang (analysis/clangd only) VA, DC_ADDRESS, DC_LOC, MAC_ADDRESS and DATA
 * become real annotate attributes so libclang can read them off the AST;
 * under VC6 and CodeWarrior (the matching compilers) every macro expands to
 * nothing - EXCEPT DATA_COMPGEN, which expands to its value argument in BOTH
 * arms so it can wrap an expression in place. Nothing here may perturb
 * codegen.
 *
 * Windows addresses are ABSOLUTE VAs (image base 0x400000) in source; every
 * generated artifact uses rvas (the scanners subtract the base and fail
 * on addresses below it). Mac addresses are code-section offsets in both.
 * Dreamcast addresses are .text-relative offsets, never loaded addresses.
 *
 *   VA(addr, size)                 function definition matched to the
 *                                  pinned retail image at addr/size
 *   VA_AT(image, addr, size)       where a shared source's definition
 *                                  sits in another pinned image (`image`
 *                                  is its config/project.toml key, e.g.
 *                                  h3maped): a body that image compiles
 *                                  differently, or one only it keeps (the
 *                                  game's /OPT:REF drops it). Each image
 *                                  reads only its own claims; a definition
 *                                  claimed only for another image is not
 *                                  an unclaimed game function
 *   VA_COMPGEN_AT(image, addr, size, kind, owner)
 *                                  a shared source's VA_COMPGEN in another
 *                                  pinned image, read only by that image
 *                                  (a static destructor or template
 *                                  instance its placement cannot name)
 *   VA_COMPGEN(addr, size, kind, owner)
 *                                  compiler-generated function with no
 *                                  source definition to sit on; kind is
 *                                  STATIC_INIT_DISPATCH / STATIC_ATEXIT /
 *                                  STATIC_DTOR / STATIC_CTOR /
 *                                  CLASS_DTOR / VBASE_DTOR /
 *                                  CLASS_NONCOPY_CTOR (explicitly excludes
 *                                  the copy overload; CLASS_CTOR is generic) /
 *                                  DEFAULT_CTOR_CLOSURE /
 *                                  VECTOR_DELETING_DTOR / VECTOR_DTOR /
 *                                  VECTOR_* / BITSET_* / TREE_* / MAP_* / STD_* /
 *                                  BASIC_STRING_* / OSTREAM_* /
 *                                  INSERTION_SORT_1 /
 *                                  BITSET_AND_ASSIGN / BITSET_OR /
 *                                  IMPLICIT_COPY_CTOR /
 *                                  IMPLICIT_COPY_ASSIGN / IMPLICIT_DTOR /
 *                                  RUNTIME_CLASS_GETTER (the GetRuntimeClass
 *                                  that MFC's IMPLEMENT_DYNAMIC and
 *                                  IMPLEMENT_DYNCREATE define);
 *                                  owner names the
 *                                  global, class, vector element, or
 *                                  specialization token that causes it;
 *                                  direct-symbol kinds only claim a named
 *                                  COFF symbol VC6 already emitted
 *   DC_ADDRESS(offset, size)       function in the pinned Dreamcast NB11
 *                                  symbols: .text offset and procedure size.
 *                                  Verified against embedded debug symbols;
 *                                  not a Windows address or byte-match claim.
 *                                  Repeat for retained template emissions.
 *   DC_LOC(line, size)                the Dreamcast function's source position:
 *                                  `line` is its procedure boundary line in
 *                                  its owning source file (the first line row
 *                                  at the procedure's address), `size` is the
 *                                  last line that file records inside the
 *                                  procedure minus `line`, plus one. Decimal.
 *                                  An observed span, not the function's exact
 *                                  length (docs/matching/dc-line-tables.md).
 *                                  A trailing comment names the owning file
 *                                  when it is not the file the claim is in.
 *                                  Written by `homm3 loc --write` as the
 *                                  claim block's LAST line, directly above
 *                                  the definition (one per distinct position
 *                                  of the block's DC_ADDRESS claims);
 *                                  evidence only, never an address or target
 *   MAC_ADDRESS(offset, size)      the same function's body in the pinned
 *                                  Classic Mac PEF: start and extent relative
 *                                  to its single code section (section 0),
 *                                  never a file offset or loaded address.
 *                                  Functions only - data keeps its reviewed
 *                                  Mac inventories. Written after DC_ADDRESS
 *                                  and VA when present, one macro per line
 *                                  directly above the function definition
 *   MAC_COMPGEN_ADDRESS(offset, size, kind, owner)
 *                                  compiler-generated Mac body; below the
 *                                  VA_COMPGEN it pairs with, same kind/owner
 *   OD_ADDRESS(addr, size)         the function's body in the unoptimized
 *                                  SoD 3.1 game (`homm3 odbuild`), whose
 *                                  debug link keeps the library bodies
 *                                  Complete drops; a byte target for
 *                                  `homm3 odbuild claims`, evidence for the
 *                                  Windows images. Written after VA_AT
 * Address blocks use VA, DC_ADDRESS, MAC_ADDRESS, VA_AT, OD_ADDRESS order,
 * then DC_LOC last,
 * one macro per line.
 * Leave a blank line before the block's evidence comments (or its first
 * macro when there are no comments), keeping comments attached to the block.
 *
 *   DATA(addr)                     owning global datum definition, or the
 *                                  canonical extern when its defining TU
 *                                  is not authored; externs identify storage
 *                                  and do not claim an initializer match
 *   DATA_COMPGEN(addr, name, value)
 *                                  anonymous compiler-generated allocation
 *                                  (string literal / float pool entry);
 *                                  name is a stable semantic identifier,
 *                                  never a compiler counter
 *   DATA_COMPGEN_GUARD(addr, name, owner)
 *                                  VC6 compiler-emitted local-static guard byte
 *   HOMM3_RELEASE_VERIFY(expr)      release-form invariant carrier; the
 *                                  expression is evaluated, like VERIFY, and
 *                                  must be supported by source-shape evidence
 *   MEMSET(dest, value, bytes, i)   counted fill retained for retail codegen;
 *                                  searchable candidate for a future memset
 *   MEMCPY(dest, src, bytes, i)     counted copy retained for retail codegen;
 *                                  searchable candidate for a future memcpy
 *   MEMSET_LOCAL(dest, value, bytes, count, i)
 *                                  counted fill whose index declaration and
 *                                  source bound must remain inside the loop
 *   OVERRIDE                       `override` under clang, nothing under VC6
 *   SIZE(type, bytes)              struct-size assertion (clang arm only)
 */
#ifndef HOMM3_VA_H
#define HOMM3_VA_H

// The source inventory selects VC6 project branches but still needs these
// annotations. HOMM3_SOURCE_OWNERSHIP is set only by that analysis tool.
#if defined(__clang__) || defined(HOMM3_SOURCE_OWNERSHIP)

#define VA(addr, size) __attribute__((annotate("va:" #addr " size:" #size)))
#define VA_AT(image, addr, size) \
    __attribute__((annotate("va_at:" #image " " #addr " size:" #size)))
#define VA_COMPGEN(addr, size, kind, owner)
#define VA_COMPGEN_AT(image, addr, size, kind, owner)
#define DC_ADDRESS(offset, size) \
    __attribute__((annotate("dc:" #offset " size:" #size)))
#define DC_LOC(line, size) \
    __attribute__((annotate("loc:" #line " size:" #size)))
#define MAC_ADDRESS(offset, size) \
    __attribute__((annotate("mac:" #offset " size:" #size)))
#define MAC_COMPGEN_ADDRESS(offset, size, kind, owner)
#define OD_ADDRESS(addr, size)
#define DATA(addr) __attribute__((annotate("data:" #addr)))
#define DATA_COMPGEN(addr, name, value) value
#define DATA_COMPGEN_GUARD(addr, name, owner)
#define HOMM3_RELEASE_VERIFY(expression) static_cast<void>(expression)
#define OVERRIDE override
#define SIZE(type, bytes) \
    static_assert(sizeof(type) == (bytes), "sizeof(" #type ") != " #bytes)

#else

#define VA(addr, size)
#define VA_AT(image, addr, size)
#define VA_COMPGEN(addr, size, kind, owner)
#define VA_COMPGEN_AT(image, addr, size, kind, owner)
#define DC_ADDRESS(offset, size)
#define DC_LOC(line, size)
#define MAC_ADDRESS(offset, size)
#define MAC_COMPGEN_ADDRESS(offset, size, kind, owner)
#define OD_ADDRESS(addr, size)
#define DATA(addr)
#define DATA_COMPGEN(addr, name, value) value
#define DATA_COMPGEN_GUARD(addr, name, owner)
#define HOMM3_RELEASE_VERIFY(expression) static_cast<void>(expression)
#define OVERRIDE

#define SIZE(type, bytes)

#endif

// These intentionally expand to the authored counted loops.  The caller owns
// the index variable so its type, scope and register lifetime remain visible
// to the matching compiler.  The byte-count argument mirrors the CRT calls
// that can replace these markers after exact matching is no longer required.
#define MEMSET(destination, value, byteCount, index)                         \
    for (index = 0;                                                         \
         index < static_cast<int>((byteCount) / sizeof((destination)[0]));  \
         ++index)                                                           \
        (destination)[index] = (value)

#define MEMCPY(destination, source, byteCount, index)                        \
    for (index = 0;                                                         \
         index < static_cast<int>((byteCount) / sizeof((destination)[0]));  \
         ++index)                                                           \
        (destination)[index] = (source)[index]

// Some inlined loops are sensitive to the local declaration and to the exact
// source spelling of a dynamic bound.  byteCount remains the eventual memset
// operand; elementCount reproduces the authored loop until that migration.
#define MEMSET_LOCAL(destination, value, byteCount, elementCount, index)     \
    for (int index = 0; index < elementCount; ++index) {                    \
        (destination)[index] = (value);                                     \
    }

#endif /* HOMM3_VA_H */
