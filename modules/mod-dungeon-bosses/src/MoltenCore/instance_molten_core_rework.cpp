/*
 * This file is part of the AzerothCore Project. See AUTHORS file for Copyright information
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 * FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for
 * more details.
 *
 * You should have received a copy of the GNU General Public License along
 * with this program. If not, see <http://www.gnu.org/licenses/>.
 */

// The Molten Core build's instance script (HANDOFF section 3.2, WP-S0), registered under the stock name
// `instance_molten_core`: modules load after the core scripts, and a database-bound script registered later under the
// same name replaces the earlier one (ScriptRegistry::AddALScripts), so map 409's instance_template row is untouched.
// The stock boss scripts keep working against this script until each boss WP binds its own: they reach it through
// GetInstanceScript() and read the same slots and data ids.
//
// Re-implemented from the stock instance (src/server/scripts/EasternKingdoms/BlackrockMountain/MoltenCore/
// instance_molten_core.cpp and molten_core.h as of commit 2c4b7c3cd4, untouched; authors from its git history: Andrius
// Peleckas (sanctum32: the rewrite 2da923e761, 18b2f3fd24), UltraNix (49ee806584, dd4fa3893e), Skjalf (0dbb8c814c,
// 4982c4eeb7, f56953f920, 2c4b7c3cd4), Nefertumm (06a8175805, 2eb422885e), KJack, Winfidonarleyan, Kargatum, Francesco
// Borzi, Benjamin Jackson, Kitzunu, Yehonal): the ten slots, the minion rows, the Core Ragers tied to Golemagg's slot,
// ACTION_RESET_GOLEMAGG_ENCOUNTER, Majordomo's two summon points, his spawn line, his encounter credit (from the stock
// boss_majordomo_executus.cpp), the Cache's week and loot recipient, the circles' despawn. Re-checked against the stock
// files at every upstream merge.
//
// What is new: every boss answers GetGuidData by its slot; Majordomo comes when all eight are dead, Lucifron included;
// the seven runes (normal: doused at the kill; heroic: they burn on until a living player clicks them, through wipes,
// resets and reloads); the brands held, their kill order and cycle position; the latch and the hard mode verdict at
// Ragnaros's pull; Geddon's walk; the respawn veto on the eight spawned bosses; a DONE kill stays DONE; Majordomo's
// list items in the Cache, owed until it is first opened, through a restart too; the "RMC1" save with the stock "MC"
// reader. Gone: the forwarding of the Lava Burst objects (178088) to Ragnaros.

#include "Chat.h"
#include "Creature.h"
#include "CreatureAI.h"
#include "DatabaseEnv.h"
#include "DungeonKit.h"
#include "DungeonKitLoot.h"
#include "DungeonKitRaid.h"
#include "GameObject.h"
#include "GameObjectAI.h"
#include "Group.h"
#include "InstanceMapScript.h"
#include "InstanceScript.h"
#include "Log.h"
#include "LootMgr.h"
#include "MajordomoLogic.h"
#include "Map.h"
#include "MiscScript.h"
#include "MoltenCoreRework.h"
#include "MoltenCoreShared.h"
#include "ObjectMgr.h"
#include "Player.h"
#include "Random.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include <array>
#include <optional>
#include <string>
#include <vector>

using namespace MoltenCoreRework;

static_assert(DungeonKit::State::NotStarted == NOT_STARTED && DungeonKit::State::InProgress == IN_PROGRESS
    && DungeonKit::State::Fail == FAIL && DungeonKit::State::Done == DONE
    && DungeonKit::State::Special == SPECIAL && DungeonKit::State::ToBeDecided == TO_BE_DECIDED,
    "DungeonKitState.h mirrors InstanceScript.h's EncounterState");

namespace
{
    char constexpr kLog[] = "module.dungeonbosses";
    uint8 constexpr kMajordomoSaySpawn = 1;     // stock creature_text group
    float constexpr kRagerZoneYd = 150.f;       // stock: the ragers join Golemagg's fight from this far

