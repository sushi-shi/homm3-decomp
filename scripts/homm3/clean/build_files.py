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
  and, for the game, the vendor DLLs whose import libraries it rebuilds.
"""
from __future__ import annotations

import contextlib
import io
import pprint
from pathlib import Path, PurePosixPath

#: The verbatim files of the CMake build, (decomp path, clean tree path).
CMAKE_FILES = (
    ("scripts/homm3/clean/project/CMakeLists.txt", "CMakeLists.txt"),
    ("scripts/homm3/clean/project/cmake/homm3.cmake", "cmake/homm3.cmake"),
    ("scripts/homm3/clean/project/cmake/vc6-rules.cmake", "cmake/vc6-rules.cmake"),
    ("scripts/homm3/clean/project/cmake/vc6-wine.cmake", "cmake/vc6-wine.cmake"),
    ("scripts/homm3/clean/project/cmake/vc6-wine.py", "cmake/vc6-wine.py"),
)
RETAIL_TOOL = ("scripts/homm3/build/retail_inputs.py", "tools/retail_inputs.py")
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


def retail_tool(repo: Path, workspace) -> str:
    """tools/retail_inputs.py: the module with its IMAGES table."""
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
    text = (repo / RETAIL_TOOL[0]).read_text()
    if text.count(_IMAGES_LINE) != 1:
        raise ValueError(f"{RETAIL_TOOL[0]}: no `{_IMAGES_LINE.strip()}` line to fill in")
    filled = "IMAGES: dict[str, dict] = " + pprint.pformat(table, width=88, sort_dicts=False)
    return text.replace(_IMAGES_LINE, filled + "\n")


def files(repo: Path, carried=None) -> dict[str, bytes]:
    """{clean tree path: bytes} of every build file but the upgraded
    solution (upgrade() writes it from the written .dsp files). `carried`,
    the tree paths of the cleaned files, keeps a project's "Header Files"
    to the headers the clean tree holds: the cleaned sources no longer
    include the matching machinery's headers (homm3.clean.source
    DROP_FILES) nor what only another platform's arm did."""
    from homm3.clean.source import verbatim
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
    for path, text in cmake.files(workspace, compilers(repo), programs(repo)).items():
        out[path] = text.encode("utf-8")
    for source, target in CMAKE_FILES:
        out[target] = (repo / source).read_bytes()
    out[RETAIL_TOOL[1]] = retail_tool(repo, workspace).encode("utf-8")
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
