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

-- Forever answers for items under C_Item; the old global names are gone.
local function itemAPI(name)
    return ns.lookup("C_Item." .. name) and "C_Item." .. name or name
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

-- What the character holds, by place. The bank is as of the last visit.
function B.owned()
    local places = { worn = {}, bags = {}, bank = {} }
    local store, guid = cache()
    local saved = store and store[guid]
    if saved and type(saved.counts) == "table" then
        for id, count in pairs(saved.counts) do add(places.bank, id, count) end
    end
    if ns.api("InCombatLockdown") then return places, saved ~= nil, false end
    local readable = type(ns.lookup("GetInventoryItemID")) == "function"
    for bag = 0, 4 do if not scanBag(places.bags, bag) then readable = false end end
    for slot = 0, 19 do
        local id = ns.api("GetInventoryItemID", "player", slot)
        if id then add(places.worn, id, ns.api("GetInventoryItemCount", "player", slot) or 1) end
    end
    return places, saved ~= nil, readable
end

local order = { "worn", "bags", "bank" }
local where = { worn = "Wearing it", bags = "In your bags", bank = "In your bank" }
-- One copy fills one slot, so two of the same ring need two rings.
local function take(places, id)
    for _, place in ipairs(order) do
        if (places[place][id] or 0) > 0 then
            places[place][id] = places[place][id] - 1
            return place
        end
    end
end

local function origin(item, bind)
    local source = type(item.source) == "string" and item.source ~= "" and item.source ~= "Unknown source" and text(item.source)
    local traded = ns.plain(bind) == 2
    if not source then
        return traded and "Can be traded: look for it on the Auction House." or "We do not know where this one comes from yet."
    end
    if traded and not source:find("^Sold by") and not source:find("^Quest") then
        return source .. ". Can also be bought from other players."
    end
    return source
end

function B.rows(build)
    local places, bankKnown, live = B.owned()
    local rows, owned = {}, 0
    local d = B.data()
    for slot = 0, 19 do
        local entry = type(build) == "table" and type(build.slots) == "table" and build.slots[slot]
        local id = type(entry) == "table" and number(entry.item)
        if id and id > 0 then
            local item = type(d.items[id]) == "table" and d.items[id] or {}
            local name, _, quality, _, _, _, _, _, _, icon, _, _, _, bind = ns.api(itemAPI("GetItemInfo"), id)
            -- The client answers this one at once, for items it has not loaded too.
            if not icon then _, _, _, _, icon = ns.api(itemAPI("GetItemInfoInstant"), id) end
            local place = live and take(places, id) or nil
            if place then owned = owned + 1 end
            rows[#rows + 1] = { slot = slots[slot], item = id,
                name = text(name or item.name or ("Item " .. id)), icon = icon, quality = number(quality),
                source = origin(item, bind), owned = place ~= nil, place = place }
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

local function block(parent, layer, r, g, b, a)
    local f = parent:CreateTexture(nil, layer)
    f:SetColorTexture(r, g, b, a)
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

local function classColor(class)
    local c = type(RAID_CLASS_COLORS) == "table" and RAID_CLASS_COLORS[class]
    if type(c) == "table" then return c.r or 1, c.g or 1, c.b or 1 end
    return 1, 0.82, 0
end

local function qualityColor(quality)
    local c = type(ITEM_QUALITY_COLORS) == "table" and quality and ITEM_QUALITY_COLORS[quality]
    if type(c) == "table" then return c.r or 1, c.g or 1, c.b or 1 end
    return 1, 1, 1
end

local function className(class)
    class = text(class)
    return class:sub(1, 1) .. class:sub(2):lower()
end

local LIST_W, ROW_W, ROW_H = 208, 528, 50
local CHECK = "Interface\\RaidFrame\\ReadyCheck-Ready"

