#!/usr/bin/env python3
"""Stage a Windows x86 SDK for clang-cl from the local VC6 SP3 installation.

Only generated copies change. The original C++ library layouts, inline
implementations and MFC handler addresses are needed by the VC6 binaries.
"""

import argparse
from pathlib import Path
import re
import struct
import subprocess
import tempfile

import retail_inputs


def write_if_changed(path, data):
    if path.is_file() and path.read_bytes() == data:
        return
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(data)


def declare_helpers(text, caller, names):
    # Clang needs these helpers visible before their first template call.
    # Take each overload, including its predicate, from the installed header.
    before, after = text.split("// TEMPLATE FUNCTION " + caller, 1)
    declarations = re.findall(
        rf"^template<[^\n]+> inline\s+[^(){{}};]+?\b(?:{names})\([^;{{}}]*?\)(?=\s*{{)",
        after, re.MULTILINE)
    start = before.rfind("\n") + 1
    return text[:start] + "".join(s + ";\n" for s in declarations) + text[start:]


def facet_ids(text, types):
    # LIBCPMT's locale.obj defines the standard facets' IDs. Without
    # extern template, Clang emits a second set in every stream user.
    ids = "".join(f"extern template locale::id {name}::id;\n" for name in types)
    return text.replace("_STD_END", "#ifndef _DLL\n" + ids + "#endif\n_STD_END")


def adapt_header(name, text):
    # <iosfwd> already supplied these stream template defaults.
    if name in ("utility", "streambuf", "ios", "istream", "ostream", "fstream"):
        text = text.replace("class _Tr = char_traits<_E> >", "class _Tr >")
    if name in ("istream", "ostream"):
        text = re.sub(r"(flags\(\) & |== )(unitbuf|skipws|oct|hex|dec)\b",
                      r"\1ios_base::\2", text)
    elif name == "fstream":
        # Preserve member calls to codecvt::in and codecvt::out.
        text = re.sub(r"(?<!->)(?<![\w:.])(in|out|failbit|trunc)\b", r"ios_base::\1", text)
    elif name == "sstream":
        text = text.replace("class _Tr = char_traits<_E>,\n\tclass _A = allocator<_E> >",
                            "class _Tr,\n\tclass _A >")
        text = re.sub(r"(?<= = | \| )(in|out)\b", r"ios_base::\1", text)
    elif name == "xlocale":
        text = re.sub(r"^class _CRTIMP (codecvt<wchar_t, char, mbstate_t>|ctype<char>)",
                      r"template<> class _CRTIMP \1", text, flags=re.MULTILINE)
        text = facet_ids(text, ["codecvt<char, char, int>", "ctype<wchar_t>"])
    elif name == "xlocnum":
        text = facet_ids(text, [f"{kind}<{char}>"
                                for kind in ("numpunct", "num_get", "num_put")
                                for char in ("char", "wchar_t")])
    elif name == "limits":
        text = text.replace("class _CRTIMP numeric_limits<",
                            "template<> class _CRTIMP numeric_limits<")
    elif name == "vector":
        text = text.replace("class vector<_Bool, _Bool_allocator> {",
                            "template<> class vector<_Bool, _Bool_allocator> {")
        # Qualify the nested iterator and define the converting constructor
        # only after the nested class is complete.
        original = "const_iterator(const iterator& _X)\n\t\t\t: _Off(_X._Off), _Ptr(_X._Ptr) {}"
        marker = "typedef vector<_Bool, _Bool_allocator> _Bvector;"
        text = text.replace(original, "const_iterator(const vector::iterator& _X);")
        text = text.replace(marker, marker + "\n"
                            "inline _Bvector::const_iterator::const_iterator("
                            "const _Bvector::iterator& _X)\n"
                            "    : _Off(_X._Off), _Ptr(_X._Ptr) {}")
    elif name == "deque":
        # The nested iterator inherits its state from a dependent base.
        start = text.index("\tclass iterator : public const_iterator {")
        end = text.index("\n\t\t};", start)
        body = re.sub(r"(?<![.>\w])(_Next|_First|_Last|_Map|_Add)\b",
                      r"this->\1", text[start:end])
        text = text[:start] + body + text[end:]
    elif name == "functional":
        text = re.sub(r"(?<!typename )\b_Bfn::(first_argument_type|second_argument_type|result_type)\b",
                      r"typename _Bfn::\1", text)
    elif name == "xutility":
        text = declare_helpers(text, "equal", "mismatch")
    elif name == "algorithm":
        text = declare_helpers(text, "iter_swap", "_Iter_swap")
        text = declare_helpers(text, "sort",
                               "_Sort_0|_Sort|_Unguarded_partition|_Insertion_sort|"
                               "_Insertion_sort_1|_Unguarded_insert")
    elif name == "assert.h":
        # The expression and file passed by assert() are string literals.
        text = text.replace("_assert(void *, void *, unsigned)",
                            "_assert(const void *, const void *, unsigned)")
    elif name == "ocidl.h":
        text = text.replace("typedef __RPC_FAR *LPFONTEVENTS;",
                            "typedef IFontEventsDisp __RPC_FAR *LPFONTEVENTS;")
    elif name == "afxwin1.inl":
        text = re.sub(r"_AFXWIN_INLINE CMenu::operator(==|!=)",
                      r"_AFXWIN_INLINE BOOL CMenu::operator\1", text)
    elif name == "afxwin.h":
        # MFC's handler macros form member pointers. Each message map
        # needs its actual class name in scope for the qualified address.
        text = text.replace("#define DECLARE_MESSAGE_MAP() \\\n",
                            "#define DECLARE_MESSAGE_MAP() \\\nprivate: struct _AfxMapOwner; \\\n")
        text = text.replace("#define BEGIN_MESSAGE_MAP(theClass, baseClass) \\\n",
                            "#define BEGIN_MESSAGE_MAP(theClass, baseClass) \\\n"
                            "    struct theClass::_AfxMapOwner { typedef theClass Type; }; \\\n")
    elif name == "afxmsg_.h":
        text = re.sub(r"&(memberFxn|On\w+)\b", r"&_AfxMapOwner::Type::\1", text)
    elif name == "Rad.h":
        # The assembler needs the size of Bink's 32-bit locked counters.
        text = re.sub(r"\block (inc|dec) \[eax\]", r"lock \1 dword ptr [eax]", text)
    return text


