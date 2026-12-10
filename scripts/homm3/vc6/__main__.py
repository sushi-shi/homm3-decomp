#!/usr/bin/env python3
"""homm3 vc6 - predictive model of the VC6 SP3 compiler + match-loop solvers.

The retail image is matched by whatever CL/C1XX/C2 actually do. This area
reverse-engineers that behaviour and turns it into predictions, so a residual
is diagnosed by the model instead of a blind spelling sweep.

Subcommands
-----------
  argv [--flags "<cl flags>" | --unit <tu>] [--pass c1|c2] [--verify]
        Decode the CL.EXE option-spec table: what per-pass argv C1XX and C2
        receive for a command line. --verify checks against the shim log.
  il-diff <srcA> <srcB> [--flags ...] [--fn NAME]      (phase 1)
        Compile both, diff the C1XX->C2 IL at record granularity.
  cb UNIT|SOURCE [--fn TEXT] [--explain [--tuples]] | cb --verify all
        The front end's inline cost per function (the IL tuple count C2
        reads as cb) and its save bit, with a per-source-line breakdown.
  predict-inline SELECTOR [--against SELECTOR]        (phase 3)
        Per-call-site expand/call decisions with the budget trajectory.
  force SELECTOR [--rule OWNER,CALLEE,N,E|K ...]
        Override C2's per-site inline decision over one frozen IL capture.
  reach SELECTOR
        Force retail's observable inline decisions; classify the wall.
  why-reg SELECTOR                                   (phase 0 v1)
        Which known knob moves a divergent register binding toward retail.
  oracle <subsystem> [--probe NAME | --all]
        Ground-truth runner: compile a probe with the real compiler, read
        back the fact the model predicts.
  atlas --regen                                         (phase 2)
        Headless-Ghidra C2 TU/globals map -> build/vc6/.
  tryblocks
        Retail's CATCH-SCOPE census, read straight off the image's
        `_s_FuncInfo` records: every function with nTryBlocks > 0, each try
        block's [tryLow, tryHigh] state range, the type each arm catches
        and the catch funclet addresses. A body where retail has a try and
        we have none is a target, not an inliner wall.
  state-sweep [--trials 30] [--jobs 4] [--bank]
        Add 5-10 unused headers once per TU, score every function in TUs with
        MAX < HIST rows or rows a scored `compile-m --score` prediction shows
        a better state for, reproduce gains, and optionally bank MAX.
  states SELECTOR | UNIT --fn SELECTOR [--knob ...] [--with NAME=VALUE]
        The compiler state oracle: score the function under patched C1XX/C2
        states and name the states that reproduce retail (state-oracle.md).
  check [--argv|--il|--inline|--reg|--locator|--all]
        The gates (each ships a negative control).

rc: 0 = agrees / answered, 1 = disagrees / answered-NO, 2 = error.
Every invocation appends one line to build/homm3_vc6.log.
"""
from __future__ import annotations

import argparse
import sys

from homm3.vc6 import _common


def _solver_arguments(parser):
    parser.add_argument("src", nargs="?", metavar="SELECTOR|SOURCE",
                        help="retail VA/RVA, symbol, Class::method, bare name, "
                             "or UNIT:SELECTOR; alternatively SOURCE or TU --fn SELECTOR")
    parser.add_argument("--fn", metavar="SELECTOR",
                        help="function selector when supplying a source file")
    reference = parser.add_mutually_exclusive_group()
    reference.add_argument("--against", metavar="SELECTOR",
                           help="override the inferred retail reference")
    reference.add_argument("--against-src", metavar="FILE",
                           help="compile a reference source instead of using retail")


