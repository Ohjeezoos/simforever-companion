-- Kill screenshots for the player's world PvP kill page, only when they turn
-- them on with /sfp screenshots on. At an honorable kill, or an enemy player
-- the player can see dying while in combat, outside battlegrounds and arenas,
-- one screenshot is taken and its moment kept. The companion uploads the
-- screenshots taken at those moments, and no others, for a linked account
-- whose kill page is on. The combat log already names the kill itself.
local ADDON, ns = ...

local MAX_SHOTS = 300
local SAME_KILL = 10
local last = {}

local function settings()
	SimforeverProbeSettings = SimforeverProbeSettings or {}
	SimforeverProbeSettings.killShots = SimforeverProbeSettings.killShots or {}
	return SimforeverProbeSettings
end

local function pattern(format)
	if type(format) ~= "string" then return nil end
	local p = format:gsub("([%(%)%.%-%+%[%]%^%$%?%*])", "%%%1")
	p = p:gsub("%%s", "(.-)"):gsub("%%d", "(%%d+)")
	return "^" .. p .. "$"
end
local HONOR = {}
for _, key in ipairs({ "COMBATLOG_HONORGAIN_EXHAUSTION1", "COMBATLOG_HONORGAIN",
	"COMBATLOG_HONORGAIN_NO_RANK_EXHAUSTION1", "COMBATLOG_HONORGAIN_NO_RANK" }) do
	local p = pattern(_G[key])
	if p then HONOR[#HONOR + 1] = p end
end
local AWARD = pattern(_G.COMBATLOG_HONORAWARD)

local function inBattle()
	local _, kind = IsInInstance()
	return kind == "pvp" or kind == "arena"
end

-- One screenshot per kill: the honor message follows the death the client saw.
local function shoot(who)
	local s = settings()
	if not s.killScreenshots or inBattle() then return end
	-- The PC's clock, which names the screenshot file and stamps the combat log.
	local now = (type(time) == "function" and time()) or GetServerTime()
	who = who and who:gsub("%-.*", "") or nil
	if last.at and now - last.at <= SAME_KILL and (not who or not last.who or last.who == who) then return end
	last.at, last.who = now, who
	Screenshot()
	table.insert(s.killShots, now)
	while #s.killShots > MAX_SHOTS do table.remove(s.killShots, 1) end
end

function ns.killScreenshots(on)
	local s = settings()
	if on ~= nil then
		s.killScreenshots = on and true or false
		if ns.settings then pcall(ns.settings.refresh) end
	end
	return s.killScreenshots == true
end

local f = CreateFrame("Frame")
ns.listen(f, "CHAT_MSG_COMBAT_HONOR_GAIN")
ns.listen(f, "UNIT_HEALTH")
f:SetScript("OnEvent", function(_, event, a1)
	if event == "CHAT_MSG_COMBAT_HONOR_GAIN" then
		local message = a1 or ""
		for _, p in ipairs(HONOR) do
			local name = message:match(p)
			if name then return shoot(name) end
		end
		if AWARD and message:match(AWARD) then return shoot(nil) end
	elseif event == "UNIT_HEALTH" and a1 and (a1 == "target" or a1 == "focus" or a1:match("^nameplate%d+$")) then
		-- Read through ns.api: in combat a hidden value must not raise an error.
		if ns.api("UnitIsPlayer", a1) == true and ns.api("UnitCanAttack", "player", a1) == true
			and ns.api("UnitIsDeadOrGhost", a1) == true and ns.api("UnitIsFeignDeath", a1) ~= true
			and ns.api("UnitAffectingCombat", "player") == true then
			local name = ns.api("UnitName", a1)
			if type(name) == "string" then shoot(name) end
		end
	end
end)
