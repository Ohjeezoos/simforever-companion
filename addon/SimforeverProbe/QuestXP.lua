-- The experience the completed quests in the log would pay, drawn on the experience bar after what the character has.
-- Off until it is turned on in Settings; while off it listens to nothing and draws nothing.
local _, ns = ...
local S = ns.style
local run, call = S.run, S.call
local Q = { known = {}, opened = {}, overlays = {} }
ns.questXP = Q

local function settings()
    if type(SimforeverProbeSettings) ~= "table" then SimforeverProbeSettings = {} end
    return SimforeverProbeSettings
end
function Q.shown() return settings().questXP == true end

local function number(n) return type(BreakUpLargeNumbers) == "function" and BreakUpLargeNumbers(n) or tostring(n) end

-- A folded group hides its quests from the log's list, so a quest once seen is kept until it leaves the log.
local function read()
    local log, folded = C_QuestLog, false
    local group
    for i = 1, log.GetNumQuestLogEntries() or 0 do
        local info = log.GetInfo(i)
        if info and info.isHeader then
            group = info.headerSortKey or info.title
            if not info.isCollapsed then Q.opened[group] = true
            elseif not Q.opened[group] then folded = true end
        elseif info and info.questID and not info.isHidden and not info.isTask then
            Q.known[info.questID] = true
        end
    end
    local sum, count = 0, 0
    for id in pairs(Q.known) do
        if not log.IsOnQuest(id) then Q.known[id] = nil
        elseif log.IsComplete(id) and not log.IsFailed(id) and (log.GetRequiredMoney(id) or 0) <= GetMoney() then
            local xp = GetQuestLogRewardXP(id) or 0
            count = count + 1
            sum = sum + xp
        end
    end
    return { xp = sum, count = count, folded = folded, have = UnitXP("player"), need = UnitXPMax("player") }
end

local function tooltip()
    local now = Q.now
    if not now or not Q.shown() then return end
    local tip = type(GetAppropriateTooltip) == "function" and GetAppropriateTooltip() or GameTooltip
    if not tip:IsShown() then
        tip:SetOwner(UIParent, "ANCHOR_NONE")
        if type(GameTooltip_SetDefaultAnchor) == "function" then GameTooltip_SetDefaultAnchor(tip, UIParent) end
    end
    tip:AddLine(" ")
    tip:AddDoubleLine("Completed quests: " .. now.count, "+" .. number(now.xp) .. " XP", 1, 0.82, 0, 1, 1, 1)
    local after = now.have + now.xp
    if now.xp > 0 and after >= now.need then
        tip:AddLine("Enough to level up, with " .. number(after - now.need) .. " XP to spare.", 0.6, 0.9, 0.5)
    elseif now.xp > 0 then
        tip:AddLine(("Takes you to %d%% of this level."):format(math.floor(after / now.need * 100)), 0.8, 0.77, 0.7)
    end
    if now.folded then tip:AddLine("Open the folded groups in your quest log once to count those too.", 0.8, 0.77, 0.7, true) end
    tip:Show()
end

local function place(o)
    local now, width = Q.now, o.host:GetWidth() or 0
    if not now or now.xp <= 0 or (now.need or 0) <= 0 or width <= 0 then o.frame:Hide() return end
    local from = math.min(now.have / now.need, 1) * width
    local to = math.min((now.have + now.xp) / now.need, 1) * width
    local long = math.max(to - from, 1)
    o.fill:ClearAllPoints()
    o.fill:SetPoint("TOPLEFT", o.frame, "TOPLEFT", from, 0)
    o.fill:SetPoint("BOTTOMLEFT", o.frame, "BOTTOMLEFT", from, 0)
    o.fill:SetWidth(long)
    o.edge:ClearAllPoints()
    o.edge:SetPoint("TOPRIGHT", o.fill, "TOPRIGHT", 0, 0)
    o.edge:SetPoint("BOTTOMRIGHT", o.fill, "BOTTOMRIGHT", 0, 0)
    local levels = now.have + now.xp >= now.need
    o.text:SetText("+" .. number(now.xp) .. (levels and " XP, level up" or " XP"))
    local wide = o.text:GetStringWidth() or 0
    -- The bar writes its own numbers in the middle: ours give way there.
    local own = o.words and o.words:IsShown() and from < width / 2 + 70 and to > width / 2 - 70
    o.text:SetShown(long > wide + 10 and not own)
    o.frame:Show()
end

local function attach(host, bar, words)
    if not host or Q.overlays[host] then return end
    local frame = CreateFrame("Frame", nil, host)
    frame:SetAllPoints(host)
    local o = { host = host, frame = frame, words = words }
    o.fill = S.block(frame, "ARTWORK", 1, 0.72, 0.1, 0.6)
    o.edge = S.block(frame, "OVERLAY", 1, 0.93, 0.6, 0.95)
    o.edge:SetWidth(2)
    o.text = frame:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
    o.text:SetPoint("CENTER", o.fill, "CENTER", 0, 0)
    Q.overlays[host] = o
    host:HookScript("OnSizeChanged", function() if Q.shown() then pcall(place, o) end end)
    for _, over in ipairs({ bar, bar.ExhaustionTick }) do
        over:HookScript("OnEnter", function() pcall(tooltip) if Q.shown() then pcall(place, o) end end)
        over:HookScript("OnLeave", function() if Q.shown() then pcall(place, o) end end)
    end
end
-- The game's own bar sits in either of two holders; ElvUI brings its own.
local function bars()
    local index = type(StatusTrackingBarInfo) == "table" and StatusTrackingBarInfo.BarsEnum.Experience
    for _, holder in ipairs({ MainStatusTrackingBarContainer or false, SecondaryStatusTrackingBarContainer or false }) do
        local bar = holder and index and holder.bars and holder.bars[index]
        if bar then pcall(attach, bar.StatusBar, bar, bar.OverlayFrame and bar.OverlayFrame.Text) end
    end
    if ElvUI_ExperienceBar then pcall(attach, ElvUI_ExperienceBar, ElvUI_ExperienceBar, ElvUI_ExperienceBar.text) end
end

function Q.refresh()
    Q.now = Q.shown() and run(read) or nil
    if Q.now then bars() end
    for _, o in pairs(Q.overlays) do
        if not Q.now or not pcall(place, o) then call(o.frame, "Hide") end
    end
end
-- The log reports in bursts: one reading for each.
local function soon()
    if Q.waiting then return end
    Q.waiting = true
    local function go() Q.waiting = false Q.refresh() end
    if not (type(C_Timer) == "table" and pcall(C_Timer.After, 0.5, go)) then go() end
end

local EVENTS = { "PLAYER_ENTERING_WORLD", "QUEST_LOG_UPDATE", "QUEST_ACCEPTED", "QUEST_REMOVED", "QUEST_TURNED_IN",
    "PLAYER_XP_UPDATE", "PLAYER_LEVEL_UP", "PLAYER_MONEY" }
local frame = run(CreateFrame, "Frame")
call(frame, "SetScript", "OnEvent", function(_, event, id)
    if event == "QUEST_ACCEPTED" and type(id) == "number" then Q.known[id] = true end
    soon()
end)
local function listen()
    for _, event in ipairs(EVENTS) do call(frame, Q.shown() and "RegisterEvent" or "UnregisterEvent", event) end
end
function Q.setShown(shown)
    settings().questXP = shown and true or false
    listen()
    Q.refresh()
    if ns.settings then run(ns.settings.refresh) end
end
run(ns.onReady, function() if Q.shown() then listen() soon() end end)
