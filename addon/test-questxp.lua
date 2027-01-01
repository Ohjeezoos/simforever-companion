local root = ... or ""
local client = assert(loadfile(root .. "test-frames.lua"))()
local function setup(saved)
    local env = client()
    env.SimforeverProbeSettings = saved or false
    local quests = {}
    env.entries = {}
    env.money, env.xp, env.need = 0, 400, 1000
    env.UnitXP = function() return env.xp end
    env.UnitXPMax = function() return env.need end
    env.GetMoney = function() return env.money end
    env.GetQuestLogRewardXP = function(id) return quests[id].xp end
    env.C_QuestLog = { GetNumQuestLogEntries = function() return #env.entries end,
        GetInfo = function(i) return env.entries[i] end,
        IsOnQuest = function(id) return quests[id] ~= nil end, IsComplete = function(id) return quests[id].done == true end,
        IsFailed = function(id) return quests[id].failed == true end, GetRequiredMoney = function(id) return quests[id].price or 0 end }
    env.StatusTrackingBarInfo = { BarsEnum = { Experience = 4 } }
    local bar = env.CreateFrame("Frame"); bar:SetSize(1000, 14)
    bar.StatusBar = env.CreateFrame("StatusBar", nil, bar); bar.StatusBar:SetSize(1000, 14)
    bar.OverlayFrame = { Text = bar:CreateFontString() }; bar.OverlayFrame.Text:Hide()
    bar.ExhaustionTick = env.CreateFrame("Button", nil, bar)
    env.MainStatusTrackingBarContainer = { bars = { [4] = bar } }
    env.SecondaryStatusTrackingBarContainer = false
    env.ElvUI_ExperienceBar = false
    env.tip = { lines = {}, IsShown = function(t) return t.shown end, Show = function(t) t.shown = true end, SetOwner = function() end,
        AddLine = function(t, a) t.lines[#t.lines + 1] = a end, AddDoubleLine = function(t, a, b) t.lines[#t.lines + 1] = a .. " " .. b end }
    env.GameTooltip = env.tip
    local ns = { onReady = function(fn) fn() end, log = function() end }
    for _, name in ipairs({ "Secret.lua", "Style.lua", "QuestXP.lua", "Settings.lua" }) do
        local keep = ns.onReady
        assert(loadfile(root .. "SimforeverProbe/" .. name, "t", env))("SimforeverProbe", ns)
        ns.onReady = keep
    end
    local function settle() local due = env.timers; env.timers = {}; for _, fn in ipairs(due) do fn() end end
    return ns, env, quests, bar, settle
end
local function near(a, b) return math.abs(a - b) < 0.01 end

-- Off by default: no events, nothing drawn, even with quests to turn in.
local ns, env, quests, bar, settle = setup(nil)
quests[1] = { xp = 150, done = true }; quests[2] = { xp = 50, done = true }; quests[3] = { xp = 999 }
quests[4] = { xp = 999, done = true, failed = true }; quests[5] = { xp = 70, done = true, price = 500 }
env.entries = { { isHeader = true, title = "Zone" }, { questID = 1 }, { questID = 2 }, { questID = 3 }, { questID = 4 }, { questID = 5 },
    { questID = 6, isHidden = true } }
quests[6] = { xp = 999, done = true }
assert(not ns.questXP.shown(), "must start off")
env.fire("QUEST_LOG_UPDATE"); settle()
assert(next(ns.questXP.overlays) == nil and #(env.events.QUEST_LOG_UPDATE or {}) == 0, "off must cost nothing")

-- On from Settings: complete ones only, without failed, hidden or unaffordable ones.
ns.settings.open()
local check = ns.settings.checks.questXP
assert(check.checked == false)
check.scripts.OnClick(check)
assert(check.checked and env.SimforeverProbeSettings.questXP == true)
local o = assert(ns.questXP.overlays[bar.StatusBar])
assert(ns.questXP.now.xp == 200 and ns.questXP.now.count == 2)
assert(o.frame:IsShown() and near(o.fill.points[1][4], 400) and near(o.fill.width, 200))
assert(o.text.text == "+200 XP" and o.text:IsShown())
-- The bar's own words in the middle win.
bar.OverlayFrame.Text:Show(); bar.scripts.OnEnter(bar)
assert(not o.text:IsShown() and o.frame:IsShown())
assert(env.tip.lines[2] == "Completed quests: 2 +200 XP" and env.tip.lines[3] == "Takes you to 60% of this level.")
bar.OverlayFrame.Text:Hide(); bar.scripts.OnLeave(bar)
assert(o.text:IsShown())
-- Money in hand makes the quest that asks for it count; a burst of events reads once.
env.money = 500
for _ = 1, 5 do env.fire("QUEST_LOG_UPDATE") end
assert(#env.timers == 1); settle()
assert(ns.questXP.now.xp == 270)
-- A folded group keeps what was seen; a quest turned in leaves.
env.entries = { { isHeader = true, title = "Zone", isCollapsed = true } }
quests[2] = nil
env.fire("QUEST_TURNED_IN"); settle()
assert(ns.questXP.now.xp == 220 and not ns.questXP.now.folded)
env.entries[2] = { isHeader = true, title = "Never opened", isCollapsed = true }
env.fire("QUEST_LOG_UPDATE"); settle()
env.tip.lines = {}; bar.ExhaustionTick.scripts.OnEnter(bar.ExhaustionTick)
assert(ns.questXP.now.folded and env.tip.lines[4]:find("folded groups", 1, true))
-- Past the level: the bar fills to its end and says so.
quests[1].xp = 900
env.fire("PLAYER_XP_UPDATE"); settle()
assert(near(o.fill.points[1][4] + o.fill.width, 1000) and o.text.text == "+970 XP, level up")
env.tip.lines = {}; bar.scripts.OnEnter(bar)
assert(env.tip.lines[3] == "Enough to level up, with 370 XP to spare.")
-- Nothing to turn in, then off again.
quests[1].done = false; quests[5].done = false
env.fire("QUEST_LOG_UPDATE"); settle()
assert(not o.frame:IsShown())
quests[1].done = true
check.scripts.OnClick(check)
assert(not ns.questXP.shown() and not o.frame:IsShown() and #env.events.QUEST_LOG_UPDATE == 0)
env.tip.lines = {}; bar.scripts.OnEnter(bar)
assert(#env.tip.lines == 0, "off must leave the tooltip alone")
-- Kept between sessions, on another interface's bar, and quiet on a client without these calls.
local kept, other, held, _, later = setup({ questXP = true })
held[1] = { xp = 100, done = true }; other.entries = { { questID = 1 } }
other.MainStatusTrackingBarContainer = false
other.ElvUI_ExperienceBar = other.CreateFrame("StatusBar"); other.ElvUI_ExperienceBar:SetSize(300, 10)
later()
assert(kept.questXP.overlays[other.ElvUI_ExperienceBar].frame:IsShown())
local bare, none = setup(nil)
none.C_QuestLog = false
bare.questXP.setShown(true)
assert(bare.questXP.shown() and bare.questXP.now == nil)
print("ok: quest experience is opt-in, counts only what can be turned in, and survives folded groups and other bars")
