--!strict
-- Options of a feature that a person switches on or off as a scenario begins,
-- for a handler of SetupReady. The number `setting` of the feature holds them
-- at first, a bit for each. The choice is saved with the game, and the next
-- scenario of the player begins with it.
--
--     local option = table.freeze({computers = 1})
--     local options = Options.of("camp")
--     options.choose("The camp", {{bit = option.computers, label = "Computer players use it"}})
--     if options.has(option.computers) then ... end
local C = require("./catalog")
local G = require("./game")
local State = require("./state")
local W = require("./world")

-- An option of a feature. The feature names its own, each with a bit.
export type Bit = number
export type Option = {read bit: Bit, read label: string}
export type Options = {
    read value: () -> number,
    read has: (bit: Bit) -> boolean,
    -- A `window` of the rule gets the bits and returns new ones, or nothing for
    -- a plain list of up to twelve rows.
    read choose: (title: string, rows: {Option}, window: ((before: number) -> number?)?) -> (),
}

-- The number `setting` that the last choice was made under. A person who has
-- never chosen has none.
type Setting = number
local setting = table.freeze({none = -1})

local function of(feature: string): Options
    -- Plus one, because zero is a game without a choice.
    local chosen = State.game(feature .. ".options") :: State.Global<C.Saved>

    local function value(): number
        local saved = chosen:get()
        return if saved > 0 then saved - 1 else G.setting(feature)
    end

    local function has(bit: Bit): boolean
        return bit32.btest(value(), bit)
    end

    local function ask(title: string, rows: {Option}, before: number): number?
        local labels: {string}, marked: {number} = {}, {}
        for i, row in ipairs(rows) do
            table.insert(labels, row.label)
            if bit32.btest(before, row.bit) then table.insert(marked, i) end
        end
        local answer = W.ui:check(title, labels, marked)
        if not answer then return nil end
        local bits = 0
        for _, i in ipairs(answer) do bits = bit32.bor(bits, rows[i].bit) end
        return bits
    end

    local function choose(title: string, rows: {Option}, window: ((before: number) -> number?)?)
        local initial, mask = G.setting(feature), 0
        for _, row in ipairs(rows) do mask = bit32.bor(mask, row.bit) end
        local rest = bit32.band(initial, bit32.bnot(mask))
        -- The last choice counts as long as the feature has the same setting.
        local under = State.profile(feature .. ".options.setting", setting.none) :: State.Global<Setting>
        local last = State.profile(feature .. ".options", initial)
        local before = if under:get() == initial then bit32.bor(rest, bit32.band(last:get(), mask)) else initial
        local answer = if window then window(before) else nil
        if not answer then answer = ask(title, rows, before) end
        if not answer then return end
        local new = bit32.bor(rest, bit32.band(answer, mask))
        under:set(initial)
        last:set(new)
        chosen:set(new + 1)
    end

    return table.freeze({value = value, has = has, choose = choose})
end

return table.freeze({of = of})
