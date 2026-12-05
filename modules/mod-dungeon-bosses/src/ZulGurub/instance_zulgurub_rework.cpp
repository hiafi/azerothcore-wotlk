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

// The Zul'Gurub build's instance script (HANDOFF section 3.2.5, WP-S0), registered under the stock name
// `instance_zulgurub` (section 3.1, Df-1): modules load after the core scripts, and a database-bound script registered
// later under the same name replaces the earlier one (ScriptRegistry::AddALScripts), so map 309's instance_template row
// is untouched and the stock InstanceMapScript is replaced at load. The other script the stock AddSC_instance_zulgurub
// registers (go_brazier_of_madness) stays registered and keeps working until D8 replaces it; the stock boss scripts
// (wave 2 until W2-SETUP binds it, the zealots, the gong, the lure spell) reach this script through
// GetInstanceScript() and read the same data ids.
//
// Re-implemented from the stock instance (src/server/scripts/EasternKingdoms/ZulGurub/instance_zulgurub.cpp and
// zulgurub.h at Playerbot 8fad3a339, untouched; git blame -w: UltraNix (#11957 the Edge's summon, #12331 one summon),
// Yehonal, Nefertumm (#12333 Hakkar's hard mode, #11647 Mar'li's spawns), Skjalf (#11784, #12238 Thekal, #14977 the
// save), Kargatum, Kitzunu, Francesco Borzi, Anton Popovichenko, Winfidonarleyan, IntelligentQuantum, Eddy Vega,
// KJack, Benjamin Jackson, bash): every stock data id with its stock meaning (slots 0-12; GetData(DATA_GAHZRANKA) for
// the lure; GetGuidData DATA_JINDO, DATA_HAKKAR, DATA_EDGE_OF_MADNESS, NPC_ARLOKK, GO_GONG_OF_BETHEKK and now
// NPC_VILEBRANCH_SPEAKER, the missing case of Df-18), Arlokk's forcefield (DoorData), the gong's selectable flag after
// a reload, and the Spawn of Mar'li hand-off to Mar'li's AI. Re-checked against the stock files at every upstream
// merge (HANDOFF section 6).
//
// What is new: 19 boss states (ZulGurubRework.h: slots 13-18 the hard mode kills); the five offerings (the altars:
// heroic only, refused while the priest fights or once it is dead, holding through wipes and reloads until cleaned or
// the priest dies; Df-8); the pull latch (the hard mode verdict at IN_PROGRESS, the kill slot at DONE); Hakkar's
// aspects (the hard mode kill slots, section 7 #4 A) and the GM override; Hakkar's ladder count; the Edge's credit by
// spell at its DONE (Df-17); one summon path for the Edge and Gahz'ranka with the bodies restored after a reload
// (Df-16, Df-36); the stock Hakkar Power stacks retired (ruling 9: no Power Down on a priest's death); the "ZR1" save
// with the stock "ZG" reader.

#include "Creature.h"
#include "CreatureAI.h"
#include "DungeonKit.h"
#include "DungeonKitRaid.h"
#include "DungeonKitWings.h"
#include "EventMap.h"
#include "GameObject.h"
#include "InstanceMapScript.h"
#include "InstanceScript.h"
#include "Log.h"
#include "Map.h"
#include "Player.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "ZulGurubKit.h"
#include "ZulGurubRework.h"
#include <algorithm>
#include <array>
#include <optional>
#include <string>

using namespace ZulGurubRework;

static_assert(DungeonKit::State::NotStarted == NOT_STARTED && DungeonKit::State::InProgress == IN_PROGRESS
    && DungeonKit::State::Fail == FAIL && DungeonKit::State::Done == DONE
    && DungeonKit::State::Special == SPECIAL && DungeonKit::State::ToBeDecided == TO_BE_DECIDED,
    "DungeonKitState.h mirrors InstanceScript.h's EncounterState");

