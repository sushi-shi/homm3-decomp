"""Type-check and package the exact staged Luau sources used by the game."""
import argparse
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile

import schema

ROOT = Path(__file__).parent


def check_exports(tool, staged, sources, paths):
    """Use the VM's parser to find the exported keys before evaluating a table."""
    entries = "".join(f"{kind} {name}\n" for name, kind in sources.items())
    checked = subprocess.run([tool], cwd=staged, input=entries, capture_output=True,
                             text=True, encoding="utf-8", errors="replace")
    if checked.returncode:
        raise ValueError(diagnostics(checked.stderr, paths) or "could not read Luau exports")
    contracts = ['--!strict', 'local api = require("./api")']
    owners = {}
    _, shared = schema.record_directions()
    pending = {name for name, kind in sources.items() if kind == "mod"}
    for row in checked.stdout.splitlines():
        name, *keys = row.split()
        if name not in pending or not keys:
            raise ValueError(f"{name} has no unique subscription list")
        pending.remove(name)
        contracts.extend(["do", f'    local handlers = require("./{name}")'])
        owners[len(contracts)] = str(paths[name])
        for key in keys:
            event = key[2:]
            if not key.startswith("on") or event not in schema.events:
                raise ValueError(f"{paths[name]} has unknown event {key}")
            owners[len(contracts) + 1] = f"{paths[name]} export {key}"
            view, result = schema.events[event]
            proposal = schema.luau_type(result, False, shared)
            contracts.append(f"    local _{event}: api.Listener<api.{view}, api.{proposal}>"
                             f" = handlers.{key}")
        contracts.append("end")
    if pending:
        raise ValueError(f"{min(pending)} has no checked handlers")
    (staged / "contracts.luau").write_text("\n".join(contracts) + "\n", encoding="utf-8")
    return owners


def diagnostics(output, paths, owners=None, *, staged=None):
    """Report source files in the author's directory, including generated signature checks."""
    # The analyzer reports a source twice when contracts import it, once
    # by its full staging path and once relative to the checked directory.
    if staged is not None:
        for folder in {staged, staged.resolve()}:
            output = output.replace(str(folder) + os.sep, "").replace(folder.as_posix() + "/", "")

    def source(match):
        name, position, line = match.groups()
        if name == "contracts" and owners and line and int(line) in owners:
            return owners[int(line)]
        if name in paths:
            return str(paths[name]) + (position or "")
        return match[0]
    # Keep continuation lines with their diagnostic. Different errors may
    # share the same explanatory line.
    prefix = r"^(?:\.[/\\])?"
    module = r"[a-z_][a-z_0-9]*"
    blocks = re.split(r"(?m)(?=" + prefix + module + r"\.luau)", output)
    header = prefix + "(" + module + r")\.luau"
    return "\n".join(dict.fromkeys(
        re.sub(header + r"(\((\d+),\d+\))?", source, block).rstrip("\n")
        for block in blocks if block
    )).strip()


def collect(root, additions):
    paths = {}
    for index, folder in enumerate([root, *additions]):
        if not folder.is_dir() or (index and folder.is_symlink()):
            raise ValueError(f"{folder} must be a regular source directory")
        found = False
        for path in folder.iterdir():
            if path.suffix != ".luau":
                continue
            found = True
            name = path.stem
            if not re.fullmatch(r"[a-z_][a-z_0-9]{0,63}", name) or name == "contracts":
                raise ValueError(f"{path} is not a valid module name")
            if index and (name == "api" or name in schema.builtin_modules):
                raise ValueError(f"{path} uses a reserved module name")
            if name in paths:
                raise ValueError(f"{path} duplicates {paths[name]}")
            if path.is_symlink() or not path.is_file():
                raise ValueError(f"{path} must be a regular source file")
            if path.stat().st_size > 1024 * 1024:
                raise ValueError(f"{path} exceeds one MiB")
            paths[name] = path
            if len(paths) > 1024:
                raise ValueError("package limit is 1024 files")
        if not found:
            raise ValueError(f"{folder} has no .luau files")
    return dict(sorted(paths.items()))


def check_range(lines, path, kind, value):
    declared = False
    for line in lines:
        if not line.startswith(b"--@range"):
            continue
        limits = re.fullmatch(rb"--@range (-?[0-9]+) (-?[0-9]+)", line)
        if not limits or declared or kind != "mod":
            raise ValueError(f"{path} needs a single --@range MIN MAX on a selectable rule")
        declared = True
        try:
            low, high = map(int, limits.groups())
        except ValueError as error:
            raise ValueError(f"{path} range exceeds signed 32-bit bounds") from error
        if not -2147483648 <= low < high <= 2147483647:
            raise ValueError(f"{path} needs increasing signed 32-bit bounds in --@range")
        if not low <= value <= high:
            raise ValueError(f"{path} default {value} is outside --@range {low} {high}")


