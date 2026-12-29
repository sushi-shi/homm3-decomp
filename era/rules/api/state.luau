--!strict
local E = require("./events")
local W = require("./world")

-- Declare a layout once per feature and owner. Use the same declaration
-- order in every callback sharing this owner's state. A fresh owner has
-- zero counters and false flags. Only accepted drafts update the save.
export type Field<T, Draft> = {
    read slot: number,
    read get: ({number}) -> T,
    read set: (Draft, T) -> (),
}

local function layout<Draft>(capacity: number, store: (Draft, number, number) -> ())
    local nextSlot = 0

    local function counter(): Field<number, Draft>
        local slot = nextSlot
        assert(slot < capacity, "too many saved fields for this owner")
        nextSlot += 1
        return table.freeze({
            slot = slot,
            get = function(cells: {number}): number
                return cells[slot]
            end,
            set = function(edits: Draft, value: number)
                store(edits, slot, value)
            end,
        })
    end

    local function flag(): Field<boolean, Draft>
        local value = counter()
        return table.freeze({
            slot = value.slot,
            get = function(cells: {number}): boolean
                return value.get(cells) ~= 0
            end,
            set = function(edits: Draft, on: boolean)
                value.set(edits, if on then 1 else 0)
            end,
        })
    end

    local function counters(count: number): {Field<number, Draft>}
        assert(count > 0 and count % 1 == 0, "counter count must be a positive integer")
        local fields: {Field<number, Draft>} = {}
        for i = 0, count - 1 do fields[i] = counter() end
        return table.freeze(fields)
    end

    return table.freeze({counter = counter, counters = counters, flag = flag})
end

local function record()
    return layout(16, function(edits: {E.MemoryEdit}, slot: number, value: number)
        local edit = edits[slot]
        edit.value = value
        edit.write = true
    end)
end

-- Sites and personal visit records already carry the last accepted values.
local function slots(capacity: number)
    return layout(capacity, function(draft: {number}, slot: number, value: number)
        draft[slot] = value
    end)
end

-- Saved numbers that belong to something in the game. Name a field once,
-- "feature.field", and read or write it for any hero, town, player or the
-- game itself. A field nobody wrote is zero. Any rule may open a field by
-- its name, so a mechanic shares its state by exporting the field.
--
--     local visits = State.hero("vault.visits")
--     visits:set(hero, visits:get(hero) + 1)
export type Saved<Owner> = {
    read get: (self: Saved<Owner>, owner: Owner) -> number,
    read set: (self: Saved<Owner>, owner: Owner, value: number) -> (),
    read on: (self: Saved<Owner>, owner: Owner) -> boolean,
    read mark: (self: Saved<Owner>, owner: Owner, on: boolean) -> (),
}
export type Global = {
    read get: (self: Global) -> number,
    read set: (self: Global, value: number) -> (),
}

local function saved<Owner>(name: string, scope: number, id: (Owner) -> number): Saved<Owner>
    local game = W.game
    local field = {}
    function field.get(_: Saved<Owner>, owner: Owner): number
        return game:stored(name, scope, id(owner)) or 0
    end
    function field.set(_: Saved<Owner>, owner: Owner, value: number)
        assert(game:store(name, scope, id(owner), value), "the saved game is full")
    end
    function field.on(self: Saved<Owner>, owner: Owner): boolean
        return self:get(owner) ~= 0
    end
    function field.mark(self: Saved<Owner>, owner: Owner, on: boolean)
        self:set(owner, if on then 1 else 0)
    end
    return table.freeze(field)
end

-- What becomes of a number when the troops that carry it join others or part.
--
--                 20 with 300 join     10 leave a stack
--                 30 with 100          of 40 with 80
--     average     50 with 180          30 with 80, 10 with 80
--     divide      50 with 400          30 with 60, 10 with 20
--     total       50 with 400          30 with 80, 10 with 0
--     first       50 with 100          30 with 80, 10 with 0
--
-- Recruits come with zero. A number that belongs to a stack as a whole,
-- `total` or `first`, leaves with the last of its troops. Of two `first`
-- numbers the receiving stack's is kept. It is the arriving one's when a
-- player drops a stack on another or whole armies join.
export type Sharing = "average" | "divide" | "total" | "first"
export type SharingOptions = {
    limit: number?,     -- the most a stack holds; troops who would bring more cannot join
    upgrade: number?,   -- the percentage left after the troops were upgraded, 100 without it
}
local ways: {[Sharing]: number} = {average = 0, divide = 1, total = 2, first = 3}

