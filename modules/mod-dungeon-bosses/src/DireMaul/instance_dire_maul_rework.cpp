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

// The Dire Maul build's instance script (handoff section 3.2, WP-S0), registered under the stock name
// `instance_dire_maul` (s7 #3 A): modules load after the core scripts, and a database-bound script registered later
// under the same name replaces the earlier one, so map 429's instance_template row is untouched. Stock boss_isalien
// (GetDireMaulAI, BossAI id 32) keeps working: 32 is past the last slot and the engine bound-checks it.
//
// It replaces src/server/scripts/Kalimdor/DireMaul/instance_dire_maul.cpp (untouched) and mirrors none of its code:
// data ids 0 (the East word), 1 (the West word), 3 (the North word) keep their numbers and meanings for the SmartAI
// and `conditions` rows that read them; 2 (the pylons) and 4 (the tribute counter) are retired (writes ignored). Stock
// authors: bash (bc9ca38d7), bashermens, kadeshar, 天鹭, Benjamin Jackson, Takenbacon, Grimdhex, Winfidonarleyan,
// Skjalf, Kitzunu, Nefertumm, patou01 (the pylon gate, adbad6fb1), Kargatum, UltraNix, Francesco Borzi. Each upstream
// merge re-diffs the stock file.
//
// What is new: 18 boss slots (15 encounters, slots 15 to 17 the hard mode kills) that stay DONE (s7 #18 A, the
// respawn hold); the words raised only, floored by the slots; the West gate at the Prince's DONE (s7 #9 A); the five
// Fel-ripe Pods (heroic, picked at creation, saved) and the Arcane Limiter (heroic); the three hard mode flags held
// through wipes, their pull snapshot, loot bit and kill slot (s7 #15 A); the favors, the yield commit, the favor buffs
// and the throne line-up after a reload (s7 #16 A); every chest (the yield chests, the hard mode chests, the tribute
// at the Da Court kill, s7 #17 A); Cho'Rush's credit at the King's DONE (s7 #8 A); the Finder section; the "DMR" save
// with the stock "D M L" reader.

#include "Creature.h"
#include "CreatureAI.h"
#include "DireMaulKit.h"
#include "DireMaulRework.h"
#include "DungeonKit.h"
#include "EventMap.h"
#include "GameObject.h"
#include "Group.h"
#include "InstanceMapScript.h"
#include "InstanceScript.h"
#include "LFGMgr.h"
#include "Log.h"
#include "Map.h"
#include "ObjectMgr.h"
#include "Player.h"
#include "Random.h"
#include "SpellAuras.h"
#include "SpellMgr.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include <array>
#include <cmath>
#include <vector>

using namespace DireMaulRework;

static_assert(DungeonKit::State::NotStarted == NOT_STARTED && DungeonKit::State::InProgress == IN_PROGRESS
    && DungeonKit::State::Fail == FAIL && DungeonKit::State::Done == DONE
    && DungeonKit::State::Special == SPECIAL && DungeonKit::State::ToBeDecided == TO_BE_DECIDED,
    "DungeonKitState.h mirrors InstanceScript.h's EncounterState");
static_assert(kMapDireMaul == MAP_DIRE_MAUL, "map 429");
static_assert(kImmoltharHeldFlag == uint32(UNIT_FLAG_NON_ATTACKABLE), "Immol'thar's held flag");
static_assert(kGoFlagNotSelectable == uint32(GO_FLAG_NOT_SELECTABLE), "the Prince's Chest's lock flag");

namespace
{
    char constexpr kLog[] = "module.dungeonbosses";

    // The spawned bosses and their halves (never summoned: cpp-scripts.md, the ObjectData pitfall).
    ObjectData const creatureData[] =
    {
        { NPC_ZEVRIM,       kGuidBossBase + BOSS_ZEVRIM         },
        { NPC_HYDROSPAWN,   kGuidBossBase + BOSS_HYDROSPAWN     },
        { NPC_LETHTENDRIS,  kGuidBossBase + BOSS_LETHTENDRIS    },
        { NPC_ALZZIN,       kGuidBossBase + BOSS_ALZZIN         },
        { NPC_TENDRIS,      kGuidBossBase + BOSS_TENDRIS        },
        { NPC_ILLYANNA,     kGuidBossBase + BOSS_ILLYANNA       },
        { NPC_KALENDRIS,    kGuidBossBase + BOSS_KALENDRIS      },
        { NPC_PRINCE,       kGuidBossBase + BOSS_PRINCE         },
        { NPC_IMMOLTHAR,    kGuidBossBase + BOSS_IMMOLTHAR      },
        { NPC_MOLDAR,       kGuidBossBase + BOSS_MOLDAR         },
        { NPC_KREEG,        kGuidBossBase + BOSS_KREEG          },
        { NPC_FENGUS,       kGuidBossBase + BOSS_FENGUS         },
        { NPC_SLIPKIK,      kGuidBossBase + BOSS_SLIPKIK        },
        { NPC_KROMCRUSH,    kGuidBossBase + BOSS_KROMCRUSH      },
        { NPC_GORDOK,       kGuidBossBase + BOSS_GORDOK         },
        { NPC_PIMGIB,       kGuidPimgib                         },
        { NPC_FERRA,        kGuidFerra                          },
        { NPC_CHORUSH,      kGuidChoRush                        },
        { 0,                0                                   }
    };

    ObjectData const gameObjectData[] =
    {
        { GO_FORCE_FIELD,   kGuidForceField     },
        { GO_PRINCES_CHEST, kGuidPrincesChest   },
        { 0,                0                   }
    };

    enum DireMaulInstanceEvents
    {
        EVENT_WATCH = 1,    // every kWatchMs: the West gate, the pods, the Limiter, the chests, the throne, the buffs
    };

    uint32 constexpr kWatchMs = 2000;
    uint32 constexpr kChestRespawnSecs = DAY;       // a placed chest's respawn time (consumed when emptied)
    uint32 constexpr kPodRespawnSecs = DAY;
    uint32 constexpr kHiddenPhase = 0x40000000;     // a stock pod under a ripe one: no player shares this phase
    uint16 constexpr kTributeFullLoot = 0x3F;       // the stock tribute's every loot mode (no henchman killed)
    uint32 constexpr kGlowDespawnMs = 3000;         // the used pod's stalker, after its burst

    bool IsStockPod(uint32 entry)
    {
        return entry == GO_WARPWOOD_POD_A || entry == GO_WARPWOOD_POD_B || entry == GO_WARPWOOD_POD_C
            || entry == GO_WARPWOOD_POD_D;
    }

