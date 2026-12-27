"""homm3 ripple - carry a change outward through the repository's branches.

    homm3 ripple [status] [--fetch] [--json]
    homm3 ripple export [--push] [--fetch]
    homm3 ripple merge BRANCH [--push] [--fetch]
    homm3 ripple mirror BRANCH [--apply] [--fetch]

Reconstruct the original on decomp. Modernize the C++ on engine while keeping
Complete behavior. Use new-world for large refactors and cross-platform
support while preserving the original gameplay.
config/branches.toml describes how changes travel downstream:

* export (decomp -> source): `homm3 clean --publish` adds a generated commit
  on top of the source branch, recording the decomp commit as
  `Source-Commit:`; a fresh clone of it must pass the edge's checks;
* merge (source -> engine -> new-world): each branch merges its immediate
  upstream, keeps its own version of the edge's `own` files and runs its own
  checks. Only the export requires exact bytes;
* mirror (no branch now): cherry-picks of the upstream commits that touch what
  the two share, each marked `(from Complete <hash>)`; the edge's path rules
  say what is shared;
* none (decomp -- SoD, Loki): reported, never acted on.

`status` prints one line per edge: whether the downstream branch has
everything from upstream, and what it lacks. Each branch is compared on the
newer of its local and `origin` tips, and the branch table says where the two
differ. Exit 0 when everything is level, 1 when something is behind or not
pushed, 2 on an error.

The other commands do one edge's step in a checkout under build/ripple/ and
print what they did. A conflict, a failed check or a commit that needs a
partial pick stops them (exit 1) with the checkout left in place; a refusal
exits 2. Pushes are plain fast-forwards, never forced, and only after the
edge's checks passed in the same run.
"""
from __future__ import annotations

import argparse
import datetime
import hashlib
import json
import os
from dataclasses import dataclass, field
from pathlib import Path
import re
import shlex
import shutil
import subprocess
import sys
import tomllib

CONFIG = "config/branches.toml"
KINDS = ("export", "merge", "mirror", "none")
FROM_LINE = re.compile(r"^\(from Complete ([0-9a-f]{7,40})\)$", re.M)
SOURCE_COMMIT = re.compile(r"^Source-Commit: ([0-9a-f]{40})$", re.M)
TRAILER = re.compile(r"^[A-Za-z0-9-]+: \S")
SCRATCH = "build/ripple"
# Variables a check keeps; everything else (the build shell's toolchain,
# Wine prefix and compiler variables) would make it test this checkout's
# environment rather than a fresh clone's.
CHECK_ENV = ("HOME", "USER", "LOGNAME", "LANG", "LC_ALL", "TERM", "TZ", "NIX_PATH",
             "NIX_REMOTE", "NIX_SSL_CERT_FILE", "SSL_CERT_FILE", "XDG_RUNTIME_DIR",
             "XDG_CACHE_HOME", "CMAKE_BUILD_PARALLEL_LEVEL")


class RippleError(Exception):
    """A refusal or failure that stops the command before it acts (exit 2)."""


# ------------------------------------------------------------------ the graph

@dataclass(frozen=True)
class Branch:
    key: str
    ref: str | None          # None while planned
    about: str = ""

    @property
    def planned(self) -> bool:
        return self.ref is None


@dataclass(frozen=True)
class Check:
    name: str
    run: tuple[str, ...]
    needs: str | None = None
    output: str | None = None
    sha256: str | None = None


def _glob(pattern: str) -> re.Pattern:
    """`**/` any directories (or none), `**` anything, `*` and `?` within one name."""
    out, i = [], 0
    while i < len(pattern):
        if pattern.startswith("**/", i):
            out.append("(?:.*/)?")
            i += 3
        elif pattern.startswith("**", i):
            out.append(".*")
            i += 2
        elif pattern[i] == "*":
            out.append("[^/]*")
            i += 1
        elif pattern[i] == "?":
            out.append("[^/]")
            i += 1
        else:
            out.append(re.escape(pattern[i]))
            i += 1
    return re.compile("".join(out) + r"\Z")


@dataclass(frozen=True)
class PathRules:
    """What a mirror edge shares: everything but `exclude`, and under `game_only`
    only what the game uses (in the downstream tree or compiled by the game
    manifest)."""
    exclude: tuple[str, ...]
    game_only: tuple[str, ...]
    game_manifest: str

    def shared(self, path: str, downstream: frozenset, game_sources: frozenset) -> bool:
        if any(_glob(p).match(path) for p in self.exclude):
            return False
        if any(_glob(p).match(path) for p in self.game_only):
            return path in downstream or path in game_sources
        return True


@dataclass(frozen=True)
class Edge:
    up: Branch
    down: Branch
    kind: str
    checks: tuple[Check, ...] = ()
    rules: PathRules | None = None
    note: str = ""
    own: tuple[str, ...] = ()    # files a merge leaves as the downstream branch has them

    @property
    def planned(self) -> bool:
        return self.up.planned or self.down.planned

    @property
    def name(self) -> str:
        return f"{self.up.key} {'--' if self.kind == 'none' else '->'} {self.down.key}"


@dataclass(frozen=True)
class Graph:
    remote: str
    branches: dict
    edges: tuple

    def branch(self, name: str) -> Branch:
        for branch in self.branches.values():
            if name in (branch.key, branch.ref):
                return branch
        raise RippleError(f"no branch {name!r} in {CONFIG} "
                          f"(known: {', '.join(b.ref or b.key for b in self.branches.values())})")

    def edge_into(self, name: str, kind: str) -> Edge:
        branch = self.branch(name)
        for edge in self.edges:
            if edge.down == branch:
                if edge.kind == "none":
                    raise RippleError(f"nothing is carried to {branch.ref}"
                                      + (f" ({edge.note})" if edge.note else ""))
                if edge.kind != kind:
                    raise RippleError(f"{branch.ref or branch.key} takes its work by {edge.kind}, "
                                      f"not {kind} (`homm3 ripple {edge.kind}`)")
                if edge.planned:
                    raise RippleError(f"{edge.name} is planned; nothing to do yet")
                return edge
        raise RippleError(f"no edge into {name!r} in {CONFIG}")

    def only(self, kind: str) -> Edge:
        edges = [edge for edge in self.edges if edge.kind == kind and not edge.planned]
        if len(edges) != 1:
            raise RippleError(f"{CONFIG} has {len(edges)} {kind} edges; expected one")
        return edges[0]


