--!strict
--@script 70
--@option 108
-- WoG 108 (script 70). The merchant looks at every scroll and then at 32 artifacts
-- in the backpack, one of each kind, and trades them for something better.
-- memo: the next thing to look at, the trades and the scrolls so far, a missing book.
local api = require("./api")
local actions = require("./visit_actions")
local school = require("./academies")
local say = require("./text_wog_70").say
local MERCHANT, SCROLLS = 8, 70
local UNIT, ART, SPELL, LESSON, NOTHING = 21, 8, 9, 17, -1

-- What he pays: a picture with its number, and how many creatures.
type Deal = {id: number, kind: number, value: number, count: number}
local deals: {Deal} = {}
local function deal(id: number, kind: number, value: number, count: number?)
    table.insert(deals, {id=id, kind=kind, value=value, count=count or 0})
end
deal(7, UNIT, 15, 50)
deal(13, UNIT, 17, 15)
deal(15, ART, 16)
deal(19, 5, 5)
deal(25, 33, 1)
for id = 46, 51 do deal(id, 6, 1500) end
deal(52, NOTHING, 0)
deal(53, 6, 1830)
deal(54, 6, 600)
deal(55, 6, 2500)
deal(56, 6, 2000)
deal(58, 6, 4000)
deal(63, UNIT, 5, 15)
deal(66, 4, 10)
deal(67, 5, 10)
deal(68, 1, 10)
deal(71, 0, 15)
deal(72, UNIT, 150, 2)
deal(73, NOTHING, 0)
deal(76, SPELL, 54)
deal(83, 6, 2500)
deal(84, 6, 2000)
deal(85, 6, 500)
deal(92, LESSON, 2000)
deal(93, ART, 79)
deal(106, SPELL, 17)
deal(118, 2, 15)

local function register(e: api.Landmark, r: api.LandmarkResult)
    if e.id == MERCHANT then r.name = say(108000) end
end

local function go(r: api.VisitResult, phase: number) r.action, r.phase = "again", phase end

local function find(e: api.Visit, index: number): number
    for slot = 0, 63 do
        local item = e.items[slot]
        if index < SCROLLS then
            if item.id == 1 and item.scroll == index then return slot end
        elseif item.id == deals[index-SCROLLS+1].id then
            return slot
        end
    end
    return -1
end

local function agree(e: api.Visit, r: api.VisitResult, index: number)
    r.remove, r.memo[1] = find(e, index), e.memo[1]+1
    go(r, 1)
    if index < SCROLLS then
        r.payment.change[6] = 500
        if e.human then
            local text = if e.memo[2] == 1 then 108082 elseif e.memo[1] == 0 then 108083 else 108084
            school.show(r, say(text), {6,500})
        end
        return
    end
    local d = deals[index-SCROLLS+1]
    if d.kind == UNIT then
        r.hire[0], r.hired[0] = d.value, d.count
    elseif d.kind == ART then
        r.artifact, r.stow = d.value, true
    elseif d.kind == LESSON then
        r.experience = d.value
    elseif d.kind == SPELL then
        if e.spellbook then r.spell = d.value elseif e.human then r.phase = 3 end
    elseif d.kind == 33 then
        r.power[2] = d.value
    elseif d.id == 52 then
        r.reveal = 30
    elseif d.id == 73 then
        r.mana = math.min(32767, e.mana+60)
    else
        r.payment.change[d.kind] = d.value
    end
    if not e.human then return end
    r.prompt = say(108004 + 2*(index-SCROLLS))
    if d.kind ~= NOTHING then r.pictures[0].kind, r.pictures[0].id = d.kind, d.value end
end

local function visit(e: api.Visit, r: api.VisitResult)
    if e.phase == 0 then
        if e.human then r.prompt = say(108002) end
        go(r, 1)
    elseif e.phase == 1 then
        for index = e.memo[0], SCROLLS+#deals-1 do
            if find(e, index) < 0 then continue end
            r.memo[0] = index+1
            if index < SCROLLS then r.memo[2] = e.memo[2]+1 end
            if not e.human then
                -- The computer refuses creatures.
                if index < SCROLLS or deals[index-SCROLLS+1].kind ~= UNIT then
                    agree(e, r, index)
                    return
                end
                continue
            end
            local deal = say(108070)
            if index < SCROLLS then
                local text = if r.memo[2] == 1 then 108080 else 108081
                school.ask(r, 2, say(text,{Z330=api.name("spell", index)}) .. deal, {SPELL,index})
            else
                local d = deals[index-SCROLLS+1]
                school.ask(r, 2, say(108003 + 2*(index-SCROLLS),{Z329=say(108001)}) .. deal, {ART,d.id})
            end
            return
        end
        if e.human then
            r.prompt = say(if e.memo[1] == 0 then 108067 elseif e.memo[1] < 4 then 108068 else 108069)
        end
    elseif e.phase == 2 then
        if e.choice == 1 then
            agree(e, r, e.memo[0]-1)
        else
            r.prompt = say(108071 + api.draw(0,7))
            go(r, 1)
        end
    else
        r.prompt = say(108079)
        go(r, 1)
    end
end
return {onLandmark=register, onVisit=actions.site(MERCHANT, visit)}
