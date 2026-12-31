-- The achievement window and the "Achievement Earned" alert, laid out like
-- WotLK 3.3.5's Blizzard_AchievementUI with the textures the Forever client
-- still ships under Interface\AchievementFrame. Built the first time it opens.
-- /sfp achievements or /sfa opens it.
local ADDON, ns = ...

local UI = {}
ns.achievementUI = UI

local ART = "Interface\\AchievementFrame\\"
local FILTERS = { "All", "Completed", "Incomplete" }
-- The reference has two widths for each pane: narrow beside a scroll bar, wide
-- without one. At most 17 categories show at once and 18 fit, so theirs is wide.
local SUMMARY_W, SCROLL_W, FULL_W = 529, 504, 530
local ROW_W, ROW_H = SCROLL_W - 8, 84
local CATS_W = 197

local function font(name, fallback)
	return (_G[name] and name) or fallback
end

local function backdropTemplate()
	return (BackdropTemplateMixin and "BackdropTemplate") or nil
end

local function tex(parent, layer, file, w, h, l, r, t, b)
	local x = parent:CreateTexture(nil, layer)
	if file then x:SetTexture(file) end
	if w then x:SetSize(w, h) end
	if l then x:SetTexCoord(l, r, t, b) end
	return x
end

local function A() return ns.achievements end
local function store() return A() and A().store() end

local function done(id)
	local s = store()
	return s and s.done[id]
end

local function date(when)
	if not when or when == 0 or type(_G.date) ~= "function" then return "" end
	local ok, text = pcall(_G.date, "%m/%d/%y", when)
	return ok and text or ""
end

