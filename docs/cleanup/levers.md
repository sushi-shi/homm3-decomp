# Flagged levers

A lever is source that steers VC6 to an exact match without being a
recovered fact: an assignment inside an expression, a lifetime block, a
declaration order chosen for register allocation. While the project accepts
a lever only for a function it makes exactly 100%, each one carries a
`FLAGGED FOR CLEANUP` comment naming what it does and the date.

Measured by `homm3 debt` (row `flagged`): every `FLAGGED FOR CLEANUP`
comment except a pointer to another note ("the FLAGGED FOR CLEANUP note
there"). `homm3 debt --sites flagged` lists them. Owner: lane C2.

Closing a lever means recovering the natural source (the helper, type,
local lifetime or statement order the lever imitates) that keeps the
function exact, then deleting the comment. A lever that cannot yet be
replaced stays, with its comment; an exact function never drops below 100%
for a cleanup.

Dispositions are recorded here, one paragraph per lever, as they are worked.
