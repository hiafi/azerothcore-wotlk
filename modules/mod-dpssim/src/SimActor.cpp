/*
 * This file is part of the AzerothCore Project. See AUTHORS file for Copyright information
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License as published by the
 * Free Software Foundation; either version 2 of the License, or (at your
 * option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 * FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for
 * more details.
 *
 * You should have received a copy of the GNU General Public License along
 * with this program. If not, see <http://www.gnu.org/licenses/>.
 */

#include "SimActor.h"
#include "DatabaseEnv.h"
#include "DeathKnightMechanics.h"
#include "HeroAbilities.h"
#include "HeroMechanics.h"
#include "HeroProfileRules.h"
#include "HeroProfileStore.h"
#include "Log.h"
#include "Map.h"
#include "MapMgr.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "ObjectMgr.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "World.h"
#include "WorldSession.h"
#include <atomic>
#include <map>
#include <vector>

namespace
{
    std::atomic<uint32> s_nextSimGuidOffset{0};
    std::atomic<uint32> s_saveAttempts{0};

    // Gear refused for lack of Dual Wield at Create() time, per actor (low guid), in the order the profile listed it.
    // SimBot::Create() hands it back through SimActor::EquipDeferredGear() once the class spells are taught. A run
    // builds one actor at a time on the map thread; the entry is erased when it is retried (or with the actor).
    std::map<ObjectGuid::LowType, std::vector<uint32>> s_deferredGear;

    // Dual Wield (spell 674, learned from the trainer by a shaman, hunter or warrior) is the spell whose passive effect
    // sets Unit::CanDualWield()
    constexpr uint32 SPELL_DUAL_WIELD = 674;

    // True for the refusal a missing Dual Wield produces, which Create() defers instead of reporting. Player::
    // CanEquipItem() has two forms of it: an off-hand-only weapon (INVTYPE_WEAPONOFFHAND) is refused with
    // EQUIP_ERR_CANT_DUAL_WIELD, but a one-hand weapon (INVTYPE_WEAPON) gets no off-hand slot offered at all while
    // !CanDualWield() (Player::FindEquipSlot()), so with the main hand filled there is no slot and the refusal is
    // EQUIP_ERR_ITEM_CANT_BE_EQUIPPED. Any other refusal (wrong class, level, a slot taken) stays an error.
    bool IsMissingDualWield(Player const* player, ItemTemplate const* proto, InventoryResult result)
    {
        if (player->CanDualWield())
            return false;

        if (result == EQUIP_ERR_CANT_DUAL_WIELD)
            return true;

        return result == EQUIP_ERR_ITEM_CANT_BE_EQUIPPED && proto->Class == ITEM_CLASS_WEAPON;
    }

    // Classless Hero HC10 WP-D: a sim actor never logs in, so the login grants a Hero gets from core scripts are run
    // here by hand. The weapon and armor proficiencies (every weapon its SkillRaceClassInfo rows allow, Leather, Mail,
    // Plate, Shield and Dual Wield, decisions 6A and 28A) live only in Custom_WeaponProficiency's OnPlayerLogin
    // (custom_weapon_proficiency.cpp), which exposes no function, so that one hook is called through the PlayerScript
    // registry by its script name: the exact code a login runs, and only that script (OnPlayerLogin of every script
    // would also run the other modules' login work). A missing script fails the actor rather than siming a Hero
    // without its proficiencies.
    constexpr char const* HERO_PROFICIENCY_LOGIN_SCRIPT = "Custom_WeaponProficiency";

    bool RunPlayerLoginScript(Player* player, std::string const& scriptName)
    {
        for (auto const& [scriptId, script] : ScriptRegistry<PlayerScript>::ScriptPointerList)
        {
            if (script->GetName() != scriptName)
                continue;

            script->OnPlayerLogin(player);
            return true;
        }

        LOG_ERROR("server.dpssim", "mod-dpssim: SimActor::Create() - no PlayerScript named '{}' is registered, so a "
            "Hero actor cannot get its login grants.", scriptName);
        return false;
    }
}

uint32 SimActor::GetSaveAttempts()
{
    return s_saveAttempts.load();
}

void SimActor::NoteSaveAttempt(ObjectGuid guid)
{
    ++s_saveAttempts;
    LOG_ERROR("server.dpssim", "mod-dpssim: Player::SaveToDB() entered for sim actor {} - a save path the sim "
        "was meant to rule out is live (rows land in the throwaway sim characters DB); find the caller.",
        guid.ToString());
}

