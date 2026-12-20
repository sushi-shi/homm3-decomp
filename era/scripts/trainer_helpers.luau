--!strict
--@library
local constants=require("./trainer_constants")

local function integers(text: string): {number}
    local result: {number}={}
    for token in text:gmatch("%d+") do
        table.insert(result,math.min(2147483647,tonumber(token) or 0))
    end
    return result
end

local function level(value: number,up: boolean): (number,number)
    if value<=74 then return math.max(1,value),0 end
    for i,limit in constants.levels do
        if value==limit then return limit,constants.experience[i] end
        if value<limit then
            local j=if up then i else i-1
            return constants.levels[j],constants.experience[j]
        end
    end
    return constants.levels[8],constants.experience[8]
end

local forbidden: {[number]:boolean}={}
for _,id in {34,114,115,122,123,138,139,140,141,142,144,145,146,151,152,154,156,157,
        159,160,165,166,171,172,178,180,184,185,186,187,188,189,191,194,195,196,202,205} do
    forbidden[id]=true
end
local function placeable(kind: number,subtype: number)
    return kind>0 and kind<=231 and subtype>=0 and subtype<=65535 and not forbidden[kind]
end
return table.freeze({integers=integers,level=level,placeable=placeable})