namespace
{
    char constexpr kLog[] = "module.dungeonbosses";

    // The stock door (zulgurub.h doorData): Arlokk's forcefield shuts while her slot is IN_PROGRESS.
    DoorData const doorData[] =
    {
        { GO_FORCEFIELD,    DATA_ARLOKK,    DOOR_TYPE_ROOM },
        { 0,                0,              DOOR_TYPE_ROOM }
    };

    // Each boss by its slot (stock: Thekal 4, Lor'Khan 10, Zath 11, Mar'li 2; the rest were private fields), the four
    // Edge bodies on slot 9, Ohgan on 12, the Vilebranch Speaker by his entry (Df-18). Never a summoned add (RB-3).
    ObjectData const creatureData[] =
    {
        { NPC_JEKLIK,               DATA_JEKLIK             },
        { NPC_VENOXIS,              DATA_VENOXIS            },
        { NPC_MARLI,                DATA_MARLI              },
        { NPC_ARLOKK,               DATA_ARLOKK             },
        { NPC_THEKAL,               DATA_THEKAL             },
        { NPC_HAKKAR,               DATA_HAKKAR             },
        { NPC_MANDOKIR,             DATA_MANDOKIR           },
        { NPC_JINDO,                DATA_JINDO              },
        { NPC_GAHZRANKA,            DATA_GAHZRANKA          },
        { NPC_GRILEK,               DATA_EDGE_OF_MADNESS    },
        { NPC_HAZZARAH,             DATA_EDGE_OF_MADNESS    },
        { NPC_RENATAKI,             DATA_EDGE_OF_MADNESS    },
        { NPC_WUSHOOLAY,            DATA_EDGE_OF_MADNESS    },
        { NPC_ZEALOT_LORKHAN,       DATA_LORKHAN            },
        { NPC_ZEALOT_ZATH,          DATA_ZATH               },
        { NPC_OHGAN,                DATA_OHGAN              },
        { NPC_VILEBRANCH_SPEAKER,   NPC_VILEBRANCH_SPEAKER  },
        { 0,                        0                       }
    };

    ObjectData const gameObjectData[] =
    {
        { GO_GONG_OF_BETHEKK,       GO_GONG_OF_BETHEKK      },
        { GO_BRAZIER_OF_MADNESS,    GO_BRAZIER_OF_MADNESS   },
        { GO_ALTAR_HIREEK,          GO_ALTAR_HIREEK         },
        { GO_ALTAR_HETHISS,         GO_ALTAR_HETHISS        },
        { GO_ALTAR_SHADRA,          GO_ALTAR_SHADRA         },
        { GO_ALTAR_SHIRVALLAH,      GO_ALTAR_SHIRVALLAH     },
        { GO_ALTAR_BETHEKK,         GO_ALTAR_BETHEKK        },
        { 0,                        0                       }
    };

    enum ZgInstanceEvents
    {
        EVENT_RESTORE_SUMMONS   = 1,    // every 10 s: a summoned encounter not DONE stands at its home (Df-16)
    };

    uint32 constexpr kRestoreCheckMs = 10000;
}

class instance_zulgurub_rework : public InstanceMapScript
{
public:
    instance_zulgurub_rework() : InstanceMapScript(kInstanceScriptName, kMapZulGurub) { }

    struct instance_zulgurub_rework_InstanceMapScript : public InstanceScript
    {
        explicit instance_zulgurub_rework_InstanceMapScript(Map* map) : InstanceScript(map)
        {
            SetHeaders(kSaveHeader);
            SetBossNumber(kBossCount);
            LoadDoorData(doorData);
            LoadObjectData(creatureData, gameObjectData);
            // R-INST M1: the DB bosses stay down on the dynamic respawn path while their slot is DONE, from the first
            // respawn pass of a reloaded map (BossAI::CanRespawn holds the compat path once the dead boss exists).
            for (BossSpawn const& spawn : kBossSpawns)
                RegisterBossSpawn(spawn.guid, spawn.slot);
        }