def load(text: str) -> Graph:
    try:
        data = tomllib.loads(text)
    except tomllib.TOMLDecodeError as exc:
        raise RippleError(f"{CONFIG}: {exc}") from exc
    branches = {}
    for key, entry in data.get("branch", {}).items():
        ref, planned = entry.get("ref"), entry.get("planned", False)
        if (ref is None) != bool(planned):
            raise RippleError(f"{CONFIG}: branch {key} needs `ref` or `planned = true`")
        branches[key] = Branch(key, ref, entry.get("about", ""))
    edges = []
    for entry in data.get("edge", []):
        try:
            up, down = branches[entry["from"]], branches[entry["to"]]
        except KeyError as exc:
            raise RippleError(f"{CONFIG}: an edge names an unknown branch {exc}") from exc
        kind = entry.get("kind")
        if kind not in KINDS:
            raise RippleError(f"{CONFIG}: edge {up.key} -> {down.key} has kind {kind!r}; "
                              f"one of {', '.join(KINDS)}")
        checks = []
        for check in entry.get("check", []):
            if kind not in ("export", "merge"):
                raise RippleError(f"{CONFIG}: a {kind} edge has no checks")
            if ("sha256" in check) != ("output" in check):
                raise RippleError(f"{CONFIG}: check {check.get('name')!r}: `sha256` and "
                                  "`output` go together")
            checks.append(Check(check["name"], tuple(check["run"]), check.get("needs"),
                                check.get("output"), check.get("sha256")))
        rules = None
        if kind == "mirror":
            rules = PathRules(tuple(entry.get("exclude", ())), tuple(entry.get("game_only", ())),
                              entry.get("game_manifest", "config/units.toml"))
        elif "exclude" in entry or "game_only" in entry:
            raise RippleError(f"{CONFIG}: path rules belong to a mirror edge, not {kind}")
        if "own" in entry and kind != "merge":
            raise RippleError(f"{CONFIG}: `own` belongs to a merge edge, not {kind}")
        edges.append(Edge(up, down, kind, tuple(checks), rules, entry.get("note", ""),
                          tuple(entry.get("own", ()))))
    return Graph(data.get("remote", "origin"), branches, tuple(edges))


def load_file(root: Path) -> Graph:
    path = root / CONFIG
    if not path.is_file():
        raise RippleError(f"{path} is missing")
    return load(path.read_text())


# ------------------------------------------------------------------ git

class Git:
    def __init__(self, root: Path):
        self.root = Path(root)

    def run(self, *argv: str, cwd: Path | None = None, check: bool = True,
            input: str | None = None) -> subprocess.CompletedProcess:
        done = subprocess.run(("git", *argv), cwd=cwd or self.root, text=True, input=input,
                              capture_output=True)
        if check and done.returncode:
            raise RippleError(f"git {' '.join(argv)} failed: "
                              f"{(done.stderr or done.stdout).strip()}")
        return done

    def out(self, *argv: str, cwd: Path | None = None) -> str:
        return self.run(*argv, cwd=cwd).stdout.strip()

    def commit(self, ref: str) -> str | None:
        done = self.run("rev-parse", "--verify", "-q", f"{ref}^{{commit}}", check=False)
        return done.stdout.strip() or None

    def is_ancestor(self, ancestor: str, descendant: str) -> bool:
        return self.run("merge-base", "--is-ancestor", ancestor, descendant,
                        check=False).returncode == 0

    def merge_base(self, a: str, b: str) -> str | None:
        return self.run("merge-base", a, b, check=False).stdout.strip() or None

    def count(self, *revs: str) -> int:
        return int(self.out("rev-list", "--count", *revs))

    def subject(self, commit: str) -> str:
        return self.out("log", "-1", "--format=%s", commit)

    def checked_out(self, ref: str) -> Path | None:
        current = None
        for line in self.out("worktree", "list", "--porcelain").splitlines():
            if line.startswith("worktree "):
                current = Path(line.split(" ", 1)[1])
            elif line == f"branch refs/heads/{ref}":
                return current
        return None

    def common_dir(self) -> Path:
        return Path(self.out("rev-parse", "--path-format=absolute", "--git-common-dir"))


def short(commit: str | None) -> str:
    return commit[:9] if commit else "-"


def fetch(git: Git, graph: Graph, branches) -> None:
    """Update the remote-tracking refs of `branches` that exist on the remote."""
    refs = [b.ref for b in branches if not b.planned]
    listed = git.run("ls-remote", "--heads", graph.remote, *refs, check=False)
    if listed.returncode:
        raise RippleError(f"git ls-remote {graph.remote} failed: {listed.stderr.strip()}")
    present = {line.split("\t", 1)[1].removeprefix("refs/heads/")
               for line in listed.stdout.splitlines() if "\t" in line}
    spec = [f"+refs/heads/{ref}:refs/remotes/{graph.remote}/{ref}" for ref in refs
            if ref in present]
    if not spec:
        return
    done = git.run("fetch", "-q", graph.remote, *spec, check=False)
    if done.returncode:
        raise RippleError(f"git fetch {graph.remote} failed: {done.stderr.strip()}")


@dataclass(frozen=True)
class Tip:
    """A branch's local and remote-tracking commits."""
    branch: Branch
    local: str | None
    remote: str | None
    ahead: int = 0               # local commits the remote lacks
    behind: int = 0              # remote commits the local lacks

    @property
    def commit(self) -> str | None:
        """The newer side when one contains the other; local when they diverged."""
        if self.local is None or self.remote is None:
            return self.local or self.remote
        return self.remote if self.ahead == 0 else self.local

    @property
    def unpushed(self) -> bool:
        return self.local is not None and (self.remote is None or self.ahead > 0)

    def relation(self) -> str:
        if self.local is None and self.remote is None:
            return "missing"
        if self.local is None:
            return "origin only"
        if self.remote is None:
            return "local only (not pushed)"
        if self.ahead == self.behind == 0:
            return "level with origin"
        if self.behind == 0:
            return f"local {self.ahead} ahead of origin (not pushed)"
        if self.ahead == 0:
            return f"local {self.behind} behind origin"
        return f"local and origin diverged ({self.ahead} ahead, {self.behind} behind)"


