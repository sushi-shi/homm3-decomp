"""Clang arguments for the game's translation units, read from its CMake project.

src/Game/CMakeLists.txt lists every unit of the game with its Visual C++ 6.0
profile. Clang reads the same sources with that profile's preprocessor,
language, exception and calling-convention switches; code-generation switches
are dropped. Clang only reads names, types and initializer extents here; the
host compiler evaluates the initializers.

VC6 ships its headers in upper case (`BITSET`, `VECTOR`) and its library
predates the standard it targets. `mirror()` builds a lower-case symlink tree
of the toolchain's include directory in the build directory and rewrites the
few headers Clang cannot parse (see PATCHES). The toolchain itself is never
modified.
"""
from __future__ import annotations

import os
from pathlib import Path
import re
import shutil
import tempfile

TARGET = 'i686-pc-windows-msvc'
MSC_VER = '1200'
PROJECT = Path('src/Game/CMakeLists.txt')
# Headers that are not units of their own are read with the game's main profile.
HEADER_PROFILE = 'game_o2_mt_gr_windows'


def _calls(text, name):
    for match in re.finditer(rf'^{name}\(([^)]*)\)', text, re.M):
        words = match.group(1).split()
        if words[0] != 'Heroes3':
            raise ValueError(f'{PROJECT}: {name} for {words[0]}, expected Heroes3')
        yield words[1:]


class Project:
    """The game project's include directories, profiles and units."""

    path = PROJECT

    def __init__(self, root: Path):
        self.root = root.resolve()
        folder = self.root / PROJECT.parent
        text = (self.root / PROJECT).read_text()
        directories, = _calls(text, 'homm3_include_directories')
        self.includes = [(folder / d).resolve() for d in directories]
        self.profiles = {name: flags for name, *flags in _calls(text, 'homm3_profile')}
        self.units = {}
        for words in _calls(text, 'homm3_units'):
            for source, profile in zip(words[::2], words[1::2]):
                if profile not in self.profiles:
                    raise ValueError(f'{PROJECT}: {source} has no profile {profile}')
                self.units[(folder / source).resolve()] = profile
        if HEADER_PROFILE not in self.profiles:
            raise ValueError(f'{PROJECT}: no profile {HEADER_PROFILE}')

    def arguments(self, path: Path, system: list[Path]) -> list[str]:
        """Clang arguments for one source file or standalone header."""
        profile = self.units.get(path.resolve())
        flags = list(self.profiles[profile or HEADER_PROFILE])
        if profile is None:
            flags.append('/TP')
        args = ['--driver-mode=cl', f'--target={TARGET}',
                '-fms-compatibility', '-fms-extensions',
                f'-fms-compatibility-version={MSC_VER}', '-Wno-everything']
        for flag in flags:
            if flag == '/GX':
                args.append('/EHsc')
            elif flag in ('/ML', '/MLd'):
                # Clang has no single-threaded CRT switch and defaults to _MT.
                args.extend(['/U_MT', '/U_DLL'])
                if flag == '/MLd':
                    args.append('/D_DEBUG')
            elif flag in ('/Gr', '/Gd', '/Gz', '/TC', '/TP', '/MT', '/MD', '/MTd', '/MDd') \
                    or flag.startswith(('/D', '/U', '/FI', '/Zp', '/EH')):
                args.append(flag)
        for include in [*system, *self.includes]:
            args.extend(['-imsvc', str(include)])
        return args


class Profiles:
    """Clang arguments by source path, with the VC6 headers mirrored at `mirror_dir`."""

    def __init__(self, root: Path, mirror_dir: Path):
        self.project = Project(root)
        self.system = [mirror(toolchain_include(), mirror_dir)]

    def for_source(self, path: Path) -> list[str]:
        return self.project.arguments(path, self.system)


def toolchain_include() -> Path:
    """The VC6 SP3 include directory the Nix shell names in HOMM3_MSVC_DIR."""
    folder = os.environ.get('HOMM3_MSVC_DIR')
    if not folder:
        raise SystemExit('HOMM3_MSVC_DIR is not set: run cargo inside `nix develop`')
    include = Path(folder) / 'include'
    if not include.is_dir():
        raise SystemExit(f'HOMM3_MSVC_DIR has no include directory: {include}')
    return include


def _drop_redundant_traits_default(text: str) -> str:
    """VC6 repeats `= char_traits<_E>` on every redeclaration of the stream
    templates; <iosfwd> is the primary and keeps it. cl tolerates the repeat,
    Clang rejects it (`template parameter redefines default argument`)."""
    return text.replace('class _Tr = char_traits<_E> >', 'class _Tr >')


def _template_prefix_specializations(text: str) -> str:
    """VC6 writes explicit specializations without the `template<>` C++
    requires (`class _CRTIMP ctype<char> : ...`)."""
    return re.sub(r'^class _CRTIMP (codecvt<wchar_t, char, mbstate_t>'
                  r'|ctype<char>)', r'template<> class _CRTIMP \1',
                  text, flags=re.M)


