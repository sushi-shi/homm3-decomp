#!/usr/bin/env python3
"""homm3.cli - the single entry point for the HoMM3 matching pipeline.

Run inside the Nix dev shell (the `homm3` wrapper, or `python3 -m homm3`).
Compiling and linking need the toolchain shell: `nix develop .#build`.

Images
------
  --image KEY (before the subcommand) selects the linked program: `game`
  (HEROES3.EXE, the default) or another `image = true` pin in
  config/project.toml, such as `h3maped` (the GOG Complete map editor). Its
  tables live under config/retail/<KEY>/, its units in config/units.<KEY>.toml,
  its ledger in config/match_baseline.<KEY>.tsv and its state under
  build/<KEY>/ (homm3.core.images, homm3.core.paths).

Subcommands
-----------
  census [--write] [--check]
        Derive a non-game image's function universe, vtables and relocation
        manifest from its pinned executable (homm3.census).

  placements [--write] [--check]
        Place the functions of a non-game image's shared units by masked body
        identity, retail references and RTTI vtables (homm3.census.placements).

  init [--exe PATH] [--dreamcast-exe PATH] [--mac-exe PATH]
       [--mac-toolchain PATH] [--force] [--no-smoke]
        One-time local setup so a fresh checkout goes straight to `homm3 build`:
        verify and stage HOMM3_EXE, HOMM3_DREAMCAST_EXE and HOMM3_MAC_EXE (CLI paths override
        the environment); read Dreamcast debug symbols from its executable;
        the git-ignored build dirs; build.ninja + objdiff.json (configure); the
        VC6 SP3 toolchain (unpacked from build/homm3-toolchain-vc6-sp3.tar.xz if
        absent); the Wine prefix; and a smoke compile through the real cc_wrap
        path. Idempotent. --force re-inits the Wine prefix.

  configure
        Regenerate build.ninja + build/objdiff/objdiff.json from
        config/units.toml (homm3.build.configure; ninja also re-runs it as a
        generator rule).

  build [--fast|--data] [--write-placements] [--skip-image KEY] [TU ...] [-- <ninja args>]
        The final checkpoint (homm3.build.build): configure -> ninja (base objs via
        the pinned `wine cl`) -> delink and normalize comparison copies -> objdiff
        report -> overall %% line -> checkpoint-ledger refresh + observational
        dip report + fatal evidence/source gates + README score block.
        Windows only: Classic Mac pairs are the separate `homm3 mac build`.
        --data adds the complete byte accounting (`homm3 verify data-coverage`).
        A full build also builds every pinned editor image and fails at once
        when one's executable or SP3 MFC overlay is missing; --skip-image KEY
        opts out explicitly and the summary names it.
        Normally use `homm3 build --fast TU` for the inner matching loop:
        compile and normalize only the selected manifest unit, keep existing
        retail targets, and report per-function projected MAX changes without
        banking them.
        Run a full `homm3 build` for the final checkpoint.

  warnings [--compiler both|clang|msvc] [--unit TU] [--jobs N]
        Generate a fresh compiler-diagnostic report with Clang -Weverything
        and pinned VC6 /W4. Full logs and isolated objects go under build/;
        source, matching objects, the ledger and README stay unchanged.

  labels [--unit U ...|--all]
        Source-claim extraction (homm3.retail_labels.source): the lexical
        VA/VA_COMPGEN/DATA/DATA_COMPGEN scan over src/*.c* + the base-obj
        name-authority join -> per-TU claim fragments in build/gen/claims/
        (content-idempotent cache; the macros in src/ are the storage).

  model
        The one label join (homm3.model - the only place labeling policy
        lives): function census x provider tables x claim fragments ->
        build/gen/symbol_names.csv (the synth-PDB inventory) +
        build/gen/compgen_claims.tsv.

  delink
        Refresh retail targets directly (also part of full `homm3 build`):
        labels -> model -> synth PDB -> data manifests -> vostok ->
        per-unit target objs -> normalize -> objdiff.json.

  status [summary|functions|update|check|merge-baseline|snapshot|diff|hist-gap|last-exact] ...
        Scoreboard (homm3.match.status): per-unit table; `functions` shows
        cur/max/hist (filters: --unit, --va, --below, --non-exact, --json);
        `update` regenerates config/match_baseline.tsv; `check`
        classifies source-edit MAX resets against the local or a committed
        baseline without gating. `merge-baseline` merges concurrent score rows
        three ways. `snapshot FILE` / `diff --against REF|FILE` compare
        per-function CUR/MAX. Read-only views show the last measured report
        while units have unbuilt edits, naming them. Unrelated CUR dips are
        silent; HIST preserves older peaks. `hist-gap` lists rows whose HIST
        exceeds MAX with the commits that lost the peak; `last-exact SEL
        --diff` diffs a function against its last exact commit.
        `homm3 status <cmd> --help`.

  sema <xref|diff|disasm|switchmap|rva|strings|data|coverage|candidates|compare> ...
        Read-only navigation over the retail image (homm3.sema): caller
        trees + exact data refs (xref --to = every referencing site),
        base-vs-target diffs (skeleton by default; --summary = every
        verdict on one screen; --calls/--relocs judged like objdiff; rc=1
        when the requested view differs), per-function disassembly of ANY
        retail function, address dossiers, literal evidence. Every
        invocation logs one line to build/homm3_sema.log.

  dreamcast <show|lines|asm|find|gaps|inline-clues|stats|structure|audit|diff-locals|compare-calls|compare-structure> ...
        Source-shape navigation over the older WinCE/SH4 pressing:
        joined CodeView names/signatures/locals/scopes, breakpoint-labelled SH4
        assembly and CFG blocks, explicitly qualified retail correlations,
        and generated C++/JSON reference trees (structure), and aligned
        Dreamcast/ours structure files per paired function (compare-structure).

  hd <symbols|show|calls|class> ...
        The Heroes III HD Android port's libhomm3.so dynamic symbols
        (homm3.analysis.hd_android): demangled names, parameter types,
        weak (inline) vs strong, virtual slots, type_info bases and
        globals, split into game, port and runtime origins.

  hdwin <rtti|asserts|files> ...
        The Windows HD Edition builds (homm3.analysis.hd_windows): RTTI
        type names, class keys, nesting, anonymous namespaces, direct bases
        and vtable sizes of the game and the VS2012 map editor; the game's
        DOTEMU_ASSERT sites and __FILE__ names.

  order <check|model|doc> [UNIT ...]
        Definition order against VC6's emission model
        (homm3.analysis.emission_order): ordinary functions in source order,
        file-static and inline ones behind their first out-of-line user in
        each build; Dreamcast lines, Mac offsets, SoD 3.1 and Complete
        addresses per definition; writes docs/reference/placement-evidence.md.

  odbuild <compile|score|addresses|structure|layout|link|exe-diff|pair|ours|compare|sites|frames|diff|lacking|helpers|show|disasm|unreferenced|claims|rotate|color-trace|ilt> ...
        The unoptimized (/Od) Simplified Chinese SoD 3.1 game
        (homm3.analysis.od_build): our units compiled /Od /ZI as it was,
        paired body by body; call lists, frame slots and bodies compared;
        the /Od functions our source lacks.

  lint [PATH ...] [--only RULE] [--check] [--json]
        Find long conditions, deep control flow, nested conditional
        expressions and numeric clamps. Use `homm3 --image game lint`
        for the engine and its headers. See docs/tooling/lint.md.
  type-flow [--list] [--show NAME] [--domain NAME] [--indexed-by DOMAIN]
  type-flow --check [--out DIR]
  type-flow --from-index DIR [--show NAME] [--follow | --upstream] [--locations]
        Index game declarations and transfers. Check the reviewed engine
        limits and conversions or query a saved index. See docs/engine-limits.md.

  constants [VALUE ...] [--name TEXT] [--literals [--file F]] [--json]
        Named-constant index (homm3.analysis.constants): value -> every
        enumerator, integral const, numeric #define and array length in
        src/include, plus Dreamcast CodeView and NH3API enumerators.
        --literals ranks bare integer literals that should be tied to one.

  loc [--write | --gaps | --sizes] [--module M] [--json]
        Dreamcast source-line claims (homm3.cleanliness.loc): every
        DC_ADDRESS is followed by DC_LOC(line, size), the procedure's boundary
        line and observed span in its owning source; the gate reports a
        missing, stale or misplaced one, --write writes them. --gaps lists
        source-line ranges no Dreamcast procedure (or no claim of ours)
        covers, with neighbours, our position and native candidates;
        --sizes ranks each DC_LOC function's span against our body.

  debt [--sites KEY ...] [--kept KEY ...] [--stale] [--json] [--readme]
        Reconstruction-debt census (homm3.cleanliness.debt): one row per
        category with its open count, measured over src/ and include/;
        the checklist in docs/todos/reconstruction_debt.md renders the same rows.

  enums [--resolve] [--summary] [--show TEXT] [--extend-ledger] [--json]
        Enum census (homm3.analysis.enum_census): every enum block with its
        members, images, use contexts and Dreamcast counterpart; duplicate
        clusters and look-alike reports in build/gen/enums/; then the
        ledger check of config/reviews/enum-reuse.tsv.
        --value N shows the names, named uses and bare integers for N.
        --by-value covers all integers. Use --duplicates for different
        domains, --cross-file for a repeated value at the same destination.
        --min-files N requires N distinct files. --mixed requires both
        a name and a literal for the value. Both imply --cross-file.
        --rewrite "KEY OLD=NEW ..." [--blocked STATUS.json] [--apply] replaces
        one block's members at the references the census attributes to it.
        --resolve [--jobs N] first parses every unit of the three images with
        libclang, so contexts are declarations (a field, a parameter, a return
        value, an array's index domain) instead of identifier names;
        --context TEXT lists every block, constant and literal meeting one.

  helper-search <extract|helpers|clusters|deficits|dc-orphans> [...]
        Normalized libclang trees of every function body in the three
        images (homm3.analysis.helper_search): existing helper bodies written
        out by hand elsewhere, repeated statement shapes with no helper, and
        callees a caller's Mac or Dreamcast body calls more often than ours.

  compgen-search [--family new,delete,guard,ctor,copy,conversion,eh,loop] [...]
        Compiler output written out as source (homm3.analysis.compgen_search),
        read from helper-search's trees: `new`/`delete` expansions, static
        init guards, vftable stores and ctor calls in bodies, sizeof copies,
        null-guarded adjustments and bool normalizations, EH state, and
        guarded do-while and switch range tests.

  null-constants <extract|census|apply> [--kind K] [--files] [...]
        Zero spelled for its target (homm3.analysis.null_constants): a `0`
        written where it converts to a pointer (-> NULL), and `NULL` where
        the target is an integer, BOOL or character (-> 0, FALSE, '\\0').

  default-args <extract|forwarders|uniform|reverse|missing|wrappers> [...]
        Forwarding overloads that were default arguments
        (homm3.analysis.default_args): one-call overloads of their own name
        graded by Dreamcast and Loki overload sets, trailing parameters every
        caller gives one constant, defaults where a native build has two
        overloads, native overloads the tree lacks, and one-call wrappers.

  patterns <cc|flags|inline|loops|ctors|literals|rotation> [--images KEYS] [--json] [--limit N]
        Image-wide candidate lists for compiler mechanisms that closed a wall
        once (homm3.analysis.patterns): calling-convention signatures and
        caller cleanup, x87 /Op signatures or a flag A/B compile (--try),
        call/expansion asymmetries in /Ob1 units, loop back-edge shapes,
        constructor store order, literal-only instruction differences (wrong
        constants, which `sema diff --asm` masks) and scratch-register
        rotation from a member load retail keeps in EAX (a missing getter).

  evidence SELECTOR... [--only|--skip SECTION,...] [--json] [--out DIR]
        The AGENTS.md evidence pass in one process: dreamcast show / lines /
        asm --blocks / inline-clues / audit, sema diff --summary / --structure
        / --source, and mac show / disasm / calls when a Mac pair is claimed.

  worktree <new PATH [-b BRANCH] [--from REF]|remove PATH>
        Create a linked worktree with the toolchain, inputs, Mac SDK and
        seeded comparison state so `homm3 build --fast TU` works at once;
        remove a clean one and stop its Wine server.

  land [--dry-run] [--mac] [--jobs N] | land --status [--json]
        Publish this worktree's commits (homm3.land): take the repository-wide
        landing lock (FIFO, an flock in the common git dir), fetch, rebase onto
        origin/decomp-complete-4.0, full `homm3 build` of every image, both
        editors' `placements --write`, the full build again when a table
        changed, `homm3 mac build` when own commits touch Mac inputs, the
        refresh commit, then a fast-forward push. --dry-run stops before the
        push; --status prints the holder, the queue and recent turns.

  ripple [status [--fetch] [--json] | export [--push] | merge BRANCH [--push]
         | mirror BRANCH [--apply]]
        Carry changes outward through the branches config/branches.toml lists
        (homm3.ripple, docs/tooling/ripple.md). Status shows what is behind
        (exit 1). Export generates and checks byte-exact source from decomp.
        Run merge engine, then merge new-world for the downstream builds.
        Mirror lists or cherry-picks the commits Chinese SoD shares.
        Pushes are fast-forward only.

  mac <labels|show|disasm|diff|build> ...
        Navigate and byte-compare admitted Classic Mac PowerPC counterparts.

  link [<homm3.build.link args>] [-- <extra link flags>]
        Link the base objects with VC6 on the retail link line (object
        order, victor/zlib libraries, /OPT:REF) into
        build/exe/HEROES3.candidate.EXE (also `ninja candidate`). LINK uses
        its original fold order. `--stock-icf` selects a separate stock/
        output directory. `--probe-layout FILE` tries relative order on object
        copies. `--study` keeps the name-ordered layout study. Unresolved or
        duplicate symbols fail the link. A .map and full linker diagnostics
        accompany it.
        `homm3 verify link-diff` compares it with retail region by region
        against config/link_diff.tsv; `homm3 build` gates on it.

  projects <write|check [--order]|export|upgrade [SOURCE] [--out DIR]>
        The reconstructed Visual C++ 6 workspace (homm3.projects): `write`
        generates src/Heroes3.dsw and one .dsp per project from the unit
        manifests and the retail link lines; `check` fails when the files
        on disk are not the generator's output or evaluate to another
        compiler or link line than the configured build runs, and with
        --order lists the units whose file name does not sort into retail's
        object slot. `upgrade` converts the workspace, or any .dsw/.dsp, to
        a .sln with .vcxproj files for a current Visual Studio (build/vs by
        default) and reports what had no exact equivalent; the converter,
        scripts/homm3/projects/dsp2vcxproj.py, also runs alone.
        docs/reference/vc6-projects.md.

  clean [--out DIR] [--constructs] [--verify [--unit [IMAGE:]UNIT ...]] [--publish BRANCH]
        Derive the clean source tree (homm3.clean): every source and header
        the three images compile, with the decomp machinery resolved to its
        production expansion (address/delinker annotations, @carcass blocks,
        Mac and clang arms, steering pragmas) and every comment deleted.
        Writes build/clean by default; fails closed on residue, stranded
        punctuation, a construct it does not understand or an unmarked
        output directory. --verify compiles the generated tree with each
        unit's pinned VC6 profile into build/clean-verify and compares its
        code with the matching objects; --publish commits it onto a local
        generated branch (never pushes). docs/tooling/clean-source.md.

  distclean
        Nuke build/ + stray root artifacts (build.ninja/*.obj/.ninja_*) so
        `homm3 init && homm3 build` rebuilds from scratch. Touches nothing
        under src/, config/, vendor/, or docs/. build/ is wholly disposable:
        the toolchain tarball re-downloads from the pinned GitHub release
        (homm3.init.toolchain). Supply the executable paths again after cleaning.
        NOTE: the next `homm3 init` is a heavier run (download + wine prefix).
"""
from __future__ import annotations

