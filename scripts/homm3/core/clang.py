#!/usr/bin/env python3
"""homm3.core.clang - the MSVC-target clang probe (extraction's name oracle).

One job: hand `homm3.retail_labels.source` the LLVM IR of a game TU, in
which `@llvm.global.annotations` pairs each `VA()` annotation string
DIRECTLY with the function's MSVC-mangled symbol. That pairing is what the
lexical scan cannot produce: no positional join, so an inline header
definition can never steal a nearby address, and no lossy demangle key, so
two functions that normalize to the same spelling can never swap names.

clang is a NAME ORACLE, never a code oracle. Nothing here compiles the
matching build - VC6 SP3 under Wine remains the sole verdict on a match
(`homm3.core.cc_wrap`). The IR is read for symbol names and thrown away.

Compiler ABI, language, CRT and preprocessor options come from each unit's
manifest profile through core.compiler_profile. Reference-only sources and
standalone headers use the manifest's explicit analysis_profile. Consumers
add their parsing action; none supplies a separate calling-convention default.

THE INCLUDE MIRROR. VC6 ships its headers UPPERCASE (`BITSET`, `VECTOR`,
`STRING`) and its STL predates the standard it targets, so on a
case-sensitive filesystem clang cannot even open `<bitset>`, and once it
can, several headers still need compatibility fixes. `mirror()` generates a symlink farm under
lowercase names and replaces exactly the files that need a conformance fix
(see PATCHES - each entry states what cl accepts and clang does not). The
real toolchain headers are never touched: only cl reads those, and only
clang reads the mirror.

The patches are argued mangling-neutral, but the argument is not what
admits them: `source.py` CONFIRMS every name this module proposes against
the symbol table of cl's own base obj for the same TU. A patch that
perturbed a mangling would drop the confirmation rate, so the corpus-wide
confirmation IS the mirror's negative control, re-run on every extraction.
"""

from __future__ import annotations

from collections import defaultdict
import hashlib
import os
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

from homm3.core import common
from homm3.core.cc_wrap import msvc_dir

MIRROR = common.HOMM3_DIR / "build/gen/msvc-include"
STAMP = MIRROR / ".mirror-stamp"

#: Bumped whenever PATCHES changes, so an existing mirror regenerates.
PATCH_VERSION = 13

TARGET = "i686-pc-windows-msvc"
MSC_VER = "1200"
#: Clang reads -fms-compatibility-version as MAJOR.MINOR (VC6 is 12.00): a
#: bare "1200" made major 1200 and _MSC_VER a wrapped 34100, which hid VC6
#: header arms and dropped Clang's VC6-era overload ranking (long arguments
#: to the int/double min overloads became ambiguous).
MS_COMPATIBILITY_VERSION = f"{int(MSC_VER) // 100}.{int(MSC_VER) % 100:02d}"


def file_location(ci):
    """Return a lookup for (path, byte offset, line, column) in the file.

    Clang maps tokens written in a macro body to the invocation and
    preserves the original positions of tokens passed as arguments.
    """
    import ctypes
    lib = ctypes.CDLL(ci.conf.lib._name)    # private prototypes, not cindex's
    function = lib.clang_getFileLocation
    function.argtypes = [ci.SourceLocation, ctypes.POINTER(ctypes.c_void_p),
                         ctypes.POINTER(ctypes.c_uint), ctypes.POINTER(ctypes.c_uint),
                         ctypes.POINTER(ctypes.c_uint)]
    function.restype = None
    name_of = lib.clang_getFileName
    name_of.argtypes = [ctypes.c_void_p]
    name_of.restype = ci._CXString
    get_cstring = lib.clang_getCString
    get_cstring.argtypes, get_cstring.restype = [ci._CXString], ctypes.c_char_p

    def locate(location):
        handle = ctypes.c_void_p()
        line, column, offset = ctypes.c_uint(), ctypes.c_uint(), ctypes.c_uint()
        function(location, ctypes.byref(handle), ctypes.byref(line),
                 ctypes.byref(column), ctypes.byref(offset))
        if not handle.value:
            return None, 0, 0, 0
        text = name_of(handle)                 # _CXString disposes itself
        name = get_cstring(text)
        name = name.decode() if isinstance(name, bytes) else name
        return name, offset.value, line.value, column.value
    return locate