def sdk_exports(data):
    # The COFF archive's first linker member maps symbols to objects.
    # Its offsets are big endian, unlike the little-endian x86 objects.
    # The archive signature takes 8 bytes and each member header takes 60.
    index = data[68:68 + int(data[56:66])]
    count, = struct.unpack_from(">I", index)
    offsets = struct.unpack_from(f">{count}I", index, 4)
    symbols = index[4 + 4 * count:].split(b"\0")
    dll = data[offsets[0]:offsets[0] + 16].decode("ascii").rstrip(" /")
    exports = []
    for offset, symbol in zip(offsets, symbols):
        if not symbol.startswith(b"__imp__"):
            continue
        name = symbol[7:].decode("ascii")
        # These SDK DLLs use stdcall names and ordinal-only exports. Read
        # IMAGE_ORDINAL_FLAG32 from each object's import address table.
        obj = offset + 60
        sections, = struct.unpack_from("<H", data, obj + 2)
        for i in range(sections):
            tag, raw = struct.unpack_from("<8s12xI", data, obj + 20 + i * 40)
            if tag == b".idata$5":
                thunk, = struct.unpack_from("<I", data, obj + raw)
                if thunk & 0x80000000:
                    name += f" @{thunk & 0xffff} NONAME"
                exports.append(name)
                break
        else:
            raise ValueError(f"{dll}: missing import thunk for {name}")
    return dll, exports


def write_imports(dlltool, library, dll, names):
    definition = library.with_suffix(".def")
    definition.write_text(f"LIBRARY {dll}\nEXPORTS\n" + "\n".join(names) + "\n")
    subprocess.run([dlltool, "-m", "i386", "-k", "-d", definition,
                    "-l", library], check=True)


