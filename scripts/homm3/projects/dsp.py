"""homm3.projects.dsp - Developer Studio 6 `.dsp`/`.dsw` text, written and read.

`project_text`/`workspace_text` write a homm3.projects.model workspace in
the "Format Version 6.00" form the IDE stores. `read_project`/
`read_workspace` read such files back without the model: a project's
`# ADD CPP` line, each file's `# ADD CPP` / `# SUBTRACT CPP` settings and
the `# ADD LINK32` / `# ADD LIB32` lines evaluate to the command lines the
IDE would run, in the manifests' flag spelling, so that they can be compared
with the configured build (homm3.projects.check).

How a flag is stored:
- the project's `# ADD CPP` line holds the project's whole compiler line;
- a file that adds a flag has `# ADD CPP <flag>`; a flag of an exclusive
  setting (calling convention, run-time library, optimization, inline
  expansion, precompiled header) replaces the project's;
- a file without the project's precompiled header has
  `# SUBTRACT CPP /YX /Yc /Yu`, the IDE's "Not using precompiled headers".
A manifest difference with no such form raises ValueError: it is a finding
about the flag model, not something to paper over here.
"""
from __future__ import annotations

import ntpath
import posixpath
import re
from dataclasses import dataclass, field

from homm3.projects.model import APPLICATION, CONFIGURATION, LIBRARY, Project, Workspace

EOL = "\r\n"            # Developer Studio rejects a .dsp with bare line feeds
MARKER = "Reconstructed by `homm3 projects write`"
COMMENT = [
    f"# {MARKER} (homm3.projects) from the build's unit",
    "# manifests and the recovered retail link lines. Not the original file:",
    "# docs/reference/vc6-projects.md says what is evidenced and what is convention.",
]
TARGETS = {APPLICATION: ('"Win32 (x86) Application"', "0x0101"),
           LIBRARY: ('"Win32 (x86) Static Library"', "0x0104")}
SOURCE_FILTER = "cpp;c;cxx;rc;def;r;odl;idl;hpj;bat"

#: Settings of which a compile has one value: a file's flag replaces the project's.
EXCLUSIVE = [("/Gd", "/Gr", "/Gz"), ("/ML", "/MT", "/MD", "/MLd", "/MTd", "/MDd"),
             ("/Od", "/O1", "/O2", "/Ox"), ("/Ob0", "/Ob1", "/Ob2"), ("/TC", "/TP")]
PCH = ("/YX", "/Yc", "/Yu")
NO_PCH = list(PCH)
#: The order Developer Studio writes the options it models in; the ones it
#: only keeps as typed text (/Oy-, /Og-, /FI) are placed by this module.
_ORDER = ["/nologo", "/G", "/Zp", "/M", "/W", "/GR", "/GX", "/Z", "/O", "/I", "/D",
          "/U", "/FI", "/Y", "", "/c"]


def _group(flag: str) -> tuple | None:
    if flag.startswith(PCH):
        return PCH
    return next((group for group in EXCLUSIVE if flag in group), None)


def _rank(flag: str) -> float:
    if flag in ("/nologo", "/c"):
        return _ORDER.index(flag)
    if flag.startswith("/O") and flag not in EXCLUSIVE[2]:
        return _ORDER.index("/O") + 0.5     # behind the level it modifies
    for prefix in ("/GR", "/GX", "/FI", "/Zp"):
        if flag.startswith(prefix):
            return _ORDER.index(prefix)
    return next((_ORDER.index(prefix) for prefix in ("/G", "/M", "/W", "/Z", "/O", "/I",
                                                     "/D", "/U", "/Y")
                 if flag.startswith(prefix)), _ORDER.index(""))


def ordered(flags) -> list[str]:
    """Flags in the order of a `# ADD CPP` line, which is also the order of
    the command line the IDE builds from its settings: an optimization level
    stands ahead of the switches that modify it. The sort is stable."""
    return sorted(flags, key=_rank)


def spell(flag: str) -> str:
    """A manifest flag as the IDE writes it: /DNAME -> /D "NAME"."""
    for prefix in ("/D", "/I", "/U"):
        if flag.startswith(prefix) and len(flag) > 2:
            return f'{prefix} "{flag[2:]}"'
    for prefix in ("/FI", *PCH):
        if flag.startswith(prefix) and len(flag) > 3:
            return f'{prefix}"{flag[3:].strip(chr(34))}"'
    return flag


def tokens(text: str) -> list[str]:
    """The options of an `# ADD`/`# SUBTRACT` line in manifest spelling:
    /D "NAME" -> /DNAME, /Yu"h" -> /Yuh, name.lib kept."""
    found = re.findall(r'(?:[^\s"]+|"[^"]*")+', text)
    out, index = [], 0
    while index < len(found):
        token = found[index]
        if token in ("/D", "/I", "/U") and index + 1 < len(found):
            index += 1
            token += found[index]
        out.append(token.replace('"', ""))
        index += 1
    return out


