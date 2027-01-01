# Add a River Post

The first hero to visit a post earns 300 gold for their player. Every
post keeps its own record. The example uses installed art, runs by itself
and leaves the shipped presets alone.

The [definition](mod/rivers/post.json) gives the post a name, sprite, entrance
and a chance to appear in the treasure draw on a random map. The [rule](mod/rivers/post.luau)
uses `C.landmark.riverPost`. `Site.define` handles visits, the tooltip and the
computer's estimate of a visit. Returning `false` declines a visit. The
award is marked paid only after the resource change succeeds.

From the repository root with the [tools built](../../README.md#build-from-the-repository-root),
choose a fresh destination and run

```sh
python3 -B era/project.py era/examples/river_post build/posts
```

Follow [Run a project on Windows](../../tests/roster/README.md#run-a-project-on-windows)
using `build/posts` as the compiled project. Start a random map. The limits
are ceilings. Some maps may have no posts. To place one yourself from a rule,
call `Site.place(corner, C.landmark.riverPost)` with the lower right square
of an open 2 by 2 area. The entrance will be one square to the left of the
corner.

Run `python3 -B era/tests/roster/check.py --only landmarks` to link the example,
check a scenario's entrance and reject invalid definitions without game files.
See [Build a project](../../tests/roster/README.md#build-a-project)
for combining this feature with other projects.
