#!/usr/bin/env python3
"""dsp2vcxproj - upgrade Visual C++ 6 workspaces and projects to MSBuild.

    python3 dsp2vcxproj.py Heroes3.dsw --toolset v143 --out DIR --report
    python3 dsp2vcxproj.py zlibvc.dsp

Reads a Developer Studio workspace (`.dsw`, with the `.dsp` files it names)
or one project (`.dsp`) and writes a solution (`.sln`), and for every project
a `.vcxproj` and a `.vcxproj.filters`, in the form Visual Studio 2017 to 2022
store. Microsoft's own upgrader for these files was last part of Visual
Studio 2019; this module replaces the part of it that reads the old format.

One file, standard library only: copy it anywhere. The parts, in file order:

    Report                      what the upgrade changed, dropped or kept as text
    words, parse_dsp, parse_dsw the file formats, as Developer Studio 5/6 write them
    *_options, evaluate         an `# ADD`/`# SUBTRACT` line as options; a file's
                                options over its project's
    map_cl, map_link, ...       options -> MSBuild metadata
    convert, write              the upgrade; Conversion.files holds the output
    main                        the command line

What is read: configurations (`!IF "$(CFG)" == ...` blocks), `# PROP`,
`# ADD`/`# SUBTRACT` for CPP, RSC, MTL, BSC32, LINK32 and LIB32, groups and
their filters, per-file settings inside and outside configuration blocks,
`Exclude_From_Build`, custom build steps, pre-link and post-build steps, the
target types Application, Console Application, Dynamic-Link Library, Static
Library, External Target and Generic Project, and a workspace's project
dependencies. `# ADD BASE` lines, which hold the wizard's settings for the
IDE's Reset button, and the cached header dependencies (`DEP_CPP_...`) do
not describe the build and are skipped.

What the result is: a description of the same projects for a current Visual
Studio. It is not a promise that they build; `LIMITS` says why. Every option
that has no exact modern equivalent, every option kept as text and every
per-file setting is listed in the report (`Conversion.report`).

Not verified by the author: no file this module writes has been opened in
Visual Studio or evaluated by MSBuild. The XML follows the shape Visual
Studio 2022 writes and is tested for that shape only.
"""
from __future__ import annotations

import argparse
import ntpath
import os
import re
import sys
import uuid
from dataclasses import dataclass, field

__all__ = ["convert", "write", "parse_dsp", "parse_dsw", "Conversion", "Report", "main"]

EOL = "\r\n"
BOM = b"\xef\xbb\xbf"
XMLNS = "http://schemas.microsoft.com/developer/msbuild/2003"
CPP_PROJECT_TYPE = "{8BC9CEB8-8B4A-11D0-8D11-00A0C91BC942}"
_NAMESPACE = uuid.uuid5(uuid.NAMESPACE_URL, "urn:dsp2vcxproj")

#: Low byte of a TARGTYPE code -> MSBuild ConfigurationType.
TARGET_TYPES = {
    0x01: "Application",        # "Win32 (x86) Application" 0x0101
    0x02: "DynamicLibrary",     # "Win32 (x86) Dynamic-Link Library" 0x0102
    0x03: "Application",        # "Win32 (x86) Console Application" 0x0103
    0x04: "StaticLibrary",      # "Win32 (x86) Static Library" 0x0104
    0x06: "Makefile",           # "Win32 (x86) External Target" 0x0106
    0x0a: "Utility",            # "Win32 (x86) Generic Project" 0x010a
}
TARGET_EXTENSIONS = {"Application": ".exe", "DynamicLibrary": ".dll", "StaticLibrary": ".lib"}
X86 = 0x01                      # high byte of a TARGTYPE code; 0x06 is Alpha, ...

#: Toolset -> (ToolsVersion attribute or None, VCProjectVersion or None, the
#: .sln's comment line, its VisualStudioVersion), as that Visual Studio writes them.
TOOLSETS = {
    "v120": ("12.0", None, "# Visual Studio 2013", "12.0.40629.0"),
    "v140": ("14.0", None, "# Visual Studio 14", "14.0.25420.1"),
    "v141": ("15.0", "15.0", "# Visual Studio 15", "15.0.28307.1300"),
    "v142": (None, "16.0", "# Visual Studio Version 16", "16.0.31105.61"),
    "v143": (None, "17.0", "# Visual Studio Version 17", "17.0.31903.59"),
}

ITEM_TYPES = {
    "ClCompile": (".c", ".cpp", ".cxx", ".cc", ".cp", ".c++"),
    "ClInclude": (".h", ".hpp", ".hxx", ".hh", ".h++", ".hm", ".inl", ".inc", ".ipp"),
    "ResourceCompile": (".rc",),
    "Midl": (".idl", ".odl"),
    "Library": (".lib",),
    "Object": (".obj", ".res"),
}
#: The tool whose `# ADD` lines apply to an item.
ITEM_TOOLS = {"ClCompile": "CPP", "ResourceCompile": "RSC", "Midl": "MTL"}
ITEM_ORDER = ["ClCompile", "ClInclude", "ResourceCompile", "Midl", "CustomBuild",
              "Library", "Object", "None"]

LIMITS = """\
The upgraded files describe the Visual C++ 6 projects for a current Visual
Studio: the same sources, groups, configurations, options and dependencies.
That is a correct project description for browsing the code and for porting
work. It is not a guaranteed build, and never the same object code:

- A current compiler does not accept Visual C++ 6 source unchanged. A
  variable declared in a `for` statement was visible behind the loop;
  `<iostream.h>`, `<fstream.h>` and the other pre-standard stream headers no
  longer exist; `wchar_t` is a built-in type now, not `unsigned short`;
  templates, `typename` and name lookup follow the standard.
- Projects that use MFC were written against MFC 4.2. The current MFC has
  other signatures, removed classes and other library names.
- The runtime libraries changed: there is no single-threaded C runtime
  (`/ML`, `LIBC.LIB`), and library names a project lists or excludes by hand
  (`LIBC`, `MSVCRT`, `nafxcw`) may no longer name what it meant.
- A current linker and MSBuild add what Visual C++ 6 never did where the
  project is silent: address-space randomization, data-execution prevention,
  safe exception handlers, an embedded manifest, buffer security checks,
  SSE2 code generation.
- The files were written without Visual Studio or MSBuild at hand. That
  Visual Studio opens them without a migration prompt and that MSBuild
  evaluates every item as intended is not verified."""


# --- report ------------------------------------------------------------------

APPROXIMATED = "approximated"    # mapped, with a difference in meaning
DROPPED = "dropped"              # no modern equivalent; not carried over
VERBATIM = "verbatim"            # kept as text in AdditionalOptions
STRUCTURE = "structure"          # configurations, files, steps, dependencies
PER_FILE = "per-file"            # a file's own settings
_SECTIONS = [
    (APPROXIMATED, "Options without an exact modern equivalent"),
    (DROPPED, "Options dropped"),
    (VERBATIM, "Options kept as text (`AdditionalOptions`)"),
    (PER_FILE, "Per-file settings"),
    (STRUCTURE, "Other"),
]


@dataclass(frozen=True)
class Note:
    project: str        # "" for the workspace
    kind: str
    subject: str        # the option or the file-setting lines
    text: str
    configuration: str = ""
    file: str = ""


@dataclass
class Report:
    """What the upgrade could not carry over one to one."""
    source: str = ""
    solution: str = ""
    toolset: str = ""
    notes: list[Note] = field(default_factory=list)
    projects: list[tuple[str, str, str, list[tuple[str, str]]]] = field(default_factory=list)
    written: list[str] = field(default_factory=list)

    def add(self, project, kind, subject, text, configuration="", file=""):
        note = Note(project, kind, subject, text, configuration, file)
        if note not in self.notes:
            self.notes.append(note)

    def of(self, project: str | None = None, kind: str | None = None) -> list[Note]:
        return [note for note in self.notes
                if (project is None or note.project == project)
                and (kind is None or note.kind == kind)]

    def _section(self, project: str, kind: str, configurations: list[str]) -> list[str]:
        merged: dict[tuple[str, str], tuple[list[str], list[str]]] = {}
        for note in self.of(project, kind):
            where, files = merged.setdefault((note.subject, note.text), ([], []))
            if note.configuration and note.configuration not in where:
                where.append(note.configuration)
            if note.file and note.file not in files:
                files.append(note.file)
        lines = []
        for (subject, text), (where, files) in merged.items():
            line = f"- `{subject}`: {text}" if subject else f"- {text}"
            if where and len(where) < len(configurations):
                line += f" [{', '.join(where)}]"
            if files:
                count = f"{len(files)} files" if len(files) > 1 else "1 file"
                line += f" ({count}: {', '.join(files)})"
            lines.append(line)
        return lines

    def markdown(self) -> str:
        out = [f"# Upgrade report: {self.source} -> {self.solution}", "",
               f"Platform toolset `{self.toolset}`, platform `Win32`.", "",
               "## What this upgrade is and is not", "", LIMITS, ""]
        if self.written:
            out += ["## Files", ""] + [f"- `{path}`" for path in self.written] + [""]
        workspace = self._section("", STRUCTURE, [])
        if workspace:
            out += ["## Workspace", ""] + workspace + [""]
        for name, source, target, configurations in self.projects:
            out += [f"## Project {name}", "", f"`{source}` -> `{target}`", ""]
            if configurations:
                out += ["Configurations: " + "; ".join(
                    f"`{new}|Win32` (was \"{old}\")" for old, new in configurations), ""]
            names = [new for _old, new in configurations]
            empty = True
            for kind, title in _SECTIONS:
                lines = self._section(name, kind, names)
                if lines:
                    out += [f"### {title}", ""] + lines + [""]
                    empty = False
            if empty:
                out += ["Every setting has an exact equivalent.", ""]
        return "\n".join(out).rstrip("\n") + "\n"


# --- the file formats ----------------------------------------------------------

def decode(data: bytes, encoding: str = "cp1252") -> str:
    """Project files are ASCII or in the author's ANSI code page."""
    for name in ("utf-8-sig", encoding):
        try:
            return data.decode(name)
        except (UnicodeDecodeError, LookupError):
            continue
    return data.decode("latin-1")


def words(text: str, escapes: bool = False) -> list[tuple[str, str]]:
    """The words of an option line as (value without quotes, as written).

    Quotes group; `\\"` is a quote inside a value (`/D "A=\\"x\\""`) unless a
    blank or the end of the line follows, where it is a path's last backslash
    before the closing quote (`/I "..\\inc\\"`). With `escapes` such a quote
    keeps its backslash, the spelling a tool's command line needs."""
    out, index, size = [], 0, len(text)
    while index < size:
        if text[index].isspace():
            index += 1
            continue
        start, value, quoted = index, [], False
        while index < size and (quoted or not text[index].isspace()):
            char = text[index]
            if char == "\\" and text[index + 1:index + 2] == '"':
                behind = text[index + 2:index + 3]
                if quoted and (behind == "" or behind.isspace()):
                    value.append("\\")          # ...\" closes the quoted path
                    index += 1
                    continue
                value.append('\\"' if escapes else '"')
                index += 2
                continue
            if char == '"':
                quoted = not quoted
            else:
                value.append(char)
            index += 1
        out.append(("".join(value), text[start:index]))
    return out


@dataclass
class CustomBuild:
    description: str = ""
    macros: dict[str, list[str]] = field(default_factory=dict)   # name -> lines
    rules: list[tuple[list[str], list[str], list[str]]] = field(default_factory=list)
    # each rule: (outputs, dependencies, commands), as written


@dataclass
class Settings:
    """The settings of one scope: a project or a file, for every
    configuration (outside `!IF`) or for one."""
    props: dict[str, str] = field(default_factory=dict)
    base_props: dict[str, str] = field(default_factory=dict)
    tools: list[tuple[str, str, str]] = field(default_factory=list)   # (ADD|SUBTRACT, tool, text)
    base_tools: list[tuple[str, str, str]] = field(default_factory=list)
    custom: CustomBuild | None = None
    events: dict[str, str] = field(default_factory=dict)     # PostBuild_Cmds -> text
    event_macros: dict[str, str] = field(default_factory=dict)   # the block's other macros
    macros: dict[str, str] = field(default_factory=dict)     # CPP -> cl.exe, USERDEP__X -> ...

    def lines(self) -> list[str]:
        """The tool lines as a .dsp spells them, for the report."""
        return [f"# {op} {tool} {text}" for op, tool, text in self.tools]


@dataclass
class Group:
    path: tuple[str, ...]
    filter: str = ""


@dataclass
class SourceFile:
    path: str                                   # as the .dsp spells it
    group: tuple[str, ...] = ()
    common: Settings = field(default_factory=Settings)
    configurations: dict[str, Settings] = field(default_factory=dict)

    def settings(self, configuration: str) -> list[Settings]:
        found = [self.common]
        if configuration in self.configurations:
            found.append(self.configurations[configuration])
        return found


