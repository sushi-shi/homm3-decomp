"""Local, content-addressed successes for the ERA toolchain.

Labels, checkout paths, mtimes and output locations are not inputs. Callers
name each input by its role and supply the bytes they actually consume.
"""
from contextlib import contextmanager
import hashlib
import json
import os
from pathlib import Path
import tempfile


def report(status, label, key):
    print(f"{status:7} {key[:12]}  {label}", flush=True)


def directory():
    root = os.getenv("ERA_CHECK_STORE")
    if root:
        return Path(root).expanduser().resolve()
    home = os.getenv("XDG_CACHE_HOME") or os.getenv("LOCALAPPDATA")
    return (Path(home) if home else Path.home() / ".cache") / "h3era" / "checks"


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


def runtime(executable):
    library = "EraLuau.dll" if executable.suffix.lower() == ".exe" or os.name == "nt" else "libEraLuau.so"
    return {"program": tool(executable), "runtime": tool(executable.parent / library)}


@contextmanager
def locked(path):
    # A process killed during a check releases the kernel lock. Preserve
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


class Store:
    def __init__(self, path=None, *, plan=False, report=None):
        self.path = Path(path) if path is not None else directory()
        self.plan = plan
        self.report = report

    def difference(self, recipe, inputs):
        """For a dry run, name the smallest difference from a previous success."""
        nearest = None
        for path in self.path.glob("??/*.json"):
            try:
                raw = path.read_bytes()
                if digest(raw) != path.stem:
                    continue
                prior = json.loads(raw)
                if prior.get("recipe") != recipe or prior.get("format") != 1:
                    continue
                old = prior["inputs"]
                changed = sorted(k for k in old.keys() | inputs.keys() if old.get(k) != inputs.get(k))
            except (OSError, ValueError, AttributeError, KeyError, TypeError):
                continue
            if nearest is None or (len(changed), changed) < (len(nearest), nearest):
                nearest = changed
                if len(changed) == 1:
                    break
        if not nearest:
            return "no prior success"
        listed = ", ".join(nearest[:5])
        return "changed " + listed + (f" and {len(nearest) - 5} more" if len(nearest) > 5 else "")

    def check(self, label, recipe, inputs, run):
        """Call run only on a miss. It must raise on failure."""
        def manifest():
            return encode({"format": 1, "recipe": recipe,
                           "inputs": {name: digest(value) for name, value in inputs.items()}})

        body = manifest()
        key = digest(body)
        folder = self.path / key[:2]
        record = folder / (key + ".json")

        def hit():
            try:
                return record.read_bytes() == body
            except FileNotFoundError:
                return False

        def tell(status):
            if self.report:
                self.report(status, label, key)

        if hit():
            tell("cached")
            return False
        if self.plan:
            if self.report:
                difference = self.difference(recipe, json.loads(body)["inputs"])
                self.report("pending", f"{label}  ({difference})", key)
            return False
        folder.mkdir(parents=True, exist_ok=True)
        with locked(record.with_suffix(".lock")):
            if hit():
                tell("cached")
                return False
            if manifest() != body:
                raise ValueError(f"{label} inputs changed while waiting")
            tell("running")
            run()
            if manifest() != body:
                raise ValueError(f"{label} inputs changed while running")
            with tempfile.TemporaryDirectory(dir=folder) as temp:
                result = Path(temp) / "success"
                result.write_bytes(body)
                result.replace(record)
        return True
