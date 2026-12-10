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

// The Wailing Caverns build's instance script (handoff section 3.2, WP-S0), registered under the stock name
// `instance_wailing_caverns` (section 3.1): modules load after the core scripts, and a database-bound script registered
// later under the same name replaces the earlier one (ScriptRegistry::AddALScripts), so map 43's instance_template row
// is untouched and the stock InstanceMapScript is replaced at load. The stock file
// (src/server/scripts/Kalimdor/WailingCaverns/instance_wailing_caverns.cpp, untouched) kept five raw words written by
// SmartAI; its two side effects (Serpentis's line at Cobrahn's death, the Disciple's at the fourth lord's) move here
// and its GetData(4) bug is fixed (WailingCavernsRework.h StockDataAnswer). Nothing is copied from it.
//
// What it does: 10 boss slots (0 to 7 the DungeonEncounter bits, 8 the rare, 9 the hard mode kill), DONE stays DONE
// (RB-63) and the respawn veto on the eight spawned bosses; the stock data ids 0 to 4 as aliases; the awakening's
// state machine (Idle -> Flying -> Waiting at the fourth fang lord, the Disciple's Owl Form flight and its watchdog,
// Done at Mutanus's DONE, the wipe backstop, the reload rule, the Disciple placed and Naralex restored after a
// restart);
// the Fragments of Nightmare (heroic: count, carried health, lost bits, the group marker); the hard mode (the flag from
// the Disciple's second gossip, Mutanus's pull verdict, the loot bit at the verdict, slot 9 at his kill); the rare's
// saved 15% roll; the dream look; the ledge helper up and the Slow Fall down (s7 #16 A, #17 A); the "WCR" save with the
// stock five-number reader.

#include "Creature.h"
#include "CreatureAI.h"
#include "DungeonKit.h"
#include "DungeonKitDream.h"
#include "EventMap.h"
#include "Group.h"
#include "InstanceMapScript.h"
#include "InstanceScript.h"
#include "Log.h"
#include "Map.h"
#include "MotionMaster.h"
#include "MutanusHardModeLogic.h"
#include "ObjectAccessor.h"
#include "ObjectMgr.h"
#include "Player.h"
#include "ScriptedCreature.h"
#include "SpellAuras.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "WailingCavernsKit.h"
#include "WailingCavernsRework.h"
#include <algorithm>
#include <cmath>
#include <unordered_map>
#include <vector>

using namespace WailingCavernsRework;

static_assert(DungeonKit::State::NotStarted == NOT_STARTED && DungeonKit::State::InProgress == IN_PROGRESS
    && DungeonKit::State::Fail == FAIL && DungeonKit::State::Done == DONE
    && DungeonKit::State::Special == SPECIAL && DungeonKit::State::ToBeDecided == TO_BE_DECIDED,
    "DungeonKitState.h mirrors InstanceScript.h's EncounterState");
static_assert(kMapWailingCaverns == MAP_WAILING_CAVERNS, "map 43");

namespace
{
    char constexpr kLog[] = "module.dungeonbosses";

    // The spawned bosses and the two awakening units (never summoned: cpp-scripts.md, the ObjectData pitfall). Mutanus
    // is summoned by D9's scene: tracked by hand.
    ObjectData const creatureData[] =
    {
        { NPC_ANACONDRA,        kGuidBossBase + BOSS_ANACONDRA          },
        { NPC_COBRAHN,          kGuidBossBase + BOSS_COBRAHN            },
        { NPC_KRESH,            kGuidBossBase + BOSS_KRESH              },
        { NPC_PYTHAS,           kGuidBossBase + BOSS_PYTHAS             },
        { NPC_SKUM,             kGuidBossBase + BOSS_SKUM               },
        { NPC_SERPENTIS,        kGuidBossBase + BOSS_SERPENTIS          },
        { NPC_VERDAN,           kGuidBossBase + BOSS_VERDAN             },
        { NPC_FAERIE_DRAGON,    kGuidBossBase + BOSS_FAERIE_DRAGON      },
        { NPC_DISCIPLE,         kGuidDisciple                           },
        { NPC_NARALEX,          kGuidNaralex                            },
        { 0,                    0                                       }
    };

    enum WailingCavernsInstanceEvents
    {
        EVENT_WATCH = 1,    // every kWatchMs: the rare's hold, the Disciple's place, Naralex's look
        EVENT_LEDGE,        // every kLedgePollMs: the ledge helper and the way down
    };

    uint32 constexpr kWatchMs = 2000;
    uint32 constexpr kPointFlight = 1;      // the Disciple's flight MovePoint id (his AI ignores it)

    bool Alive(Creature const* c)
    {
        return c && c->IsAlive();
    }

    // One delayed move of a bot (the ledge helper's stagger).
    struct LedgeMove
    {
        ObjectGuid bot;
        uint32 dueMs = 0;
        bool up = true;
    };

    // What the ledge helper remembers of a player between polls.
    struct LedgeTrack
    {
        uint64 lastMainSideMs = 0;
        bool seenMainSide = false;
        bool onPad = false;
        bool atShaftTop = false;
        bool inPool = false;
        uint64 lastMoveMs = 0;      // a bot: the helper's last move of it (kLedgeRequeueMs)
        bool moved = false;
        bool waitLogged = false;    // a bot: its "waits, in combat" line is out for the current wait
    };

    // A human-led group's ways up and down (R-1-S m1): latched by a human member's landing, held while one is seen on
    // the far side (LedgeWayOpen).
    struct LedgeWays
    {
        bool up = false;
        uint64 upSeenMs = 0;
        bool down = false;
        uint64 downSeenMs = 0;
    };
}

class instance_wailing_caverns_rework : public InstanceMapScript
{
public:
    instance_wailing_caverns_rework() : InstanceMapScript(kInstanceScriptName, MAP_WAILING_CAVERNS) { }