def tip(git: Git, graph: Graph, branch: Branch) -> Tip:
    local = git.commit(f"refs/heads/{branch.ref}")
    remote = git.commit(f"refs/remotes/{graph.remote}/{branch.ref}")
    if local and remote and local != remote:
        return Tip(branch, local, remote, git.count(local, f"^{remote}"),
                   git.count(remote, f"^{local}"))
    return Tip(branch, local, remote)


# ------------------------------------------------------------------ status

@dataclass
class EdgeStatus:
    edge: Edge
    state: str                   # level, behind, planned, reported
    summary: str
    detail: list = field(default_factory=list)
    data: dict = field(default_factory=dict)


def recorded_source(git: Git, commit: str) -> str | None:
    found = SOURCE_COMMIT.findall(git.out("log", "-1", "--format=%B", commit))
    return found[-1] if found else None


def export_status(git: Git, edge: Edge, up: str, down: Tip) -> EdgeStatus:
    def describe(commit: str) -> tuple[bool, str, dict]:
        recorded = recorded_source(git, commit)
        data = {"source": commit, "records": recorded}
        name = f"{edge.down.key} {short(commit)}"
        if recorded is None:
            return False, f"{name} records no Source-Commit (not generated)", data
        if recorded == up:
            return True, f"{name} records {edge.up.key} {short(up)}, the tip", data
        if git.commit(recorded) and git.is_ancestor(recorded, up):
            data["behind"] = git.count(up, f"^{recorded}")
            return False, (f"{name} records {edge.up.key} {short(recorded)}; "
                           f"{edge.up.key} {short(up)} has {data['behind']} commit(s) "
                           "since"), data
        return False, f"{name} records {short(recorded)}, which is not on {edge.up.ref}", data

    if down.commit is None:
        return EdgeStatus(edge, "behind", f"{edge.down.ref} does not exist yet")
    level, summary, data = describe(down.commit)
    result = EdgeStatus(edge, "level" if level else "behind", summary, data=data)
    if down.remote and down.remote != down.commit:
        _, remote, data = describe(down.remote)
        result.detail.append(f"pushed: {remote}")
        result.data["origin"] = data
    return result


def merge_status(git: Git, edge: Edge, up: str, down: Tip) -> EdgeStatus:
    if down.commit is None:
        return EdgeStatus(edge, "behind", f"{edge.down.ref} does not exist yet")
    head = down.commit
    data = {"upstream": up, "downstream": head}
    if git.is_ancestor(up, head):
        return EdgeStatus(edge, "level", f"{edge.down.key} {short(head)} contains "
                                         f"{edge.up.key} {short(up)}", data=data)
    missing = git.count(up, f"^{head}")
    data["missing"] = missing
    if git.merge_base(up, head) is None:
        data["unrelated"] = True
        return EdgeStatus(edge, "behind", f"{edge.down.key} {short(head)} shares no history "
                                          f"with {edge.up.key}; {missing} {edge.up.key} "
                                          f"commit(s) not merged", data=data)
    return EdgeStatus(edge, "behind", f"{edge.down.key} {short(head)} lacks {edge.up.key} "
                                      f"{short(up)}: {missing} {edge.up.key} commit(s) not "
                                      "merged", data=data)


@dataclass(frozen=True)
class Pick:
    commit: str
    subject: str
    kind: str                   # whole, part, none, merge
    shared: tuple = ()
    excluded: tuple = ()


@dataclass
class Worklist:
    last: str | None            # the newest upstream commit carried
    picks: list                 # oldest first

    def of(self, kind: str) -> list:
        return [pick for pick in self.picks if pick.kind == kind]

    @property
    def level(self) -> bool:
        return not any(pick.kind != "none" for pick in self.picks)


def game_sources(git: Git, commit: str, manifest: str) -> frozenset:
    done = git.run("show", f"{commit}:{manifest}", check=False)
    if done.returncode:
        return frozenset()
    data = tomllib.loads(done.stdout)
    return frozenset(unit["source"] for unit in data.get("unit", []) if "source" in unit)


def worklist(git: Git, edge: Edge, up: str, down: str) -> Worklist:
    """The upstream commits after the newest one carried, each classified by
    the edge's path rules."""
    rules = edge.rules
    carried, subjects = set(), set()
    for message in git.out("log", "-z", "--format=%B", down, f"^{up}").split("\0"):
        found = FROM_LINE.findall(message)
        for name in found:
            commit = git.commit(name)
            if commit:
                carried.add(commit)
        if not found and message.strip():
            subjects.add(message.strip().split("\n", 1)[0])
    order = git.out("rev-list", "--topo-order", up, f"^{down}").split()
    last = next((commit for commit in order if commit in carried), None)
    limit = [up, f"^{down}"] + ([f"^{last}"] if last else [])
    # Carried before the from lines: the same patch, or a downstream commit
    # without a from line under the same subject.
    equivalent = {line[2:] for line in git.out(
        "log", "--cherry-mark", "--right-only", "--no-merges", "--format=%m %H",
        f"{down}...{up}", *([f"^{last}"] if last else [])).splitlines() if line.startswith("=")}
    merges = set(git.out("rev-list", "--merges", *limit).split())
    downstream = frozenset(git.out("ls-tree", "-r", "--name-only", down).splitlines())
    sources = game_sources(git, up, rules.game_manifest)
    picks = []
    for commit in git.out("rev-list", "--reverse", "--topo-order", *limit).split():
        if commit in carried or commit in equivalent:
            continue
        subject = git.subject(commit)
        if subject in subjects and commit not in merges:
            continue
        if commit in merges:
            # Only a merge's own changes (its conflict resolutions) need carrying;
            # the commits it merged are listed themselves.
            files = git.out("diff-tree", "--cc", "--no-commit-id", "--name-only", "-r",
                            commit).splitlines()
            if not files:
                continue
        else:
            files = git.out("diff-tree", "--no-commit-id", "--no-renames", "--name-only",
                            "-r", "--root", commit).splitlines()
        shared = tuple(f for f in files if rules.shared(f, downstream, sources))
        excluded = tuple(f for f in files if f not in shared)
        if not shared:
            kind = "none"
        elif commit in merges:
            kind = "merge"
        else:
            kind = "part" if excluded else "whole"
        picks.append(Pick(commit, subject, kind, shared, excluded))
    return Worklist(last, picks)