def stage(root, staged, *, checker=None, additions=(), analyzer=None):
    """The launcher compares bytes only. Building a pack also checks the staged exports."""
    generated = schema.generate()
    version = int(re.search(r"schemaId = 0x([0-9a-f]+)", generated["era_events.h"])[1], 16)
    pack = bytearray(f"ERA-LUAU-1 {version}\n".encode())
    paths = collect(root, additions)
    if "api" not in paths or paths["api"].read_bytes() != generated["api.luau"].encode():
        raise ValueError("SDK is stale. Refresh with python3 era/schema.py build/era --sdk")
    modules = []
    sources = {}
    for name, path in paths.items():
        source = path.read_bytes()
        if len(source) > 1024 * 1024:
            raise ValueError(f"{path} exceeds one MiB")
        if b"\0" in source or not source.startswith((b"--!strict\n", b"--!strict\r\n")):
            raise ValueError(f"{path} must use strict mode")
        (staged / path.name).write_bytes(source)
        setting = re.search(rb"^--@setting (-?[0-9]+)\s*$", source, re.M)
        if path.parent != root and len(re.findall(rb"^--@setting\b", source, re.M)) != int(bool(setting)):
            raise ValueError(f"{path} needs one signed integer after --@setting")
        try:
            value = int(setting[1]) if setting else 1
        except ValueError as error:
            raise ValueError(f"{path} setting out of range") from error
        if not -2147483648 <= value <= 2147483647:
            raise ValueError(f"{path} setting out of range")
        lines = [line.removesuffix(b"\r") for line in source.split(b"\n")]
        builtin = name in schema.builtin_modules
        marked = len(lines) > 1 and lines[1] == b"--@builtin"
        if builtin != marked or any(
            (line.startswith(b"--@builtin") or builtin and line.startswith(b"--@"))
            and not (marked and index == 1) for index, line in enumerate(lines)
        ):
            raise ValueError(f"{path} has invalid builtin metadata")
        if builtin or name == "api" or b"--@library" in lines[:3]:
            kind = "lib"
        else:
            kind = "mod"
            modules.append(name)
            if len(modules) > 512:
                raise ValueError("package limit is 512 selectable modules")
        check_range(lines, path, kind, value)
        # A builtin uses a library row only to stay out of selectable lists.
        sources[name] = "mod" if builtin else kind
        pack.extend(f"{kind} {name} {value} {len(source)}\n".encode())
        pack.extend(source)
        if len(pack) > 24 * 1024 * 1024:
            raise ValueError("package is over 24 MiB")
    if not modules:
        raise ValueError("package is empty")
    owners = check_exports(checker, staged, sources, paths) if checker else {}
    if analyzer:
        # A long list of individual file names can exceed the Windows command line.
        checked = subprocess.run([analyzer, "--mode=strict", "."], cwd=staged,
                                 stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                 text=True, encoding="utf-8", errors="replace")
        output = diagnostics(checked.stdout, paths, owners, staged=staged)
        if checked.returncode:
            raise ValueError(output or "luau-analyze failed")
        if output:
            print(output)
    return pack, modules


def publish(path, data):
    """A rejected build or short write leaves the previous file available."""
    path.parent.mkdir(exist_ok=True, parents=True)
    with tempfile.TemporaryDirectory(dir=path.parent) as tmp:
        pending = Path(tmp) / path.name
        pending.write_bytes(data)
        pending.replace(path)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--analyzer", default="luau-analyze")
    parser.add_argument("--exports", default=os.environ.get("ERA_EXPORTS"),
                        help="native EraExports built alongside EraSpec")
    parser.add_argument("--source", type=Path, default=ROOT / "scripts")
    parser.add_argument("--add", action="append", type=Path, default=[], metavar="DIR",
                        help="also check and package direct .luau files in DIR, repeatable")
    parser.add_argument("--output", type=Path)
    parser.add_argument("--profile", type=Path, help="write a template with all modules commented out")
    args = parser.parse_args()
    tool = shutil.which(args.analyzer)
    if not tool:
        parser.error("luau-analyze not found")
    executable = "EraExports.exe" if os.name == "nt" else "EraExports"
    candidates = [args.exports] if args.exports else [
        Path(tool).with_name(executable), ROOT.parent / "build" / "runtime" / executable, executable]
    checker = next((Path(found).resolve() for path in candidates if (found := shutil.which(str(path)))), None)
    if not checker:
        parser.error("build the native EraExports target and pass --exports PATH")
    with tempfile.TemporaryDirectory() as tmp:
        staged = Path(tmp)
        try:
            if args.output and args.profile and args.output.resolve() == args.profile.resolve():
                raise ValueError("--output and --profile require separate paths")
            for output in (args.output, args.profile):
                if output and output.suffix == ".luau" and output.exists():
                    raise ValueError(f"refusing to overwrite Luau source {output}")
            pack, modules = stage(args.source, staged, checker=checker, additions=args.add,
                                  analyzer=Path(tool).resolve())
            if args.profile:
                profile = "# Enable a module by removing its leading #. Order matters.\n"
                profile += "".join(f"# {name}\n" for name in modules)
                publish(args.profile, profile.encode())
            if args.output:
                publish(args.output, pack)
        except (ValueError, OSError) as error:
            parser.error(str(error))
    print(f"Strict check passed for {len(modules)} modules and their exported handlers")


if __name__ == "__main__":
    main()