@dataclass
class DspProject:
    name: str = ""
    path: str = ""
    version: str = ""
    target_types: dict[str, int] = field(default_factory=dict)   # title -> code
    default: str = ""                                            # CFG=
    based_on: dict[str, str] = field(default_factory=dict)       # configuration -> title
    names: list[str] = field(default_factory=list)               # `# Name` lines
    common: Settings = field(default_factory=Settings)
    configurations: dict[str, Settings] = field(default_factory=dict)
    groups: list[Group] = field(default_factory=list)
    files: list[SourceFile] = field(default_factory=list)
    unread: list[tuple[int, str]] = field(default_factory=list)  # (line number, line)

    def all_configurations(self) -> list[str]:
        """Full configuration names, in the file's order: the target's
        `# Name` lines; in a file without them, what else names one."""
        if self.names:
            return list(self.names)
        found: list[str] = []
        for name in list(self.based_on) + list(self.configurations):
            if name not in found:
                found.append(name)
        return found or ([self.default] if self.default else [])

    def settings(self, configuration: str) -> list[Settings]:
        found = [self.common]
        if configuration in self.configurations:
            found.append(self.configurations[configuration])
        return found

    def target_code(self, configuration: str) -> int:
        title = self.based_on.get(configuration)
        if title in self.target_types:
            return self.target_types[title]
        codes = list(self.target_types.values())
        native = [code for code in codes if code >> 8 == X86]
        return (native or codes or [0x0101])[0]

    def prop(self, configuration: str, name: str, default: str = "") -> str:
        value = default
        for settings in self.settings(configuration):
            value = settings.props.get(name, value)
        return value


_IF = re.compile(r'!\s*(IF|ELSEIF)\b(.*)', re.I)
_CFG_NAME = re.compile(r'"\$\(CFG\)"\s*==\s*"([^"]*)"')
_PROP = re.compile(r'PROP\s+(BASE\s+)?(\w+)\s*(.*)')
_TOOL = re.compile(r'(ADD|SUBTRACT)\s+(BASE\s+)?(\w+)\s*(.*)')
_MACRO = re.compile(r'([A-Za-z_][\w.]*)\s*=(.*)')


def _unquote(text: str) -> str:
    text = text.strip()
    return text[1:-1] if len(text) >= 2 and text[0] == text[-1] == '"' else text


def _continued(lines: list[str], index: int, first: str) -> tuple[list[str], int]:
    """A value that NMAKE continues over lines ending in a backslash:
    (its lines, the index behind them)."""
    parts, current = [], first
    while current.rstrip().endswith("\\") and index < len(lines):
        parts.append(current.rstrip()[:-1].strip())
        current = lines[index]
        index += 1
    parts.append(current.strip())
    return [part for part in parts if part], index


def _custom_build(block: list[str], description: str) -> CustomBuild:
    """`# Begin Custom Build` .. `# End Custom Build`: macro definitions,
    then NMAKE rules (`outputs : inputs`, commands indented under them)."""
    custom = CustomBuild(description.strip())
    index, rule = 0, None
    while index < len(block):
        line = block[index]
        index += 1
        if not line.strip() or line.lstrip().startswith("#"):
            continue
        if line[0] in " \t":
            if rule is not None:
                rule[2].append(line.strip())
            continue
        macro = _MACRO.fullmatch(line.rstrip())
        colon = re.search(r'\s:\s|\s:$', line)
        if macro and not (colon and colon.start() < line.index("=")):
            value, index = _continued(block, index, macro[2])
            custom.macros[macro[1]] = [_unquote(part) for part in value] or [""]
            continue
        if colon:
            outputs = [value for value, _raw in words(line[:colon.start()])]
            rest, index = _continued(block, index, line[colon.end():])
            inputs = [value for part in rest for value, _raw in words(part)]
            rule = (outputs, inputs, [])
            custom.rules.append(rule)
    return custom


def parse_dsp(text: str, path: str = "") -> DspProject:
    """Read a Developer Studio 5 or 6 project file."""
    lines = text.replace("\r\n", "\n").replace("\r", "\n").split("\n")
    project = DspProject(path=path)
    file: SourceFile | None = None
    groups: list[str] = []
    active: list[list[str] | None] = []     # the `!IF` stack: configurations, None = unread
    index = 0

    def scopes() -> list[Settings]:
        owner = file if file is not None else project
        if not active:
            return [owner.common]
        if active[-1] is None:
            return []
        return [owner.configurations.setdefault(name, Settings()) for name in active[-1]]

    while index < len(lines):
        number, line = index + 1, lines[index].rstrip()
        index += 1
        bare = line.strip()
        if not bare:
            continue
        match = re.match(r'#\s*Microsoft Developer Studio Project File - Name="([^"]*)"', bare)
        if match:
            project.name = match[1]
            continue
        match = re.match(r'#\s*Microsoft Developer Studio Generated Build File, '
                         r'Format Version (\S+)', bare)
        if match:
            project.version = match[1]
            continue
        match = re.match(r'#\s*TARGTYPE\s+"([^"]*)"\s+(0x[0-9A-Fa-f]+)', bare)
        if match:
            project.target_types[match[1]] = int(match[2], 16)
            continue
        if bare.upper().startswith("!MESSAGE"):
            parts, index = _continued(lines, index, bare)
            match = re.search(r'"([^"]*)"\s*\(based on\s*"([^"]*)"\)', " ".join(parts))
            if match:
                project.based_on[match[1]] = match[2]
            continue
        match = _IF.match(bare)
        if match:
            names = _CFG_NAME.findall(match[2])
            if not names:
                project.unread.append((number, line))
            if match[1].upper() == "IF":
                active.append(names or None)
            elif active:
                active[-1] = names or None
            continue
        if re.match(r'!\s*ELSE\b', bare, re.I):
            project.unread.append((number, line))
            if active:
                active[-1] = None
            continue
        if re.match(r'!\s*ENDIF\b', bare, re.I):
            if active:
                active.pop()
            continue
        if bare.startswith("!"):
            project.unread.append((number, line))
            continue
        if bare.startswith("#"):
            directive = re.sub(r'^#\s*', "", bare)
            match = re.match(r'Name\s+"([^"]*)"', directive)
            if match:
                if match[1] not in project.names:
                    project.names.append(match[1])
                continue
            match = re.match(r'Begin Group\s+"([^"]*)"', directive)
            if match:
                groups.append(match[1])
                project.groups.append(Group(tuple(groups)))
                continue
            if directive.startswith("End Group"):
                if groups:
                    groups.pop()
                continue
            if directive.startswith("Begin Source File"):
                file = SourceFile("", tuple(groups))
                continue
            if directive.startswith("End Source File"):
                if file is not None and file.path:
                    project.files.append(file)
                file = None
                continue
            match = re.match(r'Begin Custom Build\s*(?:-\s*(.*))?$', directive)
            if match:
                block = []
                while index < len(lines) and not re.match(r'#\s*End Custom Build',
                                                          lines[index].strip()):
                    block.append(lines[index].rstrip())
                    index += 1
                index += 1
                custom = _custom_build(block, match[1] or "")
                for settings in scopes():
                    settings.custom = custom
                continue
            if directive.startswith("Begin Special Build Tool"):
                while index < len(lines) and not re.match(r'#\s*End Special Build Tool',
                                                          lines[index].strip()):
                    macro = _MACRO.fullmatch(lines[index].rstrip())
                    if macro and macro[1].upper() != "SOURCE":
                        step = re.search(r'_(Cmds|Desc)$', macro[1])
                        for settings in scopes():
                            (settings.events if step else settings.event_macros)[macro[1]] = (
                                macro[2] if step else _unquote(macro[2]))
                    index += 1
                index += 1
                continue
            match = _PROP.fullmatch(directive)
            if match:
                name, value = match[2], _unquote(match[3])
                if name == "Default_Filter" and file is None and groups:
                    group = next(g for g in reversed(project.groups)
                                 if g.path == tuple(groups))
                    group.filter = value
                    continue
                for settings in scopes():
                    (settings.base_props if match[1] else settings.props)[name] = value
                continue
            match = _TOOL.fullmatch(directive)
            if match:
                entry = (match[1], match[3], match[4].strip())
                for settings in scopes():
                    (settings.base_tools if match[2] else settings.tools).append(entry)
                continue
            continue        # `# Begin Project`, `# Begin Target`, a comment
        match = _MACRO.fullmatch(line)
        if match and line[0] not in " \t":
            name = match[1]
            value, index = _continued(lines, index, match[2])
            if name == "SOURCE" and file is not None:
                file.path = _unquote(value[0]) if value else ""
            elif name == "CFG" and not project.default and not active:
                project.default = _unquote(value[0]) if value else ""
            elif not name.startswith(("DEP_", "NODEP_")):
                for settings in scopes():
                    settings.macros[name] = "\t".join(value)
            continue
        project.unread.append((number, line))
    return project


@dataclass
class DswProject:
    name: str
    path: str                                   # as the .dsw spells it
    dependencies: list[str] = field(default_factory=list)
    source_control: list[str] = field(default_factory=list)


@dataclass
class DswWorkspace:
    version: str = ""
    projects: list[DswProject] = field(default_factory=list)
    source_control: list[str] = field(default_factory=list)   # the Global section's


def parse_dsw(text: str) -> DswWorkspace:
    """Read a Developer Studio 5 or 6 workspace file."""
    workspace = DswWorkspace()
    current: DswProject | None = None
    control = False
    for line in text.replace("\r\n", "\n").replace("\r", "\n").split("\n"):
        bare = line.strip()
        match = re.match(r'Microsoft Developer Studio Workspace File, Format Version (\S+)', bare)
        if match:
            workspace.version = match[1]
            continue
        match = re.match(r'Project:\s*"([^"]*)"\s*=\s*(.*?)\s*-\s*Package Owner=', bare)
        if match:
            current = DswProject(match[1], _unquote(match[2]))
            workspace.projects.append(current)
            continue
        if bare.startswith("Global:"):
            current = None
            continue
        lowered = bare.lower()
        if lowered.startswith("begin source code control"):
            control = True
            continue
        if lowered.startswith("end source code control"):
            control = False
            continue
        if control:
            (current.source_control if current else workspace.source_control).append(bare)
            continue
        match = re.match(r'Project_Dep_Name\s+(.*)', bare)
        if match and current is not None:
            current.dependencies.append(_unquote(match[1]))
    return workspace


# --- options -----------------------------------------------------------------

@dataclass(frozen=True)
class Opt:
    """One option of a tool line. Options of one `slot` replace each other
    (/O1 and /O2, /MT and /MD); a `#` slot means a list entry."""
    name: str                   # the switch without its slash; "" for a bare word
    value: str = ""
    slot: str = ""
    raw: str = field(default="", compare=False)
    own: bool = field(default=False, compare=False)     # from a file's own line

    def at_file(self) -> "Opt":
        return Opt(self.name, self.value, self.slot, self.raw, True)


_CL_FLAGS = {
    # name: slot
    "nologo": "nologo", "c": "c", "FD": "FD", "J": "J", "X": "X", "u": "u", "w": "W",
    "LD": "LD", "LDd": "LD", "Za": "Zlang", "Ze": "Zlang", "Zl": "Zl", "Zs": "Zs",
    "Zg": "Zg", "Zn": "Zn", "Z7": "Zdebug", "Zi": "Zdebug", "ZI": "Zdebug", "Zd": "Zdebug",
    "GX": "EH", "GX-": "EH", "GR": "GR", "GR-": "GR", "Gm": "Gm", "Gm-": "Gm",
    "Gi": "Gi", "Gi-": "Gi", "Gy": "Gy", "Gy-": "Gy", "GF": "GF", "Gf": "GF", "GZ": "GZ",
    "Gd": "Gcall", "Gr": "Gcall", "Gz": "Gcall", "G3": "Gcpu", "G4": "Gcpu", "G5": "Gcpu",
    "G6": "Gcpu", "GB": "Gcpu", "GA": "GA", "GD": "GD", "Ge": "Ge", "Gh": "Gh",
    "WX": "WX", "TC": "T", "TP": "T", "P": "P", "E": "E", "EP": "EP", "C": "C",
    "Yd": "Yd", "vmg": "vmg", "vmb": "vmb", "vms": "vm", "vmm": "vm", "vmv": "vm",
    "vd0": "vd", "vd1": "vd", "QIfdiv": "QIfdiv", "QIfdiv-": "QIfdiv", "QI0f": "QI0f",
    "QI0f-": "QI0f", "QIfist": "QIfist",
}
_CL_PATTERNS = [
    # (regular expression over the switch, name, slot)
    (r'M([LTD]d?)', None, "M"), (r'W([0-4])', "W", "W"), (r'Zp(\d*)', "Zp", "Zp"),
    (r'Zm(\d+)', "Zm", "Zm"), (r'Gs(\d*)', "Gs", "Gs"), (r'Gt(\d*)', "Gt", "Gt"),
    (r'H(\d+)', "H", "H"), (r'EH([sac]+-?)', "EH", "EH"), (r'Fo(.*)', "Fo", "Fo"),
    (r'Fp(.*)', "Fp", "Fp"), (r'Fd(.*)', "Fd", "Fd"), (r'Fa(.*)', "Fa", "Fa"),
    (r'FA([csu]*)', "FA", "FA"), (r'FR(.*)', "FR", "browse"), (r'Fr(.*)', "Fr", "browse"),
    (r'Fe(.*)', "Fe", "Fe"), (r'Fm(.*)', "Fm", "Fm"), (r'Yc(.*)', "Yc", "pch"),
    (r'Yu(.*)', "Yu", "pch"), (r'YX(.*)', "YX", "pch"), (r'Tc(.+)', "Tc", "#"),
    (r'Tp(.+)', "Tp", "#"),
]
_O_PART = re.compile(r'b[0-2]|[12dxgitsyawp]-?')
_O_SLOTS = {"1": "O", "2": "O", "d": "O", "x": "O", "b": "Ob", "g": "Og", "i": "Oi",
            "t": "Ot", "s": "Ot", "y": "Oy", "a": "Oa", "w": "Ow", "p": "Op"}
