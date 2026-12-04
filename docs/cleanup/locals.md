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