local function troop(name: string, sharing: Sharing, options: SharingOptions?): Saved<W.Troop>
    local game = W.game
    local way = ways[sharing]
    local limit = if options and options.limit then options.limit else 0
    local upgrade = if options and options.upgrade then options.upgrade else 100
    local field = {}
    function field.get(_: Saved<W.Troop>, owner: W.Troop): number
        return game:stored(name, 9, owner.id) or 0
    end
    function field.set(_: Saved<W.Troop>, owner: W.Troop, value: number)
        assert(game:share(name, way, limit, upgrade), "this field of troops is shared in another way elsewhere")
        assert(game:store(name, 9, owner.id, value), "the troops cannot carry this number")
    end
    function field.on(self: Saved<W.Troop>, owner: W.Troop): boolean
        return self:get(owner) ~= 0
    end
    function field.mark(self: Saved<W.Troop>, owner: W.Troop, on: boolean)
        self:set(owner, if on then 1 else 0)
    end
    return table.freeze(field)
end

local function global(name: string): Global
    local game = W.game
    local field = {}
    function field.get(_: Global): number
        return game:stored(name, 0, 0) or 0
    end
    function field.set(_: Global, value: number)
        assert(game:store(name, 0, 0, value), "the saved game is full")
    end
    return table.freeze(field)
end

return table.freeze({
    record = record,
    slots = function() return slots(8) end,
    memo = function() return slots(4) end,
    game = global,
    player = function(name: string): Saved<W.Player>
        return saved(name, 1, function(p: W.Player) return p.color end)
    end,
    hero = function(name: string): Saved<W.Hero>
        return saved(name, 2, function(h: W.Hero) return h.id end)
    end,
    -- As `hero`, and the hero keeps the number on the next map of a campaign.
    career = function(name: string): Saved<W.Hero>
        return saved(name, 6, function(h: W.Hero) return h.id end)
    end,
    town = function(name: string): Saved<W.Town>
        return saved(name, 3, function(t: W.Town) return t.id end)
    end,
    -- A number that the troops of an army carry with them when stacks split
    -- and join, when armies trade, in a battle and into a town. It is gone
    -- with the troops. A band on the map carries nothing.
    --
    --     local wounds = State.troop("hospital.wounds", "average")
    troop = troop,
    -- One number per kind of creature.
    creature = function(name: string): Saved<W.Creature>
        return saved(name, 5, function(c: W.Creature) return c.id end)
    end,
    -- A number of the player's profile. It outlives the game and belongs to
    -- no saved one. `missing` counts until something was kept.
    profile = function(name: string, missing: number): Global
        local field = {}
        function field.get(_: Global): number
            return W.game:kept(name, missing) or missing
        end
        function field.set(_: Global, value: number)
            W.game:keep(name, value)
        end
        return table.freeze(field)
    end,
    -- One number per map square. It stays with the square when the object goes.
    object = function(name: string): Saved<W.Object>
        return saved(name, 4, function(o: W.Object) return o.square end)
    end,
    -- A number that a wandering band takes along. It is forgotten when the
    -- band is gone. Only for objects with a `roamer`.
    band = function(name: string): Saved<W.Object>
        return saved(name, 8, function(o: W.Object) return o.roamer - 1 end)
    end,
    -- One number per kind of creature.
    creature = function(name: string): Saved<W.Creature>
        return saved(name, 5, function(c: W.Creature) return c.id end)
    end,
    -- The next three belong to the current battle and are forgotten when it
    -- ends. If the player fights it again, those of the battle and of a side
    -- keep their numbers. The stacks are new ones and begin at zero.
    battle = function(name: string): Saved<W.Battle>
        return saved(name, 16, function(_: W.Battle) return 0 end)
    end,
    side = function(name: string): Saved<number>
        return saved(name, 17, function(side: number) return side end)
    end,
    stack = function(name: string): Saved<W.Stack>
        return saved(name, 18, function(s: W.Stack) return s.id end)
    end,
})
