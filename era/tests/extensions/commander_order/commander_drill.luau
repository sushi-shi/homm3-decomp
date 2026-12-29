--!strict
local api = require("./api")

-- One lesson customizes a level. The ordinary rules handle the rest.
local function drill(e: api.CommanderProgress, r: api.CommanderProgressResult)
    if e.phase == "award" then
        if e.earned == 777 then
            r.action, r.experience, r.remaining = "credit", 1000, true
        elseif e.earned == 17 then
            r.action, r.experience, r.gold, r.consume = "credit", 5000, 5, true
        end
    elseif e.phase == "train" and e.human then
        r.action, r.offers = "offer", 2
        r.options[0], r.options[1] = 4, if e.npc.level == 0 then 3 else 4
    elseif e.phase == "answer" then
        -- Only this listener can answer its offer. Attack is not on it.
        r.action, r.learn = "promote", if e.npc.stones[0] == 2 then 0 else e.choice
        r.resistance = r.learn == 4
    end
end

-- Neither a second price nor an unrelated selection should make it to
-- the live spellbook. A malformed choice before a prompt may fall through.
local function magic(e: api.HeroCommand, r: api.HeroCommandResult)
    if e.control ~= "officer" then return end
    if e.study.spell == 15 then
        if e.phase == "start" then
            r.action, r.price, r.prompt = "confirm", 1, "Study this spell for one gold piece?"
        else
            r.action, r.price, r.study.selected = "study", 2, e.study.current
        end
    elseif e.study.spell == 16 then
        r.action, r.study.selected = "study", 15
    end
end

local function claim(e: api.BattleResult, r: api.BattleResultResult)
    if e.stage == "settle" and not e.survived then
        r.commander, r.credit[0] = "survive", true
    end
end

-- Only completed hires count. The Fortress attempts to change the price
-- after class selection. Other towns keep their original price.
local function quote(e: api.TownCommand, r: api.TownCommandResult)
    if e.origin ~= "commander" or e.npc.status ~= "absent" then return end
    r.action, r.offer.operation = "offer", "hire"
    r.offer.prompt.kind, r.offer.prompt.text = "question", "Hire a Commander for 50 gold?"
    r.payment.change[6] = if e.city.faction == 7 and e.step == "input" then -51 else -50
    local id = e.npc.choice
    r.offer.faction = if id >= 0 and id < 9 then id else e.leader.profession//2
    r.offer.experience = 123 + e.npc.memory[0]
    r.offer.memory[0].write, r.offer.memory[0].value = true, e.npc.memory[0]+1
end

return { onTownCommand = api.at(700, quote),
         onCommanderProgress = api.at(700, drill), onHeroCommand = api.at(700, magic),
         onBattleResult = api.at(700, claim) }
