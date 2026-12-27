# Rippling changes outward: `homm3 ripple`

## Where changes start

| Change | Pull request base |
| --- | --- |
| Correct a reconstruction, recover a name, improve the matching tools or fix an export | `decomp-complete-4.0` |
| Refactor the shared C++, introduce stronger types or work toward C++17 | `engine-complete-4.0` |
| Reorganize whole subsystems or bring the game to other platforms | `new-world` |

`source-complete-4.0` is read-only. Each export removes most matching
machinery and proves that a fresh checkout still reproduces the original
game link. This checks the executable, including its original bugs.

`source-complete-4.0` is also the default branch on GitHub. Its README is the
front page of the repository, and a plain `git clone` or a new pull request
starts from it. To work on the reconstruction, name its branch:

```sh
git clone --branch decomp-complete-4.0 https://github.com/sushi-shi/homm3-decomp
gh pr create --base decomp-complete-4.0
```

`Fixes #N` in a commit or a pull request closes the issue only when it reaches
the default branch. No hand-made commit does: an export is one new commit
without the history of `decomp-complete-4.0`, and nothing goes back from engine
or New World into source. Close the issue by hand when the fix is published:

```sh
gh issue close N --comment "Fixed in COMMIT"
```

**Engine keeps Complete compatible.** Keep hand edits small. A stronger
type or a simpler loop may change the machine code. A saved game, map or
campaign must still load, and the same inputs must give the same result.
Preserve network and random number behavior. A fix of an original bug goes
behind `HOMM3_FIX_BUGS`, which is off by default, and into that branch's
`docs/optional-fixes.md`. Check both settings.

**New World preserves the original gameplay.** Use it for large-scale
refactoring and work on the platforms. There the game is one program for
Windows, Linux, the Mac and the browser: SDL3 and FFmpeg took the place of
DirectDraw and the sound and movie libraries. The same click on the adventure
map should still select the same tile and issue the same order. The two editors
are still MFC programs for Windows, and network games do not work in it.
`HOMM3_FIX_BUGS` turns the fixes of original bugs on there too.

```text
decomp --export--> source --merge--> engine --merge--> new-world
   |                                    |                  |
   +--report--> SoD, Loki               +-- ERA*           +-- ERA*
                                        +-- HotA*          +-- HotA*
                                        +-- HD*            +-- HD*
```

An asterisk marks a planned branch. [config/branches.toml](../../config/branches.toml)
defines each step. The [ripple skill](../../.agents/skills/ripple/SKILL.md)
covers the publication procedure.

```sh
homm3 ripple status --fetch
homm3 ripple export --push            # decomp to source
homm3 ripple merge engine --push      # source to engine
homm3 ripple merge new-world --push   # engine to New World
homm3 ripple status --fetch
```

Run these commands from a checkout of `decomp-complete-4.0`. Omit `--push`
for a local run. Start at the branch that owns the change. An edit already published
on engine needs only `merge new-world`. If a developer finds an error in
the reconstruction, correct it on decomp and run the full sequence.

## The other branches

`status` reports these two and nothing is carried to them.

| Branch | What it is | How it builds |
| --- | --- | --- |
| `decomp-sod-chs-3.1` | The reconstruction of the Simplified Chinese Shadow of Death 3.1. It began on decomp and was evidence for Complete's source. Shared commits were carried to it until 2026-12-23, and the work on it has ended. | `homm3 odbuild` in its own checkout |
| `decomp-loki-1.0` | The reconstruction of the map editor in Loki's Linux version. It began on decomp in October 2026, shares source with the game, and has its own compiler and scores. | `homm3 loki build` in its own checkout |

## Former branch names

| Before | Now |
| --- | --- |
| `port` | `new-world` |

If you have the old branch in a clone, rename it and point it at the new one.
This keeps your own commits. If you do not have it, a fetch is enough.

```sh
git fetch origin --prune
git branch -m port new-world
git branch --set-upstream-to=origin/new-world new-world
```

## The graph

`[branch.KEY]` gives a branch its `ref`, or `planned = true` until it
exists. `[[edge]]` joins two branches with a `kind`:

