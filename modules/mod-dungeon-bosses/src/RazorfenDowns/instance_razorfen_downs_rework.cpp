/*
 * mod-dungeon-bosses, Razorfen Downs (map 129): the rework instance (WP-S0; handoff section 3.2). It is registered
 * under the stock name "instance_razorfen_downs": modules load after the core scripts, so this replaces the stock
 * script and instance_template 129 is untouched (the stock file stays as it is, section 7 #2). The pure rules are
 * RazorfenDownsRework.h.
 *
 * Mirrored stock code (AGENTS.md credit rule): the stock instance
 * (src/server/scripts/Kalimdor/RazorfenDowns/instance_razorfen_downs.cpp; Yehonal, Kargatum, Kitzunu, Skjalf,
 * Francesco Borzi) is carried by hand, not copied: its data ids 148917 (the gong phase) and 152097 (the idol fires),
 * the three idol fire objects deleted on create once the fires are DONE, the gong not selectable once its phase is
 * DONE, and its save (read here as a legacy string).
 *
 *   slots          5 in DungeonEncounter bit order (the Idol 4, encounter 1179). DONE stays DONE (RB-63): only the
 *                  GM's `.dbtest rfd slot` reopens one. The spawned slot bosses stay down while their slot is DONE.
 *   the gong       one ring (section 7 #15 A): the S0 rev keeps the gong's ring row (its condition "phase == 0") and
 *                  its summon group now brings the Fiends (D2: 1,500 normal, 3,000 heroic), the Reavers and
 *                  Tuten'kash to his fight spot in the room west of the gong (user #14 A).
 *                  Tuten'kash's summon while the phase is 0 sets it to 1 (rung; the gong not selectable); slot 0 DONE
 *                  sets it to 3. A reload reads 0 unless DONE (the summons are gone, the gong rings again);
 *                  SetData(148917, 0) reopens it within a map's life (D2, after a despawn).
 *   the idol       slot 4 is the controller's (D1, on Belnistrasz): IN_PROGRESS at its gossip, DONE at Plaguemaw's
 *                  death, NOT_STARTED by its own wipe end (FF flag 15). At DONE the instance writes the fires (the
 *                  three fire objects deleted) and summons the brazier (quest 3525's ender) at the stock spot with no
 *                  despawn; the watch summons it again after a reload while the slot is DONE (section 7 #39).
 *   the rare       Ragglesnout rolls once at the first Update (30% present, section 7 #17 A), saved; absent: his spawn
 *                  despawns at create and the watch keeps him down. Only a real kill (D5's JustDied, never a
 *                  despawn) sets DATA_RAGGLESNOUT_KILLED (saved); a GM respawn (GmRare present) and GmReset clear it.
 *   the end NPC    Q's 301997, summoned at slot 3 DONE and by the watch while it is DONE, both difficulties (ruling
 *                  33, section 7 #41 A), then told kActionEndNpcArrive. Guarded on its template until Q lands it.
 *   the hard mode  The Long Cold: the Coldbringer's Phylactery (D6H's GO script; human users only) sets
 *                  DATA_LONG_COLD_ARMED while PhylacteryOpen (heroic, Amnennar neither fighting nor DONE); the
 *                  instance keeps the Phylactery unselectable otherwise, decides at Amnennar's pull that the pull is
 *                  the hard mode, lights the loot bit then (never in JustDied) and spends the flag at his DONE. A wipe
 *                  keeps the flag.
 *   save           "R F D R" + the 5 states + 6 extras (the gong, the fires, the rare roll, the rare killed, the flag,
 *                  the Phylactery used). A stock "RFD <gong> <fires>" save loads its two values with every boss slot
 *                  fresh; slots the lockout's completed-encounter mask marks are seeded DONE (a fresh or legacy load).
 *
 * Every event restarts at the first Update (Settle) and the 2 s watch (RB-2). Log lines: "razorfen-downs-build
 * instance <what> ...", "razorfen-downs-build gong ...", "razorfen-downs-build ragglesnout ..." and
 * "razorfen-downs-build longcold ...".
 */