-- Which achievements a category shows: available to this character, and in a
-- series only the earned ones and the next.
local function shown(cat, filter)
	local out = {}
	for id, a in pairs(ns.ACHIEVEMENTS or {}) do
		if a.cat == cat and A().available(id) then
			local visible = not a.prev or done(a.prev) or done(id)
			local earned = done(id) and true or false
			if visible and (filter == "All" or (filter == "Completed") == earned) then out[#out + 1] = id end
		end
	end
	table.sort(out, function(x, y)
		local ax, ay = ns.ACHIEVEMENTS[x], ns.ACHIEVEMENTS[y]
		if ax.order ~= ay.order then return (ax.order or 0) < (ay.order or 0) end
		return x < y
	end)
	return out
end

local function children(parent)
	local out = {}
	for _, c in ipairs(ns.ACHIEVEMENT_CATEGORIES or {}) do
		if c.parent == parent then out[#out + 1] = c end
	end
	table.sort(out, function(x, y) return (x.order or 0) < (y.order or 0) end)
	return out
end

-- Earned and total in a category and everything under it.
local function tally(cat)
	local earned, total = 0, 0
	local function walk(id)
		for aid, a in pairs(ns.ACHIEVEMENTS or {}) do
			if a.cat == id and A().available(aid) then
				total = total + 1
				if done(aid) then earned = earned + 1 end
			end
		end
		for _, c in ipairs(children(id)) do walk(c.id) end
	end
	walk(cat)
	return earned, total
end
UI.tally = tally

local function progressBar(parent, w)
	local bar = CreateFrame("StatusBar", nil, parent)
	bar:SetSize(w or 212, 14)
	bar:SetStatusBarTexture("Interface\\TargetingFrame\\UI-StatusBar")
	bar:SetStatusBarColor(0, 0.6, 0, 1)
	local bg = tex(bar, "BACKGROUND")
	bg:SetAllPoints()
	bg:SetColorTexture(0, 0, 0, 0.4)
	local left = tex(bar, "ARTWORK", ART .. "UI-Achievement-ProgressBar-Border", 16, 0, 0, 0.0625, 0, 0.75)
	left:SetPoint("TOPLEFT", -6, 5)
	left:SetPoint("BOTTOMLEFT", -6, -5)
	local right = tex(bar, "ARTWORK", ART .. "UI-Achievement-ProgressBar-Border", 16, 0, 0.812, 0.8745, 0, 0.75)
	right:SetPoint("TOPRIGHT", 6, 5)
	right:SetPoint("BOTTOMRIGHT", 6, -5)
	local mid = tex(bar, "ARTWORK", ART .. "UI-Achievement-ProgressBar-Border", nil, nil, 0.0625, 0.812, 0, 0.75)
	mid:SetPoint("TOPLEFT", left, "TOPRIGHT")
	mid:SetPoint("BOTTOMRIGHT", right, "BOTTOMLEFT")
	bar.text = bar:CreateFontString(nil, "OVERLAY", font("GameFontHighlightSmall", "GameFontNormalSmall"))
	bar.text:SetPoint("CENTER", 0, 0)
	return bar
end

local function shortMoney(copper)
	local g = math.floor(copper / 10000)
	return g > 0 and (g .. "g") or (math.floor(copper / 100) .. "s")
end

local function progressText(c, have, need)
	if c.money then return ("%s / %s"):format(shortMoney(have), shortMoney(need)) end
	return ("%d / %d"):format(math.min(have, need), need)
end

-- One achievement row.
local function newRow(parent)
	local row = CreateFrame("Button", nil, parent, backdropTemplate())
	row:SetSize(ROW_W, ROW_H)
	if row.SetBackdrop then
		row:SetBackdrop({ edgeFile = "Interface\\Tooltips\\UI-Tooltip-Border", tile = true, edgeSize = 16 })
	end
	row.bg = tex(row, "BACKGROUND", ART .. "UI-Achievement-Parchment-Horizontal")
	row.bg:SetPoint("TOPLEFT", 3, -3)
	row.bg:SetPoint("BOTTOMRIGHT", -3, 3)
	local corners = {
		{ "BOTTOMLEFT", -2, -2, 0, .5, 0, 1, .2 }, { "BOTTOMRIGHT", 2, -2, .5, 1, 0, 1, .2 },
		{ "TOPLEFT", -2, -20, 1, .5, 1, 0, .1 }, { "TOPRIGHT", 2, -20, .5, 0, 1, 0, .1 } }
	for _, k in ipairs(corners) do
		local t = tex(row, "BORDER", ART .. "UI-Achievement-Tsunami-Corners", 32, 32, k[4], k[5], k[6], k[7])
		t:SetPoint(k[1], k[2], k[3])
		t:SetVertexColor(1, 1, 1, k[8])
	end
	row.title = tex(row, "ARTWORK", ART .. "UI-Achievement-Title", nil, nil, 0, 0.9765625, 0, 0.3125)
	row.title:SetHeight(24)
	row.title:SetPoint("TOPLEFT", 5, -5)
	row.title:SetPoint("TOPRIGHT", -5, -5)
	row.title:SetAlpha(0.8)
	row.glow = tex(row, "ARTWORK", ART .. "UI-Achievement-Parchment-Highlight")
	row.glow:SetPoint("TOPLEFT", row.title, "BOTTOMLEFT", 0, 4)
	row.glow:SetPoint("BOTTOMRIGHT", 0, 4)
	row.label = row:CreateFontString(nil, "OVERLAY", font("GameFontHighlightMedium", "GameFontHighlight"))
	row.label:SetSize(320, 20)
	row.label:SetPoint("TOP", row.title, "TOP", 0, 0)
	row.desc = row:CreateFontString(nil, "OVERLAY", font("AchievementDescriptionFont", "GameFontHighlight"))
	row.desc:SetWidth(330)
	row.desc:SetPoint("TOP", 0, -30)
	-- The icon in its frame.
	row.icon = CreateFrame("Frame", nil, row)
	row.icon:SetSize(60, 60)
	row.icon:SetPoint("TOPLEFT", 8, -9)
	row.icon.bling = tex(row.icon, "BORDER", ART .. "UI-Achievement-Bling", 116, 116)
	row.icon.bling:SetPoint("CENTER", -1, 1)
	row.icon.bling:Hide()
	row.icon.texture = tex(row.icon, "ARTWORK", nil, 50, 50)
	row.icon.texture:SetPoint("CENTER", 0, 3)
	row.icon.frame = tex(row.icon, "OVERLAY", ART .. "UI-Achievement-IconFrame", 72, 72, 0, 0.5625, 0, 0.5625)
	row.icon.frame:SetPoint("CENTER", -1, 2)
	-- The points shield and the date under it.
	row.shield = CreateFrame("Frame", nil, row)
	row.shield:SetSize(64, 64)
	row.shield:SetPoint("TOPRIGHT", -6, 0)
	-- The Forever client's UI-Achievement-Shields is 128 by 128: the WotLK
	-- laurel shield in its top row (earned, then grey) and a later ornate one
	-- below, so only the top half is cut where 3.3.5 cut the whole height.
	row.shield.icon = tex(row.shield, "BACKGROUND", ART .. "UI-Achievement-Shields", 66, 64, 0, .5, 0, .5)
	row.shield.icon:SetPoint("TOPRIGHT", 0, -6)
	row.shield.points = row.shield:CreateFontString(nil, "OVERLAY", font("AchievementPointsFont", "GameFontNormal"))
	row.shield.points:SetSize(32, 16)
	row.shield.points:SetPoint("TOPRIGHT", -18, -26)
	row.date = row:CreateFontString(nil, "OVERLAY", font("AchievementDateFont", "GameFontNormalSmall"))
	row.date:SetPoint("TOP", row.shield, "BOTTOM", -3, 6)
	row.bar = progressBar(row)
	row.bar:SetPoint("TOP", row.desc, "BOTTOM", 0, -6)
	row.lines = {}
	-- The hover outline: corners, edges and sides cut from the reputation bar
	-- highlight, as the reference template does.
	row.highlight = CreateFrame("Frame", nil, row)
	row.highlight:SetAllPoints()
	row.highlight:EnableMouse(false)
	row.highlight:Hide()
	local hlFile = "Interface\\PaperDollInfoFrame\\UI-Character-ReputationBar-Highlight"
	local function hlPiece(w, l, r, t, b)
		local p = tex(row.highlight, "OVERLAY", hlFile, w, w, l, r, t, b)
		p:SetBlendMode("ADD")
		return p
	end
	local tl = hlPiece(16, 0.06640625, 0, 0.4375, 0.65625)
	tl:SetPoint("TOPLEFT", -1, 2)
	local bl = hlPiece(16, 0.06640625, 0, 0.65625, 0.4375)
	bl:SetPoint("BOTTOMLEFT", -1, -2)
	local tr = hlPiece(16, 0, 0.06640625, 0.4375, 0.65625)
	tr:SetPoint("TOPRIGHT", 1, 2)
	local br = hlPiece(16, 0, 0.06640625, 0.65625, 0.4375)
	br:SetPoint("BOTTOMRIGHT", 1, -2)
	local function hlSpan(from, fromPoint, to, toPoint, l, r, t, bt)
		local p = hlPiece(nil, l, r, t, bt)
		p:SetPoint("TOPLEFT", from, fromPoint)
		p:SetPoint("BOTTOMRIGHT", to, toPoint)
	end
	hlSpan(tl, "TOPRIGHT", tr, "BOTTOMLEFT", 0, 0.015, 0.4375, 0.65625)
	hlSpan(bl, "TOPRIGHT", br, "BOTTOMLEFT", 0, 0.015, 0.65625, 0.4375)
	hlSpan(tl, "BOTTOMLEFT", bl, "TOPRIGHT", 0.06640625, 0, 0.65625, 0.6)
	hlSpan(tr, "BOTTOMLEFT", br, "TOPRIGHT", 0, 0.06640625, 0.65625, 0.6)
	row:SetScript("OnEnter", function(self) self.highlight:Show() end)
	row:SetScript("OnLeave", function(self)
		if UI.expanded ~= self.id then self.highlight:Hide() end
	end)
	row:SetScript("OnClick", function(self)
		UI.expanded = (UI.expanded ~= self.id) and self.id or nil
		UI.refresh()
	end)
	return row
end

local function criterionLine(row, i)
	local line = row.lines[i]
	if line then return line end
	line = CreateFrame("Frame", nil, row)
	line:SetSize(170, 15)
	line.check = tex(line, "ARTWORK", ART .. "UI-Achievement-Criteria-Check", 20, 16, 0, 0.625, 0, 1)
	line.check:SetPoint("LEFT", 0, -3)
	line.name = line:CreateFontString(nil, "OVERLAY", font("AchievementCriteriaFont", "GameFontHighlightSmall"))
	line.name:SetPoint("LEFT", line.check, "RIGHT", 5, 2)
	line.name:SetWidth(150)
	line.name:SetJustifyH("LEFT")
	row.lines[i] = line
	return line
end

local function fill(row, id)
	local a = ns.ACHIEVEMENTS[id]
	local when = done(id)
	row.id = id
	row.label:SetText(a.name)
	row.desc:SetText(a.desc)
	row.icon.texture:SetTexture(a.icon)
	row.shield.points:SetText(a.points and a.points > 0 and a.points or "")
	row.date:SetText(when and date(when) or "")
	if when then
		row.title:SetTexCoord(0, 0.9765625, 0, 0.3125)
		row.bg:SetTexture(ART .. "UI-Achievement-Parchment-Horizontal")
		row.glow:SetVertexColor(1, 1, 1)
		row.icon.bling:SetVertexColor(1, 1, 1, 1)
		row.icon.frame:SetVertexColor(1, 1, 1, 1)
		row.icon.texture:SetVertexColor(1, 1, 1, 1)
		row.shield.icon:SetTexCoord(0, .5, 0, .5)
		row.shield.points:SetVertexColor(1, 1, 1)
		row.label:SetVertexColor(1, 1, 1)
		row.desc:SetTextColor(0, 0, 0, 1)
		row.desc:SetShadowOffset(0, 0)
		if row.SetBackdropBorderColor then row:SetBackdropBorderColor(0.7, 0.15, 0.05, 1) end
	else
		row.title:SetTexCoord(0, 0.9765625, 0.34375, 0.65625)
		row.bg:SetTexture(ART .. "UI-Achievement-Parchment-Horizontal-Desaturated")
		row.glow:SetVertexColor(.22, .17, .13)
		row.icon.bling:SetVertexColor(.6, .6, .6, 1)
		row.icon.frame:SetVertexColor(.75, .75, .75, 1)
		row.icon.texture:SetVertexColor(.55, .55, .55, 1)
		row.shield.icon:SetTexCoord(.5, 1, 0, .5)
		row.shield.points:SetVertexColor(.65, .65, .65)
		row.label:SetVertexColor(.65, .65, .65)
		row.desc:SetTextColor(1, 1, 1, 1)
		row.desc:SetShadowOffset(1, -1)
		if row.SetBackdropBorderColor then row:SetBackdropBorderColor(.5, .5, .5) end
	end
	-- A single counted criterion shows as a bar; otherwise the expanded row
	-- lists each criterion with a check when met.
	local crit = a.criteria
	local single = #crit == 1 and crit[1].q and crit[1].q > 1 and crit[1].t ~= 46
	for _, line in ipairs(row.lines) do line:Hide() end
	row.bar:Hide()
	local height = ROW_H
	if single and not when then
		local have, need = A().criterion(crit[1])
		row.bar:SetMinMaxValues(0, need)
		row.bar:SetValue(math.min(have, need))
		row.bar.text:SetText(progressText(crit[1], have, need))
		row.bar:Show()
	elseif UI.expanded == id and #crit > 0 then
		local columns = #crit > 4 and 2 or 1
		for i, c in ipairs(crit) do
			local line = criterionLine(row, i)
			local met = when and true or select(3, A().criterion(c))
			local col = (i - 1) % columns
			local r = math.floor((i - 1) / columns)
			line:ClearAllPoints()
			line:SetPoint("TOPLEFT", row, "TOPLEFT", 80 + col * 180, -50 - row.desc:GetStringHeight() - r * 16)
			line.name:SetText(c.n ~= "" and c.n or a.name)
			line.check:SetShown(met and true or false)
			if met then line.name:SetTextColor(1, 1, 1) else line.name:SetTextColor(.6, .6, .6) end
			line:Show()
		end
		height = math.max(ROW_H, 60 + row.desc:GetStringHeight() + math.ceil(#crit / columns) * 16 + 10)
	end
	row:SetHeight(height)
	-- The parchment is cut from the bottom of its texture and the glow from
	-- the top, each as tall as the row, as the reference does.
	row.bg:SetTexCoord(0, 1, math.max(0, 1 - height / 256), 1)
	row.glow:SetTexCoord(0, 1, 0, (height == ROW_H and height or height + 5) / 128)
	row.highlight:SetShown(UI.expanded == id)
	return height
end

local function categoryButton(parent)
	local b = CreateFrame("Button", nil, parent)
	b:SetSize(158, 24)
	b.bg = tex(b, "BACKGROUND", ART .. "UI-Achievement-Category-Background", 170, 32, 0, 0.6640625, 0, 1)
	b.bg:SetPoint("TOPLEFT")
	b.bg:SetPoint("TOPRIGHT")
	b.label = b:CreateFontString(nil, "ARTWORK", font("GameFontNormalLeftBottom", "GameFontNormal"))
	b.label:SetPoint("BOTTOMLEFT", 16, 4)
	b.label:SetPoint("TOPRIGHT", -8, -4)
	b.label:SetJustifyH("LEFT")
	local hl = b:CreateTexture(nil, "HIGHLIGHT")
	hl:SetTexture(ART .. "UI-Achievement-Category-Highlight")
	hl:SetTexCoord(0, 0.6640625, 0, 1)
	hl:SetBlendMode("ADD")
	hl:SetPoint("TOPLEFT", 0, 0)
	hl:SetPoint("BOTTOMRIGHT", -1, -7)
	b.hl = hl
	b:SetScript("OnClick", function(self)
		-- A root opens and closes its children; a second click on the open,
		-- selected root collapses it. Summary closes every root.
		if self.root then
			if self.cat == "summary" or (UI.category == self.cat and UI.openRoot == self.cat) then
				UI.openRoot = nil
			else
				UI.openRoot = self.cat
			end
		end
		UI.category = self.cat
		UI.expanded = nil
		UI.refresh()
	end)
	return b
end

local function summaryBar(parent, w)
	local bar = CreateFrame("StatusBar", nil, parent)
	bar:SetSize(w or 234, 21)
	bar:SetStatusBarTexture("Interface\\PaperDollInfoFrame\\UI-Character-Skills-Bar")
	bar:SetStatusBarColor(0, 1, 0)
	local fill = bar.GetStatusBarTexture and bar:GetStatusBarTexture()
	if fill and fill.SetDrawLayer then fill:SetDrawLayer("BORDER") end
	local fillbg = tex(bar, "BACKGROUND")
	fillbg:SetAllPoints()
	fillbg:SetColorTexture(0, 0, 0, 0.5)
	local left = tex(bar, "OVERLAY", ART .. "UI-Achievement-Header", 32, 48, 0.423828125, 0.486, 0.56640625, 0.75)
	left:SetPoint("TOPLEFT", -15, 16)
	local right = tex(bar, "OVERLAY", ART .. "UI-Achievement-Header", 32, 48, 0.486, 0.423828125, 0.56640625, 0.75)
	right:SetPoint("TOPRIGHT", 15, 16)
	local mid = tex(bar, "OVERLAY", ART .. "UI-Achievement-Header", nil, nil, 0.889224609375, 0.486, 0.56640625, 0.75)
	mid:SetPoint("TOPLEFT", left, "TOPRIGHT")
	mid:SetPoint("BOTTOMRIGHT", right, "BOTTOMLEFT")
	bar.label = bar:CreateFontString(nil, "OVERLAY", "GameFontNormal")
	bar.label:SetPoint("LEFT", 6, 4)
	bar.text = bar:CreateFontString(nil, "OVERLAY", "GameFontHighlight")
	bar.text:SetPoint("RIGHT", -5, 3)
	return bar
end

-- The filter, placed and drawn like the reference's dropdown in the header
-- inset: the current choice and an arrow that opens a short list.
local function filterDropDown(f, header)
	local dd = CreateFrame("Frame", nil, f)
	dd:SetSize(110, 32)
	dd:SetPoint("TOPRIGHT", -98, 10)
	dd:SetFrameLevel((header:GetFrameLevel() or 0) + 2)
	dd.text = dd:CreateFontString(nil, "OVERLAY", font("GameFontHighlightSmall", "GameFontNormalSmall"))
	dd.text:SetHeight(32)
	dd.text:SetJustifyH("LEFT")
	dd.text:SetPoint("LEFT", 0, 4)
	local arrow = CreateFrame("Button", nil, dd)
	arrow:SetSize(24, 24)
	arrow:SetPoint("TOPRIGHT")
	arrow:SetNormalTexture("Interface\\ChatFrame\\UI-ChatIcon-ScrollDown-Up")
	arrow:SetPushedTexture("Interface\\ChatFrame\\UI-ChatIcon-ScrollDown-Down")
	arrow:SetHighlightTexture("Interface\\Buttons\\UI-Common-MouseHilight", "ADD")
	local list = CreateFrame("Frame", nil, dd, backdropTemplate())
	list:SetSize(120, 16 * #FILTERS + 22)
	list:SetPoint("TOPLEFT", dd, "BOTTOMLEFT", -8, 8)
	list:SetFrameStrata("FULLSCREEN_DIALOG")
	list:EnableMouse(true)
	if list.SetBackdrop then
		list:SetBackdrop({ bgFile = "Interface\\Tooltips\\UI-Tooltip-Background",
			edgeFile = "Interface\\Tooltips\\UI-Tooltip-Border", tile = true, tileSize = 16, edgeSize = 16,
			insets = { left = 5, right = 5, top = 5, bottom = 5 } })
		list:SetBackdropColor(0, 0, 0, 0.9)
	end
	list:Hide()
	dd.list, dd.choices = list, {}
	for i, name in ipairs(FILTERS) do
		local b = CreateFrame("Button", nil, list)
		b:SetSize(100, 16)
		b:SetPoint("TOPLEFT", 11, -11 - (i - 1) * 16)
		b.check = tex(b, "ARTWORK", "Interface\\Buttons\\UI-CheckBox-Check", 16, 16)
		b.check:SetPoint("LEFT")
		b.label = b:CreateFontString(nil, "OVERLAY", font("GameFontHighlightSmall", "GameFontNormalSmall"))
		b.label:SetPoint("LEFT", 18, 0)
		b.label:SetText(name)
		b:SetHighlightTexture("Interface\\QuestFrame\\UI-QuestTitleHighlight", "ADD")
		b:SetScript("OnClick", function()
			list:Hide()
			UI.filter = name
			UI.refresh()
		end)
		b.filter = name
		dd.choices[i] = b
	end
	arrow:SetScript("OnClick", function()
		if list:IsShown() then list:Hide() return end
		for _, b in ipairs(dd.choices) do b.check:SetShown(b.filter == UI.filter) end
		list:Show()
	end)
	dd:SetScript("OnHide", function() list:Hide() end)
	return dd
end

local function build()
	local f = CreateFrame("Frame", "SimforeverAchievementFrame", UIParent, backdropTemplate())
	f:SetSize(768, 500)
	f:SetPoint("TOPLEFT", 0, -104)
	f:SetFrameStrata("MEDIUM")
	f:SetToplevel(true)
	f:EnableMouse(true)
	f:SetMovable(true)
	f:RegisterForDrag("LeftButton")
	f:SetScript("OnDragStart", f.StartMoving)
	f:SetScript("OnDragStop", f.StopMovingOrSizing)
	if f.SetBackdrop then
		f:SetBackdrop({ edgeFile = ART .. "UI-Achievement-WoodBorder", tile = true, edgeSize = 64, tileSize = 32,
			insets = { left = 5, right = 5, top = 5, bottom = 5 } })
	end
	local bg = tex(f, "BACKGROUND", "Interface\\TutorialFrame\\TutorialFrameBackground")
	bg:SetPoint("TOPLEFT", 16, -16)
	bg:SetPoint("BOTTOMRIGHT", -16, 16)
	local function metal(file, w, h, point, x, y, l, r, t, b, point2, x2, y2)
		local m = tex(f, "ARTWORK", ART .. file, w, h, l, r, t, b)
		m:SetPoint(point, x, y)
		if point2 then m:SetPoint(point2, x2, y2) end
	end
	metal("UI-Achievement-MetalBorder-Left", 16, 436, "LEFT", 14, 0, 0, 1, 0, .87)
	metal("UI-Achievement-MetalBorder-Left", 16, 436, "RIGHT", -13, 0, 1, 0, .87, 0)
	metal("UI-Achievement-MetalBorder-Top", 450, 16, "BOTTOMLEFT", 28, 13, 0, .87, 1, 0, "BOTTOMRIGHT", -28, 13)
	metal("UI-Achievement-MetalBorder-Top", 450, 16, "TOPLEFT", 28, -12, .87, 0, 0, 1, "TOPRIGHT", -28, -12)
	metal("UI-Achievement-MetalBorder-Joint", 32, 32, "TOPLEFT", 9, -7, 1, 0, 1, 0)
	metal("UI-Achievement-MetalBorder-Joint", 32, 32, "TOPRIGHT", -8, -7, 0, 1, 1, 0)
	metal("UI-Achievement-MetalBorder-Joint", 32, 32, "BOTTOMLEFT", 9, 8, 1, 0, 0, 1)
	metal("UI-Achievement-MetalBorder-Joint", 32, 32, "BOTTOMRIGHT", -8, 8, 0, 1, 0, 1)
	metal("UI-Achievement-WoodBorder-Corner", 64, 64, "TOPLEFT", 4, -2, 0, 1, 0, 1)
	metal("UI-Achievement-WoodBorder-Corner", 64, 64, "TOPRIGHT", -4, -2, 1, 0, 0, 1)
	metal("UI-Achievement-WoodBorder-Corner", 64, 64, "BOTTOMLEFT", 4, 3, 0, 1, 1, 0)
	metal("UI-Achievement-WoodBorder-Corner", 64, 64, "BOTTOMRIGHT", -4, 3, 1, 0, 1, 0)

	-- The header: title and this character's points.
	local header = CreateFrame("Frame", nil, f)
	header:SetSize(726, 106)
	header:SetPoint("BOTTOMLEFT", f, "TOPLEFT", 26, -39)
	local hl = tex(header, "BACKGROUND", ART .. "UI-Achievement-Header", 512, 106, 0, 1, 0, 0.4140625)
	hl:SetPoint("BOTTOMLEFT")
	local hr = tex(header, "BACKGROUND", ART .. "UI-Achievement-Header", 215, 100, 0, 0.419921875, 0.4140625, 0.8046875)
	hr:SetPoint("BOTTOMLEFT", hl, "BOTTOMRIGHT", 0, -6)
	local border = tex(header, "BORDER", ART .. "UI-Achievement-Header", 133, 39, 0.419921875, 0.6796875, 0.4140625, 0.56640625)
	border:SetPoint("BOTTOM", header, "BOTTOM", 20, 16)
	local title = header:CreateFontString(nil, "BORDER", "GameFontNormal")
	title:SetSize(200, 12)
	title:SetPoint("TOP", border, "TOP", 0, 7)
	title:SetText("Simforever Achievements")
	f.points = header:CreateFontString(nil, "ARTWORK", "GameFontHighlight")
	f.points:SetHeight(12)
	f.points:SetPoint("TOP", border, "TOP", 0, -13)
	local shield = tex(header, "ARTWORK", ART .. "UI-Achievement-TinyShield", 20, 20, 0, 0.625, 0, 0.625)
	shield:SetPoint("LEFT", f.points, "RIGHT", 3, -1)
	-- The inset the filter sits in, on the right of the header.
	f.filterInset = tex(header, "BORDER", ART .. "UI-Achievement-RightDDLInset", 128, 32)
	f.filterInset:SetPoint("TOPRIGHT", -76, -56)

	local close = CreateFrame("Button", nil, f, "UIPanelCloseButton")
	close:SetPoint("TOPRIGHT", 2, 2)
	f.settings = ns.style.button(header, "Settings", 88, 0, 0, function()
		if ns.settings then ns.settings.open() end
	end)
	-- On the header's band, across from the filter.
	ns.style.call(f.settings, "ClearAllPoints")
	ns.style.call(f.settings, "SetPoint", "TOPLEFT", f, "TOPLEFT", 90, 8)
	f.filter = filterDropDown(f, header)

	-- Categories on the left.
	local parch = tex(f, "ARTWORK", ART .. "UI-Achievement-Parchment")
	parch:SetWidth(195)
	parch:SetPoint("TOPLEFT", 25, -23)
	parch:SetPoint("BOTTOMLEFT", 25, 23)
	-- Forever's file holds two parchments side by side; the left is WotLK's.
	parch:SetTexCoord(0, 0.5, 0, 1)
	local cats = CreateFrame("Frame", nil, f, backdropTemplate())
	cats:SetWidth(CATS_W)
	cats:SetPoint("TOPLEFT", 21, -19)
	cats:SetPoint("BOTTOMLEFT", 21, 20)
	if cats.SetBackdrop then
		cats:SetBackdrop({ edgeFile = "Interface\\Tooltips\\UI-Tooltip-Border", tile = true, edgeSize = 16, tileSize = 16,
			insets = { left = 5, right = 5, top = 5, bottom = 5 } })
	end
	local mark = tex(f, "OVERLAY", ART .. "UI-Achievement-AchievementWatermark", 167, 256, 0, 167 / 256, 0, 1)
	mark:SetPoint("BOTTOMLEFT", parch, "BOTTOMLEFT")
	f.cats, f.catButtons = cats, {}

	-- Achievements on the right.
	local pane = CreateFrame("Frame", nil, f)
	pane:SetSize(SUMMARY_W, 461)
	pane:SetPoint("TOPLEFT", cats, "TOPRIGHT", 0, 0)
	pane:SetPoint("BOTTOM", cats, "BOTTOM")
	-- Two parchments again, one above the other; the upper is WotLK's.
	local paneBg = tex(pane, "BACKGROUND", ART .. "UI-Achievement-AchievementBackground", nil, nil, 0, 1, 0, 0.5)
	paneBg:SetPoint("TOPLEFT", 3, -3)
	paneBg:SetPoint("BOTTOMRIGHT", -3, 3)
	-- The list page is darkened; the summary is not.
	f.shade = tex(pane, "ARTWORK")
	f.shade:SetPoint("TOPLEFT", paneBg)
	f.shade:SetPoint("BOTTOMRIGHT", paneBg)
	f.shade:SetColorTexture(0, 0, 0, 0.75)
	local edge = CreateFrame("Frame", nil, pane, backdropTemplate())
	edge:SetAllPoints()
	edge:EnableMouse(false)
	if edge.SetBackdrop then
		edge:SetBackdrop({ edgeFile = "Interface\\Tooltips\\UI-Tooltip-Border", tile = true, edgeSize = 16, tileSize = 16,
			insets = { left = 5, right = 5, top = 5, bottom = 5 } })
		edge:SetBackdropBorderColor(1, 0.675, 0.125, 1)
		if cats.SetBackdropBorderColor then cats:SetBackdropBorderColor(1, 0.675, 0.125, 1) end
	end
	local scroll = CreateFrame("ScrollFrame", "SimforeverAchievementScroll", pane, "UIPanelScrollFrameTemplate")
	scroll:SetPoint("TOPLEFT", 4, -3)
	scroll:SetPoint("BOTTOMRIGHT", 0, 5)
	-- Its bar stands outside the pane, in the 26 the narrow pane leaves free.
	local slider = scroll.ScrollBar or _G.SimforeverAchievementScrollScrollBar
	if type(slider) ~= "table" then slider = nil end
	if slider then
		slider:ClearAllPoints()
		slider:SetPoint("TOPLEFT", scroll, "TOPRIGHT", 4, -20)
		slider:SetPoint("BOTTOMLEFT", scroll, "BOTTOMRIGHT", 4, 16)
	end
	f.slider = slider or false
	local list = CreateFrame("Frame", nil, scroll)
	list:SetSize(ROW_W, 400)
	scroll:SetScrollChild(list)
	f.scroll, f.list, f.rows = scroll, list, {}

	-- The summary page, as 3.3.5's: a banner over the latest achievements, each
	-- a short parchment row (SummaryAchievementTemplate), then the progress bars.
	local summary = CreateFrame("Frame", nil, pane)
	summary:SetAllPoints()
	f.summary = summary
	local function banner(text, y)
		local h = CreateFrame("Frame", nil, summary)
		h:SetHeight(20)
		h:SetPoint("TOPLEFT", 5, y)
		h:SetPoint("TOPRIGHT", -5, y)
		local t = tex(h, "BACKGROUND", ART .. "UI-Achievement-RecentHeader", nil, nil, 0, 1, 0, 0.71875)
		t:SetPoint("TOPLEFT", -20, 0)
		t:SetPoint("BOTTOMRIGHT", 20, 0)
		h.title = h:CreateFontString(nil, "OVERLAY", "GameFontNormal")
		h.title:SetPoint("CENTER")
		h.title:SetText(text)
		return h
	end
	summary.recentHeader = banner("Recent Achievements", -20)
	summary.recent = {}
	for i = 1, 4 do
		local r = CreateFrame("Frame", nil, summary, backdropTemplate())
		r:SetHeight(48)
		r:SetPoint("TOPLEFT", summary.recentHeader, "BOTTOMLEFT", 18, 2 - (i - 1) * 45)
		r:SetPoint("TOPRIGHT", summary.recentHeader, "BOTTOMRIGHT", -18, 2 - (i - 1) * 45)
		if r.SetBackdrop then
			r:SetBackdrop({ edgeFile = "Interface\\Tooltips\\UI-Tooltip-Border", tile = true, edgeSize = 16 })
			r:SetBackdropBorderColor(0.7, 0.15, 0.05, 0.5)
		end
		local bg = tex(r, "BACKGROUND", ART .. "UI-Achievement-Parchment-Horizontal", nil, nil, 0, 1, 0, 0.25)
		bg:SetPoint("TOPLEFT", 3, -3)
		bg:SetPoint("BOTTOMRIGHT", -3, 3)
		local bar = tex(r, "ARTWORK", ART .. "UI-Achievement-Title", nil, nil, 0, 0.9765625, 0, 0.3125)
		bar:SetHeight(20)
		bar:SetPoint("TOPLEFT", 5, -5)
		bar:SetPoint("TOPRIGHT", -5, -5)
		bar:SetVertexColor(1, 1, 1, 0.5)
		local glow = tex(r, "ARTWORK", ART .. "UI-Achievement-Parchment-Highlight")
		glow:SetPoint("TOPLEFT", bar, "BOTTOMLEFT", 0, 2)
		glow:SetPoint("BOTTOMRIGHT", 0, 4)
		r.name = r:CreateFontString(nil, "OVERLAY", font("GameFontHighlightMedium", "GameFontHighlight"))
		r.name:SetSize(260, 20)
		r.name:SetPoint("TOP", bar, "TOP", 0, 0)
		r.name:SetWordWrap(false)
		r.date = r:CreateFontString(nil, "OVERLAY", font("AchievementDateFont", "GameFontNormalSmall"))
		r.date:SetSize(100, 14)
		r.date:SetJustifyH("RIGHT")
		r.date:SetPoint("TOPRIGHT", -63, -8)
		r.desc = r:CreateFontString(nil, "OVERLAY", font("AchievementDescriptionFont", "GameFontHighlightSmall"))
		-- 10 short of the reference's 380: Forever's text runs under the shield.
		r.desc:SetSize(370, 13)
		r.desc:SetWordWrap(false)
		r.desc:SetPoint("TOP", 0, -30)
		r.desc:SetTextColor(0, 0, 0, 1)
		r.desc:SetShadowOffset(0, 0)
		local icon = CreateFrame("Frame", nil, r)
		icon:SetSize(48, 48)
		icon:SetPoint("TOPLEFT", 3, -3)
		r.icon = tex(icon, "ARTWORK", nil, 36, 36)
		r.icon:SetPoint("CENTER", 0, 3)
		r.frame = tex(icon, "OVERLAY", ART .. "UI-Achievement-IconFrame", 46, 46, 0, 0.5625, 0, 0.5625)
		r.frame:SetPoint("CENTER", -1, 2)
		local shield = CreateFrame("Frame", nil, r)
		shield:SetSize(48, 48)
		shield:SetPoint("TOPRIGHT", -10, -4)
		local st = tex(shield, "BACKGROUND", ART .. "UI-Achievement-Shields", 48, 48, 0, .5, 0, .5)
		st:SetPoint("TOPRIGHT")
		r.points = shield:CreateFontString(nil, "OVERLAY", "GameFontNormal")
		r.points:SetSize(40, 26)
		r.points:SetPoint("CENTER", -1, 3)
		summary.recent[i] = r
	end
	summary.empty = summary:CreateFontString(nil, "OVERLAY", "GameFontHighlight")
	summary.empty:SetPoint("TOP", 0, -70)
	summary.empty:SetText("You have not earned any of these achievements yet.")
	summary.overviewHeader = banner("Progress Overview", -238)
	summary.total = summaryBar(summary, 488)
	summary.total:SetPoint("TOP", summary.overviewHeader, "BOTTOM", 0, -6)
	summary.bars = {}
	f.pane = pane

	if UISpecialFrames then table.insert(UISpecialFrames, "SimforeverAchievementFrame") end
	f:Hide()
	return f
end

local function categoryInfo(id)
	for _, c in ipairs(ns.ACHIEVEMENT_CATEGORIES or {}) do
		if c.id == id then return c end
	end
end

-- The top-level category a category sits under, or nil for a root.
local function rootOf(id)
	local c, root = categoryInfo(id), nil
	local guard = 0
	while c and c.parent and c.parent ~= -1 and guard < 16 do
		root = c.parent
		c = categoryInfo(c.parent)
		guard = guard + 1
	end
	return root
end

local function layoutCategories(f)
	for _, b in ipairs(f.catButtons) do b:Hide() end
	-- The selected category's root stays open so its button is visible.
	local root = UI.category ~= "summary" and rootOf(UI.category)
	if root then UI.openRoot = root end
	local entries = { { cat = "summary", name = "Summary", root = true } }
	for _, c in ipairs(children(-1)) do
		entries[#entries + 1] = { cat = c.id, name = c.name, root = true }
		if UI.openRoot == c.id then
			for _, sub in ipairs(children(c.id)) do entries[#entries + 1] = { cat = sub.id, name = sub.name, sub = true } end
		end
	end
	for i, e in ipairs(entries) do
		local b = f.catButtons[i] or categoryButton(f.cats)
		f.catButtons[i] = b
		b.cat, b.root = e.cat, e.root
		b:ClearAllPoints()
		b:SetPoint("TOP", f.cats, "TOP", 0, -5 - (i - 1) * 24)
		if e.sub then
			b:SetWidth(CATS_W - 25)
			b.label:SetFontObject(font("GameFontHighlight", "GameFontNormal"))
			b.bg:SetVertexColor(0.6, 0.6, 0.6)
		else
			b:SetWidth(CATS_W - 10)
			b.label:SetFontObject(font("GameFontNormal", "GameFontHighlight"))
			b.bg:SetVertexColor(1, 1, 1)
		end
		b.label:SetJustifyH("LEFT")
		b.label:SetText(e.name)
		if UI.category == e.cat then b:LockHighlight() else b:UnlockHighlight() end
		b:Show()
	end
end

local function layoutSummary(f)
	local s = store()
	local recent = {}
	for id, when in pairs(s and s.done or {}) do
		if ns.ACHIEVEMENTS[id] then recent[#recent + 1] = { id = id, when = when } end
	end
	table.sort(recent, function(x, y) return x.when > y.when end)
	for i, r in ipairs(f.summary.recent) do
		local e = recent[i]
		if e then
			local a = ns.ACHIEVEMENTS[e.id]
			r.icon:SetTexture(a.icon)
			r.name:SetText(a.name)
			r.points:SetText(a.points and a.points > 0 and a.points or "")
			r.desc:SetText(a.desc)
			r.date:SetText(date(e.when))
			r:Show()
		else
			r:Hide()
		end
	end
	f.summary.empty:SetShown(#recent == 0)
	local earned, total = 0, 0
	local roots = children(-1)
	for i, c in ipairs(roots) do
		local bar = f.summary.bars[i] or summaryBar(f.summary)
		f.summary.bars[i] = bar
		local e, t = tally(c.id)
		earned, total = earned + e, total + t
		bar:ClearAllPoints()
		bar:SetPoint("TOPLEFT", f.summary.total, "BOTTOMLEFT", ((i - 1) % 2) * 254, -24 - math.floor((i - 1) / 2) * 35)
		bar:SetMinMaxValues(0, math.max(t, 1))
		bar:SetValue(e)
		bar.label:SetText(c.name)
		bar.text:SetText(("%d/%d"):format(e, t))
		bar:Show()
	end
	f.summary.total:SetMinMaxValues(0, math.max(total, 1))
	f.summary.total:SetValue(earned)
	f.summary.total.label:SetText("Achievements Earned")
	f.summary.total.text:SetText(("%d/%d"):format(earned, total))
end

function UI.refresh()
	local f = UI.frame
	if not f or not f:IsShown() then return end
	UI.filter = UI.filter or "All"
	UI.category = UI.category or "summary"
	f.points:SetText(A().points())
	f.filter.text:SetText(UI.filter)
	layoutCategories(f)
	if UI.category == "summary" then
		f.scroll:Hide()
		f.shade:Hide()
		f.pane:SetWidth(SUMMARY_W)
		f.summary:Show()
		f.filter:Hide()
		f.filterInset:Hide()
		layoutSummary(f)
		return
	end
	f.summary:Hide()
	f.scroll:Show()
	f.shade:Show()
	f.filter:Show()
	f.filterInset:Show()
	for _, row in ipairs(f.rows) do row:Hide() end
	local y = 0
	for i, id in ipairs(shown(UI.category, UI.filter)) do
		local row = f.rows[i] or newRow(f.list)
		f.rows[i] = row
		row:ClearAllPoints()
		row:SetPoint("TOPLEFT", f.list, "TOPLEFT", 0, -y)
		y = y + fill(row, id) + 2
		row:Show()
	end
	f.list:SetHeight(math.max(y, 1))
	-- A list that fits has no bar and takes the bar's room too.
	local long = y > 461 - 8
	local width = (long and SCROLL_W or FULL_W) - 8
	f.pane:SetWidth(width + 8)
	f.list:SetWidth(width)
	for _, row in ipairs(f.rows) do row:SetWidth(width) end
	if f.slider then f.slider:SetShown(long) end
end

function UI.toggle(category)
	if not ns.ACHIEVEMENTS then return end
	UI.frame = UI.frame or build()
	if category then
		UI.category = category
		UI.openRoot = rootOf(category) or (category ~= "summary" and category) or nil
	end
	if UI.frame:IsShown() and not category then
		UI.frame:Hide()
	else
		if A() then A().scan() end
		UI.frame:Show()
		UI.refresh()
	end
end

-- The "Achievement Earned" alert.
local function buildAlert()
	local f = CreateFrame("Button", "SimforeverAchievementAlert", UIParent)
	f:SetSize(300, 88)
	f:SetPoint("BOTTOM", 0, 128)
	f:SetFrameStrata("DIALOG")
	local bg = tex(f, "BACKGROUND", ART .. "UI-Achievement-Alert-Background", nil, nil, 0, .605, 0, .703)
	bg:SetAllPoints()
	f.unlocked = f:CreateFontString(nil, "BACKGROUND", font("GameFontBlackTiny", "GameFontNormalSmall"))
	f.unlocked:SetSize(200, 12)
	f.unlocked:SetPoint("TOP", 7, -23)
	f.unlocked:SetText("Achievement Earned")
	f.name = f:CreateFontString(nil, "BACKGROUND", "GameFontHighlight")
	f.name:SetSize(240, 16)
	f.name:SetPoint("BOTTOMLEFT", 72, 36)
	f.name:SetPoint("BOTTOMRIGHT", -60, 36)
	f.icon = tex(f, "ARTWORK", nil, 50, 50)
	f.icon:SetPoint("CENTER", f, "TOPLEFT", -26 + 62, 16 - 62 + 3)
	local frame = tex(f, "OVERLAY", ART .. "UI-Achievement-IconFrame", 72, 72, 0, 0.5625, 0, 0.5625)
	frame:SetPoint("CENTER", f.icon, "CENTER", -1, -1)
	local shield = tex(f, "BACKGROUND", ART .. "UI-Achievement-Shields", 52, 48, 0, .5, 0, .45)
	shield:SetPoint("TOPRIGHT", -9, -19)
	f.points = f:CreateFontString(nil, "OVERLAY", "GameFontNormal")
	f.points:SetPoint("CENTER", shield, "CENTER", 0, 2)
	f:SetScript("OnClick", function(self)
		self:Hide()
		local a = ns.ACHIEVEMENTS[self.id]
		if a then UI.toggle(a.cat) end
	end)
	f:Hide()
	return f
end

function UI.alert(id)
	local a = ns.ACHIEVEMENTS and ns.ACHIEVEMENTS[id]
	if not a then return end
	ns.log(("achievement earned: %s (%d points)."):format(a.name, a.points or 0))
	UI.alertFrame = UI.alertFrame or buildAlert()
	local f = UI.alertFrame
	f.id = id
	f.name:SetText(a.name)
	f.icon:SetTexture(a.icon)
	f.points:SetText(a.points or "")
	f:SetAlpha(1)
	f:Show()
	pcall(ns.api, "PlaySound", 12891)
	f.shownAt = (ns.api("GetTime") or 0)
	if C_Timer and C_Timer.After then
		C_Timer.After(5.5, function()
			if f.shownAt and (ns.api("GetTime") or 0) - f.shownAt >= 5 then f:Hide() end
		end)
	end
	UI.refresh()
end

if ns.achievements then
	table.insert(ns.achievements.listeners, UI.alert)
end

SLASH_SIMFOREVER_ACHIEVEMENTS1 = "/sfa"
SlashCmdList.SIMFOREVER_ACHIEVEMENTS = function() UI.toggle() end