def _drop_redundant_traits_default(text: str) -> str:
    """VC6 repeats `= char_traits<_E>` on every REdeclaration of the stream
    templates; <iosfwd> is the primary and keeps it. cl tolerates the
    repeat, clang rejects it (`template parameter redefines default
    argument`). Dropping a repeated default cannot change a mangling: the
    template's own name and its arguments are unchanged."""
    return text.replace("class _Tr = char_traits<_E> >", "class _Tr >")


def _template_prefix_specializations(text: str) -> str:
    """VC6 writes explicit specializations without the `template<>` C++
    requires (`class _CRTIMP ctype<char> : ...`). Adding the prefix is pure
    syntax: the specialization, and so every name mangled through it, is
    the same entity either way."""
    return re.sub(r"^class _CRTIMP (codecvt<wchar_t, char, mbstate_t>"
                  r"|ctype<char>)", r"template<> class _CRTIMP \1",
                  text, flags=re.M)


def _vector_bool(text: str) -> str:
    """Two VC6-isms in <vector>'s vector<bool>:

    * the specialization again lacks `template<>`;
    * `const_iterator(const iterator&)` reads members of the nested
      `iterator`, which at that point is only forward-declared. cl delays
      the inline body until the class is complete; clang parses it in
      place and resolves `iterator` to the injected base-class name
      `std::iterator` instead. The converting constructor is dropped from
      the mirror - no game TU converts a vector<bool> iterator, and a
      constructor's presence does not change any other name's mangling."""
    text = text.replace("\nclass vector<_Bool, _Bool_allocator> {",
                        "\ntemplate<> class vector<_Bool, _Bool_allocator> {")
    return text.replace("\t\tconst_iterator(const iterator& _X)\n"
                        "\t\t\t: _Off(_X._Off), _Ptr(_X._Ptr) {}\n", "")


def _sstream(text: str) -> str:
    """VC6 repeats both default template arguments from <iosfwd> on the
    four string-stream definitions, and finds ``in``/``out`` through their
    dependent stream bases. Clang rejects the repeated defaults and does not
    perform that legacy dependent-base lookup. Removing the defaults and
    qualifying the same ios_base enumerators changes neither entity nor any
    name mangled through it."""
    text = text.replace(
        "\tclass _Tr = char_traits<_E>,\n\tclass _A = allocator<_E> >",
        "\tclass _Tr,\n\tclass _A >")
    text = text.replace("openmode _M = in)",
                        "openmode _M = ios_base::in)")
    text = text.replace("_Sb(_M | in)", "_Sb(_M | ios_base::in)")
    text = text.replace("openmode _M = out)",
                        "openmode _M = ios_base::out)")
    text = text.replace("_Sb(_M | out)", "_Sb(_M | ios_base::out)")
    text = text.replace("openmode _W = in | out)",
                        "openmode _W = ios_base::in | ios_base::out)")
    return text


def _deque(text: str) -> str:
    """<deque>'s nested `iterator` derives from `const_iterator`, a member
    of the class template, and reads its members (`_Next`, `_First`,
    `_Last`, `_Map`, `_Add`) unqualified. cl looks them up in that base at
    instantiation; clang does not look into the dependent base and binds
    `_First`, `_Last` and `_Map` to deque's own protected members of the
    same names. Qualifying them with `this->` inside `iterator` names the
    same members; no entity or mangling changes."""
    start = text.find("\tclass iterator : public const_iterator {")
    end = text.find("\n\t\t};", start)
    if start < 0 or end < 0:
        return text
    body = re.sub(r"(?<![.>\w])(_Next|_First|_Last|_Map|_Add)\b", r"this->\1",
                  text[start:end])
    return text[:start] + body + text[end:]


def _functional(text: str) -> str:
    """Disambiguate dependent binder typedefs, including their value casts.

    VC6 accepts _Bfn::second_argument_type(value) without typename; Clang
    rejects it when bind2nd is instantiated. This only repairs the analysis
    mirror's syntax; the original SDK and matching compiler are untouched.
    """
    return re.sub(r"(?<!typename )\b_Bfn::(?:first_argument_type|second_argument_type|result_type)\b",
                  lambda match: "typename " + match.group(0), text)


def _limits(text: str) -> str:
    """VC6 accepts implicit explicit-specialization syntax for numeric_limits.

    Adding template<> names the identical specialization; only the Clang
    include mirror changes, never the headers passed to the retail compiler.
    """
    return re.sub(r"^class _CRTIMP numeric_limits<", "template<> class _CRTIMP numeric_limits<",
                  text, flags=re.M)


