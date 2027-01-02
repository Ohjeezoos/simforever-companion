local _, ns = ...
local S = {}
ns.style = S

function S.run(fn, ...)
    if type(fn) ~= "function" then return end
    local ok, a, b = pcall(fn, ...)
    if ok then return a, b end
end
function S.call(object, method, ...)
    if not object then return end
    return S.run(S.run(function() return object[method] end), object, ...)
end
local call = S.call

function S.label(parent, x, y, width, font)
    local f = call(parent, "CreateFontString", nil, "OVERLAY", font or "GameFontNormal")
    call(f, "SetPoint", "TOPLEFT", x, y)
    call(f, "SetSize", width, 16)
    call(f, "SetJustifyH", "LEFT")
    call(f, "SetWordWrap", false)
    call(f, "SetNonSpaceWrap", false)
    return f
end
function S.block(parent, layer, r, g, b, a)
    local t = call(parent, "CreateTexture", nil, layer)
    call(t, "SetColorTexture", r, g, b, a)
    return t
end
function S.panel(f)
    call(f, "SetBackdrop", { bgFile = "Interface\\DialogFrame\\UI-DialogBox-Background",
        edgeFile = "Interface\\Tooltips\\UI-Tooltip-Border", tile = true, tileSize = 16, edgeSize = 16,
        insets = { left = 4, right = 4, top = 4, bottom = 4 } })
    call(f, "SetBackdropBorderColor", 0.6, 0.48, 0.27, 1)
    local solid = S.block(f, "BACKGROUND", 0.055, 0.045, 0.035, 0.98)
    call(solid, "SetPoint", "TOPLEFT", 4, -4)
    call(solid, "SetPoint", "BOTTOMRIGHT", -4, 4)
end
function S.button(parent, text, width, x, y, fn)
    local b = S.run(CreateFrame, "Button", nil, parent, "UIPanelButtonTemplate")
    call(b, "SetSize", width, 24)
    call(b, "SetPoint", "TOPRIGHT", x, y)
    call(b, "SetText", text)
    call(b, "SetScript", "OnClick", function() S.run(fn) end)
    return b
end
-- The client's own art and frames, where it has them. Everything below keeps a
-- plain look for a client that does not.
function S.template(name)
    return type(C_XMLUtil) == "table" and S.run(C_XMLUtil.GetTemplateInfo, name) ~= nil
end
function S.atlas(texture, name)
    if not texture or type(C_Texture) ~= "table" or S.run(C_Texture.GetAtlasInfo, name) == nil then return false end
    call(texture, "SetAtlas", name)
    return true
end
-- A texture drawn from the client's art, else a flat colour.
function S.art(parent, layer, name, r, g, b, a)
    local t = call(parent, "CreateTexture", nil, layer)
    if not S.atlas(t, name) and r then call(t, "SetColorTexture", r, g, b, a) end
    return t
end
function S.fill(texture, left, top, right, bottom)
    call(texture, "ClearAllPoints")
    call(texture, "SetPoint", "TOPLEFT", left or 0, top or 0)
    call(texture, "SetPoint", "BOTTOMRIGHT", right or 0, bottom or 0)
    return texture
end
function S.sound(key)
    if type(SOUNDKIT) == "table" and SOUNDKIT[key] then S.run(PlaySound, SOUNDKIT[key]) end
end
-- A framed area inside a window, as on the character sheet.
function S.inset(parent, x, y, width, height)
    local f = S.run(CreateFrame, "Frame", nil, parent)
    call(f, "SetPoint", "TOPLEFT", x, y)
    call(f, "SetSize", width, height)
    S.fill(S.block(f, "BACKGROUND", 0, 0, 0, 0.3), 3, -3, -3, 3)
    f.border = S.fill(S.art(f, "BORDER", "common-insideframe"))
    return f
