"""homm3.projects.model - the three builds as Developer Studio projects.

Reads only what the build reads: each image's unit manifest through
homm3.build.configure.load_manifest (units, profiles, include directories),
its retail link line through homm3.build.link (libraries, flags, library
directories, merged archives, resource script) and config/project.toml (the
pinned executable's name and image base). The names a `.dsp` needs and the
build does not hold come from config/vc6-projects.toml.

One project per image, plus one static-library project per `library` key the
workspace can build. A library whose units name a non-default `compiler` in
any image is PREBUILT: Developer Studio compiles every project with the one
installed compiler, so Victor (Visual C++ 5) and zlib (the Visual C++ 6 RTM
C compiler inside a Service Pack 3 build) were archives the projects only
linked. They stay names on the link lines.

`workspace(standalone=True)` is the workspace of the clean tree
(homm3.clean), which has to build alone: nothing under `build/` exists
there, so the prebuilt archives become projects of their own (compiled by
the installed compiler, or by the archive's own compiler where a build can
select one), the toolchain overlays the build stages under `build/` are the
installed Visual C++ 6.0 SP3's own directories, and the inputs rebuilt from
the user's executables are where the clean tree's `tools/retail_inputs.py`
writes them: the files a resource script names relative to the script (the
game's icon beside it, the editors' icons, bitmaps and cursors in `res/`),
the vendor import libraries in RETAIL_INPUTS.
"""
from __future__ import annotations

import os
import posixpath
import tomllib
from collections import Counter
from contextlib import contextmanager
from dataclasses import dataclass, field
from pathlib import PurePosixPath

from homm3.core import images
from homm3.core.common import HOMM3_DIR as ROOT

CONVENTIONS = "config/vc6-projects.toml"
CONFIGURATION = "Win32 Release"
APPLICATION, LIBRARY = "application", "library"
#: Tree directory of the standalone (clean) tree's inputs rebuilt from the
#: user's own executables (tools/retail_inputs.py there): `imports/` holds
#: the vendor import libraries. The files a resource script names go beside
#: the script instead (pictures()).
RETAIL_INPUTS = "retail"


@contextmanager
def selected(image: str):
    """Select `image` for the build modules, which read $HOMM3_IMAGE."""
    before = os.environ.get(images.IMAGE_ENV)
    os.environ[images.IMAGE_ENV] = image
    try:
        yield
    finally:
        if before is None:
            del os.environ[images.IMAGE_ENV]
        else:
            os.environ[images.IMAGE_ENV] = before


@dataclass(frozen=True)
class Unit:
    name: str
    source: str                     # tree-relative
    flags: tuple[str, ...]          # the manifest profile's flags
    profile: str = field(default="", compare=False)     # the profile's name
    #: Tree directories this unit searches ahead of the project's: those of
    #: the headers retail kept beside its source (beside_includes). Only the
    #: standalone workspace has them; the matching build stages the headers.
    includes: tuple[str, ...] = ()


@dataclass
class Project:
    name: str
    kind: str                       # APPLICATION or LIBRARY
    images: tuple[str, ...]         # the images whose manifests hold its units
    directory: str                  # tree-relative directory of the .dsp
    units: list[Unit]               # in Developer Studio's order
    base: tuple[str, ...]           # the project-level compiler flags
    includes: list[str]             # tree-relative include directories
    output: str                     # file name of the program or archive
    intermediate: str = "Release"
    mfc: int = 0                    # Use_MFC: 5 is the static library
    libraries: list[str] = field(default_factory=list)   # named on the link line
    options: list[str] = field(default_factory=list)     # link options
    libpaths: list[str] = field(default_factory=list)    # tree-relative
    dependencies: list[str] = field(default_factory=list)  # project names
    resource: str | None = None     # tree-relative resource script
    archives: list[str] = field(default_factory=list)    # prebuilt .lib files of the project
    headers: list[str] = field(default_factory=list)     # tree-relative, "Header Files"
    pictures: list[str] = field(default_factory=list)    # tree-relative, "Resource Files"
    compiler: str | None = None     # a non-default compiler key its units name

    @property
    def path(self) -> str:
        return f"{self.directory}/{self.name}.dsp"