    // The slot a dying unit's death may close (the boss or its half).
    std::optional<uint32> DeathSlotOf(uint32 entry)
    {
        if (entry == NPC_PIMGIB)
            return uint32(BOSS_LETHTENDRIS);
        if (entry == NPC_FERRA)
            return uint32(BOSS_ILLYANNA);
        return SlotOfBossEntry(entry);
    }
}

class instance_dire_maul_rework : public InstanceMapScript
{
public:
    instance_dire_maul_rework() : InstanceMapScript(kInstanceScriptName, MAP_DIRE_MAUL) { }

    struct instance_dire_maul_rework_InstanceMapScript : public InstanceScript
    {
        explicit instance_dire_maul_rework_InstanceMapScript(Map* map) : InstanceScript(map)
        {
            SetHeaders(kSaveHeader);
            SetBossNumber(kBossCount);
            LoadObjectData(creatureData, gameObjectData);
            // s7 #18 A: a DONE boss (and its half) never comes back; Cho'Rush (slot kBossCount) is never held.
            for (BossSpawn const& spawn : kBossSpawns)
                if (spawn.slot < kBossCount)
                    RegisterBossSpawn(spawn.guid, spawn.slot);
        }

        // Always runs at creation, before Load: a fresh run's pods (Load replaces them with the saved pick), saved at
        // the first Update so a restart never re-rolls them.
        void Initialize() override
        {
            PickNewPods("create");
            _saveDue = true;
        }

        // ------------------------------------------------------------------------------------------------------------
        // Players: the run's Finder section (the first LFG group to enter decides; saved), the favor buffs
        // ------------------------------------------------------------------------------------------------------------
        void OnPlayerEnter(Player* player) override
        {
            InstanceScript::OnPlayerEnter(player);
            if (!player)
                return;
            ApplyFavorBuffs(player);
            if (_section)
                return;
            Group* group = player->GetGroup();
            if (!group || !group->isLFGGroup())
                return;
            uint32 const lfgDungeon = sLFGMgr->GetDungeon(group->GetGUID());
            if (uint32 const section = SectionOfLfgDungeon(lfgDungeon))
            {
                _section = section;
                DungeonKit::LogMechanic(kLogDungeon, "instance", "section", Acore::StringFormat("{} lfg={} player={}",
                    section, lfgDungeon, player->GetName()));
                SaveToDB();
            }
        }

        // ------------------------------------------------------------------------------------------------------------
        // Objects
        // ------------------------------------------------------------------------------------------------------------
        void OnGameObjectCreate(GameObject* go) override
        {
            InstanceScript::OnGameObjectCreate(go);

            if (IsStockPod(go->GetEntry()))
            {
                if (go->GetSpawnId())
                {
                    _stockPods.push_back(go->GetGUID());
                    SyncStockPod(go);
                }
                return;
            }
            switch (go->GetEntry())
            {
                case GO_FORCE_FIELD:
                    ApplyForceField(go);
                    break;
                case GO_PRINCES_CHEST:
                    ApplyPrincesChest(go);
                    break;
                default:
                    break;
            }
        }

        void OnCreatureCreate(Creature* creature) override
        {
            InstanceScript::OnCreatureCreate(creature);

            switch (creature->GetEntry())
            {
                case NPC_IMMOLTHAR:
                    ApplyImmoltharGate(creature);
                    break;
                case NPC_KNOT:
                    _knot = creature->GetGUID();
                    ApplyKnotQuests(creature);
                    break;
                case NPC_ALZZIN:
                case NPC_GORDOK:
                    ApplyHardModeLoot(SectionOfEntry(creature->GetEntry()), creature);  // a fresh body starts unlit
                    break;
                case NPC_MOLDAR:
                case NPC_KREEG:
                case NPC_FENGUS:
                case NPC_SLIPKIK:
                case NPC_KROMCRUSH:
                {
                    // A yielded henchman after a reload: friendly at his throne spot (the watch places him).
                    uint32 const favor = *FavorOfSlot(*SlotOfBossEntry(creature->GetEntry()));
                    if (HenchmanYielded(Slot(SlotOfFavor(favor)), _yieldedMask, favor))
                        _pendingThrone |= FavorBit(favor);
                    break;
                }
                default:
                    break;
            }
        }

        // The death backstop (s7 #18 A): a boss (or its half) DB spawn died while its slot is not DONE. A boss WP's
        // own JustDied (after this hook) writes DONE; a stock or unbound boss does not, so the watch writes it once
        // the whole encounter lies dead.
        void OnUnitDeath(Unit* unit) override
        {
            Creature* creature = unit ? unit->ToCreature() : nullptr;
            if (!creature || !creature->GetSpawnId())
                return;
            if (std::optional<uint32> const slot = DeathSlotOf(creature->GetEntry()))
                if (Slot(*slot) != DONE)
                    _deathPending |= 1u << *slot;
        }

        // ------------------------------------------------------------------------------------------------------------
        // Boss states
        // ------------------------------------------------------------------------------------------------------------
        bool SetBossState(uint32 id, EncounterState state) override
        {
            uint32 const before = id < kBossCount ? Slot(id) : uint32(TO_BE_DECIDED);
            // RB-63, s7 #18 A: a DONE slot stays DONE (BossAI::_Reset writes NOT_STARTED on every reset, a yielded
            // henchman's included); only the GM's `.dbtest diremaul boss` reopens it. Load and Settle go through the
            // base.
            if (id < kBossCount && !BossStateChangeAllowed(before, uint32(state), _gmSlotWrite))
            {
                LOG_DEBUG(kLog, "{} instance: refused slot {} ({}) DONE -> {}", kLogDungeon, id, kBossNames[id],
                    uint32(state));
                return false;
            }
            // Loading, or a slot's first write: the base stores it onto TO_BE_DECIDED and returns false.
            if (!InstanceScript::SetBossState(id, state))
                return false;
            OnSlotChanged(id, state);
            return true;
        }