void SimActor::EquipDeferredGear(Player* player)
{
    if (!player)
        return;

    auto const found = s_deferredGear.find(player->GetGUID().GetCounter());
    if (found == s_deferredGear.end())
        return;

    std::vector<uint32> const itemIds = std::move(found->second);
    s_deferredGear.erase(found);

    // Learning Dual Wield casts its passive, which turns CanDualWield() on. The same safety net PlayerbotFactory::
    // InitTalentsTree() has for a shaman, in case the passive did not run for this actor
    if (player->HasSpell(SPELL_DUAL_WIELD) && !player->CanDualWield())
        player->SetCanDualWield(true);

    for (uint32 const itemId : itemIds)
    {
        uint16 dest = 0;
        InventoryResult const result = player->CanEquipNewItem(NULL_SLOT, dest, itemId, false);
        if (result != EQUIP_ERR_OK)
        {
            LOG_ERROR("server.dpssim",
                "mod-dpssim: SimActor::EquipDeferredGear() - could not equip item {} even after the class spells were "
                "taught (InventoryResult {}; or its slot is already filled by an earlier item in GearItemIds).",
                itemId, uint32(result));
            continue;
        }

        player->EquipNewItem(dest, itemId, true);
        player->AutoUnequipOffhandIfNeed();
    }

    // The gear's stats and the off-hand's damage are applied by the equip itself; the sheet is rebuilt once more so
    // the health and mana the actor starts the run with match the finished gear
    player->UpdateAllStats();
    player->SetFullHealth();
    player->SetPower(POWER_MANA, player->GetMaxPower(POWER_MANA));
}

SimActor::~SimActor()
{
    // A path that never reaches SimBot::Create() never retries: report the items it would have dropped silently, as
    // the first pass reported every refusal before
    if (auto const leftover = s_deferredGear.find(_guidLow); leftover != s_deferredGear.end())
    {
        for (uint32 const itemId : leftover->second)
            LOG_ERROR("server.dpssim",
                "mod-dpssim: SimActor - could not equip item {}: Dual Wield is not learned and SimBot::Create() did "
                "not run to teach it.", itemId);

        s_deferredGear.erase(leftover);
    }

    // WorldSession::LogoutPlayer() is the one correct teardown path for a live Player - it runs
    // the full script-hook chain (OnPlayerBeforeLogout et al - real modules like mod-dungeon-clear
    // depend on this firing before the Player disappears), CleanupsBeforeDelete(), and
    // Map::RemovePlayerFromMap(), and it deletes _player itself (see its "pointer already
    // deleted" comment before SetPlayer(nullptr)).
    //
    // Do NOT also delete _player here: an earlier version of this destructor did exactly that,
    // then called `delete _session`, whose own destructor unconditionally calls LogoutPlayer(true)
    // again on the (now-dangling) _player pointer - script hooks like DcSpectator::Stop() dereference
    // it and it crashes. Calling LogoutPlayer(false) ourselves first (save=false, since this actor
    // was never in the characters table - see Create()'s "zero SQL" construction) leaves _session's
    // own _player null, so ~WorldSession()'s internal LogoutPlayer(true) call becomes a no-op guard
    // hit rather than a second teardown.
    //
    // redirecting=true (LogoutPlayer's second param) skips its `if (!redirecting)` block -
    // SendFriendStatus/RemovePlayerSocial (via sSocialMgr) and the OnPlayerLogout hook. Required,
    // not just an optimization: SendFriendStatus dereferences player->GetSocial(), which is only
    // ever populated by a real DB login's _LoadSocialList() (Player::m_social defaults to
    // nullptr - see Player.cpp) - this synthetic actor never runs that, so without redirecting=true
    // SocialMgr::GetFriendInfo() null-derefs and crashes. OnPlayerBeforeLogout (the hook
    // DcSpectator::Stop needs) fires unconditionally earlier in LogoutPlayer, before this guard -
    // skipping the redirecting-guarded block does not skip that.
    if (_session && _session->GetPlayer())
        _session->LogoutPlayer(false, true);

    delete _session;
}