def _build_parser() -> argparse.ArgumentParser:
    ap = argparse.ArgumentParser(
        prog="homm3 vc6", description=__doc__,
        formatter_class=argparse.RawDescriptionHelpFormatter)
    ss = ap.add_subparsers(dest="cmd", required=True)

    pa = ss.add_parser("argv", help="per-pass argv from the CL spec table")
    src = pa.add_mutually_exclusive_group()
    src.add_argument("--flags", help='a full CL command line, e.g. "/O2 /Ob2 /Gr"')
    src.add_argument("--unit", help="resolve a units.toml unit's flag profile")
    pa.add_argument("--pass", dest="which", choices=["c1", "c2"],
                    help="show only one pass's argv")
    pa.add_argument("--verify", action="store_true",
                    help="compare the model against the shim-logged actuals")
    pa.add_argument("--json", action="store_true")

    pi = ss.add_parser("il-diff", help="record-granular C1XX->C2 IL diff")
    pi.add_argument("srcA")
    pi.add_argument("srcB")
    pi.add_argument("--flags", default="")
    pi.add_argument("--fn")
    pi.add_argument("--json", action="store_true")

    pl = ss.add_parser("il-locals", help="candidate local symbols from recorded function-body offsets")
    pl.add_argument("unit", help="unit in config/units.toml")
    pl.add_argument("--fn", required=True, help="exact mangled name or unique function-name substring")

    pcb = ss.add_parser("cb", help="C1XX inline cost (IL tuple count) per function, "
                        "with a per-line breakdown")
    pcb.add_argument("target", nargs="+", help="unit in config/units.toml, or a source file "
                     "(compiled with its unit's profile, else the game profile); "
                     "with --verify several units, or `all`")
    pcb.add_argument("--verify", action="store_true",
                     help="only check every recorded body's tuple count against its gl cost")
    pcb.add_argument("--fn", help="mangled or demangled name substring")
    pcb.add_argument("--explain", action="store_true", help="cost per source line")
    pcb.add_argument("--tuples", action="store_true", help="with --explain: list each line's tuples")
    pcb.add_argument("--json", action="store_true")

    pp = ss.add_parser("predict-inline", help="inline-structure divergence "
                       "(which callees retail inlines vs we do)")
    _solver_arguments(pp)
    pp.add_argument("--json", action="store_true")
    pp.add_argument("--trace", action="store_true",
                    help="capture live C2 inline budgets with a byte-identity gate")
    pp.add_argument("--no-build", action="store_true",
                    help="use the last built manifest object without a source/header refresh")
    pp.add_argument("--tu", metavar="UNIT",
                    help="trace every root of UNIT in one C2 pass and list the roots "
                         "whose retained calls differ from retail (no SELECTOR)")
    pp.add_argument("--filter", metavar="TEXT", default="?",
                    help="--tu: trace only roots whose decorated name contains TEXT")
    pp.add_argument("--root", metavar="TEXT",
                    help="--tu: print every budget test of the roots matching TEXT")
    pp.add_argument("--callee", metavar="TEXT",
                    help="--tu: print every budget test of callees matching TEXT, by root")
    pp.add_argument("--add", metavar="INDEX:COUNT", action="append", default=[],
                    help="--tu --root: replay with COUNT free sites inserted after trace "
                         "site INDEX and print the decisions that change")
    pp.add_argument("--remove", metavar="INDEX", type=int, action="append", default=[],
                    help="--tu --root: replay without trace site INDEX (repeatable)")
    pp.add_argument("--cost", metavar="CALLEE:CB", action="append", default=[],
                    help="--tu --root: replay with every site of callees containing "
                         "CALLEE costing CB (repeatable)")
    pp.add_argument("--cb", type=int, metavar="N",
                    help="--tu --root: replay with the root's cb (budget 2 x cb) set to N")
    pp.add_argument("--cb-window", action="store_true",
                    help="--tu: for each diverging root, the root cb ranges whose replay "
                         "gives exactly retail's call-count differences")
    pp.add_argument("--solve", action="store_true",
                    help="--tu: search the fewest site/cost edits (root cb, free sites "
                         "inserted, a site removed, a callee's cb) whose replay gives "
                         "retail's retained calls; with --root, only matching roots")
    pp.add_argument("--load", metavar="JSON",
                    help="--tu --solve: reuse a saved `--tu UNIT --json` trace instead "
                         "of tracing again")
    pp.add_argument("--max-edits", type=int, default=2, choices=(1, 2, 3),
                    help="--solve: largest edit set searched (default 2; 3 adds a greedy "
                         "third edit to the best pairs)")
    pp.add_argument("--max-insert", type=int, default=12, metavar="K",
                    help="--solve: most free sites one insertion adds (default 12)")
    pp.add_argument("--top", type=int, default=6, metavar="N",
                    help="--solve: hypotheses reported per root (default 6)")
    pp.add_argument("--seconds", type=float, default=60.0, metavar="S",
                    help="--solve: search time limit per root (default 60)")
    pp.add_argument("--json-out", metavar="FILE",
                    help="--solve: also write the hypotheses as JSON to FILE")

    pw = ss.add_parser("why-reg", help="which knob fixes a register binding")
    _solver_arguments(pw)
    pw.add_argument("--model", action="store_true",
                    help="v2: RE'd-allocator model path (predicts the ONE "
                         "creation-order edit) instead of the guided sweep")
    pw.add_argument("--tries", type=int, default=1,
                    help="v2: model-proposed candidates to compile (default 1)")
    pw.add_argument("--il-order", action="store_true",
                    help="v2: show candidate front-end local-handle order")

    pw.add_argument("--json", action="store_true")

    pf = ss.add_parser("force", help="override C2 inline decisions for one function "
                       "over a frozen IL capture (inertness-gated)")
    pf.add_argument("target", help="retail VA/RVA, symbol or UNIT:SELECTOR")
    pf.add_argument("--rule", action="append", metavar="OWNER,CALLEE,N,E|K",
                    help="name substrings ('*' = any), 1-based occurrence (0 = all), "
                         "E expand / K keep the call")

    pre = ss.add_parser("reach", help="force retail's observable inline decisions; "
                        "classify an inline-state wall")
    pre.add_argument("target", help="retail VA/RVA, symbol or UNIT:SELECTOR")
    pre.add_argument("--iterations", type=int, default=6)
    pre.add_argument("--json", action="store_true")

    pra = ss.add_parser("reach-all", help="batch reach over a TSV of retail VAs "
                        "(first column; rmg/zlib units skipped)")
    pra.add_argument("list")
    pra.add_argument("--jobs", type=int, default=4)
    pra.add_argument("--iterations", type=int, default=6)
    pra.add_argument("--limit", type=int, default=0)

    prr = ss.add_parser("reg-reach", help="greedy search over C2's eligible global "
                        "register choices toward retail; classify a regalloc-state wall")
    prr.add_argument("target")
    prr.add_argument("--with-inline", action="store_true",
                     help="first apply the inline rules `reach` derives")
    prr.add_argument("--iterations", type=int, default=6)
    prr.add_argument("--passes", type=int, default=2)

    pct = ss.add_parser("color-trace", help="C2's global register assignment for one "
                        "function: order, priority, eligible registers, costs; --probe "
                        "names each group by its footprint and scores it against retail")
    pct.add_argument("target", nargs="?")
    pct.add_argument("--probe", action="store_true",
                     help="force each decision to its next eligible register to find "
                     "its instructions (one replay per decision)")
    pct.add_argument("--no-retail", action="store_true",
                     help="with --probe, skip scoring the alternatives against retail")
    pct.add_argument("--save", metavar="NAME",
                     help="keep the report as build/vc6/color-trace/NAME.json")
    pct.add_argument("--compare", nargs=2, metavar=("A", "B"),
                     help="line up two saved reports by footprint")
    pct.add_argument("--verbose", action="store_true",
                     help="list each probed group's moved instructions")
    pct.add_argument("--show", metavar="NAME", help="print a saved report verbosely")
    pct.add_argument("--only", metavar="K,K", help="probe only these decision numbers")
    pct.add_argument("--priority", action="store_true",
                     help="also trace how C2 accumulated each group's priority, block by block")

    pra = ss.add_parser("reg-reach-all", help="batch reg-reach over a VA list, reusing "
                        "each function's saved inline rules")
    pra.add_argument("list")
    pra.add_argument("--jobs", type=int, default=4)
    pra.add_argument("--passes", type=int, default=1)
    pra.add_argument("--max-trials", type=int, default=120)
    pra.add_argument("--mode", choices=("register", "merge"), default="register",
                     help="merge: run merge-reach (tail-merge vetoes) instead")

    pmr = ss.add_parser("merge-reach", help="greedy veto search over C2's tail merges "
                        "toward retail; classify a tail-merge wall")
    pmr.add_argument("target")
    pmr.add_argument("--passes", type=int, default=3)

    pva = ss.add_parser("variants", help="distinct assemblies of one unchanged body "
                        "across real context channels; is retail among them?")
    pva.add_argument("target")
    pva.add_argument("--max-replays", type=int, default=80)
    pva.add_argument("--jobs", type=int, default=6)
    pva.add_argument("--against", help="also test membership of this object's copy")
    pva.add_argument("--decl-classes", type=int, default=4)
    pvaa = ss.add_parser("variants-all", help="classify a wall list (first TSV column = VA): "
                         "retail reachable by context vs source wrong")
    pvaa.add_argument("list")
    pvaa.add_argument("--max-replays", type=int, default=60)
    pvaa.add_argument("--jobs", type=int, default=8)
    pvaa.add_argument("--limit", type=int, default=0)
    pvaa.add_argument("--inner-jobs", type=int, default=3,
                      help="parallel compiles/replays inside one function")
    pvaa.add_argument("--decl-classes", type=int, default=3,
                      help="declaration-offset classes that get their own phase/cost sweep")

    pst = ss.add_parser("state", help="read the unrelated-edit state (phase flag, handle "
                        "base) each function of a unit receives")
    pst.add_argument("target", help="unit, or a function selector")
    pcm = ss.add_parser("compile-m", help="compile a unit once and emit, for every function, "
                        "the M assemblies it takes across the unrelated-edit states")
    pcm.add_argument("target", help="unit, or a function selector (its unit, filtered)")
    pcm.add_argument("--function", help="only print this function")
    pcm.add_argument("--offsets", type=int, default=64, help="declaration offsets 0..N-1")
    pcm.add_argument("--jobs", type=int, default=6)
    pcm.add_argument("--against", help="object whose copies are checked for membership")
    pcm.add_argument("--score", action="store_true", help="score each distinct assembly with "
                     "the build's objdiff; state-sweep targets rows a scored state improves")
    pfz = ss.add_parser("fuzz-verify", help="compile randomly edited copies (unrelated edits "
                        "only) and check every original function lands in its predicted set")
    pfz.add_argument("target", help="unit, or a function selector")
    pfz.add_argument("--function")
    pfz.add_argument("--edits", type=int, default=50)
    pfz.add_argument("--seed", type=int, default=1)
    pfz.add_argument("--jobs", type=int, default=6)
    pfz.add_argument("--reuse", action="store_true", help="reuse the unit's compile-m.json")

    pwl = ss.add_parser("compile-m-walls", help="compile-m every unit of a wall list and test "
                        "whether retail is among each wall's M assemblies")
    pwl.add_argument("list")
    pwl.add_argument("--jobs", type=int, default=10)
    pwl.add_argument("--reuse", action="store_true")
    pwl.add_argument("--limit", type=int, default=0)

    psc = ss.add_parser("state-scan", help="compile every in-scope unit 1-to-M one state axis at "
                        "a time, score every assembly with objdiff and rank the functions a "
                        "reachable state would improve")
    psc.add_argument("units", nargs="*")
    psc.add_argument("--jobs", type=int, default=8)
    psc.add_argument("--reuse", action="store_true",
                     help="reuse scored compile-m.json files and append to scan.jsonl")
    psc.add_argument("--offset-units", help="JSON object whose keys are the units a handle "
                     "census found offset-sensitive; other units skip the offset axis")
    prk = ss.add_parser("rtti-keys", help="the class symbols a unit's RTTI groups are "
                        "ordered by: compile through the heap-dump shim and print each "
                        "flush's classes with key, retail address and near/far distance")
    prk.add_argument("unit")
    pso = ss.add_parser("states", help="compiler state oracle: score one function under "
                        "patched C1XX/C2 states (handles, phase, inline budget, scratch "
                        "rotation, coloring, C1XX heap) and name the states that give retail")
    pso.add_argument("target", help="function selector, or a unit with --fn "
                     "(a unit alone with --knob heap)")
    pso.add_argument("--fn", help="function selector inside TARGET's unit")
    pso.add_argument("--image", help="image key (same as the global homm3 --image)")
    pso.add_argument("--knob", help="comma list of handles,phase,inline,rotate,color,linkage,"
                     "priority,heap (default all but heap)")
    pso.add_argument("--with", dest="with_", action="append", metavar="NAME=VALUE",
                     help="fix a state for every probe: cb=N, handles=[H0HEX:]K, phase=P, "
                     "linkage=SYMBOL:extern|ref|static, rename=OLD:NEW, "
                     "rotate=N:D[,..], reg=K:R[,..], prio=HANDLEHEX:DELTA[,..] (repeatable)")
    pso.add_argument("--jobs", type=int, default=6)
    pso.add_argument("--offsets", type=int, default=64, help="handle shifts 0..N-1")
    pso.add_argument("--positions", type=int, default=4,
                     help="positional handle sweeps before the first N later clusters")
    pso.add_argument("--cb-range", metavar="LO:HI[:STEP]",
                     help="also run real C2 at these root costs")
    pso.add_argument("--rotate-range", metavar="LO:HI", help="scratch requests to probe")
    pso.add_argument("--heap-range", metavar="LO:HI[:STEP]",
                     help="heap pads in bytes (default 0:16384:256)")
    pso.add_argument("--prio-sweep", metavar="HANDLEHEX:LO:HI",
                     help="priority: also sweep this group's priority delta")
    pso.add_argument("--watch", action="append", metavar="TEXT",
                     help="heap: report the object positions of functions containing TEXT")
    pso.add_argument("--json", action="store_true")
    pmu = ss.add_parser("il-mutate", help="edit one function's captured IL (duplicate, delete "
                        "or move tuples) and replay C2: which IL gives retail's bytes")
    pmu.add_argument("target", help="function selector")
    pmu.add_argument("--list", action="store_true", help="print the body's tuples by index")
    pmu.add_argument("--lines", metavar="A:B", help="source lines to list or to run a family on")
    pmu.add_argument("--edit", action="append", metavar="dup:I:J[@K]|del:I:J|move:I:J@K|ins:K:HEX",
                     help="one combined variant of these edits (repeatable)")
    pmu.add_argument("--local", action="append", metavar="NAME:TYPE@LOCAL",
                     help="new local (int, unsigned or pointer) in LOCAL's scope, for ins edits")
    pmu.add_argument("--label", action="append", metavar="NAME[:SCOPE]",
                     help="new label symbol, for ins edits")
    pmu.add_argument("--family", help="dup, del, swap (expression statements) or unscope "
                     "(scope pairs) on --lines, one variant per edit")
    pmu.add_argument("--priority", type=int, default=0, metavar="N",
                     help="also trace each variant's first N coloring decisions "
                     "(priority, handle/tie key, register)")
    pmu.add_argument("--jobs", type=int, default=6)
    pmu.add_argument("--json", action="store_true")
    pim = ss.add_parser("impact", help="predict which functions a source edit moves and "
                        "through which state (phase, callee order, handle offset)")
    pim.add_argument("unit")
    pim.add_argument("edit", nargs="?", help="swap-include:A:B | insert:LINE:TEXT | "
                     "move:VA:before:VA | remove:VA (omit for the compile-order report)")
    pim.add_argument("--verify", action="store_true", help="compile the edit once and compare")

    ppc = ss.add_parser("phase-census", help="per unit: which functions the phase flag moves, "
                        "which value retail needs, and which function each order compiles first")
    ppc.add_argument("units", nargs="*")
    ppc.add_argument("--jobs", type=int, default=6)

    pcv = ss.add_parser("cover", help="C2 function-entry hit counts for scratch TUs; "
                        "with several sources, print the entries whose counts differ")
    pcv.add_argument("sources", nargs="+")
    pcv.add_argument("--functions", help="TSV of C2 entry RVAs (default: atlas raw list)")
    pcv.add_argument("--installed", action="store_true",
                     help="use the already installed trace shim (do not rebuild/restore)")

    pr = ss.add_parser("trace-registers", help="passive temporary-register stores, gated by object identity")
    pr.add_argument("unit", help="unit in config/units.toml")
    pr.add_argument("--fn", required=True, help="function-name substring")

    pb = ss.add_parser("why-branch", help="which control-flow spelling "
                       "reproduces retail's jumps")
    _solver_arguments(pb)
    pb.add_argument("--json", action="store_true")

    po = ss.add_parser("oracle", help="real-compiler ground-truth runner")
    po.add_argument("subsystem")
    po.add_argument("--probe")
    po.add_argument("--all", action="store_true")
    po.add_argument("--json", action="store_true")

    pt = ss.add_parser("atlas", help="headless-Ghidra C2 map -> build/vc6")
    pt.add_argument("--regen", action="store_true")

    pa = ss.add_parser("disasm", help="labeled pinned C2.DLL assembly and references")
    pa.add_argument("target", help="C2 RVA, VA, Ghidra name, or documented role")
    pa.add_argument("--range", help="end-exclusive offsets from target, e.g. +0:+0x80")
    pa.add_argument("--refs", action="store_true", help="show incoming code references")
    pa.add_argument("--verbose", action="store_true", help="include instruction bytes")

    pab = ss.add_parser("ab", help="RTM-vs-SP3 generation A/B (Track R): "
                        "build-rtm | build-rtm-fe | verify [--gen ...] | "
                        "run [--gen rtm|rtm-fe] [--fn ...] [--all-units] | "
                        "clean")
    pab.add_argument("ab_args", nargs=argparse.REMAINDER)

    pd = ss.add_parser("diagnose", help="classify a residual + route to the "
                       "right solver (register / control-flow / inliner)")
    pd.add_argument("target", help="retail VA/RVA, symbol, Class::method, "
                                  "bare name, or UNIT:SELECTOR")
    pd.add_argument("--run", action="store_true",
                    help="also run the routed solver(s) and show the edit")
    pd.add_argument("--json", action="store_true")

    pr = ss.add_parser("report", help="per-plateau markdown table -> "
                       "build/vc6/plateau-diagnosis.md")
    pr.add_argument("--lo", type=float, default=50.0)
    pr.add_argument("--unit")
    pr.add_argument("--limit", type=int)

    pq = ss.add_parser("queue", help="polish compiled functions by ascending "
                       "banked MAX, excluding banked-exact functions")
    pq.add_argument("--unit", help="restrict to a comma-separated unit list")
    mode = pq.add_mutually_exclusive_group()
    mode.add_argument("--polish", action="store_true",
                      help="polish existing compiled functions (the default)")
    mode.add_argument("--admission", action="store_true",
                      help="list functions without compiled bodies, largest first")
    mode.add_argument("--smallest", action="store_true",
                      help="combine every unmatched target, smallest first")
    pq.add_argument("--diagnose", action="store_true",
                    help="also diagnose every polish target (slower)")
    pq.add_argument("--quiet", action="store_true")
    pq.add_argument("--limit", type=int, default=20, metavar="N",
                    help="maximum ranked functions to display (default 20; 0 = all)")

    ph = ss.add_parser("hypotheses", help="compile and score a Cartesian source-hypothesis manifest")
    ph.add_argument("manifest")
    ph.add_argument("-j", "--jobs", type=int, default=8)
    ph.add_argument("--limit", type=int, default=256)
    ph.add_argument("--keep-top", type=int, default=8)
    ph.add_argument("--output")

    ps = ss.add_parser("state-sweep", help="batch transient TU-state search for "
                       "all MAX < HIST rows and state-reachable rows")
    ps.add_argument("--trials", type=int, default=30,
                    help="random include-set trials per TU (default 30)")
    ps.add_argument("--seed", type=int, default=20260906)
    ps.add_argument("--jobs", type=int, default=4,
                    help="parallel VC6 compiles (default 4)")
    ps.add_argument("--unit", help="optional comma-separated affected TU filter")
    ps.add_argument("--no-state-reachable", dest="state_reachable", action="store_false",
                    help="target only MAX < HIST rows, not rows a scored compile-m "
                    "prediction shows a better state for")
    ps.add_argument("--bank", action="store_true",
                    help="write reproduced improvements to MAX/HIST")

    ss.add_parser("tryblocks", help="retail's catch-scope census: every "
                  "FuncInfo with nTryBlocks > 0, its try extents, catch "
                  "types and funclet addresses")

    pc = ss.add_parser("check", help="the model gates (with negative controls)")
    for g in ("argv", "il", "inline", "reg", "locator"):
        pc.add_argument(f"--{g}", action="store_true")
    pc.add_argument("--all", action="store_true")

    return ap


