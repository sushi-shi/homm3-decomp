"""Gruntz DATA extraction with HoMM3 annotations and the manifest's VC6 ABI.

The source declaration supplies the extent, linkage and identity. No gap to
the next label and no equal retail payload supplies a missing declaration.
Objects are used later by the manifest to establish emission and topology.
"""
from __future__ import annotations

from pathlib import Path
import re
import hashlib
import json
import os
import tempfile

from homm3.core import clang, msvc_names
from homm3.core.images import path as _image_path


def error_bodies(tu, path, diagnostics):
    """Locate errors wholly inside source function bodies, or reject the TU.

    Returns the (start, end) source offsets of every body of `path` holding
    one of `diagnostics` (the TU's errors), or None when some error lies
    outside every body: header, signature and file-scope errors can
    invalidate types everywhere. An error inside an unrelated body does not
    invalidate a clean function's explicit local array type. Never recover
    declarations from that bad body (`in_bodies`). Shared by the DATA label
    extraction and the layout harvest (`verify.layout`); parse with
    `-ferror-limit=0`, or errors past the limit go unattributed.
    """
    import clang.cindex as cx

    callable_kinds = {cx.CursorKind.FUNCTION_DECL, cx.CursorKind.CXX_METHOD,
                      cx.CursorKind.CONSTRUCTOR, cx.CursorKind.DESTRUCTOR,
                      cx.CursorKind.CONVERSION_FUNCTION, cx.CursorKind.FUNCTION_TEMPLATE}
    bodies = []
    pending = list(tu.cursor.get_children())
    while pending:
        cursor = pending.pop()
        if not cursor.location.file or Path(cursor.location.file.name).resolve() != path:
            continue
        children = list(cursor.get_children())
        pending.extend(children)
        if cursor.kind in callable_kinds:
            bodies.extend((c.extent.start.offset, c.extent.end.offset)
                          for c in children if c.kind == cx.CursorKind.COMPOUND_STMT)
    bad = set()
    for diagnostic in diagnostics:
        location = diagnostic.location
        if not location.file:
            return None
        if Path(location.file.name).resolve() != path:
            # VC6 accepts implicit operand sizes in the RAD SDK's inline
            # assembly. Clang drops the invalid asm statement and reports
            # its enclosing compound statement. Its diagnostic concerns
            # instruction encoding alone, so unrelated DATA types survive.
            if (diagnostic.spelling.startswith("ambiguous operand size for instruction '")
                    and cx.Cursor.from_location(tu, location).kind == cx.CursorKind.COMPOUND_STMT):
                continue
            return None
        owners = [(start, end) for start, end in bodies
                  if start <= location.offset < end]
        if not owners:
            return None
        bad.update(owners)
    return bad


def in_bodies(offset: int, bodies) -> bool:
    """Whether source `offset` lies inside one of `error_bodies`' bodies."""
    return any(start <= offset < end for start, end in bodies or ())


def internal_linkage(cursor) -> bool:
    """Whether cl gives the object `cursor` declares internal linkage, the
    `_`-prefixed name of `msvc_names.data(internal=True)`.

    libclang reports no linkage for every function-local static. C++ makes
    the static of an externally visible inline function, in-class method or
    template one object program-wide, so cl gives it an external symbol
    under its plain name (objecttype.obj's
    `?imageCache@?1??_getAImageInfo@TObjectType@@...`, retail 0x6aba80,
    a communal .bss object); the static of any other function is TU-local
    (`_?emptyImageName@?1??getImageName@TObjectType@@...`, storage class
    static). Clang applies the same rule (LinkageComputer::getLVForLocalDecl):
    the outermost enclosing function decides, through its own linkage.
    """
    import ctypes

    import clang.cindex as cx

    if cursor.linkage == cx.LinkageKind.EXTERNAL:
        return False
    functions = {cx.CursorKind.FUNCTION_DECL, cx.CursorKind.CXX_METHOD,
                 cx.CursorKind.CONSTRUCTOR, cx.CursorKind.DESTRUCTOR,
                 cx.CursorKind.CONVERSION_FUNCTION, cx.CursorKind.FUNCTION_TEMPLATE}
    templates = {cx.CursorKind.FUNCTION_TEMPLATE, cx.CursorKind.CLASS_TEMPLATE,
                 cx.CursorKind.CLASS_TEMPLATE_PARTIAL_SPECIALIZATION}
    owner, templated = None, False
    parent = cursor.semantic_parent
    while parent is not None and parent.kind != cx.CursorKind.TRANSLATION_UNIT:
        if parent.kind in functions:
            owner, templated = parent, False   # the outermost one decides
        templated |= parent.kind in templates
        parent = parent.semantic_parent
    if owner is None or cursor.storage_class != cx.StorageClass.STATIC:
        return True
    inlined = cx.conf.lib.clang_Cursor_isFunctionInlined
    inlined.argtypes, inlined.restype = [cx.Cursor], ctypes.c_uint
    return not ((inlined(owner) or templated)
                and owner.linkage == cx.LinkageKind.EXTERNAL)


