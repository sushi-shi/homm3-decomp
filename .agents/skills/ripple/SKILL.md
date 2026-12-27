---
name: ripple
description: Carry reconstruction, shared engine or New World changes through the repository branches with `homm3 ripple` and report what is behind. Use after landing, when publishing or exporting, when asked whether the branches are in step, or when a fix turns up downstream.
---

# Ripple a change outward

[config/branches.toml](../../../config/branches.toml) defines the branches
and checks. See [the tool guide](../../../docs/tooling/ripple.md) for all
edges. Engine and New World each have planned ERA, HotA and HD variants.

```text
decomp --export--> source --merge--> engine --merge--> new-world
   +--report--> SoD, Loki
```

Start a reconstruction, matching tool or export fix on `decomp-complete-4.0`.
The generated `source-complete-4.0` proves the exact game link and never
takes hand edits. Small C++ cleanups, type safety and C++17 work go directly
to `engine-complete-4.0`. Keep Complete behavior, file formats, network
compatibility and original bugs by default. Put a fix of an original bug behind
`HOMM3_FIX_BUGS`, off by default, and check both settings. Large-scale
refactoring and work on the platforms belong on `new-world`. Keep the original
gameplay on both branches. Send fixes found downstream to the branch that owns
the affected behavior.

## Order

1. Run `homm3 ripple status --fetch` in the checkout of `decomp-complete-4.0`.
2. Publish the change on its owning branch. For decomp work, run `export`,
   `merge engine`, then `merge new-world`. For a published engine edit, run
   `merge new-world`. Each step needs its upstream pushed before `--push`.
   Then close by hand the issues that the change fixes: GitHub does it only for
   commits on the default branch.
3. Chinese SoD is finished. Report it, Loki and planned branches without
   acting on them.
4. Finish with `homm3 ripple status --fetch`. It exits 0 when all branches
   are level.

## Source (export)

In a clean checkout of the `decomp-complete-4.0` branch itself:

```sh
nice -n 19 homm3 ripple export          # generate, publish locally, check a fresh clone
nice -n 19 homm3 ripple export --push   # the same, then a fast-forward push
```

The checks prove that a fresh clone of the generated tree builds the
byte-exact game (`nix run .#exact`, SHA-256 `be59a088…`) and that the
default build and all three programs build from it. On a failure the local
source branch is put back and the clone stays under
`build/ripple/export-*/clone`: find the cause there, fix it in the decomp
source or the generator (`scripts/homm3/clean`) on decomp, land it and
export again. Never commit to the source branch.

## Engine and New World (merges)

```sh
homm3 ripple merge engine --push
homm3 ripple merge new-world --push
```

Omit `--push` for a local run. Both branches are hand-edited. Each merges
its immediate upstream, then builds the game and both editors with
`nix run . -- all`. New World also runs `nix flake check` for the Linux game
and its tests, and `cargo test --locked` in `nix develop` when
`tools/Cargo.toml` exists. Changed machine code is allowed on both. Check
behavior and file compatibility for the affected code.

Source keeps the original integer types and the engine names them by size.
Merge source changes in game code with the engine's own script,
`tools/fixed_ints.py merge source-complete-4.0`, as
[ripple.md](../../../docs/tooling/ripple.md#merge) describes. Then run
`homm3 ripple merge engine --push` to check and publish the result.

On conflicts, keep the intent of both changes. Adapt source fixes to
engine refactors in `build/ripple/merge-engine`. Carry those changes into
New World's implementations in `build/ripple/merge-new-world`. Never replace
a whole branch with the exported tree. Commit the resolution in that
checkout and repeat the same command for the checks and push.

The receiving branch keeps its `README.md` and `AGENTS.md`. When the command
says that the upstream changed one, carry over by hand what applies.

## Never

- Edit or commit to `source-complete-4.0` by hand.
- Open a pull request without `--base`. GitHub's default branch is the generated
  `source-complete-4.0`.
- Force-push `decomp-complete-4.0`, `source-complete-4.0`, `engine-complete-4.0`,
  or `new-world`, or push one around `homm3 ripple` before its check has run.
- Act on Chinese SoD, on Loki or on a planned branch.

## Report

Per edge: what moved and from which commit to which (`old..new`, pushed or
local), the checks that ran and their result, and what is still behind and
why (a conflict waiting in `build/ripple/...` or a failed check). End with the last
`homm3 ripple status` output.