    MinionData const minionData[] =
    {
        { NPC_FIRESWORN,            SLOT_GARR },
        { NPC_FLAMEWAKER,           SLOT_GEHENNAS },
        { NPC_FLAMEWAKER_PROTECTOR, SLOT_LUCIFRON },
        { NPC_FLAMEWAKER_PRIEST,    SLOT_SULFURON },
        { NPC_FLAMEWAKER_HEALER,    SLOT_MAJORDOMO },
        { NPC_FLAMEWAKER_ELITE,     SLOT_MAJORDOMO },
        { 0,                        0 }
    };

    ObjectData const creatureData[] =
    {
        { NPC_LUCIFRON,             SLOT_LUCIFRON },
        { NPC_MAGMADAR,             SLOT_MAGMADAR },
        { NPC_GEHENNAS,             SLOT_GEHENNAS },
        { NPC_GARR,                 SLOT_GARR },
        { NPC_SHAZZRAH,             SLOT_SHAZZRAH },
        { NPC_BARON_GEDDON,         SLOT_GEDDON },
        { NPC_SULFURON_HARBINGER,   SLOT_SULFURON },
        { NPC_GOLEMAGG,             SLOT_GOLEMAGG },
        { NPC_MAJORDOMO_EXECUTUS,   SLOT_MAJORDOMO },
        { NPC_RAGNAROS,             SLOT_RAGNAROS },
        { 0,                        0 }
    };

    ObjectData const gameObjectData[] =
    {
        { GO_LAVA_STEAM,            DATA_LAVA_STEAM },
        { GO_LAVA_SPLASH,           DATA_LAVA_SPLASH },
        { GO_CACHE_OF_THE_FIRELORD, kGuidCache },
        { GO_RUNE_KRESS,            kGuidRuneBase + BRAND_KRESS },
        { GO_RUNE_MOHN,             kGuidRuneBase + BRAND_MOHN },
        { GO_RUNE_BLAZ,             kGuidRuneBase + BRAND_BLAZ },
        { GO_RUNE_MAZJ,             kGuidRuneBase + BRAND_MAZJ },
        { GO_RUNE_ZETH,             kGuidRuneBase + BRAND_ZETH },
        { GO_RUNE_KORO,             kGuidRuneBase + BRAND_KORO },
        { GO_RUNE_THERI,            kGuidRuneBase + BRAND_THERI },
        { 0,                        0 }
    };

    Position PositionOf(Point3 const& p)
    {
        return Position(p.x, p.y, p.z, p.o);
    }

    // `count` different items of a boss's list into a chest the engine is filling.
    void DrawInto(Loot& loot, uint32 listRef, uint32 count)
    {
        std::vector<uint32> pool;
        if (QueryResult result = WorldDatabase.Query("SELECT Item FROM reference_loot_template WHERE Entry = {} AND "
            "Reference = 0 ORDER BY Item", listRef))
        {
            do
            {
                uint32 const item = result->Fetch()[0].Get<uint32>();
                if (sObjectMgr->GetItemTemplate(item))
                    pool.push_back(item);
            }
            while (result->NextRow());
        }

        std::string added;
        uint32 n = 0;
        for (uint32 const item : DungeonKit::PickDistinct(pool, count,
            [](std::size_t left) { return std::size_t(urand(0, uint32(left - 1))); }))
        {
            std::size_t const before = loot.items.size();
            loot.AddItem(LootStoreItem(item, 0, 100.f, false, LOOT_MODE_DEFAULT, 0, 1, 1));
            if (loot.items.size() == before)
                break;      // the engine's 18 rows
            ++n;
            added += Acore::StringFormat("{}{}", added.empty() ? "" : ",", item);
        }
        if (n < count)
            LOG_ERROR(kLog, "mc instance cache: only {} of {} items from list {} (it holds {}, the chest {} rows)", n,
                count, listRef, pool.size(), loot.items.size());
        LOG_INFO(kLog, "mc instance cache opened: ref={} asked={} pool={} added={} rows={} items=[{}]", listRef, count,
            pool.size(), n, loot.items.size(), added);
    }
}

class instance_molten_core_rework : public InstanceMapScript
{
public:
    instance_molten_core_rework() : InstanceMapScript(kInstanceScriptName, kMapMoltenCore) { }

