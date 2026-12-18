/*
 * mod-dungeon-bosses, Maraudon (map 349): the rework instance (WP-S0; handoff section 3.2). It is registered under the
 * stock name "instance_maraudon": modules load after the core scripts, so this replaces the stock script and
 * instance_template 349 is untouched (the stock file stays as it is, section 7 #1 A). The pure rules are
 * MaraudonRework.h.
 *
 * Mirrored stock code (AGENTS.md credit rule): the stock instance (src/server/scripts/Kalimdor/Maraudon/
 * instance_maraudon.cpp and maraudon.h; Yehonal, Kargatum, Kitzunu, Skjalf, Francesco Borzi, UltraNix,
 * Winfidonarleyan, Benjamin Jackson, Nefertumm) is carried by hand, not copied: the Corruption Spewer 178570 opened
 * once Noxxion is DONE, and its save "M A <Noxxion's data>" (read here as a legacy string). Its data id 0
 * (TYPE_NOXXION) had one writer, Noxxion's SmartAI, whose rows the S0 rev deletes; Noxxion's slot replaces it. The
 * stock SmartAI end summons (Celebras 12225 id 4: Celebras the Redeemed 13716; Theradras 12201 id 4: Zaetar's Spirit
 * 12238) are inert once those bosses are C++, so the instance carries them at the stock points.
 *
 *   slots          8 in DungeonEncounter bit order (Meshlok has none, section 7 #13 A). DONE stays DONE (RB-63):
 *                  only the GM's `.dbtest mara slot` reopens one. The eight DB bosses stay down while their slot is
 *                  DONE. Three Finder sections (ruling 1): no rule here reads one section's state for another (rule
 *                  125).
 *   the Spewer     opened at Noxxion's DONE (a live kill; the stock rule only ran on create) and on create while DONE.
 *   the rare       Meshlok rolls once at the first Update (15% present, rule 128), saved; absent: his spawn despawns
 *                  at create and the watch keeps him down. Only a real kill (D4's JustDied, never a despawn) sets
 *                  DATA_MESHLOK_KILLED (saved); a GM respawn (GmRare present) and GmReset clear it.
 *   end summons    Celebras the Redeemed at Celebras's DONE, Zaetar's Spirit at Theradras's DONE, both difficulties;
 *                  Q's Orange end dryad 302112 at Razorlash's DONE on normal only (rule 142), at his death point (after
 *                  a reload: the floor of his spawn), then told kActionEndNpcArrive; guarded on its template until Q
 *                  lands it. The watch summons each again after a reload while its slot is DONE.
 *   the hard mode  Mother of the Centaur (section 3.7, rule 127): Zaetar's Bound Spirit (D9H, human users only)
 *                  sends SetGuidData(DATA_HARD_MODE_ARM, player); the instance re-checks HardModeArmCheck (heroic, a
 *                  human, an Amulet of Union, Theradras neither fighting nor DONE, not armed), records the shower and
 *                  saves. At her pull (slot 7 IN_PROGRESS) the pull is the hard mode when armed on heroic, and the loot
 *                  bit is lit then (never in JustDied). A wipe keeps the flag. At her DONE after a hard mode pull one
 *                  Amulet of Union is taken on the next Update (RB-64: the shower's, else the first other player in
 *                  the map holding one, else none, logged), and the flag clears.
 *   save           "M A R" + the 8 states + 4 extras (the rare roll, the rare killed, the flag, the shower's guid
 *                  counter). A stock "M A <n>" save loads Noxxion's DONE with every other slot fresh; slots the
 *                  lockout's completed-encounter mask marks are seeded DONE (a fresh or legacy load).
 *
 * Every event restarts at the first Update (Settle) and the 2 s watch (RB-2). Log lines: "maraudon-build instance
 * <what> ...", "maraudon-build meshlok ..." and "maraudon-build mother ...".
 */

