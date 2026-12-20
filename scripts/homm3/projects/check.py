"""homm3.projects.check - the project files against the configured build.

Three comparisons, none of which trusts the generator's model:

- `stale`: the committed files are what `homm3 projects write` writes now.
- `evaluate`: every `.dsp` is read back (homm3.projects.dsp.read_project) and
  each unit's compiler line - the project's `# ADD CPP` with the file's own
  `# ADD CPP` / `# SUBTRACT CPP` - is compared with the `cl` edge
  homm3.build.configure writes for that unit; the include directories with
  the manifest's; each link line (the project's libraries, its dependencies'
  archives behind them, options, library directories, resource script,
  objects, merged archives) with homm3.build.link's retail line.
- `object_order`: Developer Studio links a project's objects in the order of
  their file names. Retail's object order (homm3.build.link_order, which
  needs the image's compiled objects) is that order over the ORIGINAL names,
  so a unit that leaves its retail slot when the tree's names are sorted has
  a file name that is not the original's; the list constrains each such name
  to sort between its retail neighbours.
"""
from __future__ import annotations

import bisect
import ntpath
import posixpath
import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path, PurePosixPath

from homm3.core import images
from homm3.core.common import HOMM3_DIR as ROOT
from homm3.projects import dsp, model



def _project_files(root: Path, pattern: str) -> list[Path]:
    """The tree's files of `pattern` that belong to its projects: under
    src/, and under vendor/ for the projects beside their sources."""
    return sorted(path for top in ("src", "vendor")
                  for path in (root / top).rglob(pattern))

def generated() -> dict[str, str]:
    """{tree path: text} of the workspace and every project."""
    workspace = model.workspace()
    files = {project.path: dsp.project_text(project) for project in workspace.projects}
    files[workspace.path] = dsp.workspace_text(workspace)
    return files


def written(root: Path = ROOT) -> list[str]:
    """Tree paths of the generated project files on disk, by their marker."""
    found = []
    for pattern in ("*.dsp", "*.dsw"):
        for path in _project_files(root, pattern):
            if dsp.MARKER.encode() in path.read_bytes():
                found.append(path.relative_to(root).as_posix())
    return found


def stale(root: Path = ROOT) -> list[str]:
    """What separates the files on disk from the generator's output."""
    files = generated()
    problems = []
    for path, text in files.items():
        target = root / path
        if not target.is_file():
            problems.append(f"{path}: missing")
        elif target.read_bytes() != text.encode("ascii"):
            problems.append(f"{path}: differs from the generator's output")
    problems += [f"{path}: generated earlier, no longer part of the workspace"
                 for path in written(root) if path not in files]
    return problems


def ninja_compiles(graph: str) -> dict[str, tuple[str, list[str]]]:
    """{unit: (source, flags)} of the `cl` edges of a build.ninja."""
    lines = graph.replace("$\n", "").split("\n")
    edges = {}
    for index, line in enumerate(lines):
        match = re.match(r"build \S+(?: +\| +\S+)?: cl +((?:\$.|[^ $|])+)", line)
        if not match:
            continue
        variables = {}
        for more in lines[index + 1:]:
            if not more.startswith("  "):
                break
            key, _, value = more.strip().partition(" = ")
            variables[key] = value
        source = re.sub(r"\$(.)", r"\1", match[1])
        edges[variables["unit"]] = (source, variables["flags"].split())
    return edges


def configured(image: str) -> dict[str, tuple[str, list[str]]]:
    """The compiles of the image's configured build: its manifest through
    configure's gates, then the graph configure.write_ninja writes for it
    (into a scratch root, so the checkout's build.ninja is not touched)."""
    from unittest.mock import patch
    from homm3.build import configure
    with model.selected(image), tempfile.TemporaryDirectory() as scratch:
        _build, profiles, units = configure.load_manifest()
        with patch.object(configure, "ROOT", Path(scratch)):
            configure.write_ninja(profiles, units)
            graph = configure.ninja_file().read_text()
    return ninja_compiles(graph)


def staged(image: str) -> dict[str, list[str]]:
    """{unit: [tree header]} of the headers the matching build stages beside
    each unit's presented source for its compile, as homm3.build.configure
    passes them to cc_wrap (`--beside`, header-paths.tsv)."""
    from homm3.build import configure
    from homm3.core import retail_source
    with model.selected(image):
        _build, _profiles, units = configure.load_manifest()
    presented = retail_source.presentations(ROOT, units, image)
    return {unit["unit"]: [header for _name, header in retail_source.headers_beside(
                ROOT, presented[unit["unit"]].source, image)]
            for unit in units}