bool SimActor::Create(Config const& config)
{
    // Nothing may persist this actor. Player::Update() autosaves every PlayerSaveInterval ms of Update time (the
    // sim feeds it sim time, so a 10-iteration batch crosses the default 15 minutes) and the actor has no
    // `characters` row, so the save wrote its child tables (talents, spells, actions, ...) as orphans under a guid
    // the live server later handed to a real character. Player's constructor snapshots both values, so set them
    // before `new Player`. 0 disables the autosave timer (`if (m_nextSave)`) and the additional-save timer.
    sWorld->setIntConfig(CONFIG_INTERVAL_SAVE, 0);
    sWorld->setIntConfig(CONFIG_ADDITIONAL_SAVES, 0);

    _guidLow = SIM_GUID_BASE + s_nextSimGuidOffset++;

    // accountId 0, no name, no socket: a null socket makes the session headless, which
    // WorldSession's constructor special-cases (no LoginDatabase touch, m_Address = "headless") -
    // see the Phase 0 spike write-up in the plan doc.
    _session = new WorldSession(0, "", 0x0, nullptr, SEC_PLAYER, EXPANSION_WRATH_OF_THE_LICH_KING,
        time_t(0), LOCALE_enUS, 0, false, false, 0);

    // A Hero twin (HeroProfileClass) is created as class 10; a Hero can be any of the ten races, so the profile's race
    // is valid. Player::Create() has no creation gate (Hero::MayCreateCharacter runs only from the create packet).
    bool const hero = config.HeroProfileClass != 0;
    if (hero && !ai::hero_profile::IsValidProfileClass(config.HeroProfileClass))
    {
        LOG_ERROR("server.dpssim", "mod-dpssim: SimActor::Create() - Hero profile class {} is not a stock playable "
            "class.", config.HeroProfileClass);
        return false;
    }

    uint8 const createClass = hero ? Hero::CLASS_HERO : config.Class;
    CharacterCreateInfo createInfo(config.Name, config.Race, createClass, config.Gender,
        /*skin*/0, /*face*/0, /*hairStyle*/0, /*hairColor*/0, /*facialHair*/0);

    _player = new Player(_session);
    _player->GetMotionMaster()->Initialize();
    if (!_player->Create(_guidLow, &createInfo))
    {
        LOG_ERROR("server.dpssim", "mod-dpssim: SimActor::Create() - Player::Create() failed (race {}, class {}) - check the race/class combo is valid.",
            config.Race, createClass);
        delete _player;
        _player = nullptr;
        delete _session;
        _session = nullptr;
        return false;
    }

    _session->SetPlayer(_player);
    _player->setCinematic(2);
    _player->SetAtLoginFlag(AT_LOGIN_NONE);

    // The Hero's profile class, before anything reads PlayerbotAI::BotClass() (the factory and the AI, from
    // SimBot::Create()). Memory only: the sim shares the live Classic playerbots DB and must never write it. The guid
    // is the sim's own reserved one, never a real character's, and is never reused within the process.
    if (hero)
    {
        HeroProfileStore::Instance().SetMemoryOnly(_guidLow, config.HeroProfileClass);
        if (HeroProfileStore::Instance().Get(_guidLow) != config.HeroProfileClass)
        {
            LOG_ERROR("server.dpssim", "mod-dpssim: SimActor::Create() - the Hero profile class {} was not stored.",
                config.HeroProfileClass);
            return false;
        }
    }

    // GiveLevel() takes the character from its level-1 creation baseline to Config.Level using
    // the same PlayerLevelInfo/PlayerClassLevelInfo tables a real level-up uses, ending with a
    // full UpdateAllStats()/SetFullHealth()/full-mana call already built in.
    _player->GiveLevel(config.Level);
    _player->InitTalentForLevel();

    // A Hero's weapon and armor proficiencies, which a Hero gets at login (see RunPlayerLoginScript()): after the level
    // (a weapon skill's maximum follows it) and before the gear, so plate, a shield and an off-hand weapon (Dual Wield,
    // 28A) equip on the first pass. A stock actor gets its skills from creation and the gear loop below, as before.
    if (hero && !RunPlayerLoginScript(_player, HERO_PROFICIENCY_LOGIN_SCRIPT))
        return false;

    // Gear first, then synthetic stat top-ups, then bake everything in with one final
    // UpdateAllStats() - see SimProfile.h's Profile::GearItemIds/SpellPower/CombatRatings for why
    // this ordering (gear before synthetic top-ups, so a profile can layer a top-up on top of a
    // real gear baseline rather than one silently overwriting the other's contribution).
    //
    // A profile that lists gear replaces the whole starter outfit Player::Create() equipped (a paladin's
    // starter two-hander 2361 once blocked the profile's axe). Clearing it first lets each profile item take
    // the first free slot in order - main hand before off-hand, ring 1 before ring 2 - with no starter item
    // in the way. The starter items are new and not yet in world, so destroying them sends nothing.
    if (!config.GearItemIds.empty())
        for (uint8 slot = EQUIPMENT_SLOT_START; slot < EQUIPMENT_SLOT_END; ++slot)
            if (_player->GetItemByPos(INVENTORY_SLOT_BAG_0, slot))
                _player->DestroyItem(INVENTORY_SLOT_BAG_0, slot, true);

    for (uint32 const itemId : config.GearItemIds)
    {
        ItemTemplate const* proto = sObjectMgr->GetItemTemplate(itemId);
        if (!proto)
        {
            LOG_ERROR("server.dpssim", "mod-dpssim: SimActor::Create() - gear item {} does not exist.", itemId);
            continue;
        }

        // A profile names the gear it wants worn, so grant the item's skill first (2026-10-05, RetPaladinSim):
        // a fresh paladin has no Two-Handed Axes, and gets Plate only from the level-40 trainer, which runs
        // later (SimBot::Create()). Weapons go to the level cap, since a lower skill also raises the target's
        // block/dodge/parry chance; armor proficiencies are fixed-value skills, granted the core's own way.
        if (uint32 const skill = proto->GetSkill())
        {
            if (proto->Class == ITEM_CLASS_WEAPON)
            {
                uint16 const maxValue = _player->GetMaxSkillValueForLevel();
                uint16 const step = _player->GetSkillValue(skill) ? _player->GetSkillStep(skill) : 1;
                _player->SetSkill(skill, step, maxValue, maxValue);
            }
            else if (!_player->HasSkill(skill))
                _player->LearnDefaultSkill(skill, 0);
        }

        // Equip explicitly rather than StoreNewItemInBestSlots(): that call drops an unequippable item into
        // the bags and still returns true, which once left a Ret profile swinging unarmed with no error.
        // Dual Wield and Titan's Grip are learned later (SimBot::Create()), so a second weapon only fits
        // here for a class that starts with Dual Wield (rogue, death knight); for the others it is deferred
        // (EquipDeferredGear() tries it again after the spells are taught) and only a second refusal is logged.
        uint16 dest = 0;
        InventoryResult const result = _player->CanEquipNewItem(NULL_SLOT, dest, itemId, false);
        if (IsMissingDualWield(_player, proto, result))
        {
            s_deferredGear[_guidLow].push_back(itemId);
            continue;
        }

        if (result != EQUIP_ERR_OK)
        {
            LOG_ERROR("server.dpssim",
                "mod-dpssim: SimActor::Create() - could not equip item {} (InventoryResult {}; or its slot is "
                "already filled by an earlier item in GearItemIds).", itemId, uint32(result));
            continue;
        }

        _player->EquipNewItem(dest, itemId, true);
        // Same follow-up StoreNewItemInBestSlots() did: a two-hander displaces an off-hand listed earlier
        _player->AutoUnequipOffhandIfNeed();
    }

    for (auto const& [combatRating, value] : config.CombatRatings)
    {
        if (value != 0)
            _player->ApplyRatingMod(CombatRating(combatRating), value, true);
    }

    for (auto const& [stat, value] : config.Stats)
    {
        if (value != 0.0f)
        {
            // Same two-call sequence a real item's ITEM_MOD_STRENGTH/AGILITY/STAMINA/INTELLECT/
            // SPIRIT stat uses (Player::_ApplyItemBonuses()) - HandleStatFlatModifier() bumps the
            // base value the UpdateAllStats() call below rebuilds from; UpdateStatBuffMod()
            // refreshes the buff-mod field HandleStatFlatModifier() doesn't touch itself.
            // UNIT_MOD_STAT_STRENGTH..SPIRIT are contiguous in Stats enum order (Unit.h's own
            // comment on the enum says as much), so offsetting from UNIT_MOD_STAT_STRENGTH by the
            // Stats index reaches the right UnitMods without a second lookup table.
            _player->HandleStatFlatModifier(UnitMods(UNIT_MOD_STAT_STRENGTH + stat), BASE_VALUE, value, true);
            _player->UpdateStatBuffMod(Stats(stat));
        }
    }

    if (config.AttackPower != 0)
    {
        // A real item's single ITEM_MOD_ATTACK_POWER stat bumps both at once
        // (Player::_ApplyItemBonuses()'s own case) - mirrored here rather than picking one.
        _player->HandleStatFlatModifier(UNIT_MOD_ATTACK_POWER, TOTAL_VALUE, float(config.AttackPower), true);
        _player->HandleStatFlatModifier(UNIT_MOD_ATTACK_POWER_RANGED, TOTAL_VALUE, float(config.AttackPower), true);
    }

    if (config.SpellPower != 0)
    {
        // ApplySpellPowerBonus() only bumps the internal m_baseSpellPower accumulator - the
        // UpdateAllStats() call below is what actually bakes it into the damage formula
        // (Unit::SpellBaseDamageBonusDone() reads m_baseSpellPower fresh each time it's called
        // from UpdateSpellDamageAndHealingBonus()).
        _player->ApplySpellPowerBonus(config.SpellPower, true);
    }

    // A real login turns stat recalculation on once the character is loaded (PlayerStorage.cpp, LoadFromDB). The sim
    // builds its character with Player::Create() and never goes through that, so without this every later stat
    // change (%-stat and attack power talents, buffs, forms, stances, stat procs) would be silently dropped:
    // Unit::UpdateUnitMod() only recalculates while CanModifyStats() is true.
    _player->SetCanModifyStats(true);
    _player->UpdateAllStats();
    _player->SetFullHealth();
    _player->SetPower(POWER_MANA, _player->GetMaxPower(POWER_MANA));

    if (config.HasPosition)
    {
        // Another map than the race's start map: Player::Create() set the start map, and nothing is in the world yet,
        // so the map can still be swapped (WorldObject::SetMap asserts both)
        if (config.MapId != Config::MAP_ID_START_MAP && config.MapId != _player->GetMapId())
        {
            Map* map = sMapMgr->CreateMap(config.MapId, _player);
            if (!map)
            {
                LOG_ERROR("server.dpssim", "mod-dpssim: SimActor::Create() - map {} could not be created.",
                    config.MapId);
                return false;
            }

            _player->ResetMap();
            _player->SetMap(map);
        }

        _player->Relocate(config.PositionX, config.PositionY, config.PositionZ, config.PositionO);
    }

    ObjectAccessor::AddObject(_player);
    if (!_player->GetMap()->AddPlayerToMap(_player))
    {
        LOG_ERROR("server.dpssim", "mod-dpssim: SimActor::Create() - AddPlayerToMap() failed.");
        return false;
    }

    // The rest of a Hero's login, in the world as at a real login: Custom_HeroAbilities syncs the class lines
    // (Hero::Abilities::SyncLines, which also re-grants the system spells) and Custom_HeroClass grants Rune Haste and
    // the Obliterate disease guard (custom_hero_class.cpp). The same calls those hooks make. The profile class's kit
    // comes later, from the factory in SimBot::Create() (Hero::Abilities::LearnAllAvailable, which syncs again).
    if (hero)
    {
        Hero::Abilities::SyncLines(_player);
        DeathKnight::EnsureHeroRuneHaste(_player);
        DeathKnight::EnsureHeroObliterateGuard(_player, 0);
    }

    // The resulting melee attack power and main-hand item, so a profile's AttackPower top-up can be
    // calibrated against an in-game character sheet. Logged before SimBot::Create() spends talents, so a
    // talent that raises Strength or attack power isn't in this figure yet.
    Item const* mainHand = _player->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_MAINHAND);
    LOG_INFO("server.dpssim",
        "mod-dpssim: SimActor created - '{}' (race {}, class {}{}, level {}), map {}, spellPower {}, attackPower {}, "
        "{} gear item(s), {} synthetic rating(s), {} synthetic stat(s); total melee attack power {}, main hand {}.",
        config.Name, config.Race, config.Class, hero ? " as a Hero" : "", config.Level, _player->GetMapId(),
        config.SpellPower, config.AttackPower, config.GearItemIds.size(),
        config.CombatRatings.size(), config.Stats.size(),
        _player->GetTotalAttackPowerValue(BASE_ATTACK), mainHand ? mainHand->GetEntry() : 0);

    // The actor's character sheet, so a profile's flat Stats / SpellPower / ratings can be calibrated against real
    // gear: run the same profile with its GearItemIds and without them and subtract. Spell power is the flat part
    // (gear and SpellPower); the Intellect/2 + Spirit/2 part comes on top of it, see
    // Unit::SpellBaseHealingBonusDone().
    auto const rating = [this](CombatRating cr) { return _player->GetUInt32Value(PLAYER_FIELD_COMBAT_RATING_1 + cr); };
    LOG_INFO("server.dpssim",
        "mod-dpssim: SimActor sheet - '{}': Strength {}, Agility {}, Stamina {}, Intellect {}, Spirit {}, flat spell "
        "power {}, healing power {}, armor {}; ratings: crit {}, haste {}, mastery {}, versatility {}, cooldown haste "
        "{}, proc chance {}; max health {}, max mana {}.",
        config.Name, uint32(_player->GetStat(STAT_STRENGTH)), uint32(_player->GetStat(STAT_AGILITY)),
        uint32(_player->GetStat(STAT_STAMINA)), uint32(_player->GetStat(STAT_INTELLECT)),
        uint32(_player->GetStat(STAT_SPIRIT)), _player->GetBaseSpellPowerBonus(),
        _player->SpellBaseHealingBonusDone(SPELL_SCHOOL_MASK_ALL), _player->GetArmor(), rating(CR_CRIT_SPELL),
        rating(CR_HASTE_SPELL), rating(CR_MASTERY), rating(CR_VERSATILITY), rating(CR_COOLDOWN_HASTE),
        rating(CR_PROC_CHANCE), _player->GetMaxHealth(), _player->GetMaxPower(POWER_MANA));
    return true;
}

