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

// The Stormwind Stockade build's instance script (handoff section 3.2, WP-S0), registered under the stock name
// `instance_the_stockade` (section 7 #3 A): modules load after the core scripts, and a database-bound script registered
// later under the same name replaces the earlier one (ScriptRegistry::AddALScripts), so map 34's instance_template row
// is untouched and the stock InstanceMapScript is replaced at load. The stock file
// (src/server/scripts/EasternKingdoms/TheStockade/instance_the_stockade.cpp, untouched; boilerplate by Yehonal and
// Kargatum) is an empty InstanceScript with no data, no save and no boss count: nothing is mirrored, nothing to keep.
//
// What it does: 7 boss slots (slot = DungeonEncounter bit for 0 to 4; 5 Bruegal; 6 the hard mode kill), the respawn
// veto on the five spawned bosses while their slot is DONE (RB-63, s7 #15 A); the hostages: three Captured Stockade
// Guards per trio summoned bound (kneeling, Shackled, chained from the trio's anchor) while their boss is not DONE,
// rebuilt at his wipe (ruling 11), counted lost at a death or a boss's report, committed into the saved 12-bit rescued
// mask at his DONE (alive at his death = rescued); Bruegal's saved 30% roll (s7 #7 A); the Bazil gate (ruling 46, s7
// #11 A: Bazil, his Insurgent and his Convict summoned at Hamhock's DONE and after a restart until Bazil is DONE, the
// dialogue guard on heroic); the door roster (s7 #12 A: a Rescued Stockade Guard per committed bit, run in from the
// hallway at the commit, placed after a restart, sent back to the door after a Bazil wipe); the hard mode (s3.7: the
// dialogue guard's gossip arms the saved flag, Bazil's pull sends the verdict, the loot bit at the verdict, slot 6 at
// his kill); the "STK" save.

#include "Chat.h"
#include "Creature.h"
#include "CreatureAI.h"
#include "DungeonKit.h"
#include "EventMap.h"
#include "InstanceMapScript.h"
#include "InstanceScript.h"
#include "Log.h"
#include "Map.h"
#include "ObjectMgr.h"
#include "Player.h"
#include "ScriptedCreature.h"
#include "ScriptedGossip.h"
#include "StockadeKit.h"
#include "StockadeRework.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "WorldSession.h"
#include <array>
#include <cmath>
#include <set>

using namespace StockadeRework;

static_assert(DungeonKit::State::NotStarted == NOT_STARTED && DungeonKit::State::InProgress == IN_PROGRESS
    && DungeonKit::State::Fail == FAIL && DungeonKit::State::Done == DONE
    && DungeonKit::State::Special == SPECIAL && DungeonKit::State::ToBeDecided == TO_BE_DECIDED,
    "DungeonKitState.h mirrors InstanceScript.h's EncounterState");
static_assert(kMapStockade == MAP_STORMWIND_STOCKADE, "map 34");

namespace
{
    char constexpr kLog[] = "module.dungeonbosses";

    // The spawned bosses (never summoned: cpp-scripts.md, the ObjectData pitfall). Bazil is summoned: tracked by hand.
    ObjectData const creatureData[] =
    {
        { NPC_TARGORR,  kGuidBossBase + BOSS_TARGORR    },
        { NPC_KAM,      kGuidBossBase + BOSS_KAM        },
        { NPC_HAMHOCK,  kGuidBossBase + BOSS_HAMHOCK    },
        { NPC_DEXTREN,  kGuidBossBase + BOSS_DEXTREN    },
        { NPC_BRUEGAL,  kGuidBossBase + BOSS_BRUEGAL    },
        { 0,            0                               }
    };

    enum StockadeInstanceEvents
    {
        EVENT_WATCH = 1,    // every kWatchMs: the trios, the releases, the Bazil gate, the door roster
    };

    uint32 constexpr kWatchMs = 2000;
    uint32 constexpr kPointRoster = 1;      // the rescued guards' run-in MovePoint id

    // The dialogue guard's npc_text rows (the S0 rev) and creature_text groups.
    uint32 constexpr kTextOffer = 900031;       // nine or more rescued: "Do we take the room?"
    uint32 constexpr kTextFlavor = 900032;      // fewer than nine, or Bazil fighting / dead
    uint32 constexpr kTextArmed = 900033;       // armed: the guards wait for the pull
    uint8 constexpr kSayArmed = 1;
    uint8 constexpr kSayStandDown = 2;
    uint32 constexpr kActionArm = 1;
    uint32 constexpr kActionStandDown = 2;

    bool Alive(Creature const* c)
    {
        return c && c->IsAlive();
    }

    // A playerbot has no live socket (the ZulGurubKit::IsBotPlayer rule): the dialogue guard ignores it (rule 34).
    bool IsBotPlayer(Player const* player)
    {
        WorldSession* session = player ? player->GetSession() : nullptr;
        return !session || session->IsSocketClosed();
    }
}

class instance_the_stockade_rework : public InstanceMapScript
{
public:
    instance_the_stockade_rework() : InstanceMapScript(kInstanceScriptName, MAP_STORMWIND_STOCKADE) { }

    struct instance_the_stockade_rework_InstanceMapScript : public InstanceScript
    {
        explicit instance_the_stockade_rework_InstanceMapScript(Map* map) : InstanceScript(map)
        {
            SetHeaders(kSaveHeader);
            SetBossNumber(kBossCount);
            LoadObjectData(creatureData, nullptr);
            // RB-63, s7 #15 A: the DB bosses stay down on the dynamic respawn path while their slot is DONE, from the
            // first respawn pass of a reloaded map (BossAI::CanRespawn holds once the dead boss exists).
            for (BossSpawn const& spawn : kBossSpawns)
                RegisterBossSpawn(spawn.guid, spawn.slot);
        }

