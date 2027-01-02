-- Synthetic client and inventory only. Invoked by the collection harness.
local root = ... or ""
local names = { "CreateFrame", "UnitGUID", "InCombatLockdown", "GetInventoryItemID",
    "GetInventoryItemCount", "C_Container", "GetContainerItemInfo", "GetContainerItemLink",
    "GetContainerNumSlots", "GetItemInfo", "GetItemIcon", "C_Item", "SimforeverBuildData", "SimforeverBuildBank",
    "UISpecialFrames", "SlashCmdList", "issecretvalue" }
local old = {}
for _, key in ipairs(names) do old[key] = _G[key] end
local frames, events = {}, {}
local function widget()
    local w = { shown = true, scripts = {} }
    for _, key in ipairs({ "SetSize", "SetWidth", "SetHeight", "SetPoint", "SetJustifyH",
        "SetMovable", "EnableMouse", "RegisterForDrag", "SetScrollChild", "SetBackdrop",
        "StartMoving", "StopMovingOrSizing", "SetColorTexture", "SetAllPoints",
        "SetTexCoord", "SetTextColor", "SetJustifyV" }) do w[key] = function() end end
    function w:SetScript(key, fn) self.scripts[key] = fn end
    function w:Show() self.shown = true end
    function w:Hide() self.shown = false end
    function w:IsShown() return self.shown end
    function w:SetShown(value) self.shown = value and true or false end
    function w:SetText(value) self.text = value end
    function w:SetTexture(value) self.texture = value end
    function w:CreateFontString() local f = widget(); frames[#frames + 1] = f; return f end
    function w:CreateTexture() return widget() end
    function w:RegisterEvent(event)
        if event == "BAG_UPDATE_DELAYED" then error("unknown event") end
        events[event] = self
    end
    function w:IsEventRegistered(event) return events[event] == self end
    function w:UnregisterEvent() end
    return w
end
CreateFrame = function(_, name)
    local w = widget(); w.name = name; frames[#frames + 1] = w; return w
end
local guid, combat = "Fixture-A", false
UnitGUID = function() return guid end
InCombatLockdown = function() return combat end
issecretvalue = function(value) return value == 987654 end
SlashCmdList, UISpecialFrames = {}, {}
local ns = {}
assert(loadfile(root .. "SimforeverProbe/Secret.lua"))("SimforeverProbe", ns)
assert(loadfile(root .. "SimforeverProbe/BuildData.lua"))()
assert(#SimforeverBuildData.builds == 0)
assert(loadfile(root .. "SimforeverProbe/Style.lua"))("SimforeverProbe", ns)
assert(loadfile(root .. "SimforeverProbe/Builds.lua"))("SimforeverProbe", ns)
assert(events.BANKFRAME_CLOSED, "a refused event aborted registration")
local function fire(event) local w = events[event]; if w then w.scripts.OnEvent(w, event) end end
local bags = { [0] = { { itemID = 101, stackCount = 1 } }, [-1] = { { itemID = 102, stackCount = 1 } },
    [5] = { { itemID = 103, stackCount = 1 } } }
local scans = 0
C_Container = {
    GetContainerNumSlots = function(bag)
        if bag < 0 or bag > 4 then scans = scans + 1 end
        return #(bags[bag] or {})
    end,
    GetContainerItemInfo = function(bag, slot) return bags[bag] and bags[bag][slot] end,
}
GetInventoryItemID = function(_, slot) if slot == 1 then return 104 end end
GetInventoryItemCount = function() return 1 end
-- As on Forever: the old global item functions are gone, C_Item answers. The
-- instant one also knows items the client has not loaded.
GetItemInfo, GetItemIcon = nil, nil
C_Item = { GetItemInfo = function(id) if id == 104 then return "Fixture helm", nil, 3, nil, nil, nil, nil, nil, nil, "fixture-icon", nil, nil, nil, 2 end end,
    GetItemInfoInstant = function(id) if id == 102 then return id, nil, nil, nil, "instant-icon" end end }
SimforeverBuildData = { version = 1, items = { [101] = { name = "Fixture ring", source = "Fixture quest" },
    [102] = { source = "Fixture vendor" }, [103] = { source = "Fixture boss" } }, builds = {
    { name = "Fixture build", class = "WARRIOR", level = 60, slots = {
        [1] = { item = 104 }, [2] = { item = 102 }, [3] = { item = 103 },
        [11] = { item = 101 }, [12] = { item = 101 }, [16] = { item = 105 } } } } }
local build = SimforeverBuildData.builds[1]
local rows, owned, known = ns.builds.rows(build)
assert(#rows == 6 and owned == 2 and not known and scans == 0, "closed bank was scanned or duplicate copy counted")
assert(rows[1].name == "Fixture helm" and rows[1].icon == "fixture-icon" and rows[1].quality == 3)
assert(rows[2].icon == "instant-icon", "an item the client has not loaded has no icon")
assert(rows[2].source == "Fixture vendor" and rows[6].source == "We do not know where this one comes from yet.")
assert(rows[1].source == "Can be traded: look for it on the Auction House.", "a tradeable item without a source")
fire("BANKFRAME_OPENED")
assert(scans == 0, "opening read the bank before its data events")
fire("BAG_UPDATE")
rows, owned, known = ns.builds.rows(build)
assert(owned == 4 and known and scans > 0, "bank or bank bags missing")
assert(rows[1].place == "worn" and rows[2].place == "bank" and rows[4].place == "bags", "where the item is")
fire("BANKFRAME_CLOSED")
local closedScans = scans
bags[-1], bags[5] = {}, {}
rows, owned = ns.builds.rows(build)
assert(owned == 4 and scans == closedScans, "closed bank cache was lost")
-- Opening with unpopulated slots must preserve the previous good bank cache.
fire("BANKFRAME_OPENED")
rows, owned = ns.builds.rows(build)
assert(owned == 4 and scans == closedScans, "empty bank-open read replaced the good cache")
bags[-1], bags[5] = { { itemID = 102, stackCount = 1 } }, { { itemID = 103, stackCount = 2 } }
fire("BAG_UPDATE")
assert(SimforeverBuildBank[guid].counts[103] == 2, "populated bank data did not refresh the cache")
-- A genuinely emptied bank must still replace old cached items on a data event.
bags[-1], bags[5] = {}, {}
fire("PLAYERBANKSLOTS_CHANGED")
rows, owned = ns.builds.rows(build)
assert(owned == 2, "withdrawn items remained cached")
bags[-1] = { { itemID = 101, stackCount = 1 } }
fire("PLAYERBANKSLOTS_CHANGED")
rows, owned = ns.builds.rows(build)
assert(owned == 3 and rows[4].owned and rows[5].owned, "two copies did not fill two slots")
-- Hidden counts must not destroy the last complete bank snapshot.
bags[-1][1].stackCount = 987654
fire("PLAYERBANKSLOTS_CHANGED")
assert(SimforeverBuildBank[guid].counts[101] == 1, "unreadable bank replaced cached counts")
bags[-1][1].itemID, bags[-1][1].stackCount = 987654, 1
fire("PLAYERBANKSLOTS_CHANGED")
assert(SimforeverBuildBank[guid].counts[101] == 1, "hidden bank item replaced cached counts")
fire("BANKFRAME_CLOSED")
guid = "Fixture-B"
rows, owned, known = ns.builds.rows(build)
assert(owned == 2 and not known, "another character inherited the bank")
guid = "Fixture-A"
combat = true
local live
rows, owned, known, live = ns.builds.rows(build)
assert(not live and owned == 0, "combat displayed stale ownership")
combat = false
-- A fresh Lua instance reuses SavedVariables but never scans a closed bank.
local reload = {}
assert(loadfile(root .. "SimforeverProbe/Secret.lua"))("SimforeverProbe", reload)
assert(loadfile(root .. "SimforeverProbe/Style.lua"))("SimforeverProbe", reload)
assert(loadfile(root .. "SimforeverProbe/Builds.lua"))("SimforeverProbe", reload)
local before = scans
local _, reloadedOwned, reloadedKnown = reload.builds.rows(build)
assert(reloadedOwned == 3 and reloadedKnown and before == scans, "bank cache failed across reload")
-- The legacy container API carries item counts in return two and link in seven.
C_Container = nil
GetContainerNumSlots = function(bag) return bag == 0 and 1 or 0 end
GetContainerItemInfo = function() return "icon", 2, nil, nil, nil, nil, "item:101:0" end
rows, owned = ns.builds.rows(build)
assert(owned == 3, "legacy stack count missing")
-- Build an actual window and click its build list.
SlashCmdList.SIMFOREVER_BUILDS()
local window, button
for _, f in ipairs(frames) do
    if f.name == "SimforeverBuildsWindow" then window = f end
    if type(f.name) == "table" and f.name.text == "Fixture build" and f.scripts.OnClick then button = f end
end
assert(window and window:IsShown() and button)
button.scripts.OnClick()
assert(window.rows[1].name.text:find("Fixture helm", 1, true))
assert(window.rows[6].source.text:find("do not know", 1, true) and window.rows[6].have.text == "Needed")
assert(window.rows[1].check.shown and window.rows[1].have.text == "Wearing it" and not window.rows[6].check.shown, "check marks")
assert(window.progress.text == "3 of 6 items owned" and window.needed.label.text == "Still needed (3)")
window.needed.scripts.OnClick()
assert(window.rows[3]:IsShown() and not window.rows[4]:IsShown(), "only the needed items")
for i = 1, 3 do assert(not window.rows[i].check.shown, "an owned item among the needed") end
window.all.scripts.OnClick()
assert(window.rows[6]:IsShown())
local reloads, oldReload = 0, ReloadUI
ReloadUI = function() reloads = reloads + 1 end
window.reload.scripts.OnClick()
ReloadUI = oldReload
assert(reloads == 1, "the button must load new builds")
local opened = 0
reload.achievementUI = { toggle = function() opened = opened + 1 end }
window.tabs.achievements.scripts.OnClick()
assert(opened == 1 and not window:IsShown(), "achievements must open from the window")
SlashCmdList.SIMFOREVER_BUILDS()
SlashCmdList.SIMFOREVER_BUILDS()
assert(not window:IsShown())
-- Empty and unsupported data both keep the window usable.
SimforeverBuildData = { version = 999 }
SlashCmdList.SIMFOREVER_BUILDS()
assert(window:IsShown() and window.title.text == "Saved builds")
assert(window.empty:IsShown() and not window.all:IsShown(), "an empty list must say what to do")
for _, key in ipairs(names) do _G[key] = old[key] end
print("ok: saved build window, sources, duplicate copies, bank cache, character isolation, guarded events and legacy bags")