        // ------------------------------------------------------------------------------------------------------------
        // Data
        // ------------------------------------------------------------------------------------------------------------
        void SetData(uint32 type, uint32 data) override
        {
            if (type >= DATA_POD_FIRST && type < DATA_POD_FIRST + kPodCount)
                return;     // Get only
            switch (type)
            {
                case DATA_EAST_WING:
                    RaiseStockWord(_eastWord, data, kEastAlzzinDead, "east");
                    return;
                case DATA_WEST_WING:
                    RaiseStockWord(_westWord, data, kWestImmoltharDead, "west");
                    return;
                case DATA_NORTH_WING:
                    RaiseStockWord(_northWord, data, kNorthKingDead, "north");
                    return;
                case DATA_PYLONS:
                case DATA_NORTH_BOSSES:
                    if (!_retiredWriteLogged)
                        DungeonKit::LogMechanic(kLogDungeon, "instance", "retired-data", Acore::StringFormat(
                            "id={} value={} ignored (logged once per load)", type, data));
                    _retiredWriteLogged = true;
                    return;
                case DATA_YIELD:
                    CommitYield(data, false);
                    return;
                case DATA_HARD_MODE_EAST:
                case DATA_HARD_MODE_WEST:
                case DATA_HARD_MODE_NORTH:
                    if (data == 1)
                        ArmRequest(type - DATA_HARD_MODE_EAST + 1, 0);
                    else
                        LOG_INFO(kLog, "{} instance: refused hard mode data {} = {}", kLogDungeon, type, data);
                    return;
                case DATA_POD_USED:
                    ArmRequest(SECTION_EAST, data);
                    return;
                case DATA_GM_HARD_MODE:
                    GmHardMode(data / 10, data % 10);
                    return;
                case DATA_GM_FAVORS:
                    _favorMask = data & kFavorMaskAll;
                    DungeonKit::LogMechanic(kLogDungeon, "favors", "gm-mask", Acore::StringFormat("{}", _favorMask));
                    ApplyFavorBuffsAll();
                    SaveToDB();
                    return;
                case DATA_GM_PODS:
                    GmPods(data);
                    return;
                case DATA_GM_SECTION:
                    if (data <= kSectionCount)
                    {
                        _section = data;
                        SaveToDB();
                    }
                    return;
                case DATA_GM_YIELD:
                    CommitYield(data, true);
                    return;
                case DATA_GM_CHESTS:
                    if (data)
                        WatchChests("gm");
                    return;
                case DATA_GM_SLOT:
                {
                    uint32 const slot = data >> 8;
                    uint32 const state = data & 0xFF;
                    // TO_BE_DECIDED (5) is the loading state: a slot set to it skips the next change's save.
                    if (slot < kBossCount && state < TO_BE_DECIDED)
                    {
                        LOG_WARN(kLog, "{} instance: gm sets slot {} ({}) to {}", kLogDungeon, slot, kBossNames[slot],
                            state);
                        _gmSlotWrite = true;
                        SetBossState(slot, EncounterState(state));
                        _gmSlotWrite = false;
                    }
                    return;
                }
                default:
                    return;
            }
        }

        uint32 GetData(uint32 type) const override
        {
            if (type >= DATA_POD_FIRST && type < DATA_POD_FIRST + kPodCount)
            {
                uint32 const pick = _pods[type - DATA_POD_FIRST];
                return pick == kPodNone ? 0 : pick + 1;
            }
            switch (type)
            {
                case DATA_EAST_WING:
                    return _eastWord;
                case DATA_WEST_WING:
                    return _westWord;
                case DATA_NORTH_WING:
                    return _northWord;
                case DATA_SECTION:
                    return _section;
                case DATA_FAVOR_MASK:
                    return _favorMask;
                case DATA_YIELDED_MASK:
                    return _yieldedMask;
                case DATA_HARD_MODE_EAST:
                case DATA_HARD_MODE_WEST:
                case DATA_HARD_MODE_NORTH:
                    return _hardMode[type - DATA_HARD_MODE_EAST];
                case DATA_HARD_MODE_PULL_EAST:
                case DATA_HARD_MODE_PULL_WEST:
                case DATA_HARD_MODE_PULL_NORTH:
                    return _pullArmed[type - DATA_HARD_MODE_PULL_EAST] ? 1 : 0;
                case DATA_POD_USED:
                    return _podUsed;
                case DATA_WEST_GATE:
                    return WestGateOpen(Slot(BOSS_PRINCE)) ? 1 : 0;
                default:
                    return 0;
            }
        }

        ObjectGuid GetGuidData(uint32 type) const override
        {
            if (type >= kGuidPodFirst && type < kGuidPodFirst + kPodCount)
                return _podGos[type - kGuidPodFirst];
            if (type >= kGuidBossBase + BOSS_NIGHTMARE_GROVE && type < kGuidBossBase + kBossCount)
                return InstanceScript::GetGuidData(kGuidBossBase + EndSlotOf(SectionOf(type - kGuidBossBase)));
            if (type == kGuidLimiter)
                return _limiter;
            return InstanceScript::GetGuidData(type);
        }

        // ------------------------------------------------------------------------------------------------------------
        // Update
        // ------------------------------------------------------------------------------------------------------------
        void Update(uint32 diff) override
        {
            InstanceScript::Update(diff);
            if (!_settled)
                Settle();
            events.Update(diff);

            while (uint32 const eventId = events.ExecuteEvent())
            {
                switch (eventId)
                {
                    case EVENT_WATCH:
                        Watch();
                        events.ScheduleEvent(EVENT_WATCH, Milliseconds(kWatchMs));
                        break;
                    default:
                        break;
                }
            }
        }

        // ------------------------------------------------------------------------------------------------------------
        // Save
        // ------------------------------------------------------------------------------------------------------------
        std::string GetSaveData() override
        {
            DmSave save;
            for (uint32 i = 0; i < kBossCount; ++i)
                save.states[i] = Slot(i);
            save.eastWord = _eastWord;
            save.westWord = _westWord;
            save.northWord = _northWord;
            save.section = _section;
            save.favorMask = _favorMask;
            save.yieldedMask = _yieldedMask;
            save.hardMode = _hardMode;
            save.pods = _pods;
            save.podUsed = _podUsed;
            save.chestsPlaced = _chestsPlaced;
            save.chestsLooted = _chestsLooted;
            return FormatDmSave(save);
        }

        // Reads this script's "D M R" string, or the stock "D M L" one (the engine set the completed-encounter mask
        // before Load). Load runs before the map's objects are created: the gate, the pods and the throne apply from
        // their create hooks and the watch.
        void Load(char const* in) override
        {
            if (!in || !*in)
                return;

            DmSave save;
            if (!ParseDmSave(in, save, Heroic(), GetCompletedEncounterMask()))
            {
                LOG_DEBUG(kLog, "{} instance: ignored save '{}'", kLogDungeon, in);
                return;
            }
            if (save.legacy)
                DungeonKit::LogMechanic(kLogDungeon, "instance", "legacy-save", Acore::StringFormat(
                    "stock save read: east={} north={} mask={}", save.eastWord, save.northWord,
                    GetCompletedEncounterMask()));
            _eastWord = save.eastWord;
            _westWord = save.westWord;
            _northWord = save.northWord;
            _section = save.section;
            _favorMask = save.favorMask;
            _yieldedMask = save.yieldedMask;
            _hardMode = save.hardMode;
            _podUsed = save.podUsed;
            _chestsPlaced = save.chestsPlaced;
            _chestsLooted = save.chestsLooted;
            // The saved pick (never re-rolled by a reload); a stock save has none and keeps Initialize's pick.
            if (PodPickValid(save.pods))
                _pods = save.pods;
            else if (!save.legacy)
            {
                DungeonKit::LogMechanic(kLogDungeon, "pods", "pick-invalid", "the saved pick fails; picked again");
                _podUsed = 0;
                _saveDue = true;
            }
            if (save.legacy)
                _saveDue = true;
            // Loading: each slot is TO_BE_DECIDED, so the base stores the state and skips the switch.
            for (uint32 i = 0; i < kBossCount; ++i)
                InstanceScript::SetBossState(i, EncounterState(save.states[i]));
        }

