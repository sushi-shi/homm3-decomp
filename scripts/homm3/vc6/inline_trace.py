"""Read live C2 inline budgets, gated by an identical captured-IL replay.

C1 can change anonymous-namespace identifiers and BSS order between runs.
Both C2 invocations therefore consume the SAME four captured streams. The
complete objects must agree outside their timestamps, and the selected
function's bytes must reproduce the object the caller is diagnosing.
"""
from __future__ import annotations

import contextlib
import hashlib
import json
from pathlib import Path
import re
import sys

from homm3.build.canonicalize_data_symbols import CoffObject, FUNCTION_TYPE
from homm3.core import cc_wrap
from homm3.vc6 import _common, _toolchain
from homm3.vc6.shim import build

_ROOT = re.compile(r"^# inline ROOT (\d+) sym=([0-9a-f]+) cb=(-?\d+) "
                   r"handle=([0-9a-f]+) flags=([0-9a-f]+) name=(.+)$")
_SITE = re.compile(r"^# inline SITE (\d+) depth=(\d+) budget=(-?\d+) "
                   r"remaining=(\d+) sym=([0-9a-f]+) cb=(-?\d+) "
                   r"handle=([0-9a-f]+) flags=([0-9a-f]+) name=(.+)$")


def trace_root() -> Path:
    """The selected image's trace directory: images share sources (the
    editor compiles src/Editor/rmg.cpp too), so each keeps its own captures."""
    from homm3.core import images
    image = images.selected(_common.REPO)
    root = _common.REPO / "build/vc6/inline-trace"
    return root if image == images.DEFAULT_IMAGE else root / image


def parse_trace(text: str, symbol: str) -> dict:
    if any(line.startswith(("sym ", "main ", "site ")) for line in text.splitlines()):
        return _parse_overlay_trace(text, symbol)
    caller = None
    sites = []
    for line in text.splitlines():
        root = _ROOT.fullmatch(line)
        if root:
            if caller is not None or root[6] != symbol:
                raise ValueError("trace does not identify exactly one selected function")
            cb = int(root[3])
            caller = dict(id=int(root[1]), symbol=root[6], cb=cb,
                          initial_budget=min(35000, max(1000, 2 * cb)),
                          handle=int(root[4], 16), flags=int(root[5], 16))
            continue
        site = _SITE.fullmatch(line)
        if site:
            if caller is None or int(site[1]) != caller["id"]:
                raise ValueError("inline site has no matching caller")
            depth, budget, remaining, cb = map(int, (site[2], site[3], site[4], site[6]))
            if depth < 1 or remaining < 1:
                raise ValueError("invalid inline depth or remaining-site count")
            sites.append(dict(depth=depth, budget=budget, remaining=remaining,
                              cb=cb, symbol=site[9], handle=int(site[7], 16),
                              flags=int(site[8], 16),
                              budget_allows=cb <= 40 or budget >= cb))
        elif line.startswith("# inline"):
            raise ValueError(f"unreadable inline trace record: {line}")
    if caller is None:
        raise ValueError(f"C2 did not trace {symbol}")
    return dict(caller=caller, sites=sites)


def _parse_overlay_trace(text: str, symbol: str) -> dict:
    """Consume the canonical shim records, retaining strict root identity."""
    lines = text.splitlines()
    names = {}
    for line in lines:
        if line.startswith("sym "):
            _, address, name = line.split(" ", 2)
            names[address] = name
    caller, sites, candidates = None, [], []
    for line in lines:
        if line.startswith("main "):
            # Later shims append phase/key fields after the estimate.
            _, address, estimate, *_extra = line.split()
            if caller is not None or names.get(address) != symbol:
                raise ValueError("trace does not identify exactly one selected function")
            cb = int(estimate.removeprefix("cb="))
            caller = dict(id=address, symbol=symbol, cb=cb,
                          initial_budget=min(35000, max(1000, 2 * cb)))
        elif line.startswith("candidate "):
            fields = dict(word.split("=", 1) for word in line.split()[1:])
            if caller is None or fields["root"] != caller["id"] or fields["callee"] not in names:
                raise ValueError("inline candidate has no matching caller or symbol")
            body_flags = int(fields["body_flags"], 16)
            callee_flags = int(fields["callee_flags"], 16)
            candidates.append(dict(symbol=names[fields["callee"]],
                                   body_flags=body_flags, callee_flags=callee_flags,
                                   state_gate_allows=bool(body_flags & 0x18000)
                                       or not bool(callee_flags & 0x300)))
        elif line.startswith("site "):
            fields = dict(word.split("=", 1) for word in line.split()[1:])
            if caller is None or fields["root"] != caller["id"]:
                raise ValueError("inline site has no matching caller")
            depth, budget, remaining, cb = (int(fields[key]) for key in
                                            ("depth", "budget", "remain", "cb"))
            if depth < 1 or remaining < 1 or fields["callee"] not in names:
                raise ValueError("invalid or unresolved inline site")
            site = dict(depth=depth, budget=budget, remaining=remaining,
                        cb=cb, symbol=names[fields["callee"]],
                        owner=names.get(fields["owner"], fields["owner"]),
                        running=int(fields["running"]),
                        budget_allows=cb <= 40 or budget >= cb)
            if "args" in fields:
                site["args_match"] = fields["args"] != "0"
                site["alternate"] = fields["alt"] != "0"
            sites.append(site)
    if caller is None:
        raise ValueError(f"C2 did not trace {symbol}")
    return dict(caller=caller, sites=sites, candidates=candidates)