#: clang's spelling of an anonymous namespace: a hash of the declaring
#: file's path, so it differs between checkouts
CLANG_ANONYMOUS_NAMESPACE = re.compile(r"\?A0x[0-9A-Fa-f]+@")


def own_anonymous_namespace(cursor, name: str, unit: str) -> str:
    """`name` with clang's anonymous namespace respelled as the project's
    canonical identity when the namespace is first declared in the source
    `cursor` is in.

    VC6 names an anonymous namespace after the file of its first
    declaration (`?%<path><n>@`), and every join compares the
    path-derived identity `compare.canonicalize.normalize_anon_ns_name`
    gives it (`?A0x<sha256 of src/...>@`, or the scope a reviewed retail
    path supplies). That identity needs no object: a tree that has not
    compiled the unit, or a TU clang rejects in part, still spells the
    label as config/retail/reloc-aliases.tsv does. A namespace first opened
    in a header keeps clang's spelling for the object bridge
    (`model.data_spelling`) to resolve."""
    import clang.cindex as cx

    if not CLANG_ANONYMOUS_NAMESPACE.search(name):
        return name
    parent = cursor.semantic_parent
    while parent is not None and not (parent.kind == cx.CursorKind.NAMESPACE
                                      and not parent.spelling):
        parent = parent.semantic_parent
    first = parent.canonical.location.file if parent is not None else None
    if (first is None or cursor.location.file is None
            or Path(first.name).resolve() != Path(cursor.location.file.name).resolve()):
        return name
    from homm3.compare.canonicalize import normalize_anon_ns_name
    # the number VC6 appends is volatile; every spelling below drops it
    scope = f"?%{Path(first.name).resolve().as_posix()}1@"
    canonical = normalize_anon_ns_name(scope, unit)
    if canonical == scope:
        return name                     # not a repository source
    return CLANG_ANONYMOUS_NAMESPACE.sub(lambda _match: canonical, name)


def label_name(cursor, ranks: dict[int, int], compiler: str, unit: str) -> str:
    """cl's own spelling of the object a source VAR_DECL defines: the DATA
    label, and the key the layout harvest (`verify.layout`) files it under.
    `ranks` is `static_local_ranks` of its TU, `compiler` and `unit` its
    unit's."""
    import clang.cindex as cx

    internal = internal_linkage(cursor)
    parent = cursor.semantic_parent
    if (cursor.canonical.storage_class == cx.StorageClass.STATIC
            and parent is not None and parent.kind == cx.CursorKind.NAMESPACE):
        name = msvc_names.namespace_static(cursor.spelling)
    else:
        name = msvc_names.data(cursor.mangled_name, decorated=True, internal=internal,
                               rank=ranks.get(cursor.location.offset))
        name = own_anonymous_namespace(cursor, name, unit)
    if compiler == 'msvc5.0':
        name = msvc_names.vc5_data(name, internal=internal)
    return name