    struct instance_molten_core_rework_InstanceMapScript : public InstanceScript
    {
        explicit instance_molten_core_rework_InstanceMapScript(Map* map) : InstanceScript(map)
        {
            SetHeaders(kSaveHeader);
            SetBossNumber(kBossCount);
            LoadMinionData(minionData);
            LoadObjectData(creatureData, gameObjectData);
            for (BossSpawn const& spawn : kBossSpawns)
                RegisterBossSpawn(spawn.guid, spawn.slot);
        }

        // ------------------------------------------------------------------------------------------------------------
        // Objects
        // ------------------------------------------------------------------------------------------------------------
        void OnPlayerEnter(Player* player) override
        {
            BringMajordomo();
            LetIntoCache(player);
        }

        void OnCreatureCreate(Creature* creature) override
        {
            InstanceScript::OnCreatureCreate(creature);
            if (creature->GetEntry() == NPC_CORE_RAGER)
                _ragers.insert(creature->GetGUID());
        }

        void OnCreatureRemove(Creature* creature) override
        {
            InstanceScript::OnCreatureRemove(creature);
            if (creature->GetEntry() == NPC_CORE_RAGER)
                _ragers.erase(creature->GetGUID());
        }

        void OnGameObjectCreate(GameObject* go) override
        {
            InstanceScript::OnGameObjectCreate(go);

            Rune const* rune = RuneOfGo(go->GetEntry());
            if (!rune)
                return;
            // A rune shows what the save says, so one left burning burns on after a reload.
            if (go->GetEntry() == rune->circle)
            {
                if (StateOf(*rune) == RUNE_DOUSED)
                    PutOut(go);
                else
                    _circles[rune->brand] = go->GetGUID();
            }
            else
                ShowSlab(go, StateOf(*rune));
        }

        // ------------------------------------------------------------------------------------------------------------
        // Boss states
        // ------------------------------------------------------------------------------------------------------------
        bool SetBossState(uint32 id, EncounterState state) override
        {
            uint32 const before = id < kBossCount ? Slot(id) : uint32(TO_BE_DECIDED);
            if (id < kBossCount && !SlotWriteAllowed(before, uint32(state), _gmSlotWrite))
            {
                LOG_INFO(kLog, "mc instance refused {} DONE -> {}", kBossKeys[id], uint32(state));
                return false;
            }
            if (!InstanceScript::SetBossState(id, state))
                return false;
            OnSlotChanged(id, before, state);
            return true;
        }

        void DoAction(int32 action) override
        {
            if (action != ACTION_RESET_GOLEMAGG_ENCOUNTER)
                return;
            if (Creature* golemagg = GetCreature(SLOT_GOLEMAGG))
                golemagg->AI()->EnterEvadeMode();
            for (ObjectGuid const& guid : GuidSet(_ragers))
                if (Creature* rager = instance->GetCreature(guid))
                    rager->AI()->EnterEvadeMode();
        }

        // ------------------------------------------------------------------------------------------------------------
        // Data
        // ------------------------------------------------------------------------------------------------------------
        void SetData(uint32 type, uint32 data) override
        {
            switch (type)
            {
                case DATA_BRAND_LAST:
                    if (data < kBrandCount)
                    {
                        _brandLast = data + 1;
                        SaveToDB();
                    }
                    return;
                case DATA_GEDDON_WALKED:
                    if (_geddonWalked != (data ? 1u : 0u))
                    {
                        _geddonWalked = data ? 1 : 0;
                        LOG_INFO(kLog, "mc instance geddon walked={}", _geddonWalked);
                        SaveToDB();
                    }
                    return;
                case DATA_DOUSE_RUNE:
                    _lastDouse = Douse(data);
                    return;
                case DATA_CACHE_LOOT:
                    _cacheLoot = data;
                    SaveToDB();
                    return;
                case DATA_TEST_HEALTH:
                    DungeonKit::RaidTest::ArmHealth(instance, data);
                    return;
                case DATA_TEST_COUNT:
                    DungeonKit::RaidTest::ArmCount(instance, data);
                    return;
                case DATA_GM_SLOT:
                {
                    uint32 const slot = data >> 8;
                    uint32 const state = data & 0xFF;
                    if (slot >= kBossCount || state >= TO_BE_DECIDED)
                        return;
                    LOG_WARN(kLog, "mc instance gm sets {} to {}", kBossKeys[slot], state);
                    _gmSlotWrite = true;
                    SetBossState(slot, EncounterState(state));
                    _gmSlotWrite = false;
                    return;
                }
                case DATA_GM_BRANDS:
                    GmBrands(data);
                    return;
                case DATA_GM_RUNE:
                    GmRune(data >> 8, (data & 0xFF) != 0);
                    return;
                default:
                    return;
            }
        }