    private:
        // ------------------------------------------------------------------------------------------------------------
        // Helpers
        // ------------------------------------------------------------------------------------------------------------
        uint32 Slot(uint32 id) const
        {
            return SettledSlotState(uint32(GetBossState(id)));
        }

        // A write the instance makes itself (the kill slots, the yield, the backstop).
        void ForceBossState(uint32 id, EncounterState state)
        {
            if (Slot(id) != uint32(state))
                SetBossState(id, state);
        }

        bool Heroic() const
        {
            return instance->IsHeroic();
        }

        Creature* Boss(uint32 slot)
        {
            return GetCreature(kGuidBossBase + slot);
        }

        // The first Update (Load, if any, ran before it): every slot still TO_BE_DECIDED becomes NOT_STARTED through
        // the base's loading branch, so the first live write saves and runs the switch. The words follow the slots.
        void Settle()
        {
            _settled = true;
            for (uint32 i = 0; i < kBossCount; ++i)
            {
                uint32 const state = GetBossState(i);
                if (SettledSlotState(state) != state)
                    InstanceScript::SetBossState(i, EncounterState(SettledSlotState(state)));
            }
            ApplyWordFloors();
            events.ScheduleEvent(EVENT_WATCH, Milliseconds(kWatchMs));
            DungeonKit::LogMechanic(kLogDungeon, "instance", "settle", Acore::StringFormat(
                "words={}/{}/{} section={} favors={} yielded={} hardmode={}{}{} pods={} heroic={}", _eastWord,
                _westWord, _northWord, _section, _favorMask, _yieldedMask, _hardMode[0], _hardMode[1], _hardMode[2],
                _podUsed, Heroic() ? 1 : 0));
            if (_saveDue)
            {
                _saveDue = false;
                SaveToDB();
            }
        }

        void Watch()
        {
            ApplyWestGate();
            WatchDeaths();
            WatchPods();
            WatchLimiter();
            WatchChests("watch");
            WatchThrone();
            ApplyFavorBuffsAll();
            ApplyPrincesChest(GetGameObject(kGuidPrincesChest));
            ApplyKnotQuests(_knot ? instance->GetCreature(_knot) : nullptr);
        }

        void OnSlotChanged(uint32 id, EncounterState state)
        {
            uint32 const section = SectionOf(id);
            if (id == EndSlotOf(section))
                OnEndBossState(section, state);
            switch (id)
            {
                case BOSS_PRINCE:
                    ApplyWestGate();
                    ApplyPrincesChest(GetGameObject(kGuidPrincesChest));
                    break;
                case BOSS_SLIPKIK:
                    ApplyKnotQuests(_knot ? instance->GetCreature(_knot) : nullptr);
                    break;
                case BOSS_ALZZIN:
                    if (state == DONE)
                        WatchPods();    // the ripe pods go (the used one keeps its look)
                    break;
                case BOSS_GORDOK:
                    if (state == DONE)
                        CreditChoRush();
                    break;
                default:
                    break;
            }
            if (state == DONE)
            {
                _deathPending &= ~(1u << id);
                ApplyWordFloors();
                SaveToDB();     // a first write on an unsettled slot is not saved (RB-2)
            }
        }

        // ------------------------------------------------------------------------------------------------------------
        // The stock words (section 3.2 items 3 to 5)
        // ------------------------------------------------------------------------------------------------------------
        void RaiseStockWord(uint32& word, uint32 data, uint32 max, char const* name)
        {
            uint32 const raised = RaiseWord(word, data, max);
            if (raised == word)
                return;
            DungeonKit::LogMechanic(kLogDungeon, "instance", "word", Acore::StringFormat("{} {} -> {}", name, word,
                raised));
            word = raised;
            SaveToDB();
        }

        void ApplyWordFloors()
        {
            _eastWord = EastWordFloor(_eastWord, Slot(BOSS_ZEVRIM), Slot(BOSS_ALZZIN));
            _westWord = WestWordFloor(_westWord, Slot(BOSS_PRINCE), Slot(BOSS_IMMOLTHAR));
            if (Slot(BOSS_GORDOK) == DONE)
                _northWord = kNorthKingDead;
        }

        // ------------------------------------------------------------------------------------------------------------
        // The death backstop
        // ------------------------------------------------------------------------------------------------------------
        void WatchDeaths()
        {
            for (uint32 slot = 0; slot < kEncounterBossCount; ++slot)
            {
                if (!(_deathPending & (1u << slot)))
                    continue;
                if (Slot(slot) == DONE)
                {
                    _deathPending &= ~(1u << slot);
                    continue;
                }
                // The boss and, for the two-body encounters, the half: all found and all dead.
                std::array<Creature*, 2> const units{ { Boss(slot), slot == BOSS_LETHTENDRIS ? GetCreature(kGuidPimgib)
                    : slot == BOSS_ILLYANNA ? GetCreature(kGuidFerra) : nullptr } };
                bool const hasHalf = slot == BOSS_LETHTENDRIS || slot == BOSS_ILLYANNA;
                bool const allFound = units[0] && (!hasHalf || units[1]);
                bool const anyAlive = (units[0] && units[0]->IsAlive()) || (units[1] && units[1]->IsAlive());
                if (anyAlive)
                {
                    _deathPending &= ~(1u << slot);     // the encounter goes on; the next death queues it again
                    continue;
                }
                if (!allFound)
                    continue;                           // a body out of reach (grid unloaded): wait
                _deathPending &= ~(1u << slot);
                DungeonKit::LogMechanic(kLogDungeon, "instance", "death-backstop", Acore::StringFormat(
                    "slot {} ({}) DONE (no boss script wrote it)", slot, kBossNames[slot]));
                ForceBossState(slot, DONE);
            }
        }

        // ------------------------------------------------------------------------------------------------------------
        // The West gate (section 3.2 item 4, s7 #9 A): the force field opens and Immol'thar becomes attackable at the
        // Prince's DONE. The pylon word gates nothing; the Summoners are left as they are.
        // ------------------------------------------------------------------------------------------------------------
        void ApplyForceField(GameObject* go)
        {
            if (go && WestGateOpen(Slot(BOSS_PRINCE)) && go->GetGoState() != GO_STATE_ACTIVE)
                go->SetGoState(GO_STATE_ACTIVE);
        }

