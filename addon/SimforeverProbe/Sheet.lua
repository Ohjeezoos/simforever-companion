-- The player's own sheet values that no combat log line states: attack power
-- with its buff split, spell power and crit by school, temporary weapon
-- enchants, the ammunition, the zone and the Well Fed aura's own numbers.
-- Read at each pull, on change at rest, and every two seconds in a fight,
-- where the client may hide them.
local ADDON, ns = ...

-- Complete recordings carry every archived build and the largest already
-- reach 63 of the companion's 64 MiB, so the series stays short.
ns.MAX_SHEETS = 600

local SCHOOLS = { "physical", "holy", "fire", "nature", "frost", "shadow", "arcane" }
-- The two Well Fed auras this client states 1 on; the meal's amount is not on
-- them. Any other aura carrying the same name is read the same way.
local WELL_FED = { [1249519] = true, [1249520] = true, [1249927] = true }

local function spellName(id)
	local name = ns.api("C_Spell.GetSpellName", id)
	if name == nil then
		name = ns.api("GetSpellInfo", id)
	end
	return name
end

local function triple(name)
	local base, pos, neg = ns.api(name, "player")
	if base == nil and pos == nil and neg == nil then
		return nil
	end
	return { base = base, pos = pos, neg = neg, total = ns.sum(base, pos, neg) }
end

local function hand(has, expires, charges, id)
	if has == nil and expires == nil and charges == nil and id == nil then
		return nil
	end
	return { has = has, expiresMs = expires, charges = charges, enchantId = id }
end

-- GetWeaponEnchantInfo names the temporary enchant (a poison, an imbue, a
-- stone) by its SpellItemEnchantment id, with the time left in milliseconds.
local function weapons()
	local fn = ns.lookup("GetWeaponEnchantInfo")
	if type(fn) ~= "function" then
		ns.api("GetWeaponEnchantInfo")
		return nil
	end
	local v = { ns.api("GetWeaponEnchantInfo") }
	local out = {
		mainHand = hand(v[1], v[2], v[3], v[4]),
		offHand = hand(v[5], v[6], v[7], v[8]),
		ranged = hand(v[9], v[10], v[11], v[12]),
	}
	if not (out.mainHand or out.offHand or out.ranged) then
		return nil
	end
	return out
end

local function ammo()
	local slot = ns.api("GetInventorySlotInfo", "AMMOSLOT")
	local known = type(slot) == "number"
	if not known then
		slot = 0
	end
	local out = {
		slot = slot,
		slotKnown = known,
		id = ns.api("GetInventoryItemID", "player", slot),
		count = ns.api("GetInventoryItemCount", "player", slot),
	}
	local link = ns.api("GetInventoryItemLink", "player", slot)
	if link then
		out.itemString = link:match("|H(item[%-?%d:]+)|h")
	end
	return out
end

local function place()
	local _, instanceType, difficulty, _, _, _, _, instanceID = ns.api("GetInstanceInfo")
	local mapID = ns.api("C_Map.GetBestMapForUnit", "player")
	local out = {
		zone = ns.api("GetZoneText"),
		realZone = ns.api("GetRealZoneText"),
		subZone = ns.api("GetSubZoneText"),
		minimapZone = ns.api("GetMinimapZoneText"),
		mapID = mapID,
		instanceID = instanceID,
		instanceType = instanceType,
		difficulty = difficulty,
	}
	if type(mapID) == "number" then
		local info = ns.api("C_Map.GetMapInfo", mapID)
		if type(info) == "table" then
			out.mapType = ns.plain(info.mapType, "C_Map.GetMapInfo", "mapType")
			out.parentMapID = ns.plain(info.parentMapID, "C_Map.GetMapInfo", "parentMapID")
		end
	end
	return out
end