# subcommand -> (module attribute, function name); imported lazily so a
# half-built area still runs the modules that DO exist.
_TOOLS = {
    "argv": ("argv", "run"),
    "il-diff": ("il", "run_diff"),
    "il-locals": ("il", "run_locals"),
    "cb": ("il_cost", "run"),
    "predict-inline": ("inline_model", "run_predict"),
    "why-reg": ("reg_model", "run_why"),
    "trace-registers": ("register_trace", "run"),
    "force": ("inline_force", "run_force"),
    "reach": ("inline_force", "run_reach"),
    "reach-all": ("inline_force", "run_reach_all"),
    "reg-reach": ("inline_force", "run_register_reach"),
    "reg-reach-all": ("inline_force", "run_register_reach_all"),
    "color-trace": ("color_trace", "run"),
    "cover": ("c2_cover", "run"),
    "state": ("unstable_state", "run_state"),
    "compile-m": ("unstable_state", "run_compile_m"),
    "fuzz-verify": ("unstable_state", "run_fuzz"),
    "compile-m-walls": ("unstable_state", "run_walls"),
    "phase-census": ("unstable_state", "run_phase_census"),
    "state-scan": ("unstable_state", "run_scan"),
    "impact": ("state_impact", "run"),
    "states": ("states", "run"),
    "rtti-keys": ("rtti_keys", "run"),
    "il-mutate": ("il_mutate", "run"),
    "variants": ("context_variants", "run"),
    "variants-all": ("context_variants", "run_all"),
    "merge-reach": ("inline_force", "run_merge_reach"),
    "why-branch": ("flow_model", "run_why"),
    "oracle": ("oracle", "run"),
    "diagnose": ("diagnose", "run"),
    "atlas": ("atlas", "run"),
    "disasm": ("disasm", "run"),
    "report": ("report", "run"),
    "queue": ("queue", "run"),
    "state-sweep": ("tu_state_sweep", "run"),
    "hypotheses": ("hypotheses", "run"),
    "tryblocks": ("tryblocks", "run"),
    "check": ("census", "run_check"),
}


def _dispatch(argv):
    args = _build_parser().parse_args(argv)
    if args.cmd == "ab":
        from homm3.vc6 import genab
        return genab.main(args.ab_args)
    mod_name, fn_name = _TOOLS[args.cmd]
    mod = __import__(f"homm3.vc6.{mod_name}", fromlist=[fn_name])
    return getattr(mod, fn_name)(args) or 0


def main(argv=None) -> int:
    from homm3.core.usage import run_logged
    import shlex
    argv = list(sys.argv[1:] if argv is None else argv)
    cmd = shlex.join(["homm3", "vc6", *argv])
    return run_logged(_dispatch, argv,
                      lambda rc, **meta: _common.log_invocation(rc, cmd, **meta))


if __name__ == "__main__":
    sys.exit(main())