def library_bytes(path, objcopy, dlltool):
    name = path.name.lower()
    if name in ("uuid.lib", "nafxcw.lib"):
        # LLD cannot read VC6's CodeView symbol records (C7 and C11).
        with tempfile.TemporaryDirectory() as tmp:
            library = Path(tmp) / name
            subprocess.run([objcopy, "--remove-section=.debug$S", path, library], check=True)
            return library.read_bytes()
    if name in ("ddraw.lib", "comctl32.lib", "oleaut32.lib", "olepro32.lib"):
        # LLD can point a long-format descriptor at the terminator after
        # its last thunk. Regenerate short records for these older DLLs.
        with tempfile.TemporaryDirectory() as tmp:
            library = Path(tmp) / name
            write_imports(dlltool, library, *sdk_exports(path.read_bytes()))
            return library.read_bytes()
    return path.read_bytes()


def stage_tree(sources, destination, *, library_tools=None, lowercase=True):
    # Later MFC headers and libraries override the base VC6 installation.
    # Select each winner before writing, so reconfiguring leaves mtimes alone.
    files = {}
    for source in sources:
        if not source.is_dir():
            raise FileNotFoundError(f"Missing SDK directory {source}")
        for path in source.rglob("*"):
            if not path.is_file() or (library_tools and path.suffix.lower() != ".lib"):
                continue
            relative = path.relative_to(source).as_posix()
            files[relative.lower() if lowercase else relative] = path

    for relative, path in files.items():
        target = destination / relative
        data = library_bytes(path, *library_tools) if library_tools else path.read_bytes()
        if path.suffix.lower() in ("", ".h", ".inl"):
            text = data.decode("latin1").replace("\r\n", "\n")
            data = adapt_header(target.name, text).encode("latin1")
        write_if_changed(target, data)


def stage_runtime(lib, llvm_ar, dlltool, manifests):
    # Both the console and GUI startup objects define __amsg_exit.
    # Give the GUI entry point to LLD before it searches the CRT archive.
    crt = lib / "libcmt.lib"
    members = subprocess.check_output([llvm_ar, "t", crt], text=True).splitlines()
    startup, = (m for m in members if m.replace("\\", "/").split("/")[-1].lower() == "wincrt0.obj")
    write_if_changed(lib / "wincrt0.obj", subprocess.check_output([llvm_ar, "p", crt, startup]))

    # The VC6 CRT predates Clang's C++ exception records, so use the x86
    # Visual C++ 2015+ redistributable for both raising and unwinding.
    with tempfile.TemporaryDirectory(dir=lib) as tmp:
        folder = Path(tmp)
        write_imports(dlltool, folder / "vcruntime140.lib", "VCRUNTIME140.dll",
                      ["__CxxFrameHandler3", "_CxxThrowException@8"])

        # The vendor exports keep their leading underscores and @ suffixes.
        rows = retail_inputs.read_manifest(manifests / retail_inputs.IMPORTS_MANIFEST)
        retail_inputs.vendor_libraries(rows, retail_inputs.IMAGES["game"]["vendor"],
                                       folder, short_imports=True)
        for library in folder.glob("*.lib"):
            write_if_changed(lib / library.name, library.read_bytes())


def subdir(parent, name):
    return next((p for p in parent.iterdir() if p.name.lower() == name), parent / name)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--vc6", type=Path, required=True)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--mfc", type=Path, help="Additional MFC 4.2 SP3 headers and libraries")
    parser.add_argument("--llvm-ar", default="llvm-ar")
    parser.add_argument("--llvm-dlltool", default="llvm-dlltool")
    args = parser.parse_args()
    mfc = [subdir(args.vc6, "mfc")]
    if args.mfc:
        mfc.append(args.mfc)
    library_tools = Path(args.llvm_ar).with_name("llvm-objcopy"), args.llvm_dlltool
    for roots, out in [([args.vc6], args.out), (mfc, args.out / "mfc")]:
        stage_tree([subdir(r, "include") for r in roots], out / "include")
        stage_tree([subdir(r, "lib") for r in roots], out / "lib", library_tools=library_tools)
    project = Path(__file__).resolve().parents[1]
    stage_tree([project / "vendor/bink-0.5a/include"], args.out / "bink", lowercase=False)
    stage_runtime(args.out / "lib", args.llvm_ar, args.llvm_dlltool, project / "cmake")


if __name__ == "__main__":
    main()
