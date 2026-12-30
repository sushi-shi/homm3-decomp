--!strict
-- The context of an event handler, and the terms that adjust a number of a
-- feature, see `measure`.
local Id = require("./ids")

-- What a term can read: the unmodified number and the facts that the rule
-- gave with it. Unused counts, ranks and levels are zero.
export type Value = {
    read base: number, read rank: number, read level: number,
    read creature: Id.Creature?, read resource: Id.Resource?, read quantity: number,
}
-- Amounts are integers. Rates and factors use basis points.
export type Term = {read op: "add" | "baseRate" | "scale" | "floor" | "cap", read n: number}
export type Rule = {read initial: nil, read value: (Value, nil) -> Term?}

-- Only handlers have this context. A term has no access to a live turn, its
-- random stream or anything that a feature saved.
export type Attribute = "cost" | "reward" | "power" | "chance" | "limit" | "duration" | "growth" | "health"
export type Facts = {
    read of: string?, read rank: number?, read level: number?, read low: number?, read high: number?,
    read creature: number?, read resource: number?, read quantity: number?,
}
export type Context = {
    read feature: () -> string,
    read enabled: (feature: string) -> boolean,
    read provider: (role: string) -> string?,
    read setting: (feature: string) -> number,
    read name: (kind: "unit" | "units" | "artifact" | "spell" | "skill", id: number) -> string,
    read roll: (low: number, high: number) -> number,
    read measure: (stat: Attribute, base: number, facts: Facts?) -> number,
    read trait: (unit: number, key: string, fallback: number?) -> number,
    read skillRate: (id: number, rank: number, fallback: number) -> number,
    -- A table that stays the same for the whole game, such as a parsed file.
    -- `build` makes it once. Everything else that a module holds is gone
    -- with the end of the event, use State for what changes.
    read keep: <T>(name: string, build: () -> T) -> T,
}

-- The runtime supplies the implementation in the sandbox.
return (nil :: unknown) :: Context
