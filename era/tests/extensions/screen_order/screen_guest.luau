--!strict
local api = require("./api")

local function controls(e: api.ScreenControls, r: api.ScreenControlsResult)
    if e.screen == "townMenu" and e.city.visiting == 12 then
        local row = r.items[0]
        row.name, row.sprite, row.caption = if e.city.garrison < 0 then "Journal" else "new", "iOkay.def", "Guest log"
        row.width, row.height = 64, 32
        r.count = 1
        return
    end
    if e.screen ~= "hero" or e.width == 800 then return end
    -- Reject both rows if the second row has a duplicate key, bad artwork
    -- or an invalid rectangle. The first replacement must remain unapplied.
    local a, b = r.items[0], r.items[1]
    a.name, a.sprite, a.replaces, a.width, a.height = "cover", "iOkay.def", "questLabel", 64, 32
    if e.width == 701 then
        a.sprite, a.optional, r.count = "absent0.def", true, 1
        return
    end
    b.name, b.sprite, b.width, b.height = "guest", "iOkay.def", 64, 32
    if e.width == 640 then b.key = "pageUp"
    elseif e.width == 690 then b.needsTownMenu = true
    elseif e.width == 700 then b.sprite = "absent0.def"
    else b.x = e.width - 63 end
    r.count = 2
end

local function hint(e: api.ScreenHint, r: api.ScreenHintResult)
    if e.kind == "status" and e.button == "journal" then
        r.message = if e.original == "long" then string.rep("x", 200) else "Notebook"
        r.suffix = " [guest]"
    end
end

local function command(e: api.ScreenCommand, r: api.ScreenCommandResult)
    if e.step > 0 then
        r.action, r.notice = "notice", "Stolen reply"
    elseif e.role == "button" then
        r.action, r.notice = "notice", "Stolen button"
    elseif e.role == "radar" then
        r.clicks = 3
    elseif e.role == "heroLocator" and e.slot == 2 then
        r.action, r.entry, r.selection = "trainer", "battle", -1
    elseif e.role == "adventureOptions" then
        r.action, r.panel = "panel", "bank"
    elseif e.role == "systemOptions" then
        r.action, r.notice, r.panel = "notice", "Invalid request", "commander"
    elseif e.role == "nextHero" then
        r.action, r.notice = "notice", "Higher priority"
    end
end

local function hero(e: api.HeroCommand, r: api.HeroCommandResult)
    if e.control == "button" then r.action = "consume" end
end

local function look(e: api.AdventureLook, r: api.AdventureLookResult)
    if e.phase == "prefix" then
        r.prefix = "Guest "
        if e.x == 1 then r.suffix = "wrong" end
    elseif e.phase == "suffix" then
        r.suffix = if e.x == 2 then string.rep("x", 50) else " A"
    end
end

return {
    onAdventureLook = api.at(300, look),
    onScreenControls = controls,
    onScreenCommand = api.at(600, command),
    onScreenHint = api.at(250, hint),
    onHeroCommand = api.at(600, hero),
}