def read(root: Path = ROOT) -> tuple[str, dict[str, tuple[str, dsp.ReadProject]],
                                      dict[str, list[str]]]:
    """(workspace path, {project: (its tree directory, the project as read)},
    {project: [dependencies]}) from the files on disk."""
    workspace = model.workspace().path
    paths, depends = dsp.read_workspace((root / workspace).read_bytes().decode("ascii"))
    projects = {}
    for name, spelled in paths.items():
        path = dsp.tree(spelled, str(PurePosixPath(workspace).parent))
        project = dsp.read_project((root / path).read_bytes().decode("ascii"))
        if project.name != name:
            raise ValueError(f"{workspace}: {path} is the project {project.name}, not {name}")
        projects[name] = (str(PurePosixPath(path).parent), project)
    return workspace, projects, depends


def _compiles(label, directory, project, units, edges, includes) -> list[str]:
    """A project's compiles against the build's `units` (their names)."""
    problems = []
    by_source = {dsp.tree(file.path, directory): file for file in project.sources()}
    expected = {edges[unit][0]: unit for unit in units}
    for source in sorted(set(by_source) ^ set(expected)):
        problems.append(f"{label}: {source} is " + (
            "not a source of the project" if source in expected
            else "no unit of the configured build"))
    for source, file in by_source.items():
        if source not in expected:
            continue
        ours, theirs = project.compile_flags(file), edges[expected[source]][1]
        if not dsp.same_flags(ours, theirs):
            problems.append(f"{label}: {expected[source]} compiles with "
                            f"{' '.join(ours)}; the build runs {' '.join(theirs)}")
    ours = [dsp.tree(path, directory) for path in project.includes]
    if ours != includes:
        problems.append(f"{label}: include directories {ours}; the build's are {includes}")
    for group in dict.fromkeys(file.group for file in project.files):
        order = [file.path for file in project.files if file.group == group
                 and ntpath.splitext(file.path)[1].lower() != ".lib"]
        if order != sorted(order, key=lambda path: ntpath.basename(path).lower()):
            problems.append(f"{label}: files are not in Developer Studio's order"
                            + (f" in {group}" if group else ""))
    return problems


def evaluate(root: Path = ROOT) -> tuple[list[str], list[str]]:
    """(problems, summary lines) of the files on disk against the build."""
    from homm3.build import link, resources
    from homm3.core.project import Project as Pins
    _workspace, projects, depends = read(root)
    names = model.conventions()
    outputs = {project.output.lower(): name for name, (_d, project) in projects.items()}
    problems, summary = [], []
    for image in images.images(ROOT):
        name = names["project"][image]
        if name not in projects:
            problems.append(f"{image}: the workspace has no project {name}")
            continue
        directory, project = projects[name]
        edges = configured(image)
        with model.selected(image):
            objects, libraries = link.game_objects()
            line = link.retail_line(image)
            includes = [path.relative_to(ROOT).as_posix() for path in Pins(ROOT).includes]
            archives = str(PurePosixPath(link.candidate(image)).parent)
        pin = Pins(ROOT).specification["inputs"][images.input_key(image)]
        problems += _compiles(f"{image} {name}", directory, project, list(objects),
                              edges, includes)
        prebuilt, archived = [], 0
        for library, units in libraries.items():
            archive = f"{library}.lib"
            held = [archive in more for more in line.merges.values()]
            if archive not in line.libraries and not any(held):
                problems.append(f"{image}: no link line library holds {archive}")
            if archive.lower() not in outputs:
                prebuilt.append(f"{archive} ({len(units)} units)")
                continue
            folder, built = projects[outputs[archive.lower()]]
            archived += len(units)
            problems += _compiles(f"{image} {built.name}", folder, built, units,
                                  edges, includes)
            merged = [ntpath.basename(path) for path in built.named(".lib")]
            if merged != line.merges.get(archive, []):
                problems.append(f"{image} {built.name}: archives {merged} besides its "
                                f"objects; the build merges {line.merges.get(archive, [])}")
        # the link line: the project's libraries, then its dependencies' archives
        ours = project.libraries + [projects[other][1].output for other in depends[name]]
        if ours != line.libraries:
            problems.append(f"{image} {name}: links {ours}; retail's line is {line.libraries}")
        options = {option.upper() for option in
                   link.link_options(hex(pin["image_base"])) + line.flags}
        if project.link_options() != options:
            problems.append(f"{image} {name}: link options {sorted(project.link_options())}; "
                            f"the build's are {sorted(options)}")
        searched = [dsp.tree(path, directory) for path in project.option("/libpath")]
        own = [archives] + ([f"{archives}/{link.VENDOR_IMPORTS}"] if line.vendor else [])
        if searched != own + line.libpaths:
            problems.append(f"{image} {name}: library directories {searched}; the build "
                            f"searches {own + line.libpaths}")
        scripts = [dsp.tree(path, directory) for path in project.named(".rc")]
        if scripts != ([resources.SCRIPTS[image]] if line.resources else []):
            problems.append(f"{image} {name}: resource scripts {scripts}")
        if project.output.lower() != PurePosixPath(pin["path"]).name.lower():
            problems.append(f"{image} {name}: builds {project.output}, not "
                            f"{PurePosixPath(pin['path']).name}")
        if project.configuration != f"{name} - {model.CONFIGURATION}":
            problems.append(f"{image} {name}: configuration {project.configuration}")
        summary.append(
            f"{image}: {len(objects)} units of {name} and {archived} of its "
            f"archive projects compile as configured; link line "
            f"{' '.join(line.libraries)}; prebuilt {', '.join(prebuilt) or 'none'}")
    return problems, summary


