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

// The Uldaman build's instance script (handoff section 3.2, WP-S0), registered under the stock name `instance_uldaman`
// (section 7 #2 A): modules load after the core scripts, and a database-bound script registered later under the same
// name replaces the earlier one (ScriptRegistry::AddALScripts), so map 70's instance_template row is untouched and the
// stock InstanceMapScript is replaced at load. The three spell scripts the stock AddSC_instance_uldaman registers stay
// registered and keep working against the stock data ids (rule 41): spell_uldaman_sub_boss_agro_keepers (11568, wakes
// the nearest Keeper with AI()->SetData(1, 1)), spell_uldaman_boss_agro_archaedas (10340: refused while GetData(2) is
// IN_PROGRESS or DONE, the #8024 guard, else SetData(2, IN_PROGRESS) and wakes Archaedas) and
// spell_uldaman_stoned_aura (10255, and the shared copy 214721 the Keepers and Archaedas wear).
//
// It replaces src/server/scripts/EasternKingdoms/Uldaman/instance_uldaman.cpp (untouched; #8024 is 77e46769f by
// patou01) and mirrors none of its code: data id 0 (the Keystone used), 1 (the Stone Keepers done) and 2 (Archaedas)
// keep their numbers and meanings, their door effects are this script's door rules, and the stock "U D a b c" save
// loads with its meanings. Stock authors: Yehonal, Jelle Meeus, patou01, Skjalf, Kargatum, Francesco Borzi
// (FACTS-STOCK 1.7). Each upstream merge re-diffs the stock file.
//
// What is new: 10 boss slots (slot = DungeonEncounter bit; slot 9 the hard mode kill); the doors latched open or shut
// by rule (the Echomok and West Temple Doors open from the load, s7 #15 A, #16 A; the east Temple Door at the Keepers'
// DONE; the lower door shut only while Archaedas fights; the Vault at his DONE); Ironaya's release kept on the
// Keystone's timer and restored after a reload (s7 #13 B, #14 A: the Seal latched, her held flags removed); the Stone
// Keepers' trial frame (s7 #17 A: the controller summoned at the first wake, the credit spell, the door and the chest
// at slot 8 DONE); the End NPC at Archaedas's DONE on normal and after a reload; the Conduit latch, the hard mode flag
// committed at Ironaya's death, Archaedas's verdict (RB-24), slot 9 and the loot bit; the run's Finder section; the
// "ULD" save with the stock "U D" reader.

#include "Creature.h"
#include "CreatureAI.h"
#include "DungeonKit.h"
#include "DungeonKitWings.h"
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
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "UldamanKit.h"
#include "UldamanRework.h"
#include <array>
#include <cmath>

using namespace UldamanRework;

static_assert(DungeonKit::State::NotStarted == NOT_STARTED && DungeonKit::State::InProgress == IN_PROGRESS
    && DungeonKit::State::Fail == FAIL && DungeonKit::State::Done == DONE
    && DungeonKit::State::Special == SPECIAL && DungeonKit::State::ToBeDecided == TO_BE_DECIDED,
    "DungeonKitState.h mirrors InstanceScript.h's EncounterState");
static_assert(kMapUldaman == MAP_ULDAMAN, "map 70");
static_assert(kGoStateActive == GO_STATE_ACTIVE && kGoStateReady == GO_STATE_READY, "GameObjectData.h GOState");
static_assert(kIronayaHeldUnitFlags == uint32(UNIT_FLAG_NON_ATTACKABLE | UNIT_FLAG_NOT_SELECTABLE),
    "Ironaya's template flags");

namespace
{
    char constexpr kLog[] = "module.dungeonbosses";

    // The spawned bosses (never summoned: cpp-scripts.md, the ObjectData pitfall), the doors and the altars. The four
    // Keepers share one entry and the summons are ours: all tracked by hand.
    ObjectData const creatureData[] =
    {
        { NPC_REVELOSH,             kGuidBossBase + BOSS_REVELOSH               },
        { NPC_BAELOG,               kGuidBossBase + BOSS_LOST_DWARVES           },
        { NPC_IRONAYA,              kGuidBossBase + BOSS_IRONAYA                },
        { NPC_OBSIDIAN_SENTINEL,    kGuidBossBase + BOSS_OBSIDIAN_SENTINEL      },
        { NPC_ANCIENT_STONE_KEEPER, kGuidBossBase + BOSS_ANCIENT_STONE_KEEPER   },
        { NPC_GALGANN,              kGuidBossBase + BOSS_GALGANN                },
        { NPC_GRIMLOK,              kGuidBossBase + BOSS_GRIMLOK                },
        { NPC_ARCHAEDAS,            kGuidBossBase + BOSS_ARCHAEDAS              },
        { NPC_ERIC,                 kGuidEric                                   },
        { NPC_OLAF,                 kGuidOlaf                                   },
        { 0,                        0                                           }
    };