void SimActor::InCombatSheet::Sample(Player* player, uint32 stepMs)
{
    if (!player || !stepMs)
        return;

    double const weight = double(stepMs);
    _totalMs += stepMs;
    // Holy to Arcane: the schools a spell power coefficient reads (the range
    // Player::UpdateSpellDamageAndHealingBonus() writes to PLAYER_FIELD_MOD_DAMAGE_DONE_POS)
    for (uint8 school = SPELL_SCHOOL_HOLY; school < MAX_SPELL_SCHOOL; ++school)
    {
        SpellSchoolMask const mask = SpellSchoolMask(1 << school);
        _spellPower[school] += weight * double(player->SpellBaseDamageBonusDone(mask));
        _healingPower[school] += weight * double(player->SpellBaseHealingBonusDone(mask));
    }

    float const intellect = player->GetStat(STAT_INTELLECT);
    float const spirit = player->GetStat(STAT_SPIRIT);
    _flatSpellPower += weight * double(player->GetBaseSpellPowerBonus());
    // The same truncation Unit::SpellBaseDamageBonusDone applies ("Custom: 0.5 point of spellpower per point of
    // Intellect and Spirit")
    _intellectSpiritPart += weight * double(int32(intellect / 2) + int32(spirit / 2));
    _meleeAttackPower += weight * double(player->GetTotalAttackPowerValue(BASE_ATTACK));
    _rangedAttackPower += weight * double(player->GetTotalAttackPowerValue(RANGED_ATTACK));
    _intellect += weight * double(intellect);
    _spirit += weight * double(spirit);
}