def _fstream(text: str) -> str:
    """Qualify stream flags without changing codecvt's in/out member calls."""
    text = _drop_redundant_traits_default(text)
    def qualify(match):
        # <fstream> also calls _Pcvt->in/out while transcoding. Those are
        # codecvt methods, not the inherited stream-mode enumerators.
        if text[:match.start()].rstrip().endswith(('->', '.')):
            return match.group(0)
        return "ios_base::" + match.group(0)
    return re.sub(r"(?<![\w:])(?:in|out|failbit|trunc)(?![\w:])",
                  qualify, text)


def _qualify_ios_enumerators(names):
    """`flags() & unitbuf`, `_Bfl == oct`: <ios> gives ios_base both an
    ENUMERATOR and a same-named std:: manipulator function. cl's lookup
    finds the enumerator; clang finds the manipulator and reports an
    invalid operand. Qualifying picks the entity cl already picked."""
    def apply(text: str) -> str:
        for name in names:
            text = text.replace(f"flags() & {name}", f"flags() & ios_base::{name}")
            text = text.replace(f"== {name}", f"== ios_base::{name}")
        return text
    return apply


def _declare_helpers(text: str, caller: str, helpers: tuple[str, ...]) -> str:
    """VC6 looks up dependent calls at instantiation. Clang needs the STL
    helpers visible when it parses their callers, even with no class argument
    for ADL. Copy each overload's actual signature, including predicates."""
    marker = "// TEMPLATE FUNCTION " + caller
    before, found, tail = text.partition(marker)
    if not found:
        return text
    names = "|".join(map(re.escape, helpers))
    signatures = re.findall(
        rf"^template<[^\n]+> inline\s+[^(){{}};]+?\b(?:{names})\([^;{{}}]*?\)(?=\s*{{)",
        tail, re.MULTILINE)
    declarations = [s + ";" for s in signatures if s + ";" not in before]
    if not declarations:
        return text
    # Keep the caller's documentation attached to its own declaration.
    start = before.rfind("\n") + 1
    return text[:start] + "\n".join(declarations) + "\n" + text[start:]


def _algorithm(text: str) -> str:
    text = _declare_helpers(text, "iter_swap", ("_Iter_swap",))
    return _declare_helpers(text, "sort", (
        "_Sort_0", "_Sort", "_Unguarded_partition", "_Insertion_sort",
        "_Insertion_sort_1", "_Unguarded_insert"))


#: {mirror file name: rewrite}. Every entry states, in its rewrite's
#: docstring, what cl accepts that clang does not.
PATCHES = {
    "algorithm": _algorithm,
    "xutility": lambda t: _declare_helpers(t, "equal", ("mismatch",)),
    "utility": _drop_redundant_traits_default,
    "streambuf": _drop_redundant_traits_default,
    "ios": _drop_redundant_traits_default,
    "xlocale": _template_prefix_specializations,
    "vector": _vector_bool,
    "ostream": lambda t: _qualify_ios_enumerators(
        ("unitbuf", "oct", "hex", "dec"))(_drop_redundant_traits_default(t)),
    "istream": lambda t: _qualify_ios_enumerators(
        ("skipws", "oct", "hex", "dec"))(_drop_redundant_traits_default(t)),
    "sstream": _sstream,
    "fstream": _fstream,
    "limits": _limits,
    "functional": _functional,
    "deque": _deque,
}


def _implicit_int_comparisons(text: str) -> str:
    """afxwin1.inl defines CMenu's comparisons without a return type, which
    cl reads as int (afxwin.h declares them BOOL); Clang requires one."""
    return re.sub(r"_AFXWIN_INLINE CMenu::operator(==|!=)",
                  r"_AFXWIN_INLINE BOOL CMenu::operator\1", text)


def _implicit_int_typedef(text: str) -> str:
    """ocidl.h's `typedef __RPC_FAR *LPFONTEVENTS;` declares an int pointer
    by implicit int, which cl accepts and Clang rejects."""
    return text.replace("typedef __RPC_FAR *LPFONTEVENTS;", "typedef int __RPC_FAR *LPFONTEVENTS;")


def _message_map_handlers(text: str) -> str:
    """afxmsg_.h's message-map entry macros take the handler's address
    unqualified (`&memberFxn`, `&OnCreate`), which cl resolves in the
    enclosing class's scope and Clang rejects. The entries are data
    initializers whose values name nothing, so Clang reads null handlers."""
    return re.sub(r"&(memberFxn|On\w+)\b", "0", text)