        // ------------------------------------------------------------------------------------------------------------
        // Objects
        // ------------------------------------------------------------------------------------------------------------
        void OnCreatureCreate(Creature* creature) override
        {
            InstanceScript::OnCreatureCreate(creature);

            switch (creature->GetEntry())
            {
                case NPC_BRUEGAL:
                    // Section 3.2 item 7: rolled once per instance and saved, so a restart never rerolls him.
                    if (BruegalHidden(RollBruegal(), Slot(BOSS_BRUEGAL)))
                    {
                        DungeonKit::LogMechanic(kLogDungeon, "bruegal", "roll", "absent (despawned at create)");
                        creature->DespawnOrUnsummon(Milliseconds(kBruegalDespawnDelayMs));
                    }
                    break;
                case NPC_BAZIL:
                    if (creature->IsSummon())
                    {
                        _bazil = creature->GetGUID();
                        ApplyHardModeLoot(creature);    // a fresh body starts unlit
                    }
                    break;
                default:
                    break;
            }
        }

        void OnUnitDeath(Unit* unit) override
        {
            InstanceScript::OnUnitDeath(unit);
            Creature* creature = unit ? unit->ToCreature() : nullptr;
            if (!creature)
                return;
            switch (creature->GetEntry())
            {
                case NPC_CAPTURED_GUARD:
                    if (uint32 const bit = BitOfHostage(creature->GetGUID()); bit < kHostageCount)
                        MarkLost(bit, "death");
                    break;
                case NPC_DEFIAS_INSURGENT:
                case NPC_DEFIAS_CONVICT:
                {
                    uint32 const companion = creature->GetGUID() == _insurgent ? kCompanionInsurgent
                        : creature->GetGUID() == _convict ? kCompanionConvict : 0;
                    if (companion && !(_companionsDead & companion))
                    {
                        _companionsDead |= companion;
                        DungeonKit::LogMechanic(kLogDungeon, "bazil", "companion-dead", Acore::StringFormat("{}",
                            companion == kCompanionInsurgent ? "insurgent" : "convict"));
                        SaveToDB();
                    }
                    break;
                }
                default:
                    break;
            }
        }

        // ------------------------------------------------------------------------------------------------------------
        // Boss states
        // ------------------------------------------------------------------------------------------------------------
        bool SetBossState(uint32 id, EncounterState state) override
        {
            uint32 const old = id < kBossCount ? Slot(id) : uint32(NOT_STARTED);   // the base overwrites it
            // Loading, or a slot's first write (a BossAI's _Reset): the base stores it onto TO_BE_DECIDED and returns
            // false, so nothing below fires from it. The base saves before the switch below runs; every branch that
            // changes saved data saves again (RB-2).
            if (!InstanceScript::SetBossState(id, state))
                return false;

            if (std::optional<uint32> const trio = TrioOfSlot(id))
                OnTrioBossState(*trio, old, state);
            switch (id)
            {
                case BOSS_HAMHOCK:
                    if (state == DONE)
                        OnHamhockDone();
                    break;
                case BOSS_BAZIL:
                    OnBazilState(old, state);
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
                case DATA_RESCUED_MASK:
                case DATA_HARD_MODE:
                    DungeonKit::LogMechanic(kLogDungeon, "instance", "set-refused", Acore::StringFormat(
                        "type={} value={} (committed by the instance only)", type, data));
                    return;
                case DATA_HOSTAGE_LOST:
                    if (data < kHostageCount && HostageLossAccepted(data, Slot(kTrioSlot[TrioOfBit(data)])))
                        MarkLost(data, "reported");
                    return;
                case DATA_BRUEGAL_ROLL:
                    if (_bruegalRoll == DungeonKit::Roll::Unrolled
                        && (data == DungeonKit::Roll::Present || data == DungeonKit::Roll::Absent))
                    {
                        _bruegalRoll = data;
                        DungeonKit::LogMechanic(kLogDungeon, "bruegal", "roll", data == DungeonKit::Roll::Present ?
                            "present" : "absent");
                        SaveToDB();
                    }
                    return;
                case DATA_HARD_MODE_ARM:
                    SetHardModeArm(data, "gossip");
                    return;
                case DATA_HARD_MODE_VERDICT:
                    SetVerdict(data);
                    return;
                case DATA_GM_MASK:
                    _mask = data & kMaskAll;
                    DungeonKit::LogMechanic(kLogDungeon, "instance", "rescued", Acore::StringFormat(
                        "mask=0x{:03X} count={} how=gm", _mask, RescuedCount(_mask)));
                    SaveToDB();
                    RefreshRoster(true, "gm");
                    return;
                case DATA_GM_KILL_HOSTAGE:
                    GmKillHostage(data);
                    return;
                case DATA_GM_BRUEGAL:
                    GmBruegal(data);
                    return;
                case DATA_GM_BAZIL:
                    GmBazil(data);
                    return;
                case DATA_GM_HARD_MODE:
                    if (GmHardModeAllowed(Heroic(), Slot(BOSS_BAZIL), data))
                    {
                        _hardMode = data ? 1 : 0;
                        DungeonKit::LogMechanic(kLogDungeon, "bazil", "hardmode-flag", Acore::StringFormat("{} (gm)",
                            _hardMode));
                        SaveToDB();
                    }
                    return;
                case DATA_GM_RESET:
                    if (data)
                        GmReset();
                    return;
                default:
                    return;
            }
        }

