# Reused and slot-holder locals

A reconstruction sometimes makes one local carry two unrelated values (one
stack slot or register in retail serving two variables of the original), or
keeps a dead local only to hold a stack slot. The original had two named
variables, or a real variable whose role the reconstruction did not recover.

Measured by `homm3 debt` (row `locals`) as a starting census: locals with
slot-holder or generic names (`temp*`, `tmp*`, `scratch*`, `reused*`,
`spare*`, `junk*`, `dummy*`, `unused*`, `valueN`, `varN`, `localN`) in
function bodies. `homm3 debt --sites locals` lists them. A generic name is a
lead, not proof of reuse: each site is either split into locals named by
their roles, renamed by its one role, or kept with a reason (a stack slot
retail proves and no recovered variable explains).

Renames are score-neutral only when the build proves them so: VC6 can
allocate differently after an identifier change (behavior-catalog C12), so
every renamed function is compared under VC6 before it is kept, and
functions below their MAX are left to the matching lanes. Owner: lane D.

## Dreamcast names (lane D2, 2026-12-04)

`build/debt-d2/dclocals.py` looks each site up in its function's Dreamcast
procedure (through the `DC_ADDRESS` claim) and compares the name with the
procedure's CodeView locals. 46 of the 93 sites carry the Dreamcast local's
own name (`tempCell`, `tempText`, `temp`, `dummy1`, ...): an original
spelling, not a slot holder. 41 are kept with rows in
`config/reviews/debt.tsv` (one per file and name, written only where every
site of that name in the file is Dreamcast-named; the other five share a
name with a site that is not).

Of the rest, many are the Dreamcast name with its Hungarian prefix dropped
(`iTempDamage` -> `tempDamage`, `cTemp` -> `temp`, `sTemp` -> `tempText`,
`iTempMaxUnitsToTrade` -> `tempMaxUnitsToTrade`); restoring those spellings
is a rename for the naming lanes. The open sites are the remainder.