        uint32 GetData(uint32 type) const override
        {
            switch (type)
            {
                case DATA_HELD_BRANDS:
                    return Held();
                case DATA_LATCHED_BRANDS:
                    return _latched.value_or(0);
                case DATA_HARD_MODE_PULL:
                    return _latched && HardModeArmed(Heroic(), *_latched) ? 1 : 0;
                case DATA_HARD_MODE_KILL:
                    return _hardModeKill;
                case DATA_DOUSED_MASK:
                    return _doused;
                case DATA_BRAND_ORDER:
                    return _brandOrder;
                case DATA_BRAND_LAST:
                    return _brandLast;
                case DATA_GEDDON_WALKED:
                    return _geddonWalked;
                case DATA_LAST_DOUSE:
                    return _lastDouse;
                case DATA_CACHE_LOOT:
                    return _cacheLoot;
                case DATA_TEST_HEALTH:
                {
                    DungeonKit::Raid::TestKnobs const k = DungeonKit::RaidTest::Armed(instance);
                    return k.Scaled() ? k.healthPct : 0;
                }
                case DATA_TEST_COUNT:
                    return DungeonKit::RaidTest::Armed(instance).count;
                default:
                    return 0;
            }
        }

        // ------------------------------------------------------------------------------------------------------------
        // Update
        // ------------------------------------------------------------------------------------------------------------
        void Update(uint32 diff) override
        {
            InstanceScript::Update(diff);
            if (!_settled)
                Settle();
            // After a restart: the engine forgot the chest, the save did not.
            if (_cacheLoot && !_cacheShown && Slot(SLOT_MAJORDOMO) == DONE)
                ShowCache();
        }

        // ------------------------------------------------------------------------------------------------------------
        // Save: one saver, one reader, one clearer (SanitizeMcSave)
        // ------------------------------------------------------------------------------------------------------------
        std::string GetSaveData() override
        {
            return FormatMcSave(Current()) + McMajordomo::FormatCacheSave(_cacheLoot);
        }

        // Reads this script's "R M C 1" string, or the stock "M C" one.
        void Load(char const* in) override
        {
            if (!in || !*in)
                return;

            McSave save;
            if (!ParseMcSave(in, save, GetCompletedEncounterMask()))
            {
                LOG_ERROR(kLog, "mc instance: unreadable save '{}'", in);
                return;
            }
            Adopt(save);
            _cacheLoot = save.states[SLOT_MAJORDOMO] == DONE ? McMajordomo::ReadCacheSave(in) : 0;
            _cacheReloaded = _cacheLoot != 0;
            // Loading: each slot is TO_BE_DECIDED, so the base stores the state and nothing below runs.
            for (uint32 i = 0; i < kBossCount; ++i)
                InstanceScript::SetBossState(i, EncounterState(save.states[i]));
            LOG_INFO(kLog, "mc instance loaded: done brands {:#x}, doused {:#x}, held {:#x}, last {}, walked {}, "
                "cache owes {}", DoneBrands(save.states), _doused, Held(), _brandLast, _geddonWalked, _cacheLoot);
        }

    private:
        // A slot's state, TO_BE_DECIDED read as NOT_STARTED (before the first Update settles it).
        uint32 Slot(uint32 id) const
        {
            return SettledSlotState(uint32(GetBossState(id)));
        }

        States SlotStates() const
        {
            States states{};
            for (uint32 i = 0; i < kBossCount; ++i)
                states[i] = Slot(i);
            return states;
        }

        bool Heroic() const
        {
            return instance && instance->IsHeroic();
        }

        uint32 Held() const
        {
            return _gmBrands ? *_gmBrands : HeldMask(Heroic(), SlotStates(), _doused);
        }