        uint32 GetData(uint32 type) const override
        {
            if (type >= DATA_LIVE_TRIO_BASE && type < DATA_LIVE_TRIO_BASE + kTrioCount)
                return LiveTrioBits(type - DATA_LIVE_TRIO_BASE);
            switch (type)
            {
                case DATA_RESCUED_MASK:
                    return _mask;
                case DATA_RESCUED_COUNT:
                    return RescuedCount(_mask);
                case DATA_LOST_MASK:
                    return _lost;
                case DATA_BRUEGAL_ROLL:
                    return _bruegalRoll;
                case DATA_BAZIL_GATE:
                    return BazilPartyStands(Slot(BOSS_HAMHOCK), Slot(BOSS_BAZIL)) ? 1 : 0;
                case DATA_BAZIL_PRESENT:
                    return Alive(Get(_bazil)) ? 1 : 0;
                case DATA_COMPANIONS_DEAD:
                    return _companionsDead;
                case DATA_HARD_MODE:
                    return _hardMode;
                case DATA_HARD_MODE_VERDICT:
                    return _verdict;
                case DATA_HARD_MODE_KILLED:
                    return Slot(BOSS_STORM_THE_ROOM) == DONE ? 1 : 0;
                case DATA_HARD_MODE_OFFERED:
                    return HardModeOffered(Heroic(), _mask, Slot(BOSS_HAMHOCK), Slot(BOSS_BAZIL), _hardMode) ? 1 : 0;
                case DATA_STAND_DOWN_OFFERED:
                    return StandDownOffered(_hardMode, Slot(BOSS_BAZIL)) ? 1 : 0;
                default:
                    return 0;
            }
        }