        void ApplyImmoltharGate(Creature* immolthar)
        {
            if (!immolthar || !immolthar->IsAlive())
                return;
            bool const held = ImmoltharHeld(Slot(BOSS_PRINCE));
            if (held && !immolthar->HasUnitFlag(UNIT_FLAG_NON_ATTACKABLE))
                immolthar->SetUnitFlag(UNIT_FLAG_NON_ATTACKABLE);
            else if (!held && immolthar->HasUnitFlag(UNIT_FLAG_NON_ATTACKABLE))
            {
                immolthar->RemoveUnitFlag(UNIT_FLAG_NON_ATTACKABLE);
                DungeonKit::LogMechanic(kLogDungeon, "immolthar", "gate-open");
            }
        }

        void ApplyWestGate()
        {
            ApplyForceField(GetGameObject(kGuidForceField));
            ApplyImmoltharGate(Boss(BOSS_IMMOLTHAR));
        }

        // The Prince's Chest (INT section 8, R-1-W): unlocked whenever the Prince's slot is DONE. Its stock SmartAI
        // only unlocks it while the West word is exactly 2, which a reload after Immol'thar's DONE (word 3) skips.
        void ApplyPrincesChest(GameObject* go)
        {
            if (!go || !PrincesChestOpen(Slot(BOSS_PRINCE))
                || !go->HasGameObjectFlag(GO_FLAG_NOT_SELECTABLE))
                return;
            go->RemoveGameObjectFlag(GO_FLAG_NOT_SELECTABLE);
            DungeonKit::LogMechanic(kLogDungeon, "prince", "chest-unlocked");
        }

        // ------------------------------------------------------------------------------------------------------------
        // Knot Thingan (R-1-N M4): no quest giver flag while Slip'kik's slot is not DONE, so an early Shackle Key
        // cannot free (and despawn) him before Slip'kik's Trap Part hand-in. His template's flag comes back at the
        // DONE (a respawn restores the template flags: the watch clears them again).
        // ------------------------------------------------------------------------------------------------------------
        void ApplyKnotQuests(Creature* knot)
        {
            if (!knot || !knot->IsAlive())
                return;
            CreatureTemplate const* tmpl = knot->GetCreatureTemplate();
            bool const giver = tmpl && (tmpl->npcflag & UNIT_NPC_FLAG_QUESTGIVER);
            bool const open = KnotQuestsOpen(Slot(BOSS_SLIPKIK));
            bool const has = knot->HasNpcFlag(UNIT_NPC_FLAG_QUESTGIVER);
            if (!open && has)
            {
                knot->RemoveNpcFlag(UNIT_NPC_FLAG_QUESTGIVER);
                DungeonKit::LogMechanic(kLogDungeon, "slipkik", "knot-quests", "held");
            }
            else if (open && giver && !has)
            {
                knot->SetNpcFlag(UNIT_NPC_FLAG_QUESTGIVER);
                DungeonKit::LogMechanic(kLogDungeon, "slipkik", "knot-quests", "open");
            }
        }

        // ------------------------------------------------------------------------------------------------------------
        // The hard modes (section 3.7, s7 #15 A, #17 A)
        // ------------------------------------------------------------------------------------------------------------
        ArmInputs InputsOf(uint32 section) const
        {
            ArmInputs in;
            in.heroic = Heroic();
            in.flag = _hardMode[section - 1];
            in.endSlot = Slot(EndSlotOf(section));
            in.princeSlot = section == SECTION_WEST ? Slot(BOSS_PRINCE) : uint32(NOT_STARTED);
            in.favorMask = section == SECTION_NORTH ? _favorMask : 0;
            return in;
        }

        // A trigger's arm request (DireMaulKit::ArmHardMode checked the player side): every rule again here. East
        // carries the pod's number (0: a direct request, no pod used).
        void ArmRequest(uint32 section, uint32 pod)
        {
            if (section < SECTION_EAST || section > SECTION_NORTH)
                return;
            ArmVerdict const verdict = HardModeArmCheck(section, InputsOf(section));
            if (verdict == ARM_OK && pod && (pod > kPodCount || _podUsed || _podGos[pod - 1].IsEmpty()))
            {
                DungeonKit::LogMechanic(kLogDungeon, "pods", "use-refused", Acore::StringFormat("pod={} used={}", pod,
                    _podUsed));
                return;
            }
            if (verdict != ARM_OK)
            {
                DungeonKit::LogMechanic(kLogDungeon, kSectionNames[section], "hardmode-refused", Acore::StringFormat(
                    "instance {} pod={}", kArmVerdictNames[verdict], pod));
                return;
            }
            _hardMode[section - 1] = 1;
            DungeonKit::LogMechanic(kLogDungeon, kSectionNames[section], "hardmode-flag", Acore::StringFormat(
                "1 pod={}", pod));
            if (pod)
                UsePod(pod);
            SaveToDB();
        }

        void GmHardMode(uint32 section, uint32 value)
        {
            if (section < SECTION_EAST || section > SECTION_NORTH)
                return;
            if (!GmHardModeAllowed(Heroic(), Slot(EndSlotOf(section)), value))
            {
                LOG_INFO(kLog, "{} instance: gm hard mode {} {} refused", kLogDungeon, section, value);
                return;
            }
            _hardMode[section - 1] = value ? 1 : 0;
            DungeonKit::LogMechanic(kLogDungeon, kSectionNames[section], "hardmode-flag", Acore::StringFormat(
                "{} (gm)", _hardMode[section - 1]));
            SaveToDB();
        }

        // The end boss of `section`: the pull snapshot and the loot bit at IN_PROGRESS, the kill slot and the chest
        // inside his DONE, nothing kept from a wipe but the flag.
        void OnEndBossState(uint32 section, EncounterState state)
        {
            uint32 const i = section - 1;
            switch (state)
            {
                case IN_PROGRESS:
                    _pullArmed[i] = PullArmed(Heroic(), _hardMode[i]);
                    ApplyHardModeLoot(section);
                    if (_pullArmed[i])
                        DungeonKit::LogMechanic(kLogDungeon, kSectionNames[section], "hardmode-pull");
                    break;
                case DONE:
                {
                    // His loot is already filled (Unit::Kill, before JustDied); the hard mode items are in the chest.
                    if (_pullArmed[i])
                    {
                        ForceBossState(KillSlotOf(section), DONE);
                        DungeonKit::LogMechanic(kLogDungeon, kSectionNames[section], "hardmode-kill");
                        Creature* boss = Boss(EndSlotOf(section));
                        Point3 const spot = ChestReloadSpot(HardModeChestOf(section));
                        PlaceChest(HardModeChestOf(section), boss ? boss->GetPosition() : Position(spot.x, spot.y,
                            spot.z, spot.o), "kill");
                        if (section == SECTION_NORTH)
                        {
                            Point3 const& t = kTributeChestSpot;
                            PlaceChest(CHEST_TRIBUTE, Position(t.x, t.y, t.z, t.o), "kill");
                        }
                    }
                    _pullArmed[i] = false;
                    break;
                }
                default:                        // a wipe or an evade: the flag stays (s7 #15 A)
                    _pullArmed[i] = false;
                    ApplyHardModeLoot(section);
                    break;
            }
        }