local function tooltipLines(data, name)
	if type(data) ~= "table" or type(data.lines) ~= "table" then
		return nil
	end
	local out = {}
	for i, line in ipairs(data.lines) do
		if type(line) == "table" then
			out[#out + 1] = ns.plain(line.leftText, name, "line" .. i) or false
		end
	end
	return #out > 0 and out or nil
end

local function points(raw, name)
	if type(raw) ~= "table" then
		return nil
	end
	local out = {}
	for i, v in ipairs(raw) do
		out[i] = ns.plain(v, name, "points" .. i) or false
	end
	return #out > 0 and out or nil
end

-- Every helpful aura on the player as its spell id, and for Well Fed its own
-- points, tooltip and description: the meal's amount is stated nowhere else.
-- Auras are read at rest only: in a fight they can be secret and reading them
-- taints the addon.
local function auras()
	local name = "C_UnitAuras.GetAuraDataByIndex"
	if type(ns.lookup(name)) ~= "function" or ns.blocked[name] then
		return nil, nil
	end
	local wellFedName = spellName(1249519)
	local ids, fed = {}, nil
	for i = 1, 80 do
		local raw = ns.api(name, "player", i, "HELPFUL")
		if type(raw) ~= "table" then
			break
		end
		local id = ns.plain(raw.spellId, name, "spellId")
		local label = ns.plain(raw.name, name, "name")
		if type(id) == "number" then
			ids[#ids + 1] = id
		end
		if (id and WELL_FED[id]) or (label and wellFedName and label == wellFedName) then
			local instance = ns.plain(raw.auraInstanceID, name, "auraInstanceID")
			local tip
			if instance then
				tip = tooltipLines(ns.api("C_TooltipInfo.GetUnitBuffByAuraInstanceID", "player", instance, "HELPFUL"),
					"C_TooltipInfo.GetUnitBuffByAuraInstanceID")
			end
			if not tip then
				tip = tooltipLines(ns.api("C_TooltipInfo.GetUnitAura", "player", i, "HELPFUL"), "C_TooltipInfo.GetUnitAura")
			end
			local description = id and ns.api("C_Spell.GetSpellDescription", id)
			if description == nil and id then
				description = ns.api("GetSpellDescription", id)
			end
			fed = fed or {}
			fed[#fed + 1] = {
				spellId = id,
				name = label,
				points = points(raw.points, name),
				tooltip = tip,
				description = description,
				duration = ns.plain(raw.duration, name, "duration"),
				expirationTime = ns.plain(raw.expirationTime, name, "expirationTime"),
			}
		end
	end
	table.sort(ids)
	return ids, fed
end

function ns.sheetReading(reason)
	local inCombat = ns.api("InCombatLockdown") == true
	local reading = {
		reason = reason,
		at = ns.now(),
		clock = ns.api("GetTime"),
		localTime = ns.api("date", "%Y-%m-%d %H:%M:%S"),
		session = ns.sessionID,
		fight = ns.currentFight and ns.currentFight.id,
		snapshot = ns.currentSnapshot,
		guid = ns.api("UnitGUID", "player"),
		level = ns.api("UnitLevel", "player"),
		inCombat = inCombat,
		attackPower = triple("UnitAttackPower"),
		rangedAttackPower = triple("UnitRangedAttackPower"),
		spellPower = {},
		crit = {
			melee = ns.api("GetCritChance"),
			ranged = ns.api("GetRangedCritChance"),
			spell = {},
		},
		weapons = weapons(),
		ammo = ammo(),
		place = place(),
	}
	for i, school in ipairs(SCHOOLS) do
		reading.spellPower[school] = ns.api("GetSpellBonusDamage", i)
		if i > 1 then
			reading.crit.spell[school] = ns.api("GetSpellCritChance", i)
		end
	end
	reading.spellPower.healing = ns.api("GetSpellBonusHealing")
	if not inCombat then
		reading.auras, reading.wellFed = auras()
	end
	return reading
end

-- True when the client let any of the values a fight can hide through.
local function readable(r)
	local ap, rap = r.attackPower or {}, r.rangedAttackPower or {}
	if ap.total or rap.total or r.crit.melee or r.crit.ranged then
		return true
	end
	for _, w in pairs(r.weapons or {}) do
		if w.enchantId or w.expiresMs then return true end
	end
	for _, v in pairs(r.spellPower) do
		if v ~= nil then return true end
	end
	return false
end

-- What a reading says, without its stamps. A temporary enchant's time left
-- and the ammunition's count fall with every reading, so they are not a
-- change; the enchant's id and charges and the ammunition's item are.
local UNCHANGING = { expiresMs = true, count = true }
local function signature(r)
	local parts = {}
	local function add(v)
		if type(v) ~= "table" then
			parts[#parts + 1] = tostring(v)
			return
		end
		local keys = {}
		for k in pairs(v) do
			if not UNCHANGING[k] then keys[#keys + 1] = k end
		end
		table.sort(keys, function(a, b) return tostring(a) < tostring(b) end)
		for _, k in ipairs(keys) do
			parts[#parts + 1] = tostring(k)
			add(v[k])
		end
	end
	for _, key in ipairs({ "guid", "level", "inCombat", "attackPower", "rangedAttackPower", "spellPower", "crit",
		"weapons", "ammo", "place", "auras", "wellFed" }) do
		parts[#parts + 1] = key
		add(r[key])
	end
	return table.concat(parts, "|")
end

local lastSignature

-- A reading kept in the series, unless nothing in it changed since the last.
-- Returns the kept row (nil when not kept) and the reading.
function ns.sheet(reason, always)
	if not ns.db or not ns.db.recording then
		return nil
	end
	local r = ns.sheetReading(reason)
	-- The snapshots keep the aura list; the series keeps Well Fed alone.
	r.auras = nil
	if r.inCombat and not readable(r) then
		return nil, r
	end
	local s = signature(r)
	if not always and s == lastSignature then
		return nil, r
	end
	lastSignature = s
	ns.db.sheets = ns.db.sheets or {}
	ns.push(ns.db.sheets, r, ns.MAX_SHEETS)
	return r, r
end

-- The pull's reading travels with the pull row (ns.recordPull) as `own`.
function ns.pullSheet(reason)
	if not ns.db or not ns.db.recording then
		return nil
	end
	return ns.sheetReading(reason)
end

local fight
local ticker

local function sample()
	if not fight then
		return
	end
	fight.samples = fight.samples + 1
	local _, r = ns.sheet("fight")
	if r and readable(r) then
		fight.readable = fight.readable + 1
	end
end

local function startFight()
	fight = { samples = 0, readable = 0, id = ns.currentFight and ns.currentFight.id }
	if ticker and ticker.Cancel then
		ticker:Cancel()
	end
	ticker = nil
	if C_Timer and C_Timer.NewTicker then
		ticker = C_Timer.NewTicker(2, sample)
	end
end

local function endFight()
	if ticker and ticker.Cancel then
		ticker:Cancel()
	end
	ticker = nil
	local done = fight
	fight = nil
	local r = ns.sheet("player_regen_enabled", done ~= nil)
	if r and done then
		r.fightSamples, r.fightReadable, r.fightId = done.samples, done.readable, done.id
	end
end

local pending
local function soon(reason)
	if pending or fight then
		return
	end
	pending = true
	C_Timer.After(0.5, function()
		pending = nil
		if not fight then
			ns.sheet(reason)
		end
	end)
end

local f = CreateFrame("Frame")
ns.onReady(function()
	for _, e in ipairs({
		"PLAYER_REGEN_DISABLED",
		"PLAYER_REGEN_ENABLED",
		"PLAYER_ENTERING_WORLD",
		"UNIT_AURA",
		"UNIT_INVENTORY_CHANGED",
		"PLAYER_EQUIPMENT_CHANGED",
		"UNIT_ATTACK_POWER",
		"UNIT_RANGED_ATTACK_POWER",
		"PLAYER_DAMAGE_DONE_MODS",
		"ZONE_CHANGED",
		"ZONE_CHANGED_INDOORS",
		"ZONE_CHANGED_NEW_AREA",
	}) do
		ns.listen(f, e)
	end
end)

f:SetScript("OnEvent", function(_, event, unit)
	if event == "PLAYER_REGEN_DISABLED" then
		startFight()
		return
	elseif event == "PLAYER_REGEN_ENABLED" then
		endFight()
		return
	end
	if (event == "UNIT_AURA" or event == "UNIT_INVENTORY_CHANGED" or event == "UNIT_ATTACK_POWER"
		or event == "UNIT_RANGED_ATTACK_POWER") and unit ~= "player" then
		return
	end
	soon(event:lower())
end)
