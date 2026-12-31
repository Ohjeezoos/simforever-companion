-- The sub-zone borders on a stand-in of the client's world map.
local root = ... or ""
local function layer(canvas)
    local f = { lines = {}, scale = 1, shown = true }
    function f:SetAllPoints(p) assert(p == canvas) end
    function f:SetFrameLevel(v) self.level = v end
    function f:SetShown(v) self.shown = v end
    function f:IsShown() return self.shown end
    function f:GetEffectiveScale() return canvas.scale end
    function f:RegisterEvent() end
    function f:SetScript(_, fn) self.event = fn end
    function f:CreateLine()
        local l = {}
        function l:SetColorTexture(r) self.r = r end
        function l:SetThickness(v) self.width = v end
        function l:SetStartPoint(_, to, x, y) assert(to == f); self.a = { x, y } end
        function l:SetEndPoint(_, to, x, y) assert(to == f); self.b = { x, y } end
        function l:Show() self.shown = true end
        function l:Hide() self.shown = false end
        f.lines[#f.lines + 1] = l
        return l
    end
    return f
end
local canvas = { scale = 0.5, GetSize = function() return 1000, 500 end }
local frames, map, hooks = {}, 1, {}
CreateFrame = function() frames[#frames + 1] = layer(canvas); return frames[#frames] end
UIParent = { GetEffectiveScale = function() return 1 end }
local methods = {}
hooksecurefunc = function(_, name, fn) hooks[name] = fn end
local ns = {}
SimforeverProbeSettings = nil
assert(loadfile(root .. "SimforeverProbe/ZoneBorders.lua"))("SimforeverProbe", ns)
assert(loadfile(root .. "SimforeverProbe/Borders.lua"))("SimforeverProbe", ns)
local B, menu = ns.borders, nil
assert(not B.shown(), "borders must be opt-in")
SimforeverProbeSettings.zoneBorders = false
assert(not B.shown(), "saved false must stay off")
SimforeverProbeSettings.zoneBorders = true
assert(B.shown(), "saved true must stay on")
frames[1].event() -- no map yet: nothing breaks, and it is tried again
assert(not B.ready)
WorldMapFrame = { open = true, GetCanvas = function() return canvas end, GetMapID = function() return map end,
    IsShown = function(self) return self.open end, HookScript = function(_, key, fn) hooks[key] = fn end,
    GetPinFrameLevelsManager = function() return { GetValidFrameLevel = function() return 1990 end } end }
Menu = { ModifyMenu = function(tag, fn) assert(tag == "MENU_WORLD_MAP_TRACKING"); menu = fn end }
frames[1].event(); frames[1].event()
assert(B.ready and hooks.OnMapChanged and hooks.OnShow)

local real, realPieces, realChallenge = ns.zoneBorders, ns.zonePieces, ns.zoneChallenge
ns.zoneBorders = { [1] = "0 1:0 0 1000 1000;1 2:-5 500 500 500 500 0", [2] = "0 1:10 10 20 20" }
ns.zonePieces = { [1] = "10 20:1;110 20:2", [2] = "0 0:1" }
ns.zoneChallenge = { [1] = { 77, "501:1;502:2" }, [2] = { 78, "503:1" } }
hooks.OnShow()
local f = assert(B.layer); assert(f.shown and f.level == 1990)
assert(#f.lines == 6, "three pieces, a dark and a pale line each")
assert(f.lines[2].b[1] == 1000 and f.lines[2].b[2] == -500 and f.lines[4].a[1] == -5)
assert(f.lines[1].width == 8 and f.lines[1].r < f.lines[2].r)
canvas.scale = 1; hooks.OnCanvasScaleChanged(); assert(f.lines[1].width == 4, "the same width on screen when zoomed")
map = 2; hooks.OnMapChanged(); assert(#f.lines == 6 and f.lines[2].shown and not f.lines[3].shown)
map = 3; hooks.OnMapChanged(); assert(not f.shown, "a map without borders shows none")
map = 1; hooks.OnMapChanged(); assert(f.shown and f.lines[6].shown and f.lines[6].width == 1.8)

-- Only the sub-zones still to explore: a border goes once both sides of it are explored, or are never hidden.
local seen = {}
C_MapExplorationInfo = { GetExploredMapTextures = function(id) return id == 1 and seen or nil end }
local function lit() local n = 0; for _, l in ipairs(f.lines) do if l.shown then n = n + 1 end end return n end
hooks.OnMapChanged(); assert(lit() == 6, "nothing explored")
seen = { { offsetX = 10, offsetY = 20 } }; frames[1].event(nil, "MAP_EXPLORATION_UPDATED")
assert(lit() == 4 and f.lines[2].a[1] == -5, "the first explored: its border with open sea goes, the one it shares stays")
seen = { { offsetX = 110, offsetY = 20 } }; hooks.OnMapChanged(); assert(lit() == 6)
seen = { { offsetX = 10, offsetY = 20 }, { offsetX = 110, offsetY = 20 } }; hooks.OnMapChanged(); assert(lit() == 0)
seen = {}; hooks.OnMapChanged(); assert(lit() == 6)
ns.zonePieces[1] = "10 20:1 2;110 20:2"; seen = { { offsetX = 10, offsetY = 20 } }; hooks.OnMapChanged()
assert(lit() == 4, "a piece two sub-zones share does not make the second one explored")
seen = {}; hooks.OnMapChanged()

-- The challenge's own checklist comes first, whatever the map has uncovered.
local done, mine, earned = {}, true, false
GetAchievementInfo = function(id) return id, "Explore", 10, earned, 1, 1, 26, "", 0, 1, "", false, mine end
GetAchievementNumCriteria = function(id) return id == 77 and 3 or 0 end
GetAchievementCriteriaInfo = function(id, i)
    assert(id == 77 and i <= 3)
    return "place", 43, done[i] or false, 0, 1, nil, 0, 500 + i, "", 9000 + i
end
seen = { { offsetX = 10, offsetY = 20 }, { offsetX = 110, offsetY = 20 } }
hooks.OnMapChanged(); assert(lit() == 6, "nothing ticked off, though the map is uncovered")
done[1] = true; frames[1].event(nil, "CRITERIA_UPDATE"); assert(lit() == 4 and f.lines[2].a[1] == -5)
done[2] = true; hooks.OnMapChanged(); assert(lit() == 0, "both ticked off; the third is not on this map")
earned, mine, seen = true, false, {}; hooks.OnMapChanged(); assert(lit() == 6, "another character earned it: by this one's own map")
mine = true; hooks.OnMapChanged(); assert(lit() == 0)
GetAchievementCriteriaInfo = function() error("gone") end; hooks.OnMapChanged(); assert(lit() == 6, "falls back to the map")
GetAchievementCriteriaInfo = nil

local box
menu(nil, { CreateDivider = function() end, CreateTitle = function() end, CreateCheckbox = function(_, text, get, set) box = { text = text, get = get, set = set } end })
assert(box.text == "Unexplored sub-zone borders" and box.get()); box.set()
assert(not box.get() and not f.shown and SimforeverProbeSettings.zoneBorders == false)
hooks.OnMapChanged(); assert(not f.shown); box.set(); assert(box.get() and f.shown)
WorldMapFrame.GetCanvas = function() error("gone") end; hooks.OnMapChanged() -- must not reach the map

local maps = 0
for id, text in pairs(real) do
    maps = maps + 1
    assert(not text:find("[^%d%- ;:]"), id)
    local hidden = {}
    assert(realPieces[id] and realChallenge[id][1] > 0, id)
    for list in realChallenge[id][2]:gmatch("%d+:([%d ]+)") do for area in list:gmatch("%d+") do hidden[area] = true end end
    for line in text:gmatch("[^;]+") do
        local a, b, points = line:match("^(%d+) (%d+):(.+)$")
        assert((a == "0" or hidden[a]) and (b == "0" or hidden[b]) and a ~= b, id)
        local n = 0; for _ in points:gmatch("(%-?%d+) (%-?%d+)") do n = n + 1 end
        assert(n >= 2 and select(2, points:gsub("%-?%d+", "")) == 2 * n, id)
    end
end
assert(maps == 43 and real[1429] and not real[2521])
print("ok: sub-zone borders draw where unexplored, follow the map and the zoom, and turn off and on")