        // Item variants IV7 (the Deadmines pattern): the bit (LootMode 2) rides the end boss while the pull is armed
        // and he is not dead (rule 1: at the pull, never in JustDied). Under s7 #34 A his lootid has no LootMode 2
        // rows (the hard mode items are only in the caches 301495-301497), so the bit drops nothing today.
        void ApplyHardModeLoot(uint32 section, Creature* boss = nullptr)
        {
            if (section < SECTION_EAST || section > SECTION_NORTH)
                return;
            if (!boss)
                boss = Boss(EndSlotOf(section));
            if (boss && boss->IsAlive())
                DungeonKit::SetHardModeLoot(boss, HardModeLootLit(_pullArmed[section - 1],
                    Slot(EndSlotOf(section))));
        }

        // s7 #8 A: Cho'Rush's encounter row 367 at the King's DONE (the King's 368 came from his kill).
        void CreditChoRush()
        {
            Unit* source = GetCreature(kGuidChoRush);
            if (!source)
                source = Boss(BOSS_GORDOK);
            if (!source)
            {
                LOG_ERROR(kLog, "{} instance: no Cho'Rush or King to credit encounter {} from", kLogDungeon,
                    kChoRushEncounter);
                return;
            }
            instance->UpdateEncounterState(ENCOUNTER_CREDIT_KILL_CREATURE, NPC_CHORUSH, source);
            DungeonKit::LogMechanic(kLogDungeon, "gordok", "chorush-credit", Acore::StringFormat("encounter {}",
                kChoRushEncounter));
        }

        // ------------------------------------------------------------------------------------------------------------
        // The favors (section 3.2 items 5 and 7, s7 #16 A)
        // ------------------------------------------------------------------------------------------------------------
        // The yield commit: KT-DM's Yield calls it first (then ApplyYieldedState and the walk); the GM's yield also
        // does the unit part and the throne.
        void CommitYield(uint32 slot, bool gm)
        {
            Creature* henchman = IsHenchmanSlot(slot) ? Boss(slot) : nullptr;
            YieldVerdict const verdict = YieldCheck(slot, slot < kBossCount ? Slot(slot) : uint32(NOT_STARTED),
                henchman && henchman->IsAlive());
            if (verdict != YIELD_OK)
            {
                DungeonKit::LogMechanic(kLogDungeon, "favors", "yield-refused", Acore::StringFormat("slot={} {} gm={}",
                    slot, kYieldVerdictNames[verdict], gm ? 1 : 0));
                return;
            }
            uint32 const favor = *FavorOfSlot(slot);
            _favorMask |= FavorBit(favor);
            _yieldedMask |= FavorBit(favor);
            ForceBossState(slot, DONE);
            instance->UpdateEncounterState(ENCOUNTER_CREDIT_KILL_CREATURE, henchman->GetEntry(), henchman);
            // A yield binds the heroic lock as a kill does (Unit::Kill binds only for a killed INSTANCE_BIND creature;
            // UpdateEncounterState credits without binding).
            if (instance->IsRaidOrHeroicDungeon())
                if (InstanceMap* map = instance->ToInstanceMap())
                    map->PermBindAllPlayers();
            DungeonKit::LogMechanic(kLogDungeon, kFavorNames[favor], "yield", Acore::StringFormat(
                "favors={} yielded={} gm={}", _favorMask, _yieldedMask, gm ? 1 : 0));
            ApplyFavorBuffsAll();
            PlaceChest(CHEST_YIELD_FIRST + favor, henchman->GetPosition(), gm ? "gm-yield" : "yield");
            if (gm)
            {
                ApplyYieldedState(henchman, favor);
                _pendingThrone |= FavorBit(favor);
                WatchThrone();
            }
            SaveToDB();
        }

        // A yielded henchman after a reload (or the GM's yield): friendly, at his throne spot, home there.
        void WatchThrone()
        {
            for (uint32 favor = 0; favor < kFavorCount; ++favor)
            {
                if (!(_pendingThrone & FavorBit(favor)))
                    continue;
                Creature* henchman = Boss(SlotOfFavor(favor));
                if (!henchman || !henchman->IsAlive())
                    continue;
                _pendingThrone &= ~FavorBit(favor);
                Position const spot = ThroneSpot(favor);
                ApplyYieldedState(henchman, favor);
                henchman->SetHomePosition(spot);
                henchman->NearTeleportTo(spot.GetPositionX(), spot.GetPositionY(), spot.GetPositionZ(),
                    spot.GetOrientation());
                DungeonKit::LogMechanic(kLogDungeon, kFavorNames[favor], "throne", "placed");
            }
        }

        bool BuffSpellKnown(uint32 favor)
        {
            if (sSpellMgr->GetSpellInfo(kFavorBuffs[favor]))
                return true;
            if (!_buffMissingLogged)
                LOG_ERROR(kLog, "{} instance: favor buff {} has no spell row; the favor buffs stay off", kLogDungeon,
                    kFavorBuffs[favor]);
            _buffMissingLogged = true;
            return false;
        }

        // s7 #16 A, R11 A: on every living player standing in the North wing while the favor is held and the King is
        // not DONE; taken off a player outside North (where he stands at each watch: ruling 12) or when the favor goes
        // (GM); never at the King's death (it just is not put on again). Leaving the map ends it (the spell's
        // CHANGE_MAP interrupt).
        void ApplyFavorBuffs(Player* player)
        {
            if (!player || !player->IsInWorld() || !player->IsAlive() || player->IsGameMaster())
                return;
            uint32 const king = Slot(BOSS_GORDOK);
            uint32 const section = SectionAt(player->GetPositionX(), player->GetPositionY());
            for (uint32 favor = 0; favor < kFavorCount; ++favor)
            {
                uint32 const spell = kFavorBuffs[favor];
                bool const has = player->HasAura(spell);
                if (!has && FavorBuffDue(_favorMask, favor, king, section) && BuffSpellKnown(favor))
                    player->AddAura(spell, player);
                else if (has && FavorBuffOff(_favorMask, favor, section))
                    player->RemoveAurasDueToSpell(spell);
            }
        }

        void ApplyFavorBuffsAll()
        {
            instance->DoForAllPlayers([this](Player* player) { ApplyFavorBuffs(player); });
        }

