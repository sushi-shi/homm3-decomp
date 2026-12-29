--!strict
--@number 5
--@setting 0
-- The native check changes only this listener's live setting between trials.
local api = require("./api")
local stock = require("./ids").resource

local changes = require("./changes")
local seen = 0

local function objectWalk(e: api.Turn, r: api.TurnResult, mode: number)
    if mode == 102 then
        changes.remember(r.memory[5], seen)
    elseif e.subject == "summary" then
        seen = 0
        changes.objects(r, 54, 36, true)
        changes.objects(r, 26, 23, false, true)
        changes.objects(r, 54, 36, true, mode == 103)
        if mode == 104 then r.walk = "none" end
        if mode == 75 then r.monster.count = 199 end
        if mode == 77 then r.claimWeek = true end
    elseif e.subject == "object" then
        seen += 1
        assert(e.site.x == ({11,14,7,14,7})[seen] and e.site.z == 0)
        assert(e.site.row == ({1,0,0,2,2})[seen])
        assert(e.site.total == (if seen == 1 then 1 else 2))
        if mode == 105 then changes.remember(r.memory[5], -1) end
        if mode == 76 then r.monster.count = 123 end
        if mode >= 78 and mode <= 79 and e.site.kind == 54 then
            r.monster.count = 199
            r.monster.upgrade = mode == 78
            r.monster.recordCap = mode == 79
        end
    end
end

local function transfer(r: api.TurnResult, mode: number)
    r.transfer.enabled = true
    r.transfer.to = if mode == 9 then 5 else 1
    r.transfer.amount[stock.wood] = 2
    r.transfer.amount[stock.gold] = 5
    r.transfer.amount[stock.mithril] = 3
    if mode == 10 then r.payment.change[stock.mercury] = 1 end
end

-- The host owns the question until the answer. Follow-ups receive a new
-- snapshot, including the freshly committed receipt on the final notice.
local function offer(e: api.Turn, r: api.TurnResult, mode: number)
    if mode == 110 then
        if e.subject == "summary" then
            assert(e.step == 0 and e.reply == 0)
            r.walk = "roster"
            return
        end
        assert(e.hero.id == 0)
        if e.step == 0 then
            assert(e.reply == 0)
            r.prompt.kind, r.prompt.text, r.step = "question", "Hire more of this troop?", 1
            r.prompt.count = 1
            r.prompt.pictures[0].kind, r.prompt.pictures[0].number = 21, e.army[0].unit
        elseif e.step == 1 then
            if e.reply ~= 1 then return end
            r.prompt.kind, r.prompt.text, r.step = "amount", "How many?", 2
            r.prompt.title = "Recruit"
            r.prompt.minimum, r.prompt.maximum = 1, e.wallet.resources[stock.wood]
        elseif e.step == 2 then
            if e.reply < 1 then return end
            r.payment.change[stock.wood], r.army[0].count = -e.reply, e.reply
            r.memory[13].write, r.memory[13].value = true, e.reply
            r.step = 3
        else
            assert(e.step == 3 and e.reply == 1 and e.interactive)
            assert(e.memory[13] == 2 and e.army[0].count == 6 and e.wallet.resources[stock.wood] == 0)
            r.prompt.kind, r.prompt.text = "notice", "Two recruits joined."
        end
    elseif mode == 111 then
        r.prompt.kind, r.prompt.text = "notice", "Mixed payment"
        r.payment.change[stock.gold] = 50
        r.memory[13].write, r.memory[13].value = true, 6
    elseif mode == 112 then
        r.memory[13].write, r.memory[13].value = true, 7
        r.step = 1
    elseif mode == 113 then
        r.prompt.kind, r.prompt.text, r.prompt.count = "notice", "Unknown artifact", 1
        r.prompt.pictures[0].kind, r.prompt.pictures[0].number = 8, 999
    elseif mode == 114 then
        r.prompt.kind, r.prompt.text, r.step = "question", "Try again?", 1
    elseif mode == 115 then
        r.prompt.kind, r.prompt.text = "notice", "Summary notice"
    elseif mode == 116 then
        r.prompt.kind, r.prompt.text, r.walk = "notice", "Mixed walk", "heroes"
    elseif mode == 117 then
        r.prompt.title = "Stray title"
        r.payment.change[stock.gold] = 1
    elseif mode == 118 then
        r.prompt.kind, r.prompt.text = "notice", "Mixed grant"
        r.hero.movement = 30
    elseif mode == 119 then
        if e.step == 0 then
            r.prompt.kind, r.prompt.text, r.step = "amount", "Enter zero", 7
            r.prompt.maximum = 1
        else
            assert(e.step == 7)
            r.memory[14].write, r.memory[14].value = true, if e.reply == 0 then 100 else e.reply
        end
    end
end

