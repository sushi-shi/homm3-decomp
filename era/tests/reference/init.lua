-- Only installed into the recorder's disposable game directory.
local era = require("era.era")
local erm = require("era.erm")
local status = assert(io.open("probe.txt", "w"))
local function mark(msg)
    status:write(msg, "\n")
    status:flush()
end
local function fail(msg)
    mark("ERROR " .. msg)
    os.exit(1)
end

local function resources()
    local values = {}
    for id = 0, 6 do
        erm("OW:R0/" .. id .. "/?v711;")
        values[id + 1] = erm.v[711]
    end
    return values
end

local before
era.on("OnAfterCreateWindow", function() mark("Window") end)
era.on("OnBeforeErm", function() mark("OnBeforeErm") end)
era.on("OnAfterErmInstructions", function()
    erm("UN:P40/1;")
    before = resources()
end)

era.on("OnTrigger 28887", function()
    if not before then fail("missed startup") end
    local output = assert(io.open("values.txt", "w"))
    local after = resources()
    for i = 1, 7 do after[i] = after[i] - before[i] end
    if after[7] <= 0 then fail("First Money did not fire") end
    output:write(table.concat(after, " "), "\n")
    local count = 1
    for line in io.lines("cases.txt") do
        local width, command = line:match("^(%d+) (.+)$")
        local sentinel = -987654321
        erm.v[710] = 0
        for i = 1, tonumber(width) do erm.v[710 + i] = sentinel end
        erm(command)
        if erm.v[710] ~= 1 then fail("missed or invalid input " .. line) end
        local result = {}
        for i = 1, tonumber(width) do
            result[i] = erm.v[710 + i]
            if result[i] == sentinel then fail("missing result " .. line) end
        end
        output:write(table.concat(result, " "), "\n")
        count = count + 1
    end
    output:close()
    mark("Done " .. count)
    os.exit(0)
end)