#include "Creature.h"
#include "CreatureAI.h"
#include "DungeonKit.h"
#include "EventMap.h"
#include "GameObject.h"
#include "InstanceMapScript.h"
#include "InstanceScript.h"
#include "Log.h"
#include "MaraudonRework.h"
#include "MaraudonShared.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "ObjectMgr.h"
#include "Player.h"
#include "ScriptedCreature.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include <cmath>
#include <optional>
#include <set>
#include <string>
#include <vector>

using namespace MaraudonRework;

static_assert(DungeonKit::State::NotStarted == NOT_STARTED && DungeonKit::State::InProgress == IN_PROGRESS
    && DungeonKit::State::Fail == FAIL && DungeonKit::State::Done == DONE
    && DungeonKit::State::Special == SPECIAL && DungeonKit::State::ToBeDecided == TO_BE_DECIDED,
    "DungeonKitState.h mirrors InstanceScript.h's EncounterState");
static_assert(kMapMaraudon == MAP_MARAUDON, "map 349");

namespace
{
    char constexpr kLog[] = "module.dungeonbosses";

    // The spawned units the instance names (never summoned: cpp-scripts.md, the ObjectData pitfall). The end summons
    // are tracked by guid below.
    ObjectData const creatureData[] =
    {
        { NPC_NOXXION,      kGuidBossBase + SLOT_NOXXION    },
        { NPC_RAZORLASH,    kGuidBossBase + SLOT_RAZORLASH  },
        { NPC_VYLETONGUE,   kGuidBossBase + SLOT_VYLETONGUE },
        { NPC_CELEBRAS,     kGuidBossBase + SLOT_CELEBRAS   },
        { NPC_LANDSLIDE,    kGuidBossBase + SLOT_LANDSLIDE  },
        { NPC_GIZLOCK,      kGuidBossBase + SLOT_GIZLOCK    },
        { NPC_ROTGRIP,      kGuidBossBase + SLOT_ROTGRIP    },
        { NPC_THERADRAS,    kGuidBossBase + SLOT_THERADRAS  },
        { NPC_MESHLOK,      kGuidMeshlok                    },
        { 0,                0                               }
    };

    ObjectData const gameObjectData[] =
    {
        { GO_CORRUPTION_SPEWER, kGuidSpewer },
        { 0,                    0           }
    };

    enum MaraInstanceEvents
    {
        EVENT_WATCH = 1,        // every kWatchMs: the rare's hold, the end summons
        EVENT_TAKE_AMULET,      // the Update after a hard mode kill (RB-64)
    };

    uint32 constexpr kWatchMs = 2000;
}

class instance_maraudon_rework : public InstanceMapScript
{
public:
    instance_maraudon_rework() : InstanceMapScript(kInstanceScriptName, MAP_MARAUDON) { }

    struct instance_maraudon_rework_InstanceMapScript : public InstanceScript
    {
        explicit instance_maraudon_rework_InstanceMapScript(Map* map) : InstanceScript(map)
        {
            SetHeaders(kSaveHeader);
            SetBossNumber(kBossCount);
            LoadObjectData(creatureData, gameObjectData);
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
                case NPC_MESHLOK:
                    // Rule 128: rolled once per instance and saved, so a restart never rerolls him. The watch is the
                    // backstop (a respawn after the despawn).
                    if (MeshlokHidden(RollMeshlok()))
                    {
                        DungeonKit::LogMechanic(kLogDungeon, kMeshlokKey, "roll", "absent (despawned at create)");
                        creature->DespawnOrUnsummon(Milliseconds(kRareDespawnDelayMs));
                    }
                    break;
                case NPC_THERADRAS:
                    ApplyHardModeLoot(creature);    // a fresh body starts unlit
                    break;
                case NPC_CELEBRAS_REDEEMED:
                    if (creature->IsSummon())
                        _celebrasRedeemed = creature->GetGUID();
                    break;
                case NPC_ZAETARS_SPIRIT:
                    if (creature->IsSummon())
                        _zaetarsSpirit = creature->GetGUID();
                    break;
                case NPC_ORANGE_END_DRYAD:
                    if (creature->IsSummon())
                        _orangeEndDryad = creature->GetGUID();
                    break;
                default:
                    break;
            }
        }

