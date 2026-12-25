"""Check canonical C++ definitions against Dreamcast CodeView source ownership.

Clang supplies declaration identities and physical definition locations only;
VC6 and the pinned retail image remain the code-generation authorities. In
particular, a retained COMDAT's link location does not own its source body.
"""
from __future__ import annotations

import argparse
from bisect import bisect_left
from collections import Counter, defaultdict
import csv
from dataclasses import asdict, dataclass, replace
import hashlib
import json
import os
from pathlib import Path
import re
import tempfile
import tomllib
from typing import TypedDict

from homm3.core import common, clang, msvc_names
from homm3 import manifest
from homm3.core.images import is_source as _is_source, path as _image_path

ROOT = common.HOMM3_DIR
InlineOrigin = tuple[int, int] | tuple[()]


@dataclass(frozen=True)
class Definition:
    file: str
    line: int
    offset: int
    end: int
    name: str
    signature: str
    parameters: int
    member: bool
    inline: bool
    va: int | None
    mangled: str
    origin_file: str = ""
    origin_line: int = 0
    dc_offset: str = ""
    argument_types: tuple[str, ...] = ()
    const: bool = False
    class_offset: int | None = None
    variadic: bool = False
    instance: str = ""
    # Extra retained specializations share this one physical source body.
    additional_instances: tuple[tuple[int, str, str], ...] = ()
    return_type: str = ""
    inline_origin: InlineOrigin = ()
    declaration_only_type: int = 0
    original_name: str = ""
    template: bool = False
    internal: bool = False
    source_owner: str = ""
    owner_include_offset: int | None = None
    # MAC_ADDRESS(offset, size) on this definition: its pinned-PEF code span.
    mac_offset: int | None = None
    mac_size: int | None = None
    # Clang-resolved declarator types for linkage identity only. Keep the
    # authored spellings above for source facts and Dreamcast comparison.
    canonical_argument_types: tuple[str, ...] = ()
    dc_addresses: tuple[tuple[int, int], ...] = ()
    # VA_AT(image, addr, size): where another pinned image keeps this body.
    va_at: tuple[tuple[str, int, int], ...] = ()
    # The nearest enclosing class template's parameter names (T for
    # TResourcePtr<T>::release), which CodeView spells as the instantiation.
    template_parameters: tuple[str, ...] = ()
    # `// @dc-unemitted-body: 0xTYPE loki:0xADDRESS mangled`: an out-of-line
    # body of a member the Dreamcast class record declares and never emits,
    # with the native symbol that evidences the definition.
    unemitted_body_type: int = 0
    unemitted_body_native: str = ""
    # OD_ADDRESS(addr, size) in the claim block: the body the unoptimized
    # Chinese SoD 3.1 game keeps (homm3 odbuild claims), native evidence
    # that the function was written.
    od_address: int | None = None


def claimed_only_elsewhere(definition: Definition) -> bool:
    """A body only another image keeps (VA_AT without VA): the game links
    it unreferenced and /OPT:REF drops it, so it is not an unclaimed game
    function."""
    return definition.va is None and not definition.additional_instances \
        and bool(definition.va_at)


def definition_owner(definition: Definition) -> str:
    return definition.source_owner or definition.file


def definition_order(definition: Definition):
    return (definition_owner(definition),
            definition.owner_include_offset if definition.owner_include_offset is not None else definition.offset,
            definition.offset if definition.source_owner else -1)


def fragment_owners(root: Path) -> dict[str, tuple[str, int]]:
    """Validate explicit source fragments at their canonical include positions.

    This changes source-file attribution only. The physical body, signature,
    duplicate-definition checks and ordering within the owner remain visible.
    """
    path = root / 'config/source/header-fragments.toml'
    if not path.is_file():
        return {}
    from homm3.retail_labels.source import mask_lexical_noise
    result = {}
    for row in tomllib.loads(path.read_text()).get('fragments', []):
        fragment, owner = row['fragment'], row['owner']
        for name, directory in ((fragment, 'include'),
                                (owner, 'src' if owner.startswith('src/') else 'include')):
            location = root / name
            if (not name.startswith(directory + '/') or not location.is_file()
                    or not location.resolve().is_relative_to((root / directory).resolve())
                    or (directory == 'src' and not name.endswith('.cpp'))):
                raise ValueError(f'invalid source fragment path {name!r}')
        if fragment == owner or fragment in result or not row['evidence'].strip():
            raise ValueError(f'duplicate or unproven source fragment {fragment!r}')
        text = (root / owner).read_text()
        masked = mask_lexical_noise(text)
        sites = []
        for match in re.finditer(r'^\s*#\s*include\s+"([^"\n]+)"', text, re.MULTILINE):
            at = text.index('#', match.start(), match.end())
            if (masked[at] == '#' and
                    (root / owner).parent.joinpath(match.group(1)).resolve() == (root / fragment).resolve()):
                sites.append(at)
        if len(sites) != 1:
            raise ValueError(f'{fragment}: expected one literal include in source owner {owner}')
        result[fragment] = (owner, sites[0])
    if any(owner in result for owner, _ in result.values()):
        raise ValueError('nested source fragment owners are unsupported')
    return result


@dataclass(frozen=True)
class Origin:
    file: str
    name: str
    line: int
    parameters: int
    module: str
    offset: str
    argument_types: tuple[str, ...] | None = None
    const: bool = False
    generated: bool = False
    declaration_only: bool = False
    type_index: int = 0
    return_type: str = ""


def tree_file(path: str, root: Path | None = None) -> str:
    """The tree file `path` as Dreamcast's one source directory names it.

    A file whose claims are the game's is its file name, in whichever
    project folder it stands (`src/Game/hero.cpp`, `include/Editor/rmg.h`,
    `vendor/victor-4.11/victor.cpp`): Dreamcast's `E:\\gamedcs\\` is flat.
    Another image's own file keeps its directory (`Editor/hero.h`), which no
    Dreamcast file has, so it never takes a game file's row."""
    from homm3.core import images
    root = ROOT if root is None else root
    if images.owner(root / path, root) == images.DEFAULT_IMAGE:
        return path.rsplit('/', 1)[-1].lower()
    return path.split('/', 1)[-1].lower()


def source_file(path: str) -> str:
    """Keep relative source subdirectories; ignore DOS drive/case differences."""
    name = re.sub('/+', '/', path.replace('\\', '/')).lower()
    if '/gamedcs/' in name:
        return name.split('/gamedcs/', 1)[1]
    return name


def read_dc(root: Path = ROOT, *, include_declarations: bool = False, project=None) -> list[Origin]:
    """Read procedure locations, optionally adding unlocated field-list identities.

    Location-only consumers such as the local-class cleanliness metric must
    not turn an un-emitted declaration into evidence for a source file.
    """
    from homm3.core import inputs
    from homm3.core.nb11_types import Types
    from homm3.core.project import Project
    project = project or Project(root)
    root = project.root
    symbols = inputs.dreamcast_symbols(project)
    types = Types.from_symbols(symbols)
    generated = generated_members(types)
    origins = []
    from homm3.analysis.dc_extract import corpus_rows
    rows, _variables = corpus_rows(symbols)
    for r in rows:
        proc = symbols.procedures.get(int(r['offset'], 16))
        function = types.get(proc.type_index) if proc else {}
        arguments = None
        const = False
        if function.get('kind') == 'function':
            arguments = tuple('...' if t == 0 else types.declaration(t) for t in
                              types.get(function['arguments']).get('types', []))
            this = types.get(function.get('this', 0))
            if this['kind'] == 'pointer':
                const = 'const' in types.get(this['target']).get('qualifiers', [])
        origins.append(Origin(source_file(r['file']), r['name'], int(r['line'] or 0),
                              int(r['params'] or 0), r['module'], r['offset'],
                              arguments, const, bool(proc and
                                  (family_name(proc.name), proc.type_index) in generated),
                              return_type=(types.declaration(function['returns'])
                                           if 'returns' in function else '')))
    if include_declarations:
        origins.extend(declaration_origins(types, origins))
    return origins


def member_records(types):
    """Enumerate named field-list methods, including LF_METHODLIST overloads."""
    for index in types.records:
        cls = types.get(index)
        if cls.get('kind') not in {'class', 'struct', 'union'} or cls.get('forward'):
            continue
        for field in types.fields(cls['fields']):
            methods = ([field] if field['kind'] == 'method' else
                       types.get(field['type']).get('entries', [])
                       if field['kind'] == 'overloads' else [])
            for method in methods:
                yield cls['name'] + '::' + field['name'], method


def declaration_origins(types, procedures: list[Origin]) -> list[Origin]:
    """Keep un-emitted member identities without inventing a body location.

    Field lists prove declarations and compgenx, but their member sequence is
    not a definition line table. In particular, the smart-pointer copy and
    pointer constructors are distinct even though only the latter have a
    procedure record. An absent body cannot inherit another overload's line.
    """
    seen = {(family_name(o.name), o.argument_types, o.const, o.generated)
            for o in procedures}
    result = []
    for name, method in member_records(types):
        function = types.get(method['type'])
        if function.get('kind') != 'function':
            continue
        arguments = tuple('...' if t == 0 else types.declaration(t) for t in
                          types.get(function['arguments']).get('types', []))
        this = types.get(function.get('this', 0))
        const = (this.get('kind') == 'pointer' and
                 'const' in types.get(this['target']).get('qualifiers', []))
        generated = bool(method.get('attributes', 0) & 0x100)
        key = (family_name(name), arguments, const, generated)
        if key in seen:
            continue
        seen.add(key)
        result.append(Origin('', name, 0, len(arguments), '', '', arguments,
                             const, generated, True, method['type'],
                             types.declaration(function['returns']) if 'returns' in function else ''))
    return result


def generated_members(types) -> set[tuple[str, int]]:
    """Read CV_fldattr_t.compgenx, never infer generation from line placement.

    Microsoft cvinfo.h defines bit 8 as a compiler-generated function that
    exists. Such a procedure's line can identify its emission/use site, not
    a written body. Keep both member name and function type: distinct methods
    with identical signatures can share an LF_MFUNCTION record.
    """
    result = set()
    for name, method in member_records(types):
        if method.get('attributes', 0) & 0x100:
            result.add((family_name(name), method['type']))
    return result


def family_name(name: str) -> str:
    """Template instances share one source definition, not one body count."""
    previous = None
    while previous != name:
        previous = name
        name = re.sub(r"(?<!operator)<[^<>]*>", "", name)
    return name


def procedure_name(name: str) -> str:
    """Compare ordinary operation spellings across the documented naming pass.

    Containing types and operators keep their identity. Case/underscore changes
    on an ordinary function do not waive signatures, source owners or order.
    """
    family = family_name(name)
    scope, separator, operation = family.rpartition('::')
    if operation.startswith(('operator', '~')) or (separator and operation == scope.rsplit('::', 1)[-1]):
        return family
    return scope + separator + operation.replace('_', '').lower()


def type_identity(name: str) -> str:
    """Ignore elaborated-type syntax, preserving typedefs and qualifiers."""
    return re.sub(r'\s+', '', re.sub(r'\b(?:class|struct|enum|union)\s+', '', name))


def template_arguments(qualified: str) -> list[str]:
    """The innermost class's template arguments in Owner<A, B>::member."""
    owner = qualified.rsplit('::', 1)[0] if '::' in qualified else ''
    if not owner.endswith('>'):
        return []
    depth, start = 0, None
    for index in range(len(owner) - 1, -1, -1):
        depth += {'>': 1, '<': -1}.get(owner[index], 0)
        if depth == 0:
            start = index
            break
    if start is None:
        return []
    arguments, depth, current = [], 0, ''
    for char in owner[start + 1:-1]:
        depth += {'<': 1, '>': -1}.get(char, 0)
        if char == ',' and depth == 0:
            arguments.append(current.strip())
            current = ''
        else:
            current += char
    arguments.append(current.strip())
    return arguments


def instantiate(name: str, arguments: dict[str, str]) -> str:
    """Substitute class template arguments for their parameter names."""
    for parameter, argument in arguments.items():
        name = re.sub(rf'\b{re.escape(parameter)}\b', argument, name)
    return name