#include "Creature.h"
#include "CreatureAI.h"
#include "DungeonKit.h"
#include "EventMap.h"
#include "GameObject.h"
#include "InstanceMapScript.h"
#include "InstanceScript.h"
#include "Log.h"
#include "Map.h"
#include "ObjectMgr.h"
#include "RazorfenDownsRework.h"
#include "RazorfenDownsShared.h"
#include "ScriptedCreature.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include <cmath>
#include <set>
#include <string>
#include <vector>

using namespace RazorfenDownsRework;

static_assert(DungeonKit::State::NotStarted == NOT_STARTED && DungeonKit::State::InProgress == IN_PROGRESS
    && DungeonKit::State::Fail == FAIL && DungeonKit::State::Done == DONE
    && DungeonKit::State::Special == SPECIAL && DungeonKit::State::ToBeDecided == TO_BE_DECIDED,
    "DungeonKitState.h mirrors InstanceScript.h's EncounterState");
static_assert(kMapRazorfenDowns == MAP_RAZORFEN_DOWNS, "map 129");

namespace
{
    char constexpr kLog[] = "module.dungeonbosses";

    // The spawned units the instance names (never summoned: cpp-scripts.md, the ObjectData pitfall). Tuten'kash and
    // Plaguemaw are summons: tracked by guid below.
    ObjectData const creatureData[] =
    {
        { NPC_MORDRESH,     kGuidBossBase + SLOT_MORDRESH   },
        { NPC_GLUTTON,      kGuidBossBase + SLOT_GLUTTON    },
        { NPC_AMNENNAR,     kGuidBossBase + SLOT_AMNENNAR   },
        { NPC_RAGGLESNOUT,  kGuidRagglesnout                },
        { NPC_BELNISTRASZ,  kGuidBelnistrasz                },
        { 0,                0                               }
    };

    enum RfdInstanceEvents
    {
        EVENT_WATCH = 1,    // every kWatchMs: the rare's hold, the brazier, the end NPC, the Phylactery's flag
    };

    uint32 constexpr kWatchMs = 2000;
}

class instance_razorfen_downs_rework : public InstanceMapScript
{
public:
    instance_razorfen_downs_rework() : InstanceMapScript(kInstanceScriptName, MAP_RAZORFEN_DOWNS) { }

    struct instance_razorfen_downs_rework_InstanceMapScript : public InstanceScript
    {
        explicit instance_razorfen_downs_rework_InstanceMapScript(Map* map) : InstanceScript(map)
        {
            SetHeaders(kSaveHeader);
            SetBossNumber(kBossCount);
            LoadObjectData(creatureData, nullptr);
            // RB-63: the DB bosses stay down on the dynamic respawn path while their slot is DONE, from the first
            // respawn pass of a reloaded map.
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
                case NPC_TUTENKASH:
                    if (!creature->IsSummon())
                        break;
                    _tutenkash = creature->GetGUID();
                    // The one ring (section 7 #15 A): his summon marks the gong rung.
                    if (_gong == kGongNotRung)
                        SetGong(kGongRung, "summon");
                    break;
                case NPC_PLAGUEMAW:
                    if (creature->IsSummon())
                        _plaguemaw = creature->GetGUID();
                    break;
                case NPC_RAGGLESNOUT:
                    // Section 7 #17 A: rolled once per instance and saved, so a restart never rerolls him. The watch
                    // is the backstop (a respawn after the despawn).
                    if (RareHidden(RollRare()))
                    {
                        DungeonKit::LogMechanic(kLogDungeon, kRagglesnoutKey, "roll", "absent (despawned at create)");
                        creature->DespawnOrUnsummon(Milliseconds(kRareDespawnDelayMs));
                    }
                    break;
                case NPC_AMNENNAR:
                    ApplyLongColdLoot(creature);    // a fresh body starts unlit
                    break;
                case NPC_END_NPC:
                    if (creature->IsSummon())
                        _endNpc = creature->GetGUID();
                    break;
                default:
                    break;
            }
        }

