# Terms and plans

A binding attaches a number or a small pure function to a place where the
game computes something. It never touches the game itself. It returns what it
wants, and the engine applies it. Only the terms of an
[ability](#adjust-an-ability) are for new rules. For everything else
[write a handler](AUTHORING.md).

## Compose quantities

Sum flat changes and rates on the original base, then multiply by
each scale. The last two terms set bounds. One whole is 10,000 basis points.

```text
raw = (base + sum(add) + base * sum(baseRate) / 10000)
      * product(scale / 10000)
lower = max(engine minimum, all floor terms)
upper = min(engine maximum, all cap terms)
value = clamp(round down once(raw), lower, upper)
```

Thus +5, +20% of base and half of a base of 100 produce 62. Multiplying
a negative fraction rounds toward negative infinity. The resolver uses
exact integer arithmetic and rejects conflicting bounds. A `scale` of
5,000 halves the subtotal. A `baseRate` of -5,000 subtracts half the
original base. Those are different promises when combined. See
[the arithmetic resolver](runtime/resolve.cpp).

### Adjust an ability

An `attribute` supplies one number to a script through `G.measure`. A second feature
can adjust that same number using `of`. For example, this binding
reduces the gold cost of Field Repairs by 20% without changing its
movement cost.

```json
{
  "name": "discount",
  "term": {"op": "scale", "n": 8000},
  "at": [{"on": "attribute", "of": "field_repairs", "stat": "cost"}]
}
```

The target must declare the stat. The available names are `cost`,
`reward`, `power`, `chance`, `limit`, `duration`, `growth` and `health`.
The adjustment applies when both features are enabled. Chances are in
basis points. Attributes can read the supplied facts and return a
deterministic term. They have no state, random draws or effects.

For example, [wages](rules/economy/calendar_rates.luau) use
`q.creature` and `q.quantity`. [Guild prices](rules/scenario/gem_rates.luau)
use `q.resource` and the spell's `q.level`. An absent identity is `nil`.
An unused rank, level or quantity is zero.

## What is left of the plans

Rules that have not moved to the hooks yet return plans.
[bindings.tsv](bindings.tsv) lists them. Do not write a new one.

| Function | Sources in `on` | View and permitted response |
| --- | --- | --- |
| `value` | `physical`, `spell`, `roster`, `mastery`, `experience`, `recovery`, `price`, `attribute` | Base, rank, level, quantity and optional hero, creature and resource. Return one arithmetic term. |
| `use` | `training` | Day, balances, party and choice. Change what the rule remembers. |
| `dawn` | `service` | Hero at turn start. Request resources, pools, recruits or progress. |
| `dusk` | `closeHero` | At turn close, request resources, pools or progress. |
| `deploy`, `round` | `deploy`, `round` | Formation or stack, with the round and a rank. Condition, temporary deployment or order. |
| `hit` | `melee`, `defending`, `strike` | Source and target health, actual health lost. Apply a condition or heal the bearer. |
| `acted` | `moveOrder`, `meleeOrder`, `shootOrder`, `castOrder` | Completed order, permanent kills and distance. Follow up or apply a condition. |
| `gain` | `gain` | Earned interval `before` to `after` on a named track. Advance a different track. |

All functions take `(view, state)`. A `nil` return contributes nothing. A
step may contain `save`, `effects` or both, and `allow` grants each of them.
With `"draw": true` a function can return weighted branches, of which the
engine draws one. `owner` and `state` occur together and name whom the saved
record belongs to: `hero`, `battleStack` or `sideTargetRound`. The
[linker](runtime/link.cpp) checks what goes together.