        // ------------------------------------------------------------------------------------------------------------
        // The Fel-ripe Pods (section 3.2 item 3, F38, s7 #15 A)
        // ------------------------------------------------------------------------------------------------------------
        void PickNewPods(char const* how)
        {
            std::optional<PodPick> const pick = PickPods([](uint32 n) { return urand(0, n - 1); });
            if (!pick)
            {
                LOG_ERROR(kLog, "{} instance: no pod pick in {} tries; the pods stay off", kLogDungeon,
                    kPodPickTries);
                return;
            }
            _pods = *pick;
            DungeonKit::LogMechanic(kLogDungeon, "pods", "pick", Acore::StringFormat("{} {} {} {} {} how={}",
                kPodSpots[_pods[0]].guid, kPodSpots[_pods[1]].guid, kPodSpots[_pods[2]].guid, kPodSpots[_pods[3]].guid,
                kPodSpots[_pods[4]].guid, how));
        }

        bool PodsStand() const
        {
            return PodPickValid(_pods) && (RipePodsStand(Heroic(), Slot(BOSS_ALZZIN)) || _podsGm);
        }

        void RemovePodObject(uint32 i)
        {
            if (GameObject* go = _podGos[i] ? instance->GetGameObject(_podGos[i]) : nullptr)
                go->Delete();
            _podGos[i].Clear();
            _podUsedLook[i] = false;
            if (Creature* glow = _podGlows[i] ? instance->GetCreature(_podGlows[i]) : nullptr)
                glow->DespawnOrUnsummon();
            _podGlows[i].Clear();
        }

        GameObject* PlacePodObject(uint32 i, uint32 entry)
        {
            if (!sObjectMgr->GetGameObjectTemplate(entry))
            {
                if (!_podMissingLogged)
                    LOG_ERROR(kLog, "{} instance: pod {} has no gameobject_template; the pods stay off", kLogDungeon,
                        entry);
                _podMissingLogged = true;
                return nullptr;
            }
            PodSpot const& s = kPodSpots[_pods[i]];
            float const o = float(urand(0, 628)) / 100.f;
            GameObject* go = instance->SummonGameObject(entry, s.x, s.y, s.z, o, 0.f, 0.f, std::sin(o / 2.f),
                std::cos(o / 2.f), kPodRespawnSecs);
            if (go)
                _podGos[i] = go->GetGUID();
            return go;
        }

        void PlaceGlow(uint32 i)
        {
            if (!sObjectMgr->GetCreatureTemplate(NPC_FEL_RIPE_GLOW))
            {
                if (!_glowMissingLogged)
                    LOG_ERROR(kLog, "{} instance: glow stalker {} has no creature_template", kLogDungeon,
                        uint32(NPC_FEL_RIPE_GLOW));
                _glowMissingLogged = true;
                return;
            }
            PodSpot const& s = kPodSpots[_pods[i]];
            if (TempSummon* glow = instance->SummonCreature(NPC_FEL_RIPE_GLOW, Position(s.x, s.y, s.z, 0.f)))
            {
                _podGlows[i] = glow->GetGUID();
                if (sSpellMgr->GetSpellInfo(SPELL_FEL_RIPE_GLOW))
                    glow->AddAura(SPELL_FEL_RIPE_GLOW, glow);
            }
        }

        // The ripe pods stand (heroic, Alzzin not DONE, none used); the used one keeps its look until the reset.
        void WatchPods()
        {
            bool const stand = PodsStand();
            for (uint32 i = 0; i < kPodCount; ++i)
            {
                bool const used = _podUsed == i + 1;
                bool const want = PodPickValid(_pods) && (used || (stand && !_podUsed));
                GameObject* go = _podGos[i] ? instance->GetGameObject(_podGos[i]) : nullptr;
                if (!want || (go && _podUsedLook[i] != used))
                {
                    if (!_podGos[i].IsEmpty() || !_podGlows[i].IsEmpty())
                        RemovePodObject(i);
                    go = nullptr;
                }
                if (!want)
                    continue;
                if (!go)
                    _podGos[i].Clear();     // lost to a grid unload: placed again below
                PodSpot const& s = kPodSpots[_pods[i]];
                if (!go && instance->IsGridLoaded(s.x, s.y))
                {
                    if (PlacePodObject(i, used ? GO_FEL_RIPE_POD_USED : GO_FEL_RIPE_POD))
                    {
                        _podUsedLook[i] = used;
                        if (!used)
                            PlaceGlow(i);
                    }
                }
            }
            SyncStockPods();
        }

        // A stock pod row on a spot where a ripe or used pod stands hides (a phase no player shares).
        void SyncStockPod(GameObject* go)
        {
            if (!go)
                return;
            std::optional<uint32> const i = PodPickValid(_pods) ? PickedPodOfGuid(_pods, uint32(go->GetSpawnId()))
                : std::nullopt;
            bool const hide = i && !_podGos[*i].IsEmpty();
            uint32 const want = hide ? kHiddenPhase : uint32(PHASEMASK_NORMAL);
            if (go->GetPhaseMask() != want)
                go->SetPhaseMask(want, go->IsInWorld());
        }

        void SyncStockPods()
        {
            for (ObjectGuid const& guid : _stockPods)
                SyncStockPod(instance->GetGameObject(guid));
        }

        // The pod's use (the East arm committed): the burst, the used look, the other four go.
        void UsePod(uint32 pod)
        {
            uint32 const i = pod - 1;
            _podUsed = pod;
            if (Creature* glow = _podGlows[i] ? instance->GetCreature(_podGlows[i]) : nullptr)
            {
                glow->RemoveAurasDueToSpell(SPELL_FEL_RIPE_GLOW);
                if (sSpellMgr->GetSpellInfo(SPELL_FEL_RIPE_BURST))
                    glow->CastSpell(glow, SPELL_FEL_RIPE_BURST, true);
                glow->DespawnOrUnsummon(Milliseconds(kGlowDespawnMs));
            }
            _podGlows[i].Clear();
            DungeonKit::LogMechanic(kLogDungeon, "pods", "used", Acore::StringFormat("pod={} spot={}", pod,
                kPodSpots[_pods[i]].guid));
            WatchPods();
        }

        // `.dbtest diremaul east pods ...`: 1 picks five new spots (and clears the use), 2 places them on any
        // difficulty.
        void GmPods(uint32 data)
        {
            if (data == 1)
            {
                for (uint32 i = 0; i < kPodCount; ++i)
                    RemovePodObject(i);
                _podUsed = 0;
                PickNewPods("gm");
                SaveToDB();
            }
            else if (data == 2)
                _podsGm = true;
            WatchPods();
        }

