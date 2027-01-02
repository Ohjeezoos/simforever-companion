-- Synthetic frames only. Also used by the offline preview.
-- "plain" is a client with none of the game's newer templates or art.
local function client(plain)
    local env = setmetatable({}, { __index = _G })
    env._G = env
    env.frames, env.messages, env.events, env.timers = {}, {}, {}, {}
    env.SlashCmdList, env.UISpecialFrames = {}, {}
    env.Settings, env.MenuUtil, env.EasyMenu = false, false, false
    env.SimforeverProbeSettings, env.SimforeverBuildBank = false, false
    env.WorldMapFrame, env.hooksecurefunc, env.GameTooltip = false, false, false
    env.combat, env.reloads = false, 0
    local modern = {}
    for _, name in ipairs({ "PortraitFrameTemplate", "DialogBorderTemplate", "DialogHeaderTemplate",
        "MainMenuFrameButtonTemplate", "MinimalCheckboxTemplate", "ScrollFrameTemplate" }) do modern[name] = true end
    if not plain then
        env.C_XMLUtil = { GetTemplateInfo = function(name) return modern[name] and {} or nil end }
        env.C_Texture = { GetAtlasInfo = function(name) return { name = name } end }
    end
    local function widget(kind, name, parent, template, layer)
        assert(not template or not template:find("Secure"), "protected template")
        assert(not plain or not modern[template], "a template this client does not have")
        local w = { kind = kind, frameName = name, parent = parent, template = template,
            layer = layer, children = {}, scripts = {}, points = {}, shown = true }
        env.frames[#env.frames + 1] = w
        if parent then parent.children[#parent.children + 1] = w end
        if name then env[name] = w end
        function w:SetSize(a, b) self.width, self.height = a, b end
        function w:SetWidth(a) self.width = a end
        function w:SetHeight(a) self.height = a end
        function w:GetWidth() return self.width end
        function w:GetHeight() return self.height end
        function w:GetSize() return self.width, self.height end
        function w:SetPoint(...) self.points[#self.points + 1] = { ... } end
        function w:ClearAllPoints() self.points = {} end
        function w:SetAllPoints(to) self.allPoints = to or self.parent end
        function w:SetText(value) self.text = tostring(value) end
        function w:SetTexture(value) self.texture = value end
        function w:SetAtlas(value) assert(not plain, "no such art"); self.atlas = value end
        function w:GetLeft() return self.left end
        function w:GetTop() return self.top end
        function w:SetTexCoord(...) self.texCoord = { ... } end
        function w:SetColorTexture(...) self.color = { ... } end
        function w:SetTextColor(...) self.textColor = { ... } end
        function w:SetVertexColor(...) self.vertexColor = { ... } end
        function w:SetHighlightTexture(value) self.highlight = value end
        function w:SetJustifyH(value) self.justifyH = value end
        function w:SetJustifyV(value) self.justifyV = value end
        function w:SetWordWrap(value) self.wrap = value end
        function w:SetNonSpaceWrap(value) self.nonSpaceWrap = value end
        function w:SetFontObject(value) self.font = value end
        function w:SetBackdrop(value) self.backdrop = value end
        function w:SetBackdropColor(...) self.backdropColor = { ... } end
        function w:SetBackdropBorderColor(...) self.borderColor = { ... } end
        function w:SetChecked(value) self.checked = value end
        function w:GetChecked() return self.checked end
        function w:SetScript(name, fn) self.scripts[name] = fn end
        function w:Show()
            local was = self.shown
            self.shown = true
            if not was and self.scripts.OnShow then self.scripts.OnShow(self) end
        end
        function w:Hide() self.shown = false end
        function w:IsShown() return self.shown end
        function w:SetShown(value) if value then self:Show() else self:Hide() end end
        function w:RegisterEvent(event)
            env.events[event] = env.events[event] or {}
            env.events[event][#env.events[event] + 1] = self
        end
        function w:UnregisterEvent(event)
            for i = #(env.events[event] or {}), 1, -1 do
                if env.events[event][i] == self then table.remove(env.events[event], i) end
            end
        end
        function w:HookScript(name, fn)
            local was = self.scripts[name]
            self.scripts[name] = function(...) if was then was(...) end fn(...) end
        end
        function w:GetStringWidth() return #(self.text or "") * 6 end
        function w:SetScrollChild(child)
            self.scrollChild = child
            child:SetPoint("TOPLEFT", self, "TOPLEFT")
        end
        function w:CreateTexture(name, layer) return widget("Texture", name, self, nil, layer) end
        function w:CreateFontString(name, layer, font)
            local f = widget("FontString", name, self, nil, layer)
            f.font = font
            return f
        end
        function w:SetMinMaxValues() end
        function w:SetValue() end
        function w:GetEffectiveScale() return 1 end
        function w:GetFrameLevel() return 1 end
        for _, name in ipairs({ "SetFrameStrata", "SetFrameLevel", "SetClampedToScreen", "SetMovable",
            "EnableMouse", "RegisterForDrag", "RegisterForClicks", "StartMoving", "StopMovingOrSizing",
            "SetMask", "SetToplevel", "Raise", "SetPushedTexture", "SetNormalTexture",
            "SetMultiLine", "SetAutoFocus", "HighlightText", "SetFocus", "SetShadowOffset",
            "LockHighlight", "UnlockHighlight", "SetStatusBarTexture", "SetStatusBarColor", "SetBlendMode" }) do w[name] = function() end end
        if template == "UIPanelScrollFrameTemplate" then
            w.ScrollBar = widget("Slider", nil, w)
            w.ScrollBar:SetSize(12, 100)
            w.ScrollBar:SetPoint("TOPLEFT", w, "TOPRIGHT", 4, -16)
        end
        if template == "ScrollFrameTemplate" then
            w.ScrollBar = widget("Slider", nil, w)
            w.ScrollBar:SetSize(8, 100)
            w.ScrollBar:SetPoint("TOPLEFT", w, "TOPRIGHT", 6, 0)
        elseif template == "PortraitFrameTemplate" then
            w.TitleContainer = widget("Frame", nil, w)
            w.TitleContainer:SetPoint("TOPLEFT", 58, -1)
            w.TitleContainer:SetPoint("BOTTOMRIGHT", w, "TOPRIGHT", -24, -21)
            w.TitleContainer.TitleText = w.TitleContainer:CreateFontString(nil, "OVERLAY", "GameFontNormal")
            w.TitleContainer.TitleText:SetAllPoints()
            w.TitleContainer.TitleText:SetJustifyH("CENTER")
            w.PortraitContainer = widget("Frame", nil, w)
            w.PortraitContainer.CircleMask = widget("MaskTexture", nil, w)
            w.PortraitContainer.portrait = w.PortraitContainer:CreateTexture(nil, "OVERLAY")
            w.CloseButton = widget("Button", nil, w, "UIPanelCloseButton")
            w.CloseButton:SetPoint("TOPRIGHT", 0, 3)
        elseif template == "DialogHeaderTemplate" then
            w:SetPoint("TOP", 0, 11)
            function w:Setup(value) self.text = value end
        elseif template == "DialogBorderTemplate" then w:SetAllPoints() end
        return w
    end
    env.CreateFrame = widget
    env.UIParent = widget("Frame", "UIParent")
    env.UIParent:SetSize(1024, 800)
    env.Minimap = widget("Frame", "Minimap", env.UIParent)
    env.Minimap:SetSize(140, 140)
    env.Minimap:SetPoint("TOPRIGHT", -20, -20)
    env.InCombatLockdown = function() return env.combat end
    env.ReloadUI = function() assert(not env.combat); env.reloads = env.reloads + 1 end
    env.C_Timer = { After = function(_, fn) env.timers[#env.timers + 1] = fn end }
    env.UnitGUID = function() return "Fixture-Player" end
    env.GetServerTime = function() return 100 end
    env.GetInventoryItemID = function() end
    env.C_Container = { GetContainerNumSlots = function() return 0 end, GetContainerItemInfo = function() end }
    env.C_Item = { GetItemInfo = function() return "Fixture item", nil, 3, nil, 10 end }
    function env.fire(event)
        for _, f in ipairs(env.events[event] or {}) do
            if f.scripts.OnEvent then f.scripts.OnEvent(f, event) end
        end
    end
    return env
end
return client
