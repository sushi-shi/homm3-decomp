#!/usr/bin/env python3
"""homm3.build.configure - generate the VC6/Ninja build from config/units.toml.

Emits, from the one manifest:
  * build.ninja                 - the incremental graph (ninja driving `wine cl`
                                  via homm3.core.cc_wrap), plus the OPT-IN
                                  `candidate` link phony (homm3.build.link) kept
                                  out of the default `all`;
  * build/objdiff/objdiff.json  - base obj vs delinked target obj per unit
                                  (dummy.obj until the delink half is ported).

Run via `homm3 configure` / `homm3 build`; ninja re-runs it as a generator rule.
"""
from __future__ import annotations

import json
import re
import shlex
import struct
from pathlib import Path

from homm3 import manifest as units_manifest
from homm3.build import ninja_syntax
from homm3.core import paths
from homm3.core.common import HOMM3_DIR as ROOT
from homm3.core.images import path as _image_path


def declared_compilers() -> dict:
    """Non-default compilers declared in config/project.toml."""
    from homm3.core.project import Project
    return Project(ROOT).specification.get("toolchain", {}).get("compilers", {})


def load_manifest() -> tuple[dict, dict[str, list[str]], list[dict]]:
    """Parse via homm3.manifest, then apply the manifest GATES (this module
    owns them: required keys, duplicate units, known flag profiles, existing
    sources) before any graph is emitted."""
    manifest = units_manifest.load(ROOT / _image_path("config/units.toml"))
    build = manifest.get("build", {})
    profiles = manifest.get("flags", {})
    units = manifest.get("unit", [])

    if not isinstance(profiles, dict):
        raise SystemExit("[configure] [flags] must be a table")
    for name, values in profiles.items():
        if not isinstance(values, list) or not all(
                isinstance(value, str) for value in values):
            raise SystemExit("[configure] flag profile %s must be a string list" % name)

    seen: set[str] = set()
    for unit in units:
        missing = [key for key in ("unit", "source", "flags") if key not in unit]
        if missing:
            raise SystemExit("[configure] unit is missing %s: %r" %
                             (", ".join(missing), unit))
        if "module" in unit and (not isinstance(unit["module"], str)
                                 or not unit["module"].strip()):
            raise SystemExit("[configure] module must be a nonempty string")
        if type(unit.get("compare", True)) is not bool:
            raise SystemExit("[configure] compare must be a boolean")
        name = unit["unit"]
        if name in seen:
            raise SystemExit("[configure] duplicate unit: " + name)
        if Path(name).name != name:
            raise SystemExit("[configure] unit names must be plain filenames: " + name)
        seen.add(name)
        compiler = unit.get("compiler", build.get("compiler", "msvc6.0"))
        if compiler != build.get("compiler", "msvc6.0") and compiler not in declared_compilers():
            raise SystemExit("[configure] unknown compiler for %s: %s (declare it in "
                             "config/project.toml [toolchain.compilers])" % (name, compiler))
        if unit["flags"] not in profiles:
            raise SystemExit("[configure] unknown flag profile for %s: %s" %
                             (name, unit["flags"]))
        source = ROOT / unit["source"]
        if not source.is_file():
            raise SystemExit("[configure] missing source: " + unit["source"])

    return build, profiles, units


def retail_sources(units: list[dict]) -> dict:
    """What CL is told about every unit (homm3.core.retail_source): the
    spelling of its source and the second its clock is frozen at. Retail's
    where the image proves them (config/retail/[<image>/]source-paths.tsv),
    a fixed spelling otherwise, so that the object does not depend on where
    the checkout is."""
    from homm3.core import retail_source
    try:
        return retail_source.presentations(ROOT, units)
    except ValueError as error:
        raise SystemExit("[configure] " + str(error))


def write_dummy(path: Path) -> None:
    """Write a valid empty i386 COFF object for unavailable target objects."""
    data = (
        struct.pack("<HHIIIHH", 0x14C, 1, 0, 60, 0, 0, 0)
        + struct.pack("<8sIIIIIIHHI", b".text\0\0\0", 0, 0, 0, 0, 0,
                      0, 0, 0, 0x60000020)
        + struct.pack("<I", 4)
    )
    path.parent.mkdir(parents=True, exist_ok=True)
    if not path.exists() or path.read_bytes() != data:
        path.write_bytes(data)


def ninja_file() -> Path:
    """build.ninja for the game; build/<image>/build.ninja for another image."""
    return ROOT / ("build.ninja" if paths.is_game() else
                   paths.image_build_rel() + "/build.ninja")


def ninja_selection() -> list[str]:
    """Ninja arguments that select the image's graph: none for the game,
    `-f build/<image>/build.ninja` for another image (relative to the root)."""
    return [] if paths.is_game() else ["-f", _image_path("build.ninja")]