LEVELS = ("O1", "O2", "Od", "Ox")


def _list_slot(name: str, value: str) -> str:
    return f"#{name}#{value}"


def cl_options(text: str) -> list[Opt]:
    """A CPP line's options. CL's switches are case sensitive."""
    found, escaped, out, index = words(text), words(text, escapes=True), [], 0
    while index < len(found):
        value, raw = found[index]
        index += 1
        if value[:1] not in ("/", "-") or len(value) < 2:
            out.append(Opt("", value, _list_slot("", value), raw))
            continue
        body = value[1:]
        listed = next((name for name in ("FI", "D", "I", "U") if body.startswith(name)), None)
        if listed:
            source = escaped if listed == "D" else found     # /D X=\"text\"
            argument = source[index - 1][0][1 + len(listed):]
            if not argument and index < len(found):
                argument, more = source[index][0], found[index][1]
                raw = f"{raw} {more}"
                index += 1
            key = argument.partition("=")[0] if listed == "D" else argument
            out.append(Opt(listed, argument, _list_slot(listed, key), raw))
            continue
        if body in _CL_FLAGS:
            out.append(Opt(body, "", _CL_FLAGS[body], raw))
            continue
        if body.startswith("O"):
            parts = _O_PART.findall(body[1:])
            if parts and "".join(parts) == body[1:]:
                out.extend(Opt("O" + part, "", _O_SLOTS[part[0]], "/O" + part)
                           for part in parts)
                continue
        for pattern, name, slot in _CL_PATTERNS:
            match = re.fullmatch(pattern, body)
            if match:
                if name is None:                # /MT, /MDd: the letters are the name
                    out.append(Opt(body, "", slot, raw))
                else:
                    out.append(Opt(name, match[1], _list_slot(name, match[1])
                                   if slot == "#" else slot, raw))
                break
        else:
            out.append(Opt(body, "", _list_slot(body, ""), raw))
    return out


_LINK_LISTS = ("libpath", "nodefaultlib", "include", "delayload", "export", "merge",
               "section", "defaultlib", "comment")
_OPT_SLOTS = {"ref": "opt-ref", "noref": "opt-ref", "icf": "opt-icf", "noicf": "opt-icf",
              "win98": "opt-win98", "nowin98": "opt-win98"}


def link_options(text: str) -> list[Opt]:
    """A LINK32 or LIB32 line's options. LINK's switches ignore case; a
    word that is not a switch is an input (a library or an object)."""
    out = []
    for value, raw in words(text):
        if value[:1] not in ("/", "-") or len(value) < 2:
            out.append(Opt("", value, _list_slot("", value.lower()), raw))
            continue
        name, _, argument = value[1:].partition(":")
        name = name.lower()
        if name == "opt":
            for part in argument.split(","):
                kind = part.lower()
                slot = _OPT_SLOTS.get(kind) or ("opt-icf" if kind.isdigit() else f"opt-{kind}")
                out.append(Opt("opt", kind, slot, f"/opt:{part}"))
        elif name == "nodefaultlib" and not argument:
            out.append(Opt(name, "", "nodefaultlib-all", raw))
        elif name in _LINK_LISTS:
            out.append(Opt(name, argument, _list_slot(name, argument.lower()), raw))
        else:
            out.append(Opt(name, argument, name, raw))
    return out


def _switch_options(lists: tuple[str, ...], spaced: tuple[str, ...], fold: bool):
    """A parser for RC, MIDL and BSCMAKE lines: `lists` are the switches that
    repeat, `spaced` the ones whose value is the next word."""
    def parse(text: str) -> list[Opt]:
        found, escaped, out, index = words(text), words(text, escapes=True), [], 0
        while index < len(found):
            value, raw = found[index]
            index += 1
            if value[:1] not in ("/", "-") or len(value) < 2:
                out.append(Opt("", value, _list_slot("", value), raw))
                continue
            body = value[1:]
            name = body.lower() if fold else body
            argument = ""
            match = next((s for s in sorted(spaced, key=len, reverse=True)
                          if name.startswith(s)), None)
            if match:
                source = escaped if match == "d" else found
                argument = source[index - 1][0][1 + len(match):]
                name = match
                if not argument and index < len(found):
                    argument, more = source[index][0], found[index][1]
                    raw = f"{raw} {more}"
                    index += 1
            slot = _list_slot(name, argument) if name in lists else name
            out.append(Opt(name, argument, slot, raw))
        return out
    return parse


rc_options = _switch_options(("d", "i", "u"), ("fo", "d", "i", "l", "u", "c"), True)
_MIDL_SPACED = ("tlb", "h", "header", "iid", "proxy", "dlldata", "out", "o", "char",
                "env", "error", "client", "server", "cpp_cmd", "cpp_opt", "cstub", "sstub",
                "acf")


def midl_options(text: str) -> list[Opt]:
    """An MTL line's options: MIDL takes a switch's value as the next word."""
    found, escaped, out, index = words(text), words(text, escapes=True), [], 0
    while index < len(found):
        value, raw = found[index]
        index += 1
        if value[:1] not in ("/", "-") or len(value) < 2:
            out.append(Opt("", value, _list_slot("", value), raw))
            continue
        name, argument = value[1:], ""
        source = escaped if name[0] == "D" else found
        if name[0] in "DIU" and len(name) > 1:
            name, argument = name[0], source[index - 1][0][2:]
        elif (name in _MIDL_SPACED or name in ("D", "I", "U")) and index < len(found):
            argument, more = source[index][0], found[index][1]
            raw = f"{raw} {more}"
            index += 1
        slot = _list_slot(name, argument) if name in ("D", "I", "U") else name
        out.append(Opt(name, argument, slot, raw))
    return out


bsc_options = _switch_options((), ("o",), True)

PARSERS = {"CPP": cl_options, "LINK32": link_options, "LIB32": link_options,
           "RSC": rc_options, "MTL": midl_options, "BSC32": bsc_options}


def _subtracts(gone: Opt, option: Opt) -> bool:
    """Whether `# SUBTRACT ... gone` removes `option`."""
    if gone.name != option.name:
        return False
    return not gone.value or gone.value.lower() == option.value.lower()


def evaluate(base: list[Opt], lines: list[tuple[str, str, str]], tool: str,
             own: bool = False) -> list[Opt]:
    """`base` with the `# ADD`/`# SUBTRACT` lines of `tool` applied in order.

    An added option replaces the one in its slot where that one stands, so
    an optimization level stays ahead of the switches that modify it (the
    order Developer Studio builds a command line in); a level added where
    there was none goes ahead of them, and everything else behind the
    project's options."""
    options = list(base)
    parse = PARSERS[tool]
    for operation, name, text in lines:
        if name != tool:
            continue
        for option in parse(text):
            if own:
                option = option.at_file()
            if operation == "SUBTRACT":
                options = [o for o in options if not _subtracts(option, o)]
                continue
            same = [i for i, o in enumerate(options) if o.slot == option.slot]
            if same:
                options[same[0]] = option
                options = [o for i, o in enumerate(options) if i not in same[1:]]
            elif tool == "CPP" and option.name in LEVELS:
                modifiers = [i for i, o in enumerate(options)
                             if o.name.startswith("O") and o.name not in LEVELS]
                options.insert(modifiers[0] if modifiers else len(options), option)
            else:
                options.append(option)
    return options


# --- mapping to MSBuild --------------------------------------------------------

class Context:
    """What a mapping needs from its surroundings: where notes go and how a
    path of the .dsp is spelled from the .vcxproj's directory."""

    def __init__(self, report: Report, project: str, prefix: str = ""):
        self.report = report
        self.project = project
        self.prefix = prefix            # from the .vcxproj's directory to the .dsp's
        self.configuration = ""
        self.file = ""
        self.file_scope = False

    def note(self, kind: str, option: Opt | str, text: str) -> None:
        """Record a note; in a file's scope only for the file's own options."""
        if isinstance(option, Opt):
            if self.file_scope and not option.own:
                return
            option = option.raw
        self.report.add(self.project, kind, option, text, self.configuration, self.file)

    def path(self, path: str, item: bool = False) -> str:
        """A path the .dsp spells relative to its own directory, as the
        .vcxproj spells it. Rooted paths and macros stay as written."""
        path = path.replace("/", "\\")
        if not path or ntpath.splitdrive(path)[0] or path.startswith(("\\", "$(", "%")):
            return path
        if self.prefix:
            tail = "\\" if path.endswith("\\") else ""
            return ntpath.normpath(ntpath.join(self.prefix, path)) + tail
        if item and path.startswith(".\\"):
            return path[2:]
        return path

    def searched(self, meta: dict, key: str) -> None:
        """Developer Studio ran every tool in the .dsp's directory, where
        LINK, RC and MIDL look for a file first. A .vcxproj that lies
        elsewhere names that directory at the head of the tool's search path."""
        if self.prefix:
            meta[key] = [self.prefix]

    def directory(self, path: str) -> str:
        """`path` as an MSBuild directory property: with its last backslash."""
        path = self.path(path or ".")
        return path if path.endswith("\\") else path + "\\"


class Spelled(str):
    """A value that is already spelled for the .vcxproj."""


def escape(value: str) -> str:
    """A literal value in an MSBuild item or property: `%` would start an
    escape or a metadata reference, `@(` an item list."""
    if isinstance(value, Spelled):
        return value
    return Spelled(value.replace("%", "%25").replace("@(", "%40("))


def _append(meta: dict, key: str, value: str) -> None:
    values = meta.setdefault(key, [])
    if value not in values:
        values.append(value)


_RUNTIME = {"MT": "MultiThreaded", "MTd": "MultiThreadedDebug", "MD": "MultiThreadedDLL",
            "MDd": "MultiThreadedDebugDLL", "ML": "MultiThreaded", "MLd": "MultiThreadedDebug"}
_O_MODIFIERS = ("InlineFunctionExpansion", "OmitFramePointers", "IntrinsicFunctions",
                "FavorSizeOrSpeed")
