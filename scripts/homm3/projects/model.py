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
"""
from __future__ import annotations

import os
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


def _directory(units: list[Unit]) -> str:
    """The directory holding most of the project's sources."""
    return Counter(str(PurePosixPath(unit.source).parent)
                   for unit in units).most_common(1)[0][0]


def _image(image: str) -> dict:
    """One image as the build reads it."""
    from homm3.build import configure, link, resources
    from homm3.core.project import Project as Pins
    with selected(image):
        build, profiles, units = configure.load_manifest()
        line = link.retail_line(image)
        candidate = link.candidate(image)
    if line is None:
        raise ValueError(f"{image}: no retail link line (homm3.build.link.retail_line)")
    pin = Pins(ROOT).specification["inputs"][images.input_key(image)]
    return {"image": image, "build": build, "profiles": profiles, "units": units,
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


def _units(image: dict, library: str | None) -> list[Unit]:
    chosen = [Unit(unit["unit"], unit["source"], tuple(image["profiles"][unit["flags"]]))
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


def workspace() -> Workspace:
    """The workspace the build files describe. Raises ValueError where they
    describe something a Developer Studio workspace cannot hold."""
    from homm3.build import link
    names = conventions()
    read = [_image(image) for image in images.images(ROOT)]
    prebuilt = prebuilt_libraries(read)
    projects: list[Project] = []

    # Archives the workspace builds: one project, the same in every image.
    built: dict[str, Project] = {}
    for image in read:
        for library in dict.fromkeys(unit.get("library") for unit in image["units"]):
            if library is None or library in prebuilt:
                continue
            if library not in names.get("library", {}):
                raise ValueError(f"{CONVENTIONS} [library] names no project for "
                                 f"the archive {library}")
            units = _units(image, library)
            profile = base_profile(image["profiles"], [
                unit for unit in image["units"] if unit.get("library") == library])
            merged = image["line"].merges.get(f"{library}.lib", [])
            foreign = [name for name in merged
                       if PurePosixPath(name).stem not in prebuilt]
            if foreign:
                raise ValueError(f"{image['image']}: {library}.lib merges "
                                 f"{', '.join(foreign)}, which is no prebuilt archive")
            project = Project(
                name=names["library"][library], kind=LIBRARY, images=(image["image"],),
                directory=_directory(units), units=units,
                base=tuple(image["profiles"][profile]),
                includes=list(image["build"].get("includes", ["include"])),
                output=f"{library}.lib",
                archives=[f"{image['archives']}/{name}" for name in merged])
            if library not in built:
                built[library] = project
                projects.append(project)
                continue
            first = built[library]
            same = (first.units, first.base, first.includes,
                    [PurePosixPath(a).name for a in first.archives])
            if same != (project.units, project.base, project.includes, merged):
                raise ValueError(f"the archive {library} differs between "
                                 f"{first.images[0]} and {image['image']}: one "
                                 "project cannot build both")
            first.images += (image["image"],)

    for image in read:
        key = image["image"]
        if key not in names.get("project", {}):
            raise ValueError(f"{CONVENTIONS} [project] names no project for {key}")
        line = image["line"]
        units = _units(image, None)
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
        if any(PurePosixPath(name).stem in prebuilt for name in explicit):
            libpaths.append(image["archives"])
        if line.vendor:
            libpaths.append(f"{image['archives']}/{link.VENDOR_IMPORTS}")
        projects.append(Project(
            name=names["project"][key], kind=APPLICATION, images=(key,),
            directory=_directory(units), units=units,
            base=tuple(image["profiles"][profile]),
            includes=list(image["build"].get("includes", ["include"])),
            output=image["output"],
            mfc=5 if any(name.lower() == "nafxcw.lib" for name in line.libraries) else 0,
            libraries=explicit,
            options=link.link_options(image["base"]) + list(line.flags),
            libpaths=libpaths + list(line.libpaths),
            dependencies=[built[PurePosixPath(name).stem].name for name in depends],
            resource=image["script"]))

    # Projects that share a directory keep their objects apart, under the
    # name Developer Studio gives a further configuration's directory.
    shared = Counter(project.directory for project in projects)
    for project in projects:
        if shared[project.directory] > 1:
            project.intermediate = (f"{project.name}___{CONFIGURATION}").replace(" ", "_")
    projects.sort(key=lambda project: project.name.lower())
    return Workspace(names["workspace"],
                     os.path.commonpath([project.directory for project in projects]),
                     projects)
