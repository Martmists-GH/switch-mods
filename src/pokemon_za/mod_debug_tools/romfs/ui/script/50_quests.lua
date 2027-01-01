function API:clearQuestID()
    context["quest"] = {}
end

---@param work string
---@return int
function API:QuestGetWorkValue(work)
    if tostring(work) == 'null' then return "null" end
    local workHash = FNV64(tostring(work))
    local wv = string.pack("lc24", workHash, "")
    local fwm = ffi.getptr("_ZN2ik15FlagWorkManager10s_instanceE")
    return ffi.int(ffi._ZN2ik15FlagWorkManager12GetWorkValueEPN3gfl10StringViewE(fwm, wv))
end


---@param quest_type string
---@param work string
---@param id string
function API:QuestComplete(quest_type, id, work)
    local qo = ffi.util_getQuest(quest_type, id)
    if ffi.int(qo) == nil then return end

    local idHash = FNV64(id)
    local iv = string.pack("lc24", idHash, "")
    local qm = ffi.getptr("_ZN3gfl9SingletonIN2ik12QuestManagerEE10s_instanceE")

    ffi._ZN2ik12QuestManager13QuestCompleteEPN3gfl10StringViewEb(qm, iv, true)
    ffi._ZN2ik12QuestManager23SendQuestProgressUpdateEPNS_5quest5QuestEi(qm, qo, 1)

    local workHash = FNV64(work)
    local wv = string.pack("lc24", workHash, "")

    local fwm = ffi.getptr("_ZN2ik15FlagWorkManager10s_instanceE")
    ffi._ZN2ik15FlagWorkManager12SetWorkValueEPN3gfl10StringViewEj(fwm, wv, 255)
end

---@param quest_type string
---@param work string
---@param id string
function API:QuestReset(quest_type, id, work)
    local qo = ffi.util_getQuest(quest_type, id)
    if ffi.int(qo) == nil then return end

    local workHash = FNV64(work)
    local wv = string.pack("lc24", workHash, "")
    local fwm = ffi.getptr("_ZN2ik15FlagWorkManager10s_instanceE")

    ffi._ZN2ik15FlagWorkManager12SetWorkValueEPN3gfl10StringViewEj(fwm, wv, 0)

    local qm = ffi.getptr("_ZN3gfl9SingletonIN2ik12QuestManagerEE10s_instanceE")
    ffi._ZN2ik12QuestManager23SendQuestProgressUpdateEPNS_5quest5QuestEi(qm, qo, 1)
end