@dataclass
class Workspace:
    name: str
    directory: str
    projects: list[Project]         # in name order, as Developer Studio lists them

    @property
    def path(self) -> str:
        return f"{self.directory}/{self.name}.dsw"

    def project(self, name: str) -> Project:
        return next(p for p in self.projects if p.name == name)


def conventions() -> dict:
    with (ROOT / CONVENTIONS).open("rb") as stream:
        return tomllib.load(stream)


def ide_key(source: str) -> str:
    """Developer Studio's order of a project's files, which is its compile
    and link order: the file name, letter case ignored. Retail's object order
    shows the rule (creature_bank before creaturetype: `_` sorts ahead of
    letters; `Campaign Editor.cpp` ahead of `Campaign.cpp`: the extension
    takes part)."""
    return PurePosixPath(source).name.lower()


def _named_header(flags, kind: str) -> str | None:
    return next((flag[3:].strip('"') for flag in flags
                 if flag.startswith(kind) and len(flag) > 3), None)


def base_profile(profiles: dict[str, list[str]], units: list[dict]) -> str:
    """The profile written as the project's own settings; every other
    profile becomes per-file settings. An AppWizard project uses the
    precompiled header its StdAfx.cpp creates, so where a unit creates one
    (/Yc) the base is the profile that reads it (/Yu); otherwise the profile
    of the most units."""
    used = Counter(unit["flags"] for unit in units)
    created = next((header for unit in units
                    for header in [_named_header(profiles[unit["flags"]], "/Yc")]
                    if header), None)
    readers = [name for name in used
               if created and _named_header(profiles[name], "/Yu") == created]
    return max(readers or used, key=lambda name: used[name])


#: The extensions of AppWizard's "Header Files" filter.
HEADER_EXTENSIONS = (".h", ".hpp", ".hxx", ".hm", ".inl")


def _package(path: str) -> str | None:
    """`vendor/<package>` of a tree path below vendor/, else None."""
    parts = path.split("/")
    return "/".join(parts[:2]) if parts[0] == "vendor" and len(parts) > 2 else None


def reached(source: str, includes, ahead=(), beside=()) -> list[str]:
    """The headers unit `source` reaches (homm3.core.cc_wrap.scan_header_deps)
    when it searches the tree directories `ahead` before `includes`, with the
    tree headers `beside` standing beside the source, where the matching
    build stages them."""
    import tempfile
    from homm3.core.cc_wrap import scan_header_deps
    root = ROOT.resolve()
    roots = [root / path for path in (*ahead, *includes) if _in_tree(path)]
    with tempfile.TemporaryDirectory() as scratch:
        for header in beside:
            os.symlink(root / header, os.path.join(scratch, posixpath.basename(header)))
        return scan_header_deps(root / source, *([scratch] if beside else []), *roots)


def beside_includes(source: str, headers: list[str], includes: list[str]) -> tuple[str, ...]:
    """The directories that unit `source` searches ahead of the project's
    `includes` in the standalone tree for `headers`, the tree headers
    retail kept beside it (header-paths.tsv): a quoted include of such a
    name found it there first. Retail had one copy of the source in each
    project's directory, beside that project's header (each editor's
    Army.cpp beside its own RawStream.h); the tree shares one source and
    keeps the headers in include/<project>/. Empty where the unit reaches
    no header by those names; a directory that would also find another of
    the unit's headers first raises ValueError, since only the header
    itself stood beside the source."""
    if not headers:
        return ()
    directories = tuple(dict.fromkeys(posixpath.dirname(header) for header in headers))
    staged = reached(source, includes, beside=headers)
    if staged == reached(source, includes):
        return ()
    searched = reached(source, includes, ahead=directories)
    if staged != searched:
        extra = sorted(set(searched) - set(staged))
        raise ValueError(f"{source}: searching {', '.join(directories)} first also "
                         f"finds {', '.join(extra) or 'other headers'}, which retail "
                         "did not keep beside it")
    return directories


