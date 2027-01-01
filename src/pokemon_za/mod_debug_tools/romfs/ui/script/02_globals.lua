---@type ffi
ffi = _G["ffi"]

---@type json
context = _G["context"]

---@type userdata
renderer = _G["renderer"]

---@type fun(string):void
log = _G["log"]

---@type fun(table):json
json = _G["json"]

---@type fun(string, string):string
GetMessage = _G["GetMessage"]

---@type fun(string):int
FNV64 = _G["FNV64"]

---@type fun(string):any
on_game_context = _G["on_game_context"]
