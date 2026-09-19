---@param id int
function API:getInternalItemName(id)
    local names = ffi.getptr('_ZN2ik6ItemId5namesE')
    local offset = 8 * id

    local s = ffi.string(ffi.readptr(names + offset))
    if not s or #s == 0 then
        return ('[INVALID ITEM: %d]'):format(id)
    end

    return s
end

---@param id int
function API:getItemName(id)
    local fmt
    if (id < 1000) then
        fmt = "ITEMNAME_%03d"
    else
        fmt = "ITEMNAME_%04d"
    end

    local s = GetMessage('itemname', fmt:format(id))
    if not s or #s == 0 then
        return '[null]'
    end
    return s
end