def verify_identity(reference: bytes, traced: bytes) -> dict:
    if len(reference) < 20 or len(traced) < 20:
        raise ValueError("inline trace oracle received an incomplete COFF object")
    differences = build._masked_diff(reference, traced)
    if differences:
        raise ValueError(f"inline trace changed the captured-IL object: "
                         f"{len(differences)} byte differences outside its timestamp")
    masked = bytearray(reference)
    masked[4:8] = b"\0" * 4
    return dict(object_bytes=len(reference), timestamp_mask=[4, 8],
                masked_sha256=hashlib.sha256(masked).hexdigest())


def function_bytes(data: bytes, symbol: str) -> bytes:
    coff = CoffObject(data)
    matches = [s for s in coff.symbols.values()
               if s.name == symbol and s.section > 0 and s.typ == FUNCTION_TYPE]
    if len(matches) != 1:
        raise ValueError(f"expected one emitted function {symbol}, found {len(matches)}")
    sym = matches[0]
    section = coff.sections[sym.section - 1]
    end = min((s.value for s in coff.symbols.values()
               if s.section == sym.section and s.typ == FUNCTION_TYPE
               and s.value > sym.value), default=section.raw_size)
    if not section.raw_offset or not sym.value < end <= section.raw_size:
        raise ValueError(f"unreadable function extent for {symbol}")
    return data[section.raw_offset + sym.value:section.raw_offset + end]


def _replay(source: Path, flags: list[str], workdir: Path, filter_text: str) -> tuple[bytes, bytes, str]:
    """Replay one captured-IL stream through clean and tracing C2.

    Returns (reference object, traced object, trace log). Both objects come
    from the same four C1 streams; the identity gate is the caller's."""
    workdir.mkdir(parents=True, exist_ok=True)
    for subject in ("CL.EXE", "C1.DLL", "C1XX.DLL", "C2.DLL"):
        _toolchain.resolve(subject)
    build._ensure_wine_env()
    with contextlib.redirect_stdout(sys.stderr):
        build.build_overlay()
    reference, traced = workdir / "reference.obj", workdir / "traced.obj"
    compiled = workdir / "compiled.obj"
    log = workdir / "trace.log"
    log.write_text("")
    streams = build._traceCapture(source, flags, workdir)
    try:
        for instrumented, destination in ((False, reference), (True, traced)):
            extra = None
            if instrumented:
                with contextlib.redirect_stdout(sys.stderr):
                    build.compile_shim(inlineTrace=True)
                extra = {"MSVC_DIR": str(build.OVERLAY_MSVC),
                         "HOMM3_VC6_INLINE_TRACE": filter_text,
                         "HOMM3_VC6_SHIM_LOG": cc_wrap.winepath_w(log)}
            compiled.unlink(missing_ok=True)
            proc = build._traceReplay(compiled, source, flags, streams, extra)
            if proc.returncode or not compiled.is_file():
                raise ValueError("inline trace C2 replay failed:\n" + build._tail(proc))
            destination.write_bytes(compiled.read_bytes())
    finally:
        with contextlib.redirect_stdout(sys.stderr):
            build.compile_shim()
    if not log.is_file():
        raise ValueError("C2 wrote no inline trace log")
    return reference.read_bytes(), traced.read_bytes(), log.read_text(encoding="latin1")


def capture(source: Path, flags: list[str], symbol: str, expected_object: Path,
            *, workdir: Path | None = None) -> dict:
    """Trace current source with its exact profile; refuse non-identical output."""
    if not symbol or len(symbol.encode("utf-8")) >= 256:
        raise ValueError("inline trace needs a nonempty symbol under 256 bytes")
    source = source.resolve()
    expected_object = expected_object.resolve()
    if not source.is_file() or not expected_object.is_file():
        raise ValueError("inline trace requires an existing source and matching object")
    if workdir is None:
        tag = hashlib.sha256(symbol.encode()).hexdigest()[:12]
        workdir = trace_root() / source.stem / tag
    workdir = workdir.resolve()
    reference_data, traced_data, text = _replay(source, flags, workdir, symbol)
    oracle = verify_identity(reference_data, traced_data)
    body = function_bytes(reference_data, symbol)
    if body != function_bytes(expected_object.read_bytes(), symbol):
        raise ValueError("inline trace source does not reproduce the selected build object; "
                         "refresh its source/profile before using the trace")
    oracle["matching_function_bytes"] = len(body)
    oracle["matching_function_sha256"] = hashlib.sha256(body).hexdigest()
    report = parse_trace(text, symbol)
    report.update(oracle=oracle, source=str(source), flags=flags,
                  directory=str(workdir))
    (workdir / "trace.json").write_text(json.dumps(report, indent=2) + "\n")
    return report


