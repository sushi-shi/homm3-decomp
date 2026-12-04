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

## Native names and retail lifetimes

Dreamcast CodeView names identify the combat damage accumulators
`iTempDamage` and `iTempKilled`, the trade-window outputs
`iTempMaxUnitsToTrade`, `bTempLeftDenominated` and `iTempTradeRatio`,
and the map loader's `treasure`, `thisBox`, `monster` and `padding`.
The corresponding source uses those spellings. Complete-specific locals
such as the 16-bit selection backdrop and the header read from a map file
take their names from their uses.

Some original local names start with `temp` or `dummy`. The specific
Dreamcast procedure or Loki assertion is recorded in
`config/reviews/debt.tsv`. The adventure-window constructor also retains
a string whose original name is unavailable. Its construction and
destruction around the hero widgets are present in retail. Removing it
takes the constructor at 0x401510 from exact to 75.40%.

The two unread integer declarations in `DrawBolt` and the zeroed,
unread eight-byte array in `writeMapHeader` were removed. The targeted
VC6 builds retain the same per-function retail scores.