        McSave Current() const
        {
            McSave save;
            save.states = SlotStates();
            save.doused = _doused;
            save.brandOrder = _brandOrder;
            save.brandLast = _brandLast;
            save.geddonWalked = _geddonWalked;
            save.hardModeKill = _hardModeKill;
            return save;
        }

        void Adopt(McSave const& save)
        {
            _doused = save.doused;
            _brandOrder = save.brandOrder;
            _brandLast = save.brandLast;
            _geddonWalked = save.geddonWalked;
            _hardModeKill = save.hardModeKill;
        }

        // The first Update (Load, if any, ran before it): a slot still TO_BE_DECIDED becomes NOT_STARTED through the
        // base's loading branch (no save, no switch), so the first real write saves and runs the switch.
        void Settle()
        {
            _settled = true;
            for (uint32 i = 0; i < kBossCount; ++i)
                if (GetBossState(i) == TO_BE_DECIDED)
                    InstanceScript::SetBossState(i, NOT_STARTED);
        }

        void OnSlotChanged(uint32 id, uint32 before, uint32 state)
        {
            if (id == SLOT_RAGNAROS)
                RagnarosChanged(before, state);
            else if (id == SLOT_GOLEMAGG)
                RagersFollow(state);
            else if (id == SLOT_MAJORDOMO && state == DONE)
            {
                FillCache();
                CreditMajordomo();
            }

            if (state == DONE)
            {
                uint32 const brand = BrandOfSlot(id);
                if (brand != BRAND_NONE)
                {
                    _brandOrder = AddKill(_brandOrder, brand);
                    if (!Heroic())
                        _doused |= BrandBit(brand);
                    ShowRune(kRunes[brand]);
                    LOG_INFO(kLog, "mc instance {} dead: rune {} {}, held {:#x}", kBossKeys[id], kRunes[brand].name,
                        Heroic() ? "burns on" : "doused", Held());
                    SaveToDB();
                }
                if (id < SLOT_MAJORDOMO)
                    BringMajordomo();
            }
            else if (before == DONE)
            {
                // Reopened by a GM: what hung on the kill goes with it.
                if (id == SLOT_MAJORDOMO)
                    CloseCache();
                McSave save = Current();
                SanitizeMcSave(save);
                Adopt(save);
                if (uint32 const brand = BrandOfSlot(id); brand != BRAND_NONE)
                    ShowRune(kRunes[brand]);
                SaveToDB();
            }

            if (FightOver(before, state) && _gmBrands)
            {
                _gmBrands.reset();
                LOG_WARN(kLog, "mc instance gm brands cleared: the fight is over");
            }
        }

        // Section 3.11 and 7.7 t: the held set is latched when he is pulled, before the raid frame reads the verdict,
        // and dropped when the attempt is over (his OnKill, with the embers and the chest, ran before DONE).
        void RagnarosChanged(uint32 before, uint32 state)
        {
            if (state == IN_PROGRESS)
            {
                _latched = Held();
                bool const hard = HardModeArmed(Heroic(), *_latched);
                DungeonKit::LogMechanic(kLogDungeon, kBossKeys[SLOT_RAGNAROS], "brands-latched",
                    Acore::StringFormat("mask={:#x} count={} hardmode={}", *_latched, BrandCount(*_latched),
                    hard ? 1 : 0));
                if (hard)
                    RaidEmote(GetCreature(SLOT_RAGNAROS), "The seven runes burn in answer to %s!");
                return;
            }
            if (state == DONE && _latched && HardModeArmed(Heroic(), *_latched) && !_hardModeKill)
            {
                _hardModeKill = 1;
                LOG_INFO(kLog, "mc instance ragnaros killed on the hard mode");
                SaveToDB();
            }
            if (state == DONE || FightOver(before, state))
                _latched.reset();
        }

        // Stock: the two Core Ragers live and die with Golemagg's slot.
        void RagersFollow(uint32 state)
        {
            for (ObjectGuid const& guid : GuidSet(_ragers))
            {
                Creature* rager = instance->GetCreature(guid);
                if (!rager)
                    continue;
                if (state == IN_PROGRESS)
                    rager->AI()->DoZoneInCombat(nullptr, kRagerZoneYd);
                else if (state == DONE)
                    rager->CastSpell(rager, SPELL_CORE_RAGER_QUIET_SUICIDE, true);
                else if ((state == NOT_STARTED || state == FAIL) && rager->isDead())
                    rager->Respawn();
            }
            if (state == DONE)
                _ragers.clear();
        }