def override(base, flags) -> tuple[list[str], list[str]]:
    """(flags a file adds, flags it subtracts) against the project's `base`."""
    adds = [flag for flag in flags if flag not in base]
    subtracts = []
    for flag in base:
        if flag in flags:
            continue
        group = _group(flag)
        if group and any(_group(add) == group for add in adds):
            continue                    # replaced by the file's own value
        if group == PCH:
            subtracts = NO_PCH
            continue
        raise ValueError(f"a file without the project's {flag} has no per-file "
                         "setting in a .dsp")
    return adds, subtracts


def apply(base, adds, subtracts) -> list[str]:
    """A file's compiler flags: the project's, less the subtracted, with the
    added ones replacing a value of the same exclusive setting, in the
    IDE's order."""
    flags = [flag for flag in base
             if not any(flag == gone or (gone in PCH and flag.startswith(gone))
                        for gone in subtracts)]
    for add in adds:
        group = _group(add)
        if group:
            flags = [flag for flag in flags if _group(flag) != group]
        flags.append(add)
    return ordered(flags)


def same_flags(ours, theirs) -> bool:
    """Whether two compiler lines are one compile: the same flags, each
    line's optimization level ahead of the switches that modify it."""
    def level_first(flags):
        levels = [i for i, flag in enumerate(flags) if flag in EXCLUSIVE[2]]
        others = [i for i, flag in enumerate(flags)
                  if flag.startswith("/O") and flag not in EXCLUSIVE[2]]
        return not levels or not others or max(levels) < min(others)
    return (sorted(ours) == sorted(theirs)
            and level_first(list(ours)) == level_first(list(theirs)))


def windows(path: str, start: str) -> str:
    """Tree path `path` as a .dsp in tree directory `start` spells it."""
    relative = posixpath.relpath(path, start).replace("/", "\\")
    return relative if relative.startswith("..") else ".\\" + relative


def tree(path: str, start: str) -> str:
    """The tree path a .dsp in tree directory `start` means by `path`."""
    return posixpath.normpath(posixpath.join(start, path.replace("\\", "/")))


def _quoted(path: str) -> str:
    return f'"{path}"' if " " in path else path


def _cpp(project: Project, flags) -> str:
    includes = [f"/I{windows(directory, project.directory)}"
                for directory in project.includes]
    return " ".join(spell(flag) for flag in ordered([*flags, *includes]))


def _link(project: Project) -> str:
    """The `# ADD LINK32` line: the libraries, then the options in the
    IDE's lower case. LINK's default image base and the release
    configuration's /incremental:no are not written (read_project puts them
    back); the output is named where it is not the project's own name."""
    options = []
    for option in project.options:
        name, colon, value = option.partition(":")
        if name.upper() == "/BASE" and int(value, 0) == 0x400000:
            continue
        if option.upper() == "/INCREMENTAL:NO":
            continue
        if name.upper() == "/NODEFAULTLIB" and value:
            value = f'"{value}"'
        elif name.upper() != "/BASE":
            value = value.lower()
        options.append(name.lower() + colon + value)
    front = [o for o in options if o.startswith(("/nologo", "/base", "/subsystem"))]
    back = [o for o in options if o not in front]
    named = [o for o in back if o.startswith("/nodefaultlib")]
    out = ([f'/out:"{project.intermediate}/{project.output}"']
           if posixpath.splitext(project.output)[0].lower() != project.name.lower() else [])
    paths = [f'/libpath:"{windows(path, project.directory)}"' for path in project.libpaths]
    return " ".join([*project.libraries, *front, "/machine:I386", *named, *out, *paths,
                     *[o for o in back if o not in named]])


