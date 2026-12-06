"""homm3 projects - the reconstructed Visual C++ 6 workspace and projects.

    homm3 projects write            generate Heroes3.dsw and the .dsp files
    homm3 projects check [--order]  the files on disk against the build
    homm3 projects check --tree DIR the clean tree's .dsp and CMake files likewise
    homm3 projects export           every unit's compiler line, as the files hold it
    homm3 projects upgrade          a .sln and .vcxproj files for a current Visual Studio

`write` regenerates the files from the build's manifests and link lines
(homm3.projects.model) and removes the ones it wrote earlier at paths that
are no longer part of the workspace. `check` fails when the files on disk
are not the generator's output, or when a project evaluates to another
compiler or link line than the configured build runs; `--order` adds the
units whose tree file name does not sort into retail's object slot (it
needs each image's compiled objects, and is a report, not a failure).
`upgrade` converts the workspace (or any other .dsw or .dsp) to the MSBuild
project format with homm3.projects.dsp2vcxproj, a module that stands alone,
and prints what had no exact equivalent; by default into build/vs, which is
not tracked. docs/reference/vc6-projects.md.
"""
from __future__ import annotations

import argparse
import sys
from pathlib import Path

from homm3.core import images
from homm3.core.common import HOMM3_DIR as ROOT
from homm3.projects import check, dsp2vcxproj

UPGRADE_OUT = "build/vs"


def cmd_write(_args) -> int:
    files = check.generated()
    for path in check.written():
        if path not in files:
            (ROOT / path).unlink()
            print(f"[projects] removed {path}")
    for path, text in files.items():
        target = ROOT / path
        data = text.encode("ascii")
        if target.is_file() and target.read_bytes() == data:
            continue
        target.write_bytes(data)
        print(f"[projects] wrote {path}")
    print(f"[projects] {len(files)} files are current")
    return 0


def print_order() -> None:
    for image in images.images(ROOT):
        rows, note = check.object_order(image)
        print(f"[projects] {image}: {note}")
        for row in rows or []:
            known = (f" (retail: {row['proven']}"
                     + (", which sorts there)" if row["explained"] else ")")
                     ) if row["proven"] else ""
            print(f"    {row['unit']}: {row['file']}{known} lies between "
                  f"{row['before'] or '(first)'} and {row['after'] or '(last)'}")


def cmd_check(args) -> int:
    if args.tree:
        problems, summary = check.evaluate_tree(Path(args.tree).resolve())
        for line in summary:
            print(f"[projects] {line}")
        for problem in problems:
            print(f"[projects] {problem}", file=sys.stderr)
        if problems:
            print("[projects] FAILED: the clean tree's build files do not evaluate to "
                  "the configured build", file=sys.stderr)
            return 1
        print("[projects] the clean tree's .dsp files and CMakeLists.txt evaluate to the "
              "configured build")
        return 0
    problems = check.stale()
    if not problems:
        found, summary = check.evaluate()
        problems += found
        for line in summary:
            print(f"[projects] {line}")
    for problem in problems:
        print(f"[projects] {problem}", file=sys.stderr)
    if args.order:
        print_order()
    if problems:
        print("[projects] FAILED: run `homm3 projects write`", file=sys.stderr)
        return 1
    print("[projects] the project files are the generator's output and evaluate "
          "to the configured build")
    return 0


def cmd_export(_args) -> int:
    for project, source, flags, includes in check.exported():
        print("\t".join([project, source, " ".join(flags),
                         " ".join(f"/I{path}" for path in includes)]))
    return 0


def cmd_upgrade(args) -> int:
    """The options of dsp2vcxproj.py, with the tree's workspace and an
    untracked output directory as defaults."""
    source = args.source
    if source is None:
        workspaces = [path for path in check.written() if path.endswith(".dsw")]
        if len(workspaces) != 1:
            raise ValueError("no generated workspace on disk: run `homm3 projects write`")
        source = str(ROOT / workspaces[0])
    argv = [source, "--toolset", args.toolset, "--encoding", args.encoding]
    if not args.in_place:
        argv += ["--out", args.out or str(ROOT / UPGRADE_OUT)]
    if args.sdk:
        argv += ["--sdk", args.sdk]
    argv += [flag for flag, given in (("--report", args.report), ("--quiet", args.quiet),
                                      ("--dry-run", args.dry_run)) if given]
    return dsp2vcxproj.main(argv, prog="homm3 projects upgrade")


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(prog="homm3 projects", description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    commands = parser.add_subparsers(dest="command", required=True)
    commands.add_parser("write").set_defaults(run=cmd_write)
    checking = commands.add_parser("check")
    checking.add_argument("--order", action="store_true",
                          help="also list the units out of retail's object slot")
    checking.add_argument("--tree", metavar="DIR",
                          help="check the clean tree generated in DIR (`homm3 clean`) instead")
    checking.set_defaults(run=cmd_check)
    commands.add_parser("export").set_defaults(run=cmd_export)
    upgrading = commands.add_parser(
        "upgrade", help="write a .sln and .vcxproj files (dsp2vcxproj.py)")
    upgrading.add_argument("source", nargs="?",
                           help="a .dsw or .dsp (default: the tree's generated workspace)")
    where = upgrading.add_mutually_exclusive_group()
    where.add_argument("--out", metavar="DIR",
                       help=f"directory of the solution (default: {UPGRADE_OUT})")
    where.add_argument("--in-place", action="store_true",
                       help="write beside the .dsw and .dsp files")
    upgrading.add_argument("--toolset", default="v143")
    upgrading.add_argument("--sdk", metavar="VERSION")
    upgrading.add_argument("--encoding", default="cp1252")
    upgrading.add_argument("--report", action="store_true",
                           help="also write NAME.upgrade.md beside the solution")
    upgrading.add_argument("--quiet", action="store_true")
    upgrading.add_argument("--dry-run", action="store_true")
    upgrading.set_defaults(run=cmd_upgrade)
    args = parser.parse_args(argv)
    try:
        return args.run(args)
    except ValueError as error:
        print(f"[projects] ERROR: {error}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