def mirror_status(git: Git, edge: Edge, up: str, down: Tip) -> EdgeStatus:
    if down.commit is None:
        return EdgeStatus(edge, "behind", f"{edge.down.ref} does not exist yet")
    work = worklist(git, edge, up, down.commit)
    counts = {kind: len(work.of(kind)) for kind in ("whole", "part", "none", "merge")}
    last = (f"last carried {short(work.last)}" if work.last
            else "no `(from Complete X)` line yet")
    summary = (f"{last}; after it {counts['whole']} to carry whole, {counts['part']} in part, "
               f"{counts['none']} not to carry")
    if counts["merge"]:
        summary += f", {counts['merge']} merge(s) with their own changes"
    result = EdgeStatus(edge, "level" if work.level else "behind", summary)
    for kind, label in (("whole", "whole"), ("part", "in part"), ("merge", "merge"),
                        ("none", "not")):
        picks = work.of(kind)
        if picks:
            result.detail.append(f"{label}: " + " ".join(short(p.commit) for p in picks))
    result.data = {"last_carried": work.last,
                   "picks": [{"commit": p.commit, "subject": p.subject, "kind": p.kind,
                              "shared": list(p.shared), "excluded": list(p.excluded)}
                             for p in work.picks]}
    return result


def none_status(git: Git, edge: Edge, up: str, down: Tip) -> EdgeStatus:
    if down.commit is None:
        return EdgeStatus(edge, "reported", f"{edge.down.ref} does not exist")
    base = git.merge_base(up, down.commit)
    data = {"downstream": down.commit, "merge_base": base}
    if base is None:
        return EdgeStatus(edge, "reported", f"{edge.down.key} {short(down.commit)} shares no "
                                            f"history with {edge.up.key}",
                          [edge.note or "not acted on"], data=data)
    since = git.count(up, f"^{base}")
    date = git.out("log", "-1", "--format=%as", base)
    data["upstream_since"] = since
    return EdgeStatus(edge, "reported",
                      f"{edge.down.key} {short(down.commit)} last shared {edge.up.key} at "
                      f"{short(base)} ({date}); {edge.up.key} has {since} commit(s) since",
                      [edge.note or "not acted on"], data=data)


STATUS = {"export": export_status, "merge": merge_status, "mirror": mirror_status,
          "none": none_status}


def collect(git: Git, graph: Graph) -> tuple[list, list]:
    tips = {key: tip(git, graph, branch) for key, branch in graph.branches.items()
            if not branch.planned}
    edges = []
    for edge in graph.edges:
        if edge.planned:
            edges.append(EdgeStatus(edge, "planned", "planned"))
            continue
        up = tips[edge.up.key].commit
        if up is None:
            edges.append(EdgeStatus(edge, "missing", f"{edge.up.ref} exists neither locally "
                                                     f"nor on {graph.remote}"))
            continue
        edges.append(STATUS[edge.kind](git, edge, up, tips[edge.down.key]))
    return list(tips.values()), edges


def render(graph: Graph, tips: list, edges: list) -> list[str]:
    lines = ["branches"]
    key_width = max(len(t.branch.key) for t in tips)
    width = max(len(t.branch.ref) for t in tips)
    for t in tips:
        lines.append(f"  {t.branch.key:<{key_width}}  {t.branch.ref:<{width}}  {short(t.commit)}  "
                     f"{t.relation()}")
    planned = [b.key for b in graph.branches.values() if b.planned]
    if planned:
        lines.append(f"  planned: {', '.join(planned)}")
    lines.append("")
    lines.append("edges")
    edge_width = max((len(s.edge.name) for s in edges if s.state != "planned"), default=0)
    for result in edges:
        if result.state == "planned":
            continue
        state = result.state.upper() if result.state in ("behind", "missing") else result.state
        head = f"  {result.edge.name:<{edge_width}} {result.edge.kind:<7} {state:<10}"
        lines.append(f"{head}{result.summary}")
        for line in result.detail:
            lines.append(" " * len(head) + line)
    planned_edges = [s.edge.name for s in edges if s.state == "planned"]
    if planned_edges:
        lines.append(f"  planned: {', '.join(planned_edges)}")
    return lines


def status_exit(tips: list, edges: list) -> int:
    behind = any(s.state in ("behind", "missing") for s in edges)
    unpushed = any(t.unpushed for t in tips)
    return 1 if behind or unpushed else 0


def status(git: Git, graph: Graph, *, fetch_first: bool, as_json: bool, out=print) -> int:
    if fetch_first:
        fetch(git, graph, graph.branches.values())
    tips, edges = collect(git, graph)
    rc = status_exit(tips, edges)
    if as_json:
        out(json.dumps({
            "level": rc == 0,
            "branches": [{"key": t.branch.key, "ref": t.branch.ref, "about": t.branch.about,
                          "local": t.local, "origin": t.remote, "ahead": t.ahead,
                          "behind": t.behind, "relation": t.relation()} for t in tips]
                        + [{"key": b.key, "about": b.about, "planned": True}
                           for b in graph.branches.values() if b.planned],
            "edges": [{"from": s.edge.up.key, "to": s.edge.down.key, "kind": s.edge.kind,
                       "state": s.state, "summary": s.summary, **s.data} for s in edges],
        }, indent=2))
    else:
        for line in render(graph, tips, edges):
            out(line)
    return rc


# ------------------------------------------------------------------ checks

@dataclass(frozen=True)
class CheckResult:
    check: Check
    state: str                  # passed, failed, skipped
    detail: str = ""