def project_text(project: Project) -> str:
    """The project's `.dsp`."""
    name = project.name
    cfg = f"{name} - {CONFIGURATION}"
    kind, code = TARGETS[project.kind]
    cpp = _cpp(project, project.base)
    lines = [
        f'# Microsoft Developer Studio Project File - Name="{name}" - Package Owner=<4>',
        "# Microsoft Developer Studio Generated Build File, Format Version 6.00",
        "# ** DO NOT EDIT **",
        "",
        *COMMENT,
        "",
        f"# TARGTYPE {kind} {code}",
        "",
        f"CFG={cfg}",
        "!MESSAGE This is not a valid makefile. To build this project using NMAKE,",
        "!MESSAGE use the Export Makefile command and run",
        "!MESSAGE ",
        f'!MESSAGE NMAKE /f "{name}.mak".',
        "!MESSAGE ",
        "!MESSAGE You can specify a configuration when running NMAKE",
        "!MESSAGE by defining the macro CFG on the command line. For example:",
        "!MESSAGE ",
        f'!MESSAGE NMAKE /f "{name}.mak" CFG="{cfg}"',
        "!MESSAGE ",
        "!MESSAGE Possible choices for configuration are:",
        "!MESSAGE ",
        f'!MESSAGE "{cfg}" (based on {kind})',
        "!MESSAGE ",
        "",
        "# Begin Project",
        "# PROP AllowPerConfigDependencies 0",
        '# PROP Scc_ProjName ""',
        '# PROP Scc_LocalPath ""',
        "CPP=cl.exe",
        "RSC=rc.exe",
    ]
    for base in ("BASE ", ""):
        lines += [f"# PROP {base}Use_MFC {project.mfc}",
                  f"# PROP {base}Use_Debug_Libraries 0",
                  f'# PROP {base}Output_Dir "{project.intermediate}"',
                  f'# PROP {base}Intermediate_Dir "{project.intermediate}"',
                  f'# PROP {base}Target_Dir ""']
    lines += [f"# ADD BASE CPP {cpp}", f"# ADD CPP {cpp}"]
    if project.kind == LIBRARY:
        output = ([f' /out:"{project.intermediate}\\{project.output}"']
                  if posixpath.splitext(project.output)[0].lower() != name.lower() else [""])
        lines += ["LIB32=link.exe -lib", "# ADD BASE LIB32 /nologo",
                  f"# ADD LIB32 /nologo{output[0]}"]
    else:
        link = _link(project)
        lines += ["LINK32=link.exe", f"# ADD BASE LINK32 {link}", f"# ADD LINK32 {link}"]
    lines += ["# Begin Target", "", f'# Name "{cfg}"', '# Begin Group "Source Files"', "",
              f'# PROP Default_Filter "{SOURCE_FILTER}"']
    files = [(unit.source, unit) for unit in project.units]
    if project.resource:
        files.append((project.resource, None))
    from homm3.projects.model import ide_key
    for source, unit in sorted(files, key=lambda item: ide_key(item[0])):
        lines += ["# Begin Source File", "",
                  f"SOURCE={_quoted(windows(source, project.directory))}"]
        if unit is not None:
            adds, subtracts = override(project.base, unit.flags)
            if adds:
                lines.append("# ADD CPP " + " ".join(spell(flag) for flag in ordered(adds)))
            if subtracts:
                lines.append("# SUBTRACT CPP " + " ".join(subtracts))
        lines.append("# End Source File")
    lines.append("# End Group")
    for archive in project.archives:
        lines += ["# Begin Source File", "",
                  f"SOURCE={_quoted(windows(archive, project.directory))}",
                  "# End Source File"]
    lines += ["# End Target", "# End Project"]
    return EOL.join(lines) + EOL


_RULE = "#" * 79


def workspace_text(workspace: Workspace) -> str:
    """The workspace's `.dsw`: each project and the projects it depends on."""
    lines = ["Microsoft Developer Studio Workspace File, Format Version 6.00",
             "# WARNING: DO NOT EDIT OR DELETE THIS WORKSPACE FILE!",
             *COMMENT, "", _RULE, ""]
    for project in workspace.projects:
        path = _quoted(windows(project.path, workspace.directory))
        lines += [f'Project: "{project.name}"={path} - Package Owner=<4>', "",
                  "Package=<5>", "{{{", "}}}", "", "Package=<4>", "{{{"]
        for dependency in project.dependencies:
            lines += ["    Begin Project Dependency",
                      f"    Project_Dep_Name {dependency}",
                      "    End Project Dependency"]
        lines += ["}}}", "", _RULE, ""]
    lines += ["Global:", "", "Package=<5>", "{{{", "}}}", "", "Package=<3>", "{{{", "}}}",
              "", _RULE, ""]
    return EOL.join(lines) + EOL


# --- reading -------------------------------------------------------------

@dataclass
class ReadFile:
    path: str                       # as the .dsp spells it
    adds: list[str] = field(default_factory=list)
    subtracts: list[str] = field(default_factory=list)