#: The staged library headers' rewrites (lowercase_include), as PATCHES.
LIBRARY_PATCHES = {
    "afxwin1.inl": _implicit_int_comparisons,
    "afxmsg_.h": _message_map_handlers,
}
PATCHES["ocidl.h"] = _implicit_int_typedef


def _sized_locked_operands(text: str) -> str:
    """Bink 0.5a's Rad.h writes `lock inc [eax]`/`lock dec [eax]` in its
    Win32 locked counter helpers; cl assembles the bare memory operand as a
    dword, Clang's MS inline assembler rejects the ambiguous size (Miles'
    Mss.h spells the same helpers `dword ptr`). Only the analysis copy gains
    the size; the inline bodies name no entity a game function uses."""
    return re.sub(r"\block (inc|dec) \[eax\]", r"lock \1 dword ptr [eax]", text)


#: Rewrites for project include trees ({repository-relative file: rewrite}).
#: vendor/ stays pristine: lowercase_include gives Clang a symlink mirror of
#: the directory in which only these files are patched copies.
PROJECT_PATCHES = {
    "vendor/bink-0.5a/include/Rad.h": _sized_locked_operands,
}


def clang_bin() -> str | None:
    """The probe binary, or None when clang is absent (outside the nix
    devshell). Extraction degrades to the lexical channel and SAYS SO -
    a missing tool must never look like a TU with no claims."""
    exe = os.environ.get("HOMM3_CLANG") or shutil.which("clang")
    return exe if exe and Path(exe).exists() else None


def _exchange(first: Path, second: Path) -> bool:
    """Use the host's atomic directory swap when the filesystem supports it."""
    import ctypes
    try:
        libc = ctypes.CDLL(None, use_errno=True)
        first_name, second_name = os.fsencode(first), os.fsencode(second)
        if sys.platform == "darwin":
            RENAME_SWAP = 2  # <sys/stdio.h>
            return libc.renamex_np(first_name, second_name, RENAME_SWAP) == 0
        AT_FDCWD, RENAME_EXCHANGE = -100, 2
        return libc.renameat2(AT_FDCWD, first_name, AT_FDCWD, second_name, RENAME_EXCHANGE) == 0
    except (OSError, AttributeError):
        return False


def _publish(destination: Path, want: str, populate) -> Path:
    """`destination` holding `populate`'s tree and a stamp equal to `want`.

    Concurrent clang tools share these trees, and a reader must never see a
    half-built or missing one: a parse that does caches "file not found" as a
    TU's facts. So one process at a time regenerates (an exclusive lock, then
    the stamp is checked again), the tree is built aside and swapped in
    whole, and the old tree is removed only after it is out of the way."""
    stamp = destination / ".mirror-stamp"

    def fresh() -> bool:
        try:
            if stamp.read_text() != want:
                return False
        except OSError:
            return False
        # A tree copied from another checkout keeps a matching stamp while its
        # links still point at the old source: the stamp's first line names
        # the source, so every top-level link must resolve inside it.
        source = want.split("\n", 1)[0]
        if source.startswith("/"):
            for entry in os.scandir(destination):
                if entry.is_symlink() and not os.readlink(entry.path).startswith(source):
                    return False
        return True

    if fresh():
        return destination
    import fcntl
    destination.parent.mkdir(parents=True, exist_ok=True)
    with open(destination.parent / f".{destination.name}.lock", "w") as lock:
        fcntl.flock(lock, fcntl.LOCK_EX)
        if fresh():
            return destination
        tmp = Path(tempfile.mkdtemp(dir=str(destination.parent), prefix=f".{destination.name}-"))
        try:
            populate(tmp)
            (tmp / stamp.name).write_text(want)
            if not destination.exists():
                os.rename(tmp, destination)
            elif not _exchange(tmp, destination):
                aside = Path(tempfile.mkdtemp(dir=str(destination.parent),
                                              prefix=f".{destination.name}-"))
                os.replace(destination, aside / "old")
                os.rename(tmp, destination)
                shutil.rmtree(aside)
        finally:
            shutil.rmtree(tmp, ignore_errors=True)
    return destination


