-- A small minimap launcher with no library dependency.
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
    if ns.settings then run(ns.settings.refresh) end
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
local function toggleBuilds() if ns.builds then run(ns.builds.toggle) end end
-- The menu is laid out as the game's own: groups of red buttons under a plate.
local function entries()
    return {
        { text = "Saved builds", func = toggleBuilds },
        { text = "Achievements", func = function() if ns.achievementUI then run(ns.achievementUI.toggle) end end },
        { text = "Settings", func = function() if ns.settings then run(ns.settings.open) end end },
        { text = "Refresh UI", gap = true, func = function() if ns.builds then run(ns.builds.reload) end end },
        { text = "Close", gap = true },
    }
end
local WIDTH, LEFT, TOP, ROW, GAP = 260, 30, 48, 36, 16
local function build()
    local S = ns.style
    if not S then return end
    local border = S.template("DialogBorderTemplate")
    local f = run(CreateFrame, "Frame", "SimforeverMenu", UIParent, not border and BackdropTemplateMixin and "BackdropTemplate" or nil)
    if not f then return end
    M.menu, M.menuRows = f, {}
    call(f, "Hide")
    call(f, "SetFrameStrata", "DIALOG")
    call(f, "SetClampedToScreen", true)
    call(f, "EnableMouse", true)
    if border then
        f.border = run(CreateFrame, "Frame", nil, f, "DialogBorderTemplate")
    else S.panel(f) end
    local header = S.template("DialogHeaderTemplate") and run(CreateFrame, "Frame", nil, f, "DialogHeaderTemplate")
    if header then call(header, "Setup", "Simforever")
    else
        local title = S.label(f, 10, -18, WIDTH - 20, "GameFontNormalLarge")
        call(title, "SetJustifyH", "CENTER"); call(title, "SetText", "Simforever")
    end
    local big = S.template("MainMenuFrameButtonTemplate")
    local y = TOP
    for i, entry in ipairs(entries()) do
        if entry.gap then y = y + GAP end
        local row = run(CreateFrame, "Button", nil, f, big and "MainMenuFrameButtonTemplate" or "UIPanelButtonTemplate")
        M.menuRows[i] = row
        call(row, "SetSize", 200, big and ROW or ROW - 8)
        call(row, "SetPoint", "TOPLEFT", LEFT, -y)
        call(row, "SetText", entry.text)
        call(row, "SetScript", "OnClick", function()
            S.sound("IG_MAINMENU_OPTION"); call(f, "Hide"); run(entry.func)
        end)
        y = y + ROW
    end
    call(f, "SetSize", WIDTH, y + 34)
    if type(UISpecialFrames) == "table" then UISpecialFrames[#UISpecialFrames + 1] = "SimforeverMenu" end
end
function M.openMenu()
    call(GameTooltip, "Hide")
    if call(M.menu, "IsShown") then call(M.menu, "Hide"); return end
    if not M.menu then build() end
    if not M.menu then return end
    call(M.menu, "ClearAllPoints")
    call(M.menu, "SetPoint", "TOPRIGHT", M.button, "BOTTOMLEFT")
    ns.style.sound("IG_MAINMENU_OPEN")
    call(M.menu, "Show")
    call(M.menu, "Raise")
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
