# Town income, lending and transfers

Use the [profile walkthrough](AUTHORING.md) to add a rule. The
[generated SDK](scripts/api.luau) defines the available fields. This guide
explains when to use them and what happens after a handler returns.

## Add income to a town

The game asks for the same income when it forecasts production, draws a
town or shows an Estates skill. `onTownIncome` may run many times in one
day. Return a calculation. The game pays it once during production.

A new file named `hall_stipend.luau` can add 100 gold to each City Hall
or Capitol before Estates.

```luau
--!strict
-- Give each City Hall and Capitol a taxable daily stipend.
--@setting 100
--@range 0 1000
--@option -
local api = require("./api")
local economy = require("./economy")

local function stipend(e: api.TownIncome, r: api.TownIncomeResult, setting: number)
    if e.hall >= 3 then
        economy.income(r, setting)
    end
end

return { onTownIncome = api.at(250, stipend) }
```

Higher priorities run first. The game supplies the original amount in
`e.base`. Each listener receives the running total in `r.total`.

| Priority | Rule | Effect |
| --- | --- | --- |
| 300 | [Peons](scripts/es_peons.luau) | Add permanent wages from `e.workers`. |
| 250 | Example above | Add the stipend before applying the percentage. |
| 200 | [Economy](scripts/es_economy.luau) | Add 5 percent of the running total per Estates rank. Round down once per town. |
| 100 | [Castle Upgrading](scripts/wog_castle_upgrading.luau) | Add the purchased reserve. |

With the stipend and one Basic Estates hero, the additional 100 gold
earns 5 more from Estates. Move the stipend to priority 150 to give the
flat 100 after the percentage. [`economy.income`](scripts/economy.luau)
caps the total at 2,147,483,647 and adjusts the selected hero’s share if
the cap cuts into it.

To explain a bonus, Economy compares the total with and without the selected
hero’s `e.focused` ranks. On 519 taxable gold, one Basic hero adds 25.
A second Basic hero brings the combined bonus to 51. The second hero's
skill window therefore shows 26. The skill and meeting windows use this
same result through `onHeroCommand`. For town labels and notices, filter
`onTownNote` by `e.kind` and leave unrelated messages intact.

## Quote a purchase or transfer

The host reads the live town and wallet, calls Luau and validates the
proposed changes. A dialog can outlive the snapshot that produced it.
The host checks the relevant state again before accepting a choice.

| Event | Decision in Luau | Validation in the game |
| --- | --- | --- |
| [Workforce](scripts/es_peons.luau) | Quote wages by army slot, preferring defenders over a visitor. | Require the same armies. A hero must keep at least one stack. Post the entire selection together. |
| [TownProject](scripts/wog_castle_upgrading.luau) | Offer dwelling growth or a hall reserve. Decide AI grants at the daily step before production. | Check the day, owner, building, quoted increase and payment. Canceling a purchase leaves the daily opportunity open. |
| [TownClaim](scripts/es_treasuries.luau) | Compute spoils using hall counts from before capture. Skip gifts, protected recaptures, allies and Tyrants. | Verify both players, the source balance and space in the recipient’s wallet. |
| [BankVisit](scripts/wog_bank.luau) | Choose the next question, gift or small loan. | Keep the chosen recipient, resource and confirmed amount across the visit. |
| [LoanBook](scripts/loans.luau) | Quote cash, early repayment, emergency gold and construction credit. | Supply available buildings and current costs. The query itself creates no debt. |
| [BankOffice](scripts/es_leprechaun_bank.luau) | Bind the displayed offers to the controls that may accept them. | Recheck the selected row and accounts. Post the debt and payment before the building callbacks. |

Wallet indexes run from wood at 0 through gold at 6 and Mithril at 7.
A negative balance in an old save stays with its owner. Only positive
stock can move. Use [`changes.pay`](scripts/changes.luau) to accumulate a
cost. If a cost fails, abandon the proposed purchase. A gift that would
overflow one recipient balance fails in full.

## Settle outstanding loans

The two lenders subscribe to the beginning of a human turn. Both require
the player summary and request `r.walk = "accounts"` only when their
lender is active.

* [WoG 105](scripts/wog_bank.luau) runs at priority 2900 for `"loans"`.
  One resource backs one outstanding loan. The collector takes up to half
  of the positive balance, rounded down.
* [ERA 724](scripts/es_leprechaun_bank.luau) runs at priority 1100 for
  `"bank"`. It takes precedence when both lenders are enabled. The WoG
  marketplace keeps its transfer service.

`onAccount` receives the player’s wallet at settlement time. The
[credit rules](scripts/loans.luau) count garrisoned and traveling heroes.
Installments run in resource order. An earlier fine reduces the gold
available to later payments. The host posts the ledger and wallet together
and records the day. Opening the bank early uses the same service silently.
Reopening or loading a save that day cannot charge a second installment.

See the [economy corrections](fixes/economy.tsv) for changes from the
reference release and the [regression cases](tests/fix_economy.py) for
boundary values.
