---@param ctx table<string, any>
function API:saveEncounterData(ctx)
    if ctx == nil then return end
    if ctx["forceChange"] ~= true then return end
    ffi.hook_saveEncounterData(ctx)
    --ffi.getptr("s_dataForEncounter");
end
