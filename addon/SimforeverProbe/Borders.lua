-- The borders of the sub-zones a character has yet to explore, drawn on the world map. On or off from the map's own
-- filter menu.
local _, ns = ...
local B = { lines = {}, used = 0 }
ns.borders = B

local function settings()
	if type(SimforeverProbeSettings) ~= "table" then SimforeverProbeSettings = {} end
	return SimforeverProbeSettings
end
function B.shown() return settings().zoneBorders ~= false end

-- A pale line over a wider dark one, so it reads on every map's colours.
local STROKES = { { 4, 0.08, 0.05, 0.02, 0.55 }, { 1.8, 1, 0.94, 0.72, 0.95 } }

-- The map's canvas is scaled as it is zoomed: a line keeps its width on screen.
local function widths()
	local scale = B.layer:GetEffectiveScale() / UIParent:GetEffectiveScale()
	if scale <= 0 or scale == B.scale then return end
	B.scale = scale
	for i, line in ipairs(B.lines) do line:SetThickness(STROKES[(i - 1) % 2 + 1][1] / scale) end
end

-- Which of a map's sub-zones are still to explore: the game keeps a piece of the map covered that would be uncovered
-- with them. Nil where the client does not say.
local function unexplored(id)
	local api = C_MapExplorationInfo
	if type(api) ~= "table" or type(api.GetExploredMapTextures) ~= "function" then return nil end
	local uncovered, areas = {}, {}
	for _, piece in ipairs(api.GetExploredMapTextures(id) or {}) do uncovered[piece.offsetX .. " " .. piece.offsetY] = true end
	for at, list in ns.zonePieces[id]:gmatch("(%d+ %d+):([%d ]+)") do
		if not uncovered[at] then for area in list:gmatch("%d+") do areas[area] = true end end
	end
	return areas
end

local function draw()
	local map = WorldMapFrame
	local canvas = map:GetCanvas()
	if not B.layer then
		B.layer = CreateFrame("Frame", nil, canvas)
		B.layer:SetAllPoints(canvas)
		-- Above the map's art, below its quest areas and every icon.
		B.layer:SetFrameLevel(map:GetPinFrameLevelsManager():GetValidFrameLevel("PIN_FRAME_LEVEL_FOG_OF_WAR"))
	end
	local id = map:GetMapID()
	local text = B.shown() and ns.zoneBorders[id]
	B.layer:SetShown(text and true or false)
	if not text then return end
	local w, h = canvas:GetSize()
	local left = unexplored(id)
	local kept = {}
	for a, b, points in text:gmatch("(%d+) (%d+):([^;]+)") do
		if not left or left[a] or left[b] then kept[#kept + 1] = points end
	end
	text = id .. ":" .. table.concat(kept, ";")
	if B.text == text and B.w == w and B.h == h then widths() return end
	B.text, B.w, B.h, B.scale = text, w, h, nil
	local n = 0
	for _, points in ipairs(kept) do
		local px, py
		for x, y in points:gmatch("(%-?%d+) (%-?%d+)") do
			x, y = x / 1000 * w, -y / 1000 * h
			if px then
				for i, s in ipairs(STROKES) do
					n = n + 1
					local line = B.lines[n]
					if not line then
						line = B.layer:CreateLine(nil, "ARTWORK", nil, i)
						line:SetColorTexture(s[2], s[3], s[4], s[5])
						B.lines[n] = line
					end
					line:SetStartPoint("TOPLEFT", B.layer, px, py)
					line:SetEndPoint("TOPLEFT", B.layer, x, y)
					line:Show()
				end
			end
			px, py = x, y
		end
	end
	for i = n + 1, B.used do B.lines[i]:Hide() end
	B.used = n
	widths()
end
-- Nothing here may ever break the map: a client that lacks a call simply shows no borders.
function B.refresh()
	if WorldMapFrame and WorldMapFrame:IsShown() then pcall(draw) end
end
function B.setShown(shown)
	settings().zoneBorders = shown and true or false
	B.refresh()
end
function B.toggle() B.setShown(not B.shown()) end

function B.initialize()
	if B.ready or not WorldMapFrame or type(hooksecurefunc) ~= "function" then return end
	B.ready = true
	pcall(hooksecurefunc, WorldMapFrame, "OnMapChanged", B.refresh)
	pcall(hooksecurefunc, WorldMapFrame, "OnCanvasSizeChanged", B.refresh)
	pcall(hooksecurefunc, WorldMapFrame, "OnCanvasScaleChanged", function()
		if B.layer and B.layer:IsShown() then pcall(widths) end
	end)
	pcall(WorldMapFrame.HookScript, WorldMapFrame, "OnShow", B.refresh)
	if type(Menu) == "table" and type(Menu.ModifyMenu) == "function" then
		pcall(Menu.ModifyMenu, "MENU_WORLD_MAP_TRACKING", function(_, root)
			root:CreateDivider()
			root:CreateTitle("Simforever")
			root:CreateCheckbox("Unexplored sub-zone borders", B.shown, B.toggle)
		end)
	end
end

local frame = CreateFrame("Frame")
frame:RegisterEvent("PLAYER_LOGIN")
frame:RegisterEvent("ADDON_LOADED") -- the map may load after us
pcall(frame.RegisterEvent, frame, "MAP_EXPLORATION_UPDATED")
frame:SetScript("OnEvent", function(_, event)
	pcall(B.initialize)
	if event == "MAP_EXPLORATION_UPDATED" then B.refresh() end
end)
