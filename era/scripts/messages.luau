--!strict
--@library
-- Resolve named fields without interpreting '%' in a player supplied name.
local function format(template: string, values: {[string]: string | number}): string
    local result = string.gsub(template, "@([%w_]+)@", function(name)
        local value = values[name]
        return if value == nil then "@" .. name .. "@" else tostring(value)
    end)
    return result
end
return table.freeze({format=format})
