---@alias field_type_string "int" | "long" | "short" | "byte" | "float" | "double" | "bool" | "string" | "ptr"

---@class struct_instance
---@field [int] struct_instance
---@field _def struct_definition
---@field _ptr lightuserdata
---@field _size int
local struct_instance_meta = {}

---@param key string
---@return int|number|string|boolean|lightuserdata|struct_instance
---@overload fun(int):struct_instance
function struct_instance_meta:__index(key)
    ---@type struct_definition
    local def = rawget(self, "_def")
    if type(key) == "number" then
        return def:at(rawget(self, "_ptr") + rawget(self, "_size") * key)
    end

    local field_def = def[key]
    if not field_def then error("Invalid field " .. tostring(key) .. " in struct " .. tostring(def)) end

    local baseAddr = rawget(self, "_ptr")
    local offset = field_def[1]
    local f_type = field_def[2]
    local targetAddr = baseAddr + offset

    if f_type == "int" then
        return ffi.int(ffi.readptr(targetAddr)) & 0xFFFFFFFF
    elseif f_type == "long" then
        return ffi.int(ffi.readptr(targetAddr))
    elseif  f_type == "short" then
        return ffi.int(ffi.readptr(targetAddr)) & 0xFFFF
    elseif f_type == "byte" then
        return ffi.int(ffi.readptr(targetAddr)) & 0xFF
    elseif f_type == "float" or f_type == "double" then
        return ffi.float(ffi.readptr(targetAddr))
    elseif f_type == "bool" then
        local rawVal = ffi.int(ffi.readptr(targetAddr))
        return (rawVal & 1) == 1
    elseif f_type == "string" then
        local strPtr = ffi.readptr(targetAddr)
        if strPtr == nil or ffi.int(strPtr) == 0 then
            return nil
        end
        return ffi.string(strPtr)
    elseif f_type == "ptr" then
        return ffi.readptr(targetAddr)
    elseif type(f_type) == "table" then
        return f_type:at(targetAddr)
    else
        error(string.format("Unsupported field type '%s'", tostring(f_type)))
    end
end

---@class struct_definition : table<string, [int, field_type_string | struct_definition]>
---@field _size int
local struct_definition = {}

---@param ptr lightuserdata
---@return struct_instance
function struct_definition:at(ptr)
    return setmetatable({
        _def = self,
        _size = self._size,
        _ptr = ptr,
    }, struct_instance_meta)
end

---@class struct_api
struct = {}

---@param fields table<string, [int, field_type_string | struct_definition]>
---@return int
function struct.calcsize(fields)
    local max = -1
    local max_value = nil
    for _, entry in pairs(fields) do
        local offset, f_type = table.unpack(entry)
        if offset > max then
            max = offset
            max_value = f_type
        end
    end

    local value_size

    if max_value == "int" or max_value == "bool" then
        value_size = 4
    elseif max_value == "long" or max_value == "double" or max_value == "string" or max_value == "ptr" then
        value_size = 8
    elseif max_value == "short" then
        value_size = 2
    elseif max_value == "byte" then
        value_size = 1
    elseif type(max_value) == "table" then
        value_size = rawget(max_value, "_size")
    else
        error(string.format("Unsupported field type '%s'", tostring(max_value)))
    end

    return max + value_size
end

---@param fields table<string, [int, field_type_string | struct_definition]>
---@return struct_definition
function struct.new(fields)
    fields._size = struct.calcsize(fields)
    return setmetatable(fields, {__index = struct_definition})
end

struct.string_value = struct.new {
    value = {0, "string"}
}