class LineIndex:
    """One index per scanned file, shared by all annotation lookups."""
    def __init__(self, raw: str):
        self.raw = raw
        self.lines = raw.splitlines(keepends=True)
        self.starts = []
        offset = 0
        for line in self.lines:
            self.starts.append(offset)
            offset += len(line)
        self.prefixes = {}
        # Treat wrapped DC_ADDRESS lines as one prefix item. Preserve its
        # exact length for instance_annotations' backwards character walk.
        self.wrapped_dc = {}
        from homm3.analysis.dc_claims import claims
        for claim in claims(raw):
            first = bisect_left(self.starts, raw.rfind('\n', 0, claim.start) + 1)
            last = bisect_left(self.starts, raw.rfind('\n', 0, claim.end - 1) + 1)
            if last > first:
                self.wrapped_dc[last] = first

    def preceding(self, start):
        beginning = self.raw.rfind('\n', 0, start) + 1
        index = bisect_left(self.starts, beginning) - 1
        while index >= 0:
            first = self.wrapped_dc.get(index, index)
            yield ''.join(self.lines[first:index + 1])
            index = first - 1


# Standalone Mac address lines sit between a definition and its comments,
# as do the Dreamcast address and its DC_LOC(line, size) line evidence.
MAC_ANNOTATION_PREFIXES = ('MAC_ADDRESS(', 'MAC_COMPGEN_ADDRESS(', 'DC_ADDRESS(', 'OD_ADDRESS(', 'DC_LOC(')


def attached_prefix(raw: str | LineIndex, start: int) -> list[str]:
    # Only the attached comment/declarator prefix is eligible. Never carry an
    # origin across another definition (the old link-order parser did that).
    index = raw if isinstance(raw, LineIndex) else LineIndex(raw)
    line_start = index.raw.rfind('\n', 0, start) + 1
    if line_start in index.prefixes:
        return index.prefixes[line_start]
    prefix = []
    for line in index.preceding(start):
        line = line.rstrip('\r\n')
        text = line.strip()
        if text and not text.startswith(('//', '#', 'VA(', *MAC_ANNOTATION_PREFIXES)):
            break
        prefix.append(line)
    prefix.reverse()
    index.prefixes[line_start] = prefix
    return prefix


# A source file a DC_LOC comment names: `Game.h`, `terrain.h`, `E:\\gamedcs\\x.cpp`.
_LOC_FILE_NOTE = re.compile(r'[^\s,;]+\.(?:cpp|h|hpp|c|inl)', re.IGNORECASE)


def origin_hint(raw: str | LineIndex, start: int, relative: str = '') -> tuple[str, int, str]:
    """The Dreamcast (file, line, dc offset) the attached prefix names.

    `DC_LOC(line, size)` gives the line; its trailing comment names the owning
    file when it is not the claim's own file (`relative`), as the older
    `// E:\\gamedcs\\file.cpp:N` comments did. The comment's other notes
    (`DC stub`, written by `homm3 loc`) name no file."""
    from homm3.core.claim_macros import LOC_LINE_RE
    prefix = attached_prefix(raw, start)
    origin_file, origin_line, dc_offset = '', 0, ''
    for line in prefix:
        loc = LOC_LINE_RE.match(line)
        if loc:
            notes = [note.strip() for note in line.partition('//')[2].split(',')]
            named = next((note for note in notes if _LOC_FILE_NOTE.fullmatch(note)), '') \
                or (relative.replace('\\', '/').rsplit('/', 1)[-1] if relative else '')
            if named:
                origin_file, origin_line = source_file(named), int(loc.group(1))
            continue
        renamed = re.fullmatch(
            r"//\s+Original:\s+[^;]+;\s+([^;,]+\.(?:cpp|h)):(\d+)(?:,\s+dc\s+(0x[0-9a-fA-F]+))?\.?(?:\s.*)?",
            line.strip())
        if renamed:
            origin_file = source_file(renamed.group(1))
            origin_line = int(renamed.group(2))
            if renamed.group(3):
                dc_offset = hex(int(renamed.group(3), 16))
        m = re.match(r"//\s+([A-Za-z]:\\.+?\.(?:cpp|h)):(\d+)(?:[.,\s]|$)", line.strip())
        if m:
            origin_file, origin_line = source_file(m.group(1)), int(m.group(2))
        offsets = re.findall(r"\bdc\s+(0x[0-9a-fA-F]+)\b", line)
        if offsets and (m or line.lstrip().startswith('VA(')):
            dc_offset = hex(int(offsets[-1], 16))
    return origin_file, origin_line, dc_offset


_ORIGINAL_NAME = (
    re.compile(r"//\s+Original:\s+([^;]+);\s+[^;,]+\.(?:cpp|h):\d+(?:,\s+dc\s+0x[0-9a-fA-F]+)?\.?(?:\s.*)?"),
    # The DC_LOC macro carries the position: `// Original: name.` (prose may follow).
    re.compile(r"//\s+Original:\s+([A-Za-z_~][\w:~<>]*)\.(?:\s.*)?"),
    # A later native name replaced Dreamcast's: `// Evidence: Dreamcast calls
    # this name.` states the older one without claiming it for Complete.
    re.compile(r"//\s+(?:Evidence:\s+)?Dreamcast\s+calls\s+this\s+"
               r"([A-Za-z_~][\w:~<>]*?)\.(?:\s.*)?"),
)


_OD_CLAIM = re.compile(r"\s*OD_ADDRESS\s*\(\s*(0[xX][0-9a-fA-F]+)\s*,")


def od_address_hint(raw: str | LineIndex, start: int) -> int | None:
    """The SoD 3.1 address an attached `OD_ADDRESS(addr, size)` claims."""
    for line in attached_prefix(raw, start):
        match = _OD_CLAIM.match(line)
        if match:
            return int(match.group(1), 16)
    return None


def original_name_hint(raw: str | LineIndex, start: int) -> str:
    """Only an explicit `Original:` or `Dreamcast calls this` comment
    authorizes a semantic rename."""
    names = [match.group(1).strip() for line in attached_prefix(raw, start)
             for pattern in _ORIGINAL_NAME
             if (match := pattern.fullmatch(line.strip()))]
    return names[-1] if names else ''


def inline_origin_hint(raw: str | LineIndex, start: int) -> tuple[InlineOrigin, bool]:
    """An explicit review binds a field-list type to a positive inline row."""
    rows = [line.strip() for line in attached_prefix(raw, start)
            if '@dc-inline-origin:' in line]
    if not rows:
        return (), False
    match = re.fullmatch(r'//\s*@dc-inline-origin:\s*(0x[0-9a-fA-F]+)\s+'
                         r'(0x[0-9a-fA-F]+)', rows[0])
    if len(rows) != 1 or not match:
        return (), True
    return (int(match.group(1), 16), int(match.group(2), 16)), False


def declaration_only_hint(raw: str | LineIndex, start: int) -> tuple[int, bool]:
    rows = [line.strip() for line in attached_prefix(raw, start)
            if '@dc-declaration-only:' in line]
    if not rows:
        return 0, False
    match = re.fullmatch(r'//\s*@dc-declaration-only:\s*(0x[0-9a-fA-F]+)', rows[0])
    if len(rows) != 1 or not match:
        return 0, True
    return int(match.group(1), 16), False


def unemitted_body_hint(raw: str | LineIndex, start: int) -> tuple[int, str, bool]:
    """A reviewed out-of-line body cites its declaration and a native symbol."""
    rows = [line.strip() for line in attached_prefix(raw, start)
            if '@dc-unemitted-body:' in line]
    if not rows:
        return 0, '', False
    match = re.fullmatch(r'//\s*@dc-unemitted-body:\s*(0x[0-9a-fA-F]+)\s+'
                         r'(loki:0x[0-9a-fA-F]{8})\s+(\S+)', rows[0])
    if len(rows) != 1 or not match:
        return 0, '', True
    return int(match.group(1), 16), f'{match.group(2)} {match.group(3)}', False


GNU2_BUILTINS = {'v': 'void', 'c': 'char', 's': 'short', 'i': 'int', 'l': 'long',
                 'x': 'long long', 'f': 'float', 'd': 'double', 'r': 'long double',
                 'b': 'bool', 'w': 'wchar_t'}


def gnu2_member(mangled: str):
    """Read `operation__[C]Class<parameters>` of a g++ 2.95 member symbol.

    Returns (operation, class scope, const, parameters), each parameter a
    (modifiers, base type) pair, or None. Only ordinary named members with
    builtin, class and enum parameters behind pointer, reference, const,
    volatile and sign modifiers are read. A T backreference may reuse a
    complete earlier parameter. Constructors, operators, templates, repeat
    counts, arrays, function pointers and an ellipsis are refused.
    """
    head = re.match(r'([A-Za-z_]\w*?)__(C?)(?=[1-9Q])', mangled)
    if not head:
        return None

    def name(at):
        length = re.match(r'[1-9]\d*', mangled[at:])
        if not length:
            raise ValueError(mangled)
        start = at + length.end()
        end = start + int(length.group())
        if end > len(mangled) or not re.fullmatch(r'[A-Za-z_]\w*', mangled[start:end]):
            raise ValueError(mangled)
        return mangled[start:end], end

    def qualified(at):
        if mangled[at:at + 1] != 'Q':
            return name(at)
        count = mangled[at + 1:at + 2]
        if count not in tuple('23456789'):
            raise ValueError(mangled)
        parts, at = [], at + 2
        for _ in range(int(count)):
            part, at = name(at)
            parts.append(part)
        return '::'.join(parts), at

    try:
        scope, position = qualified(head.end())
        parameters = []
        while position < len(mangled):
            # g++ 2.95 counts the receiver as zero. In DrawTile's
            # iPUsiiibT6 the last bool repeats the sixth argument.
            if mangled[position] == 'T':
                ref = re.match(r'T([1-9]\d+_|[1-9])', mangled[position:])
                if not ref:
                    return None
                index = int(ref.group(1).rstrip('_'))
                if index > len(parameters):
                    return None
                parameters.append(parameters[index - 1])
                position += ref.end()
                continue
            start = position
            while mangled[position:position + 1] in tuple('PRCVUS'):
                position += 1
            modifiers = mangled[start:position]
            code = mangled[position:position + 1]
            if code in GNU2_BUILTINS:
                base, position = GNU2_BUILTINS[code], position + 1
            elif code == 'Q' or code.isdigit():
                base, position = qualified(position)
            else:
                raise ValueError(mangled)
            parameters.append((modifiers, base))
    except ValueError:
        return None
    # g++ 2.95 writes no parameter code for a member that takes none
    # (Loki's GetDataSize__C10Bitmap8Bit); an explicit `v` means the same.
    if parameters == [('', 'void')]:
        parameters = []
    elif ('', 'void') in parameters:
        return None
    return head.group(1), scope, bool(head.group(2)), tuple(parameters)


def inline_origins(definitions: list[Definition], origins: list[Origin], symbols):
    """Validate reviewed inline source rows without borrowing procedure lines.

    CodeView's foreign-header rows prove location, while the exact field-list
    type pins the reviewed overload. The attached evidence comment must explain
    the instructions establishing that semantic binding, just as for a VA.
    """
    result, errors, bound = [], [], set()
    for d in definitions:
        if not d.inline_origin:
            continue
        where = f'{d.file}:{d.line} {d.name}'
        if len(d.inline_origin) != 2:
            errors.append(f'INLINE_ORIGIN {where}: expected a type and an inline address')
            continue
        type_index, address = d.inline_origin
        candidates = [o for o in origins if o.declaration_only and not o.generated
                      and o.type_index == type_index
                      and procedure_name(o.name) == procedure_name(d.name)]
        if len(candidates) != 1 or not d.inline or not d.member:
            errors.append(f'INLINE_ORIGIN {where}: type must identify this unlocated inline member')
            continue
        declaration = candidates[0]
        key = (procedure_name(declaration.name), type_index)
        if key in bound:
            errors.append(f'INLINE_ORIGIN {where}: duplicate body for one CodeView declaration')
            continue
        bound.add(key)
        rows = {(module, source_file(file), line)
                for module, lines in symbols.source_lines.items()
                for file, line, offset in lines if offset == address}
        callers = [(start, proc) for start, proc in symbols.procedures.items()
                   if start < address < start + proc.size]
        if len(rows) != 1 or len(callers) != 1:
            errors.append(f'INLINE_ORIGIN {where}: address needs one source row inside a caller')
            continue
        module, file, line = next(iter(rows))
        start, caller = callers[0]
        caller_origins = [o for o in origins if o.offset == hex(start)
                          and o.module == module and not o.declaration_only]
        if (caller.module != module or not caller_origins
                or any(o.file == file for o in caller_origins)
                or Path(file).suffix not in {'.h', '.hpp', '.inl'}):
            errors.append(f'INLINE_ORIGIN {where}: row must attribute a foreign header in that caller')
            continue
        result.append(replace(declaration, file=file, line=line, module=module,
                              offset=hex(address), declaration_only=False))
    return result, errors


