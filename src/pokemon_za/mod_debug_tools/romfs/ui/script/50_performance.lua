local hist_size = 120
local small_hist_size = 30

---@class FPSState
---@field counts float[]
---@field sorted float[]
---@field lastTick int
local fps_state = {
    counts = {},
    sorted = {},
    lastTick = ffi.int(ffi._ZN2nn2os13GetSystemTickEv()),
}

---@param p float
---@return float
local function pct(p)
    local idx = p * hist_size
    local p0 = math.floor(idx)
    local p1 = math.min(hist_size, p0 + 1)
    local t = idx - p0
    return (t * fps_state.sorted[p1]) + ((1 - t) * fps_state.sorted[p0])
end

---returns fps, smallFps, avg, min, max, p50, p90, p99, counts
---@return float, float, float, float, float, float, float, float, float[]
function API:TickFPS()
    local nowTick = ffi.int(ffi._ZN2nn2os13GetSystemTickEv())
    local delta = (nowTick - fps_state.lastTick) / 19200000
    fps_state.lastTick = nowTick

    for i = 1, hist_size do
        fps_state.counts[i] = fps_state.counts[i + 1]
    end
    fps_state.counts[hist_size] = delta

    local sum = 0
    local min = math.huge
    local max = -math.huge

    for i = 1, hist_size do
        local v = fps_state.counts[i] or 0
        sum = sum + v
        min = math.min(min, v)
        max = math.max(max, v)
        fps_state.counts[i] = v
    end

    local avg = sum / hist_size
    local fps = 1 / avg

    for i = 1, hist_size do
        fps_state.sorted[i] = fps_state.counts[i]
    end
    table.sort(fps_state.sorted)

    local smallSum = 0
    for i = hist_size - small_hist_size + 1, hist_size do
        smallSum = smallSum + fps_state.counts[i]
    end
    local smallAvg = smallSum / small_hist_size
    local smallFps = 1 / smallAvg

    local p50 = pct(0.5)
    local p90 = pct(0.9)
    local p99 = pct(0.99)

    return fps, smallFps, avg, min, max, p50, p90, p99, fps_state.counts
end