def check_environment() -> dict:
    env = {key: os.environ[key] for key in CHECK_ENV if key in os.environ}
    env["PATH"] = os.pathsep.join(entry for entry in os.environ.get("PATH", "").split(os.pathsep)
                                  if entry and not entry.startswith("/nix/store/"))
    return env


def staged_executable(root: Path, key: str) -> str:
    """The staged pinned executable `[inputs.KEY]` of config/project.toml."""
    project = tomllib.loads((root / "config/project.toml").read_text())
    entry = project.get("inputs", {}).get(key)
    if entry is None:
        raise RippleError(f"config/project.toml has no [inputs.{key}]")
    path = root / entry["path"]
    if not path.is_file():
        raise RippleError(f"{path} is not staged (`homm3 init`)")
    digest = hashlib.sha256(path.read_bytes()).hexdigest()
    if digest != entry["sha256"]:
        raise RippleError(f"{path} is not the pinned {entry.get('name', key)} "
                          f"(SHA-256 {digest})")
    return str(path)


def expand(argument: str, root: Path) -> str:
    return re.sub(r"\{exe:([a-z0-9_-]+)\}", lambda m: staged_executable(root, m.group(1)),
                  argument)


def run_check(check: Check, tree: Path, root: Path, log) -> CheckResult:
    """Run one check in `tree` as a fresh shell would, streaming its output."""
    if check.needs and not (tree / check.needs).exists():
        return CheckResult(check, "skipped", f"{check.needs} is not in the tree")
    argv = [expand(argument, root) for argument in check.run]
    log(f"$ {' '.join(argv)}  (in {tree})")
    with subprocess.Popen(argv, cwd=tree, env=check_environment(), text=True, errors="replace",
                          stdout=subprocess.PIPE, stderr=subprocess.STDOUT) as process:
        for line in process.stdout:
            log.raw(line)
        rc = process.wait()
    if rc:
        return CheckResult(check, "failed", f"exited {rc}")
    if check.sha256:
        output = tree / check.output
        if not output.is_file():
            return CheckResult(check, "failed", f"wrote no {check.output}")
        digest = hashlib.sha256(output.read_bytes()).hexdigest()
        if digest != check.sha256:
            return CheckResult(check, "failed", f"{check.output} SHA-256 {digest}, pinned "
                                                f"{check.sha256}")
        return CheckResult(check, "passed", f"{check.output} SHA-256 {digest}")
    return CheckResult(check, "passed")


def run_checks(edge: Edge, tree: Path, root: Path, log, runner) -> bool:
    results = [runner(check, tree, root, log) for check in edge.checks]
    for result in results:
        log(f"check {result.check.name}: {result.state}"
            + (f" ({result.detail})" if result.detail else ""))
    return all(result.state != "failed" for result in results)


# ------------------------------------------------------------------ reporting

def _say(line: str) -> None:
    print(line, flush=True)     # before any child's output


class Log:
    """Lines to the terminal and, once a run directory exists, to its log."""

    def __init__(self, out=_say):
        self.out, self.stream = out, None

    def to(self, path: Path) -> None:
        path.parent.mkdir(parents=True, exist_ok=True)
        self.stream = path.open("a", buffering=1)

    def __call__(self, message: str) -> None:
        self.out(f"[ripple] {message}")
        if self.stream:
            self.stream.write(f"{datetime.datetime.now():%H:%M:%S} [ripple] {message}\n")

    def raw(self, line: str) -> None:
        sys.stdout.write(line)
        sys.stdout.flush()
        if self.stream:
            self.stream.write(line)

    def close(self) -> None:
        if self.stream:
            self.stream.close()


def _stamp() -> str:
    return datetime.datetime.now().strftime("%Y%m%d-%H%M%S")


# ------------------------------------------------------------------ pushing

def push_fast_forward(git: Git, graph: Graph, branch: Branch, log) -> None:
    """Push the local branch to the remote, only as a fast-forward."""
    fetch(git, graph, [branch])
    local = git.commit(f"refs/heads/{branch.ref}")
    remote = git.commit(f"refs/remotes/{graph.remote}/{branch.ref}")
    if local is None:
        raise RippleError(f"no local {branch.ref} to push")
    if remote == local:
        log(f"{graph.remote} {branch.ref} is already {short(local)}")
        return
    if remote and not git.is_ancestor(remote, local):
        raise RippleError(f"refusing to push {branch.ref}: {graph.remote}'s {short(remote)} is "
                          f"not an ancestor of {short(local)} (not a fast-forward)")
    done = git.run("push", "-q", graph.remote, f"refs/heads/{branch.ref}:refs/heads/{branch.ref}",
                   check=False)
    if done.returncode:
        raise RippleError(f"git push {graph.remote} {branch.ref} failed: {done.stderr.strip()}")
    log(f"pushed {branch.ref} {short(remote)}..{short(local)} to {graph.remote}")


def require_published(git: Git, graph: Graph, branch: Branch, commit: str, why: str) -> None:
    remote = git.commit(f"refs/remotes/{graph.remote}/{branch.ref}")
    if remote is None or not git.is_ancestor(commit, remote):
        raise RippleError(f"{branch.ref} {short(commit)} is not on {graph.remote} yet; {why}")


# ------------------------------------------------------------------ export

def generate_and_publish(root: Path, out: Path, branch: str, log) -> None:
    """`homm3 clean --out OUT --publish BRANCH` in this checkout."""
    log(f"$ homm3 clean --out {out} --publish {branch}")
    done = subprocess.run([sys.executable, "-m", "homm3.clean", "--out", str(out),
                           "--publish", branch], cwd=root)
    if done.returncode:
        raise RippleError(f"homm3 clean exited {done.returncode}")