import argparse
import os
import shutil
import subprocess
import sys
from pathlib import Path

from homm3.core import root as _root
from homm3.core.images import path as _image_path

ROOT = _root.process_root(_root.code_root(__file__) or Path(__file__).resolve().parents[2])

def log(msg: str) -> None:
    print(f"[homm3] {msg}", flush=True)


def run(*command: str) -> int:
    from homm3.core.usage import run_process
    return run_process(list(command), cwd=ROOT)


def run_module(module: str, *args: str) -> int:
    return run(sys.executable, "-m", module, *args)


def cmd_init(args) -> int:
    from homm3.core import inputs, nb11
    from homm3.mac import toolchain as mac_toolchain
    from homm3.core import paths
    if not paths.is_game():
        # Another image needs only its own pinned executable and directories;
        # the toolchain, Wine prefix and game inputs are shared with the game.
        try:
            staged = inputs.stage_executable(inputs.RETAIL, args.exe)
        except inputs.InputError as exc:
            log(f"ERROR: {exc}")
            return 1
        for d in ("build/gen", "build/objdiff/base"):
            (ROOT / _image_path(d)).mkdir(parents=True, exist_ok=True)
        log(f"{paths.image_key()}: input verified: {staged}")
        from homm3.init import mfc_sp3
        mfc = args.mfc_sp3 or os.environ.get("HOMM3_MFC_SP3")
        if mfc:
            try:
                log(f"SP3 MFC overlay verified and staged: {mfc_sp3.stage(mfc)}")
            except (ValueError, OSError) as exc:
                log(f"ERROR: {exc}")
                return 1
        elif not mfc_sp3.staged():
            log("SP3 MFC overlay not staged; pass --mfc-sp3 DIR (the extracted "
                "VS6 SP3 vc98/mfc) or set HOMM3_MFC_SP3")
        return 0
    try:
        retail = inputs.stage_executable(inputs.RETAIL, args.exe)
        dreamcast = inputs.stage_executable(inputs.DREAMCAST, args.dreamcast_exe)
        mac = inputs.stage_executable(inputs.MAC, args.mac_exe)
        nb11.parse(inputs.read_verified(inputs.DREAMCAST, dreamcast))
        mac_toolchain.stage(args.mac_toolchain)
    except (inputs.InputError, ValueError, OSError) as exc:
        log(f"ERROR: {exc}")
        return 1
    log(f"inputs verified: {retail}, {dreamcast} (with embedded debug symbols), {mac}")
    for d in (_image_path("build/gen"), _image_path("build/objdiff/base"), _image_path("build/exe"), "build/smoke"):
        (ROOT / d).mkdir(parents=True, exist_ok=True)
    if run_module("homm3.build.configure"):
        return 1
    toolchain_args = []
    if args.force:
        toolchain_args.append("--force")
    if args.no_smoke:
        toolchain_args.append("--no-smoke")
    if run_module("homm3.init.toolchain", *toolchain_args):
        return 1
    if run_module("homm3.build.compilation_database"):
        return 1
    log("init complete. Next: `homm3 build` (inside `nix develop .#build`).")
    return 0