end
-- An engraved plate with a gold title, as over "Primary Attributes".
function S.plate(parent, x, y, width)
    local f = S.run(CreateFrame, "Frame", nil, parent)
    call(f, "SetPoint", "TOPLEFT", x, y)
    call(f, "SetSize", width, 32)
    S.fill(S.art(f, "BACKGROUND", "UI-Character-Info-Title", 1, 0.82, 0, 0.08))
    f.text = S.label(f, 8, -8, width - 16)
    call(f.text, "SetJustifyH", "CENTER")
    return f
end
-- One of a row of tabs over an area, as in the game's options.
function S.tab(parent, x, y, width, fn)
    local b = S.run(CreateFrame, "Button", nil, parent)
    call(b, "SetPoint", "BOTTOMLEFT", parent, "TOPLEFT", x, y)
    call(b, "SetSize", width, 26)
    b.pieces = {}
    for _, on in ipairs({ false, true }) do
        local kind, set = on and "Options_Tab_Active_" or "Options_Tab_", {}
        for i, side in ipairs({ "Left", "Middle", "Right" }) do
            local t = S.art(b, "BACKGROUND", kind .. side, 1, 0.82, 0, on and 0.25 or 0.08)
            call(t, "SetSize", i == 2 and width - 14 or 7, on and 26 or 23)
            call(t, "SetPoint", "BOTTOMLEFT", i == 1 and 0 or i == 2 and 7 or width - 7, 0)
            set[i] = t
        end
        b.pieces[on] = set
    end
    b.label = S.label(b, 4, -7, width - 8, "GameFontNormalSmall")
    call(b.label, "SetJustifyH", "CENTER")
    call(b, "SetScript", "OnClick", function() S.sound("IG_CHARACTER_INFO_TAB"); S.run(fn) end)
    return b
end
function S.pick(b, on)
    for _, t in ipairs(b.pieces[true]) do call(t, "SetShown", on) end
    for _, t in ipairs(b.pieces[false]) do call(t, "SetShown", not on) end
    if on then call(b.label, "SetTextColor", 1, 1, 1) else call(b.label, "SetTextColor", 1, 0.82, 0) end
    b.on = on
end

-- The pages of the Simforever window. Each is its own frame in the same place,
-- with the same tabs down its side.
local pages = {
    { key = "builds", text = "Saved builds", icon = "Interface\\Icons\\INV_Misc_Book_09",
      open = function() if ns.builds then ns.builds.toggle() end end },
    { key = "achievements", text = "Achievements", icon = "Interface\\AchievementFrame\\UI-Achievement-Shields-NoPoints",
      coords = { 0, 0.5, 0, 0.5 }, size = 46,
      open = function()
          local ui = ns.achievementUI
          if ui and not (ui.frame and ui.frame:IsShown()) then ui.toggle() end
      end },
    { key = "settings", text = "Settings", icon = "Interface\\Icons\\INV_Misc_Gear_01",
      open = function() if ns.settings then ns.settings.open() end end },
}
S.pages, S.windows = pages, {}
-- Show one page where the other was.
function S.front(key)
    local f = S.windows[key]
    for other, from in pairs(S.windows) do
        if other ~= key and call(from, "IsShown") then
            local x, y = call(from, "GetLeft"), call(from, "GetTop")
            call(from, "Hide")
            if type(x) == "number" and type(y) == "number" then
                call(f, "ClearAllPoints")
                call(f, "SetPoint", "TOPLEFT", UIParent, "BOTTOMLEFT", x, y)
            end
        end
    end
    call(f, "Show")
    call(f, "Raise")
end
function S.go(from, page)
    if from == page.key then return end
    S.sound("IG_CHARACTER_INFO_TAB")
    S.run(page.open)
    call(S.windows[from], "Hide")