        // ------------------------------------------------------------------------------------------------------------
        // Objects
        // ------------------------------------------------------------------------------------------------------------
        void OnCreatureCreate(Creature* creature) override
        {
            InstanceScript::OnCreatureCreate(creature);

            uint32 const entry = creature->GetEntry();
            switch (entry)
            {
                case NPC_SPAWN_OF_MARLI:
                    // Stock: a hatched spider is handed to Mar'li's AI (her summons; the frame zones it in while she
                    // fights). A Spawn Mar'li summoned herself (D3) already reached her JustSummoned: not twice.
                    if (Creature* marli = GetCreature(DATA_MARLI))
                        if (marli->IsAIEnabled && marli->AI() && !SummonedBy(creature, marli))
                            marli->AI()->JustSummoned(creature);
                    break;
                case NPC_GAHZRANKA:
                    if (creature->IsSummon() && !_gahzSummoned)
                    {
                        _gahzSummoned = 1;
                        SaveToDB();
                    }
                    break;
                default:
                    if (IsEdgeEntry(entry) && creature->IsSummon() && !_edgeSummoned)
                    {
                        _edgeSummoned = entry;
                        SaveToDB();
                    }
                    break;
            }
        }

        void OnGameObjectCreate(GameObject* go) override
        {
            InstanceScript::OnGameObjectCreate(go);

            if (go->GetEntry() == GO_GONG_OF_BETHEKK)
            {
                // Stock: the gong is not selectable once Arlokk is dead (after a reload too).
                if (Slot(DATA_ARLOKK) == DONE)
                    go->SetGameObjectFlag(GO_FLAG_NOT_SELECTABLE);
                else
                    go->RemoveGameObjectFlag(GO_FLAG_NOT_SELECTABLE);
            }
        }

        ObjectGuid GetGuidData(uint32 type) const override
        {
            if (type == NPC_ARLOKK)
                return InstanceScript::GetGuidData(DATA_ARLOKK);    // stock key
            if (IsHardModeKillSlot(type))
                return InstanceScript::GetGuidData(HardModeBoss(type));
            return InstanceScript::GetGuidData(type);
        }

        // ------------------------------------------------------------------------------------------------------------
        // Boss states
        // ------------------------------------------------------------------------------------------------------------
        bool SetBossState(uint32 id, EncounterState state) override
        {
            uint32 const before = id < kBossCount ? Slot(id) : uint32(TO_BE_DECIDED);
            // R-INST M1, m2: a DONE kill stays DONE (a boss standing again inside the save, the Speaker's SPECIAL on a
            // dead Mandokir); only the GM's `.dbtest zg boss` reopens it. The loading writes (Load, Settle) bypass
            // this through the base.
            if (id < kBossCount && !SlotWriteAllowed(id, before, uint32(state), _gmSlotWrite))
            {
                LOG_DEBUG(kLog, "zg instance: refused {} ({}) DONE -> {}", id, kBossNames[id], uint32(state));
                return false;
            }
            if (!InstanceScript::SetBossState(id, state))
                return false;
            OnSlotChanged(id, before, state);
            return true;
        }