    struct instance_wailing_caverns_rework_InstanceMapScript : public InstanceScript
    {
        explicit instance_wailing_caverns_rework_InstanceMapScript(Map* map) : InstanceScript(map)
        {
            SetHeaders(kSaveHeader);
            SetBossNumber(kBossCount);
            LoadObjectData(creatureData, nullptr);
            // RB-63, s7 #30 f A: the DB bosses stay down on the dynamic respawn path while their slot is DONE, from
            // the first respawn pass of a reloaded map.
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
                case NPC_FAERIE_DRAGON:
                    // Section 3.2 item 5: rolled once per instance and saved, so a restart never rerolls him. D6's
                    // Reset() queues the despawn again after _Reset; the watch is the backstop.
                    if (RareHidden(RollRare(), Slot(BOSS_FAERIE_DRAGON)))
                    {
                        DungeonKit::LogMechanic(kLogDungeon, "dragon", "roll", "absent (despawned at create)");
                        creature->DespawnOrUnsummon(Milliseconds(kRareDespawnDelayMs));
                    }
                    break;
                case NPC_MUTANUS:
                    if (creature->IsSummon())
                    {
                        _mutanus = creature->GetGUID();
                        ApplyHardModeLoot(creature);    // a fresh body starts unlit
                    }
                    break;
                case NPC_DISCIPLE:
                case NPC_NARALEX:
                    // Kept loaded: the Disciple's flight crosses grids, and both stand far from where a Finder group
                    // of either section starts. Placed and restored by the watch (never inside AddToWorld).
                    creature->setActive(true);
                    _watchSoon = true;
                    break;
                default:
                    break;
            }
        }

        void OnPlayerEnter(Player* player) override
        {
            InstanceScript::OnPlayerEnter(player);
            ApplyFragmentMarker(player);
        }

        // ------------------------------------------------------------------------------------------------------------
        // Boss states
        // ------------------------------------------------------------------------------------------------------------
        bool SetBossState(uint32 id, EncounterState state) override
        {
            uint32 const before = id < kBossCount ? Slot(id) : uint32(TO_BE_DECIDED);
            // RB-63: a DONE slot stays DONE (BossAI::_Reset writes NOT_STARTED on every reset); only the GM's
            // `.dbtest wailing boss` reopens it. Load and Settle go through the base.
            if (id < kBossCount && !BossStateChangeAllowed(before, uint32(state), _gmSlotWrite))
            {
                LOG_DEBUG(kLog, "{} instance: refused slot {} ({}) DONE -> {}", kLogDungeon, id, kBossNames[id],
                    uint32(state));
                return false;
            }
            // Loading, or a slot's first write (a BossAI's _Reset): the base stores it onto TO_BE_DECIDED and returns
            // false, so nothing below fires from it. The base saves before the code below runs; every branch that
            // changes saved data saves again (RB-2).
            if (!InstanceScript::SetBossState(id, state))
                return false;

            if (std::optional<uint32> const lord = LordOfSlot(id))
                OnLordState(*lord, state);
            if (id == BOSS_MUTANUS)
                OnMutanusState(before, state);
            return true;
        }

