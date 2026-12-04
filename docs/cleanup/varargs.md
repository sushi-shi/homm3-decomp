# Manual varargs

Variadic functions written with `va_start` and helpers that walk arguments
by address (`&format + 1`). The original's variadic functions are kept;
argument walks by address are debt, replaced by `va_list` access or by the
fixed parameters the callers pass.

Measured by `homm3 debt` (row `varargs`). Counted 2026-12-04, all ten are
`va_start` users: `artifact.cpp` (two composite-artifact builders taking a
slot count and slots), `misc.cpp` (a formatter), `remote.cpp` (five chat
message senders), and the editors' `TFormattedString` and
`FormattedStdString` constructors. Each is checked against its native
declaration (Dreamcast, Mac or Loki) for the original variadic signature.
Owner: lane D.