        // ------------------------------------------------------------------------------------------------------------
        // Data
        // ------------------------------------------------------------------------------------------------------------
        void SetData(uint32 type, uint32 data) override
        {
            if (type >= DATA_OFFERING_BASE && type < DATA_OFFERING_BASE + kLoaCount)
            {
                SetOffering(type - DATA_OFFERING_BASE, data != 0, "altar");
                return;
            }
            switch (type)
            {
                case DATA_HAKKAR_LADDER:
                    _hakkarLadder = std::min<uint32>(data, kLoaCount);
                    LOG_INFO(kLog, "zg instance hakkar ladder {}", _hakkarLadder);
                    SaveToDB();
                    return;
                case DATA_SUMMON:
                    Summon(data);
                    return;
                case DATA_GM_HARD_MODE:
                    GmHardMode(data >> 8, (data & 0xFF) != 0);
                    return;
                case DATA_GM_ASPECTS:
                    GmAspects(data);
                    return;
                case DATA_GM_SLOT:
                {
                    uint32 const slot = data >> 8;
                    uint32 const state = data & 0xFF;
                    // TO_BE_DECIDED (5) is the loading state: a slot set to it skips the next change's save and switch.
                    if (slot < kBossCount && state < TO_BE_DECIDED)
                    {
                        LOG_WARN(kLog, "zg instance gm sets boss state {} ({}) to {}", slot, kBossNames[slot], state);
                        _gmSlotWrite = true;
                        SetBossState(slot, EncounterState(state));
                        _gmSlotWrite = false;
                    }
                    return;
                }
                case DATA_TEST_HEALTH:
                    DungeonKit::RaidTest::ArmHealth(instance, data);
                    return;
                case DATA_TEST_COUNT:
                    DungeonKit::RaidTest::ArmCount(instance, data);
                    return;
                default:
                    break;
            }
        }