def cmd_configure(args) -> int:
    return run_module("homm3.build.configure")


SLOW_ENV = "HOMM3_ALLOW_SLOW"


def _refuse_slow(what: str) -> bool:
    """Temporary hold (2026-12-03): whole-image runs are refused while the
    cleanup and layout lanes work unit by unit, so that none starts by
    habit. Remove this guard when the final verification begins."""
    if os.environ.get(SLOW_ENV) == "1":
        return False
    print(f"[homm3] refused: {what} is a slow whole-image run, held for now. "
          f"Name the units you need (`build --fast UNIT`, `delink --unit UNIT`), "
          f"or set {SLOW_ENV}=1 to run it deliberately.", file=sys.stderr)
    return True


def cmd_build(args) -> int:
    ninja_args = args.ninja_args
    if ninja_args and ninja_args[0] == "--":
        ninja_args = ninja_args[1:]
    if not [a for a in ninja_args or [] if not a.startswith("-")] and _refuse_slow(
            "`homm3 build` without units"):
        return 1
    extra = [flag for flag, on in (("--fast", args.fast), ("--data", args.data),
                                   ("--write-placements", args.write_placements)) if on]
    for key in args.skip_image or []:
        extra += ["--skip-image", key]
    return run_module("homm3.build.build", *extra, *(ninja_args or []))