_SIMPLE_CL = {
    # name: (metadata, value)
    "O1": ("Optimization", "MinSpace"), "O2": ("Optimization", "MaxSpeed"),
    "Od": ("Optimization", "Disabled"), "Ox": ("Optimization", "Full"),
    "Ob0": ("InlineFunctionExpansion", "Disabled"),
    "Ob1": ("InlineFunctionExpansion", "OnlyExplicitInline"),
    "Ob2": ("InlineFunctionExpansion", "AnySuitable"),
    "Oi": ("IntrinsicFunctions", "true"), "Oi-": ("IntrinsicFunctions", "false"),
    "Ot": ("FavorSizeOrSpeed", "Speed"), "Os": ("FavorSizeOrSpeed", "Size"),
    "Oy": ("OmitFramePointers", "true"), "Oy-": ("OmitFramePointers", "false"),
    "Gd": ("CallingConvention", "Cdecl"), "Gr": ("CallingConvention", "FastCall"),
    "Gz": ("CallingConvention", "StdCall"),
    "GX-": ("ExceptionHandling", "false"),
    "GR": ("RuntimeTypeInfo", "true"), "GR-": ("RuntimeTypeInfo", "false"),
    "Gy": ("FunctionLevelLinking", "true"), "Gy-": ("FunctionLevelLinking", "false"),
    "GF": ("StringPooling", "true"),
    "w": ("WarningLevel", "TurnOffAllWarnings"), "WX": ("TreatWarningAsError", "true"),
    "Z7": ("DebugInformationFormat", "OldStyle"),
    "Zi": ("DebugInformationFormat", "ProgramDatabase"),
    "ZI": ("DebugInformationFormat", "EditAndContinue"),
    "Za": ("DisableLanguageExtensions", "true"), "Ze": ("DisableLanguageExtensions", "false"),
    "Zl": ("OmitDefaultLibName", "true"), "J": ("DefaultCharIsUnsigned", "true"),
    "X": ("IgnoreStandardIncludePath", "true"),
    "u": ("UndefineAllPreprocessorDefinitions", "true"),
    "TC": ("CompileAs", "CompileAsC"), "TP": ("CompileAs", "CompileAsCpp"),
    "nologo": ("SuppressStartupBanner", "true"),
}
_CL_TEXT = {
    # name: (kind, note); VERBATIM options also go to AdditionalOptions
    "ML": (APPROXIMATED, "the single-threaded runtime no longer exists; mapped to the "
                         "static multithreaded one (MultiThreaded, /MT)"),
    "MLd": (APPROXIMATED, "the single-threaded debug runtime no longer exists; mapped to "
                          "the static multithreaded one (MultiThreadedDebug, /MTd)"),
    "GX": (APPROXIMATED, "ExceptionHandling Sync (/EHsc), the documented successor. Under "
                         "Visual C++ 6 a `catch (...)` also caught structured exceptions "
                         "(access violations, divisions by zero) wherever the try block "
                         "was kept; since Visual C++ 2005 /EHsc does not. Code that relies "
                         "on it needs Async (/EHa)"),
    "Op": (APPROXIMATED, "FloatingPointModel Strict (/fp:strict), the nearest: it also "
                         "rounds at every assignment and cast. Microsoft names /fp:precise, "
                         "the default, as /Op's successor. Neither reproduces Visual C++ "
                         "6's x87 code; the modern default is SSE2"),
    "GZ": (APPROXIMATED, "BasicRuntimeChecks EnableFastChecks (/RTC1), the successor of "
                         "the debug-build checks"),
    "Gf": (APPROXIMATED, "StringPooling (/GF): pooled strings are read-only now; /Gf "
                         "pooled them writable"),
    "Fr": (APPROXIMATED, "BrowseInformation (/FR): MSBuild has one setting, which "
                         "includes local symbols; /Fr left them out"),
    "YX": (APPROXIMATED, "automatic precompiled headers no longer exist; PrecompiledHeader "
                         "NotUsing. The sources compile the same, only slower"),
    "G3": (DROPPED, "processor selection no longer exists"),
    "G4": (DROPPED, "processor selection no longer exists"),
    "G5": (DROPPED, "Pentium code selection no longer exists"),
    "G6": (DROPPED, "Pentium Pro code selection no longer exists"),
    "GB": (DROPPED, "processor selection no longer exists"),
    "Gm": (DROPPED, "minimal rebuild is deprecated and ignored by the compiler"),
    "Gm-": (DROPPED, "minimal rebuild is deprecated and ignored by the compiler"),
    "Gi": (DROPPED, "incremental compilation no longer exists"),
    "Gi-": (DROPPED, "incremental compilation no longer exists"),
    "Gt": (DROPPED, "an option of the Alpha compiler"),
    "FD": (DROPPED, "wrote the Developer Studio IDE's dependency file; MSBuild tracks "
                    "dependencies itself"),
    "Zd": (DROPPED, "line-number-only debug information no longer exists"),
    "Yd": (DROPPED, "debug information is always kept with a precompiled header now"),
    "Oa": (DROPPED, "the no-aliasing assumption was removed in Visual C++ 2005"),
    "Ow": (DROPPED, "the aliasing-across-calls assumption was removed in Visual C++ 2005"),
    "Og": (VERBATIM, "global optimizations: deprecated, implied by /O1 and /O2"),
    "Og-": (VERBATIM, "deprecated switch; no project setting"),
    "Op-": (DROPPED, "the default"),
    "Ge": (VERBATIM, "stack probes for every function: deprecated"),
    "GD": (VERBATIM, "deprecated; the compiler ignores it"),
    "Zg": (VERBATIM, "prototype generation was removed"),
    "QIfdiv": (VERBATIM, "Pentium FDIV fix: removed from current compilers"),
    "QI0f": (VERBATIM, "Pentium 0x0F fix: removed from current compilers"),
}


def map_cl(options: list[Opt], context: Context) -> dict:
    """CL options, read left to right as CL reads them -> ClCompile metadata."""
    meta: dict = {}
    for option in options:
        name, value = option.name, option.value
        if name in _CL_TEXT:
            kind, text = _CL_TEXT[name]
            context.note(kind, option, text)
            if kind == VERBATIM:
                _append(meta, "AdditionalOptions", option.raw)
            if kind != APPROXIMATED:
                continue
        if name in LEVELS:
            lost = [key for key in _O_MODIFIERS if key in meta]
            for key in lost:
                del meta[key]
            if lost:
                context.note(APPROXIMATED, option, "stands behind optimization switches it "
                             f"overrides ({', '.join(lost)}); they are not carried over")
        if name in _SIMPLE_CL:
            key, setting = _SIMPLE_CL[name]
            meta[key] = setting
        elif name in _RUNTIME:
            meta["RuntimeLibrary"] = _RUNTIME[name]
        elif name == "GX":
            meta["ExceptionHandling"] = "Sync"
        elif name == "EH":
            meta["ExceptionHandling"] = ("false" if value.endswith("-") else
                                         "Async" if "a" in value else
                                         "Sync" if "c" in value else "SyncCThrow")
        elif name == "Op":
            meta["FloatingPointModel"] = "Strict"
        elif name == "GZ":
            meta["BasicRuntimeChecks"] = "EnableFastChecks"
        elif name == "Gf":
            meta["StringPooling"] = "true"
        elif name == "W":
            meta["WarningLevel"] = "TurnOffAllWarnings" if value == "0" else f"Level{value}"
        elif name == "Zp":
            size = value or "1"
            meta["StructMemberAlignment"] = f"{size}Byte" if size == "1" else f"{size}Bytes"
        elif name == "D":
            _append(meta, "PreprocessorDefinitions", value)
        elif name == "U":
            _append(meta, "UndefinePreprocessorDefinitions", value)
        elif name == "I":
            _append(meta, "AdditionalIncludeDirectories", context.path(value))
        elif name == "FI":
            relative = value.replace("/", "\\").startswith((".\\", "..\\"))
            _append(meta, "ForcedIncludeFiles", context.path(value) if relative else value)
        elif name == "Yc":
            meta["PrecompiledHeader"] = "Create"
            if value:
                meta["PrecompiledHeaderFile"] = value
        elif name == "Yu":
            meta["PrecompiledHeader"] = "Use"
            if value:
                meta["PrecompiledHeaderFile"] = value
        elif name == "YX":
            meta["PrecompiledHeader"] = "NotUsing"
            meta.pop("PrecompiledHeaderFile", None)
        elif name == "Fo":
            meta["ObjectFileName"] = context.path(value)
        elif name == "Fp":
            meta["PrecompiledHeaderOutputFile"] = context.path(value)
        elif name == "Fd":
            meta["ProgramDataBaseFileName"] = context.path(value)
        elif name in ("FR", "Fr"):
            meta["BrowseInformation"] = "true"
            if value:
                meta["BrowseInformationFile"] = context.path(value)
        elif name == "FA":
            meta["AssemblerOutput"] = ("All" if "c" in value and "s" in value else
                                       "AssemblyAndMachineCode" if "c" in value else
                                       "AssemblyAndSourceCode" if "s" in value else
                                       "AssemblyCode")
        elif name == "Fa":
            meta.setdefault("AssemblerOutput", "AssemblyCode")
            if value:
                meta["AssemblerListingLocation"] = context.path(value)
        elif name in ("c", "ML", "MLd"):
            pass                        # /c: MSBuild always compiles without linking
        elif name == "" and not value.strip():
            pass
        else:
            _append(meta, "AdditionalOptions", option.raw)
            context.note(VERBATIM, option, "no project setting; passed to the compiler "
                                           "as written")
    if "RuntimeLibrary" not in meta:
        meta["RuntimeLibrary"] = "MultiThreaded"
        if not context.file_scope:
            context.note(APPROXIMATED, "(no /M switch)",
                         "Visual C++ 6 linked the single-threaded runtime by default (/ML), "
                         "which no longer exists; RuntimeLibrary MultiThreaded")
    # Switches such as /Og /Oi /Oy without a level are MSBuild's "Custom".
    tuned = any(key in meta for key in _O_MODIFIERS) or any(
        o.name in ("Og", "Og-") for o in options)
    # Where MSBuild's default is not Visual C++ 6's, the setting is written out.
    for key, default in (("Optimization", "Custom" if tuned else "Disabled"),
                         ("ExceptionHandling", "false"),
                         ("RuntimeTypeInfo", "false"), ("WarningLevel", "Level1"),
                         ("DebugInformationFormat", "None"), ("PrecompiledHeader", "NotUsing")):
        meta.setdefault(key, default)
    return meta


def implied_cl(key: str, meta: dict) -> str | None:
    """What CL does for `key` when no option sets it: the value a file
    needs to cancel its project's setting. None: nothing to write."""
    level = meta.get("Optimization", "Disabled")
    fast = level in ("MaxSpeed", "Full")
    optimized = fast or level == "MinSpace"
    table = {
        "CallingConvention": "Cdecl", "InlineFunctionExpansion": "Default",
        "OmitFramePointers": "true" if optimized else "false",
        "IntrinsicFunctions": "true" if fast else "false",
        "FavorSizeOrSpeed": "Speed" if fast else "Size" if optimized else "Neither",
        "FunctionLevelLinking": "true" if level in ("MaxSpeed", "MinSpace") else "false",
        "StringPooling": "true" if level in ("MaxSpeed", "MinSpace") else "false",
        "StructMemberAlignment": "Default", "BrowseInformation": "false",
        "AssemblerOutput": "NoListing", "DefaultCharIsUnsigned": "false",
        "FloatingPointModel": "Precise", "DisableLanguageExtensions": "false",
        "BasicRuntimeChecks": "Default", "SuppressStartupBanner": "false",
        "CompileAs": "Default", "IgnoreStandardIncludePath": "false",
        "UndefineAllPreprocessorDefinitions": "false", "TreatWarningAsError": "false",
        "OmitDefaultLibName": "false",
    }
    return table.get(key)


_SUBSYSTEMS = {"windows": "Windows", "console": "Console", "native": "Native",
               "posix": "POSIX", "windowsce": "WindowsCE"}
_FORCE = {"": "Enabled", "multiple": "MultiplyDefinedSymbolOnly",
          "unresolved": "UndefinedSymbolOnly"}
_LINK_PATHS = {"pdb": "ProgramDatabaseFile", "implib": "ImportLibrary",
               "def": "ModuleDefinitionFile"}
_LINK_VALUES = {"entry": "EntryPointSymbol", "version": "Version", "align": "SectionAlignment"}
_LINK_SWITCHES = {"debug": "GenerateDebugInformation", "release": "SetChecksum",
                  "profile": "Profile", "noentry": "NoEntryPoint"}
_LINK_DROPPED = {
    "debugtype": "the linker writes one debug format now (a program database)",
    "pdbtype": "split type information (`/pdbtype:sept`) no longer exists",
    "link50compat": "import libraries in the Visual C++ 5 format no longer exist",
}


def _split_pair(value: str) -> tuple[str, str]:
    first, _, second = value.partition(",")
    return first.strip(), second.strip()


