---@class event<T>
---@field type string
---@field before T
---@field after T

---@class ffi : { [string]: fun(...):lightuserdata }
---@field int fun(arg: int|lightuserdata): int
---@field float fun(arg: int|lightuserdata): float
---@field string fun(arg: int|lightuserdata): string
---@field getptr fun(arg: string): lightuserdata
---@field readptr fun(arg: int|lightuserdata): lightuserdata
---@field asfunction fun(arg: int|lightuserdata): function
---@field json fun(arg: int|lightuserdata): json

---@class json : userdata
---@field [string] int|number|string|json|nil|(int|number|string|json|nil)[]
---@field copyto fun(this: json, to: json)
---@field getjson fun(this: json, key: string): json
