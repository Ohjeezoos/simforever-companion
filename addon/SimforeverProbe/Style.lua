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
function S.window(name, title, width, height)
    local f = S.run(CreateFrame, "Frame", name, UIParent, BackdropTemplateMixin and "BackdropTemplate" or nil)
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
    S.panel(f)
    f.title = S.label(f, 24, -20, width - 72, "GameFontNormalLarge")
    call(f.title, "SetHeight", 20)
    call(f.title, "SetText", title)
    local line = S.block(f, "ARTWORK", 1, 0.82, 0, 0.25)
    call(line, "SetSize", width - 48, 1)
    call(line, "SetPoint", "TOPLEFT", 24, -52)
    f.close = S.run(CreateFrame, "Button", nil, f, "UIPanelCloseButton")
    call(f.close, "SetPoint", "TOPRIGHT", -6, -12)
    call(f.close, "SetScript", "OnClick", function() call(f, "Hide") end)
    if type(UISpecialFrames) == "table" then UISpecialFrames[#UISpecialFrames + 1] = name end
    return f
end