local function guests(e: api.Turn, r: api.TurnResult, mode: number)
    if e.subject == "summary" then
        r.walk = "roster"
    elseif e.step == 0 then
        assert(e.hero.id == 0 and e.interactive == (mode ~= 121))
        r.join.count, r.join.leaveGuards = 2, true
        r.join.units[0], r.join.amounts[0] = 2, 3
        r.join.units[1], r.join.amounts[1] = 0, 2
        if mode == 122 then r.payment.change[stock.wood] = -1 end
        if mode == 124 then r.join.amounts[0] = 0 end
        r.step = 4
    else
        assert(e.step == 4 and e.reply == 1 and e.army[0].count == 6 and e.army[1].unit == 2)
        changes.remember(r.memory[12], e.army[1].count)
    end
end

-- An independent equipment trade, including stale, mixed and invalid offers.
local function prizes(e: api.Turn, r: api.TurnResult, mode: number)
    if e.subject=="summary" then
        r.walk=if mode==164 then "heroes" else "inventories"
        return
    end
    if e.subject~="hero" or e.hero.id~=0 then return end
    if e.step==2 then
        assert(e.reply==1 and e.hero.inventory.pack[63]==-1 and e.hero.inventory.pack[62]==56)
        changes.remember(r.memory[6],e.hero.movement)
        return
    end
    if (mode==165 or mode==169) and e.step==0 then
        r.prompt.kind,r.prompt.text,r.step="question","Trade the item in the last slot?",1
        return
    end
    if mode==167 then
        r.hero.prize.kind,r.hero.prize.id,r.hero.prize.amount="encounter",0,10
        r.step=1
        return
    end
    r.use.gain,r.use.slot,r.use.packed="exchange",63,mode~=163
    if mode==161 then r.payment.change[stock.wood]=-1 end
    if mode==162 then
        r.hero.prize.kind,r.hero.prize.id,r.hero.prize.amount="primary",4,1
    elseif mode==166 then
        r.army[0].count=3
    else
        r.hero.movement=25
        if mode==160 then r.step=2 end
        if mode==168 then r.army[0].count=2 end
    end
end

local function probe(e: api.Turn, r: api.TurnResult, mode: number)
    if mode >= 180 and mode <= 186 then
        r.walk = "tavern"
    elseif mode >= 150 and mode <= 159 then
        if e.afterActors and mode ~= 153 then
            assert(mode == 159)
            changes.remember(r.memory[7], 159)
            return
        end
        if mode ~= 150 then r.walk = "actors" end
        r.actors.count = if mode == 153 then 0 else 1
        if mode == 151 then r.actors.passes[1].token = 2 end
        if mode == 152 then r.actors.claim = true end
        if mode == 157 then r.actors.passes[0].towns = true end
    elseif mode >= 144 and mode <= 146 then
        r.forecast.write, r.forecast.week = mode ~= 145, 35
        if mode == 146 then r.payment.change[stock.wood] = -1 end
    elseif mode >= 140 and mode <= 143 then
        if mode ~= 140 and e.subject == "summary" then
            changes.objects(r,53,7)
        else
            r.guard.action = "replace"
            r.guard.guards[0].unit = if mode == 142 then -1 else 0
            r.guard.guards[0].count = 40
            if mode == 143 then r.monster.count = 1 end
        end
    elseif mode >= 107 and mode <= 109 then
        if mode ~= 108 then r.creature.hp = 5 end
        if mode ~= 109 then changes.remember(r.memory[5], -1) end
    elseif e.phase == "begin" and mode == 106 then
        if e.subject == "summary" then
            r.walk, r.refresh = "heroes", true
        else
            assert(e.hero.basic == 0 and e.hero.upgraded == 1)
        end
    elseif e.phase == "begin" and mode >= 125 and mode <= 128 then
        if mode == 125 then
            r.chat = "no audience"
            r.payment.change[stock.gold] = 50
        elseif e.subject == "summary" then
            r.walk = "heroesThenSummary"
        elseif e.subject == "afterHeroes" then
            r.payment.change[stock.gold] = 50
            if mode == 126 then r.walk = "heroes" end
            if mode == 127 then r.hero.movement = 1 end
            if mode == 128 then r.step = 1 end
        end
    elseif mode >= 160 and mode <= 169 then
        prizes(e, r, mode)
    elseif mode >= 120 and mode <= 124 then
        guests(e, r, mode)
    elseif mode >= 110 and mode <= 119 then
        offer(e, r, mode)
    elseif e.phase == "day" and ((mode >= 101 and mode <= 105) or (mode >= 75 and mode <= 79)) then
        objectWalk(e, r, mode)
    elseif e.phase == "day" then
        assert(e.player == -1 and e.wallet.player == -1)
        if mode == 1 then r.payment.change[stock.gold] = 100 end
        r.memory[0].write, r.memory[0].value = true, 73
    elseif e.phase == "begin" and mode >= 71 and mode <= 74 then
        if e.subject == "summary" then
            r.walk = "ranking"
        elseif e.subject == "ranking" then
            assert(e.candidates.count == 2 and e.candidates.heroes[0].id == 0 and e.candidates.heroes[1].id == 1)
            r.ranking.write, r.ranking.count = true, 2
            r.ranking.heroes[0].slot = 0
            r.ranking.heroes[1].slot = if mode == 71 then 0 elseif mode == 72 then 2 else 1
            if mode == 73 then r.ranking.heroes[2].value = 1 end
            if mode == 74 then r.payment.change[stock.gold] = 50 end
        end
    elseif e.phase == "settle" then
        assert(e.player == 5 and e.wallet.player == 5 and e.subject == "summary")
        transfer(r, mode)
    elseif e.phase == "ready" and e.first then
        -- Same number and priority as turn_review. Profile order breaks the tie.
        if e.wallet.resources[stock.gold] == 2 and e.wallet.resources[stock.mercury] == 0 then
            r.payment.change[stock.mercury] = 3
        end
    elseif e.phase == "ready" and e.subject == "summary" then
        if mode == 11 then
            transfer(r, mode)
        elseif mode == 71 then
            r.hero.movement = 25
            r.payment.change[stock.gold] = 100
            r.memory[0].write, r.memory[0].value = true, -1
        elseif mode == 13 then
            r.army[0].count = 1
            r.payment.change[stock.gold] = 100
            r.memory[0].write, r.memory[0].value = true, -1
        else
            r.walk = if mode == 12 then "roster" else "heroes"
            if mode == 7 then r.payment.change[stock.gold] = 100 end
        end
    elseif e.phase == "ready" then
        assert(e.hero.id == 0 or e.hero.id == 2)
        if e.hero.id ~= 0 then return end
        if mode == 6 then
            r.walk = "roster"
        elseif mode == 16 then
            r.memory[0].value = -1
            r.payment.change[stock.sulfur] = 1
        elseif mode == 12 then
            assert(e.memory[1] == 0)
            r.memory[1].write, r.memory[1].value = true, 99
        else
            r.army[0].count = if mode == 14 then -8 elseif mode == 15 then 2147483647 else 2
            if mode == 3 then r.army[6].count = 1 end
            if mode == 72 then r.hero.mana = 65535 end
            if mode == 73 then r.hero.experience = 2147483647 end
            if mode == 74 then r.hero.movement = 2147483647 end
            r.payment.change[stock.gold] = -1
            r.payment.change[stock.wood] = if mode == 4 then -3 else -1
            r.payment.change[stock.mithril] = if mode == 5 then -3 else -1
            r.memory[0].write, r.memory[0].value = true, -1
        end
    end
