"""Build a rule pack with the pinned Luau analyzer and the game's linker.

Reuse depends on what the tools read. Staging paths, output names and file
timestamps never enter the key.
"""
from contextlib import contextmanager
import hashlib
import json
import os
import sys
from pathlib import Path
import tempfile
import subprocess

from domains import domains


def directory():
    root = os.getenv("H3ERA_BUILD_CACHE")
    if root:
        return Path(root).expanduser().resolve()
    home = os.getenv("XDG_CACHE_HOME") or os.getenv("LOCALAPPDATA")
    return (Path(home) if home else Path.home() / ".cache") / "h3era" / "build"


def encode(value):
    return json.dumps(value, separators=(",", ":"), sort_keys=True, ensure_ascii=True).encode()


def digest(value):
    if isinstance(value, Path):
        if value.is_dir():
            return digest({p.relative_to(value).as_posix(): digest(p)
                           for p in sorted(value.rglob("*")) if p.is_file()})
        h = hashlib.sha256()
        with value.open("rb") as data:
            for chunk in iter(lambda: data.read(1024 * 1024), b""):
                h.update(chunk)
        return h.hexdigest()
    if not isinstance(value, bytes):
        value = encode(value)
    return hashlib.sha256(value).hexdigest()


def tool(path):
    """Include the immutable closure for a Nix tool, the file for a local one."""
    real = Path(path).resolve(strict=True)
    if not real.is_file():
        raise ValueError(f"expected a program at {path}")
    if real.parts[:3] == ("/", "nix", "store"):
        return str(real)
    return real


@contextmanager
def locked(path):
    # A process killed during a build releases the kernel lock. Preserve
    # the inode so that waiting callers can never lock different files.
    with path.open("a+b") as f:
        if os.name == "nt":
            import msvcrt
            import time
            f.seek(0)
            while True:
                try:
                    msvcrt.locking(f.fileno(), msvcrt.LK_NBLCK, 1)
                    break
                except OSError as err:
                    if err.errno != 13:
                        raise
                    time.sleep(0.1)
        else:
            import fcntl
            fcntl.flock(f, fcntl.LOCK_EX)
        yield


class Compiler:
    def __init__(self, analyzer, linker, *, plan=False, verbose=False):
        self.analyzer, self.linker = analyzer, linker
        self.plan, self.verbose = plan, verbose or plan
        self.cache = directory()

    def analyze(self, source):
        flags = ["--mode=strict", "."]
        self._invoke("strict Luau", [self.analyzer, *flags], ["luau-analyze", *flags],
                     {"analyzer": tool(self.analyzer), "sources": source}, cwd=source)

    def names(self, source, refuse):
        """Numbers that stand where a name is due, see rule_names.py."""
        tool = Path(__file__).with_name("rule_names.py")
        command = [sys.executable, tool, "check", source]
        inputs = {"passes": {p.name: digest(p) for p in sorted(tool.parent.glob("*.py"))}, "sources": source,
                  "names": [domain.names for domain in domains.values()]}
        try:
            self._invoke("names", command, ["rule_names.py", "check"], inputs, env=os.environ.copy())
        except ValueError as exc:
            if refuse:
                raise
            lines = str(exc).count("\n") + 1
            print(f"{lines} numbers want a name, see era/rule_names.py literals")

    def link(self, package, profile, features):
        selected = "".join(name + "\n" for name in sorted(features))
        library = "EraLuau.dll" if self.linker.suffix.lower() == ".exe" or os.name == "nt" else "libEraLuau.so"
        inputs = {"program": tool(self.linker), "runtime": tool(self.linker.parent / library),
                  "pack": package, "selection": selected}
        env = os.environ.copy()
        if os.name != "nt":
            env["LD_LIBRARY_PATH"] = str(self.linker.parent)
        self._invoke("link " + profile, [self.linker, package, selected], ["EraLink", "pack", "selection"],
                     inputs, env=env)

    def _invoke(self, label, command, recipe, inputs, *, cwd=None, env=None):
        def manifest():
            return encode({"format": 1, "recipe": recipe,
                           "inputs": {name: digest(value) for name, value in inputs.items()}})

        body = manifest()
        key = digest(body)
        folder = self.cache / key[:2]
        record = folder / (key + ".json")

        def report(status):
            if self.verbose:
                print(f"{status:7} {key[:12]}  {label}", flush=True)

        def cached():
            try:
                if record.read_bytes() == body:
                    report("cached")
                    return True
            except FileNotFoundError:
                pass
            return False

        if cached():
            return
        if self.plan:
            report("pending")
            return
        folder.mkdir(parents=True, exist_ok=True)
        with locked(record.with_suffix(".lock")):
            if cached():
                return
            if manifest() != body:
                raise ValueError(f"{label} inputs changed while waiting")
            report("running")
            result = subprocess.run(command, cwd=cwd, env=env, text=True,
                                    stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
            output = result.stdout.strip()
            if cwd:
                output = output.replace(str(cwd) + os.sep, "")
            if result.returncode:
                raise ValueError(f"{label} failed {output}")
            if output and cwd:
                print(output)
            if manifest() != body:
                raise ValueError(f"{label} inputs changed while running")
            with tempfile.TemporaryDirectory(dir=folder) as temp:
                pending = Path(temp) / "manifest"
                pending.write_bytes(body)
                pending.replace(record)
