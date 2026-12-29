--!strict
--@option 788
-- ERA Scripts 788. A defeat rerolls a hero. Retreat and surrender keep the hero.
local api = require("./api")
local reborn = require("./es_reborn")
local say = require("./text_es788").say

local function announce(e: api.AuraNotice, r: api.AuraNoticeResult)
    r.text = say("es.788.battleLog" .. e.aura, {hero=e.hero})
end

local function aura(e: api.BattleTraits, r: api.BattleTraitsResult)
    if e.unit == 149 then return end
    if e.aura == 0 and r.attack >= 1 then r.attack //= 2 end
    if e.aura == 1 and r.defense >= 1 then r.defense //= 2 end
    if e.aura == 2 and r.low < r.high then r.high = r.low end
    if e.aura == 3 and r.speed >= 2 then r.speed //= 2 end
end

local function damage(e: api.BattleDamage | api.BattleEstimate, r: {damage: number})
    if e.hit.step ~= "magic" then return end
    local h = e.hit.caster
    if h.hero >= 0 and h.reborn and e.hit.spell >= 4 and h.spellSpecialty == e.hit.spell then
        r.damage = math.min(2147483647, r.damage + r.damage * h.level * 5 // 100)
    end
end
return { onRebirth = reborn.rebirth, onRebornSkills = reborn.skills, onRebornText = reborn.describe,
    onBattleTraits = aura, onAuraNotice = announce, onBattleDamage = damage, onBattleEstimate = damage }
