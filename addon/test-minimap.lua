-- Synthetic frames exercise the launcher and the real saved-builds window.
local root = ... or ""
local keys = { "CreateFrame", "Minimap", "GetCursorPosition", "MenuUtil", "EasyMenu", "GameTooltip",
    "SimforeverProbeSettings", "SimforeverBuildData", "SlashCmdList", "UISpecialFrames" }
local original = {}
for _, key in ipairs(keys) do original[key] = _G[key] end
local frames = {}
local function widget(kind, name, parent, template)
    local w = { kind = kind, name = name, parent = parent, template = template, scripts = {}, textures = {}, shown = true }
    for _, method in ipairs({ "SetFrameStrata", "SetMovable", "EnableMouse", "RegisterForClicks", "RegisterForDrag",
        "SetHighlightTexture", "SetJustifyH", "SetScrollChild", "SetClampedToScreen", "SetBackdrop", "SetHeight", "SetWidth", "SetColorTexture",
        "SetAllPoints", "SetTexCoord", "SetTextColor", "SetJustifyV" }) do
        w[method] = function() end
    end
    function w:SetSize(width, height) self.width, self.height = width, height end
    function w:SetPoint(...) self.point = { ... } end
    function w:ClearAllPoints() self.point = nil end
    function w:Show() self.shown = true end
    function w:Hide() self.shown = false end
    function w:IsShown() return self.shown end
    function w:SetShown(value) self.shown = value and true or false end
    function w:SetText(value) self.text = value end
    function w:SetChecked(value) self.checked = value end
    function w:SetTexture(value) self.texture = value end
    function w:SetOwner(value) self.owner = value end
    function w:AddLine(value) self.lines = self.lines or {}; self.lines[#self.lines + 1] = value end
    function w:SetScript(key, fn) self.scripts[key] = fn end
    function w:CreateTexture() local t = widget(); self.textures[#self.textures + 1] = t; return t end
    function w:CreateFontString() return widget() end
    function w:RegisterEvent(event) self.event = event end
    return w
end
CreateFrame = function(...) local w = widget(...); frames[#frames + 1] = w; return w end
Minimap = { GetWidth = function() return 140 end, GetCenter = function() return 100, 100 end,
    GetEffectiveScale = function() return 2 end }
GameTooltip, UISpecialFrames = widget(), {}
MenuUtil, EasyMenu = nil, nil
SimforeverProbeSettings = { killShots = { enabled = true } }
SimforeverBuildData = { version = 1, builds = {}, items = {} }
SlashCmdList = {}
local ns = { db = { recording = true }, listen = function() end, onReady = function(fn) fn() end }
SlashCmdList.SIMFOREVER = function(command) ns.db.recording = command ~= "off" end
local itemCommand
SlashCmdList.SIMFOREVER_ITEMS = function(command) itemCommand = command end
assert(loadfile(root .. "SimforeverProbe/Style.lua"))("SimforeverProbe", ns)
assert(loadfile(root .. "SimforeverProbe/Builds.lua"))("SimforeverProbe", ns)
assert(loadfile(root .. "SimforeverProbe/Minimap.lua"))("SimforeverProbe", ns)
local launcher = ns.minimap
local button = assert(launcher.button, "minimap launcher was not created")
assert(button.width == 31 and button.height == 31 and button.parent == Minimap)
assert(button.textures[1].width == 18 and button.textures[1].height == 18)
assert(button.textures[1].point[1] == "TOPLEFT" and button.textures[2].point[1] == "TOPLEFT")
assert(button.textures[2].width == 53 and button.textures[3].texture == "Interface\\Minimap\\UI-Minimap-Background")
assert(button.textures[1].texture == "Interface\\AddOns\\SimforeverProbe\\Icon")
assert(button.textures[2].texture == "Interface\\Minimap\\MiniMap-TrackingBorder")
launcher.initialize()
local count = 0
for _, frame in ipairs(frames) do if frame.name == "SimforeverProbeMinimapButton" then count = count + 1 end end
assert(count == 1, "login created a duplicate button")
button.scripts.OnEnter()
assert(GameTooltip.text == "Simforever Probe" and GameTooltip.lines[1] == "Left-click: saved builds and achievements")
button.scripts.OnLeave()
assert(not GameTooltip:IsShown())
button.scripts.OnClick(button, "LeftButton")
local window, close
for _, frame in ipairs(frames) do
    if frame.name == "SimforeverBuildsWindow" then window = frame end
    if frame.template == "UIPanelCloseButton" then close = frame end
end
assert(window and window:IsShown(), "left click did not open saved builds")
button.scripts.OnClick(button, "LeftButton")
assert(not window:IsShown(), "left click did not close saved builds")
button.scripts.OnClick(button, "LeftButton")
assert(close and close.parent == window)
close.scripts.OnClick()
assert(not window:IsShown(), "window close button did not close it")
-- Cursor positions are physical pixels; the minimap uses scaled UI coordinates.
GetCursorPosition = function() return 200, 400 end
button.scripts.OnDragStart()
button.scripts.OnUpdate()
button.scripts.OnDragStop()
assert(math.abs(SimforeverProbeSettings.minimap.angle - 90) < 0.001)
assert(math.abs(button.point[4]) < 0.001 and math.abs(button.point[5] - 78) < 0.001)
button.scripts.OnClick(button, "LeftButton")
assert(not window:IsShown(), "finishing a drag also opened the window")
assert(button.scripts.OnUpdate == nil, "drag kept sampling after release")
local position = button.point
local reload = { onReady = function(fn) fn() end }
assert(loadfile(root .. "SimforeverProbe/Minimap.lua"))("SimforeverProbe", reload)
assert(math.abs(reload.minimap.button.point[4] - position[4]) < 0.001 and
    math.abs(reload.minimap.button.point[5] - position[5]) < 0.001, "saved angle was not restored")
assert(SimforeverProbeSettings.killShots.enabled, "minimap preferences replaced other settings")
-- With no client menu API, every choice remains a normal clickable button.
button.scripts.OnClick(button, "RightButton")
assert(launcher.menu and launcher.menu:IsShown())
assert(launcher.menuRows[1].label.text == "Saved builds" and launcher.menuRows[2].label.text == "Achievements")
launcher.menuRows[1].scripts.OnClick()
assert(window:IsShown() and not launcher.menu:IsShown())
local settingsOpened = 0
ns.settings = { open = function() settingsOpened = settingsOpened + 1 end }
launcher.openMenu()
assert(#launcher.menuRows == 3 and launcher.menuRows[3].label.text == "Settings")
launcher.menuRows[3].scripts.OnClick()
assert(settingsOpened == 1, "settings menu entry is missing")
launcher.setHidden(true)
assert(launcher.hidden() and not button:IsShown())
launcher.setHidden(false)
assert(not launcher.hidden() and button:IsShown(), "button could not be restored")
-- Broken menu implementations must also fall back without escaping an error.
MenuUtil = { CreateContextMenu = function() error("unsupported menu") end }
EasyMenu = function() error("unsupported dropdown") end
launcher.openMenu()
assert(launcher.menu:IsShown())
launcher.menuRows[#launcher.menuRows].scripts.OnClick()
MenuUtil.CreateContextMenu = function(_, build) build(nil, {}) end
launcher.openMenu()
assert(launcher.menu:IsShown(), "missing menu description API did not fall back")
launcher.menuRows[#launcher.menuRows].scripts.OnClick()
local modern
MenuUtil.CreateContextMenu = function(_, build) modern = {}; build(nil, { CreateButton = function(_, text) modern[#modern + 1] = text end }) end
launcher.openMenu()
assert(modern[1] == "Saved builds")
MenuUtil = nil
local legacy
EasyMenu = function(items) legacy = items end
launcher.openMenu()
assert(legacy[1].text == "Saved builds")
-- Missing or refused APIs never abort addon loading or a drag callback.
GetCursorPosition = nil
button.scripts.OnDragStart(); button.scripts.OnUpdate(); button.scripts.OnDragStop()
GameTooltip = nil
button.scripts.OnEnter(); button.scripts.OnLeave()
GetCursorPosition = function() error("unavailable cursor") end
button.scripts.OnDragStart(); button.scripts.OnUpdate(); button.scripts.OnDragStop()
launcher.setHidden(true)
local hiddenReload = { onReady = function(fn) fn() end }
assert(loadfile(root .. "SimforeverProbe/Minimap.lua"))("SimforeverProbe", hiddenReload)
assert(not hiddenReload.minimap.button:IsShown(), "hidden preference did not survive reload")
Minimap = nil
assert(loadfile(root .. "SimforeverProbe/Minimap.lua"))("SimforeverProbe", { onReady = function(fn) fn() end })
Minimap = {}
GetCursorPosition = function() return 100, 100 end
button.scripts.OnDragStart(); button.scripts.OnUpdate(); button.scripts.OnDragStop()
CreateFrame = function() error("unavailable frame") end
assert(loadfile(root .. "SimforeverProbe/Minimap.lua"))("SimforeverProbe", { onReady = function(fn) fn() end })
CreateFrame = function() return {} end
assert(loadfile(root .. "SimforeverProbe/Minimap.lua"))("SimforeverProbe", { onReady = function(fn) fn() end })
for _, key in ipairs(keys) do _G[key] = original[key] end
print("ok: minimap button, real window toggle/close, saved drag angle, menus, hidden preference and unavailable client APIs")