def catch_up(git: Git, graph: Graph, branch: Branch, log) -> str | None:
    """The local `branch`, first brought up to the remote's when it is missing
    or behind, so that a generated commit always lands on the published ones."""
    holder = git.checked_out(branch.ref)
    if holder is not None:
        raise RippleError(f"{branch.ref} is checked out at {holder}; switch that checkout to "
                          "another branch first")
    ref, tracking = f"refs/heads/{branch.ref}", f"refs/remotes/{graph.remote}/{branch.ref}"
    local, remote = git.commit(ref), git.commit(tracking)
    if local is None and remote is None:
        fetch(git, graph, [branch])     # a clone of one branch tracks no other
        remote = git.commit(tracking)
    if remote is None or local == remote or (local and git.is_ancestor(remote, local)):
        return local
    if local and not git.is_ancestor(local, remote):
        raise RippleError(f"local {branch.ref} {short(local)} and {graph.remote}'s "
                          f"{short(remote)} diverged; the export would not be a fast-forward")
    git.run("update-ref", ref, remote, local or "")
    log(f"local {branch.ref} is {graph.remote}'s {short(remote)} (was {short(local)})")
    return remote


def export(root: Path, graph: Graph, *, push: bool, fetch_first: bool, log,
           generate=generate_and_publish, runner=run_check) -> int:
    edge = graph.only("export")
    git = Git(root)
    current = git.run("symbolic-ref", "-q", "--short", "HEAD", check=False).stdout.strip()
    if current != edge.up.ref:
        raise RippleError(f"export runs in a checkout of {edge.up.ref}; this one is on "
                          f"{current or 'a detached HEAD'}")
    if git.out("status", "--porcelain"):
        raise RippleError("refusing to export from a dirty checkout (commit or remove the "
                          "changes first)")
    head = git.commit("HEAD")
    target = f"refs/heads/{edge.down.ref}"
    if push or fetch_first:
        fetch(git, graph, [edge.up, edge.down])
    if push:
        require_published(git, graph, edge.up, head, f"push {edge.up.ref} first")
    before = catch_up(git, graph, edge.down, log)
    run_dir = root / SCRATCH / f"export-{_stamp()}"
    log.to(run_dir.with_suffix(".log"))
    generate(root, run_dir / "tree", edge.down.ref, log)
    after = git.commit(target)
    if after is None:
        raise RippleError(f"the export left no {edge.down.ref}")
    if recorded_source(git, after) != head:
        raise RippleError(f"{edge.down.ref} {short(after)} does not record {short(head)}")
    log(f"{edge.down.ref} is {short(after)}" + (" (unchanged)" if after == before else
                                                f" (was {short(before)})"))
    clone = run_dir / "clone"
    git.run("clone", "-q", "--depth", "1", "--single-branch", "--branch", edge.down.ref,
            f"file://{git.common_dir()}", str(clone))
    if not run_checks(edge, clone, root, log, runner):
        if after != before:
            if before:
                git.run("update-ref", target, before, after)
            else:
                git.run("update-ref", "-d", target, after)
            log(f"put {edge.down.ref} back at {short(before)}; the failed export "
                f"{short(after)} is checked out in {clone}")
        log(f"FAILED: {edge.name} export of {short(head)}; log {run_dir.with_suffix('.log')}")
        return 1
    shutil.rmtree(run_dir)
    log(f"{edge.down.ref} {short(after)} passed its checks (export of {edge.up.key} "
        f"{short(head)})")
    if push:
        push_fast_forward(git, graph, edge.down, log)
    else:
        log("local only; `homm3 ripple export --push` pushes it")
    return 0


# ------------------------------------------------------------------ worktrees

def operation_in_progress(git: Git, tree: Path) -> str | None:
    for name, what in (("MERGE_HEAD", "a merge"), ("CHERRY_PICK_HEAD", "a cherry-pick"),
                       ("rebase-merge", "a rebase"), ("rebase-apply", "a rebase or am")):
        if Path(git.out("rev-parse", "--path-format=absolute", "--git-path", name,
                        cwd=tree)).exists():
            return what
    return None


def downstream_checkout(git: Git, graph: Graph, branch: Branch, path: Path, log) -> Path:
    """`path`, a worktree with the local `branch` checked out and not behind the
    remote: created (and the local branch from the remote's when missing), or
    reused when an earlier run left it there clean."""
    holder = git.checked_out(branch.ref)
    if holder is not None and holder.resolve() != path.resolve():
        raise RippleError(f"{branch.ref} is checked out at {holder}; switch that checkout to "
                          "another branch first")
    local = git.commit(f"refs/heads/{branch.ref}")
    remote = git.commit(f"refs/remotes/{graph.remote}/{branch.ref}")
    if holder is not None:
        busy = operation_in_progress(git, path)
        if busy:
            raise RippleError(f"{path} is in the middle of {busy}: finish or abort it there, "
                              "then run this again")
        if git.out("status", "--porcelain", cwd=path):
            raise RippleError(f"{path} has uncommitted changes: commit or discard them there")
        log(f"reusing {path}")
    else:
        if path.exists():
            raise RippleError(f"{path} exists but is not a worktree of {branch.ref}; remove it")
        path.parent.mkdir(parents=True, exist_ok=True)
        if local is None:
            if remote is None:
                raise RippleError(f"{branch.ref} exists neither locally nor on {graph.remote}")
            git.run("worktree", "add", "-q", "-b", branch.ref, str(path),
                    f"refs/remotes/{graph.remote}/{branch.ref}")
            log(f"created local {branch.ref} from {graph.remote} at {short(remote)}")
        else:
            git.run("worktree", "add", "-q", str(path), branch.ref)
        log(f"checked out {branch.ref} in {path}")
    head = git.commit(f"refs/heads/{branch.ref}")
    if remote and not git.is_ancestor(remote, head):
        if not git.is_ancestor(head, remote):
            raise RippleError(f"local {branch.ref} {short(head)} and {graph.remote}'s "
                              f"{short(remote)} diverged; reconcile them first")
        git.run("merge", "-q", "--ff-only", remote, cwd=path)
        log(f"fast-forwarded local {branch.ref} to {graph.remote}'s {short(remote)}")
    return path


def remove_checkout(git: Git, path: Path, log) -> None:
    git.run("worktree", "remove", str(path))
    log(f"removed {path}")


def conflicted(git: Git, tree: Path) -> list[str]:
    return git.out("diff", "--name-only", "--diff-filter=U", cwd=tree).splitlines()