void SimActor::InCombatSheet::LogAndReset(std::string const& name)
{
    if (_totalMs)
    {
        static char const* const SCHOOL_NAMES[MAX_SPELL_SCHOOL] =
            { "Physical", "Holy", "Fire", "Nature", "Frost", "Shadow", "Arcane" };
        double const total = double(_totalMs);
        auto const bestSchool = [](std::array<double, MAX_SPELL_SCHOOL> const& sums)
        {
            uint8 best = SPELL_SCHOOL_HOLY;
            for (uint8 school = SPELL_SCHOOL_HOLY + 1; school < MAX_SPELL_SCHOOL; ++school)
                if (sums[school] > sums[best])
                    best = school;
            return best;
        };

        uint8 const spellSchool = bestSchool(_spellPower);
        uint8 const healSchool = bestSchool(_healingPower);
        double const spellPower = _spellPower[spellSchool] / total;
        double const flat = _flatSpellPower / total;
        double const intellectSpirit = _intellectSpiritPart / total;
        LOG_INFO("server.dpssim",
            "mod-dpssim: SimActor in-combat sheet - '{}': spell power {:.1f} ({}; flat {:.1f}, Intellect/Spirit part "
            "{:.1f}, auras and other {:.1f}), healing power {:.1f} ({}), melee attack power {:.1f}, ranged attack "
            "power {:.1f}, Intellect {:.1f}, Spirit {:.1f}; time-weighted mean over {} ms.",
            name, spellPower, SCHOOL_NAMES[spellSchool], flat, intellectSpirit, spellPower - flat - intellectSpirit,
            _healingPower[healSchool] / total, SCHOOL_NAMES[healSchool], _meleeAttackPower / total,
            _rangedAttackPower / total, _intellect / total, _spirit / total, _totalMs);
    }

    *this = InCombatSheet();
}
