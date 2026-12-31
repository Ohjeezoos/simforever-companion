-- The borders of the sub-zones the Legacy Challenge "Explorer" still asks for, drawn on the world map. On or off from the
-- map's own filter menu.
local _, ns = ...
local B = { lines = {}, used = 0 }
ns.borders = B

local function settings()
	if type(SimforeverProbeSettings) ~= "table" then SimforeverProbeSettings = {} end
	return SimforeverProbeSettings
end
function B.shown() return settings().zoneBorders == true end

-- A pale line over a wider dark one, so it reads on every map's colours.
local STROKES = { { 4, 0.08, 0.05, 0.02, 0.55 }, { 1.8, 1, 0.94, 0.72, 0.95 } }

-- The map's canvas is scaled as it is zoomed: a line keeps its width on screen.
local function widths()
	local scale = B.layer:GetEffectiveScale() / UIParent:GetEffectiveScale()
	if scale <= 0 or scale == B.scale then return end
	B.scale = scale
	for i, line in ipairs(B.lines) do line:SetThickness(STROKES[(i - 1) % 2 + 1][1] / scale) end
end

local function mark(areas, list) for area in list:gmatch("%d+") do areas[area] = true end end
-- Which of a map's sub-zones the challenge still asks for, off its own checklist. Nil where the client does not say, or
-- where another character of the account earned it and the list is not about this one.
local function unchecked(id)
	if type(GetAchievementNumCriteria) ~= "function" or type(GetAchievementCriteriaInfo) ~= "function" then return nil end
	local challenge, asked = ns.zoneChallenge[id], {}
	if type(GetAchievementInfo) == "function" then
		local earned, _, _, _, _, _, _, _, _, mine = select(4, GetAchievementInfo(challenge[1]))
		if earned and not mine then return nil end
	end
	for overlay, list in challenge[2]:gmatch("(%d+):([%d ]+)") do asked[overlay] = list end
	local areas, read = {}, 0
	for i = 1, GetAchievementNumCriteria(challenge[1]) or 0 do
		local _, _, done, _, _, _, _, overlay = GetAchievementCriteriaInfo(challenge[1], i)
		local list = overlay and asked[tostring(overlay)]
		if list then
			read = read + 1
			if not done then mark(areas, list) end
		end
	end
	return read > 0 and areas or nil
end
-- Otherwise, by the pieces of the map the game still keeps covered.
local function covered(id)
	local api = C_MapExplorationInfo
	if type(api) ~= "table" or type(api.GetExploredMapTextures) ~= "function" then return nil end
	local uncovered, areas = {}, {}
	for _, piece in ipairs(api.GetExploredMapTextures(id) or {}) do uncovered[piece.offsetX .. " " .. piece.offsetY] = true end
	for at, list in ns.zonePieces[id]:gmatch("(%d+ %d+):([%d ]+)") do
		if not uncovered[at] then mark(areas, list) end
	end
	return areas
end
local function unexplored(id)
	local ok, areas = pcall(unchecked, id)
	return ok and areas or covered(id)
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
	pcall(function() if WorldMapFrame and WorldMapFrame:IsShown() then draw() end end)
end
function B.setShown(shown)
	settings().zoneBorders = shown and true or false
	B.refresh()
	if ns.settings then pcall(ns.settings.refresh) end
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
			pcall(function()
				root:CreateDivider()
				root:CreateTitle("Simforever")
				root:CreateCheckbox("Unexplored sub-zone borders", B.shown, B.toggle)
			end)
		end)
	end
end

local frame = CreateFrame("Frame")
frame:RegisterEvent("PLAYER_LOGIN")
frame:RegisterEvent("ADDON_LOADED") -- the map may load after us
pcall(frame.RegisterEvent, frame, "MAP_EXPLORATION_UPDATED")
pcall(frame.RegisterEvent, frame, "CRITERIA_UPDATE")
frame:SetScript("OnEvent", function(_, event)
	pcall(B.initialize)
	if event == "MAP_EXPLORATION_UPDATED" or event == "CRITERIA_UPDATE" then B.refresh() end
end)