def map_link(options: list[Opt], context: Context, librarian: bool = False) -> dict:
    """LINK (or LIB) options -> Link (or Lib) metadata. Two entries are not
    metadata: `/out` under "@out" and `/incremental` under "@incremental"."""
    meta: dict = {}
    context.searched(meta, "AdditionalLibraryDirectories")
    for option in options:
        name, value = option.name, option.value
        lowered = value.lower()
        if name == "":
            named = ntpath.dirname(value.replace("/", "\\"))
            _append(meta, "AdditionalDependencies", context.path(value) if named else value)
        elif name == "out":
            meta["@out"] = value
        elif name == "libpath":
            _append(meta, "AdditionalLibraryDirectories", context.path(value))
        elif name == "nodefaultlib":
            if value:
                _append(meta, "IgnoreSpecificDefaultLibraries", value)
            else:
                meta["IgnoreAllDefaultLibraries"] = "true"
        elif name == "machine":
            if lowered in ("i386", "ix86", "x86"):
                meta["TargetMachine"] = "MachineX86"
            else:
                _append(meta, "AdditionalOptions", option.raw)
                context.note(VERBATIM, option, "not an x86 target")
        elif name == "subsystem":
            kind, version = _split_pair(value)
            if kind.lower() in _SUBSYSTEMS:
                meta["SubSystem"] = _SUBSYSTEMS[kind.lower()]
                if version and not librarian:
                    meta["MinimumRequiredVersion"] = version
            else:
                _append(meta, "AdditionalOptions", option.raw)
                context.note(VERBATIM, option, "no project setting for this subsystem")
        elif name == "def":
            meta["ModuleDefinitionFile"] = context.path(value)
        elif name == "include":
            _append(meta, "ForceSymbolReferences", value)
        elif name == "nologo":
            meta["SuppressStartupBanner"] = "true"
        elif librarian and name == "export":
            _append(meta, "ExportNamedFunctions", value)
        elif librarian:
            _append(meta, "AdditionalOptions", option.raw)
            context.note(VERBATIM, option, "no project setting; passed to the librarian "
                                           "as written")
        elif name == "dll":
            pass                        # the target type says so
        elif name == "incremental":
            meta["@incremental"] = "false" if lowered == "no" else "true"
        elif name == "pdb" and lowered == "none":
            context.note(DROPPED, option, "debug information inside the program file no "
                                          "longer exists; the linker always writes a "
                                          "program database")
        elif name in _LINK_PATHS:
            meta[_LINK_PATHS[name]] = context.path(value)
        elif name in _LINK_VALUES:
            meta[_LINK_VALUES[name]] = value
        elif name in _LINK_SWITCHES:
            meta[_LINK_SWITCHES[name]] = "true"
        elif name in _LINK_DROPPED:
            context.note(DROPPED, option, _LINK_DROPPED[name])
        elif name == "map":
            meta["GenerateMapFile"] = "true"
            if value:
                meta["MapFileName"] = context.path(value)
        elif name == "mapinfo" and lowered == "exports":
            meta["MapExports"] = "true"
        elif name == "mapinfo":
            context.note(DROPPED, option, "line numbers in the map file were removed "
                                          "in Visual C++ 2005")
        elif name == "base":
            meta["BaseAddress"] = value
        elif name == "stack":
            meta["StackReserveSize"], commit = _split_pair(value)
            if commit:
                meta["StackCommitSize"] = commit
        elif name == "heap":
            meta["HeapReserveSize"], commit = _split_pair(value)
            if commit:
                meta["HeapCommitSize"] = commit
        elif name == "opt" and lowered in ("ref", "noref"):
            meta["OptimizeReferences"] = "true" if lowered == "ref" else "false"
        elif name == "opt" and (lowered in ("icf", "noicf") or lowered.isdigit()):
            if not lowered.isdigit():
                meta["EnableCOMDATFolding"] = "true" if lowered == "icf" else "false"
        elif name == "opt" and lowered in ("win98", "nowin98"):
            context.note(DROPPED, option, "section alignment for Windows 98 no longer exists")
        elif name == "force" and lowered in _FORCE:
            meta["ForceFileOutput"] = _FORCE[lowered]
        elif name == "delayload":
            _append(meta, "DelayLoadDLLs", value)
        elif name == "fixed":
            meta["FixedBaseAddress"] = "false" if lowered == "no" else "true"
        elif name == "largeaddressaware":
            meta["LargeAddressAware"] = "false" if lowered == "no" else "true"
        elif name == "order":
            meta["FunctionOrder"] = context.path(value.lstrip("@"))
        else:
            _append(meta, "AdditionalOptions", option.raw)
            context.note(VERBATIM, option, "no project setting; passed to the linker "
                                           "as written")
    if not librarian:
        meta.setdefault("GenerateDebugInformation", "false")
    return meta


def map_rc(options: list[Opt], context: Context) -> dict:
    """RC options -> ResourceCompile metadata."""
    meta: dict = {}
    context.searched(meta, "AdditionalIncludeDirectories")
    for option in options:
        name, value = option.name, option.value
        if name == "l":
            try:
                meta["Culture"] = f"0x{int(value, 16):04x}"
            except ValueError:
                meta["Culture"] = value
        elif name == "d":
            _append(meta, "PreprocessorDefinitions", value)
        elif name == "u":
            _append(meta, "UndefinePreprocessorDefinitions", value)
        elif name == "i":
            _append(meta, "AdditionalIncludeDirectories", context.path(value))
        elif name == "fo":
            meta["ResourceOutputFileName"] = context.path(value)
        elif name == "x":
            meta["IgnoreStandardIncludePath"] = "true"
        elif name == "v":
            meta["ShowProgress"] = "true"
        elif name == "n":
            meta["NullTerminateStrings"] = "true"
        elif name == "nologo":
            meta["SuppressStartupBanner"] = "true"
        elif name == "r":
            pass                        # "emit a .res": the only thing RC does now
        else:
            _append(meta, "AdditionalOptions", option.raw)
            context.note(VERBATIM, option, "no project setting; passed to the resource "
                                           "compiler as written")
    return meta


_MIDL_FILES = {"tlb": "TypeLibraryName", "h": "HeaderFileName", "header": "HeaderFileName",
               "iid": "InterfaceIdentifierFileName", "proxy": "ProxyFileName",
               "dlldata": "DllDataFileName", "out": "OutputDirectory"}


def map_midl(options: list[Opt], context: Context) -> dict:
    """MIDL options -> Midl metadata."""
    meta: dict = {}
    context.searched(meta, "AdditionalIncludeDirectories")
    for option in options:
        name, value = option.name, option.value
        if name == "nologo":
            meta["SuppressStartupBanner"] = "true"
        elif name == "D":
            _append(meta, "PreprocessorDefinitions", value)
        elif name == "U":
            _append(meta, "UndefinePreprocessorDefinitions", value)
        elif name == "I":
            _append(meta, "AdditionalIncludeDirectories", context.path(value))
        elif name == "mktyplib203":
            meta["MkTypLibCompatible"] = "true"
        elif name == "win32" or (name == "env" and value.lower() == "win32"):
            meta["TargetEnvironment"] = "Win32"
        elif name in _MIDL_FILES and value:
            meta[_MIDL_FILES[name]] = context.path(value)
        elif name == "Oicf":
            meta["GenerateStublessProxies"] = "true"
        elif name == "WX":
            meta["WarnAsError"] = "true"
        else:
            _append(meta, "AdditionalOptions", option.raw)
            context.note(VERBATIM, option, "no project setting; passed to MIDL as written")
    return meta


def map_bsc(options: list[Opt], context: Context) -> dict:
    """BSCMAKE options -> Bscmake metadata."""
    meta: dict = {}
    for option in options:
        if option.name == "nologo":
            meta["SuppressStartupBanner"] = "true"
        elif option.name == "o" and option.value:
            meta["OutputFile"] = context.path(option.value)
        else:
            _append(meta, "AdditionalOptions", option.raw)
            context.note(VERBATIM, option, "no project setting; passed to BSCMAKE as written")
    return meta


MAPPERS = {"CPP": map_cl, "RSC": map_rc, "MTL": map_midl}
#: Metadata that holds a list: (separator, whether the project's value takes
#: in what property sheets define).
LISTS = {
    "PreprocessorDefinitions": (";", True), "UndefinePreprocessorDefinitions": (";", True),
    "AdditionalIncludeDirectories": (";", True), "ForcedIncludeFiles": (";", True),
    "AdditionalLibraryDirectories": (";", True),
    "IgnoreSpecificDefaultLibraries": (";", True), "ForceSymbolReferences": (";", True),
    "DelayLoadDLLs": (";", True), "ExportNamedFunctions": (";", True),
    "AdditionalOptions": (" ", True),
    # A Visual C++ 6 project links what it lists and nothing else; MSBuild's
    # inherited value adds its own default libraries.
    "AdditionalDependencies": (";", False),
}
_ORDER = [
    # ClCompile
    "AdditionalIncludeDirectories", "PreprocessorDefinitions",
    "UndefinePreprocessorDefinitions", "UndefineAllPreprocessorDefinitions",
    "IgnoreStandardIncludePath", "ForcedIncludeFiles", "Optimization",
    "InlineFunctionExpansion", "IntrinsicFunctions", "FavorSizeOrSpeed",
    "OmitFramePointers", "StringPooling", "FunctionLevelLinking", "ExceptionHandling",
    "BasicRuntimeChecks", "RuntimeLibrary", "StructMemberAlignment", "RuntimeTypeInfo",
    "DefaultCharIsUnsigned", "DisableLanguageExtensions", "FloatingPointModel",
    "CallingConvention", "CompileAs", "PrecompiledHeader", "PrecompiledHeaderFile",
    "PrecompiledHeaderOutputFile", "ObjectFileName", "ProgramDataBaseFileName",
    "AssemblerOutput", "AssemblerListingLocation", "BrowseInformation",
    "BrowseInformationFile", "WarningLevel", "TreatWarningAsError",
    "DebugInformationFormat", "OmitDefaultLibName", "SuppressStartupBanner",
    # Link, Lib
    "OutputFile", "AdditionalDependencies", "AdditionalLibraryDirectories",
    "IgnoreAllDefaultLibraries", "IgnoreSpecificDefaultLibraries", "ModuleDefinitionFile",
    "ForceSymbolReferences", "DelayLoadDLLs", "ExportNamedFunctions",
    "GenerateDebugInformation", "ProgramDatabaseFile", "GenerateMapFile", "MapFileName",
    "MapExports", "SubSystem", "MinimumRequiredVersion", "StackReserveSize",
    "StackCommitSize", "HeapReserveSize", "HeapCommitSize", "LargeAddressAware",
    "OptimizeReferences", "EnableCOMDATFolding", "FunctionOrder", "EntryPointSymbol",
    "NoEntryPoint", "SetChecksum", "BaseAddress", "FixedBaseAddress", "ImportLibrary",
    "TargetMachine", "ForceFileOutput", "Profile", "Version", "SectionAlignment",
]


def _sorted(meta: dict) -> list[str]:
    rank = {key: index for index, key in enumerate(_ORDER)}
    tail = len(_ORDER)
    return sorted((key for key in meta if not key.startswith("@")),
                  key=lambda key: (key == "AdditionalOptions",
                                   rank.get(key, tail), key))


def spell(key: str, value, inherit: bool = True) -> str:
    """A metadata value as the .vcxproj holds it."""
    if not isinstance(value, list):
        return escape(value)
    separator, inherits = LISTS.get(key, (";", True))
    parts = [escape(part) for part in value]
    if inherit and inherits:
        parts.append(f"%({key})")
    return separator.join(parts)


def override(key: str, value, project) -> str:
    """A file's value for `key` over its project's value."""
    if not isinstance(value, list):
        return escape(value)
    separator, _inherits = LISTS.get(key, (";", True))
    project = project or []
    parts = [escape(part) for part in value]
    if value[:len(project)] == project:
        parts = [f"%({key})"] + parts[len(project):]
    return separator.join(parts)


def file_metadata(file_meta: dict, project_meta: dict, implied) -> dict[str, str]:
    """The metadata a file needs so that it evaluates to `file_meta` over
    its project's `project_meta`."""
    out: dict[str, str] = {}
    for key in _sorted({**project_meta, **file_meta}):
        if key in file_meta:
            if file_meta[key] != project_meta.get(key):
                out[key] = override(key, file_meta[key], project_meta.get(key))
        elif isinstance(project_meta[key], list):
            out[key] = ""
        else:
            default = implied(key, file_meta) if implied else None
            if default is not None and default != project_meta[key]:
                out[key] = default
    return out


# --- XML -----------------------------------------------------------------------

class Element:
    """One XML element, written the way Visual Studio lays out a project."""

    def __init__(self, tag: str, text: str | None = None, **attributes: str):
        self.tag = tag
        self.text = text
        self.attributes = attributes
        self.children: list[Element] = []
        self.open = False               # written as a start and an end tag when empty

    def add(self, tag: str, text: str | None = None, **attributes: str) -> "Element":
        child = Element(tag, text, **attributes)
        self.children.append(child)
        return child

    def lines(self, depth: int = 0) -> list[str]:
        pad = "  " * depth
        attributes = "".join(
            f' {name}="{_xml(value, quote=True)}"' for name, value in self.attributes.items())
        if self.children:
            out = [f"{pad}<{self.tag}{attributes}>"]
            for child in self.children:
                out += child.lines(depth + 1)
            return out + [f"{pad}</{self.tag}>"]
        if self.text is not None:
            return [f"{pad}<{self.tag}{attributes}>{_xml(self.text)}</{self.tag}>"]
        if self.open:
            return [f"{pad}<{self.tag}{attributes}>", f"{pad}</{self.tag}>"]
        return [f"{pad}<{self.tag}{attributes} />"]


def _xml(text: str, quote: bool = False) -> str:
    text = text.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")
    return text.replace('"', "&quot;") if quote else text


def document(root: Element) -> bytes:
    """An XML file as Visual Studio saves it: UTF-8 with a byte-order mark,
    CRLF line ends, no line end behind the root element."""
    lines = ['<?xml version="1.0" encoding="utf-8"?>'] + root.lines()
    text = "\n".join(lines).replace("\r\n", "\n").replace("\n", EOL)
    return BOM + text.encode("utf-8")


def condition(configuration: str) -> str:
    return f"'$(Configuration)|$(Platform)'=='{configuration}|Win32'"


def guid(kind: str, key: str) -> str:
    """A GUID that is the same on every run: uuid5 of `key`."""
    return "{" + str(uuid.uuid5(_NAMESPACE, f"{kind}:{key.lower()}")) + "}"


# --- conversion ----------------------------------------------------------------