def static_local_ranks(tu, path: Path) -> dict[int, int]:
    """{source offset: declaration rank} of the function-local statics `path`
    defines: the rank among the same-named statics of the same function, in
    declaration order (`msvc_names.DECL_RANK`). Clang's code generator numbers
    them so (`?1?`, `?2?`); libclang's cursor mangling writes `?1?` for each,
    so the rank is counted here."""
    import clang.cindex as cx

    functions = {cx.CursorKind.FUNCTION_DECL, cx.CursorKind.CXX_METHOD,
                 cx.CursorKind.CONSTRUCTOR, cx.CursorKind.DESTRUCTOR,
                 cx.CursorKind.CONVERSION_FUNCTION, cx.CursorKind.FUNCTION_TEMPLATE}
    path = Path(path).resolve()
    groups: dict[tuple[str, str], list[int]] = {}
    pending = list(tu.cursor.get_children())
    while pending:
        cursor = pending.pop()
        if not cursor.location.file or Path(cursor.location.file.name).resolve() != path:
            continue
        pending.extend(cursor.get_children())
        if cursor.kind != cx.CursorKind.VAR_DECL or cursor.storage_class != cx.StorageClass.STATIC:
            continue
        parent = cursor.semantic_parent
        if parent is None or parent.kind not in functions:
            continue
        groups.setdefault((parent.get_usr(), cursor.spelling), []).append(
            cursor.location.offset)
    return {offset: rank for offsets in groups.values()
            for rank, offset in enumerate(sorted(offsets), 1)}


def _declarations(path: Path, profiles, *, bodies=False, reached=None):
    import clang.cindex as cx

    path = path.resolve()
    tu = clang.parse_source(
        cx.Index.create(), path, [*profiles.for_source(path), '-ferror-limit=0'],
        options=0 if bodies else cx.TranslationUnit.PARSE_SKIP_FUNCTION_BODIES)
    if reached is not None:
        # Every file this parse read, so its cache entry tracks exactly them.
        reached.update(inclusion.include.name for inclusion in tu.get_includes())
    diagnostics = [d for d in tu.diagnostics if d.severity >= cx.Diagnostic.Error]
    errors = [str(d) for d in diagnostics]
    bad_bodies = error_bodies(tu, path, diagnostics) if bodies else None
    if errors and (not bodies or bad_bodies is None):
        return {}, errors
    facts = {}
    relative = path.relative_to(profiles.project.root).as_posix()
    unit = (getattr(profiles, 'by_source', {}).get(relative) or {}).get('unit', path.stem)
    source = path.read_bytes()
    ranks = static_local_ranks(tu, path) if bodies else {}
    pending = list(tu.cursor.get_children())
    while pending:
        cursor = pending.pop()
        if not cursor.location.file or Path(cursor.location.file.name).resolve() != path:
            continue
        pending.extend(cursor.get_children())
        if cursor.kind != cx.CursorKind.VAR_DECL or not cursor.location.file:
            continue
        if in_bodies(cursor.location.offset, bad_bodies):
            continue
        annotations = [child.spelling for child in cursor.get_children()
                       if child.kind == cx.CursorKind.ANNOTATE_ATTR]
        addresses = [int(match[1], 16) - profiles.project.image.image_base
                     for text in annotations
                     if (match := re.fullmatch(r'data:(0x[0-9a-fA-F]+)', text))]
        if not addresses and not cursor.is_definition():
            # Clang drops annotate on an extern redeclaration after a header
            # definition ("attribute declaration must precede definition").
            # Its typed VAR_DECL still owns the DATA invocation. Read only
            # its leading source range, never nearby text/comments. Clang's
            # token iterator starts at the macro definition in this case.
            spelling = source[cursor.extent.start.offset:cursor.extent.end.offset]
            match = re.match(rb'DATA\s*\(\s*(0x[0-9a-fA-F]+)\s*\)', spelling)
            if match:
                addresses = [int(match[1], 16) - profiles.project.image.image_base]
        if not addresses:
            continue
        ty = cursor.type.get_canonical()
        # A stored reference occupies a pointer, not sizeof(referred object).
        size = (4 if ty.kind in (cx.TypeKind.LVALUEREFERENCE,
                                 cx.TypeKind.RVALUEREFERENCE) else ty.get_size())
        if size < 0 and not cursor.is_definition():
            size = 0
        if size < 0 or not cursor.mangled_name:
            errors.append(f'{cursor.location}: DATA declaration has no complete type/name')
            continue
        internal = internal_linkage(cursor)
        name = label_name(cursor, ranks, profiles.compiler_for_source(path), unit)
        # A source annotation can redeclare an object whose actual definition
        # is in an included header. That is a definition in this TU, unlike
        # a bare extern whose storage lives in an unauthored compiland.
        definition = cursor.get_definition()
        # C: a file-scope object declared without `extern` and without an
        # initializer is a tentative definition (C89 3.7.2). It owns the
        # storage (Victor's COMMON globals and .bss locks), but Clang reports
        # no definition for it.
        tentative = (path.suffix.lower() == '.c'
                     and cursor.storage_class != cx.StorageClass.EXTERN
                     and cursor.semantic_parent.kind == cx.CursorKind.TRANSLATION_UNIT)
        fact = dict(name=name, size=size, type=cursor.type.spelling,
                    defined=tentative or (definition is not None
                                          and definition.is_definition()),
                    internal=internal,
                    source=f'{path.relative_to(profiles.project.root)}:{cursor.location.line}')
        for address in addresses:
            prior = facts.get(address)
            if prior is not None and any(prior[k] != fact[k] for k in ('name', 'size', 'type')):
                errors.append(f'{cursor.location}: conflicting DATA declarations at {address:#x}')
            else:
                fact['defined'] |= bool(prior and prior['defined'])
                facts[address] = dict(fact)
    return facts, errors


