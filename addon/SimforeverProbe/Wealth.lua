-- Gold for Simforever's wealth leaderboard. The combat log never mentions
-- money, so the probe keeps each character's carried gold (GetMoney, in
-- copper) at login and whenever it changes, with one reading a day
-- kept for a history. Only the player's own characters are read.
local ADDON, ns = ...

local DAYS_KEPT = 60

local function record()
	if not ns.db then return end
	local guid = ns.api("UnitGUID", "player")
	local copper = ns.api("GetMoney")
	if not guid or type(copper) ~= "number" then return end
	local now = ns.api("GetServerTime") or 0
	ns.db.wealth = ns.db.wealth or {}
	local w = ns.db.wealth[guid] or { daily = {} }
	ns.db.wealth[guid] = w
	local name, surname = ns.api("UnitName", "player")
	w.name, w.surname, w.copper, w.at = name, surname, copper, now
	w.daily = w.daily or {}
	local day = math.floor(now / 86400)
	local last = w.daily[#w.daily]
	if last and last.day == day then
		last.copper = copper
	else
		w.daily[#w.daily + 1] = { day = day, copper = copper }
		while #w.daily > DAYS_KEPT do table.remove(w.daily, 1) end
	end
end

local f = CreateFrame("Frame")
ns.listen(f, "PLAYER_ENTERING_WORLD")
ns.listen(f, "PLAYER_MONEY")
-- Not at logout: the client answers 0 gold then (recording 27, 27 November: a
-- character with 141 gold read 0 on logging out), and every change of gold
-- already comes as PLAYER_MONEY.
f:SetScript("OnEvent", record)