@dataclass
class Configuration:
    name: str                   # "Release"
    vc6: str                    # "Heroes3 - Win32 Release"
    type: str                   # MSBuild ConfigurationType
    general: dict = field(default_factory=dict)     # the Configuration property group
    properties: dict = field(default_factory=dict)  # OutDir, IntDir, TargetName, ...
    definitions: dict = field(default_factory=dict)  # "ClCompile" -> metadata, ...
    options: dict = field(default_factory=dict)     # tool -> [Opt] of the project
    macros: dict = field(default_factory=dict)      # Developer Studio's macros, literal


@dataclass
class Item:
    type: str                   # ClCompile, ClInclude, CustomBuild, ...
    include: str                # as the .vcxproj spells it
    source: str                 # as the .dsp spells it
    group: tuple[str, ...] = ()
    metadata: list[tuple[str, str, str]] = field(default_factory=list)
    # (name, configuration or "", value)


@dataclass
class Upgraded:
    """One project, read and mapped."""
    name: str
    source: str                 # the .dsp, from the workspace's directory
    target: str                 # the .vcxproj, from the solution's directory
    guid: str
    dsp: DspProject
    configurations: list[Configuration] = field(default_factory=list)
    items: list[Item] = field(default_factory=list)
    groups: list[Group] = field(default_factory=list)
    references: list[str] = field(default_factory=list)     # project names
    keyword: str = "Win32Proj"

    def configuration(self, name: str) -> Configuration:
        return next(c for c in self.configurations if c.name == name)


@dataclass
class Conversion:
    solution: str                               # path of the .sln
    projects: list[Upgraded]
    files: dict[str, bytes]                     # path -> content, in writing order
    report: Report

    def project(self, name: str) -> Upgraded:
        return next(p for p in self.projects if p.name == name)

    def text(self, suffix: str) -> str:
        """The content of the one output file whose path ends in `suffix`."""
        found = [data for path, data in self.files.items() if path.endswith(suffix)]
        if len(found) != 1:
            raise KeyError(suffix)
        return found[0].decode("utf-8-sig")


def configuration_name(project: str, full: str) -> str:
    """"Heroes3 - Win32 Release" -> "Release"; a name of another form is kept."""
    name = full
    if name.lower().startswith(project.lower() + " - "):
        name = name[len(project) + 3:]
    if name.lower().startswith("win32 ") and name[6:].strip():
        name = name[6:].strip()
    return name


def item_type(path: str) -> str:
    extension = ntpath.splitext(path)[1].lower()
    return next((kind for kind, extensions in ITEM_TYPES.items() if extension in extensions),
                "None")


def expand(text: str, macros: dict[str, str], unknown: set[str] | None = None) -> str:
    """`text` with Developer Studio's `$(Name)` macros replaced by their
    values. Names are matched without regard to case; unknown ones stay."""
    lowered = {name.lower(): value for name, value in macros.items()}

    def replace(match: re.Match) -> str:
        name = match[1].lower()
        if name in lowered:
            return lowered[name]
        if unknown is not None:
            unknown.add(match[1])
        return match[0]
    for _round in range(4):             # macros may name other macros
        expanded = re.sub(r'\$\((\w+)\)', replace, text)
        if expanded == text:
            break
        text = expanded
    return text


def _same_directory(left: str, right: str) -> bool:
    def normal(path: str) -> str:
        return ntpath.normpath(path.replace("/", "\\") or ".").lower()
    return normal(left) == normal(right)


def _character_set(defines: list[str]) -> tuple[str, str | None]:
    names = {define.partition("=")[0] for define in defines}
    wide, multibyte = {"_UNICODE", "UNICODE"} & names, "_MBCS" in names
    if wide and multibyte:
        return "NotSet", "defines both _MBCS and a Unicode macro; CharacterSet NotSet"
    if len(wide) == 2:
        return "Unicode", None
    if wide:
        return "NotSet", (f"defines {sorted(wide)[0]} only; CharacterSet Unicode would "
                          "define both _UNICODE and UNICODE, so it stays NotSet and the "
                          "define is kept")
    return ("MultiByte" if multibyte else "NotSet"), None


_MFC = {"0": "false", "1": "Static", "2": "Dynamic", "5": "Static", "6": "Dynamic"}
_EVENTS = {"PreLink": "PreLinkEvent", "PostBuild": "PostBuildEvent",
           "PreBuild": "PreBuildEvent"}
#: `# PROP` names that say nothing a .vcxproj holds.
_QUIET_PROPS = {"AllowPerConfigDependencies", "Use_MFC", "Use_Debug_Libraries",
                "Output_Dir", "Intermediate_Dir", "Target_Dir", "Ignore_Export_Lib",
                "Scc_ProjName", "Scc_LocalPath", "Cmd_Line", "Rebuild_Opt", "Target_File",
                "Bsc_Name", "Exclude_From_Build", "Exclude_From_Scan",
                "Ignore_Default_Tool", "Default_Filter"}
_DEFAULT_TOOLS = {"CPP": ("cl.exe",), "RSC": ("rc.exe",), "MTL": ("midl.exe", "mktyplib.exe"),
                  "BSC32": ("bscmake.exe",), "LINK32": ("link.exe",),
                  "LIB32": ("link.exe -lib", "lib.exe")}