        void OnGameObjectCreate(GameObject* go) override
        {
            InstanceScript::OnGameObjectCreate(go);

            switch (go->GetEntry())
            {
                case GO_IDOL_OVEN_FIRE:
                case GO_IDOL_CUP_FIRE:
                case GO_IDOL_MOUTH_FIRE:
                    // The stock rule: the fires are gone once the event is done (Delete saves no respawn, so each
                    // load deletes them again).
                    if (_fires == DONE)
                        go->Delete();
                    else
                        _fireGos.insert(go->GetGUID());
                    break;
                case GO_GONG:
                    _gongGo = go->GetGUID();
                    ShowGong(go);
                    break;
                case GO_BELNISTRASZS_BRAZIER:
                    _brazier = go->GetGUID();
                    break;
                case GO_COLDBRINGERS_PHYLACTERY:
                    _phylacteryGo = go->GetGUID();
                    RefreshPhylactery(go);
                    break;
                default:
                    break;
            }
        }

        void OnGameObjectRemove(GameObject* go) override
        {
            InstanceScript::OnGameObjectRemove(go);
            if (IsIdolFire(go->GetEntry()))
                _fireGos.erase(go->GetGUID());
        }

        // ------------------------------------------------------------------------------------------------------------
        // Boss states
        // ------------------------------------------------------------------------------------------------------------
        bool SetBossState(uint32 id, EncounterState state) override
        {
            uint32 const before = id < kBossCount ? Slot(id) : uint32(TO_BE_DECIDED);
            // RB-63: a DONE slot stays DONE (BossAI::_Reset writes NOT_STARTED on every reset); only the GM's
            // `.dbtest rfd slot` reopens it. Load and Settle go through the base.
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

            switch (id)
            {
                case SLOT_TUTENKASH:
                    if (state == DONE && _gong != kGongDone)
                        SetGong(kGongDone, "tutenkash");
                    break;
                case SLOT_AMNENNAR:
                    OnAmnennarState(before, uint32(state));
                    break;
                case SLOT_IDOL:
                    DungeonKit::LogMechanic(kLogDungeon, kBossKeys[SLOT_IDOL], "state", Acore::StringFormat(
                        "{} -> {}", before, uint32(state)));
                    if (state == DONE)
                    {
                        SetFires("idol");
                        RefreshBrazier("idol");
                    }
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
                case DATA_GONG:
                {
                    std::optional<uint32> const next = GongWrite(_gong, data, Slot(SLOT_TUTENKASH),
                        Alive(Get(_tutenkash)));
                    if (!next)
                    {
                        DungeonKit::LogMechanic(kLogDungeon, "gong", "refused", Acore::StringFormat(
                            "phase={} wanted={} tutenkash={}", _gong, data, Slot(SLOT_TUTENKASH)));
                        return;
                    }
                    SetGong(*next, "data");
                    return;
                }
                case DATA_FIRES:
                    SetFires("data");
                    return;
                case DATA_LONG_COLD_ARMED:
                    SetLongColdFromPhylactery(data);
                    return;
                case DATA_RAGGLESNOUT_ROLL:
                    if (_rareRoll == DungeonKit::Roll::Unrolled
                        && (data == DungeonKit::Roll::Present || data == DungeonKit::Roll::Absent))
                    {
                        _rareRoll = data;
                        DungeonKit::LogMechanic(kLogDungeon, kRagglesnoutKey, "roll", data == DungeonKit::Roll::Present
                            ? "present" : "absent");
                        SaveToDB();
                    }
                    return;
                case DATA_RAGGLESNOUT_KILLED:
                    // R-1-FW M1: only D5's JustDied (a real kill) sets it. No OnUnitDeath setter: a forced despawn
                    // (the absent roll, the watch, his Reset, GmRare(Absent)) runs OnUnitDeath too.
                    if (data && !_rareKilled)
                    {
                        _rareKilled = 1;
                        DungeonKit::LogMechanic(kLogDungeon, kRagglesnoutKey, "killed", "flag set");
                        SaveToDB();
                    }
                    return;
                case DATA_GM_SLOT:
                {
                    uint32 const slot = data >> 8;
                    uint32 const state = data & 0xFF;
                    if (slot >= kBossCount || state >= TO_BE_DECIDED)
                        return;

                    _gmSlotWrite = true;
                    SetBossState(slot, EncounterState(state));
                    _gmSlotWrite = false;
                    DungeonKit::LogMechanic(kLogDungeon, "instance", "gm-slot", Acore::StringFormat("slot={} state={}",
                        slot, state));
                    return;
                }
                case DATA_GM_LONG_COLD:
                    if (!GmLongColdAllowed(Heroic(), Slot(SLOT_AMNENNAR), data))
                        return;

                    _longColdArmed = data ? 1 : 0;
                    DungeonKit::LogMechanic(kLogDungeon, kLongColdKey, "flag", Acore::StringFormat("{} (gm)",
                        _longColdArmed));
                    SaveToDB();
                    return;
                case DATA_GM_RARE:
                    GmRare(data);
                    return;
                case DATA_GM_RESET:
                    if (data)
                        GmReset();
                    return;
                case DATA_GM_SPAWN_RAGGLESNOUT:
                    if (data)
                        GmRare(DungeonKit::Roll::Present);
                    return;
                case DATA_GM_GONG:
                    SetGong(kGongNotRung, "gm");
                    return;
                case DATA_GM_FIRES:
                    if (data)
                        SetFires("gm");
                    else
                    {
                        _fires = NOT_STARTED;
                        DungeonKit::LogMechanic(kLogDungeon, "instance", "fires", "cleared (gm; back on the next "
                            "load)");
                        SaveToDB();
                    }
                    return;
                default:
                    return;
            }
        }