        ObjectGuid GetGuidData(uint32 type) const override
        {
            if (type >= kGuidHostageBase && type < kGuidHostageBase + kHostageCount)
                return _hostages[type - kGuidHostageBase];
            if (type >= kGuidRescuedBase && type < kGuidRescuedBase + kHostageCount)
                return _rescued[type - kGuidRescuedBase];
            if (type >= kGuidAnchorBase && type < kGuidAnchorBase + kTrioCount)
                return _anchors[type - kGuidAnchorBase];
            switch (type)
            {
                case kGuidBossBase + BOSS_BAZIL:
                case kGuidBossBase + BOSS_STORM_THE_ROOM:
                    return _bazil;
                case kGuidInsurgent:
                    return _insurgent;
                case kGuidConvict:
                    return _convict;
                case kGuidDialogueGuard:
                    return _dialogueGuard;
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
            for (uint32 trio = 0; trio < kTrioCount; ++trio)
            {
                if (!_releaseMs[trio])
                    continue;
                if (_releaseMs[trio] > diff)
                    _releaseMs[trio] -= diff;
                else
                {
                    _releaseMs[trio] = 0;
                    ReleaseTrio(trio);
                }
            }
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
            StkSave save;
            for (uint32 i = 0; i < kBossCount; ++i)
                save.states[i] = Slot(i);
            save.rescuedMask = _mask;
            save.hardMode = _hardMode;
            save.bruegalRoll = _bruegalRoll;
            save.companionsDead = _companionsDead;
            return FormatStkSave(save);
        }

        // Reads this script's "S T K" string (no stock save exists). Load runs before the map's objects are created:
        // the summons come at the first watches (RB-2).
        void Load(char const* in) override
        {
            if (!in || !*in)
                return;

            StkSave save;
            if (!ParseStkSave(in, save))
            {
                LOG_DEBUG(kLog, "stockade instance: ignored save '{}'", in);
                return;
            }
            _mask = save.rescuedMask;
            _hardMode = save.hardMode;
            _bruegalRoll = save.bruegalRoll;
            _companionsDead = save.companionsDead;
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

        // A write the instance makes itself (slot 6).
        void ForceBossState(uint32 id, EncounterState state)
        {
            if (Slot(id) != uint32(state))
                SetBossState(id, state);
        }

        bool Heroic() const
        {
            return instance->IsHeroic();
        }

        Creature* Get(ObjectGuid guid) const
        {
            return guid ? instance->GetCreature(guid) : nullptr;
        }

        bool GridLoadedAt(Point3 const& at) const
        {
            return instance->IsGridLoaded(at.x, at.y);
        }

        // The floor under a spot (rule 51: the vmap floor, never mesh z); the point's own z when nothing is found.
        Position FloorPosition(Point3 const& at) const
        {
            float z = instance->GetHeight(at.x, at.y, at.z + 2.f);
            if (z <= INVALID_HEIGHT || std::fabs(z - at.z) > 3.f)
                z = at.z;
            return Position(at.x, at.y, z, at.o);
        }

        // A summon of the instance, guarded on its template (a WP owns some: until it lands, one error per load).
        Creature* SummonUnit(uint32 entry, Position const& at, char const* what)
        {
            if (!sObjectMgr->GetCreatureTemplate(entry))
            {
                if (_missingLogged.insert(entry).second)
                    LOG_ERROR(kLog, "stockade instance: {} {} has no creature_template; not summoned", what, entry);
                return nullptr;
            }
            TempSummon* summon = instance->SummonCreature(entry, at);
            if (!summon)
                LOG_ERROR(kLog, "stockade instance: summon of {} {} at ({:.1f}, {:.1f}, {:.1f}) failed", what, entry,
                    at.GetPositionX(), at.GetPositionY(), at.GetPositionZ());
            return summon;
        }

        static void Despawn(Creature* c)
        {
            if (c)
                c->DespawnOrUnsummon();
        }

        // The first Update (Load, if any, ran before it): every slot still TO_BE_DECIDED becomes NOT_STARTED through
        // the base's loading branch, so the first live write saves and runs the switch. Every event restarts here
        // (RB-2): Bruegal's roll, then the trios, the gate and the roster at the first watch.
        void Settle()
        {
            _settled = true;
            for (uint32 i = 0; i < kBossCount; ++i)
            {
                uint32 const state = GetBossState(i);
                if (SettledSlotState(state) != state)
                    InstanceScript::SetBossState(i, EncounterState(SettledSlotState(state)));
            }
            RollBruegal();
            events.ScheduleEvent(EVENT_WATCH, Milliseconds(kWatchMs));
            DungeonKit::LogMechanic(kLogDungeon, "instance", "settle", Acore::StringFormat(
                "mask=0x{:03X} count={} hardmode={} bruegal={} companions-dead={} heroic={}", _mask,
                RescuedCount(_mask), _hardMode, _bruegalRoll, _companionsDead, Heroic() ? 1 : 0));
        }

        void Watch()
        {
            HoldBruegalAbsent();
            for (uint32 trio = 0; trio < kTrioCount; ++trio)
                RefreshTrio(trio);
            RefreshBazilParty("watch");
            RefreshRoster(false, "watch");
        }

        // ------------------------------------------------------------------------------------------------------------
        // Bruegal's roll (section 3.2 item 7)
        // ------------------------------------------------------------------------------------------------------------
        uint32 RollBruegal()
        {
            return DungeonKit::RollOnce(this, DATA_BRUEGAL_ROLL, kBruegalPresentPct);
        }

        // The backstop of his own Reset (CLEAR1 DIAG Q3): an absent roll never leaves a living Bruegal standing out of
        // combat, whatever cancelled the despawn queued at his create.
        void HoldBruegalAbsent()
        {
            Creature* bruegal = GetCreature(kGuidBossBase + BOSS_BRUEGAL);
            if (!bruegal || !bruegal->IsInWorld()
                || !BruegalDespawnNow(_bruegalRoll, Slot(BOSS_BRUEGAL), bruegal->IsAlive(), bruegal->IsInCombat()))
                return;
            DungeonKit::LogMechanic(kLogDungeon, "bruegal", "roll", "absent (despawned at watch)");
            bruegal->DespawnOrUnsummon();
        }

        void GmBruegal(uint32 data)
        {
            if (data != DungeonKit::Roll::Present && data != DungeonKit::Roll::Absent)
                return;
            _bruegalRoll = data;
            DungeonKit::LogMechanic(kLogDungeon, "bruegal", "roll", Acore::StringFormat("{} (gm)",
                data == DungeonKit::Roll::Present ? "present" : "absent"));
            SaveToDB();
            Creature* bruegal = GetCreature(kGuidBossBase + BOSS_BRUEGAL);
            if (data == DungeonKit::Roll::Absent)
            {
                if (bruegal && bruegal->IsAlive() && !bruegal->IsInCombat())
                    bruegal->DespawnOrUnsummon(Milliseconds(kBruegalDespawnDelayMs));
                return;
            }
            if (Slot(BOSS_BRUEGAL) == DONE)
                return;     // the veto keeps a dead Bruegal down; `.dbtest stockade slot 5 0` first
            if (bruegal && bruegal->IsAlive())
                return;
            if (bruegal)
                bruegal->Respawn(true);
            else
                instance->ForceCreatureRespawn(kBruegalSpawnGuid);   // RB-20
        }

        // ------------------------------------------------------------------------------------------------------------
        // The hostages (section 3.2 items 2 and 3, rule 39)
        // ------------------------------------------------------------------------------------------------------------
        uint32 BitOfHostage(ObjectGuid guid) const
        {
            for (uint32 bit = 0; bit < kHostageCount; ++bit)
                if (guid && _hostages[bit] == guid)
                    return bit;
            return kHostageCount;
        }

        // Summoned, alive and not lost; 0 once the trio's boss is DONE (committed).
        uint32 LiveTrioBits(uint32 trio) const
        {
            if (trio >= kTrioCount || Slot(kTrioSlot[trio]) == DONE)
                return 0;
            uint32 bits = 0;
            for (uint32 guard = 0; guard < kGuardsPerTrio; ++guard)
            {
                uint32 const bit = HostageBit(trio, guard);
                if (!(_lost & (1u << bit)) && Alive(Get(_hostages[bit])))
                    bits |= 1u << guard;
            }
            return bits;
        }

        void MarkLost(uint32 bit, char const* how)
        {
            if (bit >= kHostageCount || (_lost & (1u << bit)))
                return;
            _lost |= 1u << bit;
            DungeonKit::LogMechanic(kLogDungeon, kTrioNames[TrioOfBit(bit)], "hostage-lost", Acore::StringFormat(
                "bit={} guard={} how={}", bit, GuardOfBit(bit), how));
        }

        Creature* Anchor(uint32 trio)
        {
            if (trio >= kTrioCount || !kTrioAnchors[trio].present)
                return nullptr;
            Creature* anchor = Get(_anchors[trio]);
            if (Alive(anchor))
                return anchor;
            if (!GridLoadedAt(kTrioAnchors[trio].at))
                return nullptr;
            anchor = SummonUnit(NPC_CHAIN_ANCHOR, FloorPosition(kTrioAnchors[trio].at), "chain anchor");
            _anchors[trio] = anchor ? anchor->GetGUID() : ObjectGuid::Empty;
            return anchor;
        }

        // The watch's trio pass: summon the missing hostages that are not lost (never mid-fight, never once DONE),
        // and keep the bound ones chained.
        void RefreshTrio(uint32 trio)
        {
            uint32 const slot = Slot(kTrioSlot[trio]);
            if (!TrioBoundInRoom(slot))
                return;
            Creature* anchor = Anchor(trio);
            for (uint32 guard = 0; guard < kGuardsPerTrio; ++guard)
            {
                uint32 const bit = HostageBit(trio, guard);
                Point3 const& at = kHostageSpots[bit];
                Creature* hostage = Get(_hostages[bit]);
                if (HostageSummonDue(slot, hostage != nullptr, (_lost & (1u << bit)) != 0, GridLoadedAt(at)))
                {
                    hostage = SummonUnit(NPC_CAPTURED_GUARD, FloorPosition(at), "hostage");
                    _hostages[bit] = hostage ? hostage->GetGUID() : ObjectGuid::Empty;
                    if (hostage)
                        BindHostage(hostage, anchor);
                    continue;
                }
                // Out of a fight a bound hostage stays chained (a fresh anchor re-casts its beam).
                if (slot != IN_PROGRESS && Alive(hostage) && hostage->HasAura(SPELL_SHACKLED))
                    BindHostage(hostage, anchor);
            }
        }

        // Ruling 11: a wipe or an evade rebuilds the whole trio (dead ones come back, freed ones are bound again).
        void ResetTrio(uint32 trio, char const* how)
        {
            for (uint32 guard = 0; guard < kGuardsPerTrio; ++guard)
            {
                uint32 const bit = HostageBit(trio, guard);
                Despawn(Get(_hostages[bit]));
                _hostages[bit].Clear();
                _lost &= ~(1u << bit);
            }
            _releaseMs[trio] = 0;
            DungeonKit::LogMechanic(kLogDungeon, kTrioNames[trio], "hostages-reset", Acore::StringFormat("how={}",
                how));
            RefreshTrio(trio);
        }

        // The committed trio's room bodies and the anchor go (kTrioReleaseMs after the commit): they "go to the door".
        void ReleaseTrio(uint32 trio)
        {
            if (Slot(kTrioSlot[trio]) != DONE)
                return;
            for (uint32 guard = 0; guard < kGuardsPerTrio; ++guard)
            {
                uint32 const bit = HostageBit(trio, guard);
                Despawn(Get(_hostages[bit]));
                _hostages[bit].Clear();
            }
            Despawn(Get(_anchors[trio]));
            _anchors[trio].Clear();
        }

        void OnTrioBossState(uint32 trio, uint32 old, EncounterState state)
        {
            if (state == DONE)
            {
                // Ruling 11: alive at his death = rescued. The live bits replace the trio's committed bits.
                uint32 const live = LiveTrioBitsAtCommit(trio);
                _mask = CommitTrio(_mask, trio, live);
                _releaseMs[trio] = kTrioReleaseMs;
                DungeonKit::LogMechanic(kLogDungeon, "instance", "rescued", Acore::StringFormat(
                    "trio={} live={} mask=0x{:03X} count={}", kTrioNames[trio], live, _mask, RescuedCount(_mask)));
                SaveToDB();     // after the commit (the base saved before it)
                RefreshRoster(true, "commit");
                return;
            }
            if (TrioResetsOn(old, state))
                ResetTrio(trio, "boss-reset");
        }

        // The live bits at the boss's DONE (the slot already reads DONE, so not LiveTrioBits).
        uint32 LiveTrioBitsAtCommit(uint32 trio) const
        {
            uint32 bits = 0;
            for (uint32 guard = 0; guard < kGuardsPerTrio; ++guard)
            {
                uint32 const bit = HostageBit(trio, guard);
                if (!(_lost & (1u << bit)) && Alive(Get(_hostages[bit])))
                    bits |= 1u << guard;
            }
            return bits;
        }

        void GmKillHostage(uint32 bit)
        {
            if (bit >= kHostageCount)
                return;
            Creature* hostage = Get(_hostages[bit]);
            MarkLost(bit, "gm");
            if (Alive(hostage))
                hostage->KillSelf(false);   // no player, no boss: nothing enters combat (rule 30)
        }

        // ------------------------------------------------------------------------------------------------------------
        // The Bazil gate (section 3.2 item 4, ruling 46, s7 #11 A)
        // ------------------------------------------------------------------------------------------------------------
        void OnHamhockDone()
        {
            DungeonKit::LogMechanic(kLogDungeon, "instance", "bazil-gate", "open (Hamhock DONE)");
            RefreshBazilParty("hamhock");
            RefreshRoster(true, "hamhock");
            SaveToDB();
        }

        void RefreshBazilParty(char const* how)
        {
            uint32 const hamhock = Slot(BOSS_HAMHOCK);
            uint32 const bazilSlot = Slot(BOSS_BAZIL);
            if (BazilSummonDue(hamhock, bazilSlot, Alive(Get(_bazil)), GridLoadedAt(kBazilSpawn)))
            {
                Creature* bazil = SummonUnit(NPC_BAZIL, FloorPosition(kBazilSpawn), "Bazil");
                _bazil = bazil ? bazil->GetGUID() : ObjectGuid::Empty;
                if (bazil)
                    DungeonKit::LogMechanic(kLogDungeon, "bazil", "summoned", Acore::StringFormat("how={}", how));
            }
            if (CompanionSummonDue(hamhock, bazilSlot, _companionsDead, kCompanionInsurgent, Alive(Get(_insurgent)),
                GridLoadedAt(kInsurgentSpot)))
            {
                Creature* c = SummonUnit(NPC_DEFIAS_INSURGENT, FloorPosition(kInsurgentSpot), "Bazil's Insurgent");
                _insurgent = c ? c->GetGUID() : ObjectGuid::Empty;
            }
            if (CompanionSummonDue(hamhock, bazilSlot, _companionsDead, kCompanionConvict, Alive(Get(_convict)),
                GridLoadedAt(kConvictSpot)))
            {
                Creature* c = SummonUnit(NPC_DEFIAS_CONVICT, FloorPosition(kConvictSpot), "Bazil's Convict");
                _convict = c ? c->GetGUID() : ObjectGuid::Empty;
            }
            Creature* guard = Get(_dialogueGuard);
            if (DialogueGuardStands(Heroic(), hamhock, bazilSlot))
            {
                if (!Alive(guard) && GridLoadedAt(kDialogueGuardSpot))
                {
                    guard = SummonUnit(NPC_DIALOGUE_GUARD, FloorPosition(kDialogueGuardSpot), "dialogue guard");
                    _dialogueGuard = guard ? guard->GetGUID() : ObjectGuid::Empty;
                }
            }
            else if (guard)
            {
                Despawn(guard);
                _dialogueGuard.Clear();
            }
        }

        void ClearBazilParty(bool force = false)
        {
            // R-1-FW N-1: a Bazil in combat stays, and stays tracked (BazilKeptOnClear), or the watch summons a second
            // one once he evades. The GM reset forces him out (RF-1 n2): it also resets Hamhock's slot, so the watch
            // cannot summon another.
            Creature* bazil = Get(_bazil);
            if (!force && BazilKeptOnClear(Alive(bazil), bazil && bazil->IsInCombat()))
                DungeonKit::LogMechanic(kLogDungeon, "bazil", "clear", "kept (in combat)");
            else
            {
                Despawn(bazil);
                _bazil.Clear();
            }
            Despawn(Get(_insurgent));
            Despawn(Get(_convict));
            Despawn(Get(_dialogueGuard));
            _insurgent.Clear();
            _convict.Clear();
            _dialogueGuard.Clear();
        }

        void GmBazil(uint32 data)
        {
            if (!data)
            {
                ClearBazilParty();
                return;
            }
            if (Slot(BOSS_HAMHOCK) != DONE)
                SetBossState(BOSS_HAMHOCK, DONE);   // the gate's own path: the party and the roster
            else
            {
                RefreshBazilParty("gm");
                RefreshRoster(true, "gm");
            }
        }

        // ------------------------------------------------------------------------------------------------------------
        // The door roster (section 3.2 item 5, s7 #12 A)
        // ------------------------------------------------------------------------------------------------------------
        // A missing guard for a committed bit: run in from the hallway (`runIn`: a live commit) or placed (a restart, a
        // grid reload). Never while Bazil fights or once he is DONE.
        void RefreshRoster(bool runIn, char const* how)
        {
            if (!DoorRosterRefreshAllowed(Slot(BOSS_HAMHOCK), Slot(BOSS_BAZIL)))
                return;
            uint32 const mask = DoorRosterMask(_mask, Slot(BOSS_HAMHOCK));
            uint32 placed = 0;
            for (uint32 bit = 0; bit < kHostageCount; ++bit)
            {
                Creature* guard = Get(_rescued[bit]);
                if (!(mask & (1u << bit)))
                {
                    if (guard)      // a GM mask change took the bit away
                    {
                        Despawn(guard);
                        _rescued[bit].Clear();
                    }
                    continue;
                }
                if (Alive(guard))
                    continue;
                Despawn(guard);
                Point3 const& spot = kRosterSpots[bit];
                if (!GridLoadedAt(spot) || (runIn && !GridLoadedAt(kHallway)))
                    continue;
                Position const to = FloorPosition(spot);
                guard = SummonUnit(NPC_RESCUED_GUARD, runIn ? FloorPosition(kHallway) : to, "rescued guard");
                _rescued[bit] = guard ? guard->GetGUID() : ObjectGuid::Empty;
                if (!guard)
                    continue;
                ++placed;
                if (runIn)
                    guard->GetMotionMaster()->MovePoint(kPointRoster, to.GetPositionX(), to.GetPositionY(),
                        to.GetPositionZ(), FORCED_MOVEMENT_RUN, 0.f, spot.o);
                else
                    guard->SetHomePosition(to);
            }
            if (placed)
                DungeonKit::LogMechanic(kLogDungeon, "instance", "roster", Acore::StringFormat(
                    "guards={} run-in={} mask=0x{:03X} how={}", placed, runIn ? 1 : 0, mask, how));
        }

        // A Bazil wipe sends every roster guard back to the door (the hard mode's losses return, s3.7).
        void ResetRoster()
        {
            for (ObjectGuid& guid : _rescued)
            {
                Despawn(Get(guid));
                guid.Clear();
            }
            RefreshRoster(true, "bazil-reset");
        }

        // ------------------------------------------------------------------------------------------------------------
        // Bazil and the hard mode (section 3.2 item 6, section 3.7, RB-24)
        // ------------------------------------------------------------------------------------------------------------
        void SetHardModeArm(uint32 data, char const* how)
        {
            if (data)
            {
                if (!HardModeOffered(Heroic(), _mask, Slot(BOSS_HAMHOCK), Slot(BOSS_BAZIL), _hardMode))
                    return;
                _hardMode = 1;
            }
            else
            {
                if (!StandDownOffered(_hardMode, Slot(BOSS_BAZIL)))
                    return;
                _hardMode = 0;
            }
            DungeonKit::LogMechanic(kLogDungeon, "bazil", "hardmode-flag", Acore::StringFormat("{} how={} count={}",
                _hardMode, how, RescuedCount(_mask)));
            SaveToDB();
        }

        void SetVerdict(uint32 data)
        {
            if (Slot(BOSS_BAZIL) != IN_PROGRESS || (data != kVerdictPlain && data != kVerdictArmed))
            {
                LOG_INFO(kLog, "{} instance verdict {} refused (slot 3 {})", kLogDungeon, data, Slot(BOSS_BAZIL));
                return;
            }
            _verdict = data;
            ApplyHardModeLoot();
            DungeonKit::LogMechanic(kLogDungeon, "bazil", "verdict", Acore::StringFormat("{} armed={}", data,
                HardModeArmed(Heroic(), _hardMode, _verdict) ? 1 : 0));
        }

        void OnBazilState(uint32 old, EncounterState state)
        {
            switch (state)
            {
                case IN_PROGRESS:
                    _verdict = kVerdictNone;    // a fresh pull: D6 sends its verdict next
                    ApplyHardModeLoot();
                    break;
                case DONE:
                {
                    // His loot is already filled (Unit::Kill, before JustDied), hard mode list included.
                    if (HardModeArmed(Heroic(), _hardMode, _verdict))
                    {
                        ForceBossState(BOSS_STORM_THE_ROOM, DONE);
                        DungeonKit::LogMechanic(kLogDungeon, "bazil", "hardmode-kill");
                    }
                    _verdict = kVerdictNone;
                    RefreshBazilParty("bazil-done");   // the dialogue guard goes
                    SaveToDB();     // a first write on an unsettled slot is not saved (RB-2)
                    break;
                }
                default:            // a wipe or an evade: the flag stays (s7 #13 A), the verdict goes
                {
                    bool const armedPull = HardModeArmed(Heroic(), _hardMode, _verdict);
                    _verdict = kVerdictNone;
                    ApplyHardModeLoot();
                    if (old == IN_PROGRESS)
                    {
                        // R-1-BZ n1: only the hard mode moves the roster; a plain wipe runs in the missing only.
                        if (DoorRosterRebuiltOnWipe(armedPull))
                            ResetRoster();
                        else
                            RefreshRoster(true, "bazil-reset");
                    }
                    break;
                }
            }
        }

        // The hard mode loot (Item variants IV7, the Deadmines pattern): Bazil's heroic lootid holds the hard mode list
        // at LootMode 2; the bit rides him while the pull is armed and he is not dead (rule 1: at the verdict, never in
        // JustDied).
        void ApplyHardModeLoot(Creature* bazil = nullptr)
        {
            if (!bazil)
                bazil = Get(_bazil);
            if (bazil && bazil->IsAlive())
                DungeonKit::SetHardModeLoot(bazil, HardModeLootLit(HardModeArmed(Heroic(), _hardMode, _verdict),
                    Slot(BOSS_BAZIL)));
        }

        // ------------------------------------------------------------------------------------------------------------
        // `.dbtest stockade reset`
        // ------------------------------------------------------------------------------------------------------------
        void GmReset()
        {
            ClearBazilParty(true);
            for (ObjectGuid& guid : _rescued)
            {
                Despawn(Get(guid));
                guid.Clear();
            }
            _mask = 0;
            _hardMode = 0;
            _verdict = kVerdictNone;
            _companionsDead = 0;
            for (uint32 id = 0; id < kBossCount; ++id)
                if (Slot(id) != NOT_STARTED)
                    InstanceScript::SetBossState(id, NOT_STARTED);
            for (uint32 trio = 0; trio < kTrioCount; ++trio)
                ResetTrio(trio, "gm");
            for (BossSpawn const& spawn : kBossSpawns)
                if (spawn.slot != BOSS_BRUEGAL || _bruegalRoll == DungeonKit::Roll::Present)
                    instance->ForceCreatureRespawn(spawn.guid);   // RB-20: a dead stock boss comes back
            DungeonKit::LogMechanic(kLogDungeon, "instance", "reset", "gm");
            SaveToDB();
        }

        EventMap events;
        bool _settled = false;

        // Saved run data
        uint32 _mask = 0;                                   // the committed rescued mask
        uint32 _hardMode = 0;
        uint32 _bruegalRoll = DungeonKit::Roll::Unrolled;
        uint32 _companionsDead = 0;

        // Per load (rebuilt after a reload)
        std::array<ObjectGuid, kHostageCount> _hostages{};
        std::array<ObjectGuid, kHostageCount> _rescued{};
        std::array<ObjectGuid, kTrioCount> _anchors{};
        std::array<uint32, kTrioCount> _releaseMs{};
        ObjectGuid _bazil;
        ObjectGuid _insurgent;
        ObjectGuid _convict;
        ObjectGuid _dialogueGuard;
        std::set<uint32> _missingLogged;

        // Per boss life / per pull
        uint32 _lost = 0;                                   // hostages lost since their trio last reset
        uint32 _verdict = kVerdictNone;
    };

    InstanceScript* GetInstanceScript(InstanceMap* map) const override
    {
        return new instance_the_stockade_rework_InstanceMapScript(map);
    }
};

// ---------------------------------------------------------------------------------------------------------------------
// The friendly guards' AIs (s7 #10 A). The instance places and binds them; KT-S's GuardRoster switches a fighting guard
// to faction 495, drops his threat on the boss every tick (F2) and gives him his target; these AIs only fight what
// they are given and never pull anything (passive while bound or standing at the door).
// ---------------------------------------------------------------------------------------------------------------------

// The Captured Stockade Guard (301520): kneels bound (StockadeKit BindHostage); freed, he melees his given target.
struct npc_stockade_captured_guard : public ScriptedAI
{
    explicit npc_stockade_captured_guard(Creature* creature) : ScriptedAI(creature)
    {
        me->SetReactState(REACT_PASSIVE);
    }

