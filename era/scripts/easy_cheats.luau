--!strict
--@option always
-- Easy Cheats for single player. Commands and mouse mode live only for this scenario.
local api = require("./api")
local framework = require("./framework")
local say = require("./text_cheats_easy_cheats").say

local last = ""
local mouse = false

local function input(e: api.ScreenCommand, r: api.ScreenCommandResult)
    if mouse and last ~= "" and e.screen == "adventure" and e.device ~= "keyboard" and e.down
        and (e.role == "map" or e.role == "mapBack") then
        r.action = "repeatCommand"
    end
end

local function message(r: api.ChatCommandResult, text: string)
    r.action, r.notice = "message", text
end

-- StrToLower uses CharLowerA. The Russian aliases and chat input are in
-- Windows-1251, where the capital letters are 192..223 and 168 is Yo.
local function lower(text: string): string
    return (string.gsub(string.lower(text), "[\168\192-\223]", function(letter: string)
        return if letter == "\168" then "\184" else string.char(string.byte(letter) + 32)
    end))
end

local function named(text: string, word: string): boolean
    return text == word or text == api.translated("easy_cheats.cheat." .. word, true)
end

local function useCheat(cmd: string, r: api.ChatCommandResult)
    if named(cmd, "build") or cmd == "nwconlyamodel" or cmd == "nwccoruscant" or cmd == "nwczion" or cmd == "wogminastirith" then r.action = "build"
    elseif named(cmd, "angels") or cmd == "nwcavertingoureyes" or cmd == "nwcpadme" or cmd == "nwctrinity" or cmd == "woggaladriel" then r.action = "angels"
    elseif named(cmd, "machines") or cmd == "nwcantioch" or cmd == "nwcr2d2" or cmd == "nwclotsofguns" or cmd == "wogoliphaunt" then r.action = "machines"
    elseif named(cmd, "levelup") or cmd == "nwcigotbetter" or cmd == "nwcquigon" or cmd == "nwcneo" or cmd == "woggandalfwhite" then r.action = "levelup"
    elseif named(cmd, "moves") or cmd == "nwccoconuts" or cmd == "nwcpodracer" or cmd == "nwcnebuchadnezzar" or cmd == "wogshadowfax" then r.action = "moves"
    elseif named(cmd, "puzzle") or cmd == "nwcalreadygotone" or cmd == "nwcprophecy" or cmd == "nwcoracle" or cmd == "wogpalantir" then r.action = "puzzle"
    elseif named(cmd, "show") or cmd == "nwcgeneraldirection" or cmd == "nwcrevealourselves" or cmd == "nwcwhatisthematrix" or cmd == "wogeyeofsauron" then r.action = "show"
    elseif named(cmd, "resources") or cmd == "nwcshrubbery" or cmd == "nwcwatto" or cmd == "nwctheconstruct" or cmd == "wogisengard" then r.action = "resources"
    elseif named(cmd, "spells") or cmd == "nwctim" or cmd == "nwcmidichlorians" or cmd == "nwcthereisnospoon" or cmd == "wogsaruman" or cmd == "woggandalf" then r.action = "spells"
    elseif named(cmd, "knights") or cmd == "nwcfleshwound" or cmd == "nwcdarthmaul" or cmd == "nwcagents" or cmd == "wogpathofthedead" then r.action = "knights"
    elseif named(cmd, "lose") or cmd == "nwcsirrobin" or cmd == "nwcbluepill" or cmd == "wogdarklord" or cmd == "wogdenethor" then r.action = "lose"
    elseif named(cmd, "win") or cmd == "nwctrojanrabbit" or cmd == "nwcredpill" or cmd == "wogonering" or cmd == "wogfrodo" then r.action = "win"
    elseif named(cmd, "luck") or cmd == "nwccastleanthrax" or cmd == "nwcfollowthewhiterabbit" or cmd == "wogbilbo" then r.action = "luck"
    elseif named(cmd, "hide") or cmd == "nwcignoranceisbliss" or cmd == "wogmordor" then r.action = "hide"
    elseif named(cmd, "morale") or cmd == "nwcmuchrejoicing" or cmd == "nwcmorpheus" or cmd == "wogfellowship" then r.action = "morale"
    elseif named(cmd, "ai") or cmd == "gosolo" then r.action = "ai" end
end

local function command(e: api.ChatCommand, r: api.ChatCommandResult)
    local text = if e.repeatClick then last else framework.trim(e.input)
    if text == "" then return end
    local cmd: string = lower(text)
    if named(cmd, "mouse") then
        mouse = not mouse
        message(r, say(if mouse then "easy_cheats.mouse_mode_on" else "easy_cheats.mouse_mode_off"))
        return
    elseif named(cmd, "help") then
        message(r, "{Easy Cheats}\n\nbuild, angels, machines, levelup, moves, puzzle, show, resources, spells, knights, lose, win, luck, hide, morale, ai\n\nUse hero, army or tile to inspect the game. Use rem to see the last command, rep to repeat it, and mouse to repeat inspections on a map click.")
        return
    elseif named(cmd, "rem") then
        message(r, last)
        return
    elseif named(text, "rep") then
        -- Line 77 compares the original spelling only for this command.
        if last == "" then return end
        text = last
        cmd = lower(text)
    end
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
        useCheat(cmd, r)
    end
    if e.battle and r.action ~= "message" and r.action ~= "spells" and r.action ~= "win" and r.action ~= "lose" then
        r.action = "normal"
    end
end

return { onChatCommand = command, onScreenCommand=api.at(300, input) }
