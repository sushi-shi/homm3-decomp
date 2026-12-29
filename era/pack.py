"""Type-check and package the exact staged Luau sources used by the game."""
import argparse
from pathlib import Path
import re
import shutil
import subprocess
import tempfile

import schema

ROOT = Path(__file__).parent
ENTRY = re.compile(rb"\bon([A-Z][A-Za-z0-9]*)\s*=")


def stage(root, staged):
    generated = schema.generate()
    version = int(re.search(r"schemaId = 0x([0-9a-f]+)", generated["era_events.h"])[1], 16)
    pack = bytearray(f"ERA-LUAU-1 {version}\n".encode())
    if (root / "api.luau").read_bytes() != generated["api.luau"].encode():
        raise ValueError("SDK is stale. Refresh with python3 era/schema.py build/era --sdk")
    files = sorted(root.glob("*.luau"))
    if len(files) > 512:
        raise ValueError("package limit is 512 files")
    modules = []
    contracts = ['--!strict', 'local api = require("./api")']
    for path in files:
        name = path.stem
        if not re.fullmatch(r"[a-z_][a-z_0-9]{0,63}", name) or name == "contracts":
            raise ValueError(f"{name} is not a valid module name")
        source = path.read_bytes()
        if len(source) > 1024 * 1024:
            raise ValueError(f"{name} exceeds one MiB")
        if not source.startswith((b"--!strict\n", b"--!strict\r\n")) or re.search(
            rb"--!\s*(nocheck|nonstrict)\b", source
        ):
            raise ValueError(f"{name} must use strict mode")
        (staged / path.name).write_bytes(source)
        setting = re.search(rb"^--@setting (-?[0-9]+)\s*$", source, re.M)
        value = int(setting[1]) if setting else 1
        if not -2147483648 <= value <= 2147483647:
            raise ValueError(f"{name} setting out of range")
        if name == "api" or b"--@library" in source.splitlines()[:3]:
            kind = "lib"
        else:
            kind = "mod"
            modules.append(name)
            events = sorted(set(k.decode() for k in ENTRY.findall(source)))
            if not events:
                raise ValueError(f"{name} has no handlers. Export a table with onEvent = handler")
            contracts.extend(["do", f'    local handlers = require("./{name}")'])
            for event in events:
                if event not in schema.events:
                    raise ValueError(f"{name} has unknown event on{event}")
                contracts.append(f"    local _{event}: (api.{event}, api.{event}Result, number) -> ()"
                                 f" = handlers.on{event}")
            contracts.append("end")
        pack.extend(f"{kind} {name} {value} {len(source)}\n".encode())
        pack.extend(source)
    if not modules or len(pack) > 24 * 1024 * 1024:
        raise ValueError("package is empty or over 24 MiB")
    (staged / "contracts.luau").write_text("\n".join(contracts) + "\n", encoding="utf-8")
    return pack, modules


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--analyzer", default="luau-analyze")
    parser.add_argument("--source", type=Path, default=ROOT / "scripts")
    parser.add_argument("--output", type=Path)
    parser.add_argument("--profile", type=Path, help="write a template with all modules commented out")
    args = parser.parse_args()
    tool = shutil.which(args.analyzer)
    if not tool:
        parser.error("luau-analyze not found")
    with tempfile.TemporaryDirectory() as tmp:
        staged = Path(tmp)
        try:
            pack, modules = stage(args.source, staged)
        except ValueError as error:
            parser.error(str(error))
        checked = subprocess.run([Path(tool).resolve(), "--mode=strict",
                                  *sorted(p.name for p in staged.glob("*.luau"))], cwd=staged)
        if checked.returncode:
            raise SystemExit(checked.returncode)
        if args.output:
            args.output.parent.mkdir(exist_ok=True, parents=True)
            args.output.write_bytes(pack)
        if args.profile:
            args.profile.write_text("# Enable a module by removing its leading #. Order matters.\n"
                                    + "".join(f"# {name}\n" for name in modules), encoding="utf-8")
    print(f"Strict check passed for {len(modules)} modules and their exported handlers")


if __name__ == "__main__":
    main()