        // Stock: the Cache of the Firelord is the raid's loot of Majordomo's defeat, for the week. It has a loot table
        // of its own, and the engine wipes a chest and fills it from its table at the first open: so his list items are
        // owed (and saved) until then, and mcore_cache_loot adds them to that fill.
        void FillCache()
        {
            uint32 players = 0;
            for (MapReference const& ref : instance->GetPlayers())
                if (Player const* player = ref.GetSource(); player && !player->IsGameMaster())
                    ++players;
            _cacheLoot = McMajordomo::CacheItems(_cacheLoot, players);
            _cacheReloaded = false;
            SaveToDB();
            LOG_INFO(kLog, "mc instance cache owes {} items of list {}", _cacheLoot,
                BossListRef(SLOT_MAJORDOMO, Heroic()));
            if (!ShowCache())
                LOG_ERROR(kLog, "mc instance cache: gameobject {} is not here (its spawnMask?)",
                    uint32(GO_CACHE_OF_THE_FIRELORD));
        }

        bool ShowCache()
        {
            GameObject* cache = GetGameObject(kGuidCache);
            if (!cache)
                return false;

            _cacheShown = true;
            // Closed by a GM in this same update (CloseCache): it stays, empty and unopened again.
            if (cache->getLootState() == GO_JUST_DEACTIVATED)
            {
                cache->loot.clear();
                cache->SetLootState(GO_READY);
            }
            cache->SetRespawnTime(7 * DAY);
            GiveCacheTo(cache);
            return true;
        }

        // The raid that is here now, and nobody from before.
        void GiveCacheTo(GameObject* cache)
        {
            cache->SetLootRecipient(static_cast<Creature*>(nullptr));
            cache->SetLootRecipient(instance);
            cache->ForceValuesUpdateAtIndex(GAMEOBJECT_FLAGS);      // who may click it
        }

        // Who was here at the win may loot, as with a corpse. A restart or a disbanded raid leaves nobody it belongs
        // to: then it goes to those who come back. Once it is open, a member of the same raid who arrives later may
        // still take what is left in it.
        void LetIntoCache(Player* arrival)
        {
            GameObject* cache = _cacheShown ? GetGameObject(kGuidCache) : nullptr;
            if (!cache)
                return;
            if (_cacheLoot)
            {
                if (_cacheReloaded || !cache->GetLootRecipientGroup())
                    GiveCacheTo(cache);
                return;
            }
            Group const* const group = arrival ? arrival->GetGroup() : nullptr;
            if (!_cacheReloaded || !group || group != cache->GetLootRecipientGroup() || arrival->IsGameMaster()
                || cache->loot.isLooted())
                return;
            cache->AddAllowedLooter(arrival->GetGUID());
            cache->ForceValuesUpdateAtIndex(GAMEOBJECT_FLAGS);
        }

        void CloseCache()
        {
            _cacheLoot = 0;
            _cacheReloaded = false;
            GameObject* cache = _cacheShown ? GetGameObject(kGuidCache) : nullptr;
            _cacheShown = false;
            if (cache && cache->isSpawned())
                cache->SetLootState(GO_JUST_DEACTIVATED);       // gone at its next update, its items with it
        }

        // Encounter 671 credits his kill, and he never dies: the credit is handed out at his win. The stock script does
        // that itself, so this waits for the raid frame's AI.
        void CreditMajordomo()
        {
            Creature* majordomo = GetCreature(SLOT_MAJORDOMO);
            if (majordomo && DungeonKit::RaidAIOf(majordomo))
                instance->UpdateEncounterState(ENCOUNTER_CREDIT_KILL_CREATURE, NPC_MAJORDOMO_EXECUTUS, majordomo);
        }

