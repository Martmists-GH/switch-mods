---@class event<T>
---@field type string
---@field before T
---@field after T

---@class ffi : { [string]: fun(...):lightuserdata }
---@field int fun(arg: int|lightuserdata): number
---@field float fun(arg: int|lightuserdata): number
---@field string fun(arg: int|lightuserdata): string
---@field getptr fun(arg: string): lightuserdata
---@field readptr fun(arg: int|lightuserdata): lightuserdata

---@class json : userdata
---@field [string] int|number|string|json|(int|number|string|json)[]
