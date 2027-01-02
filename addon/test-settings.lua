local root = ... or ""
local client = assert(loadfile(root .. "test-frames.lua"))()
local function setup(saved, api, combat, plain)
    local env = client(plain)
    env.combat = combat == true
    env.SimforeverProbeSettings = saved or false
    env.Settings = api or false
    local ns = { db = { recording = true, items = {}, ratings = {}, character = {}, snapshots = {} },
        itemIDs = { 101 }, blocked = {}, VERSION = "test",
        now = function() return 100 end, build = function() return {} end,
        onReady = function(fn) fn() end, flushForbidden = function() end,
        log = function(msg) env.messages[#env.messages + 1] = msg end }
    local function load(name) assert(loadfile(root .. "SimforeverProbe/" .. name, "t", env))("SimforeverProbe", ns) end
    load("Secret.lua")
    for _, file in ipairs({ "Items.lua", "Kills.lua", "Style.lua", "AchievementUI.lua", "Export.lua",
        "BuildData.lua", "Builds.lua", "Minimap.lua", "Borders.lua", "QuestXP.lua", "Settings.lua" }) do load(file) end
    return ns, env, load
end
local ns, env = setup(nil)
assert(not ns.borders.shown(), "borders must start off")
ns.settings.open()
local f, checks = assert(ns.settings.frame), ns.settings.checks
assert(f:IsShown() and checks.borders.checked == false)
assert(checks.recording.checked and checks.items.checked and checks.minimap.checked and not checks.screenshots.checked)
local function click(key) checks[key].scripts.OnClick(checks[key]) end
click("borders")
assert(ns.borders.shown() and env.SimforeverProbeSettings.zoneBorders == true and checks.borders.checked)
ns.borders.toggle()
assert(not checks.borders.checked, "map toggle and settings must agree")
local commands = {}
for _, key in ipairs({ "SIMFOREVER", "SIMFOREVER_ITEMS" }) do
    local command = env.SlashCmdList[key]
    env.SlashCmdList[key] = function(msg) commands[#commands + 1] = key .. ":" .. msg; command(msg) end
end
click("recording")
assert(ns.db.recording == false and checks.recording.checked == false and commands[#commands] == "SIMFOREVER:off")
env.SlashCmdList.SIMFOREVER("on")
assert(checks.recording.checked, "slash change must update the open window")
f:Hide(); ns.settings.open()
assert(checks.recording.checked, "recording slash command did not refresh on open")
click("items")
assert(ns.db.itemLevelsRun.stopped == "paused by hand" and not checks.items.checked and commands[#commands] == "SIMFOREVER_ITEMS:stop")
click("items")
assert(ns.db.itemLevelsRun.stopped ~= "paused by hand" and checks.items.checked and commands[#commands] == "SIMFOREVER_ITEMS:")
env.SlashCmdList.SIMFOREVER_ITEMS("stop")
assert(not checks.items.checked)
click("screenshots")
assert(ns.killScreenshots() and checks.screenshots.checked and commands[#commands] == "SIMFOREVER:screenshots on")
env.SlashCmdList.SIMFOREVER("screenshots off")
assert(not checks.screenshots.checked)
click("minimap")
assert(ns.minimap.hidden() and not ns.minimap.button:IsShown() and not checks.minimap.checked)
env.SlashCmdList.SIMFOREVER("")
assert(table.concat(env.messages, "\n"):find("/sfp settings opens Settings.", 1, true))
click("minimap")
assert(not ns.minimap.hidden() and ns.minimap.button:IsShown() and checks.minimap.checked)
ns.minimap.setHidden(true); assert(not checks.minimap.checked)
ns.minimap.setHidden(false); assert(checks.minimap.checked)
for _, cmd in ipairs({ "settings", "config" }) do
    f:Hide(); env.SlashCmdList.SIMFOREVER(cmd); assert(f:IsShown(), cmd)
end
f:Hide(); ns.builds.toggle()
local builds = env.SimforeverBuildsWindow
-- The pages take each other's place, wherever the window was dragged to.
builds.left, builds.top = 120, 700
builds.tabs.settings.scripts.OnClick()
assert(f:IsShown() and not builds:IsShown(), "saved builds settings tab")
assert(#f.points == 1 and f.points[1][4] == 120 and f.points[1][5] == 700, "settings must open where builds was")
assert(f.tabs.settings.on:IsShown() and not f.tabs.builds.on:IsShown() and builds.tabs.builds.on:IsShown())
f.tabs.settings.scripts.OnClick()
assert(f:IsShown(), "the open page's own tab keeps it open")
f.tabs.builds.scripts.OnClick()
assert(builds:IsShown() and not f:IsShown(), "settings builds tab")
ns.ACHIEVEMENTS = {}
ns.achievements = { scan = function() end, points = function() return 0 end, store = function() return { done = {} } end }
ns.achievementUI.toggle()
f:Hide(); ns.achievementUI.frame.settings.scripts.OnClick()
assert(f:IsShown(), "achievement settings entry")
f:Hide(); ns.minimap.openMenu()
assert(#ns.minimap.menuRows == 5 and env.SimforeverMenu:IsShown())
ns.minimap.menuRows[3].scripts.OnClick()
assert(f:IsShown(), "minimap settings entry")
f.export.scripts.OnClick()
assert(commands[#commands] == "SIMFOREVER:export" and env.SimforeverProbeExport:IsShown())
-- Registration is optional, guarded and postponed during combat.
local count = 0
local api = { RegisterCanvasLayoutCategory = function(panel, name)
    assert(name == "Simforever"); return { panel = panel }
end, RegisterAddOnCategory = function() count = count + 1 end }
local kept, withAPI = setup({ zoneBorders = true, killScreenshots = true, minimap = { hidden = true, angle = 72 } }, api, true)
assert(count == 0)
kept.settings.open()
assert(kept.settings.checks.borders.checked and kept.settings.checks.screenshots.checked and not kept.settings.checks.minimap.checked)
withAPI.combat = false; withAPI.fire("PLAYER_REGEN_ENABLED"); withAPI.fire("PLAYER_LOGIN")
assert(count == 1)
kept.settings.frame:Hide(); kept.settings.panel.open.scripts.OnClick()
assert(kept.settings.frame:IsShown() and withAPI.SimforeverProbeSettings.minimap.angle == 72)
local disabled = setup({ zoneBorders = false, killScreenshots = false, minimap = { hidden = false } })
disabled.settings.open()
assert(not disabled.settings.checks.borders.checked and not disabled.settings.checks.screenshots.checked and disabled.settings.checks.minimap.checked)
for _, broken in ipairs({ {}, { RegisterCanvasLayoutCategory = function() error("absent") end, RegisterAddOnCategory = function() end },
    { RegisterCanvasLayoutCategory = function() return {} end, RegisterAddOnCategory = function() error("refused") end } }) do
    local safe = setup(nil, broken)
    safe.settings.register(); safe.settings.open(); assert(safe.settings.frame:IsShown())
end
-- Settings remain plain frames in combat. Export and reload wait.
local fighting, fight = setup(nil, api, true)
fighting.settings.open(); fighting.builds.toggle()
fight.SimforeverBuildsWindow.reload.scripts.OnClick()
assert(fight.reloads == 0)
fighting.minimap.openMenu(); assert(fighting.minimap.menu:IsShown())
fighting.settings.checks.items.scripts.OnClick()
fighting.settings.checks.recording.scripts.OnClick()
fighting.settings.frame.export.scripts.OnClick()
assert(not fight.SimforeverProbeExport)
fight.combat = false; fight.fire("PLAYER_REGEN_ENABLED")
assert(fight.SimforeverProbeExport:IsShown())
-- Missing frame methods and refused creation never escape Settings.
local safe, missing = setup(nil)
missing.CreateFrame = function() error("unavailable") end
safe.settings.open()
assert(not safe.settings.frame)
missing.CreateFrame = function() return {} end
safe.settings.open(); safe.settings.refresh()
-- A client without the game's newer frames and art keeps a working plain look.
local old, before = setup(nil, nil, nil, true)
old.settings.open(); old.builds.toggle(); old.minimap.openMenu()
assert(before.SimforeverBuildsWindow:IsShown() and before.SimforeverBuildsWindow.title.text == "Saved builds")
before.SimforeverBuildsWindow.tabs.settings.scripts.OnClick()
assert(old.settings.frame:IsShown() and old.settings.frame.title.text == "Simforever settings")
old.settings.checks.borders.scripts.OnClick()
assert(old.settings.checks.borders.checked and old.minimap.menu:IsShown())
old.settings.frame.close.scripts.OnClick(); assert(not old.settings.frame:IsShown())
print("ok: settings state, page tabs, plain clients, opt-in borders, slash parity, every entry point, optional APIs, combat, hidden minimap and unavailable frames")