def exported(root: Path = ROOT) -> list[tuple[str, str, list[str], list[str]]]:
    """[(project, tree source, compiler flags, include directories)] for
    every source of every project on disk: the command lines the files hold."""
    _workspace, projects, _depends = read(root)
    return [(name, dsp.tree(file.path, directory), project.compile_flags(file),
             [dsp.tree(path, directory) for path in project.includes])
            for name, (directory, project) in projects.items()
            for file in project.sources()]


def _increasing(values: list[int]) -> set[int]:
    """Indices of one longest increasing subsequence of `values`."""
    tails, links, at = [], [None] * len(values), []
    for index, value in enumerate(values):
        slot = bisect.bisect_left(tails, value)
        if slot == len(tails):
            tails.append(value)
            at.append(index)
        else:
            tails[slot] = value
            at[slot] = index
        links[index] = at[slot - 1] if slot else None
    kept, index = set(), at[-1] if at else None
    while index is not None:
        kept.add(index)
        index = links[index]
    return kept


def displaced(retail: list[str], key) -> list[tuple[str, str | None, str | None]]:
    """[(unit, retail predecessor, retail successor)] for the fewest units
    that leave retail's order when `retail` is sorted by `key`."""
    place = {unit: index for index, unit in enumerate(sorted(retail, key=key))}
    kept = _increasing([place[unit] for unit in retail])
    return [(unit, retail[index - 1] if index else None,
             retail[index + 1] if index + 1 < len(retail) else None)
            for index, unit in enumerate(retail) if index not in kept]


def object_order(image: str) -> tuple[list[dict] | None, str]:
    """(rows, note). A row is a unit whose tree file name does not sort into
    its retail slot: unit, file, proven (the original name where retail's
    image holds it), before/after (its retail neighbours' file names) and
    explained (the proven name sorts into the slot). None with the reason
    when retail's order cannot be derived (objects not compiled)."""
    from homm3 import manifest
    from homm3.core import retail_source
    environment = {**os.environ, images.IMAGE_ENV: image,
                   "PYTHONPATH": str(ROOT / "scripts")}
    run = subprocess.run(
        [sys.executable, "-c", "from homm3.build.link_order import main; raise SystemExit(main([]))"],
        cwd=ROOT, env=environment, capture_output=True, text=True)
    if run.returncode:
        reason = (run.stderr.strip().splitlines() or ["no output"])[-1]
        return None, f"retail's object order is not available ({reason})"
    retail = [line for line in run.stdout.splitlines() if line and not line.startswith("#")]
    units = manifest.by_unit(ROOT / images.path("config/units.toml", image))
    proven = retail_source.load(ROOT, image)

    def file(unit):
        return PurePosixPath(units[unit]["source"]).name

    def original(unit):
        return ntpath.basename(proven[unit].path) if unit in proven else file(unit)

    still = {unit for unit, _b, _a in displaced(retail, lambda u: original(u).lower())}
    rows = [{"unit": unit, "file": file(unit),
             "proven": original(unit) if unit in proven else None,
             "before": file(before) if before else None,
             "after": file(after) if after else None,
             "explained": unit in proven and unit not in still}
            for unit, before, after in displaced(retail, lambda u: file(u).lower())]
    return rows, f"{len(retail)} objects in retail's order, {len(rows)} out of their slot"


