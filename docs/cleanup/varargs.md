# Manual varargs

Variadic functions written with `va_start` and helpers that walk arguments
by address (`&format + 1`). The original's variadic functions are kept;
argument walks by address are debt, replaced by `va_list` access or by the
fixed parameters the callers pass.

All ten sites measured on 2026-12-04 use `va_start`. The review rows in
`config/reviews/debt.tsv` record the following evidence.

| Users | Evidence for retaining the variadic interface |
| --- | --- |
| `makeArtifactSlotMask`, `makeArtifactComponentMask` | Retail 0x44c720 and 0x44c830 read the count at `[ebp+0xc]` and walk successive slot or component indices from `[ebp+0x10]`. The table initializers pass different numbers of indices. [Retail instruction addresses](../matching/function-name-review.tsv) |
| `format_string` | The Dreamcast public for the string-returning formatter ends in `PBDZZ`, encoding `const char*, ...`. The list supplies the arguments for `vsprintf`. |
| `CChatManager::AddChat`, `TurnDurationMsg`, `SystemMsg`, `PlayerDropMsg`, `PlayerEnterMsg` | All five Dreamcast publics end in `@CChatManager@@QAAXPBDZZ`. Each formats the argument list into its message buffer. |
| `TFormattedString`, `TFormattedStdString` | In retail h3maped, 0x402f00 and 0x43e6ae take the address of the first unnamed stack argument at `[ebp+0x10]`. Each constructor passes it with the format at `[ebp+0xc]` to its formatter and returns with a plain `ret`. |