def headers(sources: list[str], includes: list[str],
            ahead: dict[str, tuple[str, ...]] | None = None) -> list[str]:
    """The tree's headers that `sources` (tree paths) include, directly or
    through another header: the header dependencies the build records for
    each compile (homm3.core.cc_wrap.scan_header_deps, whose depfiles make
    Ninja recompile), over the include directories in the tree, a source's
    own directories of `ahead` (Unit.includes) first. A
    directory under build/ (the MFC overlay, the toolchain) holds no header
    of the project, and no header name of the tree exists in one, so
    leaving it out resolves no include differently. A vendor SDK's or
    library's headers belong to the project that compiles its sources
    (the clean tree's Victor and zlib), not to the projects that use it.
    In Developer Studio's order, the full path breaking a tie."""
    from homm3.core.cc_wrap import scan_header_deps
    root = ROOT.resolve()
    roots = [root / path for path in includes if _in_tree(path)]
    owned = {_package(source) for source in sources} - {None}
    found, cache = set(), {}
    for source in sources:
        first = [root / path for path in (ahead or {}).get(source, ())]
        for path in scan_header_deps(root / source, *first, *roots, cache=cache):
            try:
                relative = PurePosixPath(path).relative_to(root.as_posix()).as_posix()
            except ValueError:
                continue                # outside the tree
            if (_in_tree(relative) and relative.lower().endswith(HEADER_EXTENSIONS)
                    and _package(relative) in owned | {None}):
                found.add(relative)
    return sorted(found, key=lambda path: (ide_key(path), path.lower()))


def pictures(script: str, standalone: bool = False) -> list[str]:
    """The files `script`'s ICON, CURSOR and BITMAP statements name, where
    the resource compiler finds them: relative to the script's folder (the
    game's `heroes3.ico` beside it, an editor's `res\\` files in the `res/`
    folder AppWizard gave an MFC project). The standalone tree lists them
    whether or not they are there yet, as a project lists the files a fresh
    checkout lacks until its tools/retail_inputs.py rebuilds them from the
    user's executables; our build rebuilds them in a temporary stage instead
    (homm3.build.resources), so here only a file the tree holds is listed.
    In Developer Studio's order."""
    from homm3.build.retail_inputs import named_files
    found = []
    for name in named_files((ROOT / script).read_text(encoding="latin-1")):
        name = name.replace("\\", "/")
        beside = posixpath.normpath(posixpath.join(posixpath.dirname(script), name))
        if standalone or (ROOT / beside).is_file():
            found.append(beside)
    return sorted(dict.fromkeys(found), key=lambda path: (ide_key(path), path.lower()))


def _directory(units: list[Unit]) -> str:
    """The directory holding most of the project's sources."""
    return Counter(str(PurePosixPath(unit.source).parent)
                   for unit in units).most_common(1)[0][0]


def _image(image: str) -> dict:
    """One image as the build reads it."""
    from homm3.build import configure, link, resources
    from homm3.core import retail_source
    from homm3.core.project import Project as Pins
    with selected(image):
        build, profiles, units = configure.load_manifest()
        line = link.retail_line(image)
        candidate = link.candidate(image)
    if line is None:
        raise ValueError(f"{image}: no retail link line (homm3.build.link.retail_line)")
    pin = Pins(ROOT).specification["inputs"][images.input_key(image)]
    presented = retail_source.presentations(ROOT, units, image)
    beside = {unit["unit"]: [header for _spelling, header in retail_source.headers_beside(
                  ROOT, presented[unit["unit"]].source, image)]
              for unit in units}
    return {"image": image, "build": build, "profiles": profiles, "units": units,
            "beside": beside,
            "line": line, "archives": str(PurePosixPath(candidate).parent),
            "script": resources.SCRIPTS[image] if line.resources else None,
            "output": PurePosixPath(pin["path"]).name,
            "base": hex(pin["image_base"]),
            "compiler": build.get("compiler", "msvc6.0")}


def prebuilt_libraries(read: list[dict]) -> set[str]:
    """The `library` keys that name a non-default compiler in any image."""
    return {unit["library"] for image in read for unit in image["units"]
            if unit.get("library")
            and unit.get("compiler", image["compiler"]) != image["compiler"]}


