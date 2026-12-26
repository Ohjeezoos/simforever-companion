local ADDON, ns = ...
local B = {}
ns.builds = B
local bankOpen = false
local window, selected
local slots = { [0] = "Ammo", "Head", "Neck", "Shoulders", "Shirt", "Chest",
    "Waist", "Legs", "Feet", "Wrists", "Hands", "Finger 1", "Finger 2",
    "Trinket 1", "Trinket 2", "Back", "Main hand", "Off hand", "Ranged", "Tabard" }

local function number(v)
    v = ns.plain(v)
    return type(v) == "number" and v >= 0 and v < 100000000 and v == math.floor(v) and v or nil
end

local function text(v)
    -- Treat names and sources as text, never as WoW texture or link markup.
    return type(v) == "string" and v:gsub("|", "||"):gsub("[%c]", " ") or ""
end

function B.data()
    local d = SimforeverBuildData
    if type(d) ~= "table" or d.version ~= 1 or type(d.builds) ~= "table" or type(d.items) ~= "table" then
        return { builds = {}, items = {} }
    end
    return d
end

local function cache()
    local guid = ns.api("UnitGUID", "player")
    if type(guid) ~= "string" then return nil end
    SimforeverBuildBank = type(SimforeverBuildBank) == "table" and SimforeverBuildBank or {}
    return SimforeverBuildBank, guid
end

local function add(out, id, count)
    id, count = number(id), number(count)
    if id and id > 0 and count then out[id] = (out[id] or 0) + count end
end

local function containerAPI(name)
    return ns.lookup("C_Container." .. name) and "C_Container." .. name or name
end

local function scanBag(out, bag)
    if not ns.lookup(containerAPI("GetContainerItemInfo")) then return false end
    local size = number(ns.api(containerAPI("GetContainerNumSlots"), bag))
    if not size or size > 200 then return false end
    for i = 1, size do
        local info, count, _, _, _, _, link = ns.api(containerAPI("GetContainerItemInfo"), bag, i)
        local id
        if type(info) == "table" then
            id, count = ns.plain(info.itemID), ns.plain(info.stackCount)
            if not number(id) or not number(count) then return false end
        else
            link = ns.plain(link)
            if not link then link = ns.api(containerAPI("GetContainerItemLink"), bag, i) end
            if type(link) == "string" then id = tonumber(link:match("item:(%d+)")) end
        end
        if id and not number(count) then return false end
        add(out, id, count)
    end
    return true
end

function B.captureBank()
    if not bankOpen or ns.api("InCombatLockdown") then return end
    local store, guid = cache()
    if not store then return end
    local counts = {}
    if not scanBag(counts, -1) then return end
    for bag = 5, 11 do
        if not scanBag(counts, bag) then return end
    end
    store[guid] = { counts = counts, at = ns.api("GetServerTime") }
end

function B.owned()
    local out = {}
    local store, guid = cache()
    local saved = store and store[guid]
    if saved and type(saved.counts) == "table" then
        for id, count in pairs(saved.counts) do add(out, id, count) end
    end
    if ns.api("InCombatLockdown") then return out, saved ~= nil, false end
    local readable = type(ns.lookup("GetInventoryItemID")) == "function"
    for bag = 0, 4 do if not scanBag(out, bag) then readable = false end end
    for slot = 0, 19 do
        local id = ns.api("GetInventoryItemID", "player", slot)
        if id then add(out, id, ns.api("GetInventoryItemCount", "player", slot) or 1) end
    end
    return out, saved ~= nil, readable
end

function B.rows(build)
    local counts, bankKnown, live = B.owned()
    local rows, owned = {}, 0
    local d = B.data()
    for slot = 0, 19 do
        local entry = type(build) == "table" and type(build.slots) == "table" and build.slots[slot]
        local id = type(entry) == "table" and number(entry.item)
        if id and id > 0 then
            local item = type(d.items[id]) == "table" and d.items[id] or {}
            local name, _, _, _, _, _, _, _, _, icon = ns.api("GetItemInfo", id)
            local have = live and (counts[id] or 0) > 0
            if have then counts[id], owned = counts[id] - 1, owned + 1 end
            rows[#rows + 1] = { slot = slots[slot], item = id,
                name = text(name or item.name or ("Item " .. id)), icon = icon,
                source = text(type(item.source) == "string" and item.source ~= "" and item.source or "Unknown source"),
                owned = have }
        end
    end
    return rows, owned, bankKnown, live