def _qualified(cursor, kinds) -> str:
    parts = [cursor.spelling]
    parent = cursor.semantic_parent
    while parent is not None and parent.kind != kinds.TRANSLATION_UNIT:
        if parent.spelling:
            parts.insert(0, parent.spelling)
        parent = parent.semantic_parent
    return '::'.join(parts)


def declaration_name(cursor) -> str:
    """Use the source destructor variant, not libclang's vbase closure name."""
    return msvc_names.vcall_thunks(_declaration_name(cursor))


def _declaration_name(cursor) -> str:
    from clang import cindex
    if cursor.kind != cindex.CursorKind.DESTRUCTOR:
        return cursor.mangled_name
    import ctypes
    # Python's binding exposes only clang_Cursor_getMangling, which returns
    # ??_D for an MSVC destructor. The C API supplies the actual ??1 variant.
    # Raw strings avoid _CXString.__del__ double-freeing StringSet storage.
    class RawString(ctypes.Structure):
        _fields_ = [('data', ctypes.c_void_p), ('private_flags', ctypes.c_uint)]
    class StringSet(ctypes.Structure):
        _fields_ = [('Strings', ctypes.POINTER(RawString)), ('Count', ctypes.c_uint)]
    get = ctypes.CFUNCTYPE(ctypes.POINTER(StringSet), cindex.Cursor)(
        ('clang_Cursor_getCXXManglings', cindex.conf.lib))
    string = ctypes.CFUNCTYPE(ctypes.c_char_p, RawString)(
        ('clang_getCString', cindex.conf.lib))
    dispose = ctypes.CFUNCTYPE(None, ctypes.POINTER(StringSet))(
        ('clang_disposeStringSet', cindex.conf.lib))
    names = get(cursor)
    try:
        variants = [string(names.contents.Strings[i]).decode()
                    for i in range(names.contents.Count)] if names else []
        ordinary = [name for name in variants if name.startswith('??1')]
        return ordinary[0] if len(ordinary) == 1 else cursor.mangled_name
    finally:
        if names:
            dispose(names)


def instance_annotations(raw: str, start: int, declaration: int, index: LineIndex | None = None):
    """Pair each selector comment with its following VA on this declaration."""
    from homm3.retail_labels import source
    beginning = raw.rfind('\n', 0, start) + 1
    index = index or LineIndex(raw)
    for line in index.preceding(start):
        stripped = line.strip()
        if stripped and not stripped.startswith(('//', 'VA(', *MAC_ANNOTATION_PREFIXES)):
            break
        if stripped.startswith('VA(') and '{' in source.mask_lexical_noise(line):
            break  # a preceding one-line definition is not this claim's prefix
        beginning -= len(line)
    attached = raw[beginning:declaration]
    hints = [(m.start(), 'hint', m.group(1)) for m in re.finditer(
        r'(?m)^[ \t]*//\s*VA instance:[ \t]*(.*?)[ \t]*$', attached)]
    if not hints:
        return [], False
    masked = source.mask_lexical_noise(attached)
    annotations = [(pos, 'va', int(args[0].strip(), 16))
                   for pos, end, args, _ in source.macro_invocations(
                       masked, source.MACRO_HEADS['VA'][0], attached)
                   if end is not None and len(args) == 2]
    pending, paired = [], []
    invalid = False
    for _pos, kind, value in sorted(hints + annotations):
        if kind == 'hint':
            pending.append(value)
        else:
            if len(pending) != 1 or not pending[0]:
                invalid = True
            else:
                paired.append((value, pending[0]))
            pending = []
    invalid |= bool(pending)
    invalid |= len({va for va, _ in paired}) != len(paired)
    invalid |= len({selector for _, selector in paired}) != len(paired)
    return paired, invalid


def claim_definitions(definitions):
    """Expand retained claims without counting template bodies more than once."""
    for d in definitions:
        yield d
        for va, selector, mangled in getattr(d, 'additional_instances', ()):
            yield replace(d, va=va, instance=selector, mangled=mangled,
                          additional_instances=())


#: Clang's errors for a template-argument type this TU never declares or
#: completes, or declares as another class (BlackBoxPropsContentsPage's
#: file-local TSecondarySkillsDlg has no _TSlot).
UNSEEN_SELECTOR_TYPE_RE = re.compile(
    r"use of undeclared identifier|unknown type name|no type named|"
    r"no member named|incomplete type .* named in nested name specifier")
PROBE_REQUEST_RE = re.compile(r'__homm3_va_instance_(\d+)')


def _probe_request(text):
    """The definition index an instance probe line belongs to, else None."""
    match = PROBE_REQUEST_RE.search(text)
    return int(match.group(1)) if match else None


def _unseen_instance_probes(failures, probe_lines, first_probe_line, filename):
    """The requests whose probes fail only because this TU cannot see a
    selector's type, or None when any error is something else: an error
    outside the probes, or a probe whose errors name no unseen type."""
    if not failures:
        return None
    errors_by_request = defaultdict(list)
    for diagnostic in failures:
        location = diagnostic.location
        line = location.line
        if (location.file is None or location.file.name != filename
                or not first_probe_line < line <= len(probe_lines)):
            return None
        text = probe_lines[line - 1]
        request = _probe_request(text)
        if request is None:
            return None
        # only inside the selected template's arguments: a member missing
        # from the template itself (Bits<144>::missing) stays an error
        head = text[:max(location.column - 1, 0)]
        in_arguments = head.count('<') > head.count('>')
        errors_by_request[request].append(
            in_arguments and bool(UNSEEN_SELECTOR_TYPE_RE.search(diagnostic.spelling)))
    if not all(any(unseen) for unseen in errors_by_request.values()):
        return None
    return set(errors_by_request)


def resolve_instances(definitions, requests, unit, root, args):
    """Resolve selected member names in an unsaved AST-only probe.

    The probe is never compiled or written to project source. Its reference
    must point back to the annotated generic declaration's exact physical
    token, so a sibling member or explicit specialization cannot steal a VA.
    """
    from clang import cindex
    kinds = cindex.CursorKind
    probes = []
    expected = {}
    constructor_parameters = {}
    errors = []
    for index, token_offset in requests:
        d = definitions[index]
        name = f'__homm3_va_instance_{index}'
        constructor = re.fullmatch(
            r'([A-Za-z_][\w:<>, *&]*<[^()]+>(?:::[A-Za-z_]\w*)*)::([A-Za-z_]\w*)\(([^()]*)\)',
            d.instance)
        # A function template instance. A return type and parameter list,
        # `bool operator< <A, B>(const P<A>&, const P<B>&)`, pick it out of
        # an overload set (another namespace's operator< templates) without
        # instantiating the other candidates' parameter types.
        function = re.fullmatch(
            r'(?:([A-Za-z_][\w:<>, *&]*?)\s+(?=(?:[A-Za-z_]\w*(?:::[A-Za-z_]\w*)*|operator<)\s*<[\w:<>, *&]+>\())?'
            r'((?:[A-Za-z_]\w*(?:::[A-Za-z_]\w*)*|operator<)\s*'
            r'<[\w:<>, *&]+>)(?:\(([^()]*)\))?', d.instance)
        if function and (function.group(1) is None) != (function.group(3) is None):
            errors.append(f'INSTANCE {d.file}:{d.line} {d.name}: a function selector needs both its return type and parameters {d.instance!r}')
            continue
        if constructor:
            owner, member, arguments = constructor.groups()
            plain = owner
            while '<' in plain:
                plain = re.sub(r'<[^<>]*>', '', plain)
            if member != plain.rpartition('::')[2]:
                errors.append(f'INSTANCE {d.file}:{d.line} {d.name}: invalid constructor selector {d.instance!r}')
                continue
            parameters, start, depth = [], 0, 0
            for position, character in enumerate(arguments + ','):
                depth += (character == '<') - (character == '>')
                if character == ',' and depth == 0:
                    parameters.append(arguments[start:position].strip())
                    start = position + 1
            if not arguments.strip():
                parameters = []
            if depth or any(not re.fullmatch(r'[A-Za-z_][\w:<>, *&]*', p)
                            for p in parameters):
                errors.append(f'INSTANCE {d.file}:{d.line} {d.name}: invalid constructor parameter types {d.instance!r}')
                continue
            # A constructor has no address. Only the unsaved AST sees these
            # typed lvalues; no probe is compiled or added to game source.
            aliases = [f'{name}_parameter_{i}' for i in range(len(parameters))]
            probes.extend(f'typedef {parameter} {alias};'
                          for parameter, alias in zip(parameters, aliases))
            constructor_parameters[name] = aliases
            values = ', '.join('*static_cast<' + p.rstrip('& ').strip() + '*>(0)'
                               for p in parameters)
            probes.append(f'auto {name} = new {owner}({values});')
            expected[name] = (index, token_offset)
            continue
        if function and function.group(3) is not None:
            parameters, start, depth = [], 0, 0
            for position, character in enumerate(function.group(3) + ','):
                depth += (character == '<') - (character == '>')
                if character == ',' and depth == 0:
                    parameters.append(function.group(3)[start:position].strip())
                    start = position + 1
            if depth or any(not re.fullmatch(r'[A-Za-z_][\w:<>, *&]*', p)
                            for p in parameters):
                errors.append(f'INSTANCE {d.file}:{d.line} {d.name}: invalid function parameter types {d.instance!r}')
                continue
            probes.append(f'auto {name} = static_cast<{function.group(1)} (*)'
                          f'({", ".join(parameters)})>(&{function.group(2)});')
            expected[name] = (index, token_offset)
            continue
        if function:
            probes.append(f'auto {name} = &{d.instance};')
            expected[name] = (index, token_offset)
            continue
        owner, separator, member = d.instance.rpartition('::')
        if (not separator or '<' not in owner
                or not re.fullmatch(r'[A-Za-z_][\w:<>, *&]*', owner)
                or not re.fullmatch(r'(?:~?[A-Za-z_]\w*|operator\*|operator\(\)|operator[-+*/&|^]?=)', member)):
            errors.append(f'INSTANCE {d.file}:{d.line} {d.name}: invalid class-member selector {d.instance!r}')
            continue
        if member.startswith('~'):
            # A destructor cannot have its address taken. A never-executed
            # initializer expression supplies the same declaration identity.
            alias = name + '_type'
            probes.append(f'typedef {owner} {alias};\n'
                          f'int {name} = ((({owner}*)0)->~{alias}(), 0);')
        else:
            probes.append(f'auto {name} = &{d.instance};')
        expected[name] = (index, token_offset)
    if not probes:
        return definitions, errors
    path = root / unit['source']
    original = path.read_text()

    def parse(probes):
        probe = original + '\n' + '\n'.join(probes) + '\n'
        tu = clang.parse_source(
            # cl driver mode drops a bare -fno-access-control; private nested
            # selector types (TSecondarySkillsDlg::_TSlot) need the frontend flag.
            cindex.Index.create(), path, [*args, '-Xclang', '-fno-access-control'],
            unsaved_files=[(str(path), probe)],
            options=cindex.TranslationUnit.PARSE_SKIP_FUNCTION_BODIES)
        return tu, probe.splitlines(), [d for d in tu.diagnostics
                                        if d.severity >= cindex.Diagnostic.Error]
    tu, probe_lines, failures = parse(probes)
    unseen = _unseen_instance_probes(failures, probe_lines, original.count('\n') + 1, str(path))
    if unseen:
        # A header's selector may name a type that only some of its including
        # TUs declare (TArray<TTown::TBuildingState, 41> beside TArray<int, 15>):
        # this TU leaves that instance to the TUs that see the type, and
        # collect() requires one of them to resolve it.
        for index in unseen:
            definitions[index] = replace(definitions[index], mangled='')
            expected.pop(f'__homm3_va_instance_{index}', None)
        probes = [p for p in probes
                  if _probe_request(p) not in unseen]
        if not probes:
            return definitions, errors
        tu, probe_lines, failures = parse(probes)
    if failures:
        return definitions, errors + [f'INSTANCE {unit["source"]}: {d}' for d in failures]
    root_cursor = tu.cursor
    if root_cursor is None:
        return definitions, errors + [f'INSTANCE {unit["source"]}: Clang returned no translation-unit cursor']
    callable_kinds = {kinds.CXX_METHOD, kinds.CONSTRUCTOR,
                      kinds.DESTRUCTOR, kinds.FUNCTION_DECL}
    parameter_types = {
        cursor.spelling: cursor.underlying_typedef_type.get_canonical()
        for cursor in root_cursor.get_children() if cursor.kind == kinds.TYPEDEF_DECL
    }
    def references(cursor):
        found = {}
        ref = cursor.referenced
        if ref and ref.kind in callable_kinds:
            found[(ref.location.file.name if ref.location.file else '',
                   ref.location.offset, declaration_name(ref))] = ref
        for child in cursor.get_children():
            found.update(references(child))
        return found
    seen = set()
    for cursor in root_cursor.get_children():
        if cursor.kind != kinds.VAR_DECL or cursor.spelling not in expected:
            continue
        seen.add(cursor.spelling)
        index, offset = expected[cursor.spelling]
        d = definitions[index]
        targets = references(cursor)
        if d.instance.rpartition('::')[2].startswith('~'):
            # A template argument may itself name a member function (a
            # pointer-to-member parameter); the probe selects the destructor.
            targets = {key: ref for key, ref in targets.items()
                       if ref.kind == kinds.DESTRUCTOR}
        if len(targets) != 1:
            errors.append(f'INSTANCE {d.file}:{d.line} {d.name}: selector {d.instance!r} does not identify one member')
            continue
        (file, target_offset, mangled), ref = next(iter(targets.items()))
        if cursor.spelling in constructor_parameters:
            requested = [parameter_types[alias]
                         for alias in constructor_parameters[cursor.spelling]]
            actual = [argument.type.get_canonical() for argument in ref.get_arguments()]
            if len(requested) != len(actual) or any(a != b for a, b in zip(requested, actual)):
                errors.append(f'INSTANCE {d.file}:{d.line} {d.name}: constructor parameter types do not match selector {d.instance!r}')
                continue
        if file != str(root / d.file) or target_offset != offset or not mangled:
            errors.append(f'INSTANCE {d.file}:{d.line} {d.name}: selector {d.instance!r} does not name the annotated definition')
            continue
        # Check the destructor spelling too: the alias expression above
        # identifies the owner's destructor, not an arbitrary trailing name.
        if d.instance.rpartition('::')[2].startswith('~'):
            selected = d.instance.rpartition('::')[2]
            if selected != ref.spelling.split('<', 1)[0]:
                errors.append(f'INSTANCE {d.file}:{d.line} {d.name}: invalid destructor selector {d.instance!r}')
                continue
        definitions[index] = replace(d, mangled=mangled)
    for name in expected.keys() - seen:
        d = definitions[expected[name][0]]
        errors.append(f'INSTANCE {d.file}:{d.line} {d.name}: selector {d.instance!r} was not resolved')
    return definitions, errors


