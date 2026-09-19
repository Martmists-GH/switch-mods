---@class struct_instance
---@field _def struct_definition
---@field _ptr lightuserdata
local struct_instance_meta = {}

function struct_instance_meta:__index(key)
    local def = rawget(self, "_def")[key]
    if not def then error("Invalid field " .. tostring(key)) end

    local baseAddr = rawget(self, "_ptr")
    local offset = def[0]
    local f_type = def[1]
    local targetAddr = baseAddr + offset

    if f_type == "int" or f_type == "integer" then
        return ffi.int(ffi.readptr(targetAddr))
    elseif f_type == "float" or f_type == "double" then
        return ffi.float(ffi.readptr(targetAddr))
    elseif f_type == "bool" or f_type == "boolean" then
        local rawVal = ffi.int(ffi.readptr(targetAddr))
        return rawVal ~= 0
    elseif f_type == "string" then
        local strPtr = ffi.readptr(targetAddr)
        if strPtr == nil or ffi.int(strPtr) == 0 then
            return nil
        end
        return ffi.string(strPtr)
    elseif f_type == "ptr" or f_type == "pointer" then
        return ffi.readptr(targetAddr)
    elseif type(f_type) == "table" then
        return f_type:at(targetAddr)
    else
        error(string.format("Unsupported field type '%s'", tostring(f_type)))
    end
end

---@class struct_definition : table<string, [int, string | struct_definition]>
local struct_definition = {}

---@param ptr lightuserdata
---@return struct_instance
function struct_definition:at(ptr)
    return setmetatable({
        _def = self,
        _ptr = ptr,
    }, struct_instance_meta)
end

---@class struct_api
struct = {}

---@param fields table<string, [int, string | struct_definition]>
---@return struct_definition
function struct.new(fields)
    return setmetatable(fields, {__index = struct_definition})
end