end
local function sideTabs(f, key)
    f.tabs = {}
    for i, page in ipairs(pages) do
        local b = S.run(CreateFrame, "Button", nil, f)
        call(b, "SetSize", 55, 60)
        call(b, "SetPoint", "TOPLEFT", f, "TOPRIGHT", 0, -60 - (i - 1) * 62)
        S.fill(S.art(b, "BACKGROUND", "common-sidetab", 0.055, 0.045, 0.035, 0.98))
        local icon = call(b, "CreateTexture", nil, "ARTWORK")
        call(icon, "SetSize", page.size or 40, page.size or 40)
        call(icon, "SetPoint", "CENTER", -4, 0)
        call(icon, "SetTexture", page.icon)
        local c = page.coords or { 0.07, 0.93, 0.07, 0.93 }
        call(icon, "SetTexCoord", c[1], c[2], c[3], c[4])
        b.on = S.fill(S.art(b, "OVERLAY", "common-sidetab-selected", 1, 0.82, 0, 0.2))
        call(b.on, "SetShown", page.key == key)
        S.fill(S.art(b, "HIGHLIGHT", "common-sidetab-hover", 1, 1, 1, 0.12))
        call(b, "SetScript", "OnClick", function() S.go(key, page) end)
        call(b, "SetScript", "OnEnter", function()
            call(GameTooltip, "SetOwner", b, "ANCHOR_RIGHT", -4, -4)
            call(GameTooltip, "SetText", page.text)
            call(GameTooltip, "Show")
        end)
        call(b, "SetScript", "OnLeave", function() call(GameTooltip, "Hide") end)
        f.tabs[page.key] = b
    end
end
function S.window(name, title, width, height, key)
    local skinned = S.template("PortraitFrameTemplate")
    local f = S.run(CreateFrame, "Frame", name, UIParent, skinned and "PortraitFrameTemplate"
        or BackdropTemplateMixin and "BackdropTemplate" or nil)
    if not f then return end
    call(f, "SetSize", width, height)
    call(f, "SetPoint", "CENTER")
    call(f, "SetFrameStrata", "HIGH")
    call(f, "SetToplevel", true)
    call(f, "SetClampedToScreen", true)
    call(f, "SetMovable", true)
    call(f, "EnableMouse", true)
    call(f, "RegisterForDrag", "LeftButton")
    call(f, "SetScript", "OnDragStart", function() call(f, "StartMoving") end)
    call(f, "SetScript", "OnDragStop", function() call(f, "StopMovingOrSizing") end)
    if skinned then
        f.title = S.run(function() return f.TitleContainer.TitleText end)
        local portrait = S.run(function() return f.PortraitContainer.portrait end)
        call(portrait, "SetTexture", "Interface\\AddOns\\SimforeverProbe\\Icon")
        -- The middle of the ring in the bronze corner, and a little under its rim.
        call(portrait, "ClearAllPoints")
        call(portrait, "SetPoint", "CENTER", f, "TOPLEFT", 25, -22)
        call(portrait, "SetSize", 48, 48)
        call(S.run(function() return f.PortraitContainer.CircleMask end), "SetAllPoints", portrait)
        S.fill(S.art(f, "BORDER", "Legacy-Rewards-Tracker-background"), 3, -21, -3, 3)
        f.close = S.run(function() return f.CloseButton end)
    else
        S.panel(f)
        f.title = S.label(f, 24, -10, width - 72)
        local line = S.block(f, "ARTWORK", 1, 0.82, 0, 0.25)
        call(line, "SetSize", width - 48, 1)
        call(line, "SetPoint", "TOPLEFT", 24, -30)
        f.close = S.run(CreateFrame, "Button", nil, f, "UIPanelCloseButton")
        call(f.close, "SetPoint", "TOPRIGHT", -2, -2)
    end
    call(f.title, "SetText", title)
    call(f.close, "SetScript", "OnClick", function() call(f, "Hide") end)
    if type(UISpecialFrames) == "table" then UISpecialFrames[#UISpecialFrames + 1] = name end
    if key then
        -- Shown by S.front, so a page never flashes in the wrong place.
        call(f, "Hide")
        S.windows[key] = f
        sideTabs(f, key)
    end
    return f
end