def precompiled_header_readers(profiles: dict[str, list[str]],
                               units: list[dict]) -> dict[str, str]:
    """Unit -> the unit whose compile creates the precompiled header it reads.

    A profile with `/Yc<header>` creates the header's one `.pch` file and a
    profile with `/Yu<header>` reads it (cc_wrap.shared_pch), so each /Yu
    object is built behind the /Yc object of the same header, as Developer
    Studio compiles the project's StdAfx.cpp first. A reader without a
    creator, or two creators of one header, is a manifest error.

    A reader whose profile names the file itself (`/Fp<file>.pch`, left alone
    by cc_wrap and resolved in the objects' directory) reads that file
    whatever header its /Yu names: a source shared with another project,
    whose text includes that project's stdafx.h, compiled against this
    project's precompiled header. It is built behind the creator of the
    file."""
    def named(unit, kind):
        for flag in profiles[unit["flags"]]:
            if flag.upper().startswith(kind) and len(flag) > 3:
                return flag[3:].strip('"')
        return None

    def file_of(header):
        # cc_wrap.shared_pch's name for the header's one file.
        return re.sub(r"[\\/]+", "_", str(Path(header).with_suffix(""))) + ".pch"
    creators: dict[str, str] = {}
    for unit in units:
        header = named(unit, "/YC")
        if header is None:
            continue
        if header in creators:
            raise SystemExit(f"configure: {creators[header]} and {unit['unit']} both "
                             f"create the precompiled header {header} (/Yc)")
        creators[header] = unit["unit"]
    readers = {}
    for unit in units:
        header = named(unit, "/YU")
        if header is None:
            continue
        file = named(unit, "/FP")
        if file is not None:
            written = [made for made in creators
                       if file_of(made).lower() == Path(file).name.lower()]
            if not written:
                raise SystemExit(f"configure: {unit['unit']} reads the precompiled header "
                                 f"file {file} (/Fp), which no unit creates (/Yc)")
            readers[unit["unit"]] = creators[written[0]]
            continue
        if header not in creators:
            raise SystemExit(f"configure: {unit['unit']} reads the precompiled header "
                             f"{header} (/Yu), which no unit creates (/Yc)")
        readers[unit["unit"]] = creators[header]
    return readers


def project_order(units, retail):
    """The game's Developer Studio file order, in which it compiles and links.

    The IDE kept its files sorted by name. Original names the checkout does
    not use come from retail_source; objects without a unique code position
    take their reviewed predecessor (config/retail/link-order.tsv).
    """
    from homm3.build.link_order import REVIEWED, insert_after
    from homm3.core import tsv
    by_name = {u["unit"]: u for u in units}
    after = {}
    if paths.is_game() and REVIEWED.is_file():
        after = {row["unit"]: row["after"] for row in tsv.read(REVIEWED)[2]
                 if row["unit"] in by_name}
    ordered = sorted((n for n in by_name if n not in after),
                     key=lambda n: retail[n].source.rsplit("\\", 1)[-1].lower())
    insert_after(ordered, list(after), after)
    return [by_name[n] for n in ordered]


def automatic_headers(profiles, units, retail):
    """The creator of the automatic precompiled header each unit reads.

    Developer Studio compiles the project's files in order into one .pch.
    With /YX<header>, a file that starts with that header reuses the file
    the previous such compile wrote. A file that does not read the header
    precompiles its own leading includes instead and so replaces it, and
    the next file of the header creates it again. Each creator gets a file
    of its own here, so that its readers can compile in parallel. A file
    without the header keeps a private file (cc_wrap's <obj>.pch).
    """
    named = lambda flags: next((f[3:].strip('"') for f in flags
                                if f.upper().startswith("/YX") and len(f) > 3), None)
    if not any(named(profiles[u["flags"]]) for u in units):
        return {}
    owners = {}
    current = None
    for unit in project_order(units, retail):
        flags = profiles[unit["flags"]]
        if not any(f.upper().startswith("/YX") for f in flags):
            continue
        header = named(flags)
        forced = [f[3:].strip('"').lower() for f in flags if f.upper().startswith("/FI")]
        reads = (header is not None and forced and forced[0] == header.lower()
                 and not any(f.upper().startswith("/FP") for f in flags))
        if not reads:
            current = None
            continue
        if current is None:
            current = unit["unit"]
        owners[unit["unit"]] = current
    return owners


