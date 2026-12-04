# Reconstruction debt

The checklist is measured, not maintained by hand: `homm3 debt` counts each
category over `src/` and `include/` and the README's
[Reconstruction debt](../../README.md#reconstruction-debt) section renders
the same rows (`homm3 debt --write-readme`, or any README refresh of the
game). Each row links its record under `docs/cleanup/` or
`docs/reconstruction/`, where dispositions, kept sites and rejected probes
are written. Reviewed sites that stay are kept by rows of
`config/reviews/debt.tsv` and leave the open count.

The [source cleanup review](../cleanup/README.md) tracks the H1/H2-style
enum, control-flow, type, naming and editor cleanup lanes.

## Completed reviews

- [x] Artificial address arithmetic:
  [audit and retained arithmetic](../reconstruction/address-arithmetic-audit.md).
- [x] Owner recovery from member pointers:
  [owner-pointer audit](../reconstruction/owner-pointer-audit.md).
- [x] Out-of-object pointers:
  [repairs and allocation proofs](../reconstruction/pointer-boundary-repairs.md).
- [x] Preprocessor cleanup and shared-code macro search:
  [audit and retained macro](../reconstruction/preprocessor-audit.md).

Earlier recorded checkpoints of the open categories (casts, unions, gotos,
inlining pragmas) are in the
[union and pragma audit](../reconstruction/union-pragma-audit.md) and the
[goto audit](../reconstruction/goto-audit.md); the live counts are the
README's.