def skip_conditional_signature_tail(masked: str, offset: int) -> int:
    """Skip an inactive #else/#elif arm after Clang's active declarator."""
    from homm3.vc6 import _source
    offset = _source._skip_ws(masked, offset)
    if offset >= len(masked) or masked[offset] != '#':
        return offset
    line_end = masked.find('\n', offset)
    if line_end < 0:
        return offset
    directive = masked[offset:line_end]
    if re.match(r'#[ \t]*endif\b', directive):
        return _source._skip_ws(masked, line_end + 1)
    if not re.match(r'#[ \t]*(?:else|elif)\b', directive):
        return offset
    # The remainder of this conditional arm is inactive in Clang's parsed
    # declarator. Skip it only when a balanced closing #endif is followed
    # immediately by the function body.
    depth = 0
    scan = line_end + 1
    while scan < len(masked):
        end = masked.find('\n', scan)
        if end < 0:
            end = len(masked)
        line = masked[scan:end].lstrip()
        if re.match(r'#[ \t]*(?:if|ifdef|ifndef)\b', line):
            depth += 1
        elif re.match(r'#[ \t]*endif\b', line):
            if depth == 0:
                after = _source._skip_ws(masked, end + 1)
                return after if after < len(masked) and masked[after] == '{' else offset
            depth -= 1
        scan = end + 1
    return offset


def scan_unit(unit: dict, root: Path = ROOT, *, profiles=None, fragment_map=None) -> tuple[list[Definition], list[str], list[str]]:
    """Fail visibly on parse errors; never turn an unreadable TU into no bodies."""
    from clang import cindex
    import ctypes
    k = cindex.CursorKind
    is_inlined = cindex.conf.lib.clang_Cursor_isFunctionInlined
    is_inlined.argtypes = [cindex.Cursor]
    is_inlined.restype = ctypes.c_uint
    function_kinds = {k.FUNCTION_DECL, k.CXX_METHOD, k.CONSTRUCTOR,
                      k.DESTRUCTOR, k.FUNCTION_TEMPLATE, k.CONVERSION_FUNCTION}
    from homm3.core import images
    # VA_AT names another pinned image; a misspelt key would be read by none
    other_images = set(images.images(root)) - {images.DEFAULT_IMAGE}
    # Inventory the matching compiler's project branches, including written
    # definitions hidden from the editor behind !defined(__clang__). Keep
    # annotations available through va.h without selecting editor-only code.
    from homm3.core.compiler_profile import Profiles
    from homm3.core.project import Project
    profiles = profiles or Profiles(Project(root))
    args = [*profiles.for_source(root / unit['source']), '-U__clang__',
            '-D_MSC_VER=' + clang.MSC_VER, '-DHOMM3_SOURCE_OWNERSHIP']
    tu = clang.parse_source(
        cindex.Index.create(), root / unit['source'], args,
        options=cindex.TranslationUnit.PARSE_SKIP_FUNCTION_BODIES)
    from homm3.vc6 import _source
    texts = {}
    fragments = fragment_owners(root) if fragment_map is None else fragment_map
    raw_texts = {}
    byte_texts = {}
    line_indexes = {}
    relative_paths = {}

    def relative_path(name):
        if name not in relative_paths:
            try:
                relative_paths[name] = Path(name).relative_to(root).as_posix()
            except ValueError:
                relative_paths[name] = None
        return relative_paths[name]
    errors = [f"PARSE {unit['source']}: {d}" for d in tu.diagnostics
              if d.severity >= cindex.Diagnostic.Error]
    definitions = []
    instance_requests = []
    instance_groups = []
    reached = set()
    # Include files with no declarations too: a macro-only include can change
    # ownership facts in its consumer. This also covers included .cpp files.
    for inclusion in tu.get_includes():
        relative = relative_path(inclusion.include.name)
        if relative is not None:
            reached.add(relative)

    def visit(cursor):
        loc = cursor.location
        relative = None
        if loc.file:
            relative = relative_path(loc.file.name)
            if relative is None or not (relative.startswith(('src/', 'include/'))
                                        or _is_source(relative)):
                return
            reached.add(relative)
        if cursor.kind in function_kinds:
            if not relative:
                return
            # SKIP_FUNCTION_BODIES avoids interpreting VC6's legacy local
            # lookup rules. The AST retains the active declarator and its
            # exact end; inspect only the following balanced body extent.
            if relative not in texts:
                raw_texts[relative] = (root / relative).read_text()
                texts[relative] = _source._mask_lex(raw_texts[relative])
                byte_texts[relative] = raw_texts[relative].encode('utf-8')
                line_indexes[relative] = LineIndex(raw_texts[relative])
            def char_offset(offset):
                encoded = byte_texts[relative]
                if len(encoded) == len(raw_texts[relative]):
                    return offset
                # Clang reports byte offsets; all balanced lexical helpers
                # below use Python character offsets. Comments may be UTF-8.
                return len(encoded[:offset].decode('utf-8'))
            masked = texts[relative]
            opening = skip_conditional_signature_tail(masked, char_offset(cursor.extent.end.offset))
            if opening < len(masked) and masked[opening] == ':':
                opening = _source._skip_init_list(masked, opening)
            if opening is None or opening >= len(masked) or masked[opening] != '{':
                return
            closing = _source._match_paren(masked, opening, '{', '}')
            if closing is None:
                errors.append(f'PARSE {relative}:{loc.line}: unbalanced definition body')
                return
            attrs = [c.spelling for c in cursor.get_children()
                     if c.kind == k.ANNOTATE_ATTR]
            vas = [int(m.group(1), 16) for a in attrs
                   if (m := re.fullmatch(r'va:(0[xX][0-9a-fA-F]+) size:.*', a))]
            macs = [(int(m.group(1), 16), int(m.group(2), 0)) for a in attrs
                    if (m := re.fullmatch(r'mac:(0[xX][0-9a-fA-F]+) size:(0[xX][0-9a-fA-F]+|\d+)', a))]
            va_at = []
            for attr in attrs:
                if not attr.startswith('va_at:'):
                    continue
                match = re.fullmatch(
                    r'va_at:(\w+) (0[xX][0-9a-fA-F]+) size:(0[xX][0-9a-fA-F]+|\d+)', attr)
                if not match:
                    errors.append(f'VA_AT {relative}:{loc.line}: malformed annotation {attr!r}')
                elif match[1] not in other_images:
                    errors.append(f'VA_AT {relative}:{loc.line}: {match[1]!r} is not another '
                                  f'pinned image ({sorted(other_images)})')
                else:
                    va_at.append((match[1], int(match[2], 16), int(match[3], 0)))
            dcs = []
            for attr in attrs:
                if not attr.startswith('dc:'):
                    continue
                match = re.fullmatch(r'dc:(0[xX][0-9a-fA-F]+) size:(0[xX][0-9a-fA-F]+|\d+)', attr)
                if not match:
                    errors.append(f'DC_ADDRESS {relative}:{loc.line}: malformed annotation {attr!r}')
                else:
                    dcs.append((int(match[1], 16), int(match[2], 0)))
            origin_file, origin_line, old_dc = origin_hint(
                line_indexes[relative], char_offset(cursor.location.offset), relative)
            if dcs and old_dc and int(old_dc, 16) not in {offset for offset, _ in dcs}:
                errors.append(f'DC_ADDRESS {relative}:{loc.line}: legacy comment {old_dc} disagrees with annotation')
            member = cursor.kind in {k.CXX_METHOD, k.CONSTRUCTOR, k.DESTRUCTOR,
                                     k.CONVERSION_FUNCTION}
            if cursor.kind == k.CXX_METHOD and cursor.is_static_method():
                member = False
            parent = cursor.lexical_parent
            class_offset = None
            template = cursor.kind == k.FUNCTION_TEMPLATE
            template_parameters = None
            while parent.kind in {k.CLASS_DECL, k.STRUCT_DECL, k.UNION_DECL, k.CLASS_TEMPLATE}:
                template = template or parent.kind == k.CLASS_TEMPLATE
                if parent.kind == k.CLASS_TEMPLATE and template_parameters is None:
                    template_parameters = tuple(
                        c.spelling for c in parent.get_children()
                        if c.kind in {k.TEMPLATE_TYPE_PARAMETER, k.TEMPLATE_NON_TYPE_PARAMETER})
                class_offset = char_offset(parent.extent.start.offset)
                parent = parent.lexical_parent
            instances, invalid = instance_annotations(
                raw_texts[relative], char_offset(cursor.extent.start.offset),
                char_offset(cursor.location.offset), line_indexes[relative])
            if invalid or (instances and Counter(va for va, _ in instances) != Counter(vas)):
                errors.append(f'INSTANCE {relative}:{loc.line}: each selector must accompany one distinct VA annotation')
                instances = []
            elif len(vas) > 1 and not instances:
                errors.append(f'INSTANCE {relative}:{loc.line}: multiple VA annotations require concrete selectors')
            inline_origin, invalid = inline_origin_hint(
                line_indexes[relative], char_offset(cursor.extent.start.offset))
            if invalid:
                errors.append(f'INLINE_ORIGIN {relative}:{loc.line}: malformed or repeated annotation')
            declaration_type, invalid = declaration_only_hint(
                line_indexes[relative], char_offset(cursor.extent.start.offset))
            if invalid:
                errors.append(f'DECLARATION_ONLY {relative}:{loc.line}: malformed or repeated annotation')
            unemitted_type, unemitted_native, invalid = unemitted_body_hint(
                line_indexes[relative], char_offset(cursor.extent.start.offset))
            if invalid:
                errors.append(f'UNEMITTED_BODY {relative}:{loc.line}: malformed or repeated annotation')
            first = len(definitions)
            definitions.append(Definition(
                relative, loc.line, char_offset(cursor.extent.start.offset),
                closing + 1, _qualified(cursor, k),
                re.sub(r'\s+noexcept\b', '', cursor.type.spelling),
                sum(c.kind == k.PARM_DECL for c in cursor.get_children()),
                member, bool(is_inlined(cursor)),
                instances[0][0] if instances else (vas[0] if len(vas) == 1 else None),
                declaration_name(cursor),
                origin_file, origin_line, hex(dcs[0][0]) if dcs else old_dc,
                tuple(c.type.spelling for c in cursor.get_children() if c.kind == k.PARM_DECL),
                cursor.is_const_method() if cursor.kind in {k.CXX_METHOD, k.CONVERSION_FUNCTION} else False,
                class_offset, cursor.type.is_function_variadic(),
                instances[0][1] if instances else "",
                return_type=('void' if cursor.kind in {k.CONSTRUCTOR, k.DESTRUCTOR}
                             else cursor.result_type.spelling),
                inline_origin=inline_origin, declaration_only_type=declaration_type,
                unemitted_body_type=unemitted_type, unemitted_body_native=unemitted_native,
                original_name=original_name_hint(
                    line_indexes[relative], char_offset(cursor.location.offset)),
                template=template,
                template_parameters=template_parameters or (),
                source_owner=fragments.get(relative, ('', None))[0],
                owner_include_offset=fragments.get(relative, ('', None))[1],
                internal=(cursor.kind == k.FUNCTION_DECL
                          and cursor.storage_class == cindex.StorageClass.STATIC),
                mac_offset=macs[0][0] if len(macs) == 1 else None,
                mac_size=macs[0][1] if len(macs) == 1 else None,
                # From the name: the extent of a definition with a VA begins
                # at that VA, above its OD_ADDRESS line.
                od_address=od_address_hint(
                    line_indexes[relative], char_offset(cursor.location.offset)),
                dc_addresses=tuple(dcs),
                va_at=tuple(va_at),
                canonical_argument_types=tuple(
                    c.type.get_canonical().spelling
                    for c in cursor.get_children() if c.kind == k.PARM_DECL)))
            if instances:
                instance_requests.append((first, cursor.location.offset))
                extras = []
                for va, selector in instances[1:]:
                    extras.append(len(definitions))
                    instance_requests.append((len(definitions), cursor.location.offset))
                    definitions.append(replace(definitions[first], va=va, instance=selector))
                instance_groups.append((first, extras))
            return  # locals/calls are not definitions in another source file
        for child in cursor.get_children():
            visit(child)

    visit(tu.cursor)
    if instance_requests:
        definitions, failures = resolve_instances(
            definitions, instance_requests, unit, root, args)
        errors.extend(failures)
        extra_indices = set()
        for first, extras in instance_groups:
            definitions[first] = replace(definitions[first], additional_instances=tuple(
                (definitions[i].va, definitions[i].instance, definitions[i].mangled)
                for i in extras))
            extra_indices.update(extras)
        definitions = [d for i, d in enumerate(definitions) if i not in extra_indices]
    return definitions, errors, sorted(reached)


