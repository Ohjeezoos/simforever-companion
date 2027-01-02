local ADDON, ns = ...
local B = {}
local S = ns.style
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

local label, block = S.label, S.block

local function scroll(parent, x, y, w, h, step)
    local slim = S.template("ScrollFrameTemplate")
    local s = CreateFrame("ScrollFrame", nil, parent, slim and "ScrollFrameTemplate" or "UIPanelScrollFrameTemplate")
    s:SetPoint("TOPLEFT", x, y)
    s:SetSize(w, h)
    local body = CreateFrame("Frame", nil, s)
    body:SetSize(w, h)
    s:SetScrollChild(body)
    body.bar, body.room = type(s.ScrollBar) == "table" and s.ScrollBar or nil, h
    if slim then
        S.call(s, "SetPanExtent", step)
        S.call(body.bar, "SetHideIfUnscrollable", true)
    end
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

local LIST_W, ROW_W, ROW_H = 208, 528, 48
local CHECK = "Interface\\RaidFrame\\ReadyCheck-Ready"

local function listButton(index)
    local b = CreateFrame("Button", nil, window.list)
    b:SetSize(LIST_W, 44)
    b:SetPoint("TOPLEFT", 0, -(index - 1) * 48)
    b.back = S.fill(S.art(b, "BACKGROUND", "Legacy-Challenge-Left-Sub-Tab", 1, 1, 1, 0.05))
    b.on = S.fill(S.art(b, "BORDER", "Legacy-Challenge-Left-Sub-Tab-Selected", 1, 0.82, 0, 0.22))
    b.glow = S.fill(block(b, "HIGHLIGHT", 1, 1, 1, 0.08), 3, -3, -3, 3)
    b.icon = b:CreateTexture(nil, "ARTWORK")
    b.icon:SetSize(32, 32)
    b.icon:SetPoint("LEFT", 8, 0)
    b.name = label(b, 48, -7, LIST_W - 58)
    b.name:SetHeight(14)
    b.info = label(b, 48, -24, LIST_W - 58, "GameFontHighlightSmall")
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
    -- Every other row is shaded, as in the character sheet's list of stats.
    row.back = S.fill(S.art(row, "BACKGROUND", "UI-Character-Info-Line-Bounce", 1, 1, 1, 0.06))
    row.back:SetShown(i % 2 == 1)
    row.socket = S.art(row, "BACKGROUND", "UI-Character-Info-GearSlot")
    row.socket:SetSize(52, 52)
    row.socket:SetPoint("LEFT", -2, 0)
    row.edge = row:CreateTexture(nil, "BORDER")
    row.edge:SetSize(36, 36)
    row.edge:SetPoint("LEFT", 6, 0)
    row.icon = row:CreateTexture(nil, "ARTWORK")
    row.icon:SetSize(33, 33)
    row.icon:SetPoint("LEFT", 7.5, 0)
    row.icon:SetTexCoord(0.07, 0.93, 0.07, 0.93)
    row.name = label(row, 54, -7, 338)
    row.name:SetHeight(14)
    row.slot = label(row, 402, -7, 118, "GameFontHighlightSmall")
    row.slot:SetJustifyH("RIGHT")
    row.slot:SetHeight(14)
    row.slot:SetTextColor(0.76, 0.73, 0.67)
    row.source = label(row, 54, -28, 348, "GameFontHighlightSmall")
    row.source:SetHeight(14)
    if row.source.SetJustifyV then row.source:SetJustifyV("TOP") end
    row.check = row:CreateTexture(nil, "OVERLAY")
    row.check:SetSize(16, 14)
    row.check:SetPoint("TOPLEFT", 504, -28)
    if not S.atlas(row.check, "worldquest-tracker-checkmark") then row.check:SetTexture(CHECK) end
    row.have = label(row, 410, -28, 90, "GameFontHighlightSmall")
    row.have:SetHeight(14)
    row.have:SetJustifyH("RIGHT")
    row:EnableMouse(true)
    row:SetScript("OnEnter", function(self)
        S.run(function()
            if not GameTooltip then return end
            GameTooltip:SetOwner(self, "ANCHOR_RIGHT")
            -- The game's own item tooltip where it has the item, its name otherwise.
            if not pcall(GameTooltip.SetHyperlink, GameTooltip, "item:" .. self.itemID) then GameTooltip:SetText(self.itemName) end
            GameTooltip:AddLine(" ")
            GameTooltip:AddLine(self.itemSource, 1, 0.82, 0, true)
            GameTooltip:Show()
        end)
    end)
    row:SetScript("OnLeave", function() S.call(GameTooltip, "Hide") end)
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
    window.count.text:SetText(#builds == 0 and "Builds" or #builds == 1 and "1 build" or ("%d builds"):format(#builds))
    local build = builds[selected]
    local ready = type(build) == "table"
    window.empty:SetShown(not ready)
    window.emptyText:SetShown(not ready)
    for _, part in ipairs(window.parts) do part:SetShown(ready) end
    for _, row in ipairs(window.rows) do row:Hide() end
    window.done:Hide()
    window.heading:SetText(ready and text(build.name) or "")
    window.summary:SetText("")
    window.progress:SetText("")
    if not ready then fit(window.body, 0) return end
    local rows, owned, bankKnown, live = B.rows(build)
    window.heading:SetTextColor(classColor(build.class))
    window.summary:SetText(("Level %s %s"):format(tostring(number(build.level) or "?"), className(build.class)))
    window.progress:SetText(live and ("%d of %d items owned"):format(owned, #rows) or "Shown again after combat")
    local share = live and #rows > 0 and owned / #rows or 0
    window.fill:SetWidth(math.max(1, ROW_W * share))
    window.fill:SetShown(share > 0)
    window.bankNote = bankKnown and "Bank items are from your last visit to the bank."
        or "Open your bank once to count the items in it."
    window.all.label:SetText("All items")
    window.needed.label:SetText(("Still needed (%d)"):format(#rows - owned))
    S.pick(window.all, not B.onlyNeeded)
    S.pick(window.needed, B.onlyNeeded == true)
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
                row.have:SetTextColor(0.6, 0.82, 0.55)
                row.source:SetTextColor(0.78, 0.75, 0.69)
            else
                row.have:SetTextColor(0.88, 0.7, 0.46)
                row.source:SetTextColor(0.85, 0.82, 0.75)
            end
            row:Show()
        end
    end
    window.done:SetShown(shown == 0 and #rows > 0)
    fit(window.body, shown * ROW_H)
end

function B.reload()
    S.run(type(ReloadUI) == "function" and ReloadUI or type(C_UI) == "table" and C_UI.Reload)
end

local LEFT, TOP, HEIGHT = 274, -124, 640
local function build()
    window = S.window("SimforeverBuildsWindow", "Saved builds", 840, HEIGHT, "builds")
    if not window then return end
    window.buttons, window.rows, window.parts = {}, {}, {}
    window.count = S.plate(window, 18, -62, LIST_W + 12)
    window.list = scroll(window, 24, -100, LIST_W, HEIGHT - 154, 48)
    window.reload = S.button(window, "Refresh UI & Builds", LIST_W, -(840 - 24 - LIST_W), -(HEIGHT - 40), B.reload)
    window.heading = label(window, LEFT, -34, 340, "GameFontNormalLarge")
    window.heading:SetHeight(20)
    window.summary = label(window, LEFT + ROW_W - 178, -36, 178, "GameFontHighlight")
    window.summary:SetJustifyH("RIGHT")
    -- The bar of the Legacy window: a dark groove, its fill and a bronze rim.
    local bar = CreateFrame("Frame", nil, window)
    bar:SetPoint("TOPLEFT", LEFT, -64)
    bar:SetSize(ROW_W, 14)
    S.fill(S.art(bar, "BACKGROUND", "Legacy-Progressbar-BG", 0, 0, 0, 0.8))
    window.fill = S.art(bar, "BORDER", "Legacy-Progressbar-Fill", 0.24, 0.41, 0.32, 1)
    window.fill:SetPoint("TOPLEFT")
    window.fill:SetPoint("BOTTOMLEFT")
    S.fill(S.art(bar, "ARTWORK", "Legacy-Progressbar-Frame"), -8, 6, 8, -8)
    window.progress = label(bar, 0, 0, ROW_W, "GameFontHighlightSmall")
    window.progress:SetHeight(14)
    window.progress:SetJustifyH("CENTER")
    S.call(window.progress, "SetJustifyV", "MIDDLE")
    S.call(window.progress, "ClearAllPoints")
    window.progress:SetPoint("CENTER", bar, "CENTER", 0, 1.5)
    -- Where the count comes from, for who wants to know.
    bar:EnableMouse(true)
    bar:SetScript("OnEnter", function()
        S.call(GameTooltip, "SetOwner", bar, "ANCHOR_BOTTOM", 0, -4)
        S.call(GameTooltip, "SetText", window.bankNote, 1, 1, 1)
        S.call(GameTooltip, "Show")
    end)
    bar:SetScript("OnLeave", function() S.call(GameTooltip, "Hide") end)
    local inset = S.inset(window, LEFT - 10, TOP, ROW_W + 36, HEIGHT + TOP - 14)
    window.all = S.tab(inset, 10, -2, 100, function() B.onlyNeeded = false; B.refresh() end)
    window.needed = S.tab(inset, 114, -2, 124, function() B.onlyNeeded = true; B.refresh() end)
    for _, part in ipairs({ bar, window.all, window.needed }) do window.parts[#window.parts + 1] = part end
    window.done = label(inset, 10, -150, ROW_W, "GameFontHighlight")
    window.done:SetJustifyH("CENTER")
    window.done:SetText("You own every item in this build.")
    window.empty = label(inset, 10, -120, ROW_W + 16, "GameFontNormalLarge")
    window.empty:SetHeight(24)
    window.empty:SetJustifyH("CENTER")
    window.empty:SetText("No saved builds yet")
    window.emptyText = label(inset, 42, -160, ROW_W - 48, "GameFontHighlight")
    S.call(window.emptyText, "SetWordWrap", true)
    window.emptyText:SetHeight(100)
    window.emptyText:SetJustifyH("CENTER")
    window.emptyText:SetTextColor(0.8, 0.77, 0.7)
    window.emptyText:SetText("Sign in at simforever.ohjeez.eu and save a build in the build planner.\n\nKeep the Simforever companion open, then press Refresh UI & Builds to see your builds here.")
    window.body = scroll(window, LEFT, TOP - 8, ROW_W, HEIGHT + TOP - 30, ROW_H)
end

function B.toggle()
    if window and window:IsShown() then window:Hide(); return end
    if not window then build() end
    if not window then return end
    B.refresh()
    S.front("builds")
end

local refresh, toggle = B.refresh, B.toggle
function B.refresh() S.run(refresh) end
function B.toggle() S.run(toggle) end

local frame = S.run(CreateFrame, "Frame")
for _, event in ipairs({ "BANKFRAME_OPENED", "BANKFRAME_CLOSED", "PLAYERBANKSLOTS_CHANGED",
    "BAG_UPDATE", "BAG_UPDATE_DELAYED", "PLAYER_EQUIPMENT_CHANGED", "PLAYER_REGEN_ENABLED", "GET_ITEM_INFO_RECEIVED" }) do
    S.run(ns.listen, frame, event)
end
S.call(frame, "SetScript", "OnEvent", function(_, event)
    if event == "BANKFRAME_OPENED" then bankOpen = true end
    if event == "BANKFRAME_CLOSED" then bankOpen = false end
    -- Opening can precede populated slots. Capture on the bank's data events.
    if event == "BAG_UPDATE" or event == "BAG_UPDATE_DELAYED" or
        event == "PLAYERBANKSLOTS_CHANGED" or event == "PLAYER_REGEN_ENABLED" then S.run(B.captureBank) end
    if S.call(window, "IsShown") then B.refresh() end
end)
SLASH_SIMFOREVER_BUILDS1 = "/sfbuilds"
SlashCmdList.SIMFOREVER_BUILDS = B.toggle
