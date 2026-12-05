#!/usr/bin/env python3
"""homm3.build.delink - the delink half of the loop (P2.3).

Run by full `homm3 build`, or directly with `homm3 delink`:

    bring the compiled unit objects up to date (Ninja)
        -> labels (extraction -> claim fragments) -> model (the one join
        -> build/gen/symbol_names.csv) -> synth_pdb -> data_manifest
        -> vostok-delinker (--reloc-manifest config/retail/relocs.tsv)
        -> build/delink/<unit>.c.obj (the whole image, ~100 objects)
        -> copy the units.toml-scoped objects to build/objdiff/target/
        -> canonicalize both sides into build/objdiff/normalized/
        -> re-emit build/objdiff/objdiff.json (normalized paths)

After this, objdiff (GUI or objdiff-cli) compares REAL delinked retail
code against our compiled base objs, name-paired per symbol.
"""
from __future__ import annotations

import argparse
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path
from dataclasses import dataclass

from homm3 import model
from homm3.build import configure, normalize_objs, synth_pdb
from homm3.delink import data_manifest
from homm3.core import common, post_link
from homm3.retail_labels import source as labels_source
from homm3.core.images import path as _image_path

# The slow-run hold's opt-in (homm3.cli.SLOW_ENV); spelled here because the
# CLI imports this module.
SLOW_ENV = "HOMM3_ALLOW_SLOW"

DELINK_DIR = common.HOMM3_DIR / _image_path("build/delink")
TARGET_DIR = common.HOMM3_DIR / _image_path("build/objdiff/target")


def _prune_normalized(units):
    normalized = common.HOMM3_DIR / _image_path('build/objdiff/normalized')
    for side in ('base', 'target'):
        directory = normalized / side
        expected = set()
        for unit in units:
            name = Path(unit['unit'] + ('.obj' if side == 'base' else '.c.obj'))
            raw = common.HOMM3_DIR / _image_path('build/objdiff') / side / name
            if raw.is_file():
                expected.update((name, name.with_suffix('.symbols.tsv'),
                                 name.with_name(name.name + '.stamp.json')))
        # This directory owns only disposable comparison files. Sweep all
        # unreferenced files, including nested entries and interrupted writes.
        for cached in directory.rglob('*'):
            if cached.is_file() and cached.relative_to(directory) not in expected:
                cached.unlink()


@dataclass(frozen=True)
class DelinkResult:
    inventory: Path
    pdb: Path
    data_manifest: Path
    targets: tuple[Path, ...]
    missing: tuple[str, ...]


#: Ninja's parallelism for the objects a delink refreshes; Wine's VC6 fails
#: silently when the machine is oversubscribed.
REFRESH_JOBS = 8


# Above this many stale objects the refresh is a whole-image compile in all
# but name; the slow-run hold (homm3.cli.SLOW_ENV) then limits it to the
# units the delink names.
REFRESH_LIMIT = 40


def _stale_edges(present: list[str]) -> int:
    """How many build steps Ninja would run for these units (`ninja -n`)."""
    def dry_run() -> str:
        return subprocess.run(["ninja", *configure.ninja_selection(), "-n", *present],
                              cwd=common.HOMM3_DIR, capture_output=True, text=True).stdout
    out = dry_run()
    if "CONFIGURE" in out:
        # A dry run stops at a build file that must be regenerated first;
        # only Ninja regenerating it records that it is current.
        selection = configure.ninja_selection()
        build_file = selection[selection.index("-f") + 1] if "-f" in selection \
            else "build.ninja"
        subprocess.run(["ninja", *selection, build_file], cwd=common.HOMM3_DIR,
                       capture_output=True)
        out = dry_run()
    totals = re.findall(r"^\[\d+/(\d+)\]", out, re.M)
    return int(totals[-1]) if totals else 0