| Kind | Edge today | The downstream branch takes upstream's work by |
|---|---|---|
| `export` | decomp -> source | `homm3 clean --publish`: one generated commit on top of the last, recording `Source-Commit: <decomp commit>` ([clean-source.md](clean-source.md#branch-flow)) |
| `merge` | source -> engine, engine -> new-world | a Git merge of the immediate upstream tip that keeps downstream work |
| `mirror` | none | cherry-picks of the upstream commits that touch what the two share, each with a `(from Complete <hash>)` line |
| `none` | decomp -- SoD, decomp -- Loki | nothing; reported only |

A merge edge can list the files that describe a branch as `own`: the
downstream branch keeps its version of them ([merge](#merge)). An export or
merge edge lists its checks, each run in a fresh checkout of the result:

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
must have for the check to apply (the Rust tests on New World need
`tools/Cargo.toml`, which arrives with the generator's pull request). A
check runs as from a fresh shell: only `HOME`, `USER`, the locale, `TERM`,
`TZ`, Nix's own variables and `CMAKE_BUILD_PARALLEL_LEVEL` pass through, and
`PATH` without its `/nix/store` entries, so the build shell's toolchain,
Wine prefix and compiler variables cannot stand in for the flake's.

A `mirror` edge says which paths two decomp branches share: `exclude` lists
what stays out, and a path under `game_only` counts only where the other
branch has the file or its `game_manifest` compiles it. `**/` matches any
directories or none, `*` stays inside one name. No branch has such an edge
now. Chinese SoD had one until 2026-12-23.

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
  branch; otherwise the number of upstream commits it lacks, or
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
2 on an error.

A merge is level when the receiving branch contains the upstream commit.
Its files can differ. If source advances, `source -> engine` first shows
`BEHIND`. After the engine merge, `engine -> new-world` shows `BEHIND` until
New World takes the engine tip. Check both edges.

`--json` includes each branch's purpose (`about`), local and origin commits,
ahead and behind counts, and each edge's state and summary. Export reports
the recorded commit, merge the missing count, and mirror its `last_carried`
and `picks` with their shared and excluded files.

## export

```sh
homm3 ripple export [--push] [--fetch]
```

Run it in a checkout of `decomp-complete-4.0` (the branch, not a lane
branch or a detached HEAD) with nothing uncommitted or untracked. It:

1. with `--push`, fetches decomp and source and refuses when the decomp
   commit is not on `origin` yet (push decomp first);
2. brings the local source branch up to `origin`'s when it is missing or
   behind, also without `--push`, so the generated commit always lands on the
   published ones. It refuses when the two diverged or the branch is checked
   out somewhere. The refusals come before any generation;
3. runs `homm3 clean --out build/ripple/export-<time>/tree --publish
   source-complete-4.0`, which adds the generated commit on top of the
   local source branch (or changes nothing when it already records this
   commit and tree), and checks that the tip records HEAD;
4. clones the local source branch (`--depth 1`) into
   `build/ripple/export-<time>/clone` and runs the edge's checks there: the
   byte-exact game (`nix run .#exact -- build/orig/HEROES3.EXE` must write
   `be59a088…`), the default build (`nix run .`) and all three programs
   (`nix run . -- all`);
5. on success removes the run directory and, with `--push`, pushes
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
homm3 ripple merge engine [--push] [--fetch]
homm3 ripple merge new-world [--push] [--fetch]
```

Use the short key or the full branch name. Each command merges just one
step. The engine merges source and keeps its hand-edited C++.
New World merges engine, including those changes and any new exports.
A new branch starts once from its immediate upstream's history.

Both steps run `nix run . -- all` for the Windows game and both editors. New
World also runs `nix flake check`, which builds the Linux game and runs the
tests that need no game data, and the Rust generator tests when
`tools/Cargo.toml` is present.
Neither merge checks a retail digest. When the engine changes compilers, update
the ordinary build alongside the migration.

The command checks out the receiving branch at `build/ripple/merge-<key>`.
It can create a local branch from the remote or fast-forward a local branch.
It refuses divergent tips, unrelated histories or a branch checked out
elsewhere. A local merge can include an unpublished upstream commit.
With `--push`, the immediate upstream must already be published. The push
is a fast-forward and requires passing checks in the same run.

- **Conflict.** Resolve the files in the reported checkout and run
  `git commit` there. Preserve the intent of both changes. For example, if
  source corrects a comparison that engine has moved into a typed helper,
  apply the correction inside that helper. Adapt the same correction to
  New World's platform code when carrying the fix further. Repeat the same command
  to check the resolved commit.
- **Integer types, source to engine only.** Decomp and source keep `long`
  and `unsigned`; the engine and New World say `i32` and `u32`. An ordinary
  merge conflicts wherever source changed a line with such a type, and one
  without a conflict can still bring old types in. In a checkout of the
  engine branch (after a conflict, the reported one, once you have run
  `git merge --abort` there):

  ```sh
  nix shell nixpkgs#python3 -c python3 -I tools/fixed_ints.py merge source-complete-4.0
  ```

  Resolve what is left, check that `tools/fixed_ints.py check` lists no
  file, commit, and repeat the ripple command. The engine's
  [notes](https://github.com/sushi-shi/homm3-decomp/blob/engine-complete-4.0/docs/integer-types.md)
  explain the script.
- **Files that differ on purpose.** `README.md` and `AGENTS.md` describe their
  own branch, so the edge lists them as `own` and the receiving branch keeps its
  version, also where Git would merge the two without a conflict. The command
  says when the upstream changed one of them: carry over by hand what applies.
  `fixed_ints.py merge` does not know this rule. After it, and before
  `git commit`, run `git checkout HEAD -- README.md AGENTS.md`.
- **Files New World does not have.** It deleted the game's DirectDraw,
  DirectPlay, sound, movie and force feedback code with their headers in
  `vendor/`, and the game's own Visual C++ and Visual Studio projects. When a
  merge changes one of them, delete it again (`git rm`), and look whether the
  same correction belongs in `src/Platform`.
- **Failed check.** The checkout and merge stay local for inspection.
  Correct the problem on the branch that owns it and run the step again.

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

When the worklist is done it removes the checkout. It never pushes; push
the branch with a plain fast-forward. SoD has no score check, because only
Complete has to match its executable.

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
[ripple] carried 5 commit(s); local decomp-sod-chs-3.1 is db9924372, not pushed
```

## Tests

`scripts/homm3/test_ripple.py` builds temporary repositories with a local
bare repository as `origin`; the export's generator and every check are
stubs, so nothing compiles and nothing goes to the network:

```sh
PYTHONPATH=scripts python3 -m unittest homm3.test_ripple
```
