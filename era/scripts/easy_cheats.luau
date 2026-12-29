--!strict
-- Easy Cheats for single player. Commands and mouse mode live only for this scenario.
local api = require("./api")
local framework = require("./framework")
local item = require("./game_ids").item

local last = ""
local mouse = false

local function input(e: api.ScreenInput, r: api.ScreenInputResult)
    if mouse and last ~= "" and e.screen == "adventure" and e.device ~= "keyboard" and e.down
        and (e.widget == item.advmapAdventureMap or e.widget == item.advmapBack) then
        r.action = "repeatCommand"
    end
end

local function message(r: api.ChatCommandResult, text: string)
    r.action, r.notice = "message", text
end

local function command(e: api.ChatCommand, r: api.ChatCommandResult)
    local text = if e.repeatClick then last else framework.trim(e.input)
    local cmd = string.lower(text)
    if cmd == "help" then
        message(r, "{Easy Cheats}\n\nbuild, angels, machines, levelup, moves, puzzle, show, resources, spells, knights, lose, win, luck, hide, morale, ai\n\nUse hero, army or tile to inspect the game. Use rem to see the last command, rep to repeat it, and mouse to repeat inspections on a map click.")
        return
    elseif cmd == "mouse" then
        mouse = not mouse
        message(r, if mouse then "Mouse mode on" else "Mouse mode off")
        return
    elseif cmd == "rem" then
        message(r, last)
        return
    elseif cmd == "rep" then
        text, cmd = last, string.lower(last)
    end
    if text == "" then return end
    last = text
    if cmd == "tile" then
        message(r, string.format("(%d, %d, %d)  Object %d, subtype %d", e.x, e.y, e.z, e.object, e.subtype))
    elseif cmd == "hero" or cmd == "army" then
        if e.hero < 0 then message(r, "No active hero."); return end
        local groups: {string} = {}
        for i = 0, 6 do
            if e.units[i] >= 0 then table.insert(groups, string.format("%s x #%d", framework.decorate(e.amounts[i]), e.units[i])) end
        end
        if cmd == "army" then
            message(r, e.name .. "\n" .. table.concat(groups, "\n"))
        else
            local p = e.primary
            message(r, string.format("{%s}  Level %d (%s experience)\nAttack %d  Defense %d  Power %d  Knowledge %d\nMana %d  Movement %d",
                e.name, e.level, framework.decorate(e.experience), p[0], p[1], p[2], p[3], e.mana, e.movement))
        end
    elseif not e.repeatClick then
        if cmd == "build" or cmd == "nwconlyamodel" or cmd == "nwccoruscant" or cmd == "nwczion" or cmd == "wogminastirith" then r.action = "build"
        elseif cmd == "angels" or cmd == "nwcavertingoureyes" or cmd == "nwcpadme" or cmd == "nwctrinity" or cmd == "woggaladriel" then r.action = "angels"
        elseif cmd == "machines" or cmd == "nwcantioch" or cmd == "nwcr2d2" or cmd == "nwclotsofguns" or cmd == "wogoliphaunt" then r.action = "machines"
        elseif cmd == "levelup" or cmd == "nwcigotbetter" or cmd == "nwcquigon" or cmd == "nwcneo" or cmd == "woggandalfwhite" then r.action = "levelup"
        elseif cmd == "moves" or cmd == "nwccoconuts" or cmd == "nwcpodracer" or cmd == "nwcnebuchadnezzar" or cmd == "wogshadowfax" then r.action = "moves"
        elseif cmd == "puzzle" or cmd == "nwcalreadygotone" or cmd == "nwcprophecy" or cmd == "nwcoracle" or cmd == "wogpalantir" then r.action = "puzzle"
        elseif cmd == "show" or cmd == "nwcgeneraldirection" or cmd == "nwcrevealourselves" or cmd == "nwcwhatisthematrix" or cmd == "wogeyeofsauron" then r.action = "show"
        elseif cmd == "resources" or cmd == "nwcshrubbery" or cmd == "nwcwatto" or cmd == "nwctheconstruct" or cmd == "wogisengard" then r.action = "resources"
        elseif cmd == "spells" or cmd == "nwctim" or cmd == "nwcmidichlorians" or cmd == "nwcthereisnospoon" or cmd == "wogsaruman" or cmd == "woggandalf" then r.action = "spells"
        elseif cmd == "knights" or cmd == "nwcfleshwound" or cmd == "nwcdarthmaul" or cmd == "nwcagents" or cmd == "wogpathofthedead" then r.action = "knights"
        elseif cmd == "lose" or cmd == "nwcsirrobin" or cmd == "nwcbluepill" or cmd == "wogdarklord" or cmd == "wogdenethor" then r.action = "lose"
        elseif cmd == "win" or cmd == "nwctrojanrabbit" or cmd == "nwcredpill" or cmd == "wogonering" or cmd == "wogfrodo" then r.action = "win"
        elseif cmd == "luck" or cmd == "nwccastleanthrax" or cmd == "nwcfollowthewhiterabbit" or cmd == "wogbilbo" then r.action = "luck"
        elseif cmd == "hide" or cmd == "nwcignoranceisbliss" or cmd == "wogmordor" then r.action = "hide"
        elseif cmd == "morale" or cmd == "nwcmuchrejoicing" or cmd == "nwcmorpheus" or cmd == "wogfellowship" then r.action = "morale"
        elseif cmd == "ai" or cmd == "gosolo" then r.action = "ai" end
    end
    if e.battle and r.action ~= "message" and r.action ~= "spells" and r.action ~= "win" and r.action ~= "lose" then
        r.action = "normal"
    end
end

return { onChatCommand = command, onScreenInput = input }
