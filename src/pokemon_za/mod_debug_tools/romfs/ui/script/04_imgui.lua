IMGUI = {}
_G["IMGUI"] = IMGUI

local NULL = 0

---@alias ImVec2 {float, float}|{x:float, y:float}

---@param value float
---@return float
local function as_float(value)
    return string.unpack("d", string.pack("ff", value, 0))
end

---@param value ImVec2
---@return string
local function as_imvec2(value)
    local vec
    if value.x ~= nil then
        vec = string.pack("ff", value.x, value.y)
    else
        vec = string.pack("ff", value[1], value[2])
    end
    return vec
end

---@param name string
---@param flags? int
---@return boolean
function IMGUI.Begin(name, flags)
    return ffi.int(ffi._ZN5ImGui5BeginEPKcPbi(name, NULL, flags or 0)) ~= 0
end

function IMGUI.End()
    ffi._ZN5ImGui3EndEv()
end

---@param str_id string
---@param size? ImVec2
---@param child_flags? int
---@param window_flags? int
---@return boolean
function IMGUI.BeginChild(str_id, size, child_flags, window_flags)
    return ffi.int(ffi._ZN5ImGui10BeginChildEPKcRK6ImVec2ii(str_id, as_imvec2(size or {0, 0}), child_flags or 0, window_flags or 0)) ~= 0
end

function IMGUI.EndChild()
    ffi._ZN5ImGui8EndChildEv()
end

-- TODO: Style vars

function IMGUI.Separator()
   ffi._ZN5ImGui9SeparatorEv()
end

---@param offset_from_start_x? float
---@param spacing? float
function IMGUI.SameLine(offset_from_start_x, spacing)
    ffi._ZN5ImGui8SameLineEff(as_float(offset_from_start_x or 0.0), as_float(spacing or -1.0))
end

function IMGUI.NewLine()
    ffi._ZN5ImGui7NewLineEv()
end

function IMGUI.Spacing()
    ffi._ZN5ImGui7SpacingEv()
end

function IMGUI.BeginGroup()
    ffi._ZN5ImGui10BeginGroupEv()
end

function IMGUI.EndGroup()
    ffi._ZN5ImGui8EndGroupEv()
end

---@param str_id string
function IMGUI.PushID(str_id)
    ffi._ZN5ImGui6PushIDEPKc(str_id)
end

function IMGUI.PopID()
    ffi._ZN5ImGui5PopIDEv()
end

---@param text string
function IMGUI.Text(text)
    ffi._ZN5ImGui15TextUnformattedEPKcS1_(text, NULL)
end

--TODO: TextColored/TextDisabled

---@param text string
function IMGUI.TextWrapped(text)
    ffi._ZN5ImGui11TextWrappedEPKcz("%s", text)
end

--TODO: LabelText/BulletText

---@param text string
function IMGUI.SeparatorText(text)
    ffi._ZN5ImGui13SeparatorTextEPKc(text)
end

---@param label string
---@param size? ImVec2
---@return boolean
function IMGUI.Button(label, size)
    return ffi.int(ffi._ZN5ImGui6ButtonEPKcRK6ImVec2(label, as_imvec2(size or {0, 0}))) ~= 0
end

--TODO: SmallButton/InvisibleButton/ArrowButton

---@param label string
---@param checked boolean
---@return boolean, boolean
function IMGUI.Checkbox(label, checked)
    local bool
    if checked then
        bool = string.pack("i4", 1)
    else
        bool = string.pack("i4", 0)
    end
    return ffi.int(ffi._ZN5ImGui8CheckboxEPKcPb(label, bool)) ~= 0, string.unpack(bool) ~= 0
end

---@param label string
---@param active boolean
---@return boolean
function IMGUI.RadioButton(label, active)
    return ffi.int(ffi._ZN5ImGui11RadioButtonEPKcb(label, active)) ~= 0
end

---@param fraction float
---@param size_arg? ImVec2
function IMGUI.ProgressBar(fraction, size_arg)
    ffi._ZN5ImGui11ProgressBarEfRK6ImVec2PKc(fraction, as_imvec2(size_arg or {0, 0}), NULL)
end

---@param label string
---@param preview_value string
---@param flags? int
---@return boolean
function IMGUI.BeginCombo(label, preview_value, flags)
    return ffi.int(ffi._ZN5ImGui10BeginComboEPKcS1_i(label, preview_value, flags or 0)) ~= 0
end

function IMGUI.EndCombo()
    ffi._ZN5ImGui8EndComboEv()
end

--TODO: DragFloat/DragInt
--TODO: SliderFloat/SliderInt
--TODO: InputText/InputFloat/InputInt
--TODO: ColorEdit/ColorButton
--TODO: TreeNode

---@param label string
---@param flags? int
---@return boolean
function IMGUI.CollapsingHeader(label, flags)
    return ffi.int(ffi._ZN5ImGui16CollapsingHeaderEPKci(label, flags or 0)) ~= 0
end

---@param label string
---@param selected? boolean
---@param flags? int
---@param size? ImVec2
---@return boolean
function IMGUI.Selectable(label, selected, flags, size)
    return ffi.int(ffi._ZN5ImGui10SelectableEPKcbiRK6ImVec2(label, selected or false, flags or 0, as_imvec2(size or {0, 0}))) ~= 0
end

--TODO: MultiSelect/ListBox

---@param text string
---@param items float[]
---@param min_scale float
---@param max_scale float
function IMGUI.PlotLines(text, items, min_scale, max_scale)
    local packed = string.pack(("f"):rep(#items), table.unpack(items))
    ffi._ZN5ImGui9PlotLinesEPKcPKfiiS1_ff6ImVec2i(text, packed, #items, 0, NULL, as_float(min_scale), as_float(max_scale), 0.0, 0.0, 4)
end

--TODO: PlotHistogram

--TODO: MenuBar
--TODO: Tooltip/ItemTooltip
--TODO: Popup
--TODO: Table
--TODO: TabBar

---@param disabled? boolean
function IMGUI.BeginDisabled(disabled)
    if disabled == nil then disabled = true end
    ffi._ZN5ImGui13BeginDisabledEb(disabled)
end

function IMGUI.EndDisabled()
    ffi._ZN5ImGui11EndDisabledEv()
end
