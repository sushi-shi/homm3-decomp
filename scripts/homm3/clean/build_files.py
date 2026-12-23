"""homm3.clean.build_files - the build descriptions the clean tree carries.

All three are written from one model, homm3.projects.model's standalone
workspace (the unit manifests, the recovered link lines, config/project.toml
and config/vc6-projects.toml), so nothing is listed twice:

- the Visual C++ 6 workspace and projects (homm3.projects.dsp):
  `src/Heroes3.dsw` and one `.dsp` per project, the decomp tree's files
  with the prebuilt Victor and zlib archives as projects of their own;
- a solution for a current Visual Studio, converted from those files by
  homm3.projects.dsp2vcxproj in place (`src/Heroes3.sln`, a `.vcxproj` and
  `.vcxproj.filters` beside each `.dsp`, `src/Heroes3.upgrade.md`);
- the CMake build (homm3.projects.cmake): `src/CMakeLists.txt` and one
  `CMakeLists.txt` per project, read by the verbatim top-level
  `CMakeLists.txt` and `cmake/` (project/ beside this file);
- `tools/retail_inputs.py`, homm3.build.retail_inputs with its IMAGES table
  filled in: each program's pinned size and SHA-256, its resource script
  and, for the game, the vendor DLLs whose import libraries it writes; and
  the two manifests it reads instead of the executables, `cmake/vendor-
  imports.tsv` and `cmake/resource-formats.tsv`, from config/retail
  (MANIFESTS). `homm3 clean --write-manifests` writes those from the pinned
  executables, and every export checks them against the staged ones;
- `tools/gog_patch.py`, homm3.core.gog_patch as it is, and the edits it
  makes, `cmake/gog-edits.tsv` (GOG_EDITS).
"""
from __future__ import annotations

import contextlib
import io
import pprint
from pathlib import Path, PurePosixPath, PureWindowsPath

#: The verbatim files of the CMake build, (decomp path, clean tree path).
CMAKE_FILES = (
    ("scripts/homm3/clean/project/CMakeLists.txt", "CMakeLists.txt"),
    ("scripts/homm3/clean/project/cmake/homm3.cmake", "cmake/homm3.cmake"),
    ("scripts/homm3/clean/project/cmake/vc6-rules.cmake", "cmake/vc6-rules.cmake"),
    ("scripts/homm3/clean/project/cmake/vc6-wine.cmake", "cmake/vc6-wine.cmake"),
    ("scripts/homm3/clean/project/cmake/vc6-wine.py", "cmake/vc6-wine.py"),
    ("scripts/homm3/clean/project/cmake/vc6_lines.py", "cmake/vc6_lines.py"),
    # The one-step Linux build: `nix run . [-- program or executable...]`
    # fetches the published toolchain and runs the CMake build above.
    ("scripts/homm3/clean/project/flake.nix", "flake.nix"),
    ("scripts/homm3/clean/project/flake.lock", "flake.lock"),
)
#: Removes the CD check from a built game, and turns the original link into
#: GOG's file with the edits `gog_table` writes.
GOG_TOOL = ("scripts/homm3/core/gog_patch.py", "tools/gog_patch.py")
GOG_EDITS = ("config/retail/post-link-edits.tsv", "cmake/gog-edits.tsv")
RETAIL_TOOL = ("scripts/homm3/build/retail_inputs.py", "tools/retail_inputs.py")
#: The manifests tools/retail_inputs.py reads, (decomp path, clean tree path):
#: the vendor imports and the formats of the files the resource scripts name.
MANIFESTS = (
    ("config/retail/vendor-imports.tsv", "cmake/vendor-imports.tsv"),
    ("config/retail/resource-formats.tsv", "cmake/resource-formats.tsv"),
)
_IMAGES_LINE = "IMAGES: dict[str, dict] = {}\n"


def programs(repo: Path) -> dict[str, dict]:
    """{image: {"program", "size", "sha256"}} of the pinned executables."""
    from homm3.core import images
    from homm3.core.project import Project
    pins = Project(repo).specification["inputs"]
    return {key: {"program": PurePosixPath(pins[images.input_key(key)]["path"]).name,
                  "size": pins[images.input_key(key)]["size"],
                  "sha256": pins[images.input_key(key)]["sha256"]}
            for key in images.images(repo)}