    void Reset() override { }

    void UpdateAI(uint32 /*diff*/) override
    {
        if (!UpdateVictim())
            return;
        DoMeleeAttackIfReady();
    }
};

// The Rescued Stockade Guard (301527): runs to his roster spot and stands there facing the door (the spot becomes his
// home); on the hard mode the package gives him rioters to fight.
struct npc_stockade_rescued_guard : public ScriptedAI
{
    explicit npc_stockade_rescued_guard(Creature* creature) : ScriptedAI(creature)
    {
        me->SetReactState(REACT_PASSIVE);
    }

    void Reset() override { }

    void MovementInform(uint32 type, uint32 id) override
    {
        if (type == POINT_MOTION_TYPE && id == kPointRoster)
            me->SetHomePosition(me->GetPosition());
    }

    void UpdateAI(uint32 /*diff*/) override
    {
        if (!UpdateVictim())
            return;
        DoMeleeAttackIfReady();
    }
};

// The hard mode's dialogue guard (301528, heroic, s3.7, s7 #13 A): "Do we take the room?" with a confirm box when the
// instance offers it (heroic, 9 or more rescued, Hamhock DONE, Bazil neither fighting nor DONE, not armed); "Stand
// down" while armed out of combat; otherwise his flavor line only. The instance checks every rule again at the Set.
// Bots never use him (rule 34).
struct npc_stockade_dialogue_guard : public ScriptedAI
{
    explicit npc_stockade_dialogue_guard(Creature* creature) : ScriptedAI(creature)
    {
        me->SetReactState(REACT_PASSIVE);
    }

