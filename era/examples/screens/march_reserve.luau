--!strict
-- March reserve warns when a route would leave too few movement points.
--@setting 200
--@range 0 3000
--@option -
local api = require("./api")
local button = "marchReserve"
local reserve: {[number]: number} = {}

-- A temporary preference for each seat. Loading a game restores the
-- launcher setting. No turn, hero or saved movement values are changed.
local function reset(_e: api.WorldReady, _r: api.WorldReadyResult)
    table.clear(reserve)
end

local function controls(e: api.ScreenControls, r: api.ScreenControlsResult)
    if e.screen ~= "options" or e.room == 0 or e.player < 0 then return end
    local row = r.items[0]
    row.name, row.caption = button, "March reserve"
    row.help = "Alt + right-click a destination to check the trip."
    r.count = 1
end

local function command(e: api.ScreenCommand, r: api.ScreenCommandResult, setting: number)
    if e.network or e.player < 0 then return end
    if e.screen == "adventure" and e.role == "map" then
        if e.device == "right" and e.down and e.alt and not e.ctrl and not e.shift and
            e.hero >= 0 and e.mapHero ~= e.hero then
            r.action, r.move = "navigate", "route"
        end
        return
    end
    if e.screen ~= "options" or e.button ~= button or e.device ~= "left" or e.down then return end
    if e.step == 0 then
        r.action, r.prompt.kind = "prompt", "amount"
        r.prompt.title = "March reserve"
        r.prompt.text = string.format("Keep how many movement points? Enter 0 to 3000. Current reserve is %d.",
            reserve[e.player] or setting)
        r.prompt.minimum, r.prompt.maximum = 0, 3000
    else
        if e.reply >= 0 then reserve[e.player] = e.reply end
        r.action = "consume"
    end
end

local function hint(e: api.ScreenHint, r: api.ScreenHintResult, setting: number)
    local target = reserve[e.player] or setting
    if e.kind == "help" and e.module == "march_reserve" and e.button == button then
        r.suffix = string.format(" Reserve for this player is %d.", target)
        return
    end
    if e.kind ~= "route" then return end
    if e.cost < 1 then
        r.message = "No route available."
        return
    end
    r.message = string.format("%s needs %d of %d movement points.", e.name, e.cost, e.available)
    local left = e.available - e.cost
    if left >= 0 and left < target then
        r.suffix = string.format("\nBelow reserve by %d.", target - left)
    end
end

-- GEM's original shortcut and route description take priority. The
-- warning also composes with them if this module runs alongside GEM.
return {
    onWorldReady = reset,
    onScreenControls = controls,
    onScreenCommand = api.at(-20, command),
    onScreenHint = api.at(-20, hint),
}
