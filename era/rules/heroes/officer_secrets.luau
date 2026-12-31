--!strict
-- Two classes of officers are secret. The Fire Mage opens with the credits of
-- one officer. The Ancient opens to a player who clicks the first classes in
-- the order that the obelisks tell. The profile of the player remembers both.
local C = require("../api/catalog")
local E = require("../api/events")
local N = require("../api/numbers")
local State = require("../api/state")
local T = require("../api/text")
local W = require("../api/world")
local Careers = require("./careers")
local Commanders = require("./commanders")
local Records = require("./class_records")
local Roles = require("./career_officer_roles")
local ui, role = W.ui, Records.role

local secret = Roles.secret
local credits = 125
-- All first classes in the order of the riddle.
local order: {Records.Role} = {
    role.supporter, role.scout, role.defender, role.fighter, role.leader, role.caster, role.ranger, role.undead,
    role.fireMage
}

local known = State.profile("careers.secretClasses", 0)
-- The same for this game, so that a save keeps what its player had, and how
-- many clicks were right so far.
local here, progress = State.game("officers.secretClasses"), State.game("officers.riddle")

local function unlocks(): number
    return bit32.bor(known:get(), here:get())
end

local function open(secret: Roles.Secret, path: Records.Role)
    here:set(bit32.bor(unlocks(), secret))
    known:set(bit32.bor(known:get(), here:get()))
    ui:sound("ULTIMATEARTIFACT.wav")
    ui:message(T.advanced_classes.officers.classUnlocked({path = Roles.names[path]}),
        {C.picture.monster, N.crowd(C.creature.faerieDragon, 1)})
end

-- A click in the window with the first classes, none for anything else in it.
local function clicked(path: Records.Role)
    if bit32.btest(unlocks(), secret.ancient) then return end
    local at = progress:get()
    if path == 0 or at >= #order or path ~= order[at + 1] then
        if at ~= 0 then progress:set(0) end
        return
    end
    progress:set(at + 1)
    if at + 1 == #order then open(secret.ancient, role.ancient) end
end

local function fought(e: E.HeroFought, _: E.HeroFoughtResult)
    local owner = e.hero.owner
    if e.human and owner and owner.present and Commanders.of(e.hero) and Careers.credits:get(e.hero) >= credits
        and not bit32.btest(unlocks(), secret.fireMage) then
        open(secret.fireMage, role.fireMage)
    end
end

-- The obelisks of the map, counted from 1, each tell one place of the riddle.
local function clue(obelisk: number): string?
    local path = order[obelisk]
    if bit32.btest(unlocks(), secret.ancient) or not path then return nil end
    return T.advanced_classes.officers.ancientClue({choice = obelisk, path = Roles.names[path]})
end

return table.freeze({
    unlocks = unlocks, clicked = clicked, fought = fought, clue = clue,
    credits = credits, fireMage = secret.fireMage, ancient = secret.ancient,
})
