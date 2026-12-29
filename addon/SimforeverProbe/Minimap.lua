-- A small minimap launcher with no library or client menu dependency.
local ADDON, ns = ...
local M = {}
ns.minimap = M

local function run(fn, ...)
    if type(fn) ~= "function" then return end
    local ok, a, b = pcall(fn, ...)
    if ok then return a, b end
end
local function call(object, method, ...)
    if not object then return end
    local fn = run(function() return object[method] end)
    return run(fn, object, ...)
end
local function numeric(value)
    return run(function()
        if type(value) == "number" and value == value and math.abs(value) < 10000000 then return value end
    end)
end
local function settings()
    if type(SimforeverProbeSettings) ~= "table" then SimforeverProbeSettings = {} end
    if type(SimforeverProbeSettings.minimap) ~= "table" then SimforeverProbeSettings.minimap = {} end
    return SimforeverProbeSettings.minimap
end
function M.hidden() return settings().hidden == true end
function M.setHidden(hidden)
    settings().hidden = hidden == true
    call(M.button, M.hidden() and "Hide" or "Show")
    call(M.visibility, "SetChecked", not M.hidden())
end
function M.position()
    if not M.button or not Minimap then return end
    local angle = (numeric(settings().angle) or 225) % 360
    local radius = (numeric(call(Minimap, "GetWidth")) or 140) / 2 + 8
    local radians = angle * math.pi / 180
    call(M.button, "ClearAllPoints")
    call(M.button, "SetPoint", "CENTER", Minimap, "CENTER", math.cos(radians) * radius, math.sin(radians) * radius)
end
local function drag()
    local x, y = run(GetCursorPosition)
    local cx, cy = call(Minimap, "GetCenter")
    local scale = numeric(call(Minimap, "GetEffectiveScale"))
    x, y, cx, cy = numeric(x), numeric(y), numeric(cx), numeric(cy)
    if not x or not y or not cx or not cy or not scale or scale <= 0 then return end
    x, y = x / scale - cx, y / scale - cy
    if x == 0 and y == 0 then return end
    local angle
    if x == 0 then angle = y > 0 and math.pi / 2 or -math.pi / 2
    else angle = math.atan(y / x); if x < 0 then angle = angle + math.pi end end
    settings().angle = (angle * 180 / math.pi) % 360
    M.position()
end
local function command(key, text)
    local fn = type(SlashCmdList) == "table" and SlashCmdList[key]
    run(fn, text)
end
local function toggleBuilds() if ns.builds then run(ns.builds.toggle) end end
local function entries()
    local db = ns.db or {}
    local paused = db.itemLevelsRun and db.itemLevelsRun.stopped == "paused by hand"
    return {
        { text = "Saved builds", func = toggleBuilds },
        { text = "Achievements", func = function() if ns.achievementUI then run(ns.achievementUI.toggle) end end },
        { text = db.recording == false and "Resume combat recording" or "Pause combat recording",
          func = function() command("SIMFOREVER", db.recording == false and "on" or "off") end },
        { text = paused and "Resume item collection" or "Pause item collection",
          func = function() command("SIMFOREVER_ITEMS", paused and "" or "stop") end },
        { text = "Toggle kill screenshots", func = function()
            local enabled = run(ns.killScreenshots)
            command("SIMFOREVER", enabled and "screenshots off" or "screenshots on")
        end },
        { text = "Export recordings", func = function() command("SIMFOREVER", "export") end },
        { text = ns.borders and ns.borders.shown() and "Hide unexplored sub-zone borders on the map" or "Show unexplored sub-zone borders on the map",
          func = function() if ns.borders then run(ns.borders.toggle) end end },
        { text = "Hide minimap button", func = function() M.setHidden(true) end },
    }