def _units(image: dict, library: str | None, includes: list[str] | None = None
           ) -> list[Unit]:
    """The image's units of `library` (None: the program's own). With the
    standalone workspace's `includes`, each unit carries the directories of
    the headers retail kept beside it."""
    chosen = [Unit(unit["unit"], unit["source"], tuple(image["profiles"][unit["flags"]]),
                   unit["flags"],
                   beside_includes(unit["source"], image["beside"][unit["unit"]], includes)
                   if includes is not None else ())
              for unit in image["units"] if unit.get("library") == library]
    for index, unit in enumerate(chosen):
        # Developer Studio names an object after its source's title and
        # keeps every object of a project in one directory.
        twin = next((other for other in chosen[:index]
                     if PurePosixPath(other.source).stem.lower()
                     == PurePosixPath(unit.source).stem.lower()), None)
        if twin:
            raise ValueError(f"{image['image']}: {twin.source} and {unit.source} "
                             "would compile to one object in a project")
    return sorted(chosen, key=lambda unit: ide_key(unit.source))


def _standalone_library(names: dict, library: str) -> dict:
    """The [standalone.library] entry of a prebuilt archive: its project's
    name and tree directory in the standalone workspace."""
    entry = names.get("standalone", {}).get("library", {}).get(library)
    if not isinstance(entry, dict) or not {"name", "directory"} <= set(entry):
        raise ValueError(f"{CONVENTIONS} [standalone.library] names no project "
                         f"(name, directory) for the prebuilt archive {library}")
    return entry


def _in_tree(path: str) -> bool:
    """Whether a tree path exists in the standalone tree: the build's own
    output and staged toolchain overlays under build/ do not."""
    return not (path == "build" or path.startswith("build/"))


