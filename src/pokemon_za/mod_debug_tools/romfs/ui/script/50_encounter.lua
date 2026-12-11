---@param ctx json
function API:saveEncounterData(ctx)
    if ctx == nil then return end
    if ctx.forceModify ~= true then return end
    ffi.hook_saveEncounterData(ctx)
end
