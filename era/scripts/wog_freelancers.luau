--!strict
--@script 57
--@option 21
-- WoG 21. Six companies, the same at all guilds, offer to hunt an enemy. New ones come each week.
local api = require("./api")
local wog = require("./wog")
local say = require("./text_wog_57").say

local function contracts(e: api.Contracts, r: api.ContractsResult)
    local pool: {number} = {}
    for unit = 0, 196 do
        if e.units[unit] and not (unit>=145 and unit<=149 or unit>=160 and unit<=163
            or unit>=174 and unit<=191 or unit==122 or unit==124 or unit==126 or unit==128) then
            table.insert(pool, unit)
        end
    end
    wog.shuffle(pool)
    for i = 0, 5 do r.offers[i] = table.remove(pool) or -1 end
end

local function hire(e: api.Freelancers, r: api.FreelancersResult)
    -- The company occupies an empty map square with a 12-bit quantity.
    -- Price and describe only the creatures that can actually arrive.
    r.count = math.clamp((7-e.tier)^2*e.day//2, 1, 4095)
    r.cost = e.price*r.count//25
    r.line = `{r.count} {if r.count > 1 then e.many else e.one} ({r.cost}{say(121019)}`
end

local function pair(r: api.HirerTalkResult, one: number, first: string, two: number, second: string)
    r.names[0], r.details[0] = say(one), first
    r.names[1], r.details[1] = say(two), second
end

local function talk(e: api.HirerTalk, r: api.HirerTalkResult)
    local topic = e.topic
    -- The texts come in pairs, for several monsters and for one.
    local several = e.count > 1
    local function word(many: number): string return say(if several then many else many+1) end
    if topic == "guild" then
        r.text = say(121005)
        pair(r, 121001, say(121002), 121003, say(121004))
    elseif topic == "busy" then r.text = say(121006)
    elseif topic == "noEnemy" then r.text = say(121072)
    elseif topic == "nobody" then r.text = say(121009)
    elseif topic == "offers" then
        r.text = say(121007)
        r.names[0] = say(121008)
    elseif topic == "leave" then r.text = say(121010)
    elseif topic == "tooPoor" then r.text = say(121013, {Z1 = word(121011)})
    elseif topic == "confirm" then r.text = say(121014, {Z1 = word(121011)})
    elseif topic == "thanks" then r.text = say(121018, {Z1 = word(121016)})
    elseif topic == "whom" then
        r.text = say(121068, {Z1 = word(121060)})
        local who = word(121062)
        pair(r, 121064, say(121065) .. who .. say(121082), 121066, say(121067) .. who .. say(121083))
    elseif topic == "still" then r.text = say(121034)
    elseif topic == "refund" then r.text = say(121035)
    elseif topic == "whichHero" then
        r.names[0] = say(121022)
        r.text = say(121023, {Z3 = word(121020)})
    elseif topic == "unknownHero" then
        r.text = say(121033, {Z1 = e.name, Z2 = word(121029), Z3 = word(121031)})
    elseif topic == "heroAway" then r.text = say(121028, {Z218 = e.name})
    elseif topic == "ownSelf" then r.text = say(121027, {Z3 = word(121024)})
    elseif topic == "ownHero" then r.text = say(121026, {Z218 = e.name})
    elseif topic == "huntHero" then
        r.text = say(121040, {Z2 = word(121036), Z218 = e.name,
            Z231 = say(if e.female then "wog.whom1" else "wog.whom0")})
    elseif topic == "whichPlayer" then
        r.text = say(121045, {Z3 = word(121041), Z4 = word(121043)})
    elseif topic == "huntPlayer" then r.text = say(121057, {Z1 = e.name, Z2 = word(121055)})
    elseif topic == "words" then
        r.names[0] = say(121069)
        r.text = if e.count == 1 then say(121070, {Z1 = e.one}) else say(121071, {Z1 = e.many})
    elseif topic == "betrayed" then
        r.text = say(121081, {Z1 = if several then e.many else e.one, Z2 = word(121073),
            Z3 = word(121075), Z4 = word(121077), Z5 = word(121079)})
    end
end

return {onContracts=contracts, onFreelancers=hire, onHirerTalk=talk}