local function listButton(index)
    local b = CreateFrame("Button", nil, window.list)
    b:SetSize(LIST_W, 44)
    b:SetPoint("TOPLEFT", 0, -(index - 1) * 48)
    b.back = block(b, "BACKGROUND", 1, 1, 1, 0.05)
    b.back:SetAllPoints()
    b.on = block(b, "BORDER", 1, 0.82, 0, 0.22)
    b.on:SetAllPoints()
    b.glow = block(b, "HIGHLIGHT", 1, 1, 1, 0.08)
    b.glow:SetAllPoints()
    b.icon = b:CreateTexture(nil, "ARTWORK")
    b.icon:SetSize(32, 32)
    b.icon:SetPoint("LEFT", 6, 0)
    b.name = label(b, 46, -7, LIST_W - 52)
    b.name:SetHeight(14)
    b.info = label(b, 46, -24, LIST_W - 52, "GameFontHighlightSmall")
    b.info:SetHeight(14)
    b.info:SetTextColor(0.7, 0.7, 0.7)
    b:SetScript("OnClick", function() selected = index; B.refresh() end)
    window.buttons[index] = b
    return b
end

local function itemRow(i)
    local row = CreateFrame("Frame", nil, window.body)
    row:SetSize(ROW_W, ROW_H - 2)
    row:SetPoint("TOPLEFT", 0, -(i - 1) * ROW_H)
    row.back = block(row, "BACKGROUND", 1, 1, 1, i % 2 == 1 and 0.06 or 0.02)
    row.back:SetAllPoints()
    row.edge = row:CreateTexture(nil, "BORDER")
    row.edge:SetSize(38, 38)
    row.edge:SetPoint("LEFT", 5, 0)
    row.icon = row:CreateTexture(nil, "ARTWORK")
    row.icon:SetSize(34, 34)
    row.icon:SetPoint("LEFT", 7, 0)
    row.icon:SetTexCoord(0.07, 0.93, 0.07, 0.93)
    row.name = label(row, 52, -5, 300)
    row.name:SetHeight(14)
    row.slot = label(row, 356, -5, 76, "GameFontHighlightSmall")
    row.slot:SetHeight(14)
    row.slot:SetTextColor(0.6, 0.6, 0.6)
    row.source = label(row, 52, -20, 380, "GameFontHighlightSmall")
    row.source:SetHeight(26)
    if row.source.SetJustifyV then row.source:SetJustifyV("TOP") end
    row.check = row:CreateTexture(nil, "OVERLAY")
    row.check:SetSize(24, 24)
    row.check:SetPoint("RIGHT", -34, 7)
    row.check:SetTexture(CHECK)
    row.have = label(row, 436, -32, 88, "GameFontHighlightSmall")
    row.have:SetHeight(14)
    row.have:SetJustifyH("CENTER")
    row:EnableMouse(true)
    row:SetScript("OnEnter", function(self)
        if not GameTooltip then return end
        GameTooltip:SetOwner(self, "ANCHOR_RIGHT")
        -- The game's own item tooltip where it has the item, its name otherwise.
        if not pcall(GameTooltip.SetHyperlink, GameTooltip, "item:" .. self.itemID) then GameTooltip:SetText(self.itemName) end
        GameTooltip:AddLine(" ")
        GameTooltip:AddLine(self.itemSource, 1, 0.82, 0, true)
        GameTooltip:Show()
    end)
    row:SetScript("OnLeave", function() if GameTooltip then GameTooltip:Hide() end end)
    window.rows[i] = row
    return row
end

