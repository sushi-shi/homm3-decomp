--!strict
--@option always
-- GEM's map, town and combat shortcuts.
local api=require("./api")
local core=require("./gem_core")
local april=require("./gem_april")
local unit=require("./ids").creature
local spell=require("./ids").spell
local rows=require("./rank_rows")
local say=require("./text_gem_gem_scripts").say
local words=require("./text_buttons").say
local tags=require("./text").tags

-- The plugin switch applies to this installation. Keep the saved game
-- preference intact when switching profiles. Missing or malformed values
-- use the enabled default. The language reader exposes JSON false as "0".
local function upgrades(options:number):boolean
    if not core.enabled(options,core.flag.upgrade) then return false end
    local configured=api.translated("gem_plugin.modules.town_upgrades",true)
    return configured==nil or string.match(configured,"^%s*[+-]?0+%s*$")==nil
end

local function buttons(e:api.ScreenControls,r:api.ScreenControlsResult)
    if e.screen~="town" or not upgrades(e.enhancements) then return end
    local one=r.items[r.count]
    one.name,one.sprite="gem_town_upgrade_all","t_upgrall.def"
    one.hint,one.help=words("gem_plugin.town_upgrade.button_hint"),words("gem_plugin.town_upgrade.button_help")
    one.x,one.y,one.width,one.height=304,452,60,30
    r.count+=1
end
-- gem_scripts.erm 360-392 and GEM_UpgradeTownSelection. Quote one
-- portrait, one slot or the whole town against the same fourteen offers.
-- Visiting troops spend only what the garrison left.
local function selection(e: api.ScreenCommand, r: api.ScreenCommandResult, all: boolean)
    local offers = e.upgrades
    if offers.wallet.player < 0 or not upgrades(e.enhancements) then return end
    local low, high = 0, 13
    if not all then
        if e.role == "garrison" then high = 6
        elseif e.role == "visitor" then low = 7
        elseif (e.role == "garrisonSlot" or e.role == "visitorSlot") and e.slot >= 0 and e.slot < 7 then
            low = if e.role == "visitorSlot" then e.slot + 7 else e.slot
            high = low
        else return end
    end
    local rows = 0
    local total = table.create(7, 0)
    for i = low, high do
        local a = offers.units[i]
        if a.count <= 0 or a.target < 0 or (low < high and a.source == unit.skeleton) then continue end
        local pays = true
        for j = 0, 6 do pays = pays and total[j+1] + a.price[j] <= offers.wallet.resources[j] end
        if not pays then continue end
        for j = 0, 6 do total[j+1] += a.price[j] end
        r.selected[i] = true
        rows += 1
    end
    if rows == 0 then
        if all then r.action, r.notice = "notice", words("gem_plugin.town_upgrade.nothing_to_upgrade") end
        return
    end
    r.action = "upgrade"
    if not all then return end
    -- Only the button asks. The plugin fills the price and the frame
    -- number before rendering the picture.
    local format = api.translated("gem_plugin.town_upgrade.resource", true) or "{%d} {~>smalres.def:%d} "
    local cost = ""
    for j = 6, 0, -1 do
        if total[j+1] > 0 then cost ..= string.format(format, total[j+1], j) end
    end
    if cost == "" then cost = api.translated("gem_plugin.town_upgrade.free", true) or "Free" end
    r.prompt.kind = "question"
    r.prompt.text = string.format(words("gem_plugin.town_upgrade.confirmation"), rows, tags(cost))
end

-- Lines 465-500. An unaffordable price is red and the deficit follows.
local function upgradePrice(e: api.ScreenHint): string
    if not upgrades(e.enhancements) then return "" end
    local a = e.offer
    local line = string.format("{%d} %s --> {%d} %s  ", a.count, e.before, a.count, e.after)
    local missing = ""
    for i = 6, 0, -1 do
        local cost = a.price[i]
        if cost <= 0 then continue end
        local icon = api.picture("smalres.def", 0, i)
        local extra = cost - e.wallet.resources[i]
        if extra > 0 then
            line ..= "\14 " .. cost .. " " .. icon .. "\31 "
            missing ..= " " .. extra .. "  " .. icon .. " "
        else
            line ..= "{" .. cost .. "} " .. icon .. " "
        end
    end
    return line .. (if missing == "" then " " else " / " .. missing)
end

