-- Transmog appearances for Simforever's collection leaderboards. The armory
-- has no appearances page, so the probe keeps the counts the game's own
-- appearance collection gives for the player's character: collected and total
-- per category (C_TransmogCollection) and transmog sets (C_TransmogSets), at
-- login, when the collection changes and at logout. It changes no collection
-- filter. A client without those functions records nothing.
local ADDON, ns = ...

local CATEGORIES = 64
-- The game's own names for its appearance categories, for one it answers
-- without a name.
local NAMES = { "Head", "Shoulder", "Back", "Chest", "Shirt", "Tabard", "Wrist", "Hands", "Waist", "Legs", "Feet",
	"Wands", "One-Handed Axes", "One-Handed Swords", "One-Handed Maces", "Daggers", "Fist Weapons", "Shields",
	"Held In Off-hand", "Two-Handed Axes", "Two-Handed Swords", "Two-Handed Maces", "Staves", "Polearms", "Bows",
	"Guns", "Crossbows", "Warglaives" }

local function record()
	if not ns.db then return end
	local guid = ns.api("UnitGUID", "player")
	if not guid or type(ns.lookup("C_TransmogCollection.GetCategoryInfo")) ~= "function" then return end
	local categories, collected, total = {}, 0, 0
	-- Each category on its own: an id the client does not have raises, and that
	-- must not cost the others; one it answers without a name still counts.
	local info = ns.lookup("C_TransmogCollection.GetCategoryInfo")
	local count = ns.lookup("C_TransmogCollection.GetCategoryCollectedCount")
	local totalOf = ns.lookup("C_TransmogCollection.GetCategoryTotal")
	for id = 1, CATEGORIES do
		local okName, name = pcall(info, id)
		local okHave, have = pcall(count or info, id)
		local okAll, all = pcall(totalOf or info, id)
		have = okHave and count and ns.plain(have, "transmog", 1) or nil
		all = okAll and totalOf and ns.plain(all, "transmog", 1) or nil
		if type(have) == "number" and (have > 0 or type(all) == "number" and all > 0) then
			name = okName and type(name) == "string" and name ~= "" and name or NAMES[id] or ("Category " .. id)
			categories[#categories + 1] = { id = id, name = name, collected = have, total = type(all) == "number" and all or nil }
			collected = collected + have
			total = total + (type(all) == "number" and all or 0)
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