end
local function fallbackMenu(items)
    if not M.menu then
        M.menu = run(CreateFrame, "Frame", nil, UIParent, BackdropTemplateMixin and "BackdropTemplate" or nil)
        call(M.menu, "SetSize", 226, 28 * (#items + 1) + 16)
        call(M.menu, "SetFrameStrata", "DIALOG")
        call(M.menu, "SetBackdrop", { bgFile = "Interface\\DialogFrame\\UI-DialogBox-Background",
            edgeFile = "Interface\\Tooltips\\UI-Tooltip-Border", tile = true, tileSize = 16, edgeSize = 16 })
        M.menuRows = {}
    end
    if not M.menu then return end
    call(M.menu, "ClearAllPoints")
    call(M.menu, "SetPoint", "TOPRIGHT", M.button, "BOTTOMLEFT")
    call(M.menu, "SetClampedToScreen", true)
    items[#items + 1] = { text = "Close menu", func = function() end }
    for i, entry in ipairs(items) do
        local row = M.menuRows[i] or run(CreateFrame, "Button", nil, M.menu, "UIPanelButtonTemplate")
        M.menuRows[i] = row
        call(row, "SetSize", 206, 26)
        call(row, "SetPoint", "TOPLEFT", 10, -8 - (i - 1) * 28)
        call(row, "SetText", entry.text)
        call(row, "SetScript", "OnClick", function() call(M.menu, "Hide"); run(entry.func) end)
    end
    call(M.menu, "Show")
end
function M.openMenu()
    call(GameTooltip, "Hide")
    if call(M.menu, "IsShown") then call(M.menu, "Hide"); return end
    local items = entries()
    if type(MenuUtil) == "table" and type(MenuUtil.CreateContextMenu) == "function" then
        local ok = pcall(MenuUtil.CreateContextMenu, M.button, function(_, root)
            -- Let the protected menu call detect an unsupported description API.
            for _, entry in ipairs(items) do root:CreateButton(entry.text, entry.func) end
        end)
        if ok then return end
    end
    if type(EasyMenu) == "function" then
        M.dropdown = M.dropdown or run(CreateFrame, "Frame", nil, UIParent, "UIDropDownMenuTemplate")
        for _, entry in ipairs(items) do entry.notCheckable = true end
        if M.dropdown and pcall(EasyMenu, items, M.dropdown, M.button, 0, 0, "MENU") then return end
    end
    fallbackMenu(items)
end
function M.addVisibilityControl(parent)
    if M.visibility then return end
    M.visibility = run(CreateFrame, "CheckButton", nil, parent, "UICheckButtonTemplate")
    call(M.visibility, "SetSize", 24, 24)
    call(M.visibility, "SetPoint", "BOTTOMLEFT", 24, 12)
    local label = call(M.visibility, "CreateFontString", nil, "OVERLAY", "GameFontNormalSmall")
    call(label, "SetPoint", "LEFT", M.visibility, "RIGHT", 2, 0)
    call(label, "SetText", "Show minimap button")
    call(M.visibility, "SetChecked", not M.hidden())
    call(M.visibility, "SetScript", "OnClick", function() M.setHidden(not M.hidden()) end)
end
function M.initialize()
    if not Minimap then return end
    if M.button then M.position(); M.setHidden(M.hidden()); return end
    M.button = run(CreateFrame, "Button", "SimforeverProbeMinimapButton", Minimap)
    if not M.button then return end
    local button = M.button
    -- The usual minimap button layout: the tracking border's ring sits in the top-left of its
    -- texture, so the border is anchored at the button's top-left and the icon placed inside the ring.
    call(button, "SetSize", 31, 31)
    call(button, "SetFrameStrata", "MEDIUM")
    call(button, "SetFrameLevel", 8)
    call(button, "EnableMouse", true)
    call(button, "RegisterForClicks", "LeftButtonUp", "RightButtonUp")
    call(button, "RegisterForDrag", "LeftButton")
    local icon = call(button, "CreateTexture", nil, "ARTWORK")
    call(icon, "SetSize", 18, 18)
    call(icon, "SetPoint", "TOPLEFT", 7, -6)
    -- The site's own mark, shipped beside the code (Icon.tga).
    call(icon, "SetTexture", "Interface\\AddOns\\SimforeverProbe\\Icon")
    call(icon, "SetTexCoord", 0.1, 0.9, 0.1, 0.9)
    -- A round mask where the client has one, so the square icon's corners stay inside the ring.
    call(icon, "SetMask", "Interface\\CharacterFrame\\TempPortraitAlphaMask")
    local border = call(button, "CreateTexture", nil, "OVERLAY")
    call(border, "SetSize", 53, 53)
    call(border, "SetPoint", "TOPLEFT")
    call(border, "SetTexture", "Interface\\Minimap\\MiniMap-TrackingBorder")
    local background = call(button, "CreateTexture", nil, "BACKGROUND")
    call(background, "SetSize", 20, 20)
    call(background, "SetPoint", "TOPLEFT", 7, -5)
    call(background, "SetTexture", "Interface\\Minimap\\UI-Minimap-Background")
    call(button, "SetHighlightTexture", "Interface\\Minimap\\UI-Minimap-ZoomButton-Highlight")
    call(button, "SetScript", "OnClick", function(_, mouse)
        if M.dragged then M.dragged = false; return end
        if mouse == "RightButton" then M.openMenu() else call(M.menu, "Hide"); toggleBuilds() end
    end)
    call(button, "SetScript", "OnDragStart", function()
        M.dragged = true; call(GameTooltip, "Hide"); call(button, "SetScript", "OnUpdate", drag)
    end)
    call(button, "SetScript", "OnDragStop", function() drag(); call(button, "SetScript", "OnUpdate", nil) end)
    call(button, "SetScript", "OnMouseDown", function() M.dragged = false end)
    call(button, "SetScript", "OnEnter", function()
        call(GameTooltip, "SetOwner", button, "ANCHOR_LEFT")
        call(GameTooltip, "SetText", "Simforever Probe")
        call(GameTooltip, "AddLine", "Left-click: saved builds and achievements", 1, 1, 1)
        call(GameTooltip, "AddLine", "Right-click: menu. Drag to move.", 1, 1, 1)
        call(GameTooltip, "Show")
    end)
    call(button, "SetScript", "OnLeave", function() call(GameTooltip, "Hide") end)
    M.position(); M.setHidden(M.hidden())
end
-- These clients can refuse events or omit Minimap until login.
local frame = run(CreateFrame, "Frame")
call(frame, "RegisterEvent", "PLAYER_LOGIN")
call(frame, "SetScript", "OnEvent", function() run(M.initialize) end)
run(ns.onReady, function() run(M.initialize) end)