class _ProjectUpgrade:
    """The mapping of one parsed project."""

    def __init__(self, dsp: DspProject, upgraded: Upgraded, report: Report, prefix: str,
                 toolset: str, workspace_directory: str, workspace_name: str):
        self.dsp = dsp
        self.out = upgraded
        self.report = report
        self.prefix = prefix
        self.toolset = toolset
        self.workspace_directory = workspace_directory  # from the .dsp's directory
        self.workspace_name = workspace_name
        self.context = Context(report, upgraded.name, prefix)
        self.unknown_macros: set[str] = set()

    def note(self, kind, subject, text, configuration="", file=""):
        self.report.add(self.out.name, kind, subject, text, configuration, file)

    # -- configurations

    def run(self) -> bool:
        dsp, name = self.dsp, self.out.name
        if dsp.version and dsp.version not in ("5.00", "6.00"):
            self.note(STRUCTURE, "", f"format version {dsp.version}: read as a Developer "
                                     "Studio 6 file")
        for number, line in dsp.unread:
            self.note(STRUCTURE, "", f"line {number} not understood and skipped: "
                                     f"`{line.strip()}`")
        taken: dict[str, str] = {}
        for full in dsp.all_configurations():
            code = dsp.target_code(full)
            short = configuration_name(dsp.name or name, full)
            if code >> 8 != X86:
                title = dsp.based_on.get(full, hex(code))
                self.note(STRUCTURE, "", f"configuration \"{full}\" is based on \"{title}\", "
                                         "not an x86 target; left out")
                continue
            if short.lower() in taken:
                short = full
            taken[short.lower()] = full
            kind = TARGET_TYPES.get(code & 0xff)
            if kind is None:
                self.note(STRUCTURE, "", f"target type {code:#06x} of \"{full}\" is not "
                                         "known; upgraded as a Utility project")
                kind = "Utility"
            self.out.configurations.append(Configuration(short, full, kind))
        if not self.out.configurations:
            return False
        for configuration in self.out.configurations:
            self.context.configuration = configuration.name
            self.configure(configuration, dsp.target_code(configuration.vc6))
        self.context.configuration = ""
        if self.prefix:
            self.note(STRUCTURE, "", f"the .vcxproj is not in the .dsp's directory "
                      f"(`{self.prefix}` from it): every path is respelled to name the same "
                      "file, that directory heads the search paths of the linker, the "
                      "resource compiler and MIDL, which found files through the current "
                      "directory, and build steps start by changing to it")
        self.source_control()
        self.files()
        if self.unknown_macros:
            self.note(STRUCTURE, "", "macros in build steps left as written (MSBuild reads "
                                     "them as properties or environment variables): "
                      + ", ".join(f"`$({m})`" for m in sorted(self.unknown_macros)))
        return True

    def source_control(self) -> None:
        name = self.dsp.common.props.get("Scc_ProjName", "")
        if name:
            self.note(STRUCTURE, "", f"source-control binding `{name}` "
                                     f"(`{self.dsp.common.props.get('Scc_LocalPath', '')}`) "
                                     "is not carried over")

    def configure(self, configuration: Configuration, code: int) -> None:
        dsp, context, full = self.dsp, self.context, configuration.vc6
        settings = dsp.settings(full)
        lines = [entry for scope in settings for entry in scope.tools]
        for scope in settings:
            for tool, command in scope.macros.items():
                if tool in _DEFAULT_TOOLS and command.strip().lower() not in _DEFAULT_TOOLS[tool]:
                    self.note(STRUCTURE, f"{tool}={command.strip()}",
                              "the project names another tool than Visual C++'s own; "
                              "MSBuild runs the toolset's", configuration.name)
            for prop in scope.props:
                if prop not in _QUIET_PROPS:
                    self.note(STRUCTURE, f"# PROP {prop} {scope.props[prop]}",
                              "not a property this upgrade knows; not carried over",
                              configuration.name)
        for tool in PARSERS:
            configuration.options[tool] = evaluate([], lines, tool)
        unknown = sorted({tool for _op, tool, _text in lines if tool not in PARSERS})
        for tool in unknown:
            self.note(STRUCTURE, f"# ADD {tool}", "settings of a tool this upgrade does not "
                                                  "know; not carried over", configuration.name)

        general = configuration.general
        general["ConfigurationType"] = configuration.type
        general["UseDebugLibraries"] = (
            "true" if dsp.prop(full, "Use_Debug_Libraries", "0") == "1" else "false")
        general["PlatformToolset"] = self.toolset
        mfc = dsp.prop(full, "Use_MFC", "0")
        if mfc not in _MFC:
            self.note(STRUCTURE, f"# PROP Use_MFC {mfc}", "unknown value; read as no MFC",
                      configuration.name)
        if _MFC.get(mfc, "false") != "false":
            general["UseOfMfc"] = _MFC[mfc]
            self.out.keyword = "MFCProj"
        if dsp.prop(full, "Target_Dir"):
            self.note(STRUCTURE, f"# PROP Target_Dir {dsp.prop(full, 'Target_Dir')}",
                      "not carried over", configuration.name)

        output = dsp.prop(full, "Output_Dir")
        intermediate = dsp.prop(full, "Intermediate_Dir")
        properties = configuration.properties
        properties["OutDir"] = context.directory(output)
        properties["IntDir"] = context.directory(intermediate)
        if dsp.prop(full, "Ignore_Export_Lib", "0") == "1":
            properties["IgnoreImportLibrary"] = "true"

        # Developer Studio names the target after the project as the .dsp
        # calls it, MSBuild after the project as the solution does.
        stem = self.out.name
        extension = TARGET_EXTENSIONS.get(configuration.type, "")
        target = ntpath.join(output or ".", (dsp.name or stem) + extension)
        if dsp.name and dsp.name != stem and extension:
            properties["TargetName"] = dsp.name
        definitions = configuration.definitions

        if configuration.type == "Makefile":
            command = dsp.prop(full, "Cmd_Line")
            properties["NMakeBuildCommandLine"] = command
            properties["NMakeReBuildCommandLine"] = (
                f"{command} {dsp.prop(full, 'Rebuild_Opt')}".strip())
            if dsp.prop(full, "Target_File"):
                target = dsp.prop(full, "Target_File")
                properties["NMakeOutput"] = context.path(target)
            self.note(STRUCTURE, "", "an external-target (makefile) project: the build "
                      "command line is carried over; there is no clean command line in a "
                      ".dsp", configuration.name)
        else:
            if configuration.type != "Utility" or configuration.options["CPP"]:
                cl = map_cl(configuration.options["CPP"], context)
                character_set, remark = _character_set(cl.get("PreprocessorDefinitions", []))
                general["CharacterSet"] = character_set
                if remark:
                    self.note(APPROXIMATED, "CharacterSet", remark, configuration.name)
                definitions["ClCompile"] = cl
            librarian = configuration.type == "StaticLibrary"
            tool, element = ("LIB32", "Lib") if librarian else ("LINK32", "Link")
            if configuration.type != "Utility":
                link = map_link(configuration.options[tool], context, librarian)
                if any(o.name == "dll" for o in configuration.options[tool]) \
                        and configuration.type == "Application":
                    self.note(STRUCTURE, "/dll", "the linker line builds a DLL in a project "
                              "whose target type is an application; the target type is kept",
                              configuration.name)
                target = self.output(configuration, link, target, stem, extension, element)
                incremental = link.pop("@incremental", None)
                if incremental:
                    properties["LinkIncremental"] = incremental
                definitions[element] = link
            if configuration.options["RSC"]:
                definitions["ResourceCompile"] = map_rc(configuration.options["RSC"], context)
            if configuration.options["MTL"]:
                definitions["Midl"] = map_midl(configuration.options["MTL"], context)
            if configuration.options["BSC32"]:
                definitions["Bscmake"] = map_bsc(configuration.options["BSC32"], context)

        directory = ntpath.dirname(target) or "."
        configuration.macros = {
            "OutDir": output or ".", "IntDir": intermediate or ".", "ProjDir": ".",
            "WkspDir": self.workspace_directory or ".", "WkspName": self.workspace_name,
            "TargetPath": target, "TargetDir": directory,
            "TargetName": ntpath.splitext(ntpath.basename(target))[0],
            "InputPath": target, "InputDir": directory,
            "InputName": ntpath.splitext(ntpath.basename(target))[0],
            "CFG": full,
        }
        for scope in settings:
            self.steps(configuration, scope)

    def output(self, configuration, link, target, stem, extension, element) -> str:
        """Carry `/out` over as TargetName/TargetExt where it lies in the
        output directory, else as OutputFile. Returns the target's path as
        the .dsp spells it."""
        named = link.pop("@out", None)
        if not named:
            return target
        directory, base = ntpath.split(named.replace("/", "\\"))
        name, suffix = ntpath.splitext(base)
        properties = configuration.properties
        properties.pop("TargetName", None)
        if name != stem:
            properties["TargetName"] = name
        if suffix.lower() != extension:
            properties["TargetExt"] = suffix
        output = self.dsp.prop(configuration.vc6, "Output_Dir")
        intermediate = self.dsp.prop(configuration.vc6, "Intermediate_Dir")
        directory = expand(directory, {"OutDir": output or ".", "IntDir": intermediate or "."})
        if not _same_directory(directory, output):
            link["OutputFile"] = self.context.path(named)
            self.note(STRUCTURE, f"/out:\"{named}\"",
                      f"the {element.lower()} output is not in the output directory; "
                      "written as OutputFile, for which MSBuild warns (MSB8012)",
                      configuration.name)
        return named.replace("/", "\\")

    # -- build steps

    def command(self, lines: list[str], macros: dict[str, str]) -> str:
        expanded = [escape(expand(line, macros, self.unknown_macros)) for line in lines]
        if self.prefix:
            expanded.insert(0, f'cd /d "$(ProjectDir){self.prefix}"')
        return Spelled("\n".join(expanded))

    def custom(self, custom: CustomBuild, macros: dict[str, str],
               dependencies: list[str]) -> dict[str, str]:
        """A custom build step as Command, Message, Outputs and inputs."""
        macros = {**macros, **{name: "\t".join(value) for name, value in custom.macros.items()
                               if len(value) == 1}}
        blocks: list[list[str]] = []
        outputs: list[str] = []
        inputs = list(dependencies)
        for targets, sources, commands in custom.rules:
            for target in targets:
                path = self.context.path(expand(target, macros, self.unknown_macros))
                if path not in outputs:
                    outputs.append(path)
            for source in sources:
                if source.strip('"').upper() in ("$(SOURCE)", "$(INTDIR)", "$(OUTDIR)"):
                    continue
                if source not in inputs:
                    inputs.append(source)
            lines: list[str] = []
            for command in commands:
                match = re.fullmatch(r'\$\((\w+)\)', command)
                multi = match and next((value for name, value in custom.macros.items()
                                        if name.lower() == match[1].lower()), None)
                lines += multi if multi else [command]
            if lines and lines not in blocks:
                blocks.append(lines)
        out = {"Command": self.command([line for block in blocks for line in block], macros)}
        if custom.description:
            out["Message"] = escape(expand(custom.description, macros, self.unknown_macros))
        out["Outputs"] = Spelled(";".join(escape(path) for path in outputs))
        if inputs:
            out["Inputs"] = Spelled(";".join(
                escape(self.context.path(expand(path, macros, self.unknown_macros)))
                for path in inputs))
        return out

    def steps(self, configuration: Configuration, scope: Settings) -> None:
        """The project's own steps: pre-link, post-build, custom build."""
        if scope.custom:
            step = self.custom(scope.custom, configuration.macros, [])
            if "Inputs" not in step:
                step["Inputs"] = Spelled("$(TargetPath)")
            configuration.definitions["CustomBuildStep"] = step
            self.note(STRUCTURE, "# Begin Custom Build",
                      "the project's custom build step becomes CustomBuildStep, run behind "
                      "the link when its outputs are older than the target",
                      configuration.name)
        names = {name.rpartition("_")[0] for name in scope.events}
        macros = {**configuration.macros, **scope.event_macros}
        for name in sorted(names):
            commands = [part for part in scope.events.get(f"{name}_Cmds", "").split("\t")
                        if part.strip()]
            if name not in _EVENTS:
                self.note(STRUCTURE, f"{name}_Cmds", "a build step this upgrade does not "
                                                     "know; not carried over",
                          configuration.name)
                continue
            event = {"Command": self.command(commands, macros)}
            description = scope.events.get(f"{name}_Desc", "")
            if description:
                event["Message"] = escape(expand(description, macros, self.unknown_macros))
            configuration.definitions[_EVENTS[name]] = event

    # -- files

    def files(self) -> None:
        context, dsp = self.context, self.dsp
        self.out.groups = list(dsp.groups)
        definitions: list[tuple[str, SourceFile]] = []
        for file in dsp.files:
            natural = item_type(file.path)
            stepped = [c.name for c in self.out.configurations
                       if any(s.custom for s in file.settings(c.vc6))]
            kind = "CustomBuild" if stepped else natural
            item = Item(kind, context.path(file.path, item=True), file.path, file.group)
            self.out.items.append(item)
            context.file = file.path
            if stepped:
                item.metadata.append(("FileType", "", "Document"))
                if natural in ITEM_TOOLS and len(stepped) < len(self.out.configurations):
                    rest = [c.name for c in self.out.configurations if c.name not in stepped]
                    self.note(STRUCTURE, "# Begin Custom Build",
                              "a file is one item type in MSBuild: with a custom build step "
                              f"in {', '.join(stepped)}, it is no longer built by its own "
                              f"tool in {', '.join(rest)}", file=file.path)
            for configuration in self.out.configurations:
                context.configuration = configuration.name
                self.file(item, file, configuration)
            if natural == "None" and ntpath.splitext(file.path)[1].lower() == ".def":
                definitions.append((item.include, file))
        context.file = context.configuration = ""
        for include, file in definitions[:1]:
            for configuration in self.out.configurations:
                link = configuration.definitions.get("Link")
                excluded = any(s.props.get("Exclude_From_Build") == "1"
                               for s in file.settings(configuration.vc6))
                if link is not None and "ModuleDefinitionFile" not in link and not excluded:
                    link["ModuleDefinitionFile"] = include
                    self.note(STRUCTURE, file.path, "Developer Studio gave the linker a "
                              "project's .def file without an option; written as "
                              "ModuleDefinitionFile", configuration.name)

    def file(self, item: Item, file: SourceFile, configuration: Configuration) -> None:
        context, name = self.context, configuration.name
        scopes = file.settings(configuration.vc6)
        props: dict[str, str] = {}
        lines: list[tuple[str, str, str]] = []
        custom, dependencies = None, []
        for scope in scopes:
            props.update(scope.props)
            lines += scope.tools
            custom = scope.custom or custom
            for macro, value in scope.macros.items():
                if macro.upper().startswith("USERDEP_"):
                    dependencies += [_unquote(part) for part in value.split("\t") if part.strip()]
        changes: list[str] = []
        excluded = props.get("Exclude_From_Build") == "1"
        if excluded:
            item.metadata.append(("ExcludedFromBuild", name, "true"))
            changes.append("ExcludedFromBuild true")
        for prop in props:
            if prop not in _QUIET_PROPS:
                self.note(PER_FILE, f"# PROP {prop} {props[prop]}", "not carried over",
                          name, file.path)
        tool = ITEM_TOOLS.get(item.type)
        written = [f"# {op} {used} {text}" for op, used, text in lines]
        if props.get("Intermediate_Dir"):
            written.append(f"# PROP Intermediate_Dir \"{props['Intermediate_Dir']}\"")
            if item.type == "ClCompile":
                value = context.directory(props["Intermediate_Dir"])
                if value != configuration.properties.get("IntDir"):
                    item.metadata.append(("ObjectFileName", name, value))
                    changes.append(f"ObjectFileName {value}")
        if tool and any(used == tool for _op, used, _text in lines):
            context.file_scope = True
            options = evaluate(configuration.options[tool], lines, tool, own=True)
            meta = MAPPERS[tool](options, context)
            context.file_scope = False
            project = configuration.definitions.get(ITEM_TOOLS_ELEMENT[tool], {})
            implied = implied_cl if tool == "CPP" else None
            for key, value in file_metadata(meta, project, implied).items():
                item.metadata.append((key, name, value))
                replaced = key in LISTS and project.get(key) and f"%({key})" not in value
                changes.append((f"{key} {value}" if value else f"{key} (empty)")
                               + (", replacing the project's list" if replaced else ""))
        foreign = sorted({used for _op, used, _text in lines if used != tool})
        if custom:
            macros = {**configuration.macros, "InputPath": file.path,
                      "InputDir": ntpath.dirname(file.path) or ".",
                      "InputName": ntpath.splitext(ntpath.basename(file.path))[0],
                      "InputExt": ntpath.splitext(file.path)[1]}
            step = self.custom(custom, macros, dependencies)
            for key, element in (("Command", "Command"), ("Message", "Message"),
                                 ("Outputs", "Outputs"), ("Inputs", "AdditionalInputs")):
                if key in step:
                    item.metadata.append((element, name, step[key]))
            written.append("# Begin Custom Build")
            changes.append("a CustomBuild item with the step's commands and outputs")
        elif item.type == "CustomBuild" and not excluded:
            item.metadata.append(("ExcludedFromBuild", name, "true"))
        if excluded:
            written.append("# PROP Exclude_From_Build 1")
        if not written:
            return
        unused = (f"the {', '.join(foreign)} settings do not apply to a {item.type} item "
                  "and are not carried over")
        if changes:
            result = "; ".join(changes) + (f" ({unused})" if foreign else "")
        elif foreign:
            result = unused
        else:
            result = "nothing to write: the upgraded project already says the same"
        self.note(PER_FILE, "; ".join(written), result, name, file.path)


ITEM_TOOLS_ELEMENT = {"CPP": "ClCompile", "RSC": "ResourceCompile", "MTL": "Midl"}


# --- writing -------------------------------------------------------------------

def _properties(parent: Element, values: dict, **attributes: str) -> Element:
    group = parent.add("PropertyGroup", **attributes)
    for key, value in values.items():
        group.add(key, value)
    return group


def project_xml(project: Upgraded, toolset: str, sdk: str | None,
                references: list[tuple[str, str]]) -> Element:
    """The .vcxproj, in the order Visual Studio writes its parts."""
    tools_version, project_version = TOOLSETS[_toolset_family(toolset)][:2]
    attributes = {"DefaultTargets": "Build"}
    if tools_version:
        attributes["ToolsVersion"] = tools_version
    root = Element("Project", **attributes, xmlns=XMLNS)
    configurations = root.add("ItemGroup", Label="ProjectConfigurations")
    for configuration in project.configurations:
        entry = configurations.add("ProjectConfiguration",
                                   Include=f"{configuration.name}|Win32")
        entry.add("Configuration", configuration.name)
        entry.add("Platform", "Win32")
    stem = ntpath.splitext(ntpath.basename(project.target))[0]
    globals_ = {}
    if project_version:
        globals_["VCProjectVersion"] = project_version
    globals_["Keyword"] = project.keyword
    globals_["ProjectGuid"] = project.guid
    globals_["RootNamespace"] = re.sub(r'\W', "", project.name) or "Project"
    if project.name != stem:
        globals_["ProjectName"] = project.name
    if sdk:
        globals_["WindowsTargetPlatformVersion"] = sdk
    _properties(root, globals_, Label="Globals")
    root.add("Import", Project="$(VCTargetsPath)\\Microsoft.Cpp.Default.props")
    for configuration in project.configurations:
        _properties(root, configuration.general, Condition=condition(configuration.name),
                    Label="Configuration")
    root.add("Import", Project="$(VCTargetsPath)\\Microsoft.Cpp.props")
    root.add("ImportGroup", Label="ExtensionSettings").open = True
    root.add("ImportGroup", Label="Shared").open = True
    for configuration in project.configurations:
        sheets = root.add("ImportGroup", Label="PropertySheets",
                          Condition=condition(configuration.name))
        sheets.add("Import", Project="$(UserRootDir)\\Microsoft.Cpp.$(Platform).user.props",
                   Condition="exists('$(UserRootDir)\\Microsoft.Cpp.$(Platform).user.props')",
                   Label="LocalAppDataPlatform")
    root.add("PropertyGroup", Label="UserMacros")
    for configuration in project.configurations:
        _properties(root, configuration.properties, Condition=condition(configuration.name))
    for configuration in project.configurations:
        if not configuration.definitions:
            continue
        group = root.add("ItemDefinitionGroup", Condition=condition(configuration.name))
        for element, meta in configuration.definitions.items():
            tool = group.add(element)
            tool.open = True
            for key in _sorted(meta):
                tool.add(key, spell(key, meta[key]))
    for kind in ITEM_ORDER:
        items = [item for item in project.items if item.type == kind]
        if not items:
            continue
        group = root.add("ItemGroup")
        for item in items:
            entry = group.add(kind, Include=escape(item.include))
            for name, configuration, value in item.metadata:
                if configuration:
                    entry.add(name, value, Condition=condition(configuration))
                else:
                    entry.add(name, value)
    if references:
        group = root.add("ItemGroup")
        for include, reference in references:
            group.add("ProjectReference", Include=include).add("Project", reference)
    root.add("Import", Project="$(VCTargetsPath)\\Microsoft.Cpp.targets")
    root.add("ImportGroup", Label="ExtensionTargets").open = True
    return root


