# Rippling changes outward: `homm3 ripple`

Every change to the game source is made once, on `decomp-complete-4.0`,
and then carried outward through the branches that derive from it.
[config/branches.toml](../../config/branches.toml) is the list of those
branches and of the edges between them; `homm3 ripple` reads it, says what
each branch still lacks and runs the step that carries it.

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

```sh
homm3 ripple                    # = status
homm3 ripple status --fetch     # fetch the branches, then one line per edge; --json
homm3 ripple export [--push]    # decomp -> source, in a clean decomp checkout
homm3 ripple merge port [--push]
homm3 ripple mirror decomp-sod-chs-3.1 [--apply]
```

A fix found on a downstream branch is made on decomp and rippled back out;
the generated source branch is never edited by hand. The
[ripple skill](../../.agents/skills/ripple/SKILL.md) is the procedure for an
agent; this page describes the tool.

## The graph

`[branch.KEY]` gives a branch its `ref`, or `planned = true` until it
exists. `[[edge]]` joins two branches with a `kind`:

| Kind | Edge today | The downstream branch takes upstream's work by |
|---|---|---|
| `export` | decomp -> source | `homm3 clean --publish`: one generated commit on top of the last, recording `Source-Commit: <decomp commit>` ([clean-source.md](clean-source.md#branch-flow)) |
| `merge` | source -> port (and the planned ERA, HotA, HD and the port's ERA and HotA) | a merge of the upstream tip |
| `mirror` | decomp -> SoD | cherry-picks of the decomp commits that touch what the two share, each with a `(from Complete <hash>)` line |
| `none` | decomp -- Loki | nothing: Loki shares engine source but is not kept in step; reported only |

An export or merge edge lists its checks, each run in a fresh checkout
of the result:

```toml
[[edge.check]]
name = "byte-exact game"
run = ["nix", "run", ".#exact", "--", "{exe:retail}"]
output = "build/exact/src/Game/HEROES3.EXE"
sha256 = "be59a0885795071b482ed02400a699497781d9ee684865ccde193d4f1447fc27"
```

`{exe:KEY}` is the staged executable of `[inputs.KEY]` in
`config/project.toml`, checked against its pin; `output` and `sha256` name
a file the command must write and its digest; `needs` names a path the tree
must have for the check to apply (the port's Rust tests need
`tools/Cargo.toml`, which arrives with the generator's pull request). A
check runs as from a fresh shell: only `HOME`, `USER`, the locale, `TERM`,
`TZ`, Nix's own variables and `CMAKE_BUILD_PARALLEL_LEVEL` pass through, and
`PATH` without its `/nix/store` entries, so the build shell's toolchain,
Wine prefix and compiler variables cannot stand in for the flake's.

The mirror edge carries the path rules, the list of what Chinese SoD
shares (AGENTS.md points here): a path is shared unless `exclude` names it,
and a path under `game_only` (`src/Editor/**`, `include/Editor/**`) is
shared only where the game uses it, that is where the SoD tree already has
the file or the game manifest (`config/units.toml`, read on decomp)
compiles it. `**/` matches any directories or none, `*` stays inside one
name. Excluded today: the editor applications and their inventories
(`src/CampaignEditor`, `include/CampaignEditor`, every `config` file named
`*.h3maped.*` or `*.h3ccmped.*`, `config/retail/h3maped` and `h3ccmped`),
the workspace of all three programs (`src/Heroes3.dsw`,
`src/ResourceManager/ResourceManager.dsp`; SoD has its game-only
`src/Game/Heroes3.dsw`), the standalone Rust programs (`tools/`,
`docs/reconstruction/rust-rmg*.md`), and what SoD keeps its own:
`README.md`, `config/match_baseline.tsv`, `config/link_state.tsv` and
`config/od_baseline.tsv`. A new header under `Editor` that the game
includes is not in the SoD tree yet and is no unit's source, so its commit
is listed as a partial pick: the person carrying it decides.

## status

```sh
homm3 ripple status [--fetch] [--json]
```

`--fetch` first updates the remote-tracking refs of every configured branch
that exists on `origin`. The branch table compares each local branch with
`origin`; the edges are judged on the newer of the two (local when they
diverged), so an export made locally and not pushed shows as level on its
edge and as `ahead of origin (not pushed)` in the table.

- **export:** the decomp commit the source tip records against decomp's
  tip, with the number of commits between; when local source differs from
  `origin`'s, a second line says what the pushed one records.
- **merge:** level when the upstream tip is an ancestor of the downstream
  branch; otherwise the number of upstream commits (exports) it lacks, or
  that it shares no history with upstream.
- **mirror:** the newest decomp commit named by a `(from Complete X)` line,
  and the decomp commits after it (not reachable from it or from SoD),
  oldest first, as `whole` (only shared paths), `in part` (shared and
  excluded paths; the excluded ones are listed), `not` (only excluded
  paths) and `merge` (a decomp merge whose combined diff is not empty, that
  is with conflict resolutions of its own). A commit counts as carried
  without a from line when SoD has the same patch, or a commit without a
  from line under the same subject. Commits older than the last carried
  one are not listed: before the from lines, shared work was carried in
  squashes (`Explain the map generator beside its code, as in Complete`),
  which no commit-by-commit test recognizes.
- **none:** where the two last shared history and how far upstream moved
  since. It never counts as behind.

Exit 0 when every edge is level and no local branch is ahead of `origin`, 1
when something is behind or not pushed (so the command can gate a release),
2 on an error. At `5080bcb88`, after `--fetch`:

```text
branches
  decomp  decomp-complete-4.0  5080bcb88  level with origin
  source  source-complete-4.0  43916d90a  level with origin
  port    port                 43916d90a  origin only
  sod     decomp-sod-chs-3.1   43eae1538  local 485 behind origin
  loki    decomp-loki-1.0      5a6849734  local 3 behind origin
  planned: era, hota, hd, port-era, port-hota

edges
  decomp -> source export  level     source 43916d90a records decomp 5080bcb88, the tip
  source -> port   merge   level     port 43916d90a contains source 43916d90a
  decomp -> sod    mirror  BEHIND    last carried 425a51370; after it 6 to carry whole, 0 in part, 0 not to carry
                                     whole: 951950013 edbcb310d fdbf181a5 1f95e94d8 07179faf6 5080bcb88
  decomp -- loki   none    reported  loki 5a6849734 last shared decomp at 90af32d3c (2026-10-07); decomp has 6652 commit(s) since
                                     shares engine source but is not kept in step; nothing carries it today
  planned: source -> era, source -> hota, source -> hd, port -> port-era, port -> port-hota
```

`--json` gives the same as one object: `level`, `branches` (local and
origin commits, ahead and behind counts) and `edges` (state, summary and
the edge's data: the recorded commit, the missing count, or the mirror's
`last_carried` and `picks` with their shared and excluded files).

## export

```sh
homm3 ripple export [--push] [--fetch]
```

Run it in a checkout of `decomp-complete-4.0` (the branch, not a lane
branch or a detached HEAD) with nothing uncommitted or untracked. It:

1. with `--push`, fetches decomp and source and refuses when the decomp
   commit is not on `origin` yet (push decomp first) or when `origin`'s
   source has commits the local branch lacks (the push would not be a
   fast-forward). Both refusals come before any generation;
2. runs `homm3 clean --out build/ripple/export-<time>/tree --publish
   source-complete-4.0`, which adds the generated commit on top of the
   local source branch (or changes nothing when it already records this
   commit and tree), and checks that the tip records HEAD;
3. clones the local source branch (`--depth 1`) into
   `build/ripple/export-<time>/clone` and runs the edge's checks there: the
   byte-exact game (`nix run .#exact -- build/orig/HEROES3.EXE` must write
   `be59a088…`), the default build (`nix run .`) and all three programs
   (`nix run . -- all`);
4. on success removes the run directory and, with `--push`, pushes
   `source-complete-4.0` with a plain `git push` after checking again that
   it is a fast-forward. On a failed check it puts the local source branch
   back where it was, keeps the clone for inspection and exits 1.

Output and check logs go to the terminal and to
`build/ripple/export-<time>.log`. The checks take a few minutes of
compiling under Wine; run it with `nice -n 19` on a shared machine and set
`CMAKE_BUILD_PARALLEL_LEVEL` to bound the build. A run without `--push` in
a scratch clone (its decomp one commit past `5080bcb88` with this tool;
4 min 17 s at `CMAKE_BUILD_PARALLEL_LEVEL=4` on a loaded machine), the
build output left out:

```text
[ripple] $ homm3 clean --out .../build/ripple/export-20261220-051251/tree --publish source-complete-4.0
[clean] wrote 736 cleaned files (+ vendor verbatim) to .../build/ripple/export-20261220-051251/tree
[clean] source-complete-4.0 is now a243677cd from decomp-complete-4.0 0ce0eac66, on top of 43916d90a (local; ...)
[ripple] source-complete-4.0 is a243677cd (was 43916d90a)
[ripple] $ nix run .#exact -- .../build/orig/HEROES3.EXE  (in .../build/ripple/export-20261220-051251/clone)
be59a0885795071b482ed02400a699497781d9ee684865ccde193d4f1447fc27  build/exact/src/Game/HEROES3.EXE
[ripple] $ nix run .  (in .../clone)
Built build/src/Game/HEROES3.EXE (placeholder pictures)
[ripple] $ nix run . -- all  (in .../clone)
Built build/src/Game/HEROES3.EXE (placeholder pictures)
Built build/src/Editor/h3maped.exe (placeholder pictures)
Built build/src/CampaignEditor/h3ccmped.exe (placeholder pictures)
[ripple] check byte-exact game: passed (build/exact/src/Game/HEROES3.EXE SHA-256 be59a0885795071b482ed02400a699497781d9ee684865ccde193d4f1447fc27)
[ripple] check default build: passed
[ripple] check all three programs: passed
[ripple] source-complete-4.0 a243677cd passed its checks (export of decomp 0ce0eac66)
[ripple] local only; `homm3 ripple export --push` pushes it
```

Its tree equals the published `43916d90a` (the export of `5080bcb88`)
but for three executable bits (`cmake/vc6-wine.py`,
`tools/retail_inputs.py`, `vendor/zlib-1.1.3/configure`): the scratch
clone has Git's default `core.fileMode`, the shared repository `false`,
which dropped the bits from every export before `homm3 clean --publish`
read them from the files ([clean-source.md](clean-source.md#branch-flow)).

## merge

```sh
homm3 ripple merge BRANCH [--push] [--fetch]
```

For an edge of kind `merge` into BRANCH (`port`). It checks out the local
branch in `build/ripple/merge-<key>` (creating it from `origin`'s when it
does not exist and fast-forwarding it when `origin` is ahead; it refuses
when the two diverged or the branch is checked out elsewhere), merges the
upstream tip (local source, so a local export can be merged before it is
pushed) with a `Merge source-complete-4.0 <hash> into port` commit naming
the decomp commit, and runs the edge's checks in that checkout. A branch
that shares no history with its upstream is refused: it has to be started
from the upstream once by hand.

- **Conflict:** it stops (exit 1), lists the conflicted files and leaves
  the checkout. Resolve them there and `git commit`, then run the command
  again: it finds the merge done and runs the check.
- **Failed check:** exit 1; the merge stays in the local branch and the
  checkout stays for inspection. Nothing is pushed.
- **`--push`:** refuses unless the upstream tip is on `origin` (ripple one
  edge at a time), and pushes only as a fast-forward after the checks
  passed in the same run.

At `5080bcb88` (port equal to source; the port's tests need
`tools/Cargo.toml`, which the port does not have yet):

```text
[ripple] created local port from origin at 43916d90a
[ripple] checked out port in .../build/ripple/merge-port
[ripple] port 43916d90a already contains source-complete-4.0 43916d90a
[ripple] check Rust generator tests: skipped (tools/Cargo.toml is not in the tree)
[ripple] removed .../build/ripple/merge-port
[ripple] local port is 43916d90a; `homm3 ripple merge port --push` pushes it
```

## mirror

```sh
homm3 ripple mirror BRANCH [--apply] [--fetch]
```

Without `--apply` it prints the worklist `status` summarizes, with subjects
(exit 1 when something is left to carry). At `5080bcb88`:

```text
[ripple] decomp -> sod: last carried 425a51370 Lead the source README with the build that needs no executable
[ripple] carry whole (6):
[ripple]   951950013 Compile dxplay behind the forced string and stream headers
[ripple]   edbcb310d Carry the two town window names into the name review
[ripple]   fdbf181a5 Explain combat AI and pathfinding decisions with worked examples
[ripple]   1f95e94d8 Explain army transfers, AI estimates and map generator cutoffs
[ripple]   07179faf6 Add each source export on top of the last instead of replacing the branch
[ripple]   5080bcb88 Tighten five of the new comments after review
```

`--apply` checks out the local SoD branch in `build/ripple/mirror-<key>` as
`merge` does and goes through the worklist oldest first: commits not to
carry are passed over, a whole commit is cherry-picked with its author and
message and `(from Complete <short hash>)` inserted before the trailers.
It stops (exit 1) with the checkout left in place at:

- **a conflict:** the conflicted files are listed and the cherry-pick's
  message already has its from line, so after resolving
  (version-specific hunks against [the version notes](../versions/sod-3.1-chs.md))
  `git cherry-pick --continue` there and run the command again;
- **a partial pick:** it writes the shared files' patch and the message
  into the checkout's git directory and prints the two commands that carry
  that part (`git apply --index --3way`, `git commit --author ... -F`);
  review the shared part first (a hunk may still be version-specific);
- **an empty pick** (SoD has the change already, from another carry):
  `git commit --allow-empty --no-edit` records it as carried;
- **a merge with changes of its own:** carry the resolution by hand
  (`git show --cc`).

When the worklist is done it removes the checkout. It never pushes: the
mirror's gate is SoD's /Od comparison (`homm3 odbuild score UNIT`, no
function may drop), a lane job described in the skill.

A dry run in a scratch clone of the repository (its `origin` refs copied
from this one, its decomp one commit past `5080bcb88` with the tool, nothing
pushed) stopped at a conflict in each of the first two commits; with each
resolved to SoD's side only to go on, it carried the other five whole:

```text
[ripple] created local decomp-sod-chs-3.1 from origin at 43eae1538
[ripple] checked out decomp-sod-chs-3.1 in .../build/ripple/mirror-sod
[ripple] STOPPED at 951950013 Compile dxplay behind the forced string and stream headers: it conflicts in 1 file(s):
[ripple]   config/units.toml
[ripple]   resolve them in .../build/ripple/mirror-sod (version-specific hunks: docs/versions/sod-3.1-chs.md), `git cherry-pick --continue` there (the message has its from line), then run `homm3 ripple mirror decomp-sod-chs-3.1 --apply` again
[ripple] carried 0 commit(s) before it
...
[ripple] STOPPED at edbcb310d Carry the two town window names into the name review: it conflicts in 1 file(s):
[ripple]   config/reviews/name-review.tsv
...
[ripple] carried fdbf181a5 as 193d9e995 Explain combat AI and pathfinding decisions with worked examples
[ripple] carried 1f95e94d8 as e93104b85 Explain army transfers, AI estimates and map generator cutoffs
[ripple] carried 07179faf6 as be70ebfb6 Add each source export on top of the last instead of replacing the branch
[ripple] carried 5080bcb88 as ba6dd54a9 Tighten five of the new comments after review
[ripple] carried 0ce0eac66 as db9924372 Add homm3 ripple to see and carry changes through the branches
[ripple] removed .../build/ripple/mirror-sod
[ripple] carried 5 commit(s); local decomp-sod-chs-3.1 is db9924372, not pushed: its gate (SoD's /Od scores) is a lane job
```

## Tests

`scripts/homm3/test_ripple.py` builds temporary repositories with a local
bare repository as `origin`; the export's generator and every check are
stubs, so nothing compiles and nothing goes to the network:

```sh
PYTHONPATH=scripts python3 -m unittest homm3.test_ripple
```