def cmd_labels(args) -> int:
    if args.selftest:
        return run_module("homm3.retail_labels.source", "--selftest")
    forwarded = ["--all"] if args.all else []
    for unit in args.unit or []:
        forwarded += ["--unit", unit]
    return run_module("homm3.retail_labels.source", *forwarded)


def cmd_model(args) -> int:
    return run_module("homm3.model")


def cmd_delink(args) -> int:
    if not args.unit and _refuse_slow("`homm3 delink` without --unit"):
        return 1
    forwarded = []
    for unit in args.unit or []:
        forwarded += ["--unit", unit]
    return run_module("homm3.build.delink", *forwarded)


def run_status(status_args: list[str]) -> int:
    if "update" in status_args or "--write-readme" in status_args:
        # Banking and README regeneration rewrite the ledger and report.
        from homm3.core import worktree_lock
        with worktree_lock.hold(" ".join(["homm3 status", *status_args])):
            return run_module("homm3.match.status", *status_args)
    return run_module("homm3.match.status", *status_args)


def cmd_sema(args) -> int:
    return run_module("homm3.sema", *args.sema_args)


def cmd_dreamcast(args) -> int:
    return run_module("homm3.analysis.dreamcast", *args.dreamcast_args)


def cmd_vc6(args) -> int:
    return run_module("homm3.vc6", *args.vc6_args)