    void Reset() override { }

    void UpdateAI(uint32 /*diff*/) override { }

    void sGossipHello(Player* player) override
    {
        InstanceScript* instance = me->GetInstanceScript();
        if (!player || !instance || IsBotPlayer(player))
            return;         // rule 34: no menu, no line for a bot
        ClearGossipMenuFor(player);
        uint32 text = kTextFlavor;
        if (instance->GetData(DATA_HARD_MODE_OFFERED))
        {
            AddGossipItemFor(player, GOSSIP_ICON_BATTLE, "We take the room. Bring every guard we freed.",
                GOSSIP_SENDER_MAIN, kActionArm, "Storm the Room: the rescued guards fight beside you in the hall. "
                "Heroic hard mode; it stays armed through wipes until Bazil Thredd falls.", 0, false);
            text = kTextOffer;
        }
        else if (instance->GetData(DATA_HARD_MODE))
        {
            if (instance->GetData(DATA_STAND_DOWN_OFFERED) && !player->IsInCombat())
                AddGossipItemFor(player, GOSSIP_ICON_CHAT, "Stand down. We fight him without you.",
                    GOSSIP_SENDER_MAIN, kActionStandDown, "Stand down: the next pull is the plain heroic.", 0, false);
            text = kTextArmed;
        }
        SendGossipMenuFor(player, text, me->GetGUID());
    }

