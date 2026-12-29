--!strict
--@setting 2
--@option always
-- 0 no refill, 1 end of turn and after neutral battles, 2 neutral battles.
local api = require("./api")
local settings = require("./ai_settings")
local conf = settings.values
-- Handicaps.erm 175. Make travel spells available before the AI
-- compares its school choices.
local function promotion(e:api.HeroLevel,r:api.HeroLevelResult)
    if e.phase~="lessons" or not e.rival.active or e.rival.tyrant or api.profile.human_ai==nil then return end
    r.study.portal=conf.portal>=0 and e.level>=conf.portal
    r.study.fly=conf.fly>=0 and e.level>=conf.fly
    if r.study.portal or r.study.fly then r.action="travel" end
end

-- Handicaps.erm 124. A neutral fight may return the attacker's
-- pre-battle mana, independently of the evening refill.
local function recover(e:api.ArmyRecovery,r:api.ArmyRecoveryResult)
    if api.profile.human_ai~=nil and e.phase=="recover" and e.attacker and e.beforeMana>=0 and conf.mana>0 then
        r.returnMana=true
    end
end
local changes = require("./changes")
-- Handicaps.erm 28-33, huAI_NeutralGrowth. The first surviving human
-- opens this Monday's pass, even when a computer moved first.
local function grow(e: api.Turn, r: api.TurnResult)
    if api.profile.human_ai == nil or conf.growth <= 0 or e.weekday ~= 1
        or e.week <= 1 or e.week == e.handicapWeek then return end
    if e.subject == "summary" then
        changes.objects(r, 54, -1, true)
        r.claimWeek = true
    elseif e.subject == "object" and e.site.kind == 54 then
        local m = e.monster
        if m.tier < 0 or e.week < (m.tier + 1) // 2 then return end
        local extra = math.max(if e.week > 4 then 1 else 0, m.growth * conf.growth // 100)
        if extra > 0 then r.monster.count = math.min(4000, m.count + extra) end
    end
end

local function turn(e: api.Turn, r: api.TurnResult)
    if e.phase == "begin" and e.firstHuman then grow(e, r) end
    if not settings.active(e) then return end
    if e.phase == "end" and conf.mana == 1 and changes.heroes(e, r) then
        r.hero.mana = math.max(0, e.hero.maxMana - e.hero.mana)
    end
    if e.phase ~= "begin" or e.subject ~= "summary" or e.players[e.player].tyrant then return end
    for i = 0, 6 do
        local bonus = if i == 6 then conf.gold elseif i == 0 or i == 2 then conf.income * 2 else conf.income
        r.payment.change[i] = math.min(bonus, 2147483647, 2147483647 - e.wallet.resources[i])
    end
end
return {onScenario=settings.load,onArmyRecovery=api.at(220,recover),onHeroLevel=api.at(485,promotion),onTurn=api.at(1600, turn)}
