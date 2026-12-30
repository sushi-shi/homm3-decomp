--!strict
-- A bound rule reads one snapshot and its own stored value.
-- Snapshots and plans are values. Event handlers may also use the context below.
local Id = require("./ids")

export type Wallet = {read [Id.Resource]: number?}
export type Army = {read [Id.Creature]: number?}
export type Ranks = {read [Id.Skill]: number?}
export type Gear = {read [Id.Item]: number?}
export type Hero = {read level: number, read power: number, read mana: number, read maxMana: number, read skills: Ranks, read worn: Gear}
export type Town = {read garrison: boolean, read guild: number, read schools: number}
export type Party = Hero & {
    read movement: number, read troops: Army, read experience: number,
    read specialty: Id.Skill?, read town: Town?,
}

-- The attachment identifies a scalar, a legal command or a definite occurrence.
-- For an ability attribute the game supplies the unmodified number,
-- effective rank and level. A price can name both the unit and currency.
-- Unused counts, ranks and levels are zero.
export type Value = {
    read base: number, read rank: number, read level: number, read hero: Hero?,
    read creature: Id.Creature?, read resource: Id.Resource?, read quantity: number,
}
-- An enabled currency appears in funds even at zero. A missing currency
-- is unavailable. A level limit of zero means the map has no limit.
export type Day = {
    read day: number, read players: number, read levelLimit: number,
    read funds: Wallet, read income: Wallet, read hero: Party?,
}
export type Use<C> = Day & {read choice: C, read quantity: number, read price: Wallet}
export type Field = {read round: number, read rank: number}
export type Hit = {read sourceHP: number, read targetHP: number, read lostHP: number}
export type Action = {read kills: number, read distance: number}
-- The opposing force is the one offered at the encounter, before casualties.
-- Experience is a valuation, independent from any ordinary combat awards.
export type Result = {
    read day: number, read outcome: "win" | "loss" | "retreat" | "surrender" | "peace",
    read troops: Army, read worth: number, read experience: number, read difficulty: number, read hero: Hero?,
}
export type Gain = {read before: number, read after: number}

-- Amounts and weights are integers. Rates and factors use basis points.
export type Term = {read op: "add" | "baseRate" | "scale" | "floor" | "cap", read n: number}
export type Resource = {read op: "resource", read id: Id.Resource, read delta: number}
export type Pool = {read op: "pool", read id: "mana" | "movement", read delta: number}
export type Recruit = {read op: "recruit", read id: Id.Creature, read count: number}
export type Item = {read op: "item", read id: Id.Item}
export type Advance = {read op: "advance", read id: Id.Track, read amount: number}
export type Apply = {read op: "apply", read to: "self" | "target", read id: Id.Condition}
export type Fight = {read op: "fight", read id: Id.Encounter}
export type Summon = {read op: "summon", read id: Id.Creature, read count: number}
export type Recover = {read op: "recover", read hp: number}
export type Act = {read op: "act", read id: Id.Ability}

export type Award = Resource | Item | Advance
export type World = Award | Pool | Recruit
export type Close = Resource | Pool | Advance
export type Opening = Apply | Summon | Act
export type Contact = Apply | Recover
export type After = Act | Advance | Apply
export type Step<S, E> = {read save: S?, read effects: {read [number]: E}?}
export type Weighted<T> = {read weight: number, read value: T?}
export type Draw<T> = {read draw: {read [number]: Weighted<T>}}
export type Decision<T> = T | Draw<T>
export type Plan<S, E> = Decision<Step<S, E>>
export type PlanFn<V, S, E> = (V, S) -> Plan<S, E>?

-- The active slots, filters, state owner and operations are narrowed by content.
-- The selection C is a finite list of legal alternatives, or nil for one command.
export type Rule<S = nil, C = nil> = {
    read initial: S,
    read value: ((Value, S) -> Decision<Term>?)?,
    read use: PlanFn<Use<C>, S, World | Fight>?,
    read dawn: PlanFn<Day, S, World>?,
    read dusk: PlanFn<Day, S, Close>?,
    read deploy: PlanFn<Field, S, Opening>?,
    read round: PlanFn<Field, S, Opening>?,
    read hit: PlanFn<Hit, S, Contact>?,
    read acted: PlanFn<Action, S, After>?,
    read result: PlanFn<Result, S, Award>?,
    read gain: PlanFn<Gain, S, Advance>?,
}

-- Optional context for event handlers. Formula and plan evaluations have no
-- access to a live turn, its random stream or another feature's mutable state.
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