        // ------------------------------------------------------------------------------------------------------------
        // Data
        // ------------------------------------------------------------------------------------------------------------
        void SetData(uint32 type, uint32 data) override
        {
            if (type >= DATA_FRAGMENT_HEALTH_BASE && type < DATA_FRAGMENT_HEALTH_BASE + kLordCount)
            {
                OnFragmentReport(type - DATA_FRAGMENT_HEALTH_BASE, data);
                return;
            }
            switch (type)
            {
                case DATA_STOCK_COBRAHN:
                case DATA_STOCK_PYTHAS:
                case DATA_STOCK_ANACONDRA:
                case DATA_STOCK_SERPENTIS:
                case DATA_STOCK_MUTANUS:
                    // The stock SmartAI writers are dropped by the S0 rev: the slots are the record.
                    DungeonKit::LogMechanic(kLogDungeon, "instance", "stock-data-ignored", Acore::StringFormat(
                        "type={} value={} (the slots are the record)", type, data));
                    return;
                case DATA_AWAKENING:
                    SetAwakening(data, "data");
                    return;
                case DATA_HARD_MODE_ARM:
                    if (data)
                        ArmHardMode("gossip");
                    return;
                case DATA_HARD_MODE_VERDICT:
                    SetVerdict(data);
                    return;
                case DATA_HARD_MODE_STAND_DOWN:
                    // s10 U8 B: the Fragments stay spent (no re-arm offer for the rest of the lockout).
                    if (data && HardModeStandDownAllowed(Heroic(), _hardMode, _awakening, Slot(BOSS_MUTANUS)))
                    {
                        _hardMode = 0;
                        _hardModeSpent = true;
                        DungeonKit::LogMechanic(kLogDungeon, "mutanus", "hardmode-flag", "0 how=stand-down spent=1");
                        SaveToDB();
                    }
                    return;
                case DATA_RARE_ROLL:
                    if (_rareRoll == DungeonKit::Roll::Unrolled
                        && (data == DungeonKit::Roll::Present || data == DungeonKit::Roll::Absent))
                    {
                        _rareRoll = data;
                        DungeonKit::LogMechanic(kLogDungeon, "dragon", "roll", data == DungeonKit::Roll::Present ?
                            "present" : "absent");
                        SaveToDB();
                    }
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
                        uint32 const settled = AwakeningSettled(FangLordsDone(States()), Slot(BOSS_MUTANUS));
                        if (_awakening != AWAKE_FLYING && settled != _awakening)
                            ForceAwakening(settled, "gm-slot");
                    }
                    return;
                }
                case DATA_GM_FRAGMENTS:
                    if (Heroic())
                    {
                        _fragments = GmFragments(data);
                        _hardModeSpent = false;     // the GM's fresh Fragments are not spent
                        DungeonKit::LogMechanic(kLogDungeon, "instance", "fragments", Acore::StringFormat(
                            "count={} how=gm", _fragments.Count()));
                        MarkAllPlayers();
                        SaveToDB();
                    }
                    return;
                case DATA_GM_HARD_MODE:
                    if (GmHardModeAllowed(Heroic(), Slot(BOSS_MUTANUS), data))
                    {
                        _hardMode = data ? 1 : 0;
                        DungeonKit::LogMechanic(kLogDungeon, "mutanus", "hardmode-flag", Acore::StringFormat(
                            "{} how=gm", _hardMode));
                        SaveToDB();
                    }
                    return;
                case DATA_GM_AWAKENING:
                    if (data < kAwakeningStateCount)
                    {
                        if (data == AWAKE_FLYING)
                            StartFlight("gm");
                        else
                            ForceAwakening(data, "gm");
                    }
                    return;
                case DATA_GM_RARE:
                    GmRare(data);
                    return;
                case DATA_GM_RESET:
                    if (data)
                        GmReset();
                    return;
                case DATA_GM_DREAM_LOOK:
                    if (data < kDreamLookCount)
                    {
                        _dreamLook = data;
                        DungeonKit::LogMechanic(kLogDungeon, "dream", "look", Acore::StringFormat("{} how=gm", data));
                        SaveToDB();
                    }
                    return;
                case DATA_GM_DREAM_HOLD:
                    _gmDreamHold = data != 0;
                    DungeonKit::LogMechanic(kLogDungeon, "dream", "gm-hold", _gmDreamHold ? "1" : "0");
                    return;
                default:
                    return;
            }
        }

        uint32 GetData(uint32 type) const override
        {
            if (std::optional<uint32> const stock = StockDataAnswer(type, type < kStockDataSlot.size() ?
                Slot(kStockDataSlot[type]) : uint32(NOT_STARTED)))
                return *stock;
            if (type >= DATA_FRAGMENT_HEALTH_BASE && type < DATA_FRAGMENT_HEALTH_BASE + kLordCount)
            {
                // 0 whenever the Fragment is not due (normal, killed, lost, its lord DONE): FragmentDue's answer.
                uint32 const lord = type - DATA_FRAGMENT_HEALTH_BASE;
                return FragmentDue(Heroic(), _fragments, lord, Slot(kLordSlot[lord])) ? _fragments.Health(lord) : 0;
            }
            switch (type)
            {
                case DATA_AWAKENING:
                    return _awakening;
                case DATA_FANG_LORDS_DONE:
                    return FangLordsDone(States());
                case DATA_FRAGMENT_COUNT:
                    return _fragments.Count();
                case DATA_FRAGMENT_KILLED:
                    return _fragments.killed;
                case DATA_FRAGMENT_LOST:
                    return _fragments.lost;
                case DATA_HARD_MODE:
                    return _hardMode;
                case DATA_HARD_MODE_OFFERED:
                    return WakeAllOfferedNow() ? 1 : 0;
                case DATA_HARD_MODE_VERDICT:
                    return _verdict;
                case DATA_HARD_MODE_KILLED:
                    return Slot(BOSS_WAKE_ALL) == DONE ? 1 : 0;
                case DATA_RARE_ROLL:
                    return _rareRoll;
                case DATA_DREAM_LOOK:
                    return _dreamLook;
                default:
                    return 0;
            }
        }

        ObjectGuid GetGuidData(uint32 type) const override
        {
            if (type == kGuidBossBase + BOSS_MUTANUS || type == kGuidBossBase + BOSS_WAKE_ALL)
                return _mutanus;
            return InstanceScript::GetGuidData(type);
        }

        // ------------------------------------------------------------------------------------------------------------
        // Update
        // ------------------------------------------------------------------------------------------------------------
        void Update(uint32 diff) override
        {
            InstanceScript::Update(diff);
            _clockMs += diff;
            if (!_settled)
                Settle();
            if (_awakening == AWAKE_FLYING)
                UpdateFlight(diff);
            RunLedgeMoves();
            if (_watchSoon)
            {
                _watchSoon = false;
                events.RescheduleEvent(EVENT_WATCH, Milliseconds(100));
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
                    case EVENT_LEDGE:
                        PollLedge();
                        events.ScheduleEvent(EVENT_LEDGE, Milliseconds(kLedgePollMs));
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
            WcSave save;
            save.states = States();
            save.awakening = _awakening;
            save.fragments = _fragments;
            save.hardMode = _hardMode;
            save.rareRoll = _rareRoll;
            save.dreamLook = _dreamLook;
            return WailingCavernsWakeAll::AppendSpent(FormatWcSave(save), _hardModeSpent);
        }

        // Reads this script's "W C R" string, or the stock five numbers (the engine set the completed-encounter mask
        // before Load). Load runs before the map's objects are created: the Disciple and Naralex are placed by the
        // watch, the flight never resumes (a restart mid-flight lands him at Waiting: AwakeningSettled).
        void Load(char const* in) override
        {
            if (!in || !*in)
                return;

            WcSave save;
            if (!ParseWcSave(in, save, Heroic(), GetCompletedEncounterMask()))
            {
                LOG_DEBUG(kLog, "{} instance: ignored save '{}'", kLogDungeon, in);
                return;
            }
            if (save.legacy)
            {
                DungeonKit::LogMechanic(kLogDungeon, "instance", "legacy-save", Acore::StringFormat(
                    "stock save '{}' read: lords={} mutanus={} mask={}", in, FangLordsDone(save.states),
                    save.states[BOSS_MUTANUS], GetCompletedEncounterMask()));
                _saveDue = true;
            }
            _awakening = save.awakening;
            _fragments = save.fragments;
            _hardMode = save.hardMode;
            _hardModeSpent = WailingCavernsWakeAll::ReadSpent(in, Heroic());
            _rareRoll = save.rareRoll;
            _dreamLook = save.dreamLook;
            // Loading: each slot is TO_BE_DECIDED, so the base stores the state and skips the code after it.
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

        BossStates States() const
        {
            BossStates states{};
            for (uint32 i = 0; i < kBossCount; ++i)
                states[i] = Slot(i);
            return states;
        }

        // A write the instance makes itself (slot 9).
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

        // The floor under a spot (rule 51: the vmap floor, never mesh z); the point's own z when nothing is found.
        Position FloorPosition(Point3 const& at) const
        {
            float z = instance->GetHeight(at.x, at.y, at.z + 2.f);
            if (z <= INVALID_HEIGHT || std::fabs(z - at.z) > 3.f)
                z = at.z;
            return Position(at.x, at.y, z, at.o);
        }

        // The first Update (Load, if any, ran before it): every slot still TO_BE_DECIDED becomes NOT_STARTED through
        // the base's loading branch, so the first live write saves and runs the code after it. The awakening settles
        // by the slots; the Disciple's and Naralex's grids load so the watch can place them.
        void Settle()
        {
            _settled = true;
            for (uint32 i = 0; i < kBossCount; ++i)
            {
                uint32 const state = GetBossState(i);
                if (SettledSlotState(state) != state)
                    InstanceScript::SetBossState(i, EncounterState(SettledSlotState(state)));
            }
            uint32 const settled = AwakeningSettled(FangLordsDone(States()), Slot(BOSS_MUTANUS));
            if (settled != _awakening)
            {
                _awakening = settled;
                _saveDue = true;
            }
            RollRare();
            instance->LoadGrid(kDiscipleSpawn.x, kDiscipleSpawn.y);
            instance->LoadGrid(kRitualSpot.x, kRitualSpot.y);
            events.ScheduleEvent(EVENT_WATCH, Milliseconds(kWatchMs));
            events.ScheduleEvent(EVENT_LEDGE, Milliseconds(kLedgePollMs));
            DungeonKit::LogMechanic(kLogDungeon, "instance", "settle", Acore::StringFormat(
                "awakening={} lords={} fragments={} killed=0x{:X} lost=0x{:X} hardmode={} rare={} look={} heroic={}",
                kAwakeningNames[_awakening], FangLordsDone(States()), _fragments.Count(), _fragments.killed,
                _fragments.lost, _hardMode, _rareRoll, _dreamLook, Heroic() ? 1 : 0));
            if (_saveDue)
            {
                _saveDue = false;
                SaveToDB();
            }
        }

        void Watch()
        {
            HoldRareAbsent();
            PlaceDisciple();
            RestoreNaralex();
            if (DreamBackstopDue(States(), _gmDreamHold))
                WakeEveryDreamer("instance-backstop");
        }

        // The dream backstop (R-1-FW m4, R-1-MU n3; DreamBackstopDue): no fight runs, so every dream aura on the map
        // goes (owner-free, DungeonKit::StripDream) and the Disciple stands in the waking world again (the hard mode's
        // swallow puts him in both). The watch calls it with no slot IN_PROGRESS; the GM reset calls it at once.
        void WakeEveryDreamer(char const* why)
        {
            uint32 woken = 0;
            for (auto const& ref : instance->GetPlayers())
                if (Player* player = ref.GetSource())
                    if (DungeonKit::StripDream(player, why))
                        ++woken;
            Creature* disciple = Disciple();
            bool const disciplePhased = disciple && disciple->GetPhaseMask() != kPhaseAwake;
            if (disciplePhased)
                disciple->SetPhaseMask(kPhaseAwake, true);
            if (woken || disciplePhased)
                DungeonKit::LogMechanic(kLogDungeon, "dream", "backstop", Acore::StringFormat(
                    "why={} woken={} disciple-phase={}", why, woken, disciplePhased ? 1 : 0));
        }

        // ------------------------------------------------------------------------------------------------------------
        // The rare's roll (section 3.2 item 5)
        // ------------------------------------------------------------------------------------------------------------
        uint32 RollRare()
        {
            return DungeonKit::RollOnce(this, DATA_RARE_ROLL, kRarePresentPct);
        }

        // The backstop of his own Reset: an absent roll never leaves a living rare standing out of combat.
        void HoldRareAbsent()
        {
            Creature* rare = GetCreature(kGuidBossBase + BOSS_FAERIE_DRAGON);
            if (!rare || !rare->IsInWorld()
                || !RareDespawnNow(_rareRoll, Slot(BOSS_FAERIE_DRAGON), rare->IsAlive(), rare->IsInCombat()))
                return;
            DungeonKit::LogMechanic(kLogDungeon, "dragon", "roll", "absent (despawned at watch)");
            rare->DespawnOrUnsummon();
        }

        void GmRare(uint32 data)
        {
            if (data != DungeonKit::Roll::Present && data != DungeonKit::Roll::Absent)
                return;
            _rareRoll = data;
            DungeonKit::LogMechanic(kLogDungeon, "dragon", "roll", Acore::StringFormat("{} (gm)",
                data == DungeonKit::Roll::Present ? "present" : "absent"));
            SaveToDB();
            Creature* rare = GetCreature(kGuidBossBase + BOSS_FAERIE_DRAGON);
            if (data == DungeonKit::Roll::Absent)
            {
                if (rare && rare->IsAlive() && !rare->IsInCombat())
                    rare->DespawnOrUnsummon(Milliseconds(kRareDespawnDelayMs));
                return;
            }
            if (Slot(BOSS_FAERIE_DRAGON) == DONE || Alive(rare))
                return;     // the veto keeps a dead rare down; `.dbtest wailing boss 8 0` first
            if (rare)
                rare->Respawn(true);
            else
                instance->ForceCreatureRespawn(kFaerieDragonSpawnGuid);     // RB-20
        }

        // ------------------------------------------------------------------------------------------------------------
        // The fang lords (section 3.2 items 2 and 3): Serpentis's line, the Fragment lost, the fourth lord's flight
        // ------------------------------------------------------------------------------------------------------------
        void OnLordState(uint32 lord, EncounterState state)
        {
            if (state != DONE)
                return;
            if (LoseFragmentAtLordDone(_fragments, Heroic(), lord))
                DungeonKit::LogMechanic(kLogDungeon, kLordKeys[lord], "fragment", Acore::StringFormat(
                    "lost (the lord died first) count={}", _fragments.Count()));
            if (lord == LORD_COBRAHN && Slot(BOSS_SERPENTIS) != DONE)
            {
                // The stock side effect (FS 1.2): Serpentis says his group 0 while he lives.
                Creature* serpentis = GetCreature(kGuidBossBase + BOSS_SERPENTIS);
                if (Alive(serpentis) && serpentis->AI())
                    serpentis->AI()->Talk(kSaySerpentisOnCobrahn);
            }
            uint32 const lords = FangLordsDone(States());
            DungeonKit::LogMechanic(kLogDungeon, kLordKeys[lord], "lord-done", Acore::StringFormat("lords={}", lords));
            if (FlightStarts(_awakening, lords))
                StartFlight("fourth-lord");
            SaveToDB();     // after the Fragment and the awakening (the base saved before them)
        }

        // ------------------------------------------------------------------------------------------------------------
        // The awakening (section 3.2 item 2; NaralexAwakening.h)
        // ------------------------------------------------------------------------------------------------------------
        Creature* Disciple()
        {
            return GetCreature(kGuidDisciple);
        }

        Creature* Naralex()
        {
            return GetCreature(kGuidNaralex);
        }

        void ForceAwakening(uint32 to, char const* how)
        {
            if (to >= kAwakeningStateCount || to == _awakening)
                return;
            uint32 const from = _awakening;
            if (from == AWAKE_FLYING)
                EndFlightLook(Disciple());
            _awakening = to;
            DungeonKit::LogMechanic(kLogDungeon, "awakening", "state", Acore::StringFormat("{}->{} how={}",
                kAwakeningNames[from], kAwakeningNames[to], how));
            SaveToDB();
            _watchSoon = true;
        }

        // D9's writes (DATA_AWAKENING).
        void SetAwakening(uint32 to, char const* how)
        {
            if (!AwakeningSetAllowed(_awakening, to))
            {
                DungeonKit::LogMechanic(kLogDungeon, "awakening", "set-refused", Acore::StringFormat("{}->{} how={}",
                    kAwakeningNames[_awakening], to < kAwakeningStateCount ? kAwakeningNames[to] : "?", how));
                return;
            }
            ForceAwakening(to, how);
        }

        // The fourth lord's DONE (or the GM): the Disciple yells, takes the Owl Form copy and flies a straight line to
        // the ritual spot; UpdateFlight sets him down there at arrival or by the watchdog.
        void StartFlight(char const* how)
        {
            uint32 const from = _awakening;
            _awakening = AWAKE_FLYING;
            _flightMs = 0;
            DungeonKit::LogMechanic(kLogDungeon, "awakening", "state", Acore::StringFormat("{}->flying how={}",
                kAwakeningNames[from], how));
            SaveToDB();
            Creature* disciple = Disciple();
            if (!disciple)
            {
                instance->LoadGrid(kDiscipleSpawn.x, kDiscipleSpawn.y);
                disciple = Disciple();
            }
            if (!Alive(disciple))
            {
                DungeonKit::LogMechanic(kLogDungeon, "awakening", "flight", "no Disciple loaded: the watchdog "
                    "places him");
                return;
            }
            if (disciple->AI())
                disciple->AI()->Talk(kSayDiscipleFourLords);
            disciple->CombatStop(true);
            disciple->AddAura(SPELL_DISCIPLE_OWL_FORM, disciple);
            disciple->SetCanFly(true);
            disciple->SetDisableGravity(true);
            disciple->SetWalk(false);
            // The core's point movement paths over the navmesh whatever generatePath says (a 512 yd walk, past the
            // watchdog): this state makes the path the straight 274 yd line (CLEAR1-DIAG-KRESH). EndFlightLook clears
            // it on every way out of the flight.
            disciple->AddUnitState(UNIT_STATE_IGNORE_PATHFINDING);
            disciple->GetMotionMaster()->Clear();
            disciple->GetMotionMaster()->MovePoint(kPointFlight, kRitualSpot.x, kRitualSpot.y,
                kRitualSpot.z + kFlightHeightYd, FORCED_MOVEMENT_NONE, kFlightSpeedYdS, kRitualSpot.o, false);
            DungeonKit::LogMechanic(kLogDungeon, "awakening", "flight", Acore::StringFormat(
                "from ({:.1f}, {:.1f}) to the ritual spot, {:.0f} yd", disciple->GetPositionX(),
                disciple->GetPositionY(), Dist2D(disciple->GetPositionX(), disciple->GetPositionY(), kRitualSpot)));
        }

        void UpdateFlight(uint32 diff)
        {
            _flightMs += diff;
            Creature* disciple = Disciple();
            bool const arrived = disciple && Dist2D(disciple->GetPositionX(), disciple->GetPositionY(), kRitualSpot)
                <= kFlightArrivedYd;
            if (arrived || _flightMs >= kFlightWatchdogMs)
                LandDisciple(arrived ? "arrived" : "watchdog");
        }

        void EndFlightLook(Creature* disciple)
        {
            if (!disciple)
                return;
            disciple->RemoveAurasDueToSpell(SPELL_DISCIPLE_OWL_FORM);
            disciple->SetCanFly(false);
            disciple->SetDisableGravity(false);
            if (!disciple->HasFlagsExtra(CREATURE_FLAG_EXTRA_IGNORE_PATHFINDING))
                disciple->ClearUnitState(UNIT_STATE_IGNORE_PATHFINDING);
        }

        void LandDisciple(char const* how)
        {
            Creature* disciple = Disciple();
            if (disciple)
            {
                EndFlightLook(disciple);
                disciple->GetMotionMaster()->Clear();
                Position const spot = FloorPosition(kRitualSpot);
                disciple->NearTeleportTo(spot.GetPositionX(), spot.GetPositionY(), spot.GetPositionZ(),
                    spot.GetOrientation());
                disciple->SetHomePosition(spot);
            }
            _awakening = AWAKE_WAITING;
            DungeonKit::LogMechanic(kLogDungeon, "awakening", "state", Acore::StringFormat(
                "flying->waiting how={} t={}", how, _flightMs / 1000));
            SaveToDB();
        }

        // The watch: the Disciple where his state puts him (his spawn while Idle, the ritual spot from Waiting on);
        // never while he flies, during D9's ritual and fight (D9 moves him then), or in combat.
        void PlaceDisciple()
        {
            if (_awakening == AWAKE_FLYING || _awakening == AWAKE_RITUAL || _awakening == AWAKE_FIGHT)
                return;
            Creature* disciple = Disciple();
            // s3.2 item 7: restored by the state, never by his 300 s respawn (a body gone or dead comes back now).
            if (!disciple)
            {
                if (instance->IsGridLoaded(kDiscipleSpawn.x, kDiscipleSpawn.y))
                    instance->ForceCreatureRespawn(kDiscipleSpawnGuid);
                return;
            }
            if (!disciple->IsAlive())
            {
                disciple->Respawn(true);
                return;
            }
            if (disciple->IsInCombat())
                return;
            Point3 const& where = DiscipleAtRitualSpot(_awakening) ? kRitualSpot : kDiscipleSpawn;
            Position const spot = FloorPosition(where);
            disciple->SetHomePosition(spot);
            if (Dist2D(disciple->GetPositionX(), disciple->GetPositionY(), where) <= kDisciplePlacedYd)
                return;
            disciple->GetMotionMaster()->Clear();
            disciple->NearTeleportTo(spot.GetPositionX(), spot.GetPositionY(), spot.GetPositionZ(),
                spot.GetOrientation());
            DungeonKit::LogMechanic(kLogDungeon, "awakening", "disciple-placed", Acore::StringFormat("state={}",
                kAwakeningNames[_awakening]));
        }

        // The watch: Naralex as the slots say (NaralexRestored: awake at his bed on both difficulties once Mutanus is
        // DONE, s10 U11 B). D9's scene stands him up at Mutanus's death; this is the restart path (and the GM's reset).
        void RestoreNaralex()
        {
            Creature* naralex = Naralex();
            uint32 const look = NaralexRestored(Heroic(), Slot(BOSS_MUTANUS));
            if (!naralex)
                return;
            if (!naralex->IsAlive())
            {
                naralex->Respawn(true);
                return;
            }
            uint8 const stand = look == NARALEX_AWAKE ? uint8(UNIT_STAND_STATE_STAND) : uint8(UNIT_STAND_STATE_SLEEP);
            if (naralex->getStandState() != stand && !_naralexScene)
                naralex->SetStandState(stand);
        }

        // ------------------------------------------------------------------------------------------------------------
        // Mutanus and the hard mode (section 3.2 item 4, section 3.7, RB-24)
        // ------------------------------------------------------------------------------------------------------------
        void OnMutanusState(uint32 old, EncounterState state)
        {
            switch (state)
            {
                case IN_PROGRESS:
                    _verdict = kVerdictNone;    // a fresh pull: D9 sends its verdict next
                    ApplyHardModeLoot();
                    break;
                case DONE:
                {
                    // His loot is already filled (Unit::Kill, before JustDied), the hard mode list included.
                    if (HardModeArmed(Heroic(), _hardMode, _verdict))
                    {
                        ForceBossState(BOSS_WAKE_ALL, DONE);
                        DungeonKit::LogMechanic(kLogDungeon, "mutanus", "hardmode-kill");
                    }
                    _verdict = kVerdictNone;
                    // D9's scene stands Naralex up and says his lines; the watch leaves him to it until a restart.
                    _naralexScene = true;
                    ForceAwakening(AWAKE_DONE, "mutanus-done");
                    SaveToDB();     // a first write on an unsettled slot is not saved (RB-2)
                    break;
                }
                default:            // a wipe or an evade: the flag stays (section 3.7), the verdict goes
                {
                    _verdict = kVerdictNone;
                    ApplyHardModeLoot();
                    uint32 const to = AwakeningOnMutanusState(_awakening, uint32(state));
                    if (old == IN_PROGRESS && to != _awakening)
                        ForceAwakening(to, "mutanus-reset");
                    break;
                }
            }
        }

        // "Wake him all at once." now: HardModeOffered, and the Fragments not spent by a stand-down (s10 U8 B).
        bool WakeAllOfferedNow() const
        {
            return WailingCavernsWakeAll::WakeAllOffered(HardModeOffered(Heroic(), _fragments.Count(),
                FangLordsDone(States()), _awakening, Slot(BOSS_MUTANUS)), _hardModeSpent);
        }

        void ArmHardMode(char const* how)
        {
            if (!WakeAllOfferedNow())
            {
                DungeonKit::LogMechanic(kLogDungeon, "mutanus", "hardmode-refused", Acore::StringFormat(
                    "how={} heroic={} count={} awakening={} slot7={} spent={}", how, Heroic() ? 1 : 0,
                    _fragments.Count(), kAwakeningNames[_awakening], Slot(BOSS_MUTANUS), _hardModeSpent ? 1 : 0));
                return;
            }
            if (_hardMode)
                return;
            _hardMode = 1;
            DungeonKit::LogMechanic(kLogDungeon, "mutanus", "hardmode-flag", Acore::StringFormat("1 how={} count={}",
                how, _fragments.Count()));
            SaveToDB();
        }

        void SetVerdict(uint32 data)
        {
            if (Slot(BOSS_MUTANUS) != IN_PROGRESS || (data != kVerdictPlain && data != kVerdictArmed))
            {
                LOG_INFO(kLog, "{} instance verdict {} refused (slot 7 {})", kLogDungeon, data, Slot(BOSS_MUTANUS));
                return;
            }
            _verdict = data;
            ApplyHardModeLoot();
            DungeonKit::LogMechanic(kLogDungeon, "mutanus", "verdict", Acore::StringFormat("{} armed={}", data,
                HardModeArmed(Heroic(), _hardMode, _verdict) ? 1 : 0));
        }

        // The hard mode loot (Item variants IV7): Mutanus's heroic lootid holds the hard mode list at LootMode 2; the
        // bit rides him while the pull is armed and he is not dead (rule 1: at the verdict, never in JustDied).
        void ApplyHardModeLoot(Creature* mutanus = nullptr)
        {
            if (!mutanus)
                mutanus = Get(_mutanus);
            if (mutanus && mutanus->IsAlive())
                DungeonKit::SetHardModeLoot(mutanus, HardModeLootLit(HardModeArmed(Heroic(), _hardMode, _verdict),
                    Slot(BOSS_MUTANUS)));
        }

        // ------------------------------------------------------------------------------------------------------------
        // The Fragments (section 3.2 item 3, rule 79)
        // ------------------------------------------------------------------------------------------------------------
        void OnFragmentReport(uint32 lord, uint32 healthLeft)
        {
            uint32 const result = ApplyFragmentReport(_fragments, Heroic(), lord, Slot(kLordSlot[lord]), healthLeft);
            switch (result)
            {
                case FRAGMENT_KILLED:
                    DungeonKit::LogMechanic(kLogDungeon, kLordKeys[lord], "fragment", Acore::StringFormat(
                        "killed health=0 count={}", _fragments.Count()));
                    MarkAllPlayers();
                    SaveToDB();
                    break;
                case FRAGMENT_CARRIED:
                    DungeonKit::LogMechanic(kLogDungeon, kLordKeys[lord], "fragment", Acore::StringFormat(
                        "carried health={} count={}", _fragments.Health(lord), _fragments.Count()));
                    SaveToDB();
                    break;
                default:
                    DungeonKit::LogMechanic(kLogDungeon, kLordKeys[lord], "fragment", Acore::StringFormat(
                        "report refused health={} heroic={} killed=0x{:X} lost=0x{:X}", healthLeft, Heroic() ? 1 : 0,
                        _fragments.killed, _fragments.lost));
                    break;
            }
        }

        // The group marker: stacks = the Fragments killed (heroic; none on normal).
        void ApplyFragmentMarker(Player* player)
        {
            if (!player || !player->IsInWorld())
                return;
            uint32 const stacks = FragmentMarkerStacks(Heroic(), _fragments);
            if (!stacks)
            {
                player->RemoveAurasDueToSpell(SPELL_NIGHTMARE_FRAGMENT);
                return;
            }
            Aura* aura = player->GetAura(SPELL_NIGHTMARE_FRAGMENT);
            if (!aura)
                aura = player->AddAura(SPELL_NIGHTMARE_FRAGMENT, player);
            if (aura)
                aura->SetStackAmount(uint8(stacks));
        }

        void MarkAllPlayers()
        {
            for (auto const& ref : instance->GetPlayers())
                ApplyFragmentMarker(ref.GetSource());
        }

        // ------------------------------------------------------------------------------------------------------------
        // The ledge helper and the way down (section 3.2 item 6, s7 #16 A, #17 A)
        // ------------------------------------------------------------------------------------------------------------
        // A group with a human: the helper's (only a human member opens a way, PollLedge). A bots-only group is a
        // DC-led run: DC moves it (its Jump and DropInHole events), never the helper.
        std::vector<Player*> GroupBotsHere(Group* group)
        {
            std::vector<Player*> bots;
            for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
            {
                Player* member = ref->GetSource();
                if (member && member->IsInWorld() && member->GetMap() == instance && member->IsAlive()
                    && IsBotPlayer(member))
                    bots.push_back(member);
            }
            return bots;
        }

        void PollLedge()
        {
            std::vector<Group*> humanGroups;
            for (auto const& ref : instance->GetPlayers())
            {
                Player* player = ref.GetSource();
                if (!player || !player->IsInWorld() || !player->IsAlive())
                    continue;
                float const x = player->GetPositionX();
                float const y = player->GetPositionY();
                float const z = player->GetPositionZ();
                LedgeTrack& track = _ledge[player->GetGUID()];
                if (MainSideNearLip(x, y, z, kLedgeBotRadiusYd))
                {
                    track.lastMainSideMs = _clockMs;
                    track.seenMainSide = true;
                }
                bool const onPad = OnPad(x, y, z);
                uint32 const sinceMain = track.seenMainSide ? uint32(_clockMs - track.lastMainSideMs) : UINT32_MAX;
                bool const landed = LedgeUpFires(onPad, track.onPad, sinceMain);
                track.onPad = onPad;

                // R-1-S m2: the opening's whole rim, and anyone already falling down the column.
                bool const atTop = AtShaftTop(x, y, z);
                bool const falling = InShaftColumn(x, y, z);
                if ((atTop || falling) && !player->HasAura(SPELL_LEDGE_SLOW_FALL))
                {
                    player->AddAura(SPELL_LEDGE_SLOW_FALL, player);
                    if (!track.atShaftTop)
                        DungeonKit::LogMechanic(kLogDungeon, "ledge", "slow-fall", Acore::StringFormat(
                            "player={} bot={} where={}", player->GetName(), IsBotPlayer(player) ? 1 : 0,
                            atTop ? "top" : "column"));
                }
                track.atShaftTop = atTop || falling;

                bool const inPool = InPool(x, y, z);
                bool const enteredPool = inPool && !track.inPool;
                track.inPool = inPool;

                // The ways are opened and held by the group's humans only (a bot's landing or swim moves nobody).
                Group* group = player->GetGroup();
                if (!group || IsBotPlayer(player))
                    continue;
                LedgeWays& ways = _ledgeWays[group->GetGUID()];
                if (landed)
                {
                    ways.up = true;
                    ways.down = false;
                    ways.upSeenMs = _clockMs;
                    DungeonKit::LogMechanic(kLogDungeon, "ledge", "up-open", Acore::StringFormat("lander={}",
                        player->GetName()));
                }
                else if (ways.up && OnIsland(x, y, z))
                    ways.upSeenMs = _clockMs;
                if (inPool)
                {
                    if (enteredPool && !ways.down)
                        DungeonKit::LogMechanic(kLogDungeon, "ledge", "down-open", Acore::StringFormat("lander={}",
                            player->GetName()));
                    // RF-1 m1: only the entry closes the way up; a human staying in the pool must not re-close a way
                    // up a later landing opened (a split group's late or in-combat bots still go up).
                    if (enteredPool)
                        ways.up = false;
                    ways.down = true;
                    ways.downSeenMs = _clockMs;
                }
                if (std::find(humanGroups.begin(), humanGroups.end(), group) == humanGroups.end())
                    humanGroups.push_back(group);
            }
            for (Group* group : humanGroups)
                MoveGroupBots(group);
        }

        bool LedgeMovePending(ObjectGuid bot) const
        {
            return std::any_of(_ledgeMoves.begin(), _ledgeMoves.end(),
                [bot](LedgeMove const& move) { return move.bot == bot; });
        }

        // Every poll, a human-led group's open way (LedgeWayOpen) moves each of its bots at the near end: up, the bots
        // on the main side by the lip jump after the humans; down, the bots still on the island come down the same way
        // (the Slow Fall copy, then the landing). Staggered. A bot in combat waits for a later poll (R-1-S m1).
        void MoveGroupBots(Group* group)
        {
            auto const it = _ledgeWays.find(group->GetGUID());
            if (it == _ledgeWays.end())
                return;
            LedgeWays& ways = it->second;
            bool const up = LedgeWayOpen(ways.up, uint32(_clockMs - ways.upSeenMs), kLedgeUpHoldMs);
            bool const down = LedgeWayOpen(ways.down, uint32(_clockMs - ways.downSeenMs), kLedgeDownHoldMs);
            if (ways.up != up || ways.down != down)
                DungeonKit::LogMechanic(kLogDungeon, "ledge", "closed", ways.up != up ? "up" : "down");
            ways.up = up;
            ways.down = down;
            if (!up && !down)
                return;
            uint32 n = 0;
            for (Player* bot : GroupBotsHere(group))
            {
                float const x = bot->GetPositionX();
                float const y = bot->GetPositionY();
                float const z = bot->GetPositionZ();
                bool const atNearEnd = up ? MainSideNearLip(x, y, z) : OnIsland(x, y, z);
                LedgeTrack& track = _ledge[bot->GetGUID()];
                uint32 const sinceMove = track.moved ? uint32(_clockMs - track.lastMoveMs) : UINT32_MAX;
                bool const pending = LedgeMovePending(bot->GetGUID());
                if (atNearEnd && bot->IsInCombat() && !pending)
                {
                    if (!track.waitLogged)
                        DungeonKit::LogMechanic(kLogDungeon, "ledge", "wait-combat", Acore::StringFormat(
                            "bot={} way={}", bot->GetName(), up ? "up" : "down"));
                    track.waitLogged = true;
                    continue;
                }
                if (!LedgeMoveDue(true, atNearEnd, bot->IsInCombat(), pending, sinceMove))
                    continue;
                track.waitLogged = false;
                _ledgeMoves.push_back({ bot->GetGUID(), uint32(_clockMs) + (n + 1) * kLedgeStaggerMs, up });
                ++n;
            }
            if (n)
                DungeonKit::LogMechanic(kLogDungeon, "ledge", up ? "up" : "down", Acore::StringFormat("bots={}", n));
        }

        void RunLedgeMoves()
        {
            if (_ledgeMoves.empty())
                return;
            std::vector<LedgeMove> later;
            for (LedgeMove const& move : _ledgeMoves)
            {
                if (move.dueMs > _clockMs)
                {
                    later.push_back(move);
                    continue;
                }
                Player* bot = ObjectAccessor::GetPlayer(instance, move.bot);
                if (!bot || !bot->IsAlive())
                    continue;
                if (bot->IsInCombat())
                    continue;   // the next poll asks again while the way is open (MoveGroupBots)
                LedgeTrack& track = _ledge[move.bot];
                track.moved = true;
                track.lastMoveMs = _clockMs;
                if (move.up)
                {
                    Position const landing(kLedgeLanding.x, kLedgeLanding.y, kLedgeLanding.z, kLedgeLanding.o);
                    DungeonKit::JumpTo(bot, landing, 12.f, 4.f);
                }
                else
                {
                    bot->AddAura(SPELL_LEDGE_SLOW_FALL, bot);
                    bot->NearTeleportTo(kPoolLanding.x, kPoolLanding.y, kPoolLanding.z, bot->GetOrientation());
                }
            }
            _ledgeMoves.swap(later);
        }

        // ------------------------------------------------------------------------------------------------------------
        // `.dbtest wailing reset`
        // ------------------------------------------------------------------------------------------------------------
        void GmReset()
        {
            if (Creature* mutanus = Get(_mutanus))
                mutanus->DespawnOrUnsummon();
            _mutanus.Clear();
            _fragments = Fragments{};
            _hardMode = 0;
            _hardModeSpent = false;
            _verdict = kVerdictNone;
            _naralexScene = false;
            for (uint32 id = 0; id < kBossCount; ++id)
                if (Slot(id) != NOT_STARTED)
                    InstanceScript::SetBossState(id, NOT_STARTED);
            ForceAwakening(AWAKE_IDLE, "gm-reset");
            if (Creature* disciple = Disciple())
                EndFlightLook(disciple);
            for (BossSpawn const& spawn : kBossSpawns)
                if (spawn.slot != BOSS_FAERIE_DRAGON || _rareRoll == DungeonKit::Roll::Present)
                    instance->ForceCreatureRespawn(spawn.guid);     // RB-20: a dead stock boss comes back
            if (!Alive(Naralex()))
                instance->ForceCreatureRespawn(kNaralexSpawnGuid);
            // R-1-FW m4, R-1-MU n3: Mutanus went without his end path (no evade, no death), so his dream and the
            // swallow's phase never released: the backstop's sweep now, not at the next watch.
            _gmDreamHold = false;
            WakeEveryDreamer("gm-reset");
            MarkAllPlayers();
            DungeonKit::LogMechanic(kLogDungeon, "instance", "reset", "gm");
            SaveToDB();
        }

        EventMap events;
        bool _settled = false;
        bool _saveDue = false;
        bool _gmSlotWrite = false;
        bool _watchSoon = false;
        uint64 _clockMs = 0;
        // Saved run data
        uint32 _awakening = AWAKE_IDLE;
        Fragments _fragments;
        uint32 _hardMode = 0;
        bool _hardModeSpent = false;    // s10 U8 B: stood down, the Fragments spent (MutanusHardModeLogic.h ReadSpent)
        uint32 _rareRoll = DungeonKit::Roll::Unrolled;
        uint32 _dreamLook = 0;
        // Per load / per pull
        ObjectGuid _mutanus;
        uint32 _verdict = kVerdictNone;
        uint32 _flightMs = 0;
        // Set at Mutanus's DONE: D9's scene owns Naralex's stand state from then until a restart.
        bool _naralexScene = false;
        std::unordered_map<ObjectGuid, LedgeTrack> _ledge;
        std::unordered_map<ObjectGuid, LedgeWays> _ledgeWays;     // by group
        std::vector<LedgeMove> _ledgeMoves;
        bool _gmDreamHold = false;      // DATA_GM_DREAM_HOLD: a GM's dream outside a fight holds the backstop
    };

    InstanceScript* GetInstanceScript(InstanceMap* map) const override
    {
        return new instance_wailing_caverns_rework_InstanceMapScript(map);
    }
};

void AddSC_instance_wailing_caverns_rework()
{
    new instance_wailing_caverns_rework();
}
