--!strict
-- An officer earns credits in battle: for up to four stacks that it defeats
-- and for some of its casts. With the first it asks for a class, with thirty
-- for a better one. A Fire Mage learns from every burst of its fire.
local E = require("../api/events")
local G = require("../api/game")
local C = require("../api/catalog")
local State = require("../api/state")
local W = require("../api/world")
local Careers = require("./careers")
local Classes = require("./officer_classes")
local Commanders = require("./commanders")
local Officers = require("./career_officers")
local Records = require("./class_records")
local Secrets = require("./officer_secrets")
local ui, role = W.ui, Records.role

-- By side: the credits of this battle, the stacks that fell to the blow that
-- is still going on, and whether the player waits with a new class.
local earned, felled = State.side("officers.earned"), State.side("officers.felled")
local waits = State.side("officers.waits")

type Deed = "kill" | "burst" | "cast"
local function credit(battle: W.Battle, side: number, deed: Deed)
    local hero = battle:hero(side)
    local c = Commanders.of(hero)
    local owner = if hero then hero.owner else nil
    if not hero or not c or not owner then return end
    local o = Officers.profile(hero, c)
    -- Lessons of fire are apart from the four credits. An Ancient who was a
    -- Fire Mage before has them too.
    local before = if deed == "burst" then 0 else earned:get(side)
    if deed == "burst" then
        if o.path ~= role.fireMage and o.inherited ~= role.fireMage then return end
    elseif not owner.human or before >= 4 then
        return
    end
    local kills = o.kills
    if kills < o.maximum then
        kills += 1
        Careers.credits:set(hero, kills)
        if deed ~= "burst" then earned:set(side, before + 1) end
        if o.path == role.ancient then
            local trait = Careers.ancient[G.roll(Records.trait.attack, Records.trait.aura)]
            local gain = if o.kills > 100 then 4 else 2
            trait:set(hero, trait:get(hero) + gain)
            Careers.ancientTotal:set(hero, Careers.ancientTotal:get(hero) + gain)
        end
        if not battle.quick then ui:sound("MAGCHDRN.wav") end
    end
    -- An invitation that the player declined comes again in the next battle.
    -- bare number: the credits are counted
    local ready = (before == 0 and o.path == role.none and kills > 0)
        or (o.path >= role.fighter and o.path <= role.fireMage and kills >= 30 and (before == 0 or kills == 30)
            and (o.path ~= role.fireMage or bit32.btest(Secrets.unlocks(), Secrets.ancient)))
    if ready and owner.present and not waits:on(side) then
        if not Classes.invite(hero, c) then waits:mark(side, true) end
    end
    local stack = Commanders.stack(battle, side)
    if stack and stack.alive then Officers.fit(stack, Officers.profile(hero, c)) end
end

local function begin(_e: E.BattleSetup, _: E.BattleSetupResult)
    for side = C.side.attacker, C.side.defender do
        earned:set(side, 0)
        felled:set(side, 0)
        waits:set(side, C.flag.no)
        Officers.distance:set(side, 0)
        Officers.chance:set(side, C.saved.none)
    end
end

local function fallen(e: E.TroopsLost, _: E.TroopsLostResult)
    local source = e.source
    if source and not e.stack.alive and e.stack.side ~= source.side and Commanders.leads(source) then
        felled:set(source.side, math.min(4, felled:get(source.side) + 1))
    end
end

local function struck(e: E.Attacked, _: E.AttackedResult)
    local source = e.source
    local count = if Commanders.leads(source) then felled:get(source.side) else 0
    if count == 0 then return end
    felled:set(source.side, 0)
    -- A Fire Mage learns from the fire alone.
    if not source.alive or Careers.officer:get(assert(source.owner)) == role.fireMage then return end
    for _ = 1, count do credit(e.battle, source.side, "kill") end
end

local function cast(e: E.Ordered, _: E.OrderedResult)
    local stack = e.stack
    if stack and Commanders.leads(stack) and Careers.officer:get(assert(stack.owner)) ~= role.none
        and G.roll(1, 100) <= 50 then
        credit(e.battle, stack.side, "cast")
    end
end

-- The fire of a Fire Mage has burst.
local function burst(battle: W.Battle, side: number)
    credit(battle, side, "burst")
end

-- The hero who attacks remembers the wins with each artifact of a Commander,
-- whoever of its Commanders wore it.
local item = C.item
local function wear(e: E.HeroFought, _: E.HeroFoughtResult)
    local hero = e.hero
    local c = Commanders.of(hero)
    if e.side ~= C.side.attacker or not hero.owner or not c then return end
    for i = Commanders.place.first, Commanders.place.last do
        local id = c.equipment[i]
        if id < item.axeOfSmashing or id > item.slavasRingOfPower then continue end
        local wins = Careers.gearWins[id - item.axeOfSmashing]
        wins:set(hero, wins:get(hero) + 1)
        c.battles[i] = math.min(10000, wins:get(hero) // 2)
    end
    Commanders.save(hero, c)
end

return table.freeze({
    begin = begin, fallen = fallen, struck = struck, cast = cast, burst = burst, wear = wear,
})