# --- the clean tree's files (homm3.clean.build_files) ------------------------

def _read_tree(root: Path) -> tuple[dict[str, tuple[str, dsp.ReadProject]], dict[str, list[str]]]:
    """({project: (tree directory, project as read)}, {project: [dependencies]})
    of the standalone workspace's files under `root`."""
    workspace = model.workspace(standalone=True).path
    paths, depends = dsp.read_workspace((root / workspace).read_bytes().decode("ascii"))
    projects = {}
    for name, spelled in paths.items():
        path = dsp.tree(spelled, str(PurePosixPath(workspace).parent))
        projects[name] = (str(PurePosixPath(path).parent),
                          dsp.read_project((root / path).read_bytes().decode("ascii")))
    return projects, depends


def cmake_compiles(root: Path) -> dict[str, dict[str, list[str]]]:
    """{target: {tree source: flags}} of the CMakeLists.txt files under
    `root/src`, read back without the generator: each `homm3_profile` by
    name, each `homm3_units` pair."""
    found: dict[str, dict[str, list[str]]] = {}
    for path in _project_files(root, "CMakeLists.txt"):
        directory = path.parent.relative_to(root).as_posix()
        text = re.sub(r"#[^\n]*", "", path.read_text())
        profiles: dict[tuple[str, str], list[str]] = {}
        for call, body in re.findall(r"(homm3_profile|homm3_units)\(([^)]*)\)", text):
            words = body.split()
            if call == "homm3_profile":
                profiles[(words[0], words[1])] = words[2:]
                continue
            units = found.setdefault(words[0], {})
            for source, profile in zip(words[1::2], words[2::2]):
                units[posixpath.normpath(posixpath.join(directory, source))] = \
                    profiles[(words[0], profile)]
    return found


def cmake_source_includes(root: Path) -> dict[str, dict[str, list[str]]]:
    """{target: {tree source: [tree directory]}} of the `homm3_source_includes`
    calls of the CMakeLists.txt files under `root/src`: the directories a
    unit searches ahead of its project's."""
    found: dict[str, dict[str, list[str]]] = {}
    for path in _project_files(root, "CMakeLists.txt"):
        directory = path.parent.relative_to(root).as_posix()
        text = re.sub(r"#[^\n]*", "", path.read_text())
        for body in re.findall(r"homm3_source_includes\(([^)]*)\)", text):
            target, source, *directories = body.split()
            found.setdefault(target, {})[posixpath.normpath(posixpath.join(directory, source))] = \
                [posixpath.normpath(posixpath.join(directory, d)) for d in directories]
    return found


def vcxproj_sources(root: Path) -> dict[str, set[str]]:
    """{CMake target: tree paths of its ClCompile items} of the converted
    Visual Studio projects under `root/src`, read back from the XML."""
    import xml.etree.ElementTree as ElementTree
    found: dict[str, set[str]] = {}
    for path in _project_files(root, "*.vcxproj"):
        directory = path.parent.relative_to(root).as_posix()
        items = ElementTree.parse(path).getroot().iter(
            "{http://schemas.microsoft.com/developer/msbuild/2003}ClCompile")
        found[cmake_target(path.stem)] = {
            posixpath.normpath(posixpath.join(directory, item.get("Include").replace("\\", "/")))
            for item in items if item.get("Include")}
    return found


def cmake_target(name: str) -> str:
    from homm3.projects import cmake
    return cmake.target(name)