    ObjectData const gameObjectData[] =
    {
        { GO_KEYSTONE,          kGuidKeystone           },
        { GO_SEAL_OF_KHAZMUL,   kGuidSeal               },
        { GO_ECHOMOK_DOOR,      kGuidEchomokDoor        },
        { GO_TEMPLE_DOOR_EAST,  kGuidTempleDoorEast     },
        { GO_TEMPLE_DOOR_WEST,  kGuidTempleDoorWest     },
        { GO_TEMPLE_DOOR_LOWER, kGuidTempleDoorLower    },
        { GO_ANCIENT_VAULT,     kGuidVault              },
        { GO_ALTAR_KEEPERS,     kGuidAltarKeepers       },
        { GO_ALTAR_ARCHAEDAS,   kGuidAltarArchaedas     },
        { 0,                    0                       }
    };

    // The doors the instance applies its rules to (UldamanRework.h DoorShouldBeOpen), by guid key.
    std::array<uint32, 7> constexpr kManagedDoors{ { kGuidKeystone, kGuidSeal, kGuidEchomokDoor, kGuidTempleDoorEast,
        kGuidTempleDoorWest, kGuidTempleDoorLower, kGuidVault } };

    enum UldamanInstanceEvents
    {
        EVENT_WATCH = 1,    // every kWatchMs: the doors, Ironaya's release, the chest, the End NPC, the altar guard
    };

    uint32 constexpr kWatchMs = 2000;
    uint32 constexpr kChestRespawnSecs = DAY;   // a placed chest's respawn time (it is consumed when emptied)

    // Open, latched and not selectable (a click can neither shut nor reopen it; the SM / ZF / GN pattern). The loot
    // state is set last and only on a door not already open and activated (GN R-1-FW B1: no door here has an AI, but
    // the guard costs nothing).
    void OpenLatched(GameObject* go)
    {
        if (!go)
            return;
        go->SetGameObjectFlag(GO_FLAG_IN_USE);
        go->SetGameObjectFlag(GO_FLAG_NOT_SELECTABLE);
        bool const wasOpen = go->GetGoState() == GO_STATE_ACTIVE;
        if (!wasOpen)
            go->SetGoState(GO_STATE_ACTIVE);
        if (!(wasOpen && go->getLootState() == GO_ACTIVATED))
            go->SetLootState(GO_ACTIVATED);
    }

    // Shut by hand (GO_STATE_READY, GO_READY) and not selectable, never through ResetDoorOrButton: its
    // GO_JUST_DEACTIVATED path despawns a door with its respawn delay (LESSONS A.2 #13).
    void ShutDoor(GameObject* go)
    {
        if (!go)
            return;
        if (go->GetGoState() != GO_STATE_READY)
            go->SetGoState(GO_STATE_READY);
        if (go->getLootState() != GO_READY)
            go->SetLootState(GO_READY);
        go->RemoveGameObjectFlag(GO_FLAG_IN_USE);
        go->SetGameObjectFlag(GO_FLAG_NOT_SELECTABLE);
    }
}

class instance_uldaman_rework : public InstanceMapScript
{
public:
    instance_uldaman_rework() : InstanceMapScript(kInstanceScriptName, MAP_ULDAMAN) { }

    struct instance_uldaman_rework_InstanceMapScript : public InstanceScript
    {
        explicit instance_uldaman_rework_InstanceMapScript(Map* map) : InstanceScript(map)
        {
            SetHeaders(kSaveHeader);
            SetBossNumber(kBossCount);
            LoadObjectData(creatureData, gameObjectData);
        }

        // ------------------------------------------------------------------------------------------------------------
        // Players: the run's Finder section (the first LFG group to enter decides; saved)
        // ------------------------------------------------------------------------------------------------------------
        void OnPlayerEnter(Player* player) override
        {
            InstanceScript::OnPlayerEnter(player);
            if (_section || !player)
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

            switch (go->GetEntry())
            {
                case GO_SEAL_OF_KHAZMUL:
                    if (SealLatchAtCreate(_ironayaDoors))
                        _sealLatched = true;
                    [[fallthrough]];
                case GO_KEYSTONE:
                case GO_ECHOMOK_DOOR:
                case GO_TEMPLE_DOOR_EAST:
                case GO_TEMPLE_DOOR_WEST:
                case GO_TEMPLE_DOOR_LOWER:
                case GO_ANCIENT_VAULT:
                    ApplyDoor(go);
                    break;
                case GO_KEEPERS_CHEST:
                case GO_KEEPERS_CHEST_HEROIC:
                    _chest = go->GetGUID();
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
                case NPC_IRONAYA:
                    // A reload with the Keystone used, or a GM respawn after her release (FACTS-STOCK flag 2).
                    if (IronayaShouldBeFree(_sealLatched, Slot(BOSS_IRONAYA)))
                        FreeIronaya(creature, "create");
                    break;
                case NPC_STONE_KEEPER:
                    if (std::optional<uint32> const index = KeeperIndexOf(creature->GetSpawnId()))
                        _keepers[*index] = creature->GetGUID();
                    // The stock rule: a dead Keeper comes back while the trial is not DONE.
                    if (KeeperRespawnDue(!creature->IsAlive(), Slot(BOSS_STONE_KEEPERS)))
                        creature->Respawn();
                    break;
                case NPC_ARCHAEDAS:
                    ApplyHardModeLoot(creature);    // a respawned body starts unlit
                    break;
                default:
                    break;
            }
        }

