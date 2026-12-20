---
name: ripple
description: Carry a change outward from decomp-complete-4.0 to the branches made from it (the generated source branch, the port, Chinese SoD) with `homm3 ripple`, and report what is still behind. Use after landing on decomp, when asked to publish, export, release or "ripple" a change, when asked whether the branches are in step, or when a fix turns up on source, the port or SoD.
---

# Ripple a change outward

```text
              decomp ----+---- SoD 3.1 (Chinese)
                 |       +---- Loki 1.0 (Linux editor)
                 v
              source
                 |
     +-------+---+---+-------+
     |       |       |       |
     v       v       v       v
    ERA*   HotA*    HD*    port*
                             |
                         +---+---+
                         |       |
                         v       v
                        ERA*   HotA*
```

`config/branches.toml` is the list of branches and edges and says which of
the starred (planned) ones exist: the port does;
[docs/tooling/ripple.md](../../../docs/tooling/ripple.md) describes each
command. Every change to the game source starts on `decomp-complete-4.0`.
A fix found on source, the port or SoD is made on decomp (a lane from
decomp, landed as usual) and rippled back out; a pull request against
source is retargeted to decomp. Port's own work (the Rust generator,
`tools/`) is made on the port.

## Order

1. `homm3 ripple status --fetch`. Each edge line says what its downstream
   branch lacks; the branch table says what is local and not pushed.
2. Decomp must be pushed first: every other step records or carries decomp
   commits, and `--push` refuses an upstream commit `origin` lacks.
3. Source: `export`, then the port: `merge port`, each pushed before the
   next starts. SoD's mirror depends only on decomp and can run alongside.
4. Loki is reported, never acted on. Planned branches have no step yet.
5. `homm3 ripple status --fetch` again; it exits 0 when everything is level.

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

## Port (merge)

```sh
homm3 ripple merge port
homm3 ripple merge port --push
```

The check is the Rust generator's tests (`cargo test --locked` in `nix
develop`); it is skipped until `tools/Cargo.toml` is on the port. On a
conflict, resolve in `build/ripple/merge-port`: the port's own files
(`tools/`, the port's docs and build additions) keep the port's side for
the port's own work; game source (everything the export generates: `src/`,
`include/`, `vendor/`, the build descriptions) comes from source. A port
change to a generated file belongs on decomp: carry it there, not into the
merge. `git commit` there, run the command again for the check, then
`--push`.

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
- Force-push `decomp-complete-4.0`, `source-complete-4.0`, `port` or
  `decomp-sod-chs-3.1`, or push one around `homm3 ripple` before its check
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