        void BringMajordomo()
        {
            switch (MajordomoDue(SlotStates(), GetCreature(SLOT_MAJORDOMO) != nullptr,
                GetCreature(SLOT_RAGNAROS) != nullptr))
            {
                case MAJORDOMO_BATTLE:
                    if (Creature* majordomo = instance->SummonCreature(NPC_MAJORDOMO_EXECUTUS,
                        PositionOf(kMajordomoSummonSpot)))
                        majordomo->AI()->Talk(kMajordomoSaySpawn);
                    break;
                case MAJORDOMO_AT_RAGNAROS:
                    instance->SummonCreature(NPC_MAJORDOMO_EXECUTUS, PositionOf(kMajordomoAtRagnaros));
                    break;
                default:
                    break;
            }
        }

        // ------------------------------------------------------------------------------------------------------------
        // The runes
        // ------------------------------------------------------------------------------------------------------------
        RuneState StateOf(Rune const& rune) const
        {
            return RuneStateOf(Heroic(), Slot(rune.slot), (_doused & BrandBit(rune.brand)) != 0);
        }

        // The circle is the slab's linked trap: it comes with the slab at each load and is gone once put out.
        static void PutOut(GameObject* circle)
        {
            circle->DespawnOrUnsummon(0ms, Seconds(WEEK));
        }

        // The state is set outright, never toggled (UseDoorOrButton refuses an object that has not updated yet, which
        // is every slab at a reload). A put out slab shows GO_STATE_ACTIVE, as the stock script left it.
        static void ShowSlab(GameObject* slab, RuneState state)
        {
            GOState const look = state == RUNE_DOUSED ? GO_STATE_ACTIVE : GO_STATE_READY;
            if (slab->GetGoState() != look)
                slab->SetGoState(look);
            slab->RemoveGameObjectFlag(GO_FLAG_IN_USE);
            if (state == RUNE_BURNING)
                slab->RemoveGameObjectFlag(GO_FLAG_NOT_SELECTABLE);
            else
                slab->SetGameObjectFlag(GO_FLAG_NOT_SELECTABLE);
        }

        void ShowRune(Rune const& rune)
        {
            RuneState const state = StateOf(rune);
            GameObject* slab = GetGameObject(kGuidRuneBase + rune.brand);
            if (slab)
                ShowSlab(slab, state);

            GameObject* circle = instance->GetGameObject(_circles[rune.brand]);
            if (state == RUNE_DOUSED)
            {
                if (circle)
                    PutOut(circle);
                _circles[rune.brand].Clear();
            }
            else if (slab && !circle)
                // Lit again by a GM: its circle went when it was put out.
                slab->SummonGameObject(rune.circle, slab->GetPositionX(), slab->GetPositionY(), slab->GetPositionZ(),
                    slab->GetOrientation(), 0.f, 0.f, 0.f, 0.f, 0);
        }

        uint32 Douse(uint32 slot)
        {
            DouseVerdict const verdict = DouseCheck(slot, Heroic(), SlotStates(), _doused, IsEncounterInProgress());
            if (verdict != DOUSE_OK)
            {
                LOG_INFO(kLog, "mc instance douse {} refused: {}", slot < kBossCount ? kBossKeys[slot] : "?",
                    DouseText(verdict));
                return verdict;
            }
            Rune const& rune = kRunes[BrandOfSlot(slot)];
            _doused |= BrandBit(rune.brand);
            SaveToDB();
            ShowRune(rune);
            LOG_INFO(kLog, "mc instance rune {} doused, held {:#x}", rune.name, Held());
            std::string const line = Acore::StringFormat("The Rune of {} is doused.", rune.name);
            DoSendNotifyToInstance("%s", line.c_str());
            return verdict;
        }

        // ------------------------------------------------------------------------------------------------------------
        // `.dbtest mc`
        // ------------------------------------------------------------------------------------------------------------
        void GmBrands(uint32 mask)
        {
            if (mask == kGmBrandsClear)
                _gmBrands.reset();
            else if (Heroic() && mask <= kBrandMaskAll)     // normal never holds a brand, not in a test either
                _gmBrands = mask;
            else
                return;
            LOG_WARN(kLog, "mc instance gm brands {}: held {:#x}", _gmBrands ? "set" : "cleared", Held());
        }

        void GmRune(uint32 slot, bool burning)
        {
            uint32 const brand = BrandOfSlot(slot);
            if (brand == BRAND_NONE || !Heroic() || Slot(slot) != DONE)
                return;
            if (burning)
                _doused &= ~BrandBit(brand);
            else
                _doused |= BrandBit(brand);
            LOG_WARN(kLog, "mc instance gm rune {} {}, held {:#x}", kRunes[brand].name, burning ? "lit" : "doused",
                Held());
            SaveToDB();
            ShowRune(kRunes[brand]);
        }