        // ------------------------------------------------------------------------------------------------------------
        // The Arcane Limiter (section 3.2 item 4, s7 #15 A): heroic, in the Athenaeum, the whole run
        // ------------------------------------------------------------------------------------------------------------
        void WatchLimiter()
        {
            if (!Heroic())
                return;
            if (GameObject* go = _limiter ? instance->GetGameObject(_limiter) : nullptr)
                if (go->isSpawned())
                    return;
            _limiter.Clear();
            Point3 const& at = kLimiterSpot;
            if (!instance->IsGridLoaded(at.x, at.y))
                return;
            if (!sObjectMgr->GetGameObjectTemplate(GO_ARCANE_LIMITER))
            {
                if (!_limiterMissingLogged)
                    LOG_ERROR(kLog, "{} instance: the Limiter {} has no gameobject_template", kLogDungeon,
                        uint32(GO_ARCANE_LIMITER));
                _limiterMissingLogged = true;
                return;
            }
            float const half = at.o / 2.f;
            if (GameObject* go = instance->SummonGameObject(GO_ARCANE_LIMITER, at.x, at.y, at.z, at.o, 0.f, 0.f,
                std::sin(half), std::cos(half), kPodRespawnSecs))
            {
                _limiter = go->GetGUID();
                DungeonKit::LogMechanic(kLogDungeon, "west", "limiter", "placed");
            }
        }

        // ------------------------------------------------------------------------------------------------------------
        // The chests (s7 #17 A, #34 A): placed at the event, placed again after a reload until emptied
        // ------------------------------------------------------------------------------------------------------------
        void PlaceChest(uint32 chest, Position const& at, char const* how)
        {
            if (chest >= kChestCount || (_chestsLooted & ChestBit(chest)))
                return;
            if (GameObject* old = _chests[chest] ? instance->GetGameObject(_chests[chest]) : nullptr)
                if (old->isSpawned())
                    return;
            uint32 const entry = ChestEntry(chest, Heroic());
            if (!sObjectMgr->GetGameObjectTemplate(entry))
            {
                if (!(_chestMissingLogged & ChestBit(chest)))
                    LOG_ERROR(kLog, "{} instance: chest {} ({}) has no gameobject_template; not placed", kLogDungeon,
                        entry, kChestNames[chest]);
                _chestMissingLogged |= ChestBit(chest);
                return;
            }
            float z = instance->GetHeight(at.GetPositionX(), at.GetPositionY(), at.GetPositionZ() + 2.f);
            if (z <= INVALID_HEIGHT)
                z = at.GetPositionZ();
            float const o = at.GetOrientation();
            if (GameObject* go = instance->SummonGameObject(entry, at.GetPositionX(), at.GetPositionY(), z, o, 0.f, 0.f,
                std::sin(o / 2.f), std::cos(o / 2.f), kChestRespawnSecs))
            {
                if (chest == CHEST_TRIBUTE)
                    go->SetLootMode(kTributeFullLoot);
                _chests[chest] = go->GetGUID();
                _chestSpots[chest] = Position(at.GetPositionX(), at.GetPositionY(), z, o);
                _chestsPlaced |= ChestBit(chest);
                DungeonKit::LogMechanic(kLogDungeon, "instance", "chest", Acore::StringFormat("{} placed entry={} "
                    "how={}", kChestNames[chest], entry, how));
                SaveToDB();
            }
        }

        void WatchChests(char const* how)
        {
            ChestInputs in;
            in.yieldedMask = _yieldedMask;
            for (uint32 s = 0; s < kSectionCount; ++s)
                in.killSlots[s] = Slot(KillSlotOf(s + 1));
            for (uint32 c = 0; c < kChestCount; ++c)
            {
                if (_chestsLooted & ChestBit(c))
                    continue;
                bool const tracked = !_chests[c].IsEmpty();
                GameObject* go = tracked ? instance->GetGameObject(_chests[c]) : nullptr;
                if (tracked && !go && !instance->IsGridLoaded(_chestSpots[c].GetPositionX(),
                    _chestSpots[c].GetPositionY()))
                {
                    _chests[c].Clear();     // gone with its grid, not looted: placed again when the grid loads
                    continue;
                }
                if (ChestEmptied(tracked, go != nullptr, go && go->isSpawned()))
                {
                    _chestsLooted |= ChestBit(c);
                    _chests[c].Clear();
                    DungeonKit::LogMechanic(kLogDungeon, "instance", "chest", Acore::StringFormat("{} emptied",
                        kChestNames[c]));
                    SaveToDB();
                    continue;
                }
                Point3 const spot = ChestReloadSpot(c);
                if (ChestPlaceDue(ChestEarned(c, in), false, go != nullptr, instance->IsGridLoaded(spot.x, spot.y)))
                    PlaceChest(c, Position(spot.x, spot.y, spot.z, spot.o), how);
            }
        }

        EventMap events;
        bool _settled = false;
        bool _saveDue = false;

        // Saved run data
        uint32 _eastWord = 0;
        uint32 _westWord = 0;
        uint32 _northWord = 0;
        uint32 _section = 0;
        uint32 _favorMask = 0;
        uint32 _yieldedMask = 0;
        std::array<uint32, kSectionCount> _hardMode{};
        PodPick _pods{ { kPodNone, kPodNone, kPodNone, kPodNone, kPodNone } };
        uint32 _podUsed = 0;
        uint32 _chestsPlaced = 0;
        uint32 _chestsLooted = 0;

        // Per load (rebuilt after a reload)
        std::array<ObjectGuid, kPodCount> _podGos{};
        std::array<ObjectGuid, kPodCount> _podGlows{};
        std::array<bool, kPodCount> _podUsedLook{};
        std::vector<ObjectGuid> _stockPods;
        bool _podsGm = false;
        ObjectGuid _limiter;
        std::array<ObjectGuid, kChestCount> _chests{};
        std::array<Position, kChestCount> _chestSpots{};
        uint32 _pendingThrone = 0;
        ObjectGuid _knot;                   // Knot Thingan 14338 (his quests wait for Slip'kik's DONE)
        uint32 _deathPending = 0;
        bool _gmSlotWrite = false;          // DATA_GM_SLOT's write in flight: past the DONE-stays-DONE rule
        bool _retiredWriteLogged = false;
        bool _buffMissingLogged = false;
        bool _podMissingLogged = false;
        bool _glowMissingLogged = false;
        bool _limiterMissingLogged = false;
        uint32 _chestMissingLogged = 0;

        // Per pull
        std::array<bool, kSectionCount> _pullArmed{};
    };

    InstanceScript* GetInstanceScript(InstanceMap* map) const override
    {
        return new instance_dire_maul_rework_InstanceMapScript(map);
    }
};

void AddSC_instance_dire_maul_rework()
{
    new instance_dire_maul_rework();
}