def evaluate_tree(root: Path) -> tuple[list[str], list[str]]:
    """(problems, summary) of the clean tree's .dsp, .dsw and CMakeLists.txt
    files under `root` against the configured build: every unit's compiler
    line in both, the include directories (less the build's staged
    overlays), each program's link line (its libraries, then the archives of
    the projects it depends on, against retail's line), options and resource
    script; the headers a CMake unit reaches with the directories it
    searches first against those the matching compile reaches with the
    headers retail kept beside its source (model.reached, over the
    checkout's sources and headers); and each converted Visual Studio
    project's sources against the CMake target's."""
    from homm3.build import link
    from homm3.core.project import Project as Pins
    from homm3.projects import cmake
    projects, depends = _read_tree(root)
    built = cmake_compiles(root)
    ahead = cmake_source_includes(root)
    converted = vcxproj_sources(root)
    names = model.conventions()
    outputs = {project.output.lower(): name for name, (_d, project) in projects.items()}
    problems, summary = [], []
    for image in images.images(ROOT):
        name = names["project"][image]
        if name not in projects:
            problems.append(f"{image}: the clean workspace has no project {name}")
            continue
        directory, project = projects[name]
        edges, beside = configured(image), staged(image)
        with model.selected(image):
            objects, libraries = link.game_objects()
            line = link.retail_line(image)
            includes = [path.relative_to(ROOT).as_posix() for path in Pins(ROOT).includes]
        includes = [path for path in includes if model._in_tree(path)]
        pin = Pins(ROOT).specification["inputs"][images.input_key(image)]
        checked = {name: list(objects)}
        problems += _compiles(f"{image} {name}", directory, project, list(objects),
                              edges, includes)
        for library, units in libraries.items():
            archive = f"{library}.lib"
            if archive.lower() not in outputs:
                problems.append(f"{image}: no project of the clean workspace builds {archive}")
                continue
            folder, archived = projects[outputs[archive.lower()]]
            checked[archived.name] = units
            problems += _compiles(f"{image} {archived.name}", folder, archived, units,
                                  edges, includes)
        for project_name, units in checked.items():
            ours = built.get(cmake.target(project_name), {})
            studio = converted.get(cmake.target(project_name))
            if studio is None:
                problems.append(f"{image} {project_name}: no converted .vcxproj")
            elif studio != set(ours):
                problems.append(f"{image} {project_name}: the .vcxproj compiles "
                                f"{sorted(studio - set(ours))[:3]} and not "
                                f"{sorted(set(ours) - studio)[:3]}, unlike CMake")
            for unit in units:
                source, flags = edges[unit]
                if source not in ours:
                    problems.append(f"{image} {project_name}: CMake compiles no {source}")
                elif ours[source] != flags:
                    problems.append(f"{image} {project_name}: CMake compiles {unit} with "
                                    f"{' '.join(ours[source])}; the build runs {' '.join(flags)}")
                first = ahead.get(cmake.target(project_name), {}).get(source, [])
                kept = beside.get(unit, [])
                if (first or kept) and (
                        model.reached(source, includes, ahead=first)
                        != model.reached(source, includes, beside=kept)):
                    problems.append(f"{image} {project_name}: CMake's {unit} searches "
                                    f"{first or 'no directory'} first and reaches other "
                                    f"headers than the build, which stages "
                                    f"{kept or 'none'} beside it")
        # Windows file names: a project `Victor` builds `victor.lib`.
        ours = project.libraries + [projects[other][1].output for other in depends[name]]
        if [n.lower() for n in ours] != [n.lower() for n in line.libraries]:
            problems.append(f"{image} {name}: links {ours}; retail's line is {line.libraries}")
        options = {option.upper() for option in
                   link.link_options(hex(pin["image_base"])) + line.flags}
        if project.link_options() != options:
            problems.append(f"{image} {name}: link options {sorted(project.link_options())}; "
                            f"the build's are {sorted(options)}")
        scripts = [dsp.tree(path, directory) for path in project.named(".rc")]
        if line.resources and scripts != [resources_script(image)]:
            problems.append(f"{image} {name}: resource scripts {scripts}")
        if project.rc_includes:
            problems.append(f"{image} {name}: resource include directories "
                            f"{project.rc_includes}; the files the script names "
                            "belong beside it")
        if line.resources and scripts == [resources_script(image)]:
            listed = [dsp.tree(f.path, directory) for f in project.files
                      if f.group == "Resource Files"]
            named = sorted(resource_files(root, scripts[0]),
                           key=lambda path: (model.ide_key(path), path.lower()))
            if listed != named:
                problems.append(f"{image} {name}: Resource Files {listed}; the script "
                                f"names {named}")
        summary.append(f"{image}: {sum(len(u) for u in checked.values())} units of "
                       f"{', '.join(checked)} compile as configured in the .dsp files and "
                       f"CMake, the .vcxproj files list the same sources; "
                       f"link line {' '.join(ours)}")
    return problems, summary


def resource_files(root: Path, script: str) -> list[str]:
    """The tree paths of the files `script` (in the tree at `root`) names,
    relative to the script's folder, where its tools/retail_inputs.py
    writes them."""
    from homm3.build.retail_inputs import named_files
    return list(dict.fromkeys(
        posixpath.normpath(posixpath.join(posixpath.dirname(script), name.replace("\\", "/")))
        for name in named_files((root / script).read_text(encoding="latin-1"))))


def resources_script(image: str) -> str:
    from homm3.build import resources
    return resources.SCRIPTS[image]