local function screen(e: api.ScreenCommand, r: api.ScreenCommandResult)
    if not e.down then
        if e.screen == "town" and e.button == "gem_town_upgrade_all" and e.device == "left" then
            selection(e, r, true)
        end
        return
    end
    if e.screen == "adventure" then
        if e.device == "keyboard" and e.ctrl and e.key == "L" then
            r.action = "load"
        elseif e.role == "map" and e.device == "right" and e.alt and e.hero >= 0 then
            if e.mapHero == e.hero then r.action = "inspect"
            else r.action, r.move = "navigate", "route" end
        elseif e.role == "map" and e.device == "left" and e.shift and not e.ctrl
            and e.mapHero >= 0 and e.mapHero ~= e.hero then
            if not e.alt then
                r.action, r.move = "navigate", "selectHero"
            elseif e.step == 0 then
                r.action, r.prompt.kind = "prompt", "question"
                r.prompt.text = say("gem.map.herokill", {hero_name=e.mapName})
            elseif e.reply == 1 then
                r.action, r.move = "navigate", "dismissHero"
            else
                r.action = "consume"
            end
        end
    elseif e.device == "right" and e.screen == "hero" then
        if e.leftCtrl and e.role == "army" then
            r.action = "banner"
        elseif e.role == "backpackView" then
            r.action, r.popup, r.notice = "notice", true, say("gem.hero.backpack")
        elseif e.role == "questLog" then
            r.action, r.popup, r.notice = "notice", true, say("gem.hero.questlog")
        end
    elseif e.device == "right" and e.screen == "battle" then
        -- With the option for the enemy hero both heroes open.
        if e.role == "general" and (core.enabled(e.enhancements,core.flag.enemy) or
            e.friendly and core.enabled(e.enhancements,core.flag.ally)) then
            r.action = "inspect"
        elseif e.role == "surrender" and e.localSide then
            r.action = "surrender"
        end
    elseif e.screen == "town" and e.heldA and e.device == "left" then
        selection(e, r, false)
    end
end

local function panel(e:api.ScreenHint,r:api.ScreenHintResult)
    if e.kind=="upgrade" then r.message = upgradePrice(e)
    elseif e.kind=="date" then
        r.message=string.format("%s %02d:%02d:%02d",say("gem.map.time1"),e.hour,e.minute,e.second)
        if e.battery>=0 then r.message..=string.format("\n\n%s %d%%",say("gem.map.time2"),e.battery) end
    elseif e.kind=="route" then
        local rest=e.available-e.cost
        r.message=if e.cost<1 then say("gem.map.route_1",{hero_name=e.name})
            elseif rest<0 then say("gem.map.route_2rmb",{hero_name=e.name,path_lenght=e.cost})
            else say("gem.map.route_3rmb",{hero_name=e.name,path_lenght=e.cost,hero_movepoints=rest})
    elseif e.kind=="surrender" then
        r.message=say("gem.battle.surrendGold",{gold=e.available})
        if e.cost>=0 then r.message..=say("gem.battle.surrendPrice",{price=e.cost}) end
    end
end

-- GEM changes the area-damage rank abilities into curses (gem_scripts.erm 11-39).
-- The Hell Steed casts after striking, the other stacks before.
local function effect(e:api.CreatureRanks,r:api.CreatureRanksResult)
    if e.basic then return end
    local id=e.unit
    local melee=id==unit.cyclops or id==unit.cyclopsKing
    local sorrow=id==unit.lich or id==unit.powerLich or id==unit.nightmare
    if not melee and not sorrow and id~=unit.magog and id~=unit.hellSteed then return end
    for i=0,13 do
        local row=r.rows[i]
        local kind=string.char(row.kind)
        if kind~="a" and kind~="p" then continue end
        if row.detail~=spell.deathRipple and row.detail~=spell.fireball and row.detail~=spell.earthquake then
            continue
        end
        if melee then
            rows.set(row, "f", string.byte("E"), 0)
            for rank=4,10 do row.level[rank]=1 end
        elseif (kind=="a")==(id==unit.hellSteed) then
            rows.set(row, if kind=="a" then "K" else "J", if sorrow then spell.sorrow else spell.curse, 0)
            for rank=1,10 do row.level[rank]=5*rank end
        end
    end
end

local function walk(e:api.StackWalk,r:api.StackWalkResult)
    if e.wide and e.start==e.goal then r.cancel=true end
end
return {onFestival=april.offer,onFestivalMix=april.mix,onFestivalAction=april.action,
    onScreenHint=panel,onCreatureRanks=api.at(900, effect),onStackWalk=walk,onScreenControls=buttons,onScreenCommand=api.at(200, screen)}