def cmd_hypotheses(args) -> int:
    return run_module("homm3.hypotheses", *args.hypotheses_args)


def cmd_link(args) -> int:
    if run_module("homm3.build.configure"):
        return 1
    return run_module("homm3.build.link", *args.link_args)


def _kill_wine_session() -> None:
    """Reap this prefix's wineserver BEFORE deleting build/wineprefix: a server
    left running against a deleted prefix errors saving its registry and lingers
    as a stale server that flakes the next fresh build's first compiles."""
    prefix = ROOT / "build/wineprefix"
    if not prefix.is_dir() or shutil.which("wineserver") is None:
        return
    env = dict(os.environ, WINEPREFIX=str(prefix))
    subprocess.run(["wineserver", "-k"], env=env, check=False,
                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    subprocess.run(["wineserver", "--wait"], env=env, check=False,
                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


def cmd_distclean(args) -> int:
    _kill_wine_session()
    removed = 0
    for target in [ROOT / "build", ROOT / "build.ninja", ROOT / ".ninja_log",
                   ROOT / ".ninja_deps", *sorted(ROOT.glob("*.obj"))]:
        if target.is_dir():
            shutil.rmtree(target)
            removed += 1
            log(f"removed {target.relative_to(ROOT)}/")
        elif target.exists():
            target.unlink()
            removed += 1
            log(f"removed {target.relative_to(ROOT)}")
    log(f"distclean: removed {removed} path(s). Next: `homm3 init` then `homm3 build`.")
    return 0


def _dispatch(argv: list[str]) -> int:
    if argv and argv[0] == 'verify':
        return run_module('homm3.verify', *argv[1:])
    # argparse does not reliably pass option-looking tokens through a
    # REMAINDER positional (notably ``homm3 dreamcast --help``).  Dreamcast is
    # a complete nested CLI, so hand it its argv before the umbrella parser
    # gets a chance to consume or reject any of those options.
    if argv and argv[0] == "compare":
        return run_module("homm3.compare.run", *argv[1:])
    if argv and argv[0] == "source-ownership":
        return run_module("homm3.match.source_ownership", *argv[1:])
    if argv and argv[0] == "source-inventory":
        return run_module("homm3.match.source_inventory", *argv[1:])
    if argv and argv[0] == "status":
        return run_status(argv[1:])
    if argv and argv[0] == "dreamcast":
        return run_module("homm3.analysis.dreamcast", *argv[1:])
    if argv and argv[0] == "hd":
        return run_module("homm3.analysis.hd_android", *argv[1:])
    if argv and argv[0] == "hdwin":
        return run_module("homm3.analysis.hd_windows", *argv[1:])
    if argv and argv[0] == "order":
        return run_module("homm3.analysis.emission_order", *argv[1:])
    if argv and argv[0] == "odbuild":
        if argv[1:2] == ["addresses"]:
            return run_module("homm3.analysis.od_addresses", *argv[2:])
        if argv[1:2] == ["layout"]:
            return run_module("homm3.analysis.od_layout", *argv[2:])
        if argv[1:2] == ["link"]:
            return run_module("homm3.analysis.od_link", *argv[2:])
        if argv[1:2] == ["exe-diff"]:
            return run_module("homm3.analysis.od_exe_diff", *argv[2:])
        if argv[1:2] == ["ilt"]:
            return run_module("homm3.analysis.od_ilt", *argv[2:])
        if argv[1:2] == ["claims"]:
            return run_module("homm3.analysis.od_claims", *argv[2:])
        if argv[1:2] == ["rotate"]:
            return run_module("homm3.analysis.od_rotate", *argv[2:])
        if argv[1:2] == ["color-trace"]:
            return run_module("homm3.analysis.od_colors", *argv[2:])
        if argv[1:2] == ["score"]:
            return run_module("homm3.analysis.od_score", *argv[2:])
        if argv[1:2] == ["structure"]:
            return run_module("homm3.analysis.od_structure", *argv[2:])
        return run_module("homm3.analysis.od_build", *argv[1:])
    if argv and argv[0] == "mac":
        if argv[1:2] == ["build"] and not [a for a in argv[2:] if not a.startswith("-")] \
                and _refuse_slow("`homm3 mac build` without units"):
            return 1
        return run_module("homm3.mac", *argv[1:])
    if argv and argv[0] == "warnings":
        return run_module("homm3.analysis.compiler_warnings", *argv[1:])
    if argv and argv[0] == "victor":
        return run_module("homm3.victor", *argv[1:])
    if argv and argv[0] == "link":
        return cmd_link(argparse.Namespace(link_args=argv[1:]))
    if argv and argv[0] == "rmg":
        return run_module("homm3.rmg", *argv[1:])
    if argv and argv[0] == "worktree":
        return run_module("homm3.worktree", *argv[1:])
    if argv and argv[0] == "evidence":
        return run_module("homm3.evidence", *argv[1:])
    if argv and argv[0] == "land":
        if not {"--status", "--help", "-h"} & set(argv[1:]):
            # Temporary (2026-12-03), with _refuse_slow: no override here.
            print("[homm3] `homm3 land` is disabled for now: it rebuilds and gates "
                  "all three images, which is too slow while the lanes work unit "
                  "by unit. Commits are published by a plain fast-forward "
                  "`git push origin HEAD:decomp-complete-4.0` from the "
                  "coordinator's checkout; README and the banked scores are "
                  "refreshed when landing is switched back on.", file=sys.stderr)
            return 1
        return run_module("homm3.land", *argv[1:])
    if argv and argv[0] == "ripple":
        return run_module("homm3.ripple", *argv[1:])
    if argv and argv[0] == "census":
        return run_module("homm3.census", *argv[1:])
    if argv and argv[0] == "placements":
        return run_module("homm3.census.placements", *argv[1:])
    if argv and argv[0] == "lint":
        return run_module("homm3.cleanliness.lint", *argv[1:])
    if argv and argv[0] == "type-flow":
        return run_module("homm3.analysis.type_flow", *argv[1:])
    if argv and argv[0] == "constants":
        return run_module("homm3.analysis.constants", *argv[1:])
    if argv and argv[0] == "debt":
        return run_module("homm3.cleanliness.debt", *argv[1:])
    if argv and argv[0] == "claim-comments":
        return run_module("homm3.cleanliness.claim_comments", *argv[1:])
    if argv and argv[0] == "bool-literals":
        return run_module("homm3.cleanliness.bool_literals", *argv[1:])
    if argv and argv[0] == "bool-candidates":
        return run_module("homm3.cleanliness.bool_candidates", *argv[1:])
    if argv and argv[0] == "enum-literals":
        return run_module("homm3.cleanliness.enum_literals", *argv[1:])
    if argv and argv[0] == "loc":
        return run_module("homm3.cleanliness.loc", *argv[1:])
    if argv and argv[0] == "native-types":
        return run_module("homm3.cleanliness.native_types", *argv[1:])
    if argv and argv[0] == "name-review":
        return run_module("homm3.cleanliness.name_review", *argv[1:])
    if argv and argv[0] == "enums":
        return run_module("homm3.analysis.enum_census", *argv[1:])
    if argv and argv[0] == "patterns":
        return run_module("homm3.analysis.patterns", *argv[1:])
    if argv and argv[0] == "helper-search":
        return run_module("homm3.analysis.helper_search", *argv[1:])
    if argv and argv[0] == "compgen-search":
        return run_module("homm3.analysis.compgen_search", *argv[1:])
    if argv and argv[0] == "null-constants":
        return run_module("homm3.analysis.null_constants", *argv[1:])
    if argv and argv[0] == "default-args":
        return run_module("homm3.analysis.default_args", *argv[1:])
    if argv and argv[0] == "clean":
        return run_module("homm3.clean", *argv[1:])
    if argv and argv[0] == "projects":
        return run_module("homm3.projects", *argv[1:])

    ap = argparse.ArgumentParser(
        prog="homm3", description=__doc__,
        formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="command")

    sub.add_parser("victor", add_help=False,
                   help="execute Victor resource comparisons (homm3 victor --help)")
    sub.add_parser("rmg", add_help=False,
                   help="retail/candidate whole-map comparisons and rainbow tables (homm3 rmg --help)")

    sub.add_parser("worktree", add_help=False,
                   help="create/remove a linked worktree ready for `build --fast` "
                        "(homm3 worktree --help)")
    sub.add_parser("land", add_help=False,
                   help="rebase, run every gate and fast-forward push, one lane at a time "
                        "(homm3 land --help)")
    sub.add_parser("ripple", add_help=False,
                   help="what each branch lacks and the step that carries it: export, merge, "
                        "mirror (homm3 ripple --help)")
    sub.add_parser("evidence", add_help=False,
                   help="one-shot matching evidence pass for selectors (homm3 evidence --help)")
    sub.add_parser("placements", add_help=False,
                   help="place shared units' functions in another image "
                        "(homm3 --image KEY placements --help)")
    sub.add_parser("census", add_help=False,
                   help="derive another image's function/vtable/relocation census "
                        "(homm3 --image KEY census --help)")
    sub.add_parser("lint", add_help=False,
                   help="readability warnings for the reconstructed C and C++ (homm3 lint --help)")
    sub.add_parser("type-flow", add_help=False,
                   help="index game declarations and check engine limits and type transfers")
    sub.add_parser("constants", add_help=False,
                   help="value -> named constants index and literal scan (homm3 constants --help)")
    sub.add_parser("debt", add_help=False,
                   help="reconstruction-debt census, one row per category (homm3 debt --help)")
    sub.add_parser("claim-comments", add_help=False,
                   help="gate: no comment between a claim macro and its definition "
                        "(homm3 claim-comments --fix moves them above the claims)")
    sub.add_parser("bool-literals", add_help=False,
                   help="bool where native decorated names say bool; true/false for it "
                        "(homm3 bool-literals --fix rewrites them)")
    sub.add_parser("bool-candidates", add_help=False,
                   help="byte declarations without a decorated name that hold a bool: "
                        "proof and usage tiers (homm3 bool-candidates --help)")
    sub.add_parser("enum-literals", add_help=False,
                   help="enumerators where Dreamcast types a position as an enum "
                        "(homm3 enum-literals --fix rewrites them)")
    sub.add_parser("loc", add_help=False,
                   help="gate: every DC_ADDRESS carries its DC_LOC(line, size); --write "
                        "writes them, --gaps and --sizes report Dreamcast line leads "
                        "(homm3 loc --help)")
    sub.add_parser("native-types", add_help=False,
                   help="declarations whose types differ from the native symbols' "
                        "(homm3 native-types --fix retypes them)")
    sub.add_parser("name-review", add_help=False,
                   help="inventory game declarations, native spelling evidence and "
                        "review decisions (homm3 name-review --help)")
    sub.add_parser("enums", add_help=False,
                   help="enum census, duplicate reports and the enum-reuse ledger check "
                        "(homm3 enums --help)")
    sub.add_parser("helper-search", add_help=False,
                   help="helper bodies pasted in other functions, repeated shapes and "
                        "native call deficits (homm3 helper-search --help)")
    sub.add_parser("default-args", add_help=False,
                   help="forwarding overloads that were default arguments, uniform "
                        "trailing constants and native overload sets "
                        "(homm3 default-args --help)")
    sub.add_parser("patterns", add_help=False,
                   help="image-wide sweeps: calling conventions, profile flags, /Ob1 "
                        "expansion, loop shapes, constructor stores (homm3 patterns --help)")

    p = sub.add_parser("init", help="one-time local setup (executables, symbols, toolchain)")
    p.add_argument("--exe", metavar="PATH",
                   help="retail HEROES3.EXE (otherwise HOMM3_EXE or staged copy)")
    p.add_argument("--dreamcast-exe", metavar="PATH",
                   help="Dreamcast H3.EXE (otherwise HOMM3_DREAMCAST_EXE or staged copy)")
    p.add_argument("--mac-exe", metavar="PATH",
                   help="Classic Mac Heroes_III_raw.pef (otherwise HOMM3_MAC_EXE or staged copy)")
    p.add_argument("--mac-toolchain", metavar="PATH",
                   help="directory with pinned CodeWarrior tools (otherwise HOMM3_MAC_TOOLCHAIN or staged copy)")
    p.add_argument("--mfc-sp3", metavar="DIR",
                   help="with --image: the extracted VS6 SP3 vc98/mfc directory "
                        "(otherwise HOMM3_MFC_SP3 or the staged build/mfc-sp3)")
    p.add_argument("--force", action="store_true", help="re-init the wine prefix")
    p.add_argument("--no-smoke", action="store_true", help="skip the smoke compile")
    p.set_defaults(fn=cmd_init)

    p = sub.add_parser("configure", help="regenerate build.ninja + objdiff.json")
    p.set_defaults(fn=cmd_configure)

    sub.add_parser("warnings", add_help=False,
                   help="fresh Clang/VC6 warning report (homm3 warnings --help)")
    sub.add_parser('compare', add_help=False, help='compare existing objects without compiling or banking scores')
    sub.add_parser('verify', add_help=False,
                   help='data-relocs / data-access / data-coverage / data-tu-order / library-data-refs / library-code / library-closure / generated-code / link-diff / bss-order / icf-array / icf-native / icf-survivors / icf-variants / rtti')

    p = sub.add_parser(
        "build", help="compile + delink + report + evidence/source gates")
    p.add_argument("--fast", action="store_true",
                   help="inner loop: normally supply a TU; stop after the objdiff %% line")
    p.add_argument("--data", action="store_true",
                   help="full build: also refresh the complete byte accounting")
    p.add_argument("--write-placements", action="store_true",
                   help="full build: write each editor image's placements table after "
                        "its compile instead of failing a stale one (homm3 land)")
    p.add_argument("--skip-image", action="append", metavar="KEY",
                   help="full build: do not build this pinned editor image (repeatable; "
                        "the summary names it). Without it a missing image input fails")
    p.add_argument("ninja_args", nargs=argparse.REMAINDER,
                   help="manifest TU names or Ninja targets/arguments")
    p.set_defaults(fn=cmd_build)

    p = sub.add_parser("labels", help="source macros -> per-TU claim "
                       "fragments (homm3.retail_labels.source)")
    p.add_argument("--unit", action="append",
                   help="extract one unit (repeatable)")
    p.add_argument("--all", action="store_true",
                   help="extract every src/ unit")
    p.add_argument("--selftest", action="store_true",
                   help="run the completeness gate's negative control")
    p.set_defaults(fn=cmd_labels)

    p = sub.add_parser("model", help="the one label join -> symbol_names.csv "
                       "+ compgen_claims.tsv (homm3.model)")
    p.set_defaults(fn=cmd_model)

    p = sub.add_parser("delink", help="the delink loop: labels -> model -> "
                       "synth PDB -> vostok -> normalized targets "
                       "(homm3.build.delink)")
    p.add_argument("--unit", action="append",
                   help="refresh selected source labels without the global "
                        "label self-test/completeness gate (repeatable)")
    p.set_defaults(fn=cmd_delink)

    p = sub.add_parser("source-ownership", add_help=False,
                       help="validate CodeView definition ownership and order")
    p.add_argument("ownership_args", nargs=argparse.REMAINDER)
    p.set_defaults(fn=lambda args: run_module("homm3.match.source_ownership", *args.ownership_args))

    p = sub.add_parser("source-inventory", add_help=False,
                       help="reconcile DC and authored functions in both directions")
    p.add_argument("inventory_args", nargs=argparse.REMAINDER)
    p.set_defaults(fn=lambda args: run_module("homm3.match.source_inventory", *args.inventory_args))

    sub.add_parser("status", add_help=False,
                   help="objdiff scoreboard + checkpoint ledger (homm3 status --help)")

    p = sub.add_parser("sema", help="read-only navigation: xref / diff / "
                       "disasm / rva / strings (homm3.sema, logged)")
    p.add_argument("sema_args", nargs=argparse.REMAINDER)
    p.set_defaults(fn=cmd_sema)

    p = sub.add_parser("dreamcast", add_help=False,
                       help="Dreamcast CodeView source-shape tools: "
                       "show / lines / asm / find / gaps / inline-clues / stats / structure / audit")
    p.add_argument("dreamcast_args", nargs=argparse.REMAINDER)
    p.set_defaults(fn=cmd_dreamcast)

    sub.add_parser("mac", add_help=False,
                   help="Classic Mac exact target: labels / show / disasm / diff / build")

    p = sub.add_parser("vc6", help="compiler model + solvers: argv / il-diff / "
                       "predict-inline / why-reg / oracle / check (homm3.vc6)")
    p.add_argument("vc6_args", nargs=argparse.REMAINDER)
    p.set_defaults(fn=cmd_vc6)

    p = sub.add_parser("hypotheses", help="compile and rank JSON source-hypothesis batches")
    p.add_argument("hypotheses_args", nargs=argparse.REMAINDER)
    p.set_defaults(fn=cmd_hypotheses)

    p = sub.add_parser("link", help="candidate link (layout study)")
    p.add_argument("link_args", nargs=argparse.REMAINDER)
    p.set_defaults(fn=cmd_link)

    sub.add_parser("clean", add_help=False,
                   help="derive the clean source tree without decomp machinery "
                        "(homm3 clean --help)")

    sub.add_parser("projects", add_help=False,
                   help="the reconstructed Visual C++ 6 workspace and project files "
                        "(homm3 projects --help)")

    p = sub.add_parser("distclean", help="nuke build/ + stray root artifacts")
    p.set_defaults(fn=cmd_distclean)

    args = ap.parse_args(argv)
    if not getattr(args, "fn", None):
        ap.print_help()
        return 0
    return args.fn(args)


def _select_image(argv: list[str]) -> list[str]:
    """Strip a leading `--image KEY` / `--image=KEY` and export it as
    $HOMM3_IMAGE before any module reads the image (homm3.core.images). Child
    processes inherit the selection."""
    from homm3.core import images
    key = None
    if argv[:1] == ["--image"] and len(argv) > 1:
        key, argv = argv[1], argv[2:]
    elif argv and argv[0].startswith("--image="):
        key, argv = argv[0].split("=", 1)[1], argv[1:]
    if key is not None:
        if key not in images.images(ROOT):
            print(f"[homm3] unknown image {key!r}; pinned images: "
                  f"{', '.join(images.images(ROOT))}", file=sys.stderr)
            raise SystemExit(1)
        os.environ[images.IMAGE_ENV] = key
    return argv


def main(argv: list[str] | None = None) -> int:
    argv = list(sys.argv[1:] if argv is None else argv)
    argv = _select_image(argv)
    from homm3.core import usage
    import shlex
    image = os.environ.get("HOMM3_IMAGE")
    shown = ["homm3", *([f"--image={image}"] if image and image != "game" else []), *argv]
    # Analysis rc=1 means an answered difference. Build/init and the other
    # pipeline commands use rc=1 for failure.
    failure_rc = 2 if argv and argv[0] in {"sema", "vc6", "dreamcast", "mac", "rmg", "victor"} else 1
    # `dreamcast audit` answers coverage gaps with 3 (gaps) or 4 (findings + gaps).
    audit = argv[:2] == ["dreamcast", "audit"]
    return usage.run_logged(
        _dispatch, argv,
        lambda rc, **meta: usage.append(ROOT / "build/homm3_usage.log",
                                       shlex.join(shown), rc, **meta),
        failure_rc=failure_rc, scope="cli",
        difference_codes=(3, 4) if audit else ())


if __name__ == "__main__":
    sys.exit(main())