        uint32 GetData(uint32 type) const override
        {
            switch (type)
            {
                case DATA_GONG:
                    return _gong;
                case DATA_FIRES:
                    return _fires;
                case DATA_LONG_COLD_ARMED:
                    return _longColdArmed;
                case DATA_RAGGLESNOUT_ROLL:
                    return _rareRoll;
                case DATA_IDOL_STATE:
                    return Slot(SLOT_IDOL);
                case DATA_PHYLACTERY_USED:
                    return _phylacteryUsed;
                case DATA_LONG_COLD_PULL:
                    return _longColdPull ? 1 : 0;
                case DATA_PHYLACTERY_OPEN:
                    return PhylacteryOpen(Heroic(), Slot(SLOT_AMNENNAR)) ? 1 : 0;
                case DATA_RAGGLESNOUT_KILLED:
                    return _rareKilled;
                default:
                    return 0;
            }
        }

        ObjectGuid GetGuidData(uint32 type) const override
        {
            switch (type)
            {
                case kGuidTutenkash:
                    return _tutenkash;
                case kGuidPlaguemaw:
                    return _plaguemaw;
                case kGuidBrazier:
                    return _brazier;
                case kGuidGong:
                    return _gongGo;
                case kGuidPhylactery:
                    return _phylacteryGo;
                case kGuidEndNpc:
                    return _endNpc;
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
            RfdSave save;
            for (uint32 i = 0; i < kBossCount; ++i)
                save.states[i] = Slot(i);
            save.gong = _gong;
            save.fires = _fires;
            save.rareRoll = _rareRoll;
            save.rareKilled = _rareKilled;
            save.longColdArmed = _longColdArmed;
            save.phylacteryUsed = _phylacteryUsed;
            return FormatRfdSave(save);
        }

        // Reads this script's "R F D R" string or the stock "RFD" one. Load runs before the map's objects are created;
        // an empty save never gets here (InstanceMap::CreateInstanceScript). An unknown string is ignored: Settle logs
        // the fresh start.
        void Load(char const* in) override
        {
            if (!in || !*in)
                return;

            RfdSave save;
            if (!ParseRfdSave(in, save, Heroic()))
            {
                _ignoredSave = in;
                return;
            }
            _loaded = !save.legacy;
            _legacyLoaded = save.legacy;
            _gong = save.gong;
            _fires = save.fires;
            _rareRoll = save.rareRoll;
            _rareKilled = save.rareKilled;
            _longColdArmed = save.longColdArmed;
            _phylacteryUsed = save.phylacteryUsed;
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

        bool Heroic() const
        {
            return instance->IsHeroic();
        }

        Creature* Get(ObjectGuid guid) const
        {
            return guid ? instance->GetCreature(guid) : nullptr;
        }

        static bool Alive(Creature const* c)
        {
            return c && c->IsInWorld() && c->IsAlive();
        }

        GameObject* Go(ObjectGuid guid) const
        {
            return guid ? instance->GetGameObject(guid) : nullptr;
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

        // A summon of the instance, guarded on its template (Q owns the end NPC: until it lands, one error per load).
        Creature* SummonUnit(uint32 entry, Position const& at, char const* what)
        {
            if (!sObjectMgr->GetCreatureTemplate(entry))
            {
                if (_missingLogged.insert(entry).second)
                    LOG_ERROR(kLog, "{} instance: {} {} has no creature_template; not summoned", kLogDungeon, what,
                        entry);
                return nullptr;
            }
            TempSummon* summon = instance->SummonCreature(entry, at);
            if (!summon)
                LOG_ERROR(kLog, "{} instance: summon of {} {} at ({:.1f}, {:.1f}, {:.1f}) failed", kLogDungeon, what,
                    entry, at.GetPositionX(), at.GetPositionY(), at.GetPositionZ());
            return summon;
        }

        // The first Update (Load, if any, ran before it): every slot still TO_BE_DECIDED becomes NOT_STARTED (or DONE
        // from the completed-encounter mask on a fresh or legacy load) through the base's loading branch, so the first
        // live write saves and runs the switch. The rare rolls here. Every event restarts here (RB-2).
        void Settle()
        {
            _settled = true;
            BossStates states{};
            for (uint32 i = 0; i < kBossCount; ++i)
                states[i] = SettledSlotState(uint32(GetBossState(i)));
            uint32 const seeded = _loaded ? 0 : SeedFromCompletedMask(states, GetCompletedEncounterMask());
            for (uint32 i = 0; i < kBossCount; ++i)
                if (uint32(GetBossState(i)) != states[i])
                    InstanceScript::SetBossState(i, EncounterState(states[i]));
            if (states[SLOT_TUTENKASH] == DONE)
                _gong = kGongDone;
            if (states[SLOT_IDOL] == DONE)
                _fires = DONE;
            RollRare();
            events.ScheduleEvent(EVENT_WATCH, Milliseconds(kWatchMs));
            DungeonKit::LogMechanic(kLogDungeon, "instance", "settle", Acore::StringFormat(
                "fresh={} legacy={} ignored-save='{}' seeded=0x{:02X} gong={} fires={} rare={} rare-killed={} "
                "longcold={} phylactery-used={} heroic={}", (_loaded || _legacyLoaded) ? 0 : 1, _legacyLoaded ? 1 : 0,
                _ignoredSave, seeded, _gong, _fires, _rareRoll, _rareKilled, _longColdArmed, _phylacteryUsed,
                Heroic() ? 1 : 0));
            if (GameObject* gong = Go(_gongGo))
                ShowGong(gong);
            if (seeded || _legacyLoaded)
                SaveToDB();
        }

        void Watch()
        {
            HoldRareAbsent();
            RefreshBrazier("watch");
            RefreshEndNpc("watch");
            RefreshPhylactery();
        }

        // ------------------------------------------------------------------------------------------------------------
        // The gong (section 7 #15 A)
        // ------------------------------------------------------------------------------------------------------------
        void ShowGong(GameObject* gong)
        {
            bool const flagged = gong->HasGameObjectFlag(GO_FLAG_NOT_SELECTABLE);
            if (GongSelectable(_gong) && flagged)
                gong->RemoveGameObjectFlag(GO_FLAG_NOT_SELECTABLE);
            else if (!GongSelectable(_gong) && !flagged)
                gong->SetGameObjectFlag(GO_FLAG_NOT_SELECTABLE);
        }

        void SetGong(uint32 phase, char const* why)
        {
            uint32 const before = _gong;
            _gong = phase;
            if (GameObject* gong = Go(_gongGo))
                ShowGong(gong);
            DungeonKit::LogMechanic(kLogDungeon, "gong", "phase", Acore::StringFormat("{} -> {} ({})", before, phase,
                why));
            SaveToDB();
        }

        // ------------------------------------------------------------------------------------------------------------
        // The idol fires and the brazier (sections 3.2, 7 #16 A, #39)
        // ------------------------------------------------------------------------------------------------------------
        void SetFires(char const* why)
        {
            if (_fires == DONE)
                return;

            _fires = DONE;
            std::vector<ObjectGuid> const fires(_fireGos.begin(), _fireGos.end());
            _fireGos.clear();
            for (ObjectGuid const& guid : fires)
                if (GameObject* fire = Go(guid))
                    fire->Delete();
            DungeonKit::LogMechanic(kLogDungeon, "instance", "fires-done", why);
            SaveToDB();
        }

        void RefreshBrazier(char const* why)
        {
            GameObject* brazier = Go(_brazier);
            bool const present = brazier && brazier->IsInWorld();
            if (!BrazierDue(Slot(SLOT_IDOL), present, GridLoadedAt(kBrazierSpot)))
                return;

            // respawnTime 0: no despawn timer (the quest ender stays for the lockout's map life; section 7 #39).
            Position const at = FloorPosition(kBrazierSpot);
            GameObject* summoned = instance->SummonGameObject(GO_BELNISTRASZS_BRAZIER, at, kBrazierRotation[0],
                kBrazierRotation[1], kBrazierRotation[2], kBrazierRotation[3], 0);
            if (!summoned)
                return;

            _brazier = summoned->GetGUID();
            DungeonKit::LogMechanic(kLogDungeon, "instance", "brazier", why);
        }

        // ------------------------------------------------------------------------------------------------------------
        // The rare (section 7 #17 A)
        // ------------------------------------------------------------------------------------------------------------
        uint32 RollRare()
        {
            return DungeonKit::RollOnce(this, DATA_RAGGLESNOUT_ROLL, kRarePresentPct);
        }

        // The backstop of his own Reset: an absent roll never leaves a living rare standing out of combat.
        void HoldRareAbsent()
        {
            Creature* rare = GetCreature(kGuidRagglesnout);
            if (!rare || !rare->IsInWorld() || !RareDespawnNow(_rareRoll, rare->IsAlive(), rare->IsInCombat()))
                return;

            DungeonKit::LogMechanic(kLogDungeon, kRagglesnoutKey, "roll", "absent (despawned by the watch)");
            rare->DespawnOrUnsummon();
        }

        void GmRare(uint32 roll)
        {
            if (roll != DungeonKit::Roll::Present && roll != DungeonKit::Roll::Absent)
                return;

            _rareRoll = roll;
            // R-1-FW M1 (user #43 A): a GM respawn is a living rare, so the killed flag clears with it (otherwise only
            // GmReset clears it).
            if (roll == DungeonKit::Roll::Present)
                _rareKilled = 0;
            DungeonKit::LogMechanic(kLogDungeon, kRagglesnoutKey, "roll", Acore::StringFormat("{} (gm)",
                roll == DungeonKit::Roll::Present ? "present" : "absent"));
            SaveToDB();
            Creature* rare = GetCreature(kGuidRagglesnout);
            if (roll == DungeonKit::Roll::Absent)
            {
                if (rare && rare->IsAlive() && !rare->IsInCombat())
                    rare->DespawnOrUnsummon(Milliseconds(kRareDespawnDelayMs));
                return;
            }
            if (Alive(rare))
                return;

            instance->ForceCreatureRespawn(kRagglesnoutSpawnGuid);      // RB-20
            DungeonKit::LogMechanic(kLogDungeon, kRagglesnoutKey, "spawn", "gm");
        }

        // ------------------------------------------------------------------------------------------------------------
        // The end NPC (Q; ruling 33, section 7 #41 A)
        // ------------------------------------------------------------------------------------------------------------
        void RefreshEndNpc(char const* why)
        {
            bool const present = Alive(Get(_endNpc));
            if (!EndNpcDue(Slot(SLOT_AMNENNAR), present, GridLoadedAt(kEndNpcSpot)))
                return;

            Creature* npc = SummonUnit(NPC_END_NPC, FloorPosition(kEndNpcSpot), "end NPC");
            if (!npc)
                return;

            _endNpc = npc->GetGUID();
            if (npc->IsAIEnabled)
                npc->AI()->DoAction(kActionEndNpcArrive);     // W32: the quest ender mark now, not at a poll
            DungeonKit::LogMechanic(kLogDungeon, "instance", "end-npc", why);
        }

        // ------------------------------------------------------------------------------------------------------------
        // The hard mode: The Long Cold and the Coldbringer's Phylactery
        // ------------------------------------------------------------------------------------------------------------
        // The Phylactery's GO script (D6H) refused bots, players in combat and a hostile near a landing; this is the
        // instance's half.
        void SetLongColdFromPhylactery(uint32 data)
        {
            uint32 const wanted = data ? 1 : 0;
            if (!LongColdArmAllowed(Heroic(), Slot(SLOT_AMNENNAR), _longColdArmed, wanted))
            {
                DungeonKit::LogMechanic(kLogDungeon, kLongColdKey, "arm-refused", Acore::StringFormat(
                    "wanted={} heroic={} flag={} amnennar={}", wanted, Heroic() ? 1 : 0, _longColdArmed,
                    Slot(SLOT_AMNENNAR)));
                return;
            }
            _longColdArmed = wanted;
            if (wanted)
                _phylacteryUsed = 1;
            DungeonKit::LogMechanic(kLogDungeon, kLongColdKey, wanted ? "armed" : "undone", "phylactery");
            SaveToDB();
        }

        // Selectable only while the Phylactery is open (heroic, Amnennar neither fighting nor DONE).
        void RefreshPhylactery(GameObject* phylactery = nullptr)
        {
            if (!phylactery)
                phylactery = Go(_phylacteryGo);
            if (!phylactery)
                return;

            bool const open = PhylacteryOpen(Heroic(), Slot(SLOT_AMNENNAR));
            bool const flagged = phylactery->HasGameObjectFlag(GO_FLAG_NOT_SELECTABLE);
            if (open && flagged)
                phylactery->RemoveGameObjectFlag(GO_FLAG_NOT_SELECTABLE);
            else if (!open && !flagged)
                phylactery->SetGameObjectFlag(GO_FLAG_NOT_SELECTABLE);
        }

        void ApplyLongColdLoot(Creature* amnennar = nullptr)
        {
            if (!amnennar)
                amnennar = GetCreature(kGuidBossBase + SLOT_AMNENNAR);
            if (amnennar && amnennar->IsAlive())
                DungeonKit::SetHardModeLoot(amnennar, LongColdLootLit(_longColdPull, Slot(SLOT_AMNENNAR)));
        }

        void OnAmnennarState(uint32 before, uint32 state)
        {
            switch (state)
            {
                case IN_PROGRESS:
                    _longColdPull = LongColdPull(Heroic(), _longColdArmed);
                    ApplyLongColdLoot();
                    RefreshPhylactery();
                    DungeonKit::LogMechanic(kLogDungeon, kLongColdKey, "pull", Acore::StringFormat(
                        "armed={} flag={} heroic={}", _longColdPull ? 1 : 0, _longColdArmed, Heroic() ? 1 : 0));
                    break;
                case DONE:
                    _longColdArmed = 0;     // spent: slot 3 DONE ends every arming
                    RefreshPhylactery();
                    RefreshEndNpc("kill");
                    SaveToDB();
                    break;
                default:
                    // A wipe (NOT_STARTED / FAIL from IN_PROGRESS): the flag holds; his reset body is unlit until the
                    // next pull decides again.
                    if (before == IN_PROGRESS)
                    {
                        _longColdPull = false;
                        ApplyLongColdLoot();
                        RefreshPhylactery();
                    }
                    break;
            }
        }

        // ------------------------------------------------------------------------------------------------------------
        // GM (`.dbtest rfd`)
        // ------------------------------------------------------------------------------------------------------------
        void GmReset()
        {
            _longColdArmed = 0;
            _phylacteryUsed = 0;
            _longColdPull = false;
            _rareKilled = 0;
            _fires = NOT_STARTED;       // the fire objects come back on the next load
            SetGong(kGongNotRung, "gm reset");
            if (GameObject* brazier = Go(_brazier))
                brazier->Delete();
            _brazier.Clear();
            if (Creature* npc = Get(_endNpc))
                npc->DespawnOrUnsummon();
            _endNpc.Clear();
            for (uint32 id = 0; id < kBossCount; ++id)
                if (Slot(id) != NOT_STARTED)
                    InstanceScript::SetBossState(id, NOT_STARTED);
            ApplyLongColdLoot();
            RefreshPhylactery();
            for (BossSpawn const& spawn : kBossSpawns)
                instance->ForceCreatureRespawn(spawn.guid);     // RB-20: a dead stock boss comes back
            if (_rareRoll == DungeonKit::Roll::Present)
                instance->ForceCreatureRespawn(kRagglesnoutSpawnGuid);
            DungeonKit::LogMechanic(kLogDungeon, "instance", "reset", "gm");
            SaveToDB();
        }

        EventMap events;
        bool _settled = false;
        bool _loaded = false;           // a "RFDR" save was read
        bool _legacyLoaded = false;     // a stock "RFD" save was read
        bool _gmSlotWrite = false;
        std::string _ignoredSave;
        std::set<uint32> _missingLogged;
        // Saved run data
        uint32 _gong = kGongNotRung;
        uint32 _fires = NOT_STARTED;
        uint32 _rareRoll = DungeonKit::Roll::Unrolled;
        uint32 _rareKilled = 0;
        uint32 _longColdArmed = 0;
        uint32 _phylacteryUsed = 0;
        // This map's life
        bool _longColdPull = false;
        ObjectGuid _tutenkash;
        ObjectGuid _plaguemaw;
        ObjectGuid _endNpc;
        ObjectGuid _gongGo;
        ObjectGuid _brazier;
        ObjectGuid _phylacteryGo;
        std::set<ObjectGuid> _fireGos;
    };

    InstanceScript* GetInstanceScript(InstanceMap* map) const override
    {
        return new instance_razorfen_downs_rework_InstanceMapScript(map);
    }
};

void AddSC_instance_razorfen_downs_rework()
{
    new instance_razorfen_downs_rework();
}