def keep_own(git: Git, edge: Edge, up: str, tree: Path, log) -> None:
    """Undo what an unfinished merge did to the files in `edge.own`. Git can also
    merge such a file without a conflict, and then it has parts of both."""
    for path in edge.own:
        if git.run("cat-file", "-e", f"HEAD:{path}", cwd=tree, check=False).returncode:
            continue
        changed = git.out("diff", "--name-only", f"HEAD...{up}", "--", path, cwd=tree)
        git.run("checkout", "HEAD", "--", path, cwd=tree)
        if changed:
            log(f"{edge.down.ref} keeps its own {path}; {edge.up.ref} changed it, so look "
                "whether something applies here too")


# ------------------------------------------------------------------ merge

def merge(root: Path, graph: Graph, name: str, *, push: bool, fetch_first: bool, log,
          runner=run_check) -> int:
    edge = graph.edge_into(name, "merge")
    git = Git(root)
    if push or fetch_first:
        fetch(git, graph, [edge.up, edge.down])
    up = tip(git, graph, edge.up).commit
    if up is None:
        raise RippleError(f"{edge.up.ref} exists neither locally nor on {graph.remote}")
    if push:
        require_published(git, graph, edge.up, up, f"push {edge.up.ref} first "
                          "(ripple outward one edge at a time)")
    path = root / SCRATCH / f"merge-{edge.down.key}"
    log.to(root / SCRATCH / f"merge-{edge.down.key}-{_stamp()}.log")
    tree = downstream_checkout(git, graph, edge.down, path, log)
    head = git.commit(f"refs/heads/{edge.down.ref}")
    if git.is_ancestor(up, head):
        log(f"{edge.down.ref} {short(head)} already contains {edge.up.ref} {short(up)}")
    else:
        if git.merge_base(up, head) is None:
            raise RippleError(f"{edge.down.ref} {short(head)} shares no history with "
                              f"{edge.up.ref}; it has to be started from {edge.up.ref} once "
                              f"(by hand) before it can merge it. {path} is left checked out")
        recorded = recorded_source(git, up)
        message = (f"Merge {edge.up.ref} {short(up)} into {edge.down.ref}"
                   + (f"\n\nThe export of decomp {short(recorded)}." if recorded else ""))
        done = git.run("merge", "--no-ff", "--no-commit", "-m", message, up, cwd=tree,
                       check=False)
        if done.returncode and not conflicted(git, tree):
            raise RippleError(f"git merge failed in {tree}: "
                              f"{(done.stderr or done.stdout).strip()}")
        keep_own(git, edge, up, tree, log)
        files = conflicted(git, tree)
        if files:
            log(f"STOPPED: merging {edge.up.ref} {short(up)} into {edge.down.ref} conflicts "
                f"in {len(files)} file(s):")
            for path_name in files:
                log(f"  {path_name}")
            log(f"resolve them in {tree} and `git commit` there, then run "
                f"`homm3 ripple merge {edge.down.ref}` again for the check")
            return 1
        # `strip` drops Git's comment that lists the own files it saw a conflict in.
        git.run("commit", "-q", "--no-edit", "--cleanup=strip", cwd=tree)
        head = git.commit(f"refs/heads/{edge.down.ref}")
        log(f"merged {edge.up.ref} {short(up)} into {edge.down.ref}: {short(head)}")
    if not run_checks(edge, tree, root, log, runner):
        log(f"FAILED: {edge.down.ref} {short(head)} did not pass its checks; it is local, "
            f"checked out in {tree}")
        return 1
    remove_checkout(git, tree, log)
    if push:
        push_fast_forward(git, graph, edge.down, log)
    else:
        log(f"local {edge.down.ref} is {short(head)}; `homm3 ripple merge {edge.down.ref} "
            "--push` pushes it")
    return 0


# ------------------------------------------------------------------ mirror

def carried_message(git: Git, commit: str) -> str:
    """The commit's message with `(from Complete <hash>)` before its trailers."""
    paragraphs = git.out("log", "-1", "--format=%B", commit).split("\n\n")
    line = f"(from Complete {short(commit)})"
    last = paragraphs[-1].splitlines()
    if len(paragraphs) > 1 and last and all(TRAILER.match(item) for item in last):
        paragraphs.insert(len(paragraphs) - 1, line)
    else:
        paragraphs.append(line)
    return "\n\n".join(paragraphs) + "\n"


def print_worklist(edge: Edge, work: Worklist, git: Git, log) -> None:
    log(f"{edge.name}: " + (f"last carried {short(work.last)} {git.subject(work.last)}"
                            if work.last else "nothing carried yet"))
    labels = {"whole": "carry whole", "part": "carry in part", "merge": "merge, carry its "
              "own changes by hand", "none": "not to carry"}
    for kind in ("whole", "part", "merge", "none"):
        picks = work.of(kind)
        if not picks:
            continue
        log(f"{labels[kind]} ({len(picks)}):")
        for pick in picks:
            log(f"  {short(pick.commit)} {pick.subject}")
            if kind in ("part", "merge"):
                log(f"      leaves out: {', '.join(pick.excluded)}" if pick.excluded else
                    f"      own changes: {', '.join(pick.shared)}")
    if work.level:
        log(f"{edge.down.ref} has every shared commit")