@dataclass
class ReadProject:
    name: str
    kind: str
    configuration: str
    properties: dict[str, str]
    cpp: list[str]                  # the project's compiler line, /I included
    link: list[str]                 # `# ADD LINK32` or `# ADD LIB32`
    files: list[ReadFile]           # in file order, which is the IDE's order

    @property
    def flags(self) -> list[str]:
        return [flag for flag in self.cpp if not flag.startswith("/I")]

    @property
    def includes(self) -> list[str]:
        return [flag[2:] for flag in self.cpp if flag.startswith("/I")]

    def sources(self) -> list[ReadFile]:
        """The files CL compiles."""
        return [f for f in self.files
                if ntpath.splitext(f.path)[1].lower() in (".c", ".cpp", ".cxx")]

    def named(self, extension: str) -> list[str]:
        return [f.path for f in self.files
                if ntpath.splitext(f.path)[1].lower() == extension]

    def compile_flags(self, file: ReadFile) -> list[str]:
        return apply(self.flags, file.adds, file.subtracts)

    @property
    def libraries(self) -> list[str]:
        return [token for token in self.link if not token.startswith("/")]

    def option(self, name: str) -> list[str]:
        """The values of the link options `/name:value`."""
        return [token.partition(":")[2] for token in self.link
                if token.lower().partition(":")[0] == name]

    @property
    def output(self) -> str:
        """The file the project builds: /out, else its own name."""
        named = self.option("/out")
        extension = ".lib" if self.kind == LIBRARY else ".exe"
        return ntpath.basename(named[0].replace("/", "\\")) if named else self.name + extension

    def link_options(self) -> set[str]:
        """The linker's options as LINK reads them (upper case), with what
        the file leaves to the IDE and to LINK: a release configuration is
        not linked incrementally and a program's default base is 0x400000.
        /out, /libpath and the IDE's /machine are not part of the set."""
        options = {token.upper() for token in self.link if token.startswith("/")
                   and token.lower().partition(":")[0] not in ("/out", "/libpath", "/machine")}
        if not any(option.startswith("/INCREMENTAL") for option in options):
            options.add("/INCREMENTAL:NO")
        if not any(option.startswith("/BASE") for option in options):
            options.add("/BASE:0X400000")
        return options


def _selected(lines: list[str], configuration: str) -> list[str]:
    """The lines that apply to `configuration`: `!IF "$(CFG)" == "name"`
    blocks of other configurations are dropped."""
    out, active = [], [True]
    for line in lines:
        match = re.match(r'!(IF|ELSEIF)\s+"\$\(CFG\)"\s*==\s*"([^"]*)"', line)
        if match:
            if match[1] == "IF":
                active.append(match[2] == configuration)
            else:
                active[-1] = match[2] == configuration
        elif line.startswith("!ENDIF"):
            active.pop()
        elif all(active):
            out.append(line)
    return out


def read_project(text: str, configuration: str | None = None) -> ReadProject:
    """Read a `.dsp`; `configuration` defaults to the file's CFG."""
    lines = text.replace("\r\n", "\n").split("\n")
    name = re.match(r'# Microsoft Developer Studio Project File - Name="([^"]*)"', lines[0])
    if not name or "Format Version 6.00" not in lines[1]:
        raise ValueError("not a Developer Studio 6 project file")
    target = next(line for line in lines if line.startswith("# TARGTYPE"))
    kind = next(key for key, (title, _code) in TARGETS.items() if title in target)
    default = next(line[4:] for line in lines if line.startswith("CFG="))
    configuration = configuration or default
    if f'# Name "{configuration}"' not in lines:
        raise ValueError(f"{name[1]}: no configuration {configuration!r}")
    project = ReadProject(name[1], kind, configuration, {}, [], [], [])
    current: ReadFile | None = None
    for line in _selected(lines, configuration):
        if line.startswith("SOURCE="):
            current = ReadFile(line[7:].strip('"'))
            project.files.append(current)
        elif line.startswith("# End Source File"):
            current = None
        elif line.startswith("# ADD CPP "):
            (current.adds if current else project.cpp).extend(tokens(line[10:]))
        elif line.startswith("# SUBTRACT CPP "):
            if current is None:
                raise ValueError(f"{name[1]}: project-level # SUBTRACT CPP is not read")
            current.subtracts.extend(tokens(line[15:]))
        elif line.startswith(("# ADD LINK32 ", "# ADD LIB32 ")):
            project.link.extend(tokens(line.split(" ", 3)[3]))
        elif line.startswith("# PROP ") and not line.startswith("# PROP BASE "):
            key, _, value = line[7:].partition(" ")
            project.properties[key] = value.strip('"')
    return project


def read_workspace(text: str) -> tuple[dict[str, str], dict[str, list[str]]]:
    """({project: .dsp path as spelled}, {project: [projects it depends on]})
    of a `.dsw`, in file order."""
    lines = text.replace("\r\n", "\n").split("\n")
    if "Workspace File, Format Version 6.00" not in lines[0]:
        raise ValueError("not a Developer Studio 6 workspace file")
    paths: dict[str, str] = {}
    depends: dict[str, list[str]] = {}
    current = None
    for line in lines:
        match = re.match(r'Project: "([^"]*)"="?([^"]*?)"? - Package Owner', line)
        if match:
            current = match[1]
            paths[current] = match[2]
            depends[current] = []
        elif line.strip().startswith("Project_Dep_Name ") and current:
            depends[current].append(line.strip()[len("Project_Dep_Name "):])
    return paths, depends