def compilers(repo: Path) -> dict[str, str]:
    """{compiler key: environment variable} of config/project.toml."""
    from homm3.core.project import Project
    table = Project(repo).specification.get("toolchain", {}).get("compilers", {})
    return {key: entry["env"] for key, entry in table.items() if entry.get("env")}


def images_table(repo: Path, workspace) -> dict[str, dict]:
    """The IMAGES table of tools/retail_inputs.py: {image: {"program",
    "size", "sha256", "script", ["vendor"]}}."""
    from homm3.build import import_libraries
    from homm3.projects.model import APPLICATION
    pinned = programs(repo)
    table = {}
    for project in workspace.projects:
        if project.kind != APPLICATION or not project.resource:
            continue
        image = project.images[0]
        table[image] = {**pinned[image], "script": project.resource}
        if any(path.endswith("/imports") for path in project.libpaths):
            table[image]["vendor"] = list(import_libraries.VENDOR_DLLS)
    return table


def retail_tool(repo: Path, workspace) -> str:
    """tools/retail_inputs.py: the module with its IMAGES table."""
    text = (repo / RETAIL_TOOL[0]).read_text()
    if text.count(_IMAGES_LINE) != 1:
        raise ValueError(f"{RETAIL_TOOL[0]}: no `{_IMAGES_LINE.strip()}` line to fill in")
    filled = "IMAGES: dict[str, dict] = " + pprint.pformat(images_table(repo, workspace),
                                                           width=88, sort_dicts=False)
    return text.replace(_IMAGES_LINE, filled + "\n")


def gog_table(repo: Path) -> str:
    """cmake/gog-edits.tsv: the reviewed edits without their evidence."""
    from homm3.core import tsv
    header = ["kind", "offset", "size", "retail", "link", "what"]
    rows = tsv.read(repo / GOG_EDITS[0])[2]
    lines = ["# What GOG's HEROES3.EXE changes in the file the original linker wrote.",
             "# tools/gog_patch.py applies it. `retail` is GOG's side, `link` the linker's."]
    return "\n".join(lines + ["\t".join(header)]
                     + ["\t".join(row[name] for name in header) for row in rows]) + "\n"


def manifest_texts(repo: Path, workspace=None) -> dict[str, str] | None:
    """{config/retail path: text} of the manifests written from the staged
    pinned executables, or None when one is not staged."""
    from homm3.build import retail_inputs
    from homm3.projects import model
    table = images_table(repo, workspace or model.workspace(standalone=True))
    executables = {image: repo / path for image, path in _staged(repo).items()}
    if set(executables) != set(table) or not all(path.is_file()
                                                 for path in executables.values()):
        return None
    texts = retail_inputs.manifest_texts(executables, repo, table)
    names = {PurePosixPath(source).name: source for source, _target in MANIFESTS}
    return {names[name]: text for name, text in texts.items()}


def _staged(repo: Path) -> dict[str, str]:
    """{image: checkout path of its pinned executable}."""
    from homm3.core import images
    from homm3.core.project import Project
    pins = Project(repo).specification["inputs"]
    return {key: pins[images.input_key(key)]["path"] for key in images.images(repo)}


def manifest_problems(repo: Path, workspace=None) -> list[str]:
    """How the committed manifests differ from the staged executables'
    (nothing to compare when they are not staged)."""
    texts = manifest_texts(repo, workspace)
    if texts is None:
        return []
    return [f"{path}: differs from the pinned executables; run `homm3 clean "
            "--write-manifests` and review the change"
            for path, text in texts.items()
            if not (repo / path).is_file() or (repo / path).read_text() != text]


def write_manifests(repo: Path) -> list[str]:
    """Write the manifests from the staged pinned executables; their paths."""
    texts = manifest_texts(repo)
    if texts is None:
        raise ValueError("the pinned executables are not staged (homm3 init)")
    for path, text in texts.items():
        (repo / path).write_text(text)
    return list(texts)


