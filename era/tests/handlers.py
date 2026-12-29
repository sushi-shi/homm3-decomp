"""Report unique module/event pairs, with separate columns for each source."""
import csv
import hashlib
import re


def modules(package):
    offset = package.index(b"\n") + 1
    while offset < len(package):
        end = package.index(b"\n", offset)
        kind, name, _, size = package[offset:end].split()
        if kind == b"mod":
            yield name.decode("ascii")
        offset = end + 1 + int(size)


def activity(lines):
    # Wine prefixes the same records that the game appends to era.log.
    results = {}
    for line in lines:
        if ":debugstr:OutputDebugStringA " in line:
            line = line.split(":debugstr:OutputDebugStringA ", 1)[1].strip('"')
        match = re.fullmatch(r"(called|changed) (on\w+) (\w+)", line)
        if match:
            state, event, module = match.groups()
            key = module, event
            if results.get(key) != "changed":
                results[key] = state
    return results


def oracle_activity(folder, package):
    def identity(file):
        return hashlib.sha256(file.read_bytes()).hexdigest()

    logs = folder / identity(package) / identity(package.with_name("EraLuau.dll"))
    observed = activity(line for log in logs.glob("*.events") for line in log.read_text().splitlines())
    if not observed:
        raise ValueError(f"No replay traces for this package and DLL in {folder}")
    return observed


def report(vm, path, observations, engine_log, play_dir, oracle_dir=None):
    # A combined profile can suppress some rules and activate others.
    # Ask the runtime for the owners of the actual subscriptions in both.
    names = list(modules(vm.package.read_bytes()))
    # A builtin can be active only when its optional override is absent.
    with vm.profile():
        registered = set(vm.listeners())
    with vm.profile(*names):
        registered.update(vm.listeners())
    for module in names:
        with vm.profile(module):
            registered.update(vm.listeners())
    results = {"generated": activity(line.decode("ascii") for line in observations)}
    if engine_log:
        results["engine"] = activity(engine_log.read_text(errors="replace").splitlines())
        if not results["engine"]:
            raise ValueError(f"No event trace in {engine_log}")
    if oracle_dir:
        results["replay"] = oracle_activity(oracle_dir, vm.package)
    if play_dir:
        # Keep the second load by the independent save inspector separate.
        for source in ("game", "reader"):
            results[source] = activity(line for log in play_dir.glob(f"*/{source}-era.log")
                                       for line in log.read_text(errors="replace").splitlines())
            if not results[source]:
                raise ValueError(f"No {source} trace in {play_dir}")
    for name, observed in results.items():
        unexpected = observed.keys() - registered
        if unexpected:
            raise ValueError(f"{name} trace includes unknown handlers: {sorted(unexpected)}")
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open("w", newline="", encoding="utf-8") as file:
        rows = csv.writer(file, delimiter="\t", lineterminator="\n")
        rows.writerow(["module", "event", *results])
        for pair in sorted(registered):
            rows.writerow([*pair, *(values.get(pair, "-") for values in results.values())])
    for name, values in results.items():
        seen = registered.intersection(values)
        changed = sum(values[pair] == "changed" for pair in seen)
        print(f"{name} reached {len(seen)}/{len(registered)} handlers, {changed} changed a result")
    missed = registered.difference(*results.values())
    changed = {pair for values in results.values() for pair, state in values.items()
               if state == "changed" and pair in registered}
    print(f"{len(missed)} handlers unreached, {len(changed)} changed a result across the supplied runs")