def unadmitted_sources(root: Path, admitted: set[str]) -> list[str]:
    from homm3.core import images, paths as image_paths
    files = images.own_files(root, 'src')
    if image_paths.is_game():
        files += [path for tree in images.claim_roots(root, ())
                  for path in sorted(tree.rglob('*'))]
    return [path.relative_to(root).as_posix()
            for path in files
            if path.suffix.lower() in {'.c', '.cpp', '.cxx'}
            and path.relative_to(root).as_posix() not in admitted]


_WORKER_PROFILES = None


def _scan_in_worker(job):
    """One cache-miss scan in a worker process. Profiles are rebuilt once
    per worker from the same root, exactly as the parent builds them."""
    global _WORKER_PROFILES
    unit, root_text, fragments = job
    root = Path(root_text)
    if _WORKER_PROFILES is None or _WORKER_PROFILES[0] != root_text:
        from homm3.core.compiler_profile import Profiles
        from homm3.core.project import Project
        _WORKER_PROFILES = (root_text, Profiles(Project(root)))
    return scan_unit(unit, root, profiles=_WORKER_PROFILES[1], fragment_map=fragments)


def _default_jobs() -> int:
    return max(1, min(8, os.cpu_count() or 1))


def collect(root: Path = ROOT, jobs: int | None = None, fresh: bool = False):
    units = [u for u in manifest.units(root / _image_path('config/units.toml'))
             if _is_source(u['source'])]
    # Each cached TU records every file clang reached (its own source, the
    # headers and included sources, mirrored standard headers) with content
    # hashes, so an edit reparses exactly the TUs that read the edited file.
    # The shared key covers what a parse may depend on without reaching it:
    # the tools, the clang library, project TOML settings, the mirrored
    # standard headers, the source fragment map and the NAMES of every
    # candidate include file. Adding, removing or renaming a header can change
    # include resolution (inactive or __has_include paths too), so it
    # invalidates every TU.
    admitted = {u['source'] for u in units}
    digest = hashlib.sha256(Path(__file__).read_bytes())
    digest.update(str(root.resolve()).encode())
    # each image parses the shared sources with its own profiles
    from homm3.core import paths as image_paths
    digest.update(f'image={image_paths.image_key()}'.encode())
    for dependency in ('scripts/homm3/core/clang.py', 'scripts/homm3/vc6/_source.py',
                       'scripts/homm3/manifest.py', 'scripts/homm3/retail_labels/source.py',
                       'scripts/homm3/core/compiler_profile.py', 'scripts/homm3/core/project.py'):
        digest.update((root / dependency).read_bytes())
    from homm3.core.compiler_profile import Profiles
    from homm3.core.project import Project
    profiles = Profiles(Project(root))
    mirror = profiles.mirror  # shared, constructed before workers
    from clang import cindex
    library = Path(cindex.conf.get_filename())
    digest.update(str(library).encode())
    if library.is_file():
        stat = library.stat()
        digest.update(f'{stat.st_size}:{stat.st_mtime_ns}'.encode())
    content = {}
    for base in ('src', 'include', 'config', 'vendor'):
        for path in sorted((root / base).rglob('*')):
            if path.is_file() and path.suffix.lower() in {'.h', '.hpp', '.inl', '.c', '.cpp', '.cxx', '.toml'}:
                relative = path.relative_to(root).as_posix()
                content[relative] = hashlib.sha256(path.read_bytes()).hexdigest()
                digest.update(relative.encode())
                # Project settings configure every parse without being
                # reached. Mac reference settings do not configure this
                # Windows AST; their hashes stay in content so an explicitly
                # included TOML still tracks changes.
                setting = (path.suffix.lower() == '.toml'
                           and not relative.startswith('config/mac/'))
                if relative not in admitted and setting:
                    digest.update(content[relative].encode())
    if mirror:
        for path in sorted(mirror.rglob('*')):
            if path.is_file():
                checksum = hashlib.sha256(path.read_bytes()).hexdigest()
                digest.update(path.relative_to(mirror).as_posix().encode())
                digest.update(checksum.encode())
                try:
                    content[path.relative_to(root).as_posix()] = checksum
                except ValueError:
                    pass  # External mirrors are covered by the shared key.
    fragments = fragment_owners(root)
    # Fragment attribution follows the owners' include positions, which the
    # TU that includes the fragment need not reach.
    digest.update(json.dumps(sorted(fragments.items())).encode())
    cache = root / ('build/source-ownership/units' if image_paths.is_game()
                    else f'build/{image_paths.image_key()}/source-ownership/units')
    cache.mkdir(parents=True, exist_ok=True)
    key = digest.hexdigest()

    def entry_path(source):
        return cache / (hashlib.sha256(source.encode()).hexdigest() + '.json')

    def cached(unit):
        if fresh:
            return None
        source = unit['source']
        try:
            saved = json.loads(entry_path(source).read_text())
            if (saved['key'] == key and not saved['errors']
                    and source in saved['inputs']
                    and all(h is not None and content.get(p) == h
                            for p, h in saved['inputs'].items())):
                return ([Definition(**r) for r in saved['definitions']],
                        saved['errors'], saved['reached'])
        except (OSError, ValueError, KeyError, TypeError, AttributeError):
            pass  # Disposable cache; a damaged entry must trigger a scan.
        return None

    def store(unit, result):
        definitions, errors, reached = result
        source = unit['source']
        dependencies = {os.path.normpath(p) for p in [*reached, source]}
        input_hashes = {p: content.get(p) for p in sorted(dependencies)}
        saved = dict(key=key, definitions=[asdict(d) for d in definitions],
                     errors=errors, reached=reached, inputs=input_hashes)
        # Unknown dependencies cannot be reused without a content identity.
        if all(value is not None for value in input_hashes.values()):
            temporary = None
            try:
                with tempfile.NamedTemporaryFile(mode='w', dir=cache, delete=False) as stream:
                    temporary = Path(stream.name)
                    json.dump(saved, stream)
                os.replace(temporary, entry_path(source))
            finally:
                if temporary is not None:
                    temporary.unlink(missing_ok=True)

    workers = jobs or _default_jobs()

    def scan_all(batch):
        # Cache reads are JSON decoding: GIL-bound, so threads only contend.
        results = [cached(unit) for unit in batch]
        misses = [i for i, result in enumerate(results) if result is None]
        if workers > 1 and len(misses) > 1:
            # The AST visitor is Python-bound: threads serialize on the GIL,
            # so cold scans run in forked worker processes (fork, unlike
            # spawn, never re-imports the caller's __main__). Results are
            # pickled back unchanged, in the serial scan's order.
            import multiprocessing
            from concurrent.futures import ProcessPoolExecutor
            jobs_in = [(batch[i], str(root), fragments) for i in misses]
            with ProcessPoolExecutor(max_workers=min(workers, len(misses)),
                                     mp_context=multiprocessing.get_context('fork')) as pool:
                for i, result in zip(misses, pool.map(_scan_in_worker, jobs_in)):
                    results[i] = result
        else:
            for i in misses:
                results[i] = scan_unit(batch[i], root, profiles=profiles,
                                       fragment_map=fragments)
        for i in misses:
            store(batch[i], results[i])
        return results

    results = scan_all(units)
    reached = {p for _, _, paths in results for p in paths}
    from homm3.core import images, paths as image_paths
    # another image's orphan headers are its own (include/<its directory>)
    orphan_headers = [dict(source=p.relative_to(root).as_posix())
                      for p in images.own_files(root, 'include')
                      if p.suffix.lower() in {'.h', '.hpp', '.inl'}
                      and p.relative_to(root).as_posix() not in reached]
    results.extend(scan_all(orphan_headers))
    unique = {}
    errors = [f'COVERAGE {relative}: source outside config/units.toml'
              for relative in unadmitted_sources(root, admitted)]
    reached = set()
    for definitions, failures, paths in results:
        errors.extend(failures)
        reached.update(paths)
        for d in definitions:
            # A shared source may include another image's header (the game's
            # objecttype.cpp includes Editor/RawStream.h for the map editor's
            # stream operators); that image's own scans own its definitions.
            if images.foreign(root / d.file, root):
                continue
            key = (d.file, d.offset, d.name, d.signature)
            errors.extend(f'INSTANCE {d.file}:{d.line} {d.name}: selector {selector!r} '
                          f'resolves to {first} in one translation unit and {second} in another'
                          for selector, first, second
                          in conflicting_instances(unique.get(key), d))
            unique[key] = merge_instance_identities(unique.get(key), d)
    definitions = sorted(unique.values(), key=lambda d: (*definition_order(d), d.signature))
    errors.extend(f'INSTANCE {d.file}:{d.line} {d.name}: selector {selector!r} '
                  'is resolved by no translation unit'
                  for d in definitions for _va, selector, mangled in instance_identities(d)
                  if not mangled)
    return definitions, errors, sorted(reached)


