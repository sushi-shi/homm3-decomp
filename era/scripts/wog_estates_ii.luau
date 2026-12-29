--!strict
--@setting 100
--@script 14
--@option 191
-- WoG 191. Gold by experience and one more resource each day.
-- The setting is the gold per 100,000 experience with Expert Estates.
local api = require("./api")
local changes = require("./changes")
local ids = require("./ids")
local estates = ids.skill.estates
local say = require("./text_wog_14").say
local cycle, mithrilChoice = 8, 15
local gold, mithril = 6, 7
local days = {"164016", "164017", "164018", "164019", "164020", "164021", "164022"}

local function bonus(rank: number, experience: number, specialist: boolean, percent: number): number
    local maxGold = if specialist then 5000 else 2000
    -- The largest product of experience and rate still fits exactly in a Luau number.
    local scaled = math.max(0, experience) * math.clamp(percent, 0, 100000)
    return math.min(maxGold, scaled // 100000 // 2 ^ (3-rank))
end

local function mithrilChance(luck: number): number
    return if luck == 0 then 10 else math.clamp(luck * 10, 0, 100)
end

local function income(e: api.Estates, r: api.EstatesResult, percent: number)
    if e.level < 1 or e.rank == 0 then return end
    r.extra += bonus(e.rank, e.experience, e.specialist, percent) + (if e.choice == 14 then 350 else 0)
end

-- Give each resource independently. A full wood store still allows ore.
local function award(e: api.Turn, r: api.TurnResult, resource: number, count: number)
    if changes.room(e.wallet, r.payment, resource) >= count then
        r.payment.change[resource] += count
    end
end

local function morning(e: api.Turn, r: api.TurnResult)
    if e.phase ~= "begin" or e.day <= 1 or e.player < 0 then return end
    -- A garrison hero only supplies the ordinary gold income.
    if e.subject == "summary" then
        r.walk = "roster"
        return
    end
    if e.subject ~= "hero" then return end
    local h = e.hero
    local rank, specialist = h.skills[estates], h.specialty == estates
    if rank == 0 then return end

    -- The choice and most recent gift follow the hero. The introduction
    -- belongs to the player. Finish it before spending any random draw.
    if e.interactive and e.memory[2] == 0 and rank == 3 and (h.level >= 10 or specialist) then
        if e.step == 0 then
            local prompt = r.prompt
            r.step, prompt.kind = 1, "notice"
            prompt.text = say("164015", {["Z-1"] = if e.mithril then say("164014") else ""})
            prompt.count = 1
            prompt.pictures[0].kind, prompt.pictures[0].number = 20, estates * 3 + 2 + rank
            if e.mithril and h.level >= 10 then
                prompt.count = 2
                prompt.pictures[1].kind, prompt.pictures[1].number = 7, 0
            end
            return
        end
        changes.remember(r.memory[2], 1)
    end
    local choice = e.memory[0]
    if choice == 0 and h.level < 10 then choice = api.draw(1, 6) end
    if choice < cycle and specialist then choice += 8 end
    if choice < cycle and h.level >= 10 then
        choice = if rank == 3 and e.mithril then mithrilChoice else cycle
    end
    local kind = 0
    if choice < cycle then kind = choice
    elseif choice == cycle then kind = e.weekday
    elseif choice < mithrilChoice then kind = choice - 8
    elseif api.draw(0, 99) < mithrilChance(h.luck) then kind = mithril
    else kind = e.weekday end
    if kind == mithril and not e.mithril then kind = gold end
    if kind == 1 then
        award(e, r, 0, 1)
        award(e, r, 2, 1)
    elseif kind == gold then
        -- A fixed gold choice is already part of the ordinary income.
        if choice ~= 14 then award(e, r, gold, 350) end
    else
        award(e, r, if kind == 2 then 1 else kind, 1)
    end
    changes.remember(r.memory[0], choice)
    changes.remember(r.memory[1], kind + 1)
end

local function general(level: number): string
    if level <= 1 then return say("164023") end
    if level <= 6 then return say("164024", {V2=level}) end
    return say("164025")
end

local function view(e: api.EstateView, r: api.EstateViewResult, percent: number)
    -- Estates I and the short descriptions leave the name and the rank to the game.
    local short = (api.profile.wog_skill_text or 0) ~= 0
    if e.rank == 0 or (e.area ~= 1 and (api.profile.wog_estates_i ~= nil or short)) then return end
    r.handled = true
    local choice = e.choice
    if e.level < 10 then
        if choice == 0 then choice = api.draw(1, 6) end
    elseif choice < cycle then
        choice = cycle
    end
    if choice < cycle and e.specialist then choice += 8 end
    r.choice = choice

    local ask = e.left and e.rank == 3 and e.mine and choice >= cycle
    local today = {["Z-3"] = say(days[e.weekday])}
    local ending
    if not e.mine or choice < cycle then
        ending = general(e.level)
    elseif choice == cycle then
        ending = say(if not e.left then "164028" elseif e.rank < 3 then "164026" else "164027", today)
    elseif choice < mithrilChoice then
        ending = say(if e.left then "164029" else "164030")
    else
        local chance = mithrilChance(e.luck)
        ending = say(if e.left then "164031" else "164032", {V2=chance, V3=e.luck})
    end

    local kind
    if choice < cycle then kind = choice
    elseif choice == cycle then kind = e.weekday
    elseif choice < mithrilChoice then kind = choice - 8
    else kind = e.given - 1 end -- the last morning's kind, none before the first one
    r.wood = kind == 1
    r.resource = if kind == 1 then 2 elseif kind == 2 then 1
                 elseif kind == mithril and not e.mithril then gold else kind
    r.amount = if r.resource == gold then 350 else 1

    local total, parts = e.base, ""
    if api.profile.wog_estates_i ~= nil then
        local extra = e.rank * 5 * e.level
        total += extra
        parts = " + " .. extra .. " (" .. say("wog.191.estates") .. "I)"
    end
    local extra = bonus(e.rank, e.experience, e.specialist, percent) + (if choice == 14 then 350 else 0)
    total += extra
    parts ..= " + " .. extra .. " (" .. say("wog.191.estates") .. "II)"
    r.text = say("wog.191.dlg", {level=e.title, gold=total, base=e.base, bonus=parts, ["end"]=ending})
    r.ask = ask
    r.question = say("164038")
end

local function setup(_: api.FactionSetup, r: api.FactionSetupResult)
    r.options.estatesII = true
end
return {onFactionSetup=setup, onEstates=income, onTurn=api.at(2000, morning), onEstateView=view}