def refresh_base_objects(run_ninja=None, only_units: list[str] | None = None,
                         stale_edges=None) -> list[str]:
    """Bring the existing candidate objects up to date before the carve.

    The delink reads build/objdiff/base: relocation-pairing votes, EH
    handler-thunk names and exception records (`__TI`, `__CT`, `??_R0`)
    come from each unit's compiled object. After a rename (a rebase, a
    header edit) every object not yet rebuilt still spells the old names,
    so `delink --unit X` carved targets with stale EH labels (events' and
    adventuremapwindow's) until those units were built and delinked again.
    Ninja rebuilds exactly the stale ones; a missing object stays missing
    (an editor tree compiles only the units it names). Returns the units
    handed to Ninja.

    When more than REFRESH_LIMIT steps are stale (objects copied into a
    tree without Ninja's log, an edit to a header everything includes),
    that refresh is a whole-image compile: under the slow-run hold only the
    named units are rebuilt, and the others keep their old names until
    they are built by name.
    """
    _build, _profiles, units = configure.load_manifest()
    base = common.HOMM3_DIR / _image_path("build/objdiff/base")
    present = sorted(unit["unit"] for unit in units if (base / f"{unit['unit']}.obj").is_file())
    # A unit the delink names is compiled even when it has no object yet: its
    # claims (anonymous-namespace names, EH labels) come from that object.
    named_units = sorted(set(only_units or ()) & {unit["unit"] for unit in units})
    if not present and not named_units:
        return []
    if run_ninja is None:
        def run_ninja(*names):
            return subprocess.run(["ninja", *configure.ninja_selection(),
                                   "-j", str(REFRESH_JOBS), *names],
                                  cwd=common.HOMM3_DIR).returncode
        if stale_edges is None:
            stale_edges = _stale_edges
    if stale_edges is not None and only_units and os.environ.get(SLOW_ENV) != "1":
        stale = stale_edges(present)
        if stale > REFRESH_LIMIT:
            named = named_units
            print(f"[build delink] {stale} build step(s) are stale across "
                  f"{len(present)} compiled unit(s): rebuilding only the named "
                  f"unit(s) ({', '.join(named) or 'none compiled yet'}); the "
                  "others keep the names they were compiled with until they are "
                  f"built by name (or set {SLOW_ENV}=1 to rebuild them all)",
                  file=sys.stderr)
            present = named
            if not present:
                return []
    present = sorted(set(present) | set(named_units))
    print(f"[build delink] bringing {len(present)} compiled unit object(s) up to date",
          flush=True)
    if run_ninja(*present):
        print("[build delink] WARNING: some units failed to compile; their stale "
              "objects still name the targets' EH labels and relocation aliases - "
              "fix them and delink again", file=sys.stderr)
    return present


def run(only_units: list[str] | None = None) -> DelinkResult:
    refresh_base_objects(only_units=only_units)
    rc = labels_source.extract(only_units)   # src macros -> claim fragments
    if rc:
        raise RuntimeError("source label extraction failed; delinking stopped")
    # One resolution serves the inventory and the data manifest: nothing in
    # between (aliases, synthetic PDB) feeds back into the claim join.
    inventory, resolved = model.generate_model()
    from homm3.delink import reloc_pairing
    aliases = reloc_pairing.write_aliases(reloc_pairing._STATE) \
        if reloc_pairing._STATE is not None else \
        common.HOMM3_DIR / _image_path("config/retail/reloc-aliases.tsv")
    pdb = synth_pdb.generate(inventory)
    data_manifest.generate(resolved)
    data = data_manifest.OUTPUT

    if DELINK_DIR.exists():
        shutil.rmtree(DELINK_DIR)
    subprocess.run(
        ["vostok-delinker",
         "--pdb-path", str(pdb),
         # Function targets come from the bytes LINK wrote: the no-CD edits
         # inside function extents are reverted (homm3.core.post_link).
         "--exe-path", str(post_link.link_exe()),
         "--output-path", str(DELINK_DIR),
         "--engine-path", "c:\\proj\\",
         "--reloc-manifest", str(common.HOMM3_DIR /
                                 _image_path("config/retail/relocs.tsv")),
         "--reloc-alias-manifest", str(aliases),
         "--data-manifest", str(data),
         "--data-section-manifest", str(data_manifest.SECTION_OUTPUT)],
        check=True)

    _build, _profiles, units = configure.load_manifest()
    TARGET_DIR.mkdir(parents=True, exist_ok=True)
    copied, missing, compile_only = 0, [], []
    for unit in units:
        name = unit["unit"]
        source = DELINK_DIR / f"{name}.c.obj"
        if not source.is_file():
            missing.append(name)
        elif unit.get("compare", True) is False:
            # A compile-only unit may still own data claims (dpnetwin's GUID,
            # random_object_placer's editor claims), so the delinker writes
            # an object for it; it is not a comparison target, and configure
            # refuses one.
            compile_only.append(name)
        else:
            shutil.copy2(source, TARGET_DIR / f"{name}.c.obj")
            copied += 1
    expected = ({f"{u['unit']}.c.obj" for u in units}
                - {f'{u}.c.obj' for u in missing + compile_only})
    for stale in TARGET_DIR.glob('*.c.obj'):
        if stale.name not in expected:
            stale.unlink()
    print(f"[build delink] {copied} unit objects -> {TARGET_DIR}"
          + (f"; missing from delink: {', '.join(missing)}"
             if missing else ""))

    # Preserve only cache entries backed by current raw objects. Normalization
    # verifies complete input/tool/output hashes before reusing any entry.
    normalize_objs.normalize_all()
    _prune_normalized(units)
    configure.configure()
    return DelinkResult(inventory, pdb, data,
                        tuple(TARGET_DIR / name for name in sorted(expected)), tuple(missing))


def main(argv=None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--unit', action='append',
                        help='refresh selected source labels (repeatable); '
                             'shared-header claims remain resolved tree-wide')
    args = parser.parse_args(argv)
    from homm3.core import worktree_lock
    label = " ".join(["homm3 delink", *(f"--unit {unit}" for unit in args.unit or [])])
    with worktree_lock.hold(label):
        run(args.unit)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
