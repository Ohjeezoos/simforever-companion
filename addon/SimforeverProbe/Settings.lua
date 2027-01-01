local _, ns = ...
local S = ns.style
local run, call = S.run, S.call
local UI = { checks = {} }
ns.settings = UI

local function command(key, text)
    run(type(SlashCmdList) == "table" and SlashCmdList[key], text)
end
local options = {
    { key = "borders", group = "World map", y = 96, label = "Unexplored sub-zone borders",
      desc = "Mark the sub-zones the Explorer challenge still asks for.",
      get = function() return ns.borders and run(ns.borders.shown) == true end,
      set = function(on) if ns.borders then run(ns.borders.setShown, on) end end },
    { key = "questXP", group = "Experience bar", y = 200, label = "Experience from completed quests",
      desc = "Show in gold what you would gain by turning in every completed quest.",
      get = function() return ns.questXP and run(ns.questXP.shown) == true end,
      set = function(on) if ns.questXP then run(ns.questXP.setShown, on) end end },
    { key = "recording", group = "Recording", y = 304, label = "Combat recording",
      desc = "Record available combat and character data while you play.",
      get = function() return ns.db and ns.db.recording ~= false end,
      set = function(on) command("SIMFOREVER", on and "on" or "off") end },
    { key = "items", y = 364, label = "Item collection",
      desc = "Collect item details while you are out of combat.",
      get = function() return not (ns.db and ns.db.itemLevelsRun and ns.db.itemLevelsRun.stopped == "paused by hand") end,
      set = function(on) command("SIMFOREVER_ITEMS", on and "" or "stop") end },
    { key = "screenshots", y = 424, label = "Kill screenshots",
      desc = "Take a screenshot after a world PvP kill for your kill page.",
      get = function() return run(ns.killScreenshots) == true end,
      set = function(on) command("SIMFOREVER", on and "screenshots on" or "screenshots off") end },
    { key = "minimap", group = "Minimap", y = 528, label = "Show the minimap button",
      desc = "Open saved builds and the menu beside the minimap.",
      get = function() return ns.minimap and not run(ns.minimap.hidden) end,
      set = function(on) if ns.minimap then run(ns.minimap.setHidden, not on) end end },
}
function UI.refresh()
    for _, opt in ipairs(options) do call(UI.checks[opt.key], "SetChecked", run(opt.get) == true) end
end
local function build()
    UI.frame = S.window("SimforeverSettingsWindow", "Simforever settings", 600, 658)
    local f = UI.frame
    if not f then return end
    for _, opt in ipairs(options) do
        if opt.group then
            local heading = S.label(f, 24, -opt.y + 30, 552)
            call(heading, "SetText", opt.group)
        end
        local b = run(CreateFrame, "CheckButton", nil, f, "UICheckButtonTemplate")
        UI.checks[opt.key] = b
        call(b, "SetSize", 26, 26)
        call(b, "SetPoint", "TOPLEFT", 24, -opt.y)
        local label = S.label(f, 58, -opt.y - 3, 514, "GameFontHighlight")
        call(label, "SetText", opt.label)
        local desc = S.label(f, 58, -opt.y - 25, 514, "GameFontHighlight")
        call(desc, "SetTextColor", 0.8, 0.77, 0.7)
        call(desc, "SetText", opt.desc)
        call(b, "SetScript", "OnClick", function()
            run(opt.set, not (run(opt.get) == true))
            UI.refresh()
        end)
    end
    f.export = S.button(f, "Export recordings", 156, -24, -610, function() command("SIMFOREVER", "export") end)
    call(f, "SetScript", "OnShow", UI.refresh)
end
function UI.open()
    if not UI.frame then build() end
    UI.refresh()
    call(UI.frame, "Show")
    call(UI.frame, "Raise")
end

-- The game's options point at the same window and never own another setting.
function UI.register()
    if UI.category or type(Settings) ~= "table" then return end
    if type(Settings.RegisterCanvasLayoutCategory) ~= "function" or type(Settings.RegisterAddOnCategory) ~= "function" then return end
    if run(InCombatLockdown) then return end
    UI.panel = UI.panel or run(CreateFrame, "Frame", nil, UIParent)
    if not UI.panel then return end
    if not UI.panel.open then
        UI.panel.open = S.button(UI.panel, "Open Simforever settings", 220, -24, -24, UI.open)
    end
    local category = run(Settings.RegisterCanvasLayoutCategory, UI.panel, "Simforever")
    if type(category) ~= "table" then return end
    local ok = pcall(Settings.RegisterAddOnCategory, category)
    if ok then UI.category = category end
end
local frame = run(CreateFrame, "Frame")
call(frame, "RegisterEvent", "PLAYER_LOGIN")
call(frame, "RegisterEvent", "PLAYER_REGEN_ENABLED")
call(frame, "SetScript", "OnEvent", UI.register)
run(ns.onReady, UI.register)
