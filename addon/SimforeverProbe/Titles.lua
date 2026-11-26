-- Titles for Simforever's collection leaderboards. The armory shows mounts,
-- pets, achievements and reputations but no titles, so the probe counts the
-- titles each of the player's own characters knows (GetNumTitles, IsTitleKnown
-- and GetTitleName), at login and when the known titles change. A client
-- without those functions records nothing.
local ADDON, ns = ...

local function record()
	if not ns.db then return end
	local guid = ns.api("UnitGUID", "player")
	local count = ns.api("GetNumTitles")
	if not guid or type(count) ~= "number" or count < 1 then return end
	local names = {}
	for i = 1, math.min(count, 1000) do
		if ns.api("IsTitleKnown", i) then
			local name = ns.api("GetTitleName", i)
			names[#names + 1] = type(name) == "string" and name or tostring(i)
		end
	end
	ns.db.titles = ns.db.titles or {}
	ns.db.titles[guid] = { known = #names, names = names, at = ns.api("GetServerTime") or 0 }
end

local f = CreateFrame("Frame")
ns.listen(f, "PLAYER_ENTERING_WORLD")
ns.listen(f, "KNOWN_TITLES_UPDATE")
f:SetScript("OnEvent", record)
