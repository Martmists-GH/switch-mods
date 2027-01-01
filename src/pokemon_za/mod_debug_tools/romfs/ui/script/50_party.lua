---@param ctx json
function API:loadPartyData(ctx)
    if ctx == nil then return end
    if ctx.forceModify ~= true then return end

    local pdata = ffi.hook_loadPartyData(ctx.selectedIndex or 0)
    if pdata == nil then
        return
    end

    local poke = ffi.json(pdata)
    poke:copyto(ctx)
end

---@param ctx json
function API:savePartyData(ctx)
    if ctx == nil then return end
    if ctx.forceModify ~= true then return end

    ffi.hook_savePartyData(ctx.selectedIndex or 0, ctx)
end

---@param ctx json
function API:fixPartyData(ctx)
    if ctx == nil then return end
    ffi.hook_fixPartyData(ctx.selectedIndex or 0)
end