def write_ninja(profiles: dict[str, list[str]], units: list[dict]) -> None:
    game = paths.is_game()
    # Another image's commands select it explicitly: Ninja does not pass the
    # caller's $HOMM3_IMAGE to a regenerated graph or a compile receipt.
    env = "" if game else f"{paths.IMAGE_ENV}={paths.image_key()} "
    graph = ninja_file()
    graph.parent.mkdir(parents=True, exist_ok=True)
    retail = retail_sources(units)
    from homm3.core import retail_source as _retail_source
    retail_tables = [table for table in (
        _image_path(_retail_source.TABLE), _image_path(_retail_source.COMPILE_TABLE),
        _image_path(_retail_source.HEADER_TABLE),
        _retail_source.INCLUDE_TABLE) if (ROOT / table).is_file()]
    with graph.open("w") as stream:
        writer = ninja_syntax.Writer(stream)
        writer.comment("generated by homm3.build.configure from "
                       + _image_path("config/units.toml") + " - do not edit")
        writer.variable("builddir", paths.image_build_rel())
        writer.rule(
            "configure",
            command=(env + "PYTHONDONTWRITEBYTECODE=1 PYTHONPATH=scripts "
                     "python3 -m homm3.build.configure"),
            description="CONFIGURE",
            generator=True,
        )
        writer.rule(
            "cl",
            command=(env + "PYTHONDONTWRITEBYTECODE=1 PYTHONPATH=scripts "
                     "python3 -m homm3.core.cc_wrap "
                     "--out $out --src $in $retail -- $flags"),
            description="VC6 $unit",
            depfile="$out.d",
            deps="gcc",
        )
        writer.rule(
            "mwcc",
            command=("PYTHONDONTWRITEBYTECODE=1 PYTHONPATH=scripts "
                     "python3 -m homm3.mac.cc_wrap "
                     "--unit $unit --src $in --out $out"),
            description="CW $unit",
            depfile="$out.d",
            deps="gcc",
        )
        writer.rule(
            "link",
            command=("PYTHONDONTWRITEBYTECODE=1 PYTHONPATH=scripts "
                     "python3 -m homm3.build.link --out $out"),
            description="LINK $out",
        )
        writer.build(
            graph.relative_to(ROOT).as_posix(),
            "configure",
            inputs=[_image_path("config/units.toml"), "config/project.toml",
                    *retail_tables],
            implicit=["scripts/homm3/build/configure.py",
                      "scripts/homm3/core/retail_source.py",
                      "scripts/homm3/build/compilation_database.py",
                      "scripts/homm3/core/clang.py",
                      "scripts/homm3/core/compiler_profile.py",
                      "scripts/homm3/core/project.py",
                      "scripts/homm3/build/ninja_syntax.py"],
        )

        objects = []
        readers = precompiled_header_readers(profiles, units)
        automatic = automatic_headers(profiles, units, retail)
        for unit in units:
            obj = _image_path("build/objdiff/base/%s.obj") % unit["unit"]
            variables = {
                "flags": " ".join(profiles[unit["flags"]]),
                "unit": unit["unit"],
            }
            implicit = ["scripts/homm3/core/cc_wrap.py", "scripts/homm3/core/project.py",
                        "scripts/homm3/core/compile_receipt.py",
                        _image_path("config/units.toml"), "config/project.toml"]
            # Every unit is compiled from a fixed spelling with a frozen
            # clock; the tables that decide them are inputs of every object.
            presented = retail[unit["unit"]]
            variables["retail"] = "--retail-source %s --compiled %d" % (
                shlex.quote(presented.source).replace("$", "$$"), presented.compiled)
            implicit += ["scripts/homm3/core/retail_source.py", *retail_tables]
            # Headers retail kept beside the sources of this unit's retail
            # directory (header-paths.tsv): staged there for its compile.
            try:
                beside = _retail_source.headers_beside(ROOT, presented.source)
            except ValueError as error:
                raise SystemExit("[configure] " + str(error))
            for name, header in beside:
                variables["retail"] += " --beside %s" % (
                    shlex.quote(f"{name}={header}").replace("$", "$$"))
                implicit.append(header)
            if unit["unit"] in readers:
                implicit.append(_image_path("build/objdiff/base/%s.obj") % readers[unit["unit"]])
            outputs = []
            creator = automatic.get(unit["unit"])
            if creator:
                variables["retail"] += " --auto-pch " + shlex.quote(creator)
                pch = _image_path("build/objdiff/base/%s.pch") % creator
                if unit["unit"] == creator:
                    outputs.append(pch)
                else:
                    implicit.append(pch)
            writer.build(
                obj,
                "cl",
                inputs=unit["source"],
                implicit=implicit,
                implicit_outputs=outputs,
                variables=variables,
            )
            objects.append(obj)
            writer.build(unit["unit"], "phony", inputs=[obj])

        # Full-TU CodeWarrior objects for the Mac target, built from the same
        # authored sources. Opt-in while shared headers are brought through
        # CodeWarrior: `ninja mac-objects` or `ninja mac:<unit>`; `ninja -k 0`
        # reports every failing TU. Not in `all` until every shared TU has an
        # object or a reviewed platform-only disposition.
        mac_objects = []
        for unit in (units if game else []):
            obj = "build/mac/obj/%s.o" % unit["unit"]
            writer.build(
                obj,
                "mwcc",
                inputs=unit["source"],
                implicit=["scripts/homm3/mac/cc_wrap.py", _image_path("config/units.toml"),
                          "config/mac/toolchain.toml", "config/mac/sdk.toml",
                          "include/Game/codewarrior_prefix.h", "scripts/homm3/mac/profiles.py",
                          "scripts/homm3/mac/toolchain.py", "scripts/homm3/mac/sdk.py",
                          "scripts/homm3/mac/object.py",
                          "config/mac/units.toml"],
                variables={"unit": unit["unit"]},
            )
            mac_objects.append(obj)
            writer.build("mac:" + unit["unit"], "phony", inputs=[obj])
        if game:
            writer.build("mac-objects", "phony", inputs=mac_objects)

        writer.build("objects", "phony", inputs=objects)
        writer.build("all", "phony", inputs=objects)
        writer.default("all")

        if not game:
            return
        # Opt-in candidate link (never in the default `all`; `homm3 build`
        # links through homm3.build.link directly). The inputs only make
        # ninja re-link when a base obj or the retail link line changes.
        writer.build(
            _image_path("build/exe/HEROES3.candidate.EXE"),
            "link",
            inputs=objects,
            implicit=["scripts/homm3/build/link.py",
                      "scripts/homm3/build/link_order.py",
                      "scripts/homm3/build/resources.py",
                      "config/retail/link-order.tsv",
                      "src/Game/heroes3.rc"],
        )
        writer.build("candidate", "phony",
                     inputs=[_image_path("build/exe/HEROES3.candidate.EXE")])