        // ------------------------------------------------------------------------------------------------------------
        // Boss states
        // ------------------------------------------------------------------------------------------------------------
        bool SetBossState(uint32 id, EncounterState state) override
        {
            // Loading, or a slot's first write (a BossAI's _Reset): the base stores it onto TO_BE_DECIDED and returns
            // false, so nothing below fires from it.
            if (!InstanceScript::SetBossState(id, state))
                return false;

            switch (id)
            {
                case BOSS_IRONAYA:
                    OnIronayaState(state);
                    break;
                case BOSS_ARCHAEDAS:
                    OnArchaedasState(state);
                    break;
                case BOSS_STONE_KEEPERS:
                    if (state == DONE)
                        OnTrialDone();
                    break;
                default:
                    break;
            }
            return true;
        }

        // ------------------------------------------------------------------------------------------------------------
        // Data
        // ------------------------------------------------------------------------------------------------------------
        void SetData(uint32 type, uint32 data) override
        {
            switch (type)
            {
                case DATA_IRONAYA_DOORS:
                    if (data == DONE)
                        MarkKeystoneUsed("keystone");
                    return;
                case DATA_STONE_KEEPERS:
                    // The stock Keepers' SmartAI writes it at every death (the first counts); D8's rev drops those rows
                    // and its controller ends the trial through DATA_TRIAL_STATE.
                    if (data == DONE)
                        ForceBossState(BOSS_STONE_KEEPERS, DONE);
                    return;
                case DATA_ARCHAEDAS:
                    if (std::optional<uint32> const slot = ArchaedasSlotFromStockData(data))
                        ForceBossState(BOSS_ARCHAEDAS, EncounterState(*slot));
                    return;
                case DATA_HARD_MODE:
                    DungeonKit::LogMechanic(kLogDungeon, "instance", "hardmode-refused", Acore::StringFormat(
                        "set {} (the flag is committed at Ironaya's death only)", data));
                    return;
                case DATA_HARD_MODE_VERDICT:
                    SetVerdict(data);
                    return;
                case DATA_CONDUIT_LATCH:
                    SetConduitLatch(data);
                    return;
                case DATA_TRIAL_STATE:
                    SetTrialState(data, "trial");
                    return;
                case DATA_GM_HARD_MODE:
                    if (GmHardModeAllowed(Heroic(), Slot(BOSS_ARCHAEDAS), data))
                    {
                        _hardMode = data ? 1 : 0;
                        DungeonKit::LogMechanic(kLogDungeon, "archaedas", "hardmode-flag", Acore::StringFormat(
                            "{} (gm)", _hardMode));
                        SaveToDB();
                    }
                    return;
                case DATA_GM_CHEST:
                    GmChest(data);
                    return;
                case DATA_GM_END_NPC:
                    GmEndNpc(data);
                    return;
                case DATA_GM_SECTION:
                    if (data <= kSections.size())
                    {
                        _section = data;
                        SaveToDB();
                    }
                    return;
                case DATA_GM_RELEASE:
                    if (data)
                        GmRelease();
                    return;
                case DATA_GM_TRIAL:
                    if (!data)
                        SetTrialState(TRIAL_DORMANT, "gm");
                    return;
                default:
                    return;
            }
        }

        uint32 GetData(uint32 type) const override
        {
            switch (type)
            {
                case DATA_IRONAYA_DOORS:
                    return _ironayaDoors;
                case DATA_STONE_KEEPERS:
                    return Slot(BOSS_STONE_KEEPERS) == DONE ? uint32(DONE) : uint32(NOT_STARTED);
                case DATA_ARCHAEDAS:
                    return ArchaedasStockData(Slot(BOSS_ARCHAEDAS));
                case DATA_SECTION:
                    return _section;
                case DATA_SEAL_OPEN:
                    return _sealLatched ? 1 : 0;
                case DATA_HARD_MODE:
                    return _hardMode;
                case DATA_HARD_MODE_VERDICT:
                    return _verdict;
                case DATA_HARD_MODE_KILLED:
                    return Slot(BOSS_MAKERS_LIGHTS) == DONE ? 1 : 0;
                case DATA_CONDUIT_LATCH:
                    return _conduitLatch;
                case DATA_TRIAL_STATE:
                    return TrialStateOf(Slot(BOSS_STONE_KEEPERS), _trialRunning);
                case DATA_KEEPERS_CHEST:
                    return _chestState;
                case DATA_END_NPC:
                    return EndNpcAlive() ? 1 : 0;
                default:
                    return 0;
            }
        }

