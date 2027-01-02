local _, ns = ...
local S = ns.style
local run, call = S.run, S.call
local UI = { checks = {} }
ns.settings = UI

local function command(key, text)
    run(type(SlashCmdList) == "table" and SlashCmdList[key], text)
end
local options = {
    { key = "borders", group = "World map", label = "Unexplored sub-zone borders",
      desc = "Mark the sub-zones the Explorer challenge still asks for.",
      get = function() return ns.borders and run(ns.borders.shown) == true end,
      set = function(on) if ns.borders then run(ns.borders.setShown, on) end end },
    { key = "questXP", group = "Experience bar", label = "Experience from completed quests",
      desc = "Show in gold what you would gain by turning in every completed quest.",
      get = function() return ns.questXP and run(ns.questXP.shown) == true end,
      set = function(on) if ns.questXP then run(ns.questXP.setShown, on) end end },
    { key = "recording", group = "Recording", label = "Combat recording",
      desc = "Record available combat and character data while you play.",
      get = function() return ns.db and ns.db.recording ~= false end,
      set = function(on) command("SIMFOREVER", on and "on" or "off") end },
    { key = "items", label = "Item collection",
      desc = "Collect item details while you are out of combat.",
      get = function() return not (ns.db and ns.db.itemLevelsRun and ns.db.itemLevelsRun.stopped == "paused by hand") end,
      set = function(on) command("SIMFOREVER_ITEMS", on and "" or "stop") end },
    { key = "screenshots", label = "Kill screenshots",
      desc = "Take a screenshot after a world PvP kill for your kill page.",
      get = function() return run(ns.killScreenshots) == true end,
      set = function(on) command("SIMFOREVER", on and "screenshots on" or "screenshots off") end },
    { key = "minimap", group = "Minimap", label = "Show the minimap button",
      desc = "Open saved builds and the menu beside the minimap.",
      get = function() return ns.minimap and not run(ns.minimap.hidden) end,
      set = function(on) if ns.minimap then run(ns.minimap.setHidden, not on) end end },
}
function UI.refresh()
    for _, opt in ipairs(options) do call(UI.checks[opt.key], "SetChecked", run(opt.get) == true) end
end
local function row(f, opt, y)
    -- The whole line answers to the mouse, as in the game's options.
    local line = run(CreateFrame, "Button", nil, f)
    call(line, "SetPoint", "TOPLEFT", 36, y)
    call(line, "SetSize", 768, 34)
    S.fill(S.block(line, "HIGHLIGHT", 1, 1, 1, 0.07))
    local label = S.label(line, 22, -9, 260)
    call(label, "SetText", opt.label)
    local minimal = S.template("MinimalCheckboxTemplate")
    local b = run(CreateFrame, "CheckButton", nil, line, minimal and "MinimalCheckboxTemplate" or "UICheckButtonTemplate")
    UI.checks[opt.key] = b
    call(b, "SetSize", minimal and 30 or 26, minimal and 29 or 26)
    call(b, "SetPoint", "LEFT", 286, 0)
    local desc = S.label(line, 330, -9, 430, "GameFontHighlightSmall")
    call(desc, "SetTextColor", 0.8, 0.77, 0.7)
    call(desc, "SetText", opt.desc)
    local function toggle()
        local on = not (run(opt.get) == true)
        S.sound(on and "IG_MAINMENU_OPTION_CHECKBOX_ON" or "IG_MAINMENU_OPTION_CHECKBOX_OFF")
        run(opt.set, on)
        UI.refresh()
    end
    call(b, "SetScript", "OnClick", toggle)
    call(line, "SetScript", "OnClick", toggle)
end
local function build()
    UI.frame = S.window("SimforeverSettingsWindow", "Simforever settings", 840, 640, "settings")
    local f = UI.frame
    if not f then return end
    local y = -74
    for i, opt in ipairs(options) do
        if opt.group then
            if i > 1 then y = y - 16 end
            local heading = S.label(f, 44, y, 700, "GameFontHighlightLarge")
            call(heading, "SetHeight", 20)
            call(heading, "SetText", opt.group)
            local line = S.art(f, "ARTWORK", "Options_HorizontalDivider", 1, 0.82, 0, 0.3)
            call(line, "SetSize", 760, 1)
            call(line, "SetPoint", "TOPLEFT", 40, y - 28)
            y = y - 36
        end
        row(f, opt, y)
        y = y - 34
    end
    f.export = S.button(f, "Export recordings", 156, -24, -600, function() command("SIMFOREVER", "export") end)
    call(f, "HookScript", "OnShow", UI.refresh)
end
function UI.open()
    if not UI.frame then build() end
    UI.refresh()
    if UI.frame then S.front("settings") end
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