def parse_tu_trace(text: str) -> dict:
    """Every traced root of one C2 pass, in compile order.

    The canonical shim records name their root by address; a root whose
    name repeats (two bodies with one label) keeps separate entries."""
    lines = text.splitlines()
    names = {}
    for line in lines:
        if line.startswith("sym "):
            _, address, name = line.split(" ", 2)
            names[address] = name
    roots, current = [], {}
    for line in lines:
        if line.startswith("main "):
            _, address, estimate, *_extra = line.split()
            if address not in names:
                raise ValueError(f"inline trace root {address} has no symbol record")
            cb = int(estimate.removeprefix("cb="))
            root = dict(symbol=names[address], cb=cb,
                        initial_budget=min(35000, max(1000, 2 * cb)), sites=[])
            roots.append(root)
            current[address] = root
        elif line.startswith("site "):
            fields = dict(word.split("=", 1) for word in line.split()[1:])
            root = current.get(fields["root"])
            if root is None or fields["callee"] not in names:
                raise ValueError("inline site has no traced root or callee symbol")
            depth, budget, remaining, cb = (int(fields[key]) for key in
                                            ("depth", "budget", "remain", "cb"))
            if depth < 1 or remaining < 1:
                raise ValueError("invalid inline depth or remaining-site count")
            site = dict(depth=depth, budget=budget, remaining=remaining, cb=cb,
                        symbol=names[fields["callee"]],
                        owner=names.get(fields["owner"], fields["owner"]),
                        running=int(fields["running"]),
                        budget_allows=cb <= 40 or budget >= cb)
            if "args" in fields:
                # C2 tests the argument-count gate after the budget test.
                site["args_match"] = fields["args"] != "0"
                site["alternate"] = fields["alt"] != "0"
            root["sites"].append(site)
        elif line.startswith("reject "):
            # A context rejection (0x93d62) directly follows its budget test.
            fields = dict(word.split("=", 1) for word in line.split()[1:])
            root = current.get(fields["root"])
            callee = names.get(fields["callee"])
            if root is None or not root["sites"] or root["sites"][-1]["symbol"] != callee:
                raise ValueError("inline context rejection follows no budget test of its callee")
            root["sites"][-1]["context_rejected"] = True
        elif line.startswith("veto "):
            # The post-substitution veto follows the callee's own nested
            # sites: it belongs to the latest unjudged site of that callee.
            fields = dict(word.split("=", 1) for word in line.split()[1:])
            root = current.get(fields["root"])
            if root is None or fields["callee"] not in names:
                raise ValueError("inline veto has no traced root or callee symbol")
            callee = names[fields["callee"]]
            for site in reversed(root["sites"]):
                if site["symbol"] == callee and "veto" not in site:
                    site["veto"] = dict(count=int(fields["count"]), limit=int(fields["limit"]),
                                        allowance=int(fields["allowance"]),
                                        vetoed=fields["vetoed"] == "1")
                    if "granted" in fields:
                        site["veto"]["granted"] = fields["granted"] == "1"
                    if "total" in fields:
                        site["veto"]["total"] = int(fields["total"])
                    break
            else:
                raise ValueError(f"inline veto of {callee} follows no budget test")
    return dict(roots=roots)


def capture_tu(source: Path, flags: list[str], expected_object: Path,
               *, workdir: Path | None = None, filter_text: str = "?") -> dict:
    """Trace every root whose name contains `filter_text` in one C2 pass.

    The same identity gate as `capture` applies to the whole object; each
    root is marked `reproduced` when its bytes equal the build object's,
    so a stale build cannot pass for the traced compile."""
    if not filter_text or len(filter_text.encode("utf-8")) >= 256:
        raise ValueError("a TU inline trace needs a nonempty filter under 256 bytes")
    source = source.resolve()
    expected_object = expected_object.resolve()
    if not source.is_file() or not expected_object.is_file():
        raise ValueError("inline trace requires an existing source and matching object")
    if workdir is None:
        workdir = trace_root() / source.stem / "tu"
    workdir = workdir.resolve()
    reference_data, traced_data, text = _replay(source, flags, workdir, filter_text)
    oracle = verify_identity(reference_data, traced_data)
    expected_data = expected_object.read_bytes()
    report = parse_tu_trace(text)
    for root in report["roots"]:
        try:
            root["reproduced"] = (function_bytes(reference_data, root["symbol"])
                                  == function_bytes(expected_data, root["symbol"]))
        except ValueError:
            root["reproduced"] = None
    report.update(oracle=oracle, source=str(source), flags=flags,
                  filter=filter_text, directory=str(workdir))
    (workdir / "trace.json").write_text(json.dumps(report, indent=2) + "\n")
    return report