def instance_identities(d):
    """(va, selector, mangled) of each `VA instance` claim on a definition."""
    if not d.instance:
        return ()
    return ((d.va, d.instance, d.mangled), *d.additional_instances)


def conflicting_instances(old, new):
    """(selector, old, new) for each instance two TUs resolved differently.

    A header selector names one specialization; two different mangled names
    mean the TUs see different types under one spelling, and neither scan
    order may choose between them."""
    if old is None or not new.instance:
        return []
    resolved = {va: mangled for va, _selector, mangled in instance_identities(old) if mangled}
    return [(selector, resolved[va], mangled)
            for va, selector, mangled in instance_identities(new)
            if mangled and resolved.get(va, mangled) != mangled]


def merge_instance_identities(old, new):
    """`new`, with each instance a TU could not resolve (its selector names a
    type that TU never declares) taken from another TU's scan of the same
    header definition."""
    if old is None or not new.instance:
        return new
    resolved = {va: mangled for va, _selector, mangled in instance_identities(old) if mangled}
    if not resolved:
        return new
    return replace(new, mangled=new.mangled or resolved.get(new.va, ''),
                   additional_instances=tuple(
                       (va, selector, mangled or resolved.get(va, ''))
                       for va, selector, mangled in new.additional_instances))


def read_filter(path: Path, fields: tuple[str, ...]):
    if not path.is_file():
        return {}, [f'FILTER missing {path.name}']
    entries = {}
    errors = []
    with path.open(newline='') as stream:
        rows = csv.DictReader((line for line in stream if not line.startswith('#')), delimiter='\t')
        if rows.fieldnames != [*fields, 'reason']:
            return {}, [f'FILTER {path.name}: expected columns {(*fields, "reason")}']
        for row in rows:
            key = tuple(row.get(f, '') for f in fields)
            if key in entries or not all(key) or not row.get('reason', '').strip():
                errors.append(f'FILTER {path.name}: duplicate/incomplete entry {key}')
            entries[key] = row.get('reason', '')
    return entries, errors



def read_split_filters(root: Path, names: tuple[str, ...], fields: tuple[str, ...]):
    """Read exclusion lists without allowing identities to overlap."""
    entries = {}
    errors = []
    owners = {}
    for name in names:
        rows, failures = read_filter(root / 'config/source' / name, fields)
        errors.extend(failures)
        for key, reason in rows.items():
            if key in entries:
                errors.append(f'FILTER duplicate exclusion {key} in {owners[key]} and {name}')
            else:
                entries[key] = reason
                owners[key] = name
    return entries, errors


def read_dc_filters(root: Path):
    return read_split_filters(root, ('dc_only.tsv', 'dc_only_generated.tsv'),
                              ('file', 'function', 'line'))


def read_win_filters(root: Path):
    return read_split_filters(root, ('win_only.tsv', 'win_only_modules.tsv'),
                              ('file', 'function', 'signature'))


def read_owner_placements(root: Path):
    """Review a source-location change without hiding the DC counterpart."""
    return read_filter(root / 'config/source/owner_placements.tsv',
                       ('file', 'function', 'signature', 'dc_file'))


def read_order_placements(root: Path):
    """Review an exact source-order inversion against the older DC roster."""
    return read_filter(root / 'config/source/order_placements.tsv',
                       ('file', 'function', 'signature', 'preceding_function', 'dc_file'))


def read_sod_pairs(root: Path) -> set:
    """The functions the banked SoD 3.1 ledger (config/od_baseline.tsv)
    pairs with a body of the unoptimized Chinese game: decorated names, and
    (name, unit) for a file-local `name@unit` key. An `ambiguous` row pairs
    one of several byte-identical twins by place; each twin still has its
    own body there (the /Od link folds nothing), so it counts too."""
    path = root / 'config/od_baseline.tsv'
    out = set()
    if not path.is_file():
        return out
    for line in path.read_text().splitlines():
        if not line or line.startswith('#'):
            continue
        cols = line.split('\t')
        if len(cols) < 7 or cols[6] not in ('paired', 'ambiguous'):
            continue
        unit, name = cols[0].lower(), cols[1]
        if name.endswith('@' + unit) or name.lower().endswith('@' + unit):
            out.add((name[:-len(unit) - 1], unit))
        else:
            out.add(name)
    return out


def native_windows_evidence(d: Definition, sod_pairs: set) -> str:
    """'sod' or 'mac' when a native build other than Dreamcast keeps this
    definition's body (an OD_ADDRESS claim or a paired row of the banked SoD
    ledger, a MAC_ADDRESS claim), else ''."""
    if d.od_address is not None:
        return 'sod'
    if d.mangled and sod_pairs:
        units = {Path(d.file).stem.lower(), Path(definition_owner(d)).stem.lower()}
        if d.mangled in sod_pairs or any((d.mangled, u) in sod_pairs for u in units):
            return 'sod'
    if d.mac_offset is not None:
        return 'mac'
    return ''


def emits_at_flush(definition: Definition) -> bool:
    """A retained header or explicit-inline body: VC6 emits its copy behind
    the first source function that needs one, not at its definition."""
    return definition.va is not None and not definition.additional_instances \
        and (not _is_source(definition.file) or definition.inline)


def retail_emission_runs(definitions: list[Definition], retail_functions=None) -> dict[int, int]:
    """Number each retained header/inline body's retail address by its run.

    VC6 emits the out-of-line copies one source function needs right behind
    it, each time the earliest-defined pending body (a body needed by one
    already emitted joins the pending set), so the bodies of one run stand
    in definition order unless one needed another (docs/vc6/emission-order.md,
    "Inline bodies of one function come out in definition order"). A run is a
    stretch of retail addresses that holds only such bodies; any other
    function between them, ordinary source, compiler-generated or not yet
    claimed, ends it. `retail_functions` is the admitted function universe
    (image VAs); without it only the claimed definitions separate runs.
    """
    inline = {d.va for d in definitions if emits_at_flush(d)}
    starts = {d.va for d in definitions if d.va is not None}
    if retail_functions is not None:
        starts |= set(retail_functions)
    runs, run, previous = {}, 0, False
    for va in sorted(starts):
        current = va in inline
        if current:
            if not previous:
                run += 1
            runs[va] = run
        previous = current
    return runs


def retail_function_starts(root: Path, project) -> list[int] | None:
    """The admitted retail function universe as image VAs; None for a tree
    without one, where only claimed definitions separate emission runs."""
    from homm3.retail_labels import censuses
    path = Path(root) / _image_path('config/retail/functions.tsv')
    if not path.exists():
        return None
    base = project.specification["inputs"]["retail"]["image_base"]
    return [row['rva'] + base for row in censuses.functions(path)]