def write_objdiff(build: dict, units: list[dict]) -> None:
    directory = ROOT / _image_path("build/objdiff")
    write_dummy(directory / "dummy.obj")
    entries = []
    for unit in units:
        name = unit["unit"]
        norm_base = directory / "normalized/base" / (name + ".obj")
        norm_target = directory / "normalized/target" / (name + ".c.obj")
        if not paths.is_game() and not (directory / "target" / (name + ".c.obj")).is_file():
            # Another image's unit with no placed function yet has nothing to
            # compare; it joins the report once a claim reaches its object.
            continue
        if unit.get("compare", True) is False:
            if norm_target.is_file() or (directory / "target" / (name + ".c.obj")).is_file():
                raise SystemExit("[configure] compile-only unit has a retail target: " + name)
            continue
        entries.append({
            "name": name,
            # objdiff reads the NORMALIZED comparison copies when the
            # delink half has produced them (canonicalize_data_symbols);
            # the raw objs stay authoritative for everything else
            "base_path": ("./normalized/base/%s.obj" % name
                          if norm_base.is_file()
                          else "./base/%s.obj" % name),
            "target_path": ("./normalized/target/%s.c.obj" % name
                            if norm_target.is_file() else "./dummy.obj"),
            "scratch": {
                "platform": build.get("platform", "win32"),
                "compiler": unit.get("compiler", build.get("compiler", "msvc6.0")),
            },
        })
    (directory / "objdiff.json").write_text(json.dumps({
        "$schema": "https://raw.githubusercontent.com/encounter/objdiff/main/config.schema.json",
        "build_base": False,
        "build_target": False,
        "options": {"functionRelocDiffs": "all"},
        "watch_patterns": ["*.obj"],
        "units": entries,
    }, indent=2) + "\n")


def configure() -> list[dict]:
    from homm3.build.compilation_database import refresh
    build, profiles, units = load_manifest()
    if paths.is_game():
        # compile_commands.json describes the game's units for clangd.
        refresh()
    write_ninja(profiles, units)
    write_objdiff(build, units)
    print("configure: %d VC6 units -> %s + %s" %
          (len(units), ninja_file().relative_to(ROOT),
           _image_path("build/objdiff/objdiff.json")))
    return units


def ensure_game_graph(root: Path = ROOT) -> Path:
    """The game's build.ninja under `root`, generated first when missing.

    build.ninja is not tracked: `homm3 build` and `homm3 worktree new`
    configure, and a reader that needs the graph before either ran calls this.
    """
    graph = root / "build.ninja"
    if not graph.is_file() and root == ROOT and paths.is_game():
        configure()
    return graph


def main() -> None:
    configure()


if __name__ == "__main__":
    main()
