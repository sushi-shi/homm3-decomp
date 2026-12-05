"""homm3.equiv - prove a non-exact function behaviourally equivalent to retail.

`homm3 verify equivalence` drives it. The engine lifts both bodies of a
function (our compiled candidate and retail's delinked target, read from
the normalized comparison objects whose relocations objdiff pairs by name)
and tries to turn ours into retail's with a fixed set of checked rewrites.
See docs/tooling/equivalence.md.
"""