def compare(definitions: list[Definition], origins: list[Origin], dc_only: dict,
            win_only: dict, *, owner_placements=None, order_placements=None,
            symbols=None, matched_out=None, retail_functions=None,
            strict_names: bool = False, sod_pairs=None) -> tuple[list[str], dict]:
    sod_pairs = sod_pairs or set()
    owner_placements = owner_placements or {}
    used_placements = set()
    order_placements = order_placements or {}
    used_order_placements = set()
    inline_errors = []
    if any(d.inline_origin for d in definitions):
        if symbols is None:
            raise ValueError("inline ownership comparison requires explicit reference symbols")
        recovered, inline_errors = inline_origins(definitions, origins, symbols)
        origins = [*origins, *recovered]
    by_name = defaultdict(list)
    dc_keys = set()
    for o in origins:
        key = (o.file, o.name, str(o.line))
        if not o.declaration_only:
            dc_keys.add(key)
        if key not in dc_only:
            by_name[procedure_name(o.name)].append(o)
    errors = inline_errors + [f'FILTER stale dc_only.tsv/dc_only_generated.tsv entry {key}'
                              for key in dc_only if key not in dc_keys]
    used_win = set()
    # A DC_ADDRESS binds one exact DC procedure to its definition. Another
    # definition that merely shares the normalized name cannot be that
    # procedure; a reviewed Windows-only row may then exempt it without
    # hiding the counterpart, which the explicit owner still binds.
    explicit_owner = {}
    for d in definitions:
        if d.dc_offset:
            for o in origins:
                if o.offset == d.dc_offset and not o.declaration_only:
                    explicit_owner.setdefault((o.file, o.name, o.line), set()).add(
                        (d.file, d.offset))
    # The sources where the Dreamcast roster locates a written procedure of
    # each class: the only owner an unemitted member of that class can have.
    # Deleting destructors and other backquoted emissions are not written.
    class_sources = {(family_name(o.name).rpartition('::')[0], o.file) for o in origins
                     if not o.declaration_only and not o.generated and o.file and o.line
                     and '::' in family_name(o.name)
                     and '`' not in family_name(o.name).rpartition('::')[2]}
    matches = []
    bindings = {}
    counts = Counter()
    for d in definitions:
        errors_before = len(errors)
        where = f'{d.file}:{d.line} {d.name}'
        key = (d.file, d.name, d.signature)
        expected_name = procedure_name(d.original_name or d.name)
        candidates = by_name.get(expected_name, [])
        if d.dc_offset:
            bridged = [o for o in origins if o.offset == d.dc_offset
                       and (o.file, o.name, str(o.line)) not in dc_only]
            if bridged:
                # Clang's physical source inventory omits the spelling of an
                # unnamed namespace; its mangling still proves that scope.
                # Preserve named containing types and all ordinary operations.
                def same_name(o):
                    name = o.name
                    if (name.startswith("`anonymous namespace'::")
                            and re.search(r'\?A0x[0-9a-fA-F]+@', d.mangled)):
                        name = name.removeprefix("`anonymous namespace'::")
                    return procedure_name(name) == expected_name
                # The SoD 3.1 game keeps this body under our name (an
                # OD_ADDRESS claim or a paired ledger row): Dreamcast's
                # older spelling of the procedure DC_ADDRESS binds is a
                # rename the native evidence already decides.
                renamed_since = native_windows_evidence(d, sod_pairs) == 'sod'
                if (strict_names and key not in win_only and not renamed_since
                        and not any(same_name(o) for o in bridged)):
                    errors.append(f'IDENTITY {where}: dc {d.dc_offset} names '
                                  + ', '.join(sorted({o.name for o in bridged}))
                                  + '; correct the mapping or document a proven rename with Original:')
                    counts['identity'] += 1
                    continue
                if strict_names and key not in win_only and not d.template:
                    arguments = tuple(map(type_identity, d.argument_types))
                    exact_siblings = [o for o in candidates if o.argument_types is not None
                        and tuple(map(type_identity, o.argument_types)) == arguments
                        and o.const == d.const]
                    if exact_siblings and not any(o in exact_siblings for o in bridged):
                        errors.append(f'IDENTITY {where}: dc {d.dc_offset} selects a different '
                                      'formal overload from the authored definition')
                        counts['identity'] += 1
                        continue
                candidates = bridged
            elif key in win_only and any(o.offset == d.dc_offset
                    and (o.file, o.name, str(o.line)) in dc_only for o in origins):
                candidates = []  # The reviewed old interface cannot borrow a sibling overload.
            elif strict_names and key not in win_only:
                errors.append(f'IDENTITY {where}: dc {d.dc_offset} has no eligible procedure')
                counts['identity'] += 1
                continue
        if d.origin_file and d.origin_line:
            narrowed = [o for o in candidates if o.file == d.origin_file
                        and o.line == d.origin_line]
            if narrowed:
                candidates = narrowed
        # Formal CodeView types exclude hidden ABI arguments and survive when
        # optimized debug variable records omit unused source parameters.
        # An origin hint selects a counterpart; it cannot waive the formal
        # signature check. A reviewed platform overload belongs in the exact
        # Windows-only filter, including when its source comment names DC.
        # CodeView terminates variadic LF_ARGLIST records with T_NOTYPE (0),
        # rendered as an ellipsis. Clang's PARM_DECLs count only fixed arguments;
        # retain the ellipsis separately so removing it cannot pass this gate.
        narrowed = [o for o in candidates if o.argument_types is not None
                    and len(o.argument_types) - (o.argument_types[-1:] == ('...',)) == d.parameters
                    and (o.argument_types[-1:] == ('...',)) == d.variadic
                    and o.const == d.const]
        signature_mismatch = []
        if narrowed:
            candidates = narrowed
        else:
            signature_mismatch = [(o, o.argument_types) for o in candidates
                                  if o.argument_types is not None]
            candidates = [o for o in candidates if o.argument_types is None]
        definition_arguments = tuple(d.argument_types) + (('...',) if d.variadic else ())
        narrowed = [o for o in candidates if o.argument_types is not None
                    and tuple(type_identity(t) for t in o.argument_types)
                    == tuple(type_identity(t) for t in definition_arguments)]
        if not narrowed:
            # Template definitions have T where CV records a concrete class
            # instantiation. Keep the containing type and its qualifiers:
            # const SmartPtr<T>& can identify the copy constructor, whereas
            # T* cannot borrow that declaration's identity.
            narrowed = [o for o in candidates if o.argument_types is not None
                        and tuple(type_identity(family_name(t)) for t in o.argument_types)
                        == tuple(type_identity(family_name(t)) for t in definition_arguments)]
        if narrowed:
            candidates = narrowed
        elif any(not o.declaration_only for o in candidates):
            # Unlocated declarations participate in overload selection when
            # their formal types match. Mere name/arity agreement must not
            # give them precedence over the existing procedure candidates.
            candidates = [o for o in candidates if not o.declaration_only]
        written = [o for o in candidates if not o.generated]
        if d.unemitted_body_type:
            # An out-of-line member the Dreamcast class record declares and
            # never emits (its linker dropped the unreferenced body) has no
            # procedure, line or order. The review admits it only where the
            # roster locates that class's other procedures in this very
            # source, the interface is the declared one, and a cited native
            # symbol names the same member. CodeView's 0x20 primitive reads
            # `unsigned char` for a lowered bool; that one difference is
            # accepted per parameter, and only where the cited symbol's own
            # parameter is `bool`. A return type has no such witness.
            scope = family_name(d.name).rpartition('::')[0]
            native = gnu2_member(d.unemitted_body_native.rpartition(' ')[2])
            cited = bool(native) and (native[0], native[1], native[2], len(native[3])) == (
                d.name.rpartition('::')[2], scope, d.const, d.parameters)
            proven_bool = ({i for i, parameter in enumerate(native[3])
                            if parameter == ('', 'bool')} if cited else set())

            def declared(o):
                return (len(o.argument_types) == len(definition_arguments) and all(
                    type_identity(theirs) == type_identity(ours)
                    or (type_identity(theirs), type_identity(ours), i in proven_bool)
                    == ('unsignedchar', 'bool', True)
                    for i, (theirs, ours) in enumerate(zip(o.argument_types,
                                                           definition_arguments))))
            exact = [o for o in written if o.declaration_only
                     and o.type_index == d.unemitted_body_type
                     and o.argument_types is not None and declared(o)
                     and o.const == d.const and o.return_type and d.return_type
                     and type_identity(o.return_type) == type_identity(d.return_type)]
            owner = tree_file(definition_owner(d))
            if (len(exact) != 1 or len(written) != 1 or not cited or not scope
                    or (scope, owner) not in class_sources
                    or d.inline or not d.member or d.class_offset is not None
                    or not _is_source(d.file) or d.template or d.variadic
                    or d.inline_origin or d.declaration_only_type
                    or d.dc_offset or d.dc_addresses):
                errors.append(f'UNEMITTED_BODY {where}: review must identify one unlocated '
                              'declaration with this interface, a native symbol naming the '
                              'same member, and an out-of-line body in the source that '
                              "owns the class's located procedures")
                continue
            # Both reviewed routes share the declaration: a header body and
            # an out-of-line one cannot each own it.
            identity = ('declaration', procedure_name(exact[0].name), exact[0].type_index)
            prior = bindings.get(identity)
            if prior and (prior.file, prior.offset) != (d.file, d.offset):
                errors.append(f'DUPLICATE {where}: reviewed declaration already binds '
                              f'{prior.file}:{prior.line}')
                counts['duplicate'] += 1
            else:
                bindings[identity] = d
                counts['reviewed_unemitted'] += 1
                if key in win_only:
                    used_win.add(key)
                if matched_out is not None:
                    matched_out.append((d, tuple(exact)))
            continue  # No line, so no entry in the source-order stream.
        if d.declaration_only_type:
            # An explicitly reviewed coverage gap carries no invented source
            # line. Require the exact declared interface and one inline
            # header body, in its class or behind it (an `inline` definition
            # after the class, as CTimer::elapsed stands with start and
            # stop); it cannot waive a located body or an overload.
            # A class template's member spells its parameters (T) where
            # CodeView records the declared instantiation's arguments, so
            # the definition's types are instantiated with the declaration's
            # class arguments first (TResourcePtr<T>::release's T* against
            # TResourcePtr<TTextResource>::release's TTextResource*).
            # CodeView's 0x20 primitive reads `unsigned char` for a lowered
            # bool (townManager::DoCommand's three-parameter sibling reads
            # it for the parameter its decorated name spells `_N`), so a
            # bool formal matches that rendering; the reviewed type index
            # still pins the declaration, and a return type stays exact.
            def declared_by(o):
                return dict(zip(d.template_parameters, template_arguments(o.name)))

            def same_formals(o):
                ours = [type_identity(instantiate(t, declared_by(o)))
                        for t in definition_arguments]
                theirs = [type_identity(t) for t in o.argument_types]
                return len(ours) == len(theirs) and all(
                    a == b or (a, b) == ('unsignedchar', 'bool')
                    for a, b in zip(theirs, ours))
            exact = [o for o in written if o.declaration_only
                     and o.type_index == d.declaration_only_type
                     and o.argument_types is not None
                     and same_formals(o)
                     and o.const == d.const and o.return_type and d.return_type
                     and type_identity(o.return_type)
                     == type_identity(instantiate(d.return_type, declared_by(o)))]
            if (len(exact) != 1 or len(written) != 1 or not d.inline or not d.member
                    or not d.file.startswith('include/')
                    or d.inline_origin or d.va is not None):
                errors.append(f'DECLARATION_ONLY {where}: review must identify one '
                              'unlocated declaration with the exact interface and an inline header body')
                continue
            identity = ('declaration', procedure_name(exact[0].name), exact[0].type_index)
            prior = bindings.get(identity)
            if prior and (prior.file, prior.offset) != (d.file, d.offset):
                errors.append(f'DUPLICATE {where}: reviewed declaration already binds '
                              f'{prior.file}:{prior.line}')
                counts['duplicate'] += 1
            else:
                bindings[identity] = d
                counts['reviewed_unlocated'] += 1
                if key in win_only:
                    used_win.add(key)
                if matched_out is not None:
                    matched_out.append((d, tuple(exact)))
            continue
        if key in win_only:
            used_win.add(key)
            # A reviewed overload with different formal types is distinct
            # even when its name and arity match an older DC procedure.
            # Require parsed formals: missing type data cannot authorize it.
            different_formals = bool(written) and all(
                o.argument_types is not None
                and tuple(type_identity(t) for t in o.argument_types)
                != tuple(type_identity(t) for t in definition_arguments)
                for o in written)
            # A declaration with a different return interface is also
            # distinct. Require both parsed returns for that exception.
            changed_return = (written and d.return_type
                              and all(o.declaration_only and o.return_type
                                      and type_identity(o.return_type) != type_identity(d.return_type)
                                      for o in written))
            owned_elsewhere = bool(written) and not d.dc_offset and all(
                explicit_owner.get((o.file, o.name, o.line), set()) - {(d.file, d.offset)}
                for o in written)
            if written and not (changed_return or different_formals or owned_elsewhere):
                errors.append(f'FILTER {where}: Windows-only exemption hides a CodeView counterpart')
            else:
                counts['win_only'] += 1
            continue
        if signature_mismatch and not candidates:
            expected = sorted({(f'type {o.type_index:#x} (declaration only)'
                                if o.declaration_only else f'{o.file}:{o.line}')
                               + f' ({", ".join(arguments)})'
                               + (' const' if o.const else '')
                               for o, arguments in signature_mismatch})
            errors.append(f'SIGNATURE {where} [{d.signature}]: no matching CodeView '
                          'formal arity/constness/ellipsis; review overload identity or the '
                          'platform signature change against ' + '; '.join(expected))
            counts['signature'] += 1
            continue
        if not written:
            if candidates:
                errors.append(f'GENERATED {where} [{d.signature}]: CodeView counterpart '
                              'is compiler-generated; restore the implicit member or '
                              'review the Windows-specific definition')
                counts['generated'] += 1
            elif claimed_only_elsewhere(d):
                counts['other_image'] += 1
            elif evidence := native_windows_evidence(d, sod_pairs):
                # No Dreamcast counterpart, but the SoD 3.1 game or the
                # Mac build keeps the body: the function was written.
                counts[f'{evidence}_only'] += 1
            else:
                errors.append(f'WIN_ONLY {where} [{d.signature}]: no Dreamcast, SoD or Mac '
                              'counterpart or reviewed exemption')
                counts['unknown'] += 1
            continue
        candidates = written
        if all(o.declaration_only for o in candidates):
            if native_windows_evidence(d, sod_pairs) == 'sod':
                # Dreamcast only declares it; the SoD 3.1 game keeps the
                # body and so its place, which the declaration lacks.
                counts['sod_only'] += 1
                continue
            expected = sorted({f'{o.name} ({", ".join(o.argument_types or ())})'
                               + (' const' if o.const else '')
                               + f' [type {o.type_index:#x}]' for o in candidates})
            errors.append(f'UNLOCATED {where} [{d.signature}]: CodeView declares '
                          + '; '.join(expected) + '; no procedure source location; '
                          'recover body ownership/order without borrowing another overload\'s line')
            counts['unlocated'] += 1
            continue
        candidates = [o for o in candidates if not o.declaration_only]
        # Equal names and signatures in different source files are distinct
        # written functions (e.g. bitmap24.cpp and palette.cpp's RGB helpers).
        # Bind only the owning file before duplicate detection and before
        # exposing matches to the bidirectional inventory. Otherwise one local
        # helper can consume another TU's row or manufacture an ambiguity.
        actual = tree_file(definition_owner(d))
        owned = [o for o in candidates if o.file == actual]
        if owned:
            candidates = owned
        # One written DC function cannot authorize multiple physical Windows
        # definitions. In particular, a same-arity adapter overload must not
        # borrow the canonical helper's owner merely because type narrowing
        # fell back to its name. Ignore repeated emissions of the same DC
        # source definition, but preserve real overloads and instantiations.
        identities = {(o.file, o.name, o.line, o.argument_types, o.const)
                      for o in candidates if o.line}
        if len(identities) == 1:
            identity = next(iter(identities))
            prior = bindings.get(identity)
            if prior and (prior.file, prior.offset) != (d.file, d.offset):
                errors.append(f'DUPLICATE {where} [{d.signature}]: CodeView '
                              f'{identity[0]}:{identity[2]} {identity[1]} already '
                              f'binds {prior.file}:{prior.line} {prior.name} '
                              f'[{prior.signature}]; restore one canonical body '
                              'or prove a distinct platform overload')
                counts['duplicate'] += 1
            else:
                bindings[identity] = d
        locations = {(o.file, o.line) for o in candidates}
        files = {f for f, _ in locations}
        if actual not in files:
            placements = [(key, reason) for key, reason in owner_placements.items()
                          if key[:3] == (d.file, d.name, d.signature)]
            if (len(placements) == 1 and files == {placements[0][0][3]}):
                used_placements.add(placements[0][0])
                counts['reviewed_owner_placement'] += 1
            else:
                errors.append(f'OWNER {where}: CodeView defines in {", ".join(sorted(files))}')
                counts['owner'] += 1
        else:
            lines = {line for f, line in locations if f == actual and line}
            if len(lines) == 1:
                matches.append((d, actual, next(iter(lines))))
            elif len(lines) > 1:
                errors.append(f'AMBIGUOUS {where}: CodeView source lines {sorted(lines)} need overload identity')
            counts['same_file'] += 1
        if matched_out is not None and len(errors) == errors_before:
            matched_out.append((d, tuple(candidates)))
    for key in win_only.keys() - used_win:
        errors.append(f'FILTER stale win_only.tsv/win_only_modules.tsv entry {key}')
    for key in owner_placements.keys() - used_placements:
        errors.append(f'FILTER stale owner_placements.tsv entry {key}')

    def reviewed_order(d, prior_name, file):
        order_key = (d.file, d.name, d.signature, prior_name, file)
        if order_key in order_placements:
            used_order_placements.add(order_key)
            counts['reviewed_order_placement'] += 1
            return True
        return False

    # Header bodies and explicit inlines: two bodies of one source in one
    # retail emission run stand in definition order only when the first
    # function of the run needed both; a body needed by another body of the
    # run joins it later (CMPInputDlg's constructor pulls CMPEdit::SetFocus
    # in behind it). The retail order of such bodies is therefore checked
    # with the reference graph by `homm3 order check`
    # (homm3.analysis.emission_order), not here. Dreamcast's lines decide
    # where retail says nothing: for bodies retail never emitted out of
    # line or emitted behind different source functions.
    runs = retail_emission_runs(definitions, retail_functions)
    previous = {}
    for d, file, dc_line in matches:
        # Ordinary retained .cpp bodies follow retail RVA order, checked by
        # verify_va_claims. The older DC build can order those bodies
        # differently (townObject's constructor / HandleGiftMsg, for example).
        # Header bodies, explicit inlines and unclaimed helpers instead use
        # the source-line stream; an ordinary retail claim cannot advance it.
        if _is_source(d.file) and d.va is not None and not d.inline:
            continue
        key = (definition_owner(d), file)
        prior = previous.get(key)
        decided = (prior and emits_at_flush(d) and emits_at_flush(prior[0])
                   and runs.get(d.va) is not None and runs.get(d.va) == runs.get(prior[0].va))
        if prior and dc_line < prior[1] and not decided:
            if not reviewed_order(d, prior[0].name, file):
                errors.append(f'ORDER {d.file}:{d.line} {d.name} (DC {dc_line}) follows {prior[0].name} (DC {prior[1]})')
                counts['order'] += 1
        previous[key] = (d, dc_line)
    for key in order_placements.keys() - used_order_placements:
        errors.append(f'FILTER stale order_placements.tsv entry {key}')
    return errors, dict(counts)