    void sGossipSelect(Player* player, uint32 /*menuId*/, uint32 gossipListId) override
    {
        InstanceScript* instance = me->GetInstanceScript();
        if (!player || !instance || IsBotPlayer(player))
            return;         // rule 34: a bot never arms or stands down the hard mode
        uint32 const action = player->PlayerTalkClass->GetGossipOptionAction(gossipListId);
        ClearGossipMenuFor(player);
        CloseGossipMenuFor(player);
        if (player->IsInCombat())
        {
            ChatHandler(player->GetSession()).SendNotification("The guard won't talk while you're fighting.");
            return;
        }
        if (action == kActionArm)
        {
            instance->SetData(DATA_HARD_MODE_ARM, 1);
            if (instance->GetData(DATA_HARD_MODE))
                Talk(kSayArmed, player);
        }
        else if (action == kActionStandDown)
        {
            instance->SetData(DATA_HARD_MODE_ARM, 0);
            if (!instance->GetData(DATA_HARD_MODE))
                Talk(kSayStandDown, player);
        }
    }
};

void AddSC_instance_the_stockade_rework()
{
    new instance_the_stockade_rework();
    RegisterDungeonReworkCreatureAI(npc_stockade_captured_guard, StockadeRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_stockade_rescued_guard, StockadeRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_stockade_dialogue_guard, StockadeRework::kInstanceScriptName);
}