def mirror(root: Path, graph: Graph, name: str, *, apply: bool, fetch_first: bool, log) -> int:
    edge = graph.edge_into(name, "mirror")
    git = Git(root)
    if fetch_first:
        fetch(git, graph, [edge.up, edge.down])
    up = tip(git, graph, edge.up).commit
    down = tip(git, graph, edge.down)
    if up is None or down.commit is None:
        raise RippleError(f"{edge.up.ref} or {edge.down.ref} does not exist")
    work = worklist(git, edge, up, down.commit)
    print_worklist(edge, work, git, log)
    if not apply:
        return 0 if work.level else 1
    if work.level:
        return 0
    path = root / SCRATCH / f"mirror-{edge.down.key}"
    log.to(root / SCRATCH / f"mirror-{edge.down.key}-{_stamp()}.log")
    tree = downstream_checkout(git, graph, edge.down, path, log)
    head = git.commit(f"refs/heads/{edge.down.ref}")
    if head != down.commit:
        work = worklist(git, edge, up, head)
    carried = 0
    for pick in work.picks:
        if pick.kind == "none":
            continue
        if pick.kind in ("part", "merge"):
            log(f"STOPPED at {short(pick.commit)} {pick.subject}: "
                + ("it needs a partial pick" if pick.kind == "part" else
                   "a merge whose own changes need carrying by hand"))
            if pick.kind == "part":
                patch = Path(git.out("rev-parse", "--path-format=absolute", "--git-path",
                                     f"ripple-{short(pick.commit)}.patch", cwd=tree))
                message = patch.with_suffix(".msg")
                patch.write_text(git.run("diff", "--binary", f"{pick.commit}^", pick.commit,
                                         "--", *pick.shared).stdout)
                message.write_text(carried_message(git, pick.commit))
                author = git.out("log", "-1", "--format=%an <%ae>", pick.commit)
                date = git.out("log", "-1", "--format=%aD", pick.commit)
                log(f"  shared:     {', '.join(pick.shared)}")
                log(f"  leaves out: {', '.join(pick.excluded)}")
                log(f"  review the shared part, then in {tree}:")
                log(f"    git apply --index --3way {shlex.quote(str(patch))}")
                log(f"    git commit --author={shlex.quote(author)} --date={shlex.quote(date)} "
                    f"-F {shlex.quote(str(message))}")
            else:
                log(f"  inspect `git show --cc {short(pick.commit)}` for "
                    f"{', '.join(pick.shared)} and commit the resolution in {tree}")
            log(f"  then run `homm3 ripple mirror {edge.down.ref} --apply` again")
            log(f"carried {carried} commit(s); {edge.down.ref} is "
                f"{short(git.commit('refs/heads/' + edge.down.ref))} (local)")
            return 1
        done = git.run("cherry-pick", pick.commit, cwd=tree, check=False)
        if done.returncode:
            files = conflicted(git, tree)
            busy = operation_in_progress(git, tree)
            if not files and busy is None:
                raise RippleError(f"cherry-pick of {short(pick.commit)} failed in {tree}: "
                                  f"{(done.stderr or done.stdout).strip()}")
            merge_msg = Path(git.out("rev-parse", "--path-format=absolute", "--git-path",
                                     "MERGE_MSG", cwd=tree))
            merge_msg.write_text(carried_message(git, pick.commit))
            if not files:
                log(f"STOPPED at {short(pick.commit)} {pick.subject}: its changes are already "
                    f"on {edge.down.ref} (the pick is empty)")
                log(f"  `git commit --allow-empty --no-edit` in {tree} records it as carried "
                    "(the message has its from line); then run "
                    f"`homm3 ripple mirror {edge.down.ref} --apply` again")
                log(f"carried {carried} commit(s) before it")
                return 1
            log(f"STOPPED at {short(pick.commit)} {pick.subject}: it conflicts in "
                f"{len(files)} file(s):")
            for path_name in files:
                log(f"  {path_name}")
            log(f"  resolve them in {tree} (version-specific hunks: "
                "docs/versions/sod-3.1-chs.md), `git cherry-pick --continue` there (the "
                "message has its from line), then run "
                f"`homm3 ripple mirror {edge.down.ref} --apply` again")
            log(f"carried {carried} commit(s) before it")
            return 1
        git.run("commit", "-q", "--amend", "-F", "-", cwd=tree,
                input=carried_message(git, pick.commit))
        carried += 1
        log(f"carried {short(pick.commit)} as "
            f"{short(git.commit('refs/heads/' + edge.down.ref))} {pick.subject}")
    remove_checkout(git, tree, log)
    log(f"carried {carried} commit(s); local {edge.down.ref} is "
        f"{short(git.commit('refs/heads/' + edge.down.ref))}, not pushed")
    return 0


# ------------------------------------------------------------------ entry

def main(argv=None, root: Path | None = None) -> int:
    argv = list(sys.argv[1:] if argv is None else argv)
    if not argv or argv[0].startswith("-") and argv[0] not in ("-h", "--help"):
        argv.insert(0, "status")
    parser = argparse.ArgumentParser(prog="homm3 ripple", description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = parser.add_subparsers(dest="command", required=True)
    p = sub.add_parser("status", help="what each downstream branch lacks (exit 1 when behind)")
    p.add_argument("--fetch", action="store_true", help="fetch the branches first")
    p.add_argument("--json", action="store_true")
    p = sub.add_parser("export", help="generate source from this decomp checkout and check it")
    p.add_argument("--push", action="store_true", help="push source (fast-forward only)")
    p.add_argument("--fetch", action="store_true")
    p = sub.add_parser("merge", help="merge an edge's upstream tip into BRANCH and check it")
    p.add_argument("branch", help="engine to merge source, new-world to merge engine")
    p.add_argument("--push", action="store_true", help="push BRANCH (fast-forward only)")
    p.add_argument("--fetch", action="store_true")
    p = sub.add_parser("mirror", help="the commits to cherry-pick into BRANCH; --apply picks")
    p.add_argument("branch")
    p.add_argument("--apply", action="store_true",
                   help="cherry-pick the whole commits, stopping at a conflict or partial pick")
    p.add_argument("--fetch", action="store_true")
    args = parser.parse_args(argv)
    if root is None:
        from homm3.core import common
        root = common.HOMM3_DIR
    root = Path(root).resolve()
    log = Log()
    try:
        graph = load_file(root)
        if args.command == "status":
            return status(Git(root), graph, fetch_first=args.fetch, as_json=args.json)
        if args.command == "export":
            return export(root, graph, push=args.push, fetch_first=args.fetch, log=log)
        if args.command == "merge":
            return merge(root, graph, args.branch, push=args.push, fetch_first=args.fetch,
                         log=log)
        return mirror(root, graph, args.branch, apply=args.apply, fetch_first=args.fetch,
                      log=log)
    except RippleError as exc:
        print(f"[ripple] ERROR: {exc}", file=sys.stderr)
        return 2
    finally:
        log.close()


if __name__ == "__main__":
    sys.exit(main())
