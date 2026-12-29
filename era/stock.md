# Equipment orders

`onStockOrder` is an action. Each listener sees the current seller, the
participating hero and that hero's wallet. Higher priorities run first.
Option 54 offers upgrades at priority 240. Option 73 takes orders at 50,
so it sees the gold left after the last accepted upgrade.

The offers use zero-based slots. Slot 0 is the Ballista, 1 the Ammo Cart
and 2 the First Aid Tent. A factory has all three. A town has a smithy
and possibly a Ballista Yard. A missing counter has kind `none`. For
each present counter `built` includes the building and hall checks.
`room` includes any equipment restrictions. A click selects one slot.
For a whole-site operation `slot` is -1.

* On `weekly` and `founded` the buyer and wallet IDs are -1. Return
  `refill` with the new stock of each counter. The game forgets the
  previous factory visitor on a weekly refill.
* On `morning`, `evening` and `visit` a computer hero can receive one
  order. The `garrison` flag identifies the current role. The `visitor`
  flag tells a garrison whether the town also hosts an eligible visitor.
* On `click` or a human factory `visit`, `browse` opens a recruitment
  panel with the quoted stock and prices. Each confirmation reserves
  funds for the remaining choices. Closing that panel resumes the same
  listener at `selection`, with accepted counts in each offer's
  `selected` field. Closing without confirmations leaves them all zero.
* Return `deliver` with exact purchased quantities and negative wallet
  changes across the seven purchase resources. A human delivery must
  agree with every confirmed line. The price of a machine never changes
  across a single order. A zero delivery still records a factory visit.
* Return `improve` with levels in `quantities`. A human upgrade requires
  a single level, a displayed gold cost equal to the debit and a question
  in `text`. Zero levels with text explain a refusal. After acceptance
  the game resumes the listener at `repeatOffer` with the new level,
  daily usage and wallet. A declined question ends this listener.

The host binds a quote to one map, site, date, participant and location.
A change to the source, buyer, equipment, price or wallet during a dialog
cancels the transaction. The old campaign and map save fields for stock,
daily usage, levels and duplicate equipment remain readable.