def _uncached_declarations(path: Path, profiles, reached=None):
    facts, errors = _declarations(path, profiles, reached=reached)
    if errors:
        return facts, errors
    requested = {int(m[1], 16) - profiles.project.image.image_base
                 for m in re.finditer(r'\bDATA\s*\(\s*(0x[0-9a-fA-F]+)\s*\)',
                                      path.read_text())}
    if requested - facts.keys():
        local, local_errors = _declarations(path, profiles, bodies=True, reached=reached)
        facts.update(local)
        errors.extend(local_errors)
    return facts, errors


def data_rows(rows):
    """The fragment rows `enrich` attaches declaration facts to."""
    return [r for r in rows if r['kind'] == 'data' and r['channel'] == 'src-DATA']


def enrich(path, rows, profiles):
    """Attach typed facts to the existing source fragment, without a ledger."""
    data_rows_ = data_rows(rows)
    if not data_rows_:
        return []
    facts, errors = declarations(path, profiles)
    for row in data_rows_:
        fact = facts.get(row['rva'])
        if fact is None:
            errors.append(f'{path.name}: DATA({row["rva"]:#x}) has no typed declaration')
            continue
        row.update(size=fact['size'], joined=fact['name'],
                   type=fact['type'], defined='1' if fact['defined'] else '0',
                   source=fact['source'], internal='1' if fact['internal'] else '0')
    return errors


def _content_hash(profiles, file: str) -> str | None:
    """Command-scoped content hash of one dependency (None when unreadable)."""
    hashes = getattr(profiles, '_data_dependency_hashes', None)
    if hashes is None:
        hashes = profiles._data_dependency_hashes = {}
    if file not in hashes:
        try:
            hashes[file] = hashlib.sha256(Path(file).read_bytes()).hexdigest()
        except OSError:
            hashes[file] = None
    return hashes[file]


def _shared_fingerprint(profiles) -> str:
    root = profiles.project.root
    shared = getattr(profiles, '_data_fingerprint', None)
    if shared is None:
        digest = hashlib.sha256(Path(__file__).read_bytes() + Path(msvc_names.__file__).read_bytes())
        digest.update(b'dependency-scoped\0')
        units = root / _image_path('config/units.toml')
        if units.is_file():
            digest.update(str(units.relative_to(root)).encode())
            digest.update(units.read_bytes())
        for directory in ('include', 'vendor', _image_path('build/gen/msvc-include')):
            for file in sorted(p for p in (root / directory).rglob('*') if p.is_file()):
                digest.update(str(file.relative_to(root)).encode())
                if directory.startswith('build/'):
                    digest.update(file.read_bytes())
        shared = digest.hexdigest()
        profiles._data_fingerprint = shared
    return shared