def filters_xml(project: Upgraded) -> Element:
    """The .vcxproj.filters: one filter per group, every file in its group."""
    root = Element("Project", ToolsVersion="4.0", xmlns=XMLNS)
    if project.groups:
        group = root.add("ItemGroup")
        for entry in project.groups:
            path = "\\".join(entry.path)
            element = group.add("Filter", Include=path)
            element.add("UniqueIdentifier", guid("filter", f"{project.guid}:{path}"))
            if entry.filter:
                element.add("Extensions", entry.filter)
    for kind in ITEM_ORDER:
        items = [item for item in project.items if item.type == kind]
        if not items:
            continue
        group = root.add("ItemGroup")
        for item in items:
            element = group.add(kind, Include=escape(item.include))
            if item.group:
                element.add("Filter", "\\".join(item.group))
    return root


def _toolset_family(toolset: str) -> str:
    """v141_xp -> v141; an unknown toolset is written like the newest known."""
    match = re.match(r'v\d+', toolset)
    family = match[0] if match else toolset
    return family if family in TOOLSETS else "v143"


def solution_text(name: str, projects: list[Upgraded], toolset: str) -> bytes:
    """The .sln: UTF-8 with a byte-order mark and an empty first line, tabs,
    CRLF, as Visual Studio saves it."""
    comment, version = TOOLSETS[_toolset_family(toolset)][2:]
    lines = ["", "Microsoft Visual Studio Solution File, Format Version 12.00", comment,
             f"VisualStudioVersion = {version}", "MinimumVisualStudioVersion = 10.0.40219.1"]
    by_name = {project.name: project for project in projects}
    for project in projects:
        lines.append(f'Project("{CPP_PROJECT_TYPE}") = "{project.name}", '
                     f'"{project.target}", "{project.guid.upper()}"')
        if project.references:
            lines.append("\tProjectSection(ProjectDependencies) = postProject")
            for reference in project.references:
                other = by_name[reference].guid.upper()
                lines.append(f"\t\t{other} = {other}")
            lines.append("\tEndProjectSection")
        lines.append("EndProject")
    names: list[str] = []
    for project in projects:
        names += [c.name for c in project.configurations if c.name not in names]
    names.sort(key=str.lower)
    lines += ["Global", "\tGlobalSection(SolutionConfigurationPlatforms) = preSolution"]
    lines += [f"\t\t{each}|Win32 = {each}|Win32" for each in names]
    lines += ["\tEndGlobalSection",
              "\tGlobalSection(ProjectConfigurationPlatforms) = postSolution"]
    for project in projects:
        for each in names:
            used = solution_configuration(project, each)
            lines.append(f"\t\t{project.guid.upper()}.{each}|Win32.ActiveCfg = {used}|Win32")
            lines.append(f"\t\t{project.guid.upper()}.{each}|Win32.Build.0 = {used}|Win32")
    lines += ["\tEndGlobalSection", "\tGlobalSection(SolutionProperties) = preSolution",
              "\t\tHideSolutionNode = FALSE", "\tEndGlobalSection",
              "\tGlobalSection(ExtensibilityGlobals) = postSolution",
              f"\t\tSolutionGuid = {guid('solution', name).upper()}",
              "\tEndGlobalSection", "EndGlobal", ""]
    return BOM + EOL.join(lines).encode("utf-8")


def solution_configuration(project: Upgraded, name: str) -> str:
    """The project's configuration a solution configuration builds: the one
    of that name, else the project's default (`CFG=`), else its first."""
    own = [c.name for c in project.configurations]
    if name in own:
        return name
    default = next((c.name for c in project.configurations
                    if c.vc6 == project.dsp.default), None)
    return default or own[0]


def _native(path: str) -> str:
    """A path a project file spells, as a path of this system."""
    return path.replace("\\", os.sep).replace("/", os.sep)


def _find(directory: str, relative: str) -> str | None:
    """`relative` (as a project file spells it) under `directory`, matched
    without regard to case where the exact name does not exist."""
    current = directory
    drive, rest = ntpath.splitdrive(relative)
    if drive or relative.startswith(("\\", "/")):
        return relative if os.path.isfile(relative) else None
    for part in [p for p in re.split(r'[\\/]', rest) if p not in ("", ".")]:
        candidate = os.path.join(current, part)
        if part != ".." and not os.path.exists(candidate):
            try:
                names = os.listdir(current)
            except OSError:
                return None
            match = [name for name in names if name.lower() == part.lower()]
            if not match:
                return None
            candidate = os.path.join(current, match[0])
        current = candidate
    return current if os.path.isfile(current) else None


def _windows(path: str) -> str:
    return path.replace(os.sep, "\\").replace("/", "\\")


def convert(source: str, out: str | None = None, toolset: str = "v143",
            sdk: str | None = None, encoding: str = "cp1252") -> Conversion:
    """Upgrade the workspace or project at `source`.

    Nothing is written: Conversion.files holds every output file's content
    under the path `write` gives it. Without `out` the files lie beside
    their sources. With `out` the solution lies there and each project in
    the subdirectory it has under the workspace; every path in them still
    names the file it named in the .dsp, and build steps start by changing
    to the .dsp's directory."""
    source = os.path.abspath(source)
    base = os.path.dirname(source)
    stem, extension = os.path.splitext(os.path.basename(source))
    target = os.path.abspath(out) if out else base
    report = Report(os.path.basename(source), stem + ".sln", toolset)
    with open(source, "rb") as stream:
        text = decode(stream.read(), encoding)
    if extension.lower() == ".dsw":
        workspace = parse_dsw(text)
        if not workspace.projects:
            raise ValueError(f"{source}: no project in the workspace")
    elif extension.lower() == ".dsp":
        name = parse_dsp(text).name or stem
        workspace = DswWorkspace("", [DswProject(name, os.path.basename(source))])
    else:
        raise ValueError(f"{source}: neither a .dsw nor a .dsp")
    if workspace.source_control or any(p.source_control for p in workspace.projects):
        report.add("", STRUCTURE, "", "the workspace's source-control bindings are not "
                                      "carried over")

    upgraded: list[Upgraded] = []
    taken: set[str] = set()
    for entry in workspace.projects:
        found = _find(base, entry.path)
        if found is None:
            report.add("", STRUCTURE, "", f"project \"{entry.name}\": `{entry.path}` does "
                                          "not exist; left out of the solution")
            continue
        with open(found, "rb") as stream:
            dsp = parse_dsp(decode(stream.read(), encoding), found)
        relative = os.path.relpath(found, base)
        directory, file_stem = os.path.dirname(relative), os.path.splitext(
            os.path.basename(relative))[0]
        if relative.startswith(os.pardir) or os.path.isabs(relative):
            if out:
                directory = ""          # a project outside the workspace's tree
            else:
                directory = os.path.dirname(found)
        project_target = os.path.normpath(os.path.join(target, directory,
                                                       file_stem + ".vcxproj"))
        if project_target.lower() in taken:
            raise ValueError(f"{entry.name}: {project_target} is written twice")
        taken.add(project_target.lower())
        sources = os.path.dirname(found)
        prefix = ""
        if os.path.normcase(os.path.dirname(project_target)) != os.path.normcase(sources):
            prefix = _windows(os.path.relpath(sources, os.path.dirname(project_target)))
        project = Upgraded(
            entry.name, _windows(relative),
            _windows(os.path.relpath(project_target, target)),
            guid("project", ntpath.normpath(_windows(relative))), dsp)
        if dsp.name and dsp.name != entry.name:
            report.add(entry.name, STRUCTURE, "", f"the project file calls itself "
                                                  f"\"{dsp.name}\"; the workspace's name is used")
        report.projects.append((entry.name, project.source, project.target, []))
        mapping = _ProjectUpgrade(dsp, project, report, prefix, toolset,
                                  _windows(os.path.relpath(base, sources)), stem)
        if not mapping.run():
            report.add(entry.name, STRUCTURE, "", "no x86 configuration; left out of the "
                                                  "solution")
            continue
        report.projects[-1][3].extend((c.vc6, c.name) for c in project.configurations)
        upgraded.append(project)
        project.references = list(dict.fromkeys(entry.dependencies))

    names = {project.name for project in upgraded}
    if len(names) != len(upgraded):
        raise ValueError(f"{source}: two projects of the workspace have one name")
    files: dict[str, bytes] = {}
    for project in upgraded:
        missing = [name for name in project.references if name not in names]
        for name in missing:
            report.add(project.name, STRUCTURE, "", f"the dependency on \"{name}\" is "
                                                    "dropped: that project is not in the solution")
        project.references = [name for name in project.references if name in names]
        references = []
        for name in project.references:
            other = next(p for p in upgraded if p.name == name)
            references.append((ntpath.relpath(other.target,
                                              ntpath.dirname(project.target) or "."),
                               other.guid))
            report.add(project.name, STRUCTURE, "", f"depends on \"{name}\": a "
                       "ProjectReference and a solution build dependency. As in Developer "
                       "Studio, a library that project builds is linked in")
        path = os.path.join(target, _native(project.target))
        files[path] = document(project_xml(project, toolset, sdk, references))
        files[path + ".filters"] = document(filters_xml(project))
    solution = os.path.join(target, stem + ".sln")
    files = {solution: solution_text(stem, upgraded, toolset), **files}
    for project in upgraded:
        own = [c.name for c in project.configurations]
        every: list[str] = []
        for other in upgraded:
            every += [c.name for c in other.configurations if c.name not in every]
        for name in every:
            if name not in own:
                report.add(project.name, STRUCTURE, "", f"has no configuration \"{name}\"; "
                           f"the solution's {name} builds its "
                           f"{solution_configuration(project, name)}")
    report.written = [_windows(os.path.relpath(path, target)) for path in files]
    return Conversion(solution, upgraded, files, report)


def write(conversion: Conversion, report: bool = False) -> list[str]:
    """Write the conversion's files; returns the paths whose content changed."""
    files = dict(conversion.files)
    if report:
        path = os.path.splitext(conversion.solution)[0] + ".upgrade.md"
        files[path] = conversion.report.markdown().encode("utf-8")
    changed = []
    for path, data in files.items():
        if os.path.isfile(path):
            with open(path, "rb") as stream:
                if stream.read() == data:
                    continue
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "wb") as stream:
            stream.write(data)
        changed.append(path)
    return changed


def main(argv: list[str] | None = None, prog: str | None = None) -> int:
    parser = argparse.ArgumentParser(
        prog=prog, description="Upgrade a Visual C++ 6 workspace (.dsw) or project (.dsp) "
                               "to a Visual Studio solution, .vcxproj and .vcxproj.filters.",
        epilog="The result describes the projects; it is not a promise that they build. "
               "The report says what had no exact equivalent.")
    parser.add_argument("source", help="a .dsw (its .dsp files are read too) or one .dsp")
    parser.add_argument("--out", metavar="DIR",
                        help="directory of the solution (default: beside the source); the "
                             "projects keep their subdirectories and their paths still name "
                             "the original files")
    parser.add_argument("--toolset", default="v143",
                        help="PlatformToolset: v143 (default), v142, v141, v141_xp, ...")
    parser.add_argument("--sdk", metavar="VERSION",
                        help="WindowsTargetPlatformVersion (default: 10.0, the newest "
                             "installed, from v142 on; none before)")
    parser.add_argument("--encoding", default="cp1252",
                        help="code page of project files that are not UTF-8 (default cp1252)")
    parser.add_argument("--report", action="store_true",
                        help="also write the report as NAME.upgrade.md beside the solution")
    parser.add_argument("--quiet", action="store_true", help="do not print the report")
    parser.add_argument("--dry-run", action="store_true", help="write nothing")
    args = parser.parse_args(argv)
    sdk = args.sdk
    if sdk is None and _toolset_family(args.toolset) in ("v142", "v143"):
        sdk = "10.0"
    try:
        conversion = convert(args.source, args.out, args.toolset, sdk, args.encoding)
    except (OSError, ValueError) as error:
        print(f"dsp2vcxproj: {error}", file=sys.stderr)
        return 1
    if not args.quiet:
        sys.stdout.write(conversion.report.markdown())
    if not args.dry_run:
        changed = write(conversion, args.report)
        total = len(conversion.files) + (1 if args.report else 0)
        print(f"dsp2vcxproj: {len(changed)} of {total} files written under "
              f"{os.path.dirname(conversion.solution)}", file=sys.stderr)
    return 0


if __name__ == "__main__":
    sys.exit(main())