def mirror(project_root=None, toolchain=None) -> Path | None:
    """The generated lowercase, conformance-patched VC6 include tree.

    Regenerated whenever the toolchain root or PATCH_VERSION changes; the
    symlinks cost nothing and only headers requiring conformance fixes are copied."""
    destination = MIRROR if project_root is None else project_root / "build/gen/msvc-include"
    root = (toolchain if toolchain is not None else msvc_dir(project_root or common.HOMM3_DIR)) / "include"
    if not root.is_dir():
        return None
    # Worktrees link their toolchain. Use the same path for the links and
    # the stamp or every Clang scan replaces the mirror under other readers.
    root = root.resolve()

    def mirror_directory(source: Path, destination: Path) -> None:
        for entry in sorted(source.iterdir()):
            target = destination / entry.name.lower()
            if entry.is_dir():
                target.mkdir()
                mirror_directory(entry, target)
            else:
                target.symlink_to(entry)

    def populate(tmp: Path) -> None:
        mirror_directory(root, tmp)
        for name, rewrite in PATCHES.items():
            link = tmp / name
            if not link.exists():
                continue
            text = link.resolve().read_text(errors="replace")
            patched = rewrite(text)
            link.unlink()
            link.write_text(patched)

    return _publish(destination, f"{root}\n{PATCH_VERSION}\n", populate)


def lowercase_include(directory: Path, project_root: Path) -> Path:
    """`directory` itself, or a lowercase symlink mirror of it when it is a
    staged library directory under build/ whose file names are upper case
    (the toolchain's MFC INCLUDE): VC6 resolves
    `#include <afxwin.h>` without regard to case, Clang on Linux does not.
    A project tree holding a PROJECT_PATCHES file becomes a patched mirror."""
    directory = Path(directory)
    patched = _project_patches(directory, Path(project_root))
    if patched:
        return _patched_project_include(directory, Path(project_root), patched)
    # only staged library headers; the project's own trees keep their paths
    staged = Path(project_root) / "build"
    if staged not in directory.parents or not directory.is_dir() or all(
            entry.name == entry.name.lower() and entry.name.lower() not in LIBRARY_PATCHES
            for entry in directory.iterdir()):
        return directory
    key = hashlib.sha256(os.path.realpath(directory).encode()).hexdigest()[:12]
    destination = project_root / "build/gen/include-lower" / f"{directory.name.lower()}-{key}"

    def populate(tmp: Path) -> None:
        for entry in sorted(directory.iterdir()):
            if not entry.is_file():
                continue
            name = entry.name.lower()
            if name in LIBRARY_PATCHES:
                (tmp / name).write_text(LIBRARY_PATCHES[name](entry.read_text(errors="replace")))
            else:
                (tmp / name).symlink_to(entry.resolve())

    return _publish(destination, f"{os.path.realpath(directory)}\n{PATCH_VERSION}\n", populate)


def _project_patches(directory: Path, project_root: Path) -> dict:
    """{file name: rewrite} of PROJECT_PATCHES entries directly in `directory`."""
    try:
        relative = directory.resolve().relative_to(project_root.resolve()).as_posix()
    except ValueError:
        return {}
    return {path.rsplit("/", 1)[-1]: rewrite for path, rewrite in PROJECT_PATCHES.items()
            if path.rsplit("/", 1)[0] == relative}


def _patched_project_include(directory: Path, project_root: Path, patched: dict) -> Path:
    """A mirror of a project include tree whose PROJECT_PATCHES files are
    rewritten copies; every other entry links to the original."""
    key = hashlib.sha256(os.path.realpath(directory).encode()).hexdigest()[:12]
    destination = project_root / "build/gen/include-patched" / f"{directory.name}-{key}"
    digest = hashlib.sha256()
    for name in sorted(patched):
        digest.update(name.encode() + b"\0" + (directory / name).read_bytes())

    def populate(tmp: Path) -> None:
        for entry in sorted(directory.iterdir()):
            if entry.name in patched and entry.is_file():
                (tmp / entry.name).write_text(patched[entry.name](entry.read_text(errors="replace")))
            else:
                (tmp / entry.name).symlink_to(entry.resolve())

    return _publish(destination, f"{os.path.realpath(directory)}\n{PATCH_VERSION}\n"
                                 f"{digest.hexdigest()}\n", populate)


def analysis_includes(project) -> list[Path]:
    """Clang's include path for `project`: the VC6 mirror, then each project
    include through lowercase_include (staged library and patched trees)."""
    mirror_root = mirror(project.root, project.toolchain)
    return ([mirror_root] if mirror_root else []) + [
        lowercase_include(path, project.root) for path in project.includes]