function B.refresh()
    if not window then return end
    local builds = B.data().builds
    selected = builds[selected or 1] and (selected or 1) or 1
    for _, button in ipairs(window.buttons) do button:Hide() end
    for index, build in ipairs(builds) do
        if index > 100 then break end
        if type(build) == "table" then
            local button = window.buttons[index] or listButton(index)
            local all, have, _, live = B.rows(build)
            local coords = type(CLASS_ICON_TCOORDS) == "table" and CLASS_ICON_TCOORDS[build.class]
            if coords then
                button.icon:SetTexture("Interface\\GLUES\\CHARACTERCREATE\\UI-CHARACTERCREATE-CLASSES")
                button.icon:SetTexCoord(coords[1], coords[2], coords[3], coords[4])
            else
                button.icon:SetTexture("Interface\\Icons\\INV_Misc_Book_09")
                button.icon:SetTexCoord(0, 1, 0, 1)
            end
            button.name:SetText(text(build.name))
            button.name:SetTextColor(classColor(build.class))
            button.info:SetText(("Level %s"):format(tostring(number(build.level) or "?"))
                .. (live and ("   %d of %d items"):format(have, #all) or ""))
            button.on:SetShown(index == selected)
            button:Show()
        end
    end
    fit(window.list, math.min(#builds, 100) * 48)
    local build = builds[selected]
    local ready = type(build) == "table"
    window.empty:SetShown(not ready)
    for _, part in ipairs(window.parts) do part:SetShown(ready) end
    for _, row in ipairs(window.rows) do row:Hide() end
    window.done:Hide()
    window.heading:SetText(ready and text(build.name) or "")
    window.summary:SetText("")
    window.note:SetText("")
    if not ready then fit(window.body, 0) return end
    local rows, owned, bankKnown, live = B.rows(build)
    window.heading:SetTextColor(classColor(build.class))
    window.summary:SetText(("Level %s %s"):format(tostring(number(build.level) or "?"), className(build.class)))
    window.progress:SetText(live and ("%d of %d items owned"):format(owned, #rows) or "")
    window.fill:SetWidth(math.max(1, (ROW_W - 2) * (live and #rows > 0 and owned / #rows or 0)))
    window.note:SetText(not live and "Your items cannot be read right now. Try again outside combat."
        or bankKnown and "Bank items are from your last visit to the bank."
        or "Open your bank once to count the items in it.")
    window.all:SetText("All items")
    window.needed:SetText(("Still needed (%d)"):format(#rows - owned))
    window.all.on:SetShown(not B.onlyNeeded)
    window.needed.on:SetShown(B.onlyNeeded == true)
    local shown = 0
    for _, data in ipairs(rows) do
        if not (B.onlyNeeded and data.owned) then
            shown = shown + 1
            local row = window.rows[shown] or itemRow(shown)
            local r, g, b = qualityColor(data.quality)
            row.icon:SetTexture(data.icon or "Interface\\Icons\\INV_Misc_QuestionMark")
            row.edge:SetColorTexture(r, g, b, 0.8)
            row.name:SetText(data.name)
            row.name:SetTextColor(r, g, b)
            row.slot:SetText(data.slot)
            row.source:SetText(data.source)
            row.itemID, row.itemName, row.itemSource = data.item, data.name, data.source
            row.check:SetShown(data.owned)
            row.have:SetText(not live and "" or data.owned and where[data.place] or "Needed")
            if data.owned then
                row.have:SetTextColor(0.25, 1, 0.25)
                row.source:SetTextColor(0.55, 0.55, 0.55)
            else
                row.have:SetTextColor(1, 0.5, 0.25)
                row.source:SetTextColor(1, 1, 1)
            end
            row:Show()
        end
    end
    window.done:SetShown(shown == 0 and #rows > 0)
    fit(window.body, shown * ROW_H)
end

local function filterButton(x, width, needed)
    local b = CreateFrame("Button", nil, window, "UIPanelButtonTemplate")
    b:SetSize(width, 24)
    b:SetPoint("TOPLEFT", x, -132)
    -- A gold line under the list that is showing.
    b.on = block(b, "OVERLAY", 1, 0.82, 0, 1)
    b.on:SetSize(width - 12, 2)
    b.on:SetPoint("BOTTOM", 0, -3)
    b:SetScript("OnClick", function() B.onlyNeeded = needed; B.refresh() end)
    window.parts[#window.parts + 1] = b
    return b
end

function B.toggle()
    if window and window:IsShown() then window:Hide(); return end
    if not window then
        window = CreateFrame("Frame", "SimforeverBuildsWindow", UIParent, BackdropTemplateMixin and "BackdropTemplate" or nil)
        window:SetSize(840, 640)
        window:SetPoint("CENTER")
        if window.SetBackdrop then
            window:SetBackdrop({ bgFile = "Interface\\DialogFrame\\UI-DialogBox-Background",
                edgeFile = "Interface\\DialogFrame\\UI-DialogBox-Border", tile = true, tileSize = 32, edgeSize = 32,
                insets = { left = 8, right = 8, top = 8, bottom = 8 } })
        end
        -- Forever's dialog background lets the world through.
        local solid = block(window, "BACKGROUND", 0.05, 0.04, 0.03, 0.96)
        solid:SetPoint("TOPLEFT", 8, -8)
        solid:SetPoint("BOTTOMRIGHT", -8, 8)
        window:SetMovable(true)
        window:EnableMouse(true)
        window:RegisterForDrag("LeftButton")
        window:SetScript("OnDragStart", window.StartMoving)
        window:SetScript("OnDragStop", window.StopMovingOrSizing)
        window.buttons, window.rows, window.parts = {}, {}, {}
        local close = CreateFrame("Button", nil, window, "UIPanelCloseButton")
        close:SetPoint("TOPRIGHT", -6, -6)
        close:SetScript("OnClick", function() window:Hide() end)
        window.title = label(window, 24, -20, 300, "GameFontNormalLarge")
        window.title:SetText("Saved builds")
        window.achievements = CreateFrame("Button", nil, window, "UIPanelButtonTemplate")
        window.achievements:SetSize(120, 24)
        window.achievements:SetPoint("TOPRIGHT", -44, -14)
        window.achievements:SetText("Achievements")
        window.achievements:SetScript("OnClick", function()
            window:Hide()
            if ns.achievementUI and not (ns.achievementUI.frame and ns.achievementUI.frame:IsShown()) then ns.achievementUI.toggle() end
        end)
        -- The game reads addon files at login or on a reload, and nothing but a click may start one.
        window.reload = CreateFrame("Button", nil, window, "UIPanelButtonTemplate")
        window.reload:SetSize(130, 24)
        window.reload:SetPoint("TOPRIGHT", -170, -14)
        window.reload:SetText("Refresh UI")
        window.reload:SetScript("OnClick", function()
            local reload = type(ReloadUI) == "function" and ReloadUI or type(C_UI) == "table" and C_UI.Reload
            if reload then reload() end
        end)
        local line = block(window, "ARTWORK", 1, 0.82, 0, 0.35)
        line:SetSize(796, 1)
        line:SetPoint("TOPLEFT", 22, -44)
        window.heading = label(window, 270, -56, 340, "GameFontNormalLarge")
        window.heading:SetHeight(18)
        window.summary = label(window, 620, -58, 178, "GameFontHighlight")
        window.summary:SetJustifyH("RIGHT")
        local track = block(window, "BORDER", 0, 0, 0, 0.8)
        track:SetSize(ROW_W, 18)
        track:SetPoint("TOPLEFT", 270, -82)
        window.fill = block(window, "ARTWORK", 0.1, 0.55, 0.15, 1)
        window.fill:SetHeight(16)
        window.fill:SetPoint("TOPLEFT", 271, -83)
        window.progress = label(window, 270, -84, ROW_W, "GameFontHighlightSmall")
        window.progress:SetHeight(14)
        window.progress:SetJustifyH("CENTER")
        window.note = label(window, 270, -108, ROW_W, "GameFontHighlightSmall")
        window.note:SetTextColor(0.7, 0.7, 0.7)
        window.all = filterButton(270, 110, false)
        window.needed = filterButton(386, 140, true)
        for _, part in ipairs({ track, window.fill, window.progress }) do window.parts[#window.parts + 1] = part end
        window.done = label(window, 270, -300, ROW_W, "GameFontHighlight")
        window.done:SetJustifyH("CENTER")
        window.done:SetText("You own every item in this build.")
        window.empty = label(window, 210, -210, 420, "GameFontHighlight")
        window.empty:SetText("No saved builds yet.\n\n1. Open the build planner on simforever.ohjeez.eu and sign in with Discord.\n\n"
            .. "2. Save a build. The Simforever companion brings it here while it is running.\n\n"
            .. "3. It shows up the next time you log in, or when you press Refresh UI.")
        window.list = scroll(window, 24, -56, LIST_W, 530)
        window.body = scroll(window, 270, -166, ROW_W, 450)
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