def active_stub_definitions(definitions: list[Definition], root: Path) -> list[str]:
    """Reject explicit placeholder comments inside AST-proven active bodies."""
    texts = {}
    errors = []
    # Consume literals before comments so a diagnostic string containing the
    # marker cannot turn a real implementation into a placeholder. These are
    # VC6 sources; raw C++11 string literals are outside their language profile.
    tokens = re.compile(r'''"(?:\\[\s\S]|[^"\\])*"|'(?:\\[\s\S]|[^'\\])*'|//[^\n]*|/\*[\s\S]*?\*/''')
    for definition in definitions:
        if definition.file not in texts:
            texts[definition.file] = (root / definition.file).read_text()
        body = texts[definition.file][definition.offset:definition.end]
        if '@stub' not in body:
            continue
        if any(re.match(r'(?:\/\/|\/\*)\s*@stub\b', token.group())
               for token in tokens.finditer(body)):
            errors.append(f'ACTIVE-STUB {definition.file}:{definition.line} '
                          f'{definition.name}: active definition contains an @stub placeholder; '
                          'recover its implementation or keep the reference under #if 0')
    return errors


class AuditResult(TypedDict):
    definitions: int
    counts: dict[str, int]
    violations: list[str]
    order_leads: list[str]
    unpaired_generated_claims: list[str]
    reached: list[str]


_ORDER_LEAD = re.compile(r'ORDER (?P<file>\S+):(?P<line>\d+) (?P<name>.+) \(DC (?P<dc>\d+)\) '
                         r'follows (?P<prior>.+) \(DC (?P<prior_dc>\d+)\)$')


def split_order_leads(findings: list[str]) -> tuple[list[str], list[str]]:
    """(violations, leads): a header or inline body standing against
    Dreamcast's line order is evidence for `homm3 order doc`, not a build
    failure. Dreamcast is an older build; SoD 3.1 and Complete can place
    the body elsewhere (mapcell's readSeerData), and only all the evidence
    together decides a move (docs/reference/placement-evidence.md)."""
    leads = [f for f in findings if _ORDER_LEAD.match(f)]
    chosen = set(leads)
    return [f for f in findings if f not in chosen], leads


ORDER_LEADS = 'build/reconciliation/dc-order-leads.tsv'


def write_order_leads(leads: list[str], path: Path) -> None:
    """The leads as rows for `homm3 order doc`."""
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open('w', newline='') as stream:
        writer = csv.writer(stream, delimiter='\t', lineterminator='\n')
        writer.writerow(('file', 'line', 'function', 'dc_line', 'preceding', 'preceding_dc_line'))
        for lead in leads:
            m = _ORDER_LEAD.match(lead)
            writer.writerow((m['file'], m['line'], m['name'], m['dc'], m['prior'], m['prior_dc']))


def audit(root: Path = ROOT, jobs: int | None = None, fresh: bool = False, *, origins=None) -> AuditResult:
    from homm3.retail_labels.fragments import all_claims
    from homm3.core.project import Project
    from homm3.core import inputs
    project = Project(root)
    root = project.root
    image_base = project.specification["inputs"]["retail"]["image_base"]
    definitions, errors, reached = collect(root, jobs, fresh)
    errors.extend(active_stub_definitions(definitions, root))
    dc_only, failures = read_dc_filters(root)
    errors.extend(failures)
    win_only, failures = read_win_filters(root)
    errors.extend(failures)
    owner_placements, failures = read_owner_placements(root)
    errors.extend(failures)
    order_placements, failures = read_order_placements(root)
    errors.extend(failures)
    violations, counts = compare(definitions,
                                 read_dc(root, include_declarations=True, project=project) if origins is None else origins,
                                 dc_only, win_only,
                                 owner_placements=owner_placements,
                                 order_placements=order_placements,
                                 retail_functions=retail_function_starts(root, project),
                                 sod_pairs=read_sod_pairs(root),
                                 symbols=inputs.dreamcast_symbols(project)
                                 if any(d.inline_origin for d in definitions) else None)
    violations, leads = split_order_leads(violations)
    errors.extend(violations)
    claims = all_claims(project.fragments)
    from homm3.match.status import load_baseline
    errors.extend(header_claim_ownership(
        definitions, claims, load_baseline(root / _image_path('config/match_baseline.tsv')), image_base=image_base))
    errors.extend(claim_identity(definitions, claims, image_base=image_base))
    return {'definitions': len(definitions), 'counts': counts, 'violations': errors,
            'order_leads': leads,
            'unpaired_generated_claims': unpaired_generated_claims(claims, image_base=image_base), 'reached': reached}


def header_claim_ownership(definitions: list[Definition], claims, banked=None, *, image_base=common.IMAGE_BASE) -> list[str]:
    """A matching inactive .cpp stub cannot substitute for the header VA."""
    by_name = defaultdict(set)
    for claim in claims:
        if claim.kind == 'func' and claim.channel.startswith('src-VA'):
            by_name[claim.name].add(claim.rva + image_base)
    # Removing an annotation also removes its source claim. The ledger still
    # knows that exact mangled identity, including when CUR is now unmatched.
    # Check it independently so the missing annotation cannot erase the gate's
    # own evidence that this header body needs a retail binding.
    for (_unit, name), row in (banked or {}).items():
        if row.rva is not None:
            by_name[name].add(row.rva + image_base)
    errors = []
    for d in claim_definitions(definitions):
        if not d.file.startswith('include/') or not d.mangled:
            continue
        addresses = by_name.get(d.mangled, set())
        if addresses and d.va not in addresses:
            errors.append(f'CLAIM_OWNER {d.file}:{d.line} {d.name}: canonical header body '
                          f'needs its VA annotation ({", ".join(hex(a) for a in sorted(addresses))})')
    return errors


def claim_identity(definitions: list[Definition], claims, *, image_base=common.IMAGE_BASE) -> list[str]:
    """Retaining an RVA under a raw placeholder is not retaining its identity."""
    from homm3.retail_labels.source import vc6_function_name
    by_address = defaultdict(set)
    for claim in claims:
        if claim.kind == 'func':
            by_address[claim.rva + image_base].add(claim.name)
    return [f'CLAIM_IDENTITY {d.file}:{d.line} {d.name}: {hex(d.va)} must name '
            f'{d.mangled!r}, extracted {sorted(by_address[d.va])!r}'
            for d in claim_definitions(definitions) if d.va is not None and d.mangled
            and vc6_function_name(d.mangled, by_address[d.va], Path(d.file).stem) is None]


def unpaired_generated_claims(claims, *, image_base=common.IMAGE_BASE) -> list[str]:
    """Report code-emission debt separately from written-source ownership.

    A library/implicit body may stop emitting after its callers change. Its
    source enrollment still identifies the retained retail body; do not force
    instantiation just to pass an ownership check. A written body has a direct
    VA obligation checked above and cannot borrow this generated enrollment.
    Anonymous initialization thunks acquire synthetic names deliberately and
    do not expect a named public.
    """
    from homm3.retail_labels.source import ANONYMOUS_COMPGEN_KINDS
    return [f'{c.unit}: {hex(c.rva + image_base)} '
            f'{c.meta["ckind"]} {c.meta.get("owner", "")}: '
            'no VC6 function paired with the source enrollment'
            for c in claims if c.kind == 'func'
            and c.channel.startswith('src-VA') and c.meta.get('ckind')
            and c.meta['ckind'] not in ANONYMOUS_COMPGEN_KINDS
            and c.name.startswith('__h3cg$')]


def run_gate(*, origins=None) -> list[str]:
    result = audit(origins=origins)
    if result['counts'].get('reviewed_unlocated'):
        print(f"[build] source-ownership: {result['counts']['reviewed_unlocated']} "
              "reviewed declaration-only bodies; source location/order remain unknown")
    if result['counts'].get('reviewed_unemitted'):
        print(f"[build] source-ownership: {result['counts']['reviewed_unemitted']} "
              "reviewed out-of-line bodies of declared, unemitted Dreamcast members; "
              "source line/order remain unknown")
    print(f"[build] source-ownership: {result['definitions']} canonical definitions; "
          f"{len(result['violations'])} violations")
    from homm3.core import paths as image_paths
    if image_paths.is_game():
        write_order_leads(result['order_leads'], ROOT / ORDER_LEADS)
    if result['order_leads']:
        print(f"[build] source-ownership: {len(result['order_leads'])} header/inline bodies "
              f"against Dreamcast's line order ({ORDER_LEADS}; `homm3 order doc` lists them)")
    if result['unpaired_generated_claims']:
        print(f"[build] {len(result['unpaired_generated_claims'])} generated enrollments "
              "have no paired compiler body (code-emission debt)")
    return result['violations']


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--json', action='store_true')
    parser.add_argument('--fresh', action='store_true')
    parser.add_argument('--jobs', type=int, default=None,
                        help='parallel cold scans (default: min(8, CPUs))')
    args = parser.parse_args(argv)
    result = audit(jobs=args.jobs, fresh=args.fresh)
    from homm3.core import paths as image_paths
    if image_paths.is_game():
        write_order_leads(result['order_leads'], ROOT / ORDER_LEADS)
    if args.json:
        print(json.dumps(result, indent=2))
    else:
        print(f"{result['definitions']} definitions: {result['counts']}")
        print('\n'.join(result['violations']))
        if result['order_leads']:
            print(f"{len(result['order_leads'])} order leads (not failures):")
            print('\n'.join('  ' + lead for lead in result['order_leads']))
    return bool(result['violations'])


if __name__ == '__main__':
    raise SystemExit(main())