def vc6_source(ci, unit, source, raw=None):
    """Model VC6 loop scope and null pointer comparisons in analysis buffers.

    Use a real local declaration in the same compound statement, only when
    Clang diagnosed a later use of that name. Restrict the rewrite to scalar
    counters with a zero initializer. No body, type or identifier is invented.
    """
    K = ci.CursorKind
    missing = defaultdict(list)
    nulls = []
    for d in unit.diagnostics:
        loc = d.location
        if d.severity < ci.Diagnostic.Error or not loc.file or loc.file.name != str(source):
            continue
        if "undeclared identifier '" in d.spelling or "' does not refer to a value" in d.spelling:
            missing[d.spelling.split("'")[1]].append(loc.offset)
        elif d.spelling.startswith("ordered comparison between pointer and zero"):
            nulls.extend(d.ranges)
    if not missing and not nulls:
        return None

    if raw is None:
        raw = source.read_bytes()
    buf = bytearray(raw)
    edits = []
    for span in nulls:
        offset = span.start.offset
        if raw[offset:span.end.offset] == b"0":
            # Make the implicit null pointer conversion explicit. The original
            # pointer and every name in the condition remain in the expression.
            edits.append((offset, b"(void*)", span.start.line, "null pointer comparison"))

    def counter(child, end):
        loop = child.extent.start
        decl = next(child.get_children(), None)
        if not decl or decl.kind != K.DECL_STMT:
            return
        stop = decl.extent.end.offset - 1
        match = re.fullmatch(rb"for \((?:unsigned )?int (\w+) = 0;", raw[loop.offset:stop + 1])
        if not match:
            return
        name = match[1].decode("ascii")
        if any(child.extent.end.offset <= pos < end for pos in missing.get(name, ())):
            # Leave the declaration at its original byte offset, blank "for ("
            # and resume the loop before the first semicolon.
            buf[loop.offset:loop.offset + 5] = b"     "
            edits.append((stop, b";for(", loop.line, "loop counter " + name))

    def visit(cursor):
        start, end = cursor.extent.start.offset, cursor.extent.end.offset
        if not any(start <= pos < end for positions in missing.values() for pos in positions):
            return
        for child in cursor.get_children():
            if cursor.kind == K.COMPOUND_STMT and child.kind == K.FOR_STMT:
                counter(child, end)
            visit(child)

    if missing:
        for top in unit.cursor.get_children():
            loc = top.location
            if loc.file and loc.file.name == str(source) and top.kind.is_declaration():
                visit(top)

    if not edits:
        return None
    for offset, prefix, _, _ in sorted(edits, reverse=True):
        buf[offset:offset] = prefix
    return bytes(buf), sorted(edits)


def parse_source(index, source: str | Path, args, **options):
    """Forward absolute Unix filenames through clang-cl without interpreting /U, /D, etc."""
    name = str(source)
    if name.startswith("/") and "--driver-mode=cl" in args:
        # libclang adds its own flags, so an option terminator here would also
        # turn those into filenames when /TC or /TP forces the input language.
        name = "/clang:" + name
    return index.parse(name, args=args, **options)


def emit_ir(src: Path, extra_flags: list[str] | None = None, *, profiles=None) -> str | None:
    """Textual LLVM IR for one TU, or None when clang cannot read it.

    None is never silent at the call site: a TU whose IR is missing keeps
    the lexical channel and is REPORTED, because a probe that quietly
    contributed zero names would shrink the denominator of every later
    count."""
    from homm3.core.compiler_profile import Profiles
    from homm3.core.project import Project
    profiles = profiles or Profiles(Project(common.HOMM3_DIR))
    exe, inc = clang_bin(), profiles.mirror
    if exe is None or inc is None:
        return None
    with tempfile.TemporaryDirectory() as td:
        out = Path(td) / "tu.ll"
        cmd = [exe, *profiles.for_source(src), *(extra_flags or []),
               "-Xclang", "-emit-llvm", "-o", str(out), "-c", "--", str(src)]
        try:
            subprocess.run(cmd, capture_output=True, text=True, timeout=300)
        except (OSError, subprocess.SubprocessError):
            return None
        if not out.is_file() or not out.stat().st_size:
            return None
        return out.read_text(errors="replace")