end

local function draft(e: api.TavernOrder, r: api.TavernOrderResult, mode: number)
    if e.stage == "gate" then
        r.visit = true
        if mode == 182 then r.slot = 1 end
    elseif e.stage == "offers" then
        if mode == 184 then
            r.release = true
        else
            r.hire = true
            if mode == 183 then r.slot = 1 end
            if mode == 185 then r.insert = 1 end
        end
    end
end

local function actor(e: api.TurnActor, r: api.TurnActorResult, mode: number)
    if mode == 157 then
        if e.town.id == 0 then r.action, r.troops[0] = "grow", 2147483647 end
        return
    end
    assert(e.player == 0 and e.subject == "hero")
    if e.hero.id ~= 0 then return end
    if mode == 154 then
        r.action, r.troops[0], r.experience = "supply", 2147483647, 1000
    elseif mode == 155 then
        r.action, r.primary[0], r.primary[1] = "reduce", 1, 255
    elseif mode == 156 then
        r.action, r.count, r.forget, r.spells[0] = "exchange", 1, 8, 8
    elseif mode == 158 then
        r.action, r.mana, r.experience = "magic", 5, 1
    elseif mode == 159 then
        if e.cursor == 0 then
            r.action, r.troops[0], r.cursor = "supply", 2, 1
        else
            assert(e.cursor == 1 and e.army[0].count == 12)
            r.action, r.mana = "magic", 5
        end
    end
end

local function recover(e: api.ArmyRecovery, r: api.ArmyRecoveryResult, mode: number)
    if mode < 129 or mode > 132 or e.phase ~= "recover" then return end
    r.returnMana = true
    r.restore[0] = 1
    r.restore[1] = if mode == 129 then 2147483647 else 2
end

local function study(e: api.HeroLevel, r: api.HeroLevelResult, mode: number)
    if mode < 133 or mode > 137 or e.phase ~= "learned" then return end
    r.action = "retrain"
    if not e.rival.bare and mode ~= 133 then return end
    r.study.steps = if mode == 134 then 1 else 2
    r.study.skill[0] = 3 -- Scouting
    if mode ~= 134 then
        r.study.skill[1] = 22 -- Offense
        r.study.level[1] = if mode == 135 then 3 else e.rival.skills[3]
    end
    if mode == 136 then r.study.level[2] = 1 end
end

return { onTurn = api.at(1500, probe), onArmyRecovery = api.at(100, recover),
    onHeroLevel = api.at(400, study), onTurnActor = api.at(100, actor),
    onTavernOrder = api.at(100, draft) }
