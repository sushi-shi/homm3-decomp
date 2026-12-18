# RMG Voronoi provenance

Resolution of [issue #5](https://github.com/sushi-shi/homm3-decomp/issues/5),
investigated 2026-09-19; documentation based on upstream `e57986b0`.

**The evidence supports adaptation of the Graphics Gems IV implementation,
possibly through a derivative, but does not establish direct provenance.**
The algorithm family is identifiable: incremental Delaunay insertion with
Guibas–Stolfi edge operations and walking point location. More distinctive
choices agree with Dani Lischinski's published implementation, beyond those
already present in the 1985 paper. No named third-party library, original game
helper declaration, or author-to-game attribution has been confirmed.
Independent implementation of the published algorithm remains possible.

## Method and evidence limits

The investigation separates three questions: which algorithm is used, whether
implementation choices suggest source adaptation, and whether historical
evidence identifies an actual supplier or author. It compares retail behavior
first, checks the published implementation against its antecedent, then looks
for corroborating notices. Similar C++ reconstructed with that implementation
as a guide would otherwise be circular evidence.

Retail means English GOG Complete 4.0, fixed base `0x00400000`, 2,732,032 bytes,
SHA-256 `057c9d88e7206f6669a4615de2c6e02ab6c4e2d570a9e2badf07fe0bd6247274`.
Addresses below are virtual addresses; `+` ranges are function-local and
end-exclusive. The owning reconstruction is in
[rmg_voronoi.cpp](../../src/Editor/rmg_voronoi.cpp), [rmg.cpp](../../src/Editor/rmg.cpp), and
[rmg.h](../../include/Editor/rmg.h). The initial investigation used names inferred from the operations. The Chinese
release now supplies the independent evidence below. Names shown in delinked
disassembly still come from our declarations.

No Dreamcast counterpart was found for the selected Voronoi procedures:
`dreamcast find Voronoi`, `find Delaunay`, `find TRmgBoundaryVertex`, and
`show 0x005fd790` / `show 0x005fd6b0` provide no original declaration or
source-line layout. This is a limit of the available bridge/search, not proof
that every older source file lacked related code. No speculative C++ rewrite
or declaration promotion is part of this investigation.

## The Chinese SoD jump table

The [incremental link order](od-structure.md) constrains a decorated name at
each destination. The initial `TRmgVoronoi` declarations missed all eight
intervals. A single class name, `type_triangle_map`, accounts for both
special members and all six operations. The table shows the computed
buckets for the declarations in [rmg.h](../../include/Editor/rmg.h).

| Chinese SoD destination | Member | Access | Bucket |
| --- | --- | --- | --- |
| 0x725bc0 | `type_triangle_map()` | public | 3805 |
| 0x725da0 | `~type_triangle_map()` | public | 824 |
| 0x725e60 | `create_edge` | protected | 6349 |
| 0x725f50 | `delete_edge` | protected | 3194 |
| 0x726090 | `locate_edge` | public | 4166 |
| 0x7261f0 | `connect` | protected | 2317 |
| 0x7262a0 | `insert` | public | 4104 |
| 0x7268f0 | `compute_voronoi_vertices` | public | 4908 |

The last name hashes to 4908 for both public and protected access.
`type_random_map_generator::create_zones` calls it on a local subdivision
after inserting the zone centers and before walking the edges. This supports
a public operation alongside `insert` and `locate_edge`. The three
protected operations edit the paired edges inside the subdivision.

These are inferred spellings. Hash collisions remain possible, and the
table does not identify a third-party author. The separate generator
routine at 0x60db40 takes the diagram and an original zone count. Its
current name, `joinExtraZones`, still misses that entry.

## Pinned external references

- **Gems implementation:** [quadedge.C][gg-c], [quadedge.h][gg-h],
  [geom2d.h][gg-geom], and [the accompanying README][gg-readme] at
  `erich666/GraphicsGems` revision
  `ca4898517a93b6b45444a9cda5fd50132694b864`. The README attributes the code
  to Dani Lischinski's *Incremental Delaunay Triangulation*, *Graphics Gems IV*
  (1994). This repository snapshot is not itself a 1994 artifact.
  Comparing `quadedge.C` with the repository's
  [initial 2013 import][gg-initial] shows only include/graphics-declaration
  changes; the geometry and insertion bodies compared here are unchanged.
- **Algorithm antecedent:** Guibas and Stolfi,
  [*Primitives for the Manipulation of General Subdivisions and the
  Computation of Voronoi Diagrams*][gs], *ACM TOG* 4(2), 1985, pp. 74–123.
  Relevant printed pages: 96–98 (splice), 107 (incircle determinant),
  113 (side predicates), 120–121 (insertion and location).
  The inspected scan has SHA-256
  `b46073f5c1657d53765ef42d38f88bc461381c2e025d5570c1580dd8acecbe42`.
- **Independent correction record:** [Guibas–Stolfi errata hosted by
  Jonathan Shewchuk][errata], especially the post-flip predecessor correction
  and the warning about walking on the convex hull.

## Retail comparison

The navigation correspondence is `Sym = twin`, `Onext = next`,
`Oprev = previous`, `Lnext = twin->previous`,
`Lprev = next->twin`, and `Dprev = twin->previous->twin`.
These describe equivalent traversal roles, not identical storage layouts.

| Operation | Independently observable retail evidence | Published comparison and significance |
| --- | --- | --- |
| Edge representation | `0x005FCEF0` allocates a twin; each half is `0x24` bytes, with embedded integer site coordinates, zone pointer, twin, forward/backward links, and cached dual vertex. | [quadedge.h][gg-h], lines 8–62: four records per quad-edge, numbered navigation, point pointers. **Different representation.** |
| Splice and detach | `0x005FCF60` exchanges the two next links and their previous links; `0x005FCFA0` splices each half against its predecessor. | [quadedge.C][gg-c], lines 16–45: corresponding topology operations. **Common family evidence.** |
| Initial subdivision | `0x005FD010` builds four corners at `(-200,-200)`, `(400,-200)`, `(400,400)`, `(-200,400)`, four perimeter edges and a diagonal. | [quadedge.C][gg-c], lines 49–64: caller-supplied triangle. **Different boundary policy.** |
| Point location | `0x005FD6B0`, length `0xD7`: endpoint checks followed by side tests on the edge, next edge, and destination predecessor. A destination hit returns the twin (`+0xCB`), putting the query at the result's origin. | [quadedge.C][gg-c], lines 148–168, and paper p. 121: same walk, but either endpoint returns the current edge. **Shared walk; meaningful behavioral difference.** |
| Point on an edge | `0x005FD790 +0x40:+0xD0`: three calls to squared distance `0x005FDB10`; reject either distance exceeding edge length squared; evaluate an integer implicit line and test exact zero. On success, move to predecessor and remove its next edge. | [quadedge.C][gg-c], lines 128–143, 180–183: distance rejection, line evaluation, and predecessor/deletion sequence. **Suggestive implementation choice.** |
| Insertion fan | `0x005FD790 +0xD0:+0x186`: create/splice first spoke, save it as the diagram's starting edge; repeat connection and predecessor traversal until `twin->previous` equals that edge. | [quadedge.C][gg-c], lines 185–195: starting-edge termination. **More specific than the original pseudocode.** |
| Legalization | `0x005FD790 +0x186:+0x348`: predecessor's opposite site must pass the side test and incircle test; flip, then reload the edge's predecessor; otherwise stop at `next == starting edge` or advance `next->next->twin`. | [quadedge.C][gg-c], lines 199–210: same loop choices. **Suggestive in combination.** |
| Numeric predicates | `0x005FDAE0` computes a signed 32-bit orientation. Insertion makes four further orientation calls and uses signed 64-bit products/additions for the incircle determinant (`+0x1EE:+0x2AB`). | [quadedge.C][gg-c], lines 94–125: corresponding area/determinant algebra. **Mathematical family evidence, with different arithmetic.** |
| Dual construction and ownership | `0x005FDB40` computes an integer circumcenter and caches it on three incident halves. `0x005FD390` registers both allocated halves in a vector; `0x005FD5B0` erases both; `0x005FD330` destroys owned halves. | [quadedge.h][gg-h], lines 37–55: different ownership/interface; no corresponding dual-cache fields. **Game integration, not proof of original authorship.** |

### What distinguishes the implementation from the paper

The 1985 paper already supplies the walk, splice/connect/swap operations,
orientation-side relation, determinant test, duplicate rejection, and
insertion/legalization structure. Those similarities alone cannot select
Graphics Gems over another implementation of the same algorithm.

The closer correspondence is a *combination* of choices:

| Choice | Paper, p. 120 | Gems implementation | HoMM3 retail |
| --- | --- | --- | --- |
| Fan completion | Compare destination with saved first site. | Compare left-next with saved starting edge. | Compare twin's previous with the starting edge at `0x005FD912`. |
| Legalization completion | Compare origin with first site. | Compare next with starting edge. | Compare next with the starting edge at `0x005FDABD`. |
| Resume after flip | Reuse saved predecessor `t`. | Read the modified edge's predecessor. | Reload predecessor at `0x005FDA9D`. |
| Segment membership | Left abstract. | Distance guards plus a line equation. | Squared-distance guards plus an unnormalized integer line equation. |

The post-flip change is also independently documented in the [errata][errata],
so it is not a unique fingerprint. The two starting-edge comparisons and segment
test make adaptation a better-supported hypothesis than lookup exactness
alone. They still cannot distinguish direct use of Lischinski's code from an
intermediate derivative or independently chosen equivalent implementation.

### Numerical and edge-case differences

[geom2d.h][gg-geom], lines 21–23, 65–68, 126–129, and 145–159, uses `float`
coordinates, a `1e-6` tolerance, Euclidean norms, approximate point equality,
and a normalized line. Retail uses integer coordinates, exact coordinate
equality, squared distances, and no line normalization or epsilon here.
Duplicate insertion returns without creating edges; a point beyond an
endpoint is rejected by the distance guards even if collinear.

Retail requires a strictly positive incircle determinant: a zero determinant
does not flip that edge. The 64-bit final computation does **not** make the
predicates arbitrary-precision: orientation and squared-norm intermediates
are still 32-bit. No general overflow guarantee is inferred.

Both walks retain the non-strict negated side tests discussed in the
[errata][errata]. That does not establish a reachable game hang: HoMM3's
artificial outer square changes which hull inputs normal map generation
encounters. Outside-domain and arbitrary degenerate inputs were not executed
in the game during this investigation.

The lookup's [earlier source-family experiment](../vc6/source-families.md)
found multiple exact C++ forms. Exactness of its 215 bytes verifies a candidate
against retail; it neither recovers the original helper spelling nor identifies
an external author. The incomplete match of other functions likewise does not
invalidate the specific retail loads, branches, calls and stores cited above.

### Circumcenter helper and inline evidence

The retained `compute_voronoi_vertices` body at `0x005FDB40` provides a second, narrower
connection to the pinned geometry source. [geom2d.h][gg-geom], lines 97–100,
defines its two-multiply vector dot directly in the header as an inline helper.
The reconstructed integer vector now uses the same source boundary: a small
in-class `dot(TRmgVector) const`, with a by-value operand like the retained
vector arithmetic members. This is positive evidence for the inline layout,
but it does not recover the game's original helper name, member/free choice,
or parameter spelling.

That model, combined with a named point snapshot in the expanded vertex setter,
raises `compute_voronoi_vertices` from 97.5070% to 98.2254%. Candidate and retail share the
`0x78` frame, all eight CFG blocks, all seven named calls and relocations, the
complete function length, and the entire three-edge output tail. Bytes agree
through `+0x5a` and from `+0x6e` through the return. The remaining twelve
instruction rows are one connected scheduling difference: candidate loads the
second site's Y coordinate before capturing the third site, while retail uses
EDX for the third site's X/Y pair first and delays that second-site load.

The post-improvement families held the recovered helper and tail fixed while
testing eight caller snapshot layouts, six canonical point-subtraction bodies,
five axis bindings, all eight value/`const&` combinations for the three helper
parameters, four setter ownership/construction forms, and four ordinary versus
in-class dot placements. All compiled states reproduced; none improved the
remaining load window. The natural subtraction variants also retained the
independently exact `0x005FDD40` body. These negative controls bound the current
claim: the inline member and setter snapshot explain measured retail structure,
while the last register schedule and the original text remain unresolved.

## Other historically plausible sources

[Fortune's Netlib package][netlib] is explicitly a sweepline implementation.
The retail insertion walk and local edge flips do not identify that package.
This excludes an unchanged implementation of that core, not every possible
reuse of utility code.

Shewchuk's [1996 Triangle implementation discussion][triangle] describes
triangle-based storage, several triangulation algorithms, and elimination of
duplicate input points. It also discusses earlier quad-edge implementations
of the same algorithm family. Retail's paired halves and fixed-width integer
predicates do not identify Triangle; neither duplicate rejection nor the
Guibas–Stolfi ancestry is a package fingerprint. No exhaustive comparison of
all pre-1999 geometry packages is claimed.

## Historical corroboration searched

The 1999 Armageddon's Blade manual identifies the random map
generator as a new feature (printed pp. 4–5; use on p. 8). Its copyright/technology
notice on p. 1 names Bink and Miles but supplies no geometry attribution.
The full 28-page text contains no `Voronoi`, `Delaunay`, `Graphics Gems`,
`Lischinski`, `Guibas`, `Stolfi`, or `Shewchuk` attribution. This manual has no
staff-credits section; it is not a substitute for examining every shipped
credit asset. Inspected PDF SHA-256:
`aacfd727d04fab46e19fd701d5ab20dc02f5f070365e4b667031cf7247875dfe`.

The pinned retail executable's printable ASCII and UTF-16LE strings were
searched for the same names, plus `Triangle`, `Fortune`, and `copyright`.
There were no geometry names; `Fortune` hits concern game content, while zlib
copyright strings remain visible. This is a bounded negative result, not
evidence against statically incorporated source: notices can be absent from
compiled code, and game resources were not all searched.

Targeted public searches combining Heroes III / New World Computing with
Graphics Gems, Lischinski and Voronoi yielded no attributable developer
statement connecting this code to the publication. No developer was contacted.
There is no recovered game-source notice, original geometry header, licensed
package record, or first-person account establishing the transmission path.

## Reproduction and closure

From an initialized checkout with the pinned images, inspect the retail
functions, not just the reconstructed C++:

```sh
homm3 sema disasm 0x005FCEF0
homm3 sema disasm 0x005FCF60
homm3 sema disasm 0x005FCFA0
homm3 sema disasm 0x005FD010
homm3 sema disasm 0x005FD330
homm3 sema disasm 0x005FD390
homm3 sema disasm 0x005FD5B0
homm3 sema disasm 0x005FD6B0
homm3 sema disasm 0x005FD790
homm3 sema disasm 0x005FDAE0
homm3 sema disasm 0x005FDB10
homm3 sema disasm 0x005FDB40
homm3 sema diff 0x005FD6B0 --summary
```

Validation on this documentation branch: the full `homm3 build` passed all
gates across 152 units, with zero source-ownership violations and no source-edit
MAX regression. The lookup comparison reported 100%, all views agreeing,
including no divergent source statement. These checks validate the retail
comparison and unchanged reconstruction; they do not validate authorship.

Compare the pinned reference files and printed paper pages cited above.
Neither C++ names nor declarations should be changed on the strength of this
resemblance. Issue #5's requested investigation can close with **a supported
adaptation hypothesis, a confirmed algorithm family, and unresolved direct
attribution**. An original source notice or a corroborated account from someone
who worked on this code could upgrade that conclusion; another equivalent
triangulation or matching helper spelling alone could not.

[gg-c]: https://github.com/erich666/GraphicsGems/blob/ca4898517a93b6b45444a9cda5fd50132694b864/gemsiv/delaunay/quadedge.C
[gg-h]: https://github.com/erich666/GraphicsGems/blob/ca4898517a93b6b45444a9cda5fd50132694b864/gemsiv/delaunay/quadedge.h
[gg-geom]: https://github.com/erich666/GraphicsGems/blob/ca4898517a93b6b45444a9cda5fd50132694b864/gemsiv/delaunay/geom2d.h
[gg-readme]: https://github.com/erich666/GraphicsGems/blob/ca4898517a93b6b45444a9cda5fd50132694b864/gemsiv/delaunay/README
[gg-initial]: https://github.com/erich666/GraphicsGems/blob/3f85c80f5bae3ac347a94db2c9ce482583976d6d/gemsiv/delaunay/quadedge.C
[gs]: https://www.wias-berlin.de/people/si/course/files/GuibasStolfi85-QuadEdge.pdf
[errata]: https://people.eecs.berkeley.edu/~jrs/meshpapers/GSflaws
[netlib]: https://www.netlib.org/voronoi/
[triangle]: https://www.cs.cmu.edu/~quake/tripaper/triangle2.html