        bool _settled = false;
        bool _gmSlotWrite = false;      // DATA_GM_SLOT's write in flight: past the DONE guard

        // Saved
        uint32 _doused = 0;             // bit = Brand
        uint32 _brandOrder = 0;         // packed (KillOrderOf)
        uint32 _brandLast = 0;          // Brand + 1, 0 none
        uint32 _geddonWalked = 0;
        uint32 _hardModeKill = 0;
        uint32 _cacheLoot = 0;          // the list items the unopened Cache owes

        // Not saved
        bool _cacheShown = false;
        bool _cacheReloaded = false;        // owed since before this map was loaded
        std::optional<uint32> _latched;     // from Ragnaros's pull to the end of that attempt
        std::optional<uint32> _gmBrands;
        uint32 _lastDouse = DOUSE_OK;
        GuidSet _ragers;
        std::array<ObjectGuid, kBrandCount> _circles;
    };

    InstanceScript* GetInstanceScript(InstanceMap* map) const override
    {
        return new instance_molten_core_rework_InstanceMapScript(map);
    }
};

// The seven rune slabs (176951 to 176957; bound by rev_skeleton_molten_core.sql, which also takes lock 1459 off them:
// one click by any living player, no quintessence, section 7.7 a). The instance decides; a click never falls through
// to the engine's button.
struct go_mcore_rune : public GameObjectAI
{
    explicit go_mcore_rune(GameObject* go) : GameObjectAI(go) { }

    bool GossipHello(Player* player, bool reportUse) override
    {
        if (reportUse)
            return false;
        Rune const* rune = RuneOfGo(me->GetEntry());
        InstanceScript* instance = McInstance(me);
        if (!player || !rune || !instance)
            return true;

        uint32 verdict = DOUSE_OK;
        if (IsBotPlayer(player))
            verdict = DOUSE_BOT;
        else if (!player->IsAlive())
            verdict = DOUSE_PLAYER_DEAD;
        else
        {
            instance->SetData(DATA_DOUSE_RUNE, rune->slot);
            verdict = instance->GetData(DATA_LAST_DOUSE);
        }
        LOG_INFO(kLog, "mc instance rune {} clicked by {}: {}", rune->name, player->GetName(), DouseText(verdict));
        if (verdict == DOUSE_IN_COMBAT)
            ChatHandler(player->GetSession()).SendNotification("The rune cannot be doused while a boss is fighting.");
        return true;
    }
};

// Majordomo's items in the Cache of the Firelord. Loot::FillLoot runs this between the chest's own table and the
// group's rights and rolls, so they are shared out like everything else in it. Once: the instance owes them no longer.
class mcore_cache_loot : public MiscScript
{
public:
    mcore_cache_loot() : MiscScript("mcore_cache_loot", { MISCHOOK_ON_AFTER_LOOT_TEMPLATE_PROCESS }) { }

    void OnAfterLootTemplateProcess(Loot* loot, LootTemplate const* /*tab*/, LootStore const& store, Player* owner,
        bool /*personal*/, bool /*noEmptyError*/, uint16 /*lootMode*/) override
    {
        if (!loot || !owner || &store != &LootTemplates_Gameobject || owner->GetMapId() != kMapMoltenCore)
            return;
        InstanceScript* instance = McInstance(owner);
        GameObject const* cache = instance ? instance->GetGameObject(kGuidCache) : nullptr;
        if (!cache || &cache->loot != loot)
            return;
        uint32 const owed = instance->GetData(DATA_CACHE_LOOT);
        if (!owed)
            return;

        DrawInto(*loot, BossListRef(SLOT_MAJORDOMO, owner->GetMap()->IsHeroic()), owed);
        instance->SetData(DATA_CACHE_LOOT, 0);
    }
};

void AddSC_instance_molten_core_rework()
{
    new instance_molten_core_rework();
    new mcore_cache_loot();
    RegisterDungeonReworkGameObjectAI(go_mcore_rune, kInstanceScriptName);
}