def _vector_bool(text: str) -> str:
    """Two VC6-isms in <vector>'s vector<bool>: the specialization lacks
    `template<>`, and `const_iterator(const iterator&)` reads members of the
    nested `iterator` before it is complete. cl delays the inline body; Clang
    does not. The converting constructor is dropped from the mirror."""
    text = text.replace('\nclass vector<_Bool, _Bool_allocator> {',
                        '\ntemplate<> class vector<_Bool, _Bool_allocator> {')
    return text.replace('\t\tconst_iterator(const iterator& _X)\n'
                        '\t\t\t: _Off(_X._Off), _Ptr(_X._Ptr) {}\n', '')


def _sstream(text: str) -> str:
    """VC6 repeats both default template arguments from <iosfwd> on the four
    string-stream definitions, and finds `in`/`out` through their dependent
    stream bases. Clang rejects the repeated defaults and does not perform
    that legacy dependent-base lookup."""
    text = text.replace(
        '\tclass _Tr = char_traits<_E>,\n\tclass _A = allocator<_E> >',
        '\tclass _Tr,\n\tclass _A >')
    text = text.replace('openmode _M = in)', 'openmode _M = ios_base::in)')
    text = text.replace('_Sb(_M | in)', '_Sb(_M | ios_base::in)')
    text = text.replace('openmode _M = out)', 'openmode _M = ios_base::out)')
    text = text.replace('_Sb(_M | out)', '_Sb(_M | ios_base::out)')
    text = text.replace('openmode _W = in | out)',
                        'openmode _W = ios_base::in | ios_base::out)')
    return text


def _functional(text: str) -> str:
    """VC6 accepts _Bfn::second_argument_type(value) without typename; Clang
    rejects it when bind2nd is instantiated."""
    return re.sub(r'(?<!typename )\b_Bfn::(?:first_argument_type|second_argument_type|result_type)\b',
                  lambda match: 'typename ' + match.group(0), text)


def _limits(text: str) -> str:
    """VC6 accepts numeric_limits specializations without `template<>`."""
    return re.sub(r'^class _CRTIMP numeric_limits<', 'template<> class _CRTIMP numeric_limits<',
                  text, flags=re.M)


def _fstream(text: str) -> str:
    """Qualify stream flags without changing codecvt's in/out member calls."""
    text = _drop_redundant_traits_default(text)

    def qualify(match):
        # <fstream> also calls _Pcvt->in/out while transcoding. Those are
        # codecvt methods, not the inherited stream-mode enumerators.
        if text[:match.start()].rstrip().endswith(('->', '.')):
            return match.group(0)
        return 'ios_base::' + match.group(0)
    return re.sub(r'(?<![\w:])(?:in|out|failbit|trunc)(?![\w:])', qualify, text)


def _qualify_ios_enumerators(names):
    """`flags() & unitbuf`, `_Bfl == oct`: <ios> gives ios_base both an
    enumerator and a same-named std:: manipulator. cl finds the enumerator;
    Clang finds the manipulator and reports an invalid operand."""
    def apply(text: str) -> str:
        for name in names:
            text = text.replace(f'flags() & {name}', f'flags() & ios_base::{name}')
            text = text.replace(f'== {name}', f'== ios_base::{name}')
        return text
    return apply


#: {mirror file name: rewrite}. Each rewrite says what cl accepts that Clang does not.
PATCHES = {
    'utility': _drop_redundant_traits_default,
    'streambuf': _drop_redundant_traits_default,
    'ios': _drop_redundant_traits_default,
    'xlocale': _template_prefix_specializations,
    'vector': _vector_bool,
    'ostream': lambda t: _qualify_ios_enumerators(
        ('unitbuf', 'oct', 'hex', 'dec'))(_drop_redundant_traits_default(t)),
    'istream': lambda t: _qualify_ios_enumerators(
        ('skipws', 'oct', 'hex', 'dec'))(_drop_redundant_traits_default(t)),
    'sstream': _sstream,
    'fstream': _fstream,
    'limits': _limits,
    'functional': _functional,
}
PATCH_VERSION = 1


def mirror(include: Path, destination: Path) -> Path:
    """The lower-case, patched copy of `include` at `destination`.

    Rebuilt when the toolchain or PATCH_VERSION changes; untouched headers are
    symlinks."""
    stamp = destination / '.mirror-stamp'
    want = f'{os.path.realpath(include)}\n{PATCH_VERSION}\n'
    if stamp.is_file() and stamp.read_text() == want:
        return destination
    destination.parent.mkdir(parents=True, exist_ok=True)
    tmp = Path(tempfile.mkdtemp(dir=str(destination.parent)))

    def mirror_directory(source: Path, target: Path) -> None:
        for entry in sorted(source.iterdir()):
            link = target / entry.name.lower()
            if entry.is_dir():
                link.mkdir()
                mirror_directory(entry, link)
            else:
                link.symlink_to(entry)
    mirror_directory(include, tmp)
    for name, rewrite in PATCHES.items():
        link = tmp / name
        if not link.exists():
            continue
        text = link.resolve().read_text(errors='replace')
        link.unlink()
        link.write_text(rewrite(text))
    (tmp / stamp.name).write_text(want)
    if destination.is_dir():
        shutil.rmtree(destination)
    tmp.replace(destination)
    return destination
