-- Transmog appearances for Simforever's collection leaderboards. The armory
-- has no appearances page, so the probe keeps the counts the game's own
-- appearance collection gives for the player's character: collected and total
-- per category (C_TransmogCollection) and transmog sets (C_TransmogSets), at
-- login, when the collection changes and at logout. It changes no collection
-- filter. A client without those functions records nothing.
local ADDON, ns = ...

local CATEGORIES = 64

local function record()
	if not ns.db then return end
	local guid = ns.api("UnitGUID", "player")
	if not guid or type(ns.lookup("C_TransmogCollection.GetCategoryInfo")) ~= "function" then return end
	local categories, collected, total = {}, 0, 0
	for id = 1, CATEGORIES do
		local name = ns.api("C_TransmogCollection.GetCategoryInfo", id)
		if type(name) == "string" and name ~= "" then
			local have = ns.api("C_TransmogCollection.GetCategoryCollectedCount", id)
			local all = ns.api("C_TransmogCollection.GetCategoryTotal", id)
			if type(have) == "number" then
				categories[#categories + 1] = { id = id, name = name, collected = have, total = type(all) == "number" and all or nil }
				collected = collected + have
				total = total + (type(all) == "number" and all or 0)
			end
		end
	end
	if #categories == 0 then return end
	local entry = { appearances = collected, total = total, categories = categories, at = ns.api("GetServerTime") or 0 }
	local sets, setsTotal = ns.api("C_TransmogSets.GetBaseSetsCounts")
	if type(sets) == "number" then
		entry.sets, entry.setsTotal = sets, setsTotal
	end
	ns.db.transmog = ns.db.transmog or {}
	ns.db.transmog[guid] = entry
end

local f = CreateFrame("Frame")
ns.listen(f, "PLAYER_ENTERING_WORLD")
ns.listen(f, "TRANSMOG_COLLECTION_UPDATED")
ns.listen(f, "PLAYER_LOGOUT")
f:SetScript("OnEvent", record)