        ObjectGuid GetGuidData(uint32 type) const override
        {
            if (type >= kGuidKeeperBase && type < kGuidKeeperBase + kKeeperCount)
                return _keepers[type - kGuidKeeperBase];
            switch (type)
            {
                case kGuidBossBase + BOSS_MAKERS_LIGHTS:
                    return InstanceScript::GetGuidData(kGuidBossBase + BOSS_ARCHAEDAS);
                case kGuidTrialController:
                    return _controller;
                case kGuidEndNpc:
                    return _endNpc;
                case kGuidKeepersChest:
                    return _chest;
                default:
                    return InstanceScript::GetGuidData(type);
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
            UldSave save;
            for (uint32 i = 0; i < kBossCount; ++i)
                save.states[i] = Slot(i);
            save.ironayaDoors = _ironayaDoors;
            save.hardMode = _hardMode;
            save.section = _section;
            save.keepersChest = _chestState;
            return FormatUldSave(save);
        }

        // Reads this script's "U L D" string, or the stock "U D" one (Map::CreateInstanceData set the
        // completed-encounter mask before Load). Load runs before the map's objects are created, so the Seal's latch
        // and Ironaya's release apply from their create hooks.
        void Load(char const* in) override
        {
            if (!in || !*in)
                return;

            UldSave save;
            if (!ParseUldSave(in, save, GetCompletedEncounterMask()))
            {
                LOG_DEBUG(kLog, "uldaman instance: ignored save '{}'", in);
                return;
            }
            _ironayaDoors = save.ironayaDoors;
            _hardMode = save.hardMode;
            _section = save.section;
            _chestState = save.keepersChest;
            _sealLatched = SealLatchAtCreate(_ironayaDoors);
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

        // A write the instance makes itself (slot 9; the stock data ids 1 and 2; the trial's DONE).
        void ForceBossState(uint32 id, EncounterState state)
        {
            if (Slot(id) != uint32(state))
                SetBossState(id, state);
        }

        bool Heroic() const
        {
            return instance->IsHeroic();
        }

        DoorInputs Inputs() const
        {
            DoorInputs in;
            in.ironayaDoors = _ironayaDoors;
            in.sealOpen = _sealLatched;
            in.keepersSlot = Slot(BOSS_STONE_KEEPERS);
            in.archaedasSlot = Slot(BOSS_ARCHAEDAS);
            return in;
        }

        // The first Update (Load, if any, ran before it): every slot still TO_BE_DECIDED becomes NOT_STARTED through
        // the base's loading branch, so the first live write saves and runs the switch. Every event restarts here
        // (RB-2): the doors from the slots, Ironaya, the chest and the End NPC at the first watch.
        void Settle()
        {
            _settled = true;
            for (uint32 i = 0; i < kBossCount; ++i)
            {
                uint32 const state = GetBossState(i);
                if (SettledSlotState(state) != state)
                    InstanceScript::SetBossState(i, EncounterState(SettledSlotState(state)));
            }
            ApplyDoors();
            events.ScheduleEvent(EVENT_WATCH, Milliseconds(kWatchMs));
            DungeonKit::LogMechanic(kLogDungeon, "instance", "settle", Acore::StringFormat(
                "keystone={} seal={} hardmode={} chest={} section={} heroic={}", _ironayaDoors == DONE ? 1 : 0,
                _sealLatched ? 1 : 0, _hardMode, kChestNames[_chestState], _section, Heroic() ? 1 : 0));
        }

        void Watch()
        {
            ApplyDoors();   // learns the Seal's latch first (ApplyDoor -> WatchSeal)
            if (Creature* ironaya = GetCreature(kGuidBossBase + BOSS_IRONAYA))
                if (IronayaShouldBeFree(_sealLatched, Slot(BOSS_IRONAYA)))
                    FreeIronaya(ironaya, "watch");
            WatchChest("watch");
            RefreshEndNpc("watch");
            WatchAltar();
            WatchKeeperRing();
        }

        // ------------------------------------------------------------------------------------------------------------
        // The doors and Ironaya's release (section 3.2 item 3, s7 #13 B, #14 A, #15 A, #16 A, #18 A)
        // ------------------------------------------------------------------------------------------------------------
        void ApplyDoor(GameObject* go)
        {
            if (!go)
                return;
            // Learn the latch before the rule runs: a rule applied in the 2 s after the Keystone's timer opened the
            // Seal must not shut it for good (R-1-FW m-2).
            if (go->GetEntry() == GO_SEAL_OF_KHAZMUL)
                WatchSeal(go);
            std::optional<bool> const open = DoorShouldBeOpen(go->GetEntry(), Inputs());
            if (!open)
                return;
            if (*open)
            {
                if (go->GetGoState() != GO_STATE_ACTIVE || !go->HasGameObjectFlag(GO_FLAG_NOT_SELECTABLE))
                    OpenLatched(go);
            }
            else if (!ShutDoorKeepsStockClick(go->GetEntry()))
            {
                if (go->GetGoState() != GO_STATE_READY || !go->HasGameObjectFlag(GO_FLAG_NOT_SELECTABLE))
                    ShutDoor(go);
            }
        }

        void ApplyDoors()
        {
            for (uint32 key : kManagedDoors)   // the Seal's ApplyDoor learns its latch first (WatchSeal)
                ApplyDoor(GetGameObject(key));
        }

        // The Keystone's timer (row 3) opened the Seal: latch it (from now on the door rule keeps it open).
        void WatchSeal(GameObject* seal)
        {
            if (_sealLatched || !seal)
                return;
            if (!SealLatchBeforeRule(_sealLatched, _ironayaDoors, seal->GetGoState() == GO_STATE_ACTIVE))
                return;
            _sealLatched = true;
            DungeonKit::LogMechanic(kLogDungeon, "instance", "seal", "open (the Keystone's timer)");
        }

        // The Keystone's row 2 (DATA_IRONAYA_DOORS = DONE at the click), or a GM release.
        void MarkKeystoneUsed(char const* how)
        {
            if (_ironayaDoors == DONE)
                return;
            _ironayaDoors = DONE;
            DungeonKit::LogMechanic(kLogDungeon, "instance", "keystone", Acore::StringFormat("used how={}", how));
            SaveToDB();
        }

        // Her held flags off (the Keystone's row 4 does it live; this is the reload and respawn path).
        void FreeIronaya(Creature* ironaya, char const* how)
        {
            if (!ironaya || !ironaya->IsAlive() || !ironaya->HasUnitFlag(UnitFlags(kIronayaHeldUnitFlags)))
                return;
            ironaya->RemoveUnitFlag(UnitFlags(kIronayaHeldUnitFlags));
            DungeonKit::LogMechanic(kLogDungeon, "ironaya", "released", Acore::StringFormat("how={}", how));
        }

        // `.dbtest uldaman release`: the Keystone's path at once (no timer, no line, no walk).
        void GmRelease()
        {
            MarkKeystoneUsed("gm");
            _sealLatched = true;
            ApplyDoors();
            if (Creature* ironaya = GetCreature(kGuidBossBase + BOSS_IRONAYA))
                FreeIronaya(ironaya, "gm");
        }

        // The altar's ritual wrote IN_PROGRESS (stock 10340) but no fight followed: give the altar and the lower door
        // back after kArchaedasIdleResetMs with Archaedas alive and out of combat.
        void WatchAltar()
        {
            Creature* archaedas = GetCreature(kGuidBossBase + BOSS_ARCHAEDAS);
            if (Slot(BOSS_ARCHAEDAS) != IN_PROGRESS || !archaedas || !archaedas->IsAlive() || archaedas->IsInCombat())
            {
                _archaedasIdleMs = 0;
                return;
            }
            _archaedasIdleMs += kWatchMs;
            if (_archaedasIdleMs < kArchaedasIdleResetMs)
                return;
            _archaedasIdleMs = 0;
            DungeonKit::LogMechanic(kLogDungeon, "archaedas", "altar-reset", "the ritual led to no fight");
            ForceBossState(BOSS_ARCHAEDAS, NOT_STARTED);
        }

        // ------------------------------------------------------------------------------------------------------------
        // Ironaya: the Conduit latch and the hard mode commit (section 3.2 item 6, section 3.7, s7 #14 A)
        // ------------------------------------------------------------------------------------------------------------
        void SetConduitLatch(uint32 data)
        {
            if (data != 1 || _conduitLatch)
                return;
            if (!ConduitLatchAllowed(Heroic(), Slot(BOSS_IRONAYA), _hardMode))
            {
                DungeonKit::LogMechanic(kLogDungeon, "ironaya", "conduit-latch-refused", Acore::StringFormat(
                    "heroic={} slot2={} flag={}", Heroic() ? 1 : 0, Slot(BOSS_IRONAYA), _hardMode));
                return;
            }
            _conduitLatch = 1;
            DungeonKit::LogMechanic(kLogDungeon, "ironaya", "conduit-latch", "set (committed at her death)");
        }

        void OnIronayaState(EncounterState state)
        {
            if (state == DONE)
            {
                MarkKeystoneUsed("ironaya-done");   // a dead Ironaya means the Keystone counts as used
                if (HardModeCommits(Heroic(), _conduitLatch) && !_hardMode)
                {
                    _hardMode = 1;
                    DungeonKit::LogMechanic(kLogDungeon, "ironaya", "hardmode-flag", "1 (the Conduit's latch)");
                }
                _conduitLatch = 0;
                SaveToDB();     // a first write on an unsettled slot is not saved (RB-2)
                return;
            }
            // A pull, a wipe or an evade: the latch is per pull (RB-1).
            _conduitLatch = 0;
        }

        // ------------------------------------------------------------------------------------------------------------
        // Archaedas: the doors, the verdict, slot 9, the loot bit, the End NPC (RB-24)
        // ------------------------------------------------------------------------------------------------------------
        void SetVerdict(uint32 data)
        {
            if (Slot(BOSS_ARCHAEDAS) != IN_PROGRESS || (data != kVerdictPlain && data != kVerdictArmed))
            {
                LOG_INFO(kLog, "{} instance verdict {} refused (slot 7 {})", kLogDungeon, data,
                    Slot(BOSS_ARCHAEDAS));
                return;
            }
            _verdict = data;
            ApplyHardModeLoot();
            DungeonKit::LogMechanic(kLogDungeon, "archaedas", "verdict", Acore::StringFormat("{} armed={}", data,
                HardModeArmed(Heroic(), _hardMode, _verdict) ? 1 : 0));
        }

        void OnArchaedasState(EncounterState state)
        {
            _archaedasIdleMs = 0;
            switch (state)
            {
                case IN_PROGRESS:
                    _verdict = kVerdictNone;    // a fresh pull: D9 sends its verdict next
                    ApplyHardModeLoot();
                    break;
                case DONE:
                {
                    // His loot is already filled (Unit::Kill, before JustDied), hard mode list included.
                    if (HardModeArmed(Heroic(), _hardMode, _verdict))
                    {
                        ForceBossState(BOSS_MAKERS_LIGHTS, DONE);
                        DungeonKit::LogMechanic(kLogDungeon, "archaedas", "hardmode-kill");
                    }
                    _verdict = kVerdictNone;
                    RefreshEndNpc("archaedas");
                    SaveToDB();     // a first write on an unsettled slot is not saved (RB-2)
                    break;
                }
                default:                        // a wipe or an evade: the flag stays (section 3.7), the verdict goes
                    _verdict = kVerdictNone;
                    ApplyHardModeLoot();
                    break;
            }
            ApplyDoors();   // the lower door and the Vault follow slot 7 at once
        }

        // Item variants IV7 (the Deadmines pattern): Archaedas's heroic lootid holds the hard mode list at LootMode 2;
        // the bit rides him while the pull is armed and he is not dead (rule 1: at the verdict, never in JustDied).
        void ApplyHardModeLoot(Creature* archaedas = nullptr)
        {
            if (!archaedas)
                archaedas = GetCreature(kGuidBossBase + BOSS_ARCHAEDAS);
            if (archaedas && archaedas->IsAlive())
                DungeonKit::SetHardModeLoot(archaedas, HardModeLootLit(HardModeArmed(Heroic(), _hardMode, _verdict),
                    Slot(BOSS_ARCHAEDAS)));
        }

        // ------------------------------------------------------------------------------------------------------------
        // The Stone Keepers' trial (section 3.2 item 4, s7 #17 A, #29 A)
        // ------------------------------------------------------------------------------------------------------------
        void SetTrialState(uint32 wanted, char const* how)
        {
            uint32 const current = TrialStateOf(Slot(BOSS_STONE_KEEPERS), _trialRunning);
            if (!TrialSetAllowed(current, wanted))
                return;
            DungeonKit::LogMechanic(kLogDungeon, "keepers", "trial", Acore::StringFormat("{} -> {} how={}",
                kTrialNames[current], kTrialNames[wanted], how));
            switch (wanted)
            {
                case TRIAL_RUNNING:
                    _trialRunning = true;
                    SummonTrialController();
                    break;
                case TRIAL_DORMANT:
                    _trialRunning = false;
                    DespawnTrialController();
                    break;
                case TRIAL_DONE:
                    ForceBossState(BOSS_STONE_KEEPERS, DONE);   // OnTrialDone: the credit, the door, the chest
                    break;
                default:
                    break;
            }
        }

        // D8's backstop: with the trial dormant and no Keeper alive, call all four back (KeeperRingRestoreDue). Only
        // Keepers the instance has seen count, and only with the hall's grid loaded (R-2-FW m-1).
        void WatchKeeperRing()
        {
            uint32 alive = 0;
            uint32 seen = 0;
            std::array<Creature*, kKeeperCount> keepers{};
            for (uint32 i = 0; i < kKeeperCount; ++i)
            {
                if (_keepers[i])
                    ++seen;
                keepers[i] = _keepers[i] ? instance->GetCreature(_keepers[i]) : nullptr;
                if (keepers[i] && keepers[i]->IsAlive())
                    ++alive;
            }
            bool const hallLoaded = instance->IsGridLoaded(kAltarKeepersSpot.x, kAltarKeepersSpot.y);
            if (!KeeperRingRestoreDue(TrialStateOf(Slot(BOSS_STONE_KEEPERS), _trialRunning), alive, seen, hallLoaded))
            {
                _keeperRingMs = 0;
                return;
            }
            _keeperRingMs += kWatchMs;
            if (_keeperRingMs < kKeeperRingRestoreMs)
                return;
            _keeperRingMs = 0;
            std::string detail;
            for (uint32 i = 0; i < kKeeperCount; ++i)
            {
                if (keepers[i])
                {
                    keepers[i]->Respawn(true);
                    detail += Acore::StringFormat(" {}:object", kKeeperSpawns[i]);
                }
                else
                {
                    instance->ForceCreatureRespawn(kKeeperSpawns[i]);
                    detail += Acore::StringFormat(" {}:spawn", kKeeperSpawns[i]);
                }
            }
            DungeonKit::LogMechanic(kLogDungeon, "keepers", "ring-restore",
                Acore::StringFormat("none alive;{}", detail));
        }

        void SummonTrialController()
        {
            if (Creature* controller = _controller ? instance->GetCreature(_controller) : nullptr)
                if (controller->IsAlive())
                    return;
            // D8 owns the controller's template: until it lands, say so once per load.
            if (!sObjectMgr->GetCreatureTemplate(NPC_TRIAL_CONTROLLER))
            {
                if (!_controllerMissingLogged)
                    LOG_ERROR(kLog, "uldaman instance: trial controller {} has no creature_template; the trial runs "
                        "without it", uint32(NPC_TRIAL_CONTROLLER));
                _controllerMissingLogged = true;
                return;
            }
            Point3 const& at = kAltarKeepersSpot;
            if (TempSummon* controller = instance->SummonCreature(NPC_TRIAL_CONTROLLER, Position(at.x, at.y, at.z,
                at.o)))
            {
                _controller = controller->GetGUID();
                DungeonKit::LogMechanic(kLogDungeon, "keepers", "controller", "summoned");
            }
        }

        void DespawnTrialController()
        {
            if (Creature* controller = _controller ? instance->GetCreature(_controller) : nullptr)
                controller->DespawnOrUnsummon();
            _controller.Clear();
        }

        // Slot 8 DONE (the stock SmartAI's first death until D8's rev drops it; then D8's fourth death): the credit
        // spell (1115 is a spell credit: the four Keepers share one entry), the east door, the chest.
        void OnTrialDone()
        {
            _trialRunning = false;
            DespawnTrialController();
            Unit* source = nullptr;
            for (ObjectGuid const& guid : _keepers)
                if (Creature* keeper = guid ? instance->GetCreature(guid) : nullptr)
                {
                    source = keeper;
                    break;
                }
            DungeonKit::CreditEncounterBySpell(instance, SPELL_KEEPERS_CREDIT, source, kLogDungeon, "keepers");
            if (_chestState == KEEPERS_CHEST_NONE)
                _chestState = KEEPERS_CHEST_PLACED;
            ApplyDoors();
            WatchChest("keepers");
            SaveToDB();     // a first write on an unsettled slot is not saved (RB-2)
        }

        // ------------------------------------------------------------------------------------------------------------
        // The Keepers' chest (s7 #29 A): an emptied chest (consumed: deleted, then gone from the map) is saved as
        // looted; a chest lost to a reload or a restart is placed again.
        // ------------------------------------------------------------------------------------------------------------
        void WatchChest(char const* how)
        {
            if (_chestState == KEEPERS_CHEST_LOOTED)
                return;
            GameObject* chest = _chest ? instance->GetGameObject(_chest) : nullptr;
            if (ChestEmptied(!_chest.IsEmpty(), chest != nullptr, chest && chest->isSpawned()))
            {
                _chestState = KEEPERS_CHEST_LOOTED;
                _chest.Clear();
                DungeonKit::LogMechanic(kLogDungeon, "keepers", "chest", "emptied");
                SaveToDB();
                return;
            }
            if (_chestGmHeld)
                return;
            Point3 const& at = kKeepersChestSpot;
            if (!ChestPlaceDue(Slot(BOSS_STONE_KEEPERS), _chestState, chest != nullptr,
                instance->IsGridLoaded(at.x, at.y)))
                return;
            PlaceChest(how);
        }

        void PlaceChest(char const* how)
        {
            uint32 const entry = ChestEntry(Heroic());
            // D8 owns the chest templates: until they land, say so once per load.
            if (!sObjectMgr->GetGameObjectTemplate(entry))
            {
                if (!_chestMissingLogged)
                    LOG_ERROR(kLog, "uldaman instance: Keepers' chest {} has no gameobject_template; not placed",
                        entry);
                _chestMissingLogged = true;
                return;
            }
            Point3 const& at = kKeepersChestSpot;
            float z = instance->GetHeight(at.x, at.y, at.z + 2.f);
            if (z <= INVALID_HEIGHT)
                z = at.z;
            float const half = at.o / 2.f;
            if (GameObject* chest = instance->SummonGameObject(entry, at.x, at.y, z, at.o, 0.f, 0.f, std::sin(half),
                std::cos(half), kChestRespawnSecs))
            {
                _chest = chest->GetGUID();
                if (_chestState == KEEPERS_CHEST_NONE)
                    _chestState = KEEPERS_CHEST_PLACED;
                DungeonKit::LogMechanic(kLogDungeon, "keepers", "chest", Acore::StringFormat("placed entry={} how={}",
                    entry, how));
            }
        }

        void GmChest(uint32 data)
        {
            if (GameObject* chest = _chest ? instance->GetGameObject(_chest) : nullptr)
                chest->Delete();
            _chest.Clear();     // untracked first: the deleted chest must not read as emptied
            _chestGmHeld = !data;
            if (data)
            {
                _chestState = KEEPERS_CHEST_PLACED;
                PlaceChest("gm");
            }
            else
                _chestState = KEEPERS_CHEST_NONE;
            SaveToDB();
        }

        // ------------------------------------------------------------------------------------------------------------
        // The End NPC (section 3.2 item 5): the instance summons it, Archaedas's file does nothing.
        // ------------------------------------------------------------------------------------------------------------
        bool EndNpcAlive() const
        {
            if (!_endNpc)
                return false;
            Creature* npc = instance->GetCreature(_endNpc);
            return npc && npc->IsAlive();
        }

        void RefreshEndNpc(char const* how)
        {
            if (!EndNpcStands(Heroic(), Slot(BOSS_ARCHAEDAS)) || EndNpcAlive())
                return;
            if (!instance->IsGridLoaded(kEndNpcSpot.x, kEndNpcSpot.y))
                return;
            SummonEndNpc(how);
        }

        void SummonEndNpc(char const* how)
        {
            // The quests WP owns the NPC's template (GN R-1-FW m1): until it lands, say so once per load.
            if (!sObjectMgr->GetCreatureTemplate(NPC_EXPLORER))
            {
                if (!_explorerMissingLogged)
                    LOG_ERROR(kLog, "uldaman instance: End NPC {} has no creature_template; the End NPC stays off",
                        uint32(NPC_EXPLORER));
                _explorerMissingLogged = true;
                return;
            }
            Point3 const& at = kEndNpcSpot;
            if (TempSummon* npc = instance->SummonCreature(NPC_EXPLORER, Position(at.x, at.y, at.z, at.o)))
            {
                _endNpc = npc->GetGUID();
                DungeonKit::LogMechanic(kLogDungeon, "instance", "end-npc", Acore::StringFormat("summoned how={}",
                    how));
            }
        }

        void GmEndNpc(uint32 data)
        {
            if (data)
            {
                if (!EndNpcAlive())
                    SummonEndNpc("gm");
                return;
            }
            if (Creature* npc = _endNpc ? instance->GetCreature(_endNpc) : nullptr)
                npc->DespawnOrUnsummon();
            _endNpc.Clear();
        }

        EventMap events;
        bool _settled = false;

        // Saved run data
        uint32 _ironayaDoors = NOT_STARTED;
        uint32 _hardMode = 0;
        uint32 _section = 0;
        uint32 _chestState = KEEPERS_CHEST_NONE;

        // Per load (rebuilt after a reload)
        bool _sealLatched = false;
        bool _trialRunning = false;
        std::array<ObjectGuid, kKeeperCount> _keepers{};
        ObjectGuid _controller;
        ObjectGuid _endNpc;
        ObjectGuid _chest;
        bool _chestGmHeld = false;          // `.dbtest uldaman chest 0`: the watch places nothing
        bool _controllerMissingLogged = false;
        bool _chestMissingLogged = false;
        bool _explorerMissingLogged = false;
        uint32 _archaedasIdleMs = 0;
        uint32 _keeperRingMs = 0;

        // Per pull
        uint32 _conduitLatch = 0;
        uint32 _verdict = kVerdictNone;
    };

    InstanceScript* GetInstanceScript(InstanceMap* map) const override
    {
        return new instance_uldaman_rework_InstanceMapScript(map);
    }
};

void AddSC_instance_uldaman_rework()
{
    new instance_uldaman_rework();
}
