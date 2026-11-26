-- Battleground results for Simforever's battleground ladder. The combat log
-- never says who won, so the final scoreboard and the winner are kept here,
-- once per match: map, level, your faction and home group, and every row the
-- scoreboard shows (name, kills, deaths, damage, healing, objectives). The
-- client's newer scoreboard call gives each player's GUID; the older one is
-- read where it is the only one. Written to disk when the game saves.
local ADDON, ns = ...

local MAX_MATCHES = 200
local current

local function copyStats(stats)
	if type(stats) ~= "table" then return nil end
	local out = {}
	for i, s in ipairs(stats) do
		if type(s) == "table" then
			out[i] = { id = s.pvpStatID, value = s.pvpStatValue, name = s.name }
		end
	end
	return out
end

local function row(i, statCount)
	local info = ns.api("C_PvP.GetScoreInfo", i)
	if type(info) == "table" and info.name then
		return { name = info.name, guid = info.guid, kb = info.killingBlows, hk = info.honorableKills,
			deaths = info.deaths, honor = info.honorGained, faction = info.faction, race = info.raceName,
			class = info.classToken, damage = info.damageDone, healing = info.healingDone,
			stats = copyStats(info.stats) }
	end
	local name, kb, hk, deaths, honor, faction, _, race, _, classToken, damage, healing = ns.api("GetBattlefieldScore", i)
	if not name then return nil end
	local r = { name = name, kb = kb, hk = hk, deaths = deaths, honor = honor, faction = faction, race = race,
		class = classToken, damage = damage, healing = healing }
	if statCount > 0 then
		r.stats = {}
		for s = 1, statCount do r.stats[s] = { value = ns.api("GetBattlefieldStatData", i, s) } end
	end
	return r
end

local function begin()
	local name, kind, _, _, _, _, _, map = ns.api("GetInstanceInfo")
	if kind ~= "pvp" then
		current = nil
		return
	end
	if current and current.map == map and not current.saved then return end
	-- The first return is "Horde" or "Alliance" in every language; the second is translated.
	local faction = ns.api("UnitFactionGroup", "player")
	current = { map = map, name = name, enteredAt = ns.api("GetServerTime"), level = ns.api("UnitLevel", "player"),
		faction = faction, homeGroup = ns.api("GetNumGroupMembers", 1) }
end

local function finish()
	if not current or current.saved or not ns.db then return end
	local winner = ns.api("GetBattlefieldWinner")
	if winner == nil then return end
	local n = ns.api("GetNumBattlefieldScores") or 0
	if n <= 0 then return end
	local statCount = ns.api("GetNumBattlefieldStats") or 0
	local scores = {}
	for i = 1, n do
		local r = row(i, statCount)
		if r then scores[#scores + 1] = r end
	end
	if #scores == 0 then return end
	local statNames
	if statCount > 0 then
		statNames = {}
		for s = 1, statCount do statNames[s] = (ns.api("GetBattlefieldStatInfo", s)) end
	end
	ns.db.battlegrounds = ns.db.battlegrounds or {}
	-- The saved data is shared by every character on the account, so each match
	-- names the character who played it.
	local recorder, recorderName = ns.api("UnitGUID", "player"), ns.api("UnitName", "player")
	table.insert(ns.db.battlegrounds, { recorder = recorder, recorderName = recorderName,
		map = current.map, name = current.name, enteredAt = current.enteredAt,
		endedAt = ns.api("GetServerTime"), runMs = ns.api("GetBattlefieldInstanceRunTime"), winner = winner,
		faction = current.faction, level = current.level, homeGroup = current.homeGroup, scores = scores,
		statNames = statNames, build = ns.build() })
	while #ns.db.battlegrounds > MAX_MATCHES do table.remove(ns.db.battlegrounds, 1) end
	current.saved = true
	if ns.achievements then pcall(ns.achievements.battleground, ns.db.battlegrounds[#ns.db.battlegrounds]) end
end

local f = CreateFrame("Frame")
ns.listen(f, "PLAYER_ENTERING_WORLD")
ns.listen(f, "UPDATE_BATTLEFIELD_SCORE")
ns.listen(f, "UPDATE_BATTLEFIELD_STATUS")
f:SetScript("OnEvent", function(_, event)
	if event == "PLAYER_ENTERING_WORLD" then
		begin()
	elseif event == "UPDATE_BATTLEFIELD_STATUS" then
		-- The match ending changes the status; ask for the final scoreboard.
		if current and not current.saved and ns.api("GetBattlefieldWinner") ~= nil then
			ns.api("RequestBattlefieldScoreData")
		end
	else
		finish()
	end
end)
