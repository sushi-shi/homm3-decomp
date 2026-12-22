"""Report unique module/event pairs, with separate columns for each source."""
import csv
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


def report(vm, path, observations, engine_log, play_dir):
    # Query the DLL with one module at a time. Loading a combined profile
    # can suppress modules or conceal which ones handle a shared event.
    registered = set()
    for module in modules(vm.package.read_bytes()):
        with vm.profile(module):
            registered.update((module, name) for name in vm.handlers())
    results = {"generated": activity(line.decode("ascii") for line in observations)}
    if engine_log:
        results["engine"] = activity(engine_log.read_text(errors="replace").splitlines())
        if not results["engine"]:
            raise ValueError(f"No event trace in {engine_log}")
    if play_dir:
        # Keep the second load by the independent save inspector separate.
        for source in ("game", "reader"):
            results[source] = activity(line for log in play_dir.glob(f"*/{source}-era.log")
                                       for line in log.read_text(errors="replace").splitlines())
            if not results[source]:
                raise ValueError(f"No {source} trace in {play_dir}")
    for name in ("engine", "game", "reader"):
        unexpected = results.get(name, {}).keys() - registered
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