        void OnUnitDeath(Unit* unit) override
        {
            InstanceScript::OnUnitDeath(unit);
            if (!unit || !unit->IsCreature())
                return;

            // R-1-FW M1: no Meshlok case. A forced despawn of a living unit (the absent roll, the watch, his Reset,
            // GmRare(Absent)) runs OnUnitDeath too, so his killed flag comes only from D4's JustDied (SetData).
            switch (unit->GetEntry())
            {
                case NPC_RAZORLASH:
                    // The Orange end dryad stands where he fell (rule 142); the slot's DONE follows this call.
                    _razorlashFell = Position(unit->GetPositionX(), unit->GetPositionY(), unit->GetPositionZ(),
                        unit->GetOrientation());
                    break;
                default:
                    break;
            }
        }

        void OnGameObjectCreate(GameObject* go) override
        {
            InstanceScript::OnGameObjectCreate(go);
            if (go->GetEntry() == GO_CORRUPTION_SPEWER)
                RefreshSpewer(go, "create");
        }

        // ------------------------------------------------------------------------------------------------------------
        // Boss states
        // ------------------------------------------------------------------------------------------------------------
        bool SetBossState(uint32 id, EncounterState state) override
        {
            uint32 const before = id < kBossCount ? Slot(id) : uint32(TO_BE_DECIDED);
            // RB-63: a DONE slot stays DONE (BossAI::_Reset writes NOT_STARTED on every reset); only the GM's
            // `.dbtest mara slot` reopens it. Load and Settle go through the base.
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
                case SLOT_NOXXION:
                    if (state == DONE)
                        RefreshSpewer(nullptr, "kill");
                    break;
                case SLOT_RAZORLASH:
                    if (state == DONE)
                    {
                        // OnUnitDeath recorded where he fell; his body is the fallback (an unusual kill path).
                        if (!_razorlashFell)
                            if (Creature* body = GetCreature(kGuidBossBase + SLOT_RAZORLASH))
                                _razorlashFell = Position(body->GetPositionX(), body->GetPositionY(),
                                    body->GetPositionZ(), body->GetOrientation());
                        RefreshOrangeEndDryad("kill");
                    }
                    break;
                case SLOT_CELEBRAS:
                    if (state == DONE)
                        RefreshCelebrasRedeemed("kill");
                    break;
                case SLOT_THERADRAS:
                    OnTheradrasState(before, uint32(state));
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
                case DATA_MESHLOK_ROLL:
                    if (_meshlokRoll == DungeonKit::Roll::Unrolled
                        && (data == DungeonKit::Roll::Present || data == DungeonKit::Roll::Absent))
                    {
                        _meshlokRoll = data;
                        DungeonKit::LogMechanic(kLogDungeon, kMeshlokKey, "roll", data == DungeonKit::Roll::Present
                            ? "present" : "absent");
                        SaveToDB();
                    }
                    return;
                case DATA_MESHLOK_KILLED:
                    // R-1-FW M1: only D4's JustDied (a real kill) sets it.
                    if (data && !_meshlokKilled)
                    {
                        _meshlokKilled = 1;
                        DungeonKit::LogMechanic(kLogDungeon, kMeshlokKey, "killed", "flag set");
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
                case DATA_GM_HARD_MODE:
                    if (!GmHardModeAllowed(Heroic(), Slot(SLOT_THERADRAS), data))
                        return;

                    _hardModeArmed = data ? 1 : 0;
                    _shower.Clear();        // the GM's arming has no shower
                    DungeonKit::LogMechanic(kLogDungeon, kHardModeKey, "flag", Acore::StringFormat("{} (gm)",
                        _hardModeArmed));
                    SaveToDB();
                    return;
                case DATA_GM_RARE:
                    GmRare(data);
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
            switch (type)
            {
                case DATA_MESHLOK_ROLL:
                    return _meshlokRoll;
                case DATA_MESHLOK_KILLED:
                    return _meshlokKilled;
                case DATA_HARD_MODE_ARMED:
                    return _hardModeArmed;
                case DATA_HARD_MODE_PULL:
                    return _hardModePull ? 1 : 0;
                case DATA_HARD_MODE_OPEN:
                    return HardModeOpen(Heroic(), Slot(SLOT_THERADRAS), _hardModeArmed) ? 1 : 0;
                case DATA_SPEWER_OPEN:
                    return SpewerOpen(Slot(SLOT_NOXXION)) ? 1 : 0;
                default:
                    return 0;
            }
        }

        // The Bound Spirit's gossip (D9H) arms the hard mode for this player.
        void SetGuidData(uint32 type, ObjectGuid data) override
        {
            if (type != DATA_HARD_MODE_ARM)
                return;

            ArmFromBoundSpirit(data);
        }

        ObjectGuid GetGuidData(uint32 type) const override
        {
            switch (type)
            {
                case kGuidCelebrasRedeemed:
                    return _celebrasRedeemed;
                case kGuidZaetarsSpirit:
                    return _zaetarsSpirit;
                case kGuidOrangeEndDryad:
                    return _orangeEndDryad;
                case kGuidHardModeShower:
                    return _shower;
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
                    case EVENT_TAKE_AMULET:
                        TakeAmulet();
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
            MaraSave save;
            for (uint32 i = 0; i < kBossCount; ++i)
                save.states[i] = Slot(i);
            save.meshlokRoll = _meshlokRoll;
            save.meshlokKilled = _meshlokKilled;
            save.hardModeArmed = _hardModeArmed;
            save.hardModeShower = _hardModeArmed ? uint32(_shower.GetCounter()) : 0;
            return FormatMaraSave(save);
        }

        // Reads this script's "M A R" string or the stock "M A" one. Load runs before the map's objects are created;
        // an empty save never gets here (InstanceMap::CreateInstanceScript). An unknown string is ignored: Settle logs
        // the fresh start.
        void Load(char const* in) override
        {
            if (!in || !*in)
                return;

            MaraSave save;
            if (!ParseMaraSave(in, save, Heroic()))
            {
                _ignoredSave = in;
                return;
            }
            _loaded = !save.legacy;
            _legacyLoaded = save.legacy;
            _meshlokRoll = save.meshlokRoll;
            _meshlokKilled = save.meshlokKilled;
            _hardModeArmed = save.hardModeArmed;
            if (save.hardModeShower)
                _shower = ObjectGuid::Create<HighGuid::Player>(save.hardModeShower);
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

        // A summon of the instance, guarded on its template (Q owns the Orange end dryad: until it lands, one error
        // per load).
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
            if (states[SLOT_THERADRAS] == DONE && _hardModeArmed)
            {
                _hardModeArmed = 0;     // a seeded kill ends the arming (SanitizeMaraSave's rule)
                _shower.Clear();
            }
            RollMeshlok();
            RefreshSpewer(nullptr, "settle");
            events.ScheduleEvent(EVENT_WATCH, Milliseconds(kWatchMs));
            DungeonKit::LogMechanic(kLogDungeon, "instance", "settle", Acore::StringFormat(
                "fresh={} legacy={} ignored-save='{}' seeded=0x{:02X} meshlok={} meshlok-killed={} hardmode={} "
                "heroic={}", (_loaded || _legacyLoaded) ? 0 : 1, _legacyLoaded ? 1 : 0, _ignoredSave, seeded,
                _meshlokRoll, _meshlokKilled, _hardModeArmed, Heroic() ? 1 : 0));
            if (seeded || _legacyLoaded)
                SaveToDB();
        }

        void Watch()
        {
            HoldMeshlokAbsent();
            RefreshCelebrasRedeemed("watch");
            RefreshZaetarsSpirit("watch");
            RefreshOrangeEndDryad("watch");
        }

        // ------------------------------------------------------------------------------------------------------------
        // The Corruption Spewer (the stock rule)
        // ------------------------------------------------------------------------------------------------------------
        void RefreshSpewer(GameObject* spewer, char const* why)
        {
            if (!SpewerOpen(Slot(SLOT_NOXXION)))
                return;
            if (!spewer)
                spewer = GetGameObject(kGuidSpewer);
            if (!spewer || spewer->GetGoState() == GO_STATE_ACTIVE)
                return;

            HandleGameObject(ObjectGuid::Empty, true, spewer);
            DungeonKit::LogMechanic(kLogDungeon, "instance", "spewer-open", why);
        }

        // ------------------------------------------------------------------------------------------------------------
        // The rare (rule 128)
        // ------------------------------------------------------------------------------------------------------------
        uint32 RollMeshlok()
        {
            return DungeonKit::RollOnce(this, DATA_MESHLOK_ROLL, kMeshlokPresentPct);
        }

        // The backstop of his own Reset: an absent roll never leaves a living rare standing out of combat.
        void HoldMeshlokAbsent()
        {
            Creature* rare = GetCreature(kGuidMeshlok);
            if (!rare || !rare->IsInWorld() || !MeshlokDespawnNow(_meshlokRoll, rare->IsAlive(), rare->IsInCombat()))
                return;

            DungeonKit::LogMechanic(kLogDungeon, kMeshlokKey, "roll", "absent (despawned by the watch)");
            rare->DespawnOrUnsummon();
        }

        void GmRare(uint32 roll)
        {
            if (roll != DungeonKit::Roll::Present && roll != DungeonKit::Roll::Absent)
                return;

            _meshlokRoll = roll;
            // R-1-FW M1 (RFD user #43 A): a GM respawn is a living rare, so the killed flag clears with it (otherwise
            // only GmReset clears it).
            if (roll == DungeonKit::Roll::Present)
                _meshlokKilled = 0;
            DungeonKit::LogMechanic(kLogDungeon, kMeshlokKey, "roll", Acore::StringFormat("{} (gm)",
                roll == DungeonKit::Roll::Present ? "present" : "absent"));
            SaveToDB();
            Creature* rare = GetCreature(kGuidMeshlok);
            if (roll == DungeonKit::Roll::Absent)
            {
                if (rare && rare->IsAlive() && !rare->IsInCombat())
                    rare->DespawnOrUnsummon(Milliseconds(kRareDespawnDelayMs));
                return;
            }
            if (Alive(rare))
                return;

            instance->ForceCreatureRespawn(kMeshlokSpawnGuid);      // RB-20
            DungeonKit::LogMechanic(kLogDungeon, kMeshlokKey, "spawn", "gm");
        }

        // ------------------------------------------------------------------------------------------------------------
        // The end summons (the stock SmartAI's, and Q's Orange end dryad)
        // ------------------------------------------------------------------------------------------------------------
        void RefreshCelebrasRedeemed(char const* why)
        {
            if (!EndSummonDue(Slot(SLOT_CELEBRAS), Alive(Get(_celebrasRedeemed)),
                GridLoadedAt(kCelebrasRedeemedSummon)))
                return;

            Creature* npc = SummonUnit(NPC_CELEBRAS_REDEEMED, FloorPosition(kCelebrasRedeemedSummon),
                "Celebras the Redeemed");
            if (!npc)
                return;

            _celebrasRedeemed = npc->GetGUID();
            DungeonKit::LogMechanic(kLogDungeon, "instance", "celebras-redeemed", why);
        }

        void RefreshZaetarsSpirit(char const* why)
        {
            if (!EndSummonDue(Slot(SLOT_THERADRAS), Alive(Get(_zaetarsSpirit)), GridLoadedAt(kZaetarsSpiritSummon)))
                return;

            // The stock SmartAI's point as it summoned it (no floor snap).
            Position const at(kZaetarsSpiritSummon.x, kZaetarsSpiritSummon.y, kZaetarsSpiritSummon.z,
                kZaetarsSpiritSummon.o);
            Creature* npc = SummonUnit(NPC_ZAETARS_SPIRIT, at, "Zaetar's Spirit");
            if (!npc)
                return;

            _zaetarsSpirit = npc->GetGUID();
            DungeonKit::LogMechanic(kLogDungeon, "instance", "zaetars-spirit", why);
        }

        void RefreshOrangeEndDryad(char const* why)
        {
            Point3 at = kRazorlashSpawn;
            if (_razorlashFell)
                at = Point3{ _razorlashFell->GetPositionX(), _razorlashFell->GetPositionY(),
                    _razorlashFell->GetPositionZ(), _razorlashFell->GetOrientation() };
            if (!OrangeEndDryadDue(Slot(SLOT_RAZORLASH), Heroic(), Alive(Get(_orangeEndDryad)), GridLoadedAt(at)))
                return;

            Creature* npc = SummonUnit(NPC_ORANGE_END_DRYAD, FloorPosition(at), "Orange end dryad");
            if (!npc)
                return;

            _orangeEndDryad = npc->GetGUID();
            if (npc->IsAIEnabled)
                npc->AI()->DoAction(kActionEndNpcArrive);     // W32: the quest marks now, not at a poll
            DungeonKit::LogMechanic(kLogDungeon, "instance", "orange-end-dryad", Acore::StringFormat("{} at ({:.1f}, "
                "{:.1f})", why, at.x, at.y));
        }

        // ------------------------------------------------------------------------------------------------------------
        // The hard mode: Mother of the Centaur
        // ------------------------------------------------------------------------------------------------------------
        // The Bound Spirit's gossip (D9H) refused bots already; this is the instance's half (the same check again, so
        // no other caller arms past the rules).
        void ArmFromBoundSpirit(ObjectGuid playerGuid)
        {
            Player* player = playerGuid ? ObjectAccessor::GetPlayer(instance, playerGuid) : nullptr;
            bool const bot = !player || IsBotPlayer(player);
            bool const hasAmulet = player && player->HasItemCount(ITEM_AMULET_OF_UNION, 1, false);
            ArmCheck const check = HardModeArmCheck(Heroic(), Slot(SLOT_THERADRAS), _hardModeArmed != 0, bot,
                hasAmulet);
            if (check != ArmCheck::Ok)
            {
                DungeonKit::LogMechanic(kLogDungeon, kHardModeKey, "arm-refused", Acore::StringFormat(
                    "{} reason={} heroic={} flag={} theradras={}", player ? player->GetName() : std::string("none"),
                    ArmCheckName(check), Heroic() ? 1 : 0, _hardModeArmed, Slot(SLOT_THERADRAS)));
                return;
            }
            _hardModeArmed = 1;
            _shower = playerGuid;
            DungeonKit::LogMechanic(kLogDungeon, kHardModeKey, "armed", Acore::StringFormat("by {}",
                player->GetName()));
            SaveToDB();
        }

        void ApplyHardModeLoot(Creature* theradras = nullptr)
        {
            if (!theradras)
                theradras = GetCreature(kGuidBossBase + SLOT_THERADRAS);
            if (theradras && theradras->IsAlive())
                DungeonKit::SetHardModeLoot(theradras, HardModeLootLit(_hardModePull, Slot(SLOT_THERADRAS)));
        }

        void OnTheradrasState(uint32 before, uint32 state)
        {
            switch (state)
            {
                case IN_PROGRESS:
                    _hardModePull = HardModePull(Heroic(), _hardModeArmed != 0);
                    ApplyHardModeLoot();
                    DungeonKit::LogMechanic(kLogDungeon, kHardModeKey, "pull", Acore::StringFormat(
                        "hardmode={} flag={} heroic={}", _hardModePull ? 1 : 0, _hardModeArmed, Heroic() ? 1 : 0));
                    break;
                case DONE:
                    // Spent: slot 7 DONE ends every arming. A hard mode kill takes one amulet on the next Update
                    // (RB-64: never inside the death's own call chain).
                    if (_hardModePull)
                    {
                        _amuletShower = _shower;
                        events.ScheduleEvent(EVENT_TAKE_AMULET, 0ms);
                    }
                    _hardModeArmed = 0;
                    _shower.Clear();
                    RefreshZaetarsSpirit("kill");
                    SaveToDB();
                    break;
                default:
                    // A wipe (NOT_STARTED / FAIL from IN_PROGRESS): the flag holds; her reset body is unlit until the
                    // next pull decides again.
                    if (before == IN_PROGRESS)
                    {
                        _hardModePull = false;
                        ApplyHardModeLoot();
                    }
                    break;
            }
        }

        // Section 7 #15 A: the shower's amulet if the shower is here and holds one, else the first other player in the
        // map holding one, else none (logged).
        void TakeAmulet()
        {
            std::vector<AmuletHolder> holders;
            std::vector<Player*> players;
            for (auto const& ref : instance->GetPlayers())
                if (Player* player = ref.GetSource())
                {
                    AmuletHolder h;
                    h.guid = player->GetGUID().GetRawValue();
                    h.shower = _amuletShower && player->GetGUID() == _amuletShower;
                    h.hasAmulet = player->HasItemCount(ITEM_AMULET_OF_UNION, 1, false);
                    holders.push_back(h);
                    players.push_back(player);
                }
            _hardModePull = false;
            std::optional<std::size_t> const pick = PickAmuletHolder(holders);
            if (!pick)
            {
                DungeonKit::LogMechanic(kLogDungeon, kHardModeKey, "amulet", Acore::StringFormat(
                    "none taken (no holder among {} players)", players.size()));
                _amuletShower.Clear();
                return;
            }
            Player* holder = players[*pick];
            holder->DestroyItemCount(ITEM_AMULET_OF_UNION, 1, true);
            DungeonKit::LogMechanic(kLogDungeon, kHardModeKey, "amulet", Acore::StringFormat(
                "taken from {} (shower={})", holder->GetName(), holders[*pick].shower ? 1 : 0));
            _amuletShower.Clear();
        }

        // ------------------------------------------------------------------------------------------------------------
        // GM (`.dbtest mara`)
        // ------------------------------------------------------------------------------------------------------------
        void GmReset()
        {
            _hardModeArmed = 0;
            _hardModePull = false;
            _shower.Clear();
            _amuletShower.Clear();
            events.CancelEvent(EVENT_TAKE_AMULET);
            _meshlokKilled = 0;
            _razorlashFell.reset();
            for (ObjectGuid* guid : { &_celebrasRedeemed, &_zaetarsSpirit, &_orangeEndDryad })
            {
                if (Creature* npc = Get(*guid))
                    npc->DespawnOrUnsummon();
                guid->Clear();
            }
            for (uint32 id = 0; id < kBossCount; ++id)
                if (Slot(id) != NOT_STARTED)
                    InstanceScript::SetBossState(id, NOT_STARTED);
            ApplyHardModeLoot();
            for (BossSpawn const& spawn : kBossSpawns)
                instance->ForceCreatureRespawn(spawn.guid);     // RB-20: a dead stock boss comes back
            if (_meshlokRoll == DungeonKit::Roll::Present)
                instance->ForceCreatureRespawn(kMeshlokSpawnGuid);
            DungeonKit::LogMechanic(kLogDungeon, "instance", "reset", "gm");
            SaveToDB();
        }

        EventMap events;
        bool _settled = false;
        bool _loaded = false;           // a "MAR" save was read
        bool _legacyLoaded = false;     // a stock "MA" save was read
        bool _gmSlotWrite = false;
        std::string _ignoredSave;
        std::set<uint32> _missingLogged;
        // Saved run data
        uint32 _meshlokRoll = DungeonKit::Roll::Unrolled;
        uint32 _meshlokKilled = 0;
        uint32 _hardModeArmed = 0;
        ObjectGuid _shower;             // saved as its counter while armed
        // This map's life
        bool _hardModePull = false;
        ObjectGuid _amuletShower;       // the shower of the kill whose amulet is taken next Update
        std::optional<Position> _razorlashFell;
        ObjectGuid _celebrasRedeemed;
        ObjectGuid _zaetarsSpirit;
        ObjectGuid _orangeEndDryad;
    };

    InstanceScript* GetInstanceScript(InstanceMap* map) const override
    {
        return new instance_maraudon_rework_InstanceMapScript(map);
    }
};

void AddSC_instance_maraudon_rework()
{
    new instance_maraudon_rework();
}