def _lookup(path: Path, profiles):
    """(cache file, fingerprint, cached (facts, errors) or None)."""
    fingerprint = hashlib.sha256((_shared_fingerprint(profiles)
                                  + repr(profiles.for_source(path))).encode()
                                 + path.read_bytes()).hexdigest()
    cache = profiles.project.root / 'build/cache/data-declarations' / (path.stem + '.json')
    try:
        saved = json.loads(cache.read_text())
        if (saved['fingerprint'] == fingerprint and not _incomplete(saved['errors'])
                and all(digest is not None and _content_hash(profiles, file) == digest
                        for file, digest in saved['dependencies'].items())):
            return cache, fingerprint, ({int(k): v for k, v in saved['facts'].items()},
                                        saved['errors'])
    except (OSError, ValueError, KeyError, TypeError, AttributeError):
        pass
    return cache, fingerprint, None


def _incomplete(errors) -> bool:
    """A fatal diagnostic ("'x.h' file not found") stopped the parse early.

    It describes the parse's environment (a header mirror being rebuilt by
    a concurrent tool), not the source, so its result is returned but never
    cached: a stored one would hide every DATA name of the TU until the TU
    or a header it read changed."""
    return any(': fatal error: ' in error for error in errors)


def _store(cache: Path, fingerprint: str, profiles, reached, facts, errors) -> None:
    if _incomplete(errors):
        return
    dependencies = {file: _content_hash(profiles, file) for file in sorted(reached)}
    cache.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile(mode='w', dir=cache.parent, delete=False) as f:
        json.dump(dict(fingerprint=fingerprint, dependencies=dependencies,
                       facts=facts, errors=errors), f)
        temporary = f.name
    os.replace(temporary, cache)


def declarations(path: Path, profiles):
    """Cache a parse by source, profile, implementation and dependency contents.

    Each entry records the content of every file its parse read, so a header
    edit reparses only the TUs that include it. The shared key holds the
    implementation, units.toml, the mirrored standard headers and the NAMES
    of all project/vendor headers: adding or removing one can change include
    resolution, so it reparses every TU. Profiles is command-scoped, so its
    shared digest and dependency hashes are safe to reuse between that
    command's concurrent TU parses. Errors are cached too, except fatal ones
    (see `_incomplete`).
    """
    cache, fingerprint, hit = _lookup(path, profiles)
    if hit is not None:
        return hit
    reached = set()
    facts, errors = _uncached_declarations(path, profiles, reached)
    _store(cache, fingerprint, profiles, reached, facts, errors)
    return facts, errors


_PRIME_PROFILES = None


def _prime_one(path_text: str):
    reached = set()
    facts, errors = _uncached_declarations(Path(path_text), _PRIME_PROFILES, reached)
    return facts, errors, sorted(reached)


def prime(paths, profiles, jobs: int | None = None) -> int:
    """Parse the stale entries among `paths` in forked worker processes.

    The cursor walk is Python-bound, so concurrent threads serialize on the
    GIL. Workers inherit these profiles and the parent writes exactly the
    entries `declarations` would. Returns the number of entries refreshed.
    """
    global _PRIME_PROFILES
    stale = []
    for path in paths:
        cache, fingerprint, hit = _lookup(path, profiles)
        if hit is None:
            stale.append((path, cache, fingerprint))
    workers = min(jobs or min(8, os.cpu_count() or 1), len(stale))
    if workers < 2:
        return 0  # a single parse gains nothing from a worker
    import multiprocessing
    from concurrent.futures import ProcessPoolExecutor
    _PRIME_PROFILES = profiles
    try:
        with ProcessPoolExecutor(max_workers=workers,
                                 mp_context=multiprocessing.get_context('fork')) as pool:
            parsed = list(pool.map(_prime_one, [str(path) for path, _c, _f in stale]))
    finally:
        _PRIME_PROFILES = None
    for (_path, cache, fingerprint), (facts, errors, reached) in zip(stale, parsed):
        _store(cache, fingerprint, profiles, reached, facts, errors)
    return len(stale)
