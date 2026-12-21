---
name: ripple
description: Carry reconstruction, shared engine or New World changes through the repository branches with `homm3 ripple` and report what is behind. Use after landing, when publishing or exporting, when asked whether the branches are in step, or when a fix turns up downstream.
---

# Ripple a change outward

[config/branches.toml](../../../config/branches.toml) defines the branches
and checks. See [the tool guide](../../../docs/tooling/ripple.md) for all
edges, including the planned ERA, HotA and HD branches off engine and the
planned ERA and HotA variants of New World.

```text
decomp --export--> source --merge--> engine --merge--> new-world
   +--mirror--> SoD
   +--report--> Loki
```

Start a reconstruction, matching tool or export fix on `decomp-complete-4.0`.
The generated `source-complete-4.0` proves the exact game link and never
takes hand edits. Small C++ cleanups, type safety and C++17 work go directly
to `engine-complete-4.0`. Keep Complete behavior, file formats, network
compatibility and original bugs by default. Gate targeted fixes behind
opt-in compile-time switches and check both settings. New features,
platforms and deliberate compatibility changes belong on `new-world`.
Send fixes found downstream to the branch that owns the affected behavior.

## Order

1. Run `homm3 ripple status --fetch` in the matching checkout.
2. Publish the change on its owning branch. For decomp work, run `export`,
   `merge engine`, then `merge new-world`. For a published engine edit, run
   `merge new-world`. Each step needs its upstream pushed before `--push`.
3. SoD depends only on decomp. Report Loki and planned branches without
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
`nix run . -- all`. New World also runs `cargo test --locked` in
`nix develop` when `tools/Cargo.toml` exists. Changed machine code is allowed on both.
Check behavior and file compatibility for the affected code.

On conflicts, keep the intent of both changes. Adapt source fixes to
engine refactors in `build/ripple/merge-engine`. Carry those changes into
New World's implementations in `build/ripple/merge-new-world`. Never replace
a whole branch with the exported tree. Commit the resolution in that
checkout and repeat the same command for the checks and push.

## SoD (mirror)

```sh
homm3 ripple mirror decomp-sod-chs-3.1          # the worklist
homm3 ripple mirror decomp-sod-chs-3.1 --apply  # cherry-pick the whole commits
```

`--apply` checks the local SoD branch out in `build/ripple/mirror-sod`
(it must not be checked out anywhere else) and adds each commit's
`(from Complete <hash>)` line. Where it stops, act in that checkout, then
run `--apply` again:

- **conflict:** keep SoD's version-specific hunks and take the shared
  change, reviewed against `docs/versions/sod-3.1-chs.md`; a newly verified
  difference goes into the version notes in the same commit. `git
  cherry-pick --continue` (the message already has its from line).
- **partial pick:** `git show <hash>`; confirm the shared files stand alone
  without the excluded ones, then run the two printed commands.
- **empty pick:** SoD has the change already; `git commit --allow-empty
  --no-edit` records it as carried.
- **merge with its own changes:** carry the resolution by hand.

Then the gate, which only a SoD worktree can run (`homm3 worktree new PATH
-b lane/sod-ripple --from decomp-sod-chs-3.1`): `homm3 odbuild score UNIT
...` for every unit the carried commits touch (a header: every unit that
includes it) against `config/od_baseline.tsv`. No function may drop. When
one does, leave the hunk that drops it out of the SoD commit, say so in the
commit message, and report the function, its scores and the hunk. Only
after the gate does the coordinator push SoD, with a plain fast-forward
`git push`; `homm3 ripple` never pushes it.

## Never

- Edit or commit to `source-complete-4.0` by hand.
- Force-push `decomp-complete-4.0`, `source-complete-4.0`, `engine-complete-4.0`,
  `new-world` or `decomp-sod-chs-3.1`, or push one around `homm3 ripple` before its check
  has run.
- Carry into SoD what the mirror's rules exclude: editor applications and
  inventories, the Rust programs, Complete's README and score ledgers
  (`config/match_baseline.tsv`, `config/link_state.tsv`).
- Act on Loki or on a planned branch.

## Report

Per edge: what moved and from which commit to which (`old..new`, pushed or
local), the checks that ran and their result, and what is still behind and
why (a conflict waiting in `build/ripple/...`, a partial pick, a failed
check, a SoD function that drops and the hunk left out). End with the last
`homm3 ripple status` output.