        uint32 GetData(uint32 type) const override
        {
            if (type >= DATA_OFFERING_BASE && type < DATA_OFFERING_BASE + kLoaCount)
                return Offering(type - DATA_OFFERING_BASE) ? 1 : 0;
            if (type >= DATA_PULL_ARMED_BASE && type <= PullArmedData(DATA_HAKKAR))
                return _pullArmed[type - DATA_PULL_ARMED_BASE] ? 1 : 0;
            switch (type)
            {
                case DATA_GAHZRANKA:
                    return StockGahzrankaData(!InstanceScript::GetGuidData(DATA_GAHZRANKA).IsEmpty(),
                        Slot(DATA_GAHZRANKA));
                case DATA_ASPECT_MASK:
                    return AspectMaskNow();
                case DATA_ASPECTS:
                    return AspectCount(AspectMaskNow());
                case DATA_ASPECTS_EARNED:
                    return EarnedAspectMask(States());
                case DATA_HAKKAR_LADDER:
                    return _hakkarLadder;
                case DATA_EDGE_SUMMONED:
                    return _edgeSummoned;
                case DATA_GAHZ_SUMMONED:
                    return _gahzSummoned;
                case DATA_SUMMON:
                    return _lastSummon;
                case DATA_WAVE_2_BOUND:
                    return kWave2Bound ? 1 : 0;
                case DATA_GM_LAST_REFUSAL:
                    return _lastRefusal;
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
            events.Update(diff);

            while (uint32 const eventId = events.ExecuteEvent())
            {
                switch (eventId)
                {
                    case EVENT_RESTORE_SUMMONS:
                        RestoreSummons();
                        events.ScheduleEvent(EVENT_RESTORE_SUMMONS, Milliseconds(kRestoreCheckMs));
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
            ZgSave save;
            save.states = States();
            save.offerings = _offerings;
            save.hakkarLadder = _hakkarLadder;
            save.edgeSummoned = _edgeSummoned;
            save.gahzSummoned = _gahzSummoned;
            return FormatZgSave(save);
        }

        // Reads this script's "Z R 1" string, or the stock "Z G" one (13 states; the completed-encounter mask, which
        // Map::CreateInstanceData sets before Load, is OR-ed into the encounter slots).
        void Load(char const* in) override
        {
            if (!in || !*in)
                return;

            ZgSave save;
            if (!ParseZgSave(in, save, GetCompletedEncounterMask()))
            {
                LOG_DEBUG(kLog, "zg instance: ignored save '{}'", in);
                return;
            }

            _offerings = save.offerings;
            _hakkarLadder = save.hakkarLadder;
            _edgeSummoned = save.edgeSummoned;
            _gahzSummoned = save.gahzSummoned;
            // Loading: each slot is TO_BE_DECIDED, so the base stores the state and skips the switch (no latch, no
            // kill slot); the first Update settles the rest.
            for (uint32 i = 0; i < kBossCount; ++i)
                InstanceScript::SetBossState(i, EncounterState(save.states[i]));
            LOG_DEBUG(kLog, "zg instance loaded: offerings {:#x}, aspects {:#x}, ladder {}, edge {}, gahz {}",
                _offerings, EarnedAspectMask(States()), _hakkarLadder, _edgeSummoned, _gahzSummoned);
        }

    private:
        // A slot's state, TO_BE_DECIDED read as NOT_STARTED (before the first Update settles it).
        uint32 Slot(uint32 id) const
        {
            return SettledSlotState(uint32(GetBossState(id)));
        }

        std::array<uint32, kBossCount> States() const
        {
            std::array<uint32, kBossCount> states{};
            for (uint32 i = 0; i < kBossCount; ++i)
                states[i] = Slot(i);
            return states;
        }

        static bool SummonedBy(Creature const* creature, Creature const* summoner)
        {
            TempSummon const* summon = creature->ToTempSummon();
            return summon && summon->GetSummonerGUID() == summoner->GetGUID();
        }

        bool Heroic() const
        {
            return instance && instance->IsHeroic();
        }

        // The offering of a priest slot (by its loa bit).
        bool Offering(uint32 priestSlot) const
        {
            Priest const* p = PriestOfSlot(priestSlot);
            return p && (_offerings & LoaBit(p->loa));
        }

        uint32 AspectMaskNow() const
        {
            return AspectMaskInForce(EarnedAspectMask(States()), _aspectOverride);
        }

        // A write the instance makes itself (the hard mode kills): the same path as a boss's.
        void ForceBossState(uint32 id, EncounterState state)
        {
            SetBossState(id, state);
        }

        // The first Update (Load, if any, ran before it): every slot still TO_BE_DECIDED becomes NOT_STARTED through
        // the base's loading branch (stored, no save, no switch), so the first real write saves and runs the switch.
        void Settle()
        {
            _settled = true;
            for (uint32 i = 0; i < kBossCount; ++i)
            {
                uint32 const state = GetBossState(i);
                if (SettledSlotState(state) != state)
                    InstanceScript::SetBossState(i, EncounterState(SettledSlotState(state)));
            }
            events.ScheduleEvent(EVENT_RESTORE_SUMMONS, 1s);
        }

        void OnSlotChanged(uint32 id, uint32 before, uint32 state)
        {
            if (HasHardMode(id) && SlotBound(id))
            {
                if (state == IN_PROGRESS)
                {
                    // Rule 32, RB-24: the pull's verdict, read once; the kill slot follows it, never the flag alone.
                    _pullArmed[id] = PullArmed(id, Heroic(), Offering(id), AspectMaskNow());
                    if (_pullArmed[id])
                        LOG_INFO(kLog, "zg instance {} pulled on hard mode (aspects {:#x})", kBossKeys[id],
                            id == DATA_HAKKAR ? AspectMaskNow() : 0u);
                }
                else if (state == DONE)
                {
                    if (_pullArmed[id])
                    {
                        uint32 const killSlot = HardModeKillSlot(id);
                        LOG_INFO(kLog, "zg instance {} killed (hard mode kill slot {})", kBossNames[killSlot],
                            killSlot);
                        ForceBossState(HardModeKillSlot(id), DONE);
                    }
                    _pullArmed[id] = false;
                }
                else if (AttemptEnded(before, state))
                    _pullArmed[id] = false;
            }

            // Df-8: an offering ends with its priest (killed on hard mode or not).
            if (state == DONE && IsPriestSlot(id) && Offering(id))
            {
                Priest const* p = PriestOfSlot(id);
                _offerings &= ~LoaBit(p->loa);
                LOG_INFO(kLog, "zg instance offering to {} ends with {}", p->loaName, kBossNames[id]);
                SaveToDB();
            }

            // Df-17: the Edge credits by spell when it is DONE (whoever writes the slot: D8, or the stock bodies until
            // wave 2 binds).
            if (id == DATA_EDGE_OF_MADNESS && state == DONE && before != DONE)
                CreditEdge();
        }

        void CreditEdge()
        {
            Unit* source = GetCreature(DATA_EDGE_OF_MADNESS);
            if (!source)
                for (MapReference const& ref : instance->GetPlayers())
                    if (Player* player = ref.GetSource())
                    {
                        source = player;
                        break;
                    }
            if (source)
                DungeonKit::CreditEncounterBySpell(instance, SPELL_EDGE_CREDIT, source, kLogDungeon, "edge");
            else
                LOG_ERROR(kLog, "zg instance edge done: no unit to carry the credit spell {}", SPELL_EDGE_CREDIT);
        }

        // ------------------------------------------------------------------------------------------------------------
        // The offerings (the altars, `.dbtest zg hardmode`)
        // ------------------------------------------------------------------------------------------------------------
        void SetOffering(uint32 priestSlot, bool arm, char const* how)
        {
            Priest const* p = PriestOfSlot(priestSlot);
            if (!p)
            {
                _lastRefusal = ALTAR_NO_ALTAR;
                return;
            }
            uint32 const slot = Slot(priestSlot);
            if (!OfferingChangeAllowed(Heroic(), slot))
            {
                _lastRefusal = !Heroic() ? ALTAR_NOT_HEROIC : slot == DONE ? ALTAR_PRIEST_DEAD : ALTAR_PRIEST_FIGHTING;
                LOG_INFO(kLog, "zg instance offering to {} refused ({}): {}", p->loaName, how,
                    AltarRefusalText(AltarVerdict(_lastRefusal)));
                return;
            }
            if (Offering(priestSlot) == arm)
            {
                _lastRefusal = ALTAR_ALREADY;
                return;
            }
            if (arm)
                _offerings |= LoaBit(p->loa);
            else
                _offerings &= ~LoaBit(p->loa);
            _lastRefusal = ALTAR_ACCEPTED;
            LOG_INFO(kLog, "zg instance offering to {} {} ({})", p->loaName, arm ? "made" : "cleaned", how);
            std::string const line = arm ? Acore::StringFormat("{} accepts the offering. {} will fight with the loa's "
                "full power.", p->loaName, kBossNames[priestSlot]) : Acore::StringFormat("The altar of {} is clean.",
                p->loaName);
            DoSendNotifyToInstance("%s", line.c_str());
            SaveToDB();
        }

        void GmHardMode(uint32 slot, bool on)
        {
            if (IsPriestSlot(slot))
            {
                SetOffering(slot, on, "gm");
                return;
            }
            if (slot != DATA_HAKKAR)
            {
                _lastRefusal = ALTAR_NO_ALTAR;
                return;
            }
            // Hakkar has no altar: on = all five aspects, off = none (the plain heroic); `aspects clear` restores the
            // earned mask.
            GmAspects(on ? kLoaCount : 0);
        }

        void GmAspects(uint32 value)
        {
            if (Slot(DATA_HAKKAR) == IN_PROGRESS)
            {
                _lastRefusal = ALTAR_PRIEST_FIGHTING;
                LOG_INFO(kLog, "zg instance gm aspects refused: Hakkar is fighting");
                return;
            }
            _lastRefusal = ALTAR_ACCEPTED;
            if (value == kAspectsClear)
                _aspectOverride.reset();
            else
                _aspectOverride = FirstAspects(value);
            LOG_WARN(kLog, "zg instance gm aspects: override {} (earned {:#x}, in force {:#x})",
                _aspectOverride ? Acore::StringFormat("{:#x}", *_aspectOverride) : std::string("cleared"),
                EarnedAspectMask(States()), AspectMaskNow());
        }

        // ------------------------------------------------------------------------------------------------------------
        // The summoned encounters (Df-16, Df-36)
        // ------------------------------------------------------------------------------------------------------------
        void Summon(uint32 value)
        {
            uint32 const what = value & 0xFF;
            bool const gm = (value & kSummonByGm) != 0;
            uint32 const slot = what == kSummonEdge ? DATA_EDGE_OF_MADNESS : DATA_GAHZRANKA;
            Creature* body = (what == kSummonEdge || what == kSummonGahzranka) ? GetCreature(slot) : nullptr;
            SummonVerdict verdict = SummonCheck(what, Slot(slot), body && body->IsAlive());
            if (verdict == SUMMON_DONE_NOW)
            {
                uint32 const entry = what == kSummonEdge ? kEdgeSummonEntry : uint32(NPC_GAHZRANKA);
                if (!SummonBody(entry, what == kSummonEdge ? kEdgeSummonSpot : kGahzrankaSummonSpot))
                    verdict = SUMMON_FAILED;
            }
            _lastSummon = verdict;
            LOG_INFO(kLog, "zg instance summon {} ({}): verdict {}", what == kSummonEdge ? "edge" : what ==
                kSummonGahzranka ? "gahzranka" : "?", gm ? "test" : "item", uint32(verdict));
        }

        // The body stands until it dies; its corpse is lootable until it decays (DEAD_DESPAWN). The creation records
        // the summon (OnCreatureCreate).
        bool SummonBody(uint32 entry, Point3 const& at)
        {
            TempSummon* summon = instance->SummonCreature(entry, Position(at.x, at.y, at.z, at.o));
            if (!summon)
            {
                LOG_ERROR(kLog, "zg instance summon of {} at ({:.1f}, {:.1f}, {:.1f}) failed", entry, at.x, at.y, at.z);
                return false;
            }
            return true;
        }

        // A summoned encounter that is not DONE stands at its home after a reload or a despawn (Df-16).
        void RestoreSummons()
        {
            if (_edgeSummoned && SummonRestoreDue(true, Slot(DATA_EDGE_OF_MADNESS),
                !InstanceScript::GetGuidData(DATA_EDGE_OF_MADNESS).IsEmpty())
                && instance->IsGridLoaded(kEdgeSummonSpot.x, kEdgeSummonSpot.y))
            {
                LOG_INFO(kLog, "zg instance restores the edge's body {}", _edgeSummoned);
                SummonBody(_edgeSummoned, kEdgeSummonSpot);
            }
            if (_gahzSummoned && SummonRestoreDue(true, Slot(DATA_GAHZRANKA),
                !InstanceScript::GetGuidData(DATA_GAHZRANKA).IsEmpty())
                && instance->IsGridLoaded(kGahzrankaSummonSpot.x, kGahzrankaSummonSpot.y))
            {
                LOG_INFO(kLog, "zg instance restores gahz'ranka");
                SummonBody(NPC_GAHZRANKA, kGahzrankaSummonSpot);
            }
        }

        EventMap events;
        bool _settled = false;
        bool _gmSlotWrite = false;      // DATA_GM_SLOT's write in flight: past the kill-sticks guard

        // Saved run data
        uint32 _offerings = 0;          // bit = Loa
        uint32 _hakkarLadder = 0;
        uint32 _edgeSummoned = 0;       // the Edge body's entry
        uint32 _gahzSummoned = 0;

        // Per attempt / per instance life (not saved)
        std::array<bool, DATA_HAKKAR + 1> _pullArmed{};
        std::optional<uint32> _aspectOverride;
        uint32 _lastSummon = SUMMON_NONE;
        uint32 _lastRefusal = ALTAR_ACCEPTED;
    };

    InstanceScript* GetInstanceScript(InstanceMap* map) const override
    {
        return new instance_zulgurub_rework_InstanceMapScript(map);
    }
};

void AddSC_instance_zulgurub_rework()
{
    new instance_zulgurub_rework();
}