end

local function label(parent, x, y, width, font)
    local f = parent:CreateFontString(nil, "OVERLAY", font or "GameFontNormal")
    f:SetPoint("TOPLEFT", x, y)
    f:SetWidth(width)
    f:SetJustifyH("LEFT")
    return f
end

local function scroll(parent, x, y, w, h)
    local s = CreateFrame("ScrollFrame", nil, parent, "UIPanelScrollFrameTemplate")
    s:SetPoint("TOPLEFT", x, y)
    s:SetSize(w, h)
    local body = CreateFrame("Frame", nil, s)
    body:SetSize(w, h)
    s:SetScrollChild(body)
    body.bar, body.room = type(s.ScrollBar) == "table" and s.ScrollBar or nil, h
    return body
end

-- The bar and its arrows show only when there is more than fits.
local function fit(body, height)
    body:SetHeight(math.max(body.room, height))
    if body.bar and body.bar.SetShown then body.bar:SetShown(height > body.room) end
end

function B.refresh()
    if not window then return end
    local builds = B.data().builds
    for _, button in ipairs(window.buttons) do button:Hide() end
    for index, build in ipairs(builds) do
        if index > 100 then break end
        if type(build) == "table" then
            local button = window.buttons[index]
            if not button then
                button = CreateFrame("Button", nil, window.list, "UIPanelButtonTemplate")
                button:SetSize(174, 36)
                button:SetPoint("TOPLEFT", 0, -(index - 1) * 40)
                button:SetScript("OnClick", function() selected = index; B.refresh() end)
                window.buttons[index] = button
            end
            button:SetText(text(build.name))
            button:Show()
        end
    end
    fit(window.list, math.min(#builds, 100) * 40)
    selected = builds[selected or 1] and (selected or 1) or 1
    local build = builds[selected]
    window.title:SetText(build and text(build.name) or "Saved builds")
    window.summary:SetText("")
    window.empty:SetShown(type(build) ~= "table")
    window.listTitle:SetShown(type(build) == "table")
    for _, row in ipairs(window.rows) do row:Hide() end
    if type(build) ~= "table" then fit(window.body, 0) return end
    local rows, owned, bankKnown, live = B.rows(build)
    local summary = ("%s  Level %s  |  %d / %d items owned"):format(text(build.class), tostring(number(build.level) or "?"), owned, #rows)
    if not live then summary = "Ownership is unavailable. Try again outside combat."
    elseif not bankKnown then summary = summary .. "\nOpen your bank to include its items."
    else summary = summary .. "\nIncludes your last bank visit." end
    window.summary:SetText(summary)
    for i, data in ipairs(rows) do
        local row = window.rows[i]
        if not row then
            row = CreateFrame("Frame", nil, window.body)
            row:SetSize(478, 72)
            row:SetPoint("TOPLEFT", 0, -(i - 1) * 76)
            row.icon = row:CreateTexture(nil, "ARTWORK")
            row.icon:SetSize(32, 32)
            row.icon:SetPoint("TOPLEFT", 0, -4)
            row.name = label(row, 40, -2, 330)
            row.name:SetHeight(20)
            row.source = label(row, 40, -24, 420, "GameFontHighlightSmall")
            row.source:SetHeight(44)
            row.have = label(row, 376, -2, 100, "GameFontHighlightSmall")
            row:EnableMouse(true)
            row:SetScript("OnEnter", function(self)
                if GameTooltip then
                    GameTooltip:SetOwner(self, "ANCHOR_RIGHT")
                    GameTooltip:SetText(self.itemName)
                    GameTooltip:AddLine(self.itemSource, 1, 1, 1, true)
                    GameTooltip:Show()
                end
            end)
            row:SetScript("OnLeave", function() if GameTooltip then GameTooltip:Hide() end end)
            window.rows[i] = row
        end
        row.icon:SetTexture(data.icon or "Interface\\Icons\\INV_Misc_QuestionMark")
        row.name:SetText(data.slot .. ": " .. data.name)
        row.source:SetText(data.source)
        row.itemName, row.itemSource = data.name, data.source
        row.have:SetText(not live and "" or data.owned and "|cff40ff40Owned|r" or "Missing")
        row:Show()
    end
    fit(window.body, #rows * 76)
end

function B.toggle()
    if window and window:IsShown() then window:Hide(); return end
    if not window then
        window = CreateFrame("Frame", "SimforeverBuildsWindow", UIParent, BackdropTemplateMixin and "BackdropTemplate" or nil)
        window:SetSize(760, 610)
        window:SetPoint("CENTER")
        if window.SetBackdrop then
            window:SetBackdrop({ bgFile = "Interface\\DialogFrame\\UI-DialogBox-Background",
                edgeFile = "Interface\\DialogFrame\\UI-DialogBox-Border", tile = true, tileSize = 32, edgeSize = 32,
                insets = { left = 8, right = 8, top = 8, bottom = 8 } })
        end
        -- Forever's dialog background lets the world through.
        local solid = window:CreateTexture(nil, "BACKGROUND")
        solid:SetPoint("TOPLEFT", 8, -8)
        solid:SetPoint("BOTTOMRIGHT", -8, 8)
        solid:SetColorTexture(0.05, 0.04, 0.03, 0.95)
        window:SetMovable(true)
        window:EnableMouse(true)
        window:RegisterForDrag("LeftButton")
        window:SetScript("OnDragStart", window.StartMoving)
        window:SetScript("OnDragStop", window.StopMovingOrSizing)
        local close = CreateFrame("Button", nil, window, "UIPanelCloseButton")
        close:SetPoint("TOPRIGHT", -6, -6)
        close:SetScript("OnClick", function() window:Hide() end)
        window.title = label(window, 24, -20, 670, "GameFontNormalLarge")
        window.summary = label(window, 234, -54, 490, "GameFontHighlightSmall")
        window.summary:SetHeight(58)
        window.listTitle = label(window, 24, -54, 180)
        window.listTitle:SetText("Your builds")
        window.empty = label(window, 170, -210, 420, "GameFontHighlight")
        window.empty:SetText("No saved builds yet.\n\n1. Open the build planner on simforever.ohjeez.eu and sign in.\n\n"
            .. "2. Choose Save to account.\n\n3. In the Simforever companion, choose Refresh saved builds.\n\n"
            .. "4. Type /reload here.")
        window.list = scroll(window, 24, -84, 174, 490)
        window.body = scroll(window, 234, -118, 478, 456)
        window.buttons, window.rows = {}, {}
        if ns.minimap then pcall(ns.minimap.addVisibilityControl, window) end
        if UISpecialFrames then UISpecialFrames[#UISpecialFrames + 1] = "SimforeverBuildsWindow" end
    end
    B.refresh()
    window:Show()
end

local frame = CreateFrame("Frame")
for _, event in ipairs({ "BANKFRAME_OPENED", "BANKFRAME_CLOSED", "PLAYERBANKSLOTS_CHANGED",
    "BAG_UPDATE", "BAG_UPDATE_DELAYED", "PLAYER_EQUIPMENT_CHANGED", "PLAYER_REGEN_ENABLED", "GET_ITEM_INFO_RECEIVED" }) do
    ns.listen(frame, event)
end
frame:SetScript("OnEvent", function(_, event)
    if event == "BANKFRAME_OPENED" then bankOpen = true end
    if event == "BANKFRAME_CLOSED" then bankOpen = false end
    -- Opening can precede populated slots. Capture on the bank's data events.
    if event == "BAG_UPDATE" or event == "BAG_UPDATE_DELAYED" or
        event == "PLAYERBANKSLOTS_CHANGED" or event == "PLAYER_REGEN_ENABLED" then B.captureBank() end
    if window and window:IsShown() then B.refresh() end
end)
SLASH_SIMFOREVER_BUILDS1 = "/sfbuilds"
SlashCmdList.SIMFOREVER_BUILDS = B.toggle