def game_order(repo: Path, units, inputs) -> list:
    """Recover LINK input order without compiled objects in the checkout.

    Developer Studio sorted the original source names. The checkout uses
    some different names. Apply the same reviewed predecessors as the native
    link for missing names and objects left without their own code.
    """
    from homm3.build.link_order import insert_after
    from homm3.core import tsv
    entries = tsv.read(repo / "config/retail/link-order.tsv")[2]
    after = {row["unit"]: row["after"] for row in entries}
    by_name = {u.name: u for u in units}
    missing = after.keys() - by_name.keys()
    if missing:
        raise ValueError(f"link-order.tsv names unknown game units: {sorted(missing)}")
    ordered = sorted((name for name in by_name if name not in after),
                     key=lambda n: PureWindowsPath(inputs[n].source).name.lower())
    insert_after(ordered, list(after), after)
    return [by_name[name] for name in ordered]


def game_driver(units, inputs, text: str) -> str:
    """Include just the exceptional paths and times in the standalone driver."""
    from homm3.core import retail_source
    names, times = {}, {}
    for unit in units:
        filename = PurePosixPath(unit["source"]).name
        compile_as = inputs[unit["unit"]]
        name = PureWindowsPath(compile_as.source).name
        if name != filename:
            names[filename] = name
        if compile_as.compiled != retail_source.FIXED_SECOND:
            times[filename] = retail_source.format_compiled(compile_as.compiled)[11:19]
    return (text.replace("SOURCE_NAMES = {}", "SOURCE_NAMES = " + pprint.pformat(names))
                .replace("BUILD_TIMES = {}", "BUILD_TIMES = " + pprint.pformat(times)))


def files(repo: Path, carried=None) -> dict[str, bytes]:
    """{clean tree path: bytes} of every build file but the upgraded
    solution (upgrade() writes it from the written .dsp files). `carried`,
    the tree paths of the cleaned files, keeps a project's "Header Files"
    to the headers the clean tree holds: the cleaned sources no longer
    include the matching machinery's headers (homm3.clean.source
    DROP_FILES) nor what only another platform's arm did."""
    from homm3 import manifest
    from homm3.clean.source import verbatim
    from homm3.core import retail_source
    from homm3.projects import cmake, dsp, model
    workspace = model.workspace(standalone=True)
    if carried is not None:
        for project in workspace.projects:
            project.headers = [path for path in project.headers
                               if path in carried or verbatim(path)]
    out: dict[str, bytes] = {}
    for project in workspace.projects:
        out[project.path] = dsp.project_text(project, dsp.CLEAN_COMMENT).encode("ascii")
    out[workspace.path] = dsp.workspace_text(workspace, dsp.CLEAN_COMMENT).encode("ascii")
    # A .dsp keeps the IDE's alphabetical view. In CMake the source list
    # itself is the command-line order, including for a standalone build.
    units = manifest.load(repo / "config/units.toml")["unit"]
    inputs = retail_source.presentations(repo, units, "game")
    game = workspace.project(model.conventions()["project"]["game"])
    game.units = game_order(repo, game.units, inputs)
    for path, text in cmake.files(workspace, compilers(repo), programs(repo)).items():
        out[path] = text.encode("utf-8")
    problems = manifest_problems(repo, workspace)
    if problems:
        raise ValueError("\n".join(problems))
    for source, target in CMAKE_FILES + MANIFESTS:
        content = (repo / source).read_bytes()
        if target == "cmake/vc6-wine.py":
            content = game_driver(units, inputs, content.decode("utf-8")).encode("utf-8")
        out[target] = content
    out[RETAIL_TOOL[1]] = retail_tool(repo, workspace).encode("utf-8")
    out[GOG_TOOL[1]] = (repo / GOG_TOOL[0]).read_bytes()
    out[GOG_EDITS[1]] = gog_table(repo).encode("utf-8")
    return out


def upgrade(out_root: Path, workspace_path: str) -> list[str]:
    """Convert the written workspace for a current Visual Studio, in place;
    the tree paths written."""
    from homm3.projects import dsp2vcxproj
    before = {path for path in out_root.rglob("*") if path.is_file()}
    stream = io.StringIO()
    with contextlib.redirect_stdout(stream), contextlib.redirect_stderr(stream):
        try:
            status = dsp2vcxproj.main([str(out_root / workspace_path), "--report",
                                       "--quiet"])
        except SystemExit as error:
            status = error.code or 1
    if status:
        raise ValueError(f"dsp2vcxproj failed on {workspace_path}:\n{stream.getvalue()}")
    return sorted(path.relative_to(out_root).as_posix()
                  for path in out_root.rglob("*") if path.is_file() and path not in before)