def workspace(standalone: bool = False) -> Workspace:
    """The workspace the build files describe; `standalone` for the clean
    tree (module docstring). Raises ValueError where they describe
    something a Developer Studio workspace cannot hold."""
    from homm3.build import link
    names = conventions()
    read = [_image(image) for image in images.images(ROOT)]
    prebuilt = prebuilt_libraries(read)
    projects: list[Project] = []

    def includes(image: dict) -> list[str]:
        found = list(image["build"].get("includes", ["include"]))
        return [path for path in found if _in_tree(path)] if standalone else found

    def project_of(library: str) -> str:
        """The name of the project that builds the archive `library`."""
        if library in prebuilt:
            return _standalone_library(names, library)["name"]
        return names["library"][library]

    # Archives the workspace builds: one project, the same in every image.
    # The standalone workspace builds the prebuilt archives too.
    built: dict[str, Project] = {}
    for image in read:
        for library in dict.fromkeys(unit.get("library") for unit in image["units"]):
            if library is None or (library in prebuilt and not standalone):
                continue
            chosen = [unit for unit in image["units"] if unit.get("library") == library]
            units = _units(image, library, includes(image) if standalone else None)
            profile = base_profile(image["profiles"], chosen)
            merged = image["line"].merges.get(f"{library}.lib", [])
            compilers = {unit["compiler"] for unit in chosen
                         if unit.get("compiler", image["compiler"]) != image["compiler"]}
            if library in prebuilt:
                entry = _standalone_library(names, library)
                name, directory = entry["name"], entry["directory"]
            else:
                if library not in names.get("library", {}):
                    raise ValueError(f"{CONVENTIONS} [library] names no project for "
                                     f"the archive {library}")
                name, directory = names["library"][library], _directory(units)
            foreign = [other for other in merged
                       if PurePosixPath(other).stem not in prebuilt]
            if foreign:
                raise ValueError(f"{image['image']}: {library}.lib merges "
                                 f"{', '.join(foreign)}, which is no prebuilt archive")
            project = Project(
                name=name, kind=LIBRARY, images=(image["image"],),
                directory=directory, units=units,
                base=tuple(image["profiles"][profile]),
                includes=includes(image),
                output=f"{library}.lib",
                archives=([] if standalone else
                          [f"{image['archives']}/{other}" for other in merged]),
                dependencies=([project_of(PurePosixPath(other).stem) for other in merged]
                              if standalone else []),
                compiler=next(iter(compilers)) if len(compilers) == 1 else None,
                headers=headers([unit.source for unit in units], includes(image),
                                {unit.source: unit.includes for unit in units}))
            if len(compilers) > 1:
                raise ValueError(f"{image['image']}: the archive {library} names the "
                                 f"compilers {', '.join(sorted(compilers))}")
            if library not in built:
                built[library] = project
                projects.append(project)
                continue
            first = built[library]
            same = (first.units, first.base, first.includes,
                    [PurePosixPath(a).name for a in first.archives], first.dependencies)
            if same != (project.units, project.base, project.includes,
                        [] if standalone else merged, project.dependencies):
                raise ValueError(f"the archive {library} differs between "
                                 f"{first.images[0]} and {image['image']}: one "
                                 "project cannot build both")
            if first.compiler and project.compiler and first.compiler != project.compiler:
                raise ValueError(f"the archive {library} names the compiler "
                                 f"{first.compiler} in {first.images[0]} and "
                                 f"{project.compiler} in {image['image']}")
            first.compiler = first.compiler or project.compiler
            first.images += (image["image"],)

    for image in read:
        key = image["image"]
        if key not in names.get("project", {}):
            raise ValueError(f"{CONVENTIONS} [project] names no project for {key}")
        line = image["line"]
        units = _units(image, None, includes(image) if standalone else None)
        profile = base_profile(image["profiles"], [
            unit for unit in image["units"] if not unit.get("library")])
        # A project the image depends on puts its archive behind the
        # libraries named in the project's own settings.
        depends = [name for name in line.libraries
                   if PurePosixPath(name).stem in built]
        explicit = [name for name in line.libraries if name not in depends]
        if line.libraries != explicit + depends:
            raise ValueError(f"{key}: the link line names {', '.join(depends)} ahead "
                             "of a library of the project's settings; Developer "
                             "Studio links a dependency's archive last")
        linked = {PurePosixPath(name).stem for name in line.libraries} | {
            PurePosixPath(name).stem for more in line.merges.values() for name in more}
        unlinked = sorted({unit["library"] for unit in image["units"]
                           if unit.get("library")} - linked)
        if unlinked:
            raise ValueError(f"{key}: no link line library holds {', '.join(unlinked)}")
        libpaths = []
        if standalone:
            if line.vendor:
                libpaths.append(f"{RETAIL_INPUTS}/imports")
            libpaths += [path for path in line.libpaths if _in_tree(path)]
        else:
            if any(PurePosixPath(name).stem in prebuilt for name in explicit):
                libpaths.append(image["archives"])
            if line.vendor:
                libpaths.append(f"{image['archives']}/{link.VENDOR_IMPORTS}")
            libpaths += list(line.libpaths)
        projects.append(Project(
            name=names["project"][key], kind=APPLICATION, images=(key,),
            directory=_directory(units), units=units,
            base=tuple(image["profiles"][profile]),
            includes=includes(image),
            output=image["output"],
            mfc=5 if any(name.lower() == "nafxcw.lib" for name in line.libraries) else 0,
            libraries=explicit,
            options=link.link_options(image["base"]) + list(line.flags),
            libpaths=libpaths,
            dependencies=[built[PurePosixPath(name).stem].name for name in depends],
            resource=image["script"],
            headers=headers([unit.source for unit in units]
                            + ([image["script"]] if image["script"] else []),
                            includes(image), {unit.source: unit.includes for unit in units}),
            pictures=(pictures(image["script"], standalone) if image["script"] else [])))

    # Projects that share a directory keep their objects apart, under the
    # name Developer Studio gives a further configuration's directory.
    shared = Counter(project.directory for project in projects)
    for project in projects:
        if shared[project.directory] > 1:
            project.intermediate = (f"{project.name}___{CONFIGURATION}").replace(" ", "_")
    projects.sort(key=lambda project: project.name.lower())
    # The workspace sits above the projects of its own sources. The
    # standalone tree's Victor and zlib projects lie beside their sources
    # under vendor/ and do not move it.
    beside_sources = {entry["directory"] for entry
                      in names.get("standalone", {}).get("library", {}).values()}
    return Workspace(names["workspace"],
                     os.path.commonpath([project.directory for project in projects
                                         if project.directory not in beside_sources]),
                     projects)
