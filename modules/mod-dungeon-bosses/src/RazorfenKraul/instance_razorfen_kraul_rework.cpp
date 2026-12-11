/*
 * mod-dungeon-bosses, Razorfen Kraul (map 47): the rework instance (WP-S0; handoff section 3.2 items 1 to 5). It is
 * registered under the stock name "instance_razorfen_kraul" (section 7 #3 A): modules load after the core scripts, so
 * this replaces the stock (empty) script and instance_template 47 is untouched. The pure rules are
 * RazorfenKraulRework.h; nothing here is copied from the stock file.
 *
 *   slots          10 (RazorfenKraulRework.h): the six DBC encounters, the two rares, the Tainted Blood, the hard
 *                  mode kill. DONE stays DONE (RB-63): only the GM's `.dbtest kraul slot` reopens one. The spawned
 *                  bosses, the Spearhides and the Tainted Blood stay down while their slot is DONE (RegisterBossSpawn).
 *   save           "R F K R" + the states + six extras (the flag, the vial marker, both rolls, Agathelos's walk,
 *                  Willix's defense). An empty save never reaches Load (InstanceMap only calls it with data) and an
 *                  unknown one is ignored: both start fresh, one "settle" line at the first Update says so. A fresh
 *                  lockout whose completed-encounter mask has bits (a stock-era kill) starts those slots DONE.
 *   the rares      Halmgar and the Blind Hunter: 30% each, rolled once at the first Update (DungeonKit::RollOnce),
 *                  saved; an absent rare is sent away at his create, by his own Reset (HoldAbsentRoll, after _Reset)
 *                  and by the watch (the backstop).
 *   the hard mode  the vial (D8H's SpellScript) arms the flag (DATA_HARD_MODE_ARM); the instance decides at
 *                  Charlga's pull (slot 4 IN_PROGRESS) that the pull is the hard mode (heroic with the flag), lights
 *                  the loot bit then (never in JustDied), and writes slot 9 DONE inside slot 4's DONE. A wipe keeps
 *                  the flag (s7 #13 A).
 *   Agathelos      his walk state (D6 reports Walking and AtStop) is saved; past Penned and slot 5 not DONE, a
 *                  reloaded Agathelos is placed at his stop by the watch (his respawn puts him in the pen).
 *   Willix         his defense state (Q reports it) is saved; a defense never survives a reload.
 *   the end goblin Q's 301876, summoned at slot 4 DONE (Charlga's true death) and on a reload while slot 4 is DONE,
 *                  normal only; told kActionEndGoblinArrive at once (W32: the quest ender mark syncs on it).
 *
 * Every event restarts at the first Update (Settle) and the 2 s watch (RB-2). Log lines: "razorfen-kraul-build
 * instance <what> ..." and "razorfen-kraul-build <boss> roll ...".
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
#include "RazorfenKraulKit.h"
#include "RazorfenKraulRework.h"
#include "ScriptedCreature.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include <cmath>
#include <list>
#include <set>
#include <string>

using namespace RazorfenKraulRework;

static_assert(DungeonKit::State::NotStarted == NOT_STARTED && DungeonKit::State::InProgress == IN_PROGRESS
    && DungeonKit::State::Fail == FAIL && DungeonKit::State::Done == DONE
    && DungeonKit::State::Special == SPECIAL && DungeonKit::State::ToBeDecided == TO_BE_DECIDED,
    "DungeonKitState.h mirrors InstanceScript.h's EncounterState");
static_assert(kMapRazorfenKraul == MAP_RAZORFEN_KRAUL, "map 47");

namespace
{
    char constexpr kLog[] = "module.dungeonbosses";

    // The spawned bosses (never summoned: cpp-scripts.md, the ObjectData pitfall). The Tainted Blood is D9's DB spawn.
    ObjectData const creatureData[] =
    {
        { NPC_ROOGUG,           kGuidBossBase + BOSS_ROOGUG         },
        { NPC_AGGEM,            kGuidBossBase + BOSS_AGGEM          },
        { NPC_JARGBA,           kGuidBossBase + BOSS_JARGBA         },
        { NPC_RAMTUSK,          kGuidBossBase + BOSS_RAMTUSK        },
        { NPC_CHARLGA,          kGuidBossBase + BOSS_CHARLGA        },
        { NPC_AGATHELOS,        kGuidBossBase + BOSS_AGATHELOS      },
        { NPC_HALMGAR,          kGuidBossBase + BOSS_HALMGAR        },
        { NPC_BLIND_HUNTER,     kGuidBossBase + BOSS_BLIND_HUNTER   },
        { NPC_TAINTED_BLOOD,    kGuidBossBase + BOSS_TAINTED_BLOOD  },
        { 0,                    0                                   }
    };

    enum KraulInstanceEvents
    {
        EVENT_WATCH = 1,    // every kWatchMs: the rares' hold, the end goblin, Agathelos's placement
    };

    uint32 constexpr kWatchMs = 2000;

    bool Alive(Creature const* c)
    {
        return c && c->IsInWorld() && c->IsAlive();
    }
}

class instance_razorfen_kraul_rework : public InstanceMapScript
{
public:
    instance_razorfen_kraul_rework() : InstanceMapScript(kInstanceScriptName, MAP_RAZORFEN_KRAUL) { }

    struct instance_razorfen_kraul_rework_InstanceMapScript : public InstanceScript
    {
        explicit instance_razorfen_kraul_rework_InstanceMapScript(Map* map) : InstanceScript(map)
        {
            SetHeaders(kSaveHeader);
            SetBossNumber(kBossCount);
            LoadObjectData(creatureData, nullptr);
            // RB-63: the DB bosses (and the Spearhides with Ramtusk) stay down on the dynamic respawn path while their
            // slot is DONE, from the first respawn pass of a reloaded map.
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
                case NPC_HALMGAR:
                    HideIfAbsent(creature, BOSS_HALMGAR, "create");
                    break;
                case NPC_BLIND_HUNTER:
                    HideIfAbsent(creature, BOSS_BLIND_HUNTER, "create");
                    break;
                case NPC_CHARLGA:
                    ApplyHardModeLoot(creature);    // a fresh body starts unlit
                    break;
                case NPC_END_GOBLIN:
                    if (creature->IsSummon())
                        _endGoblin = creature->GetGUID();
                    break;
                case NPC_WILLIX:
                    _willix = creature->GetGUID();
                    break;
                case NPC_HERALATH:
                    _heralath = creature->GetGUID();
                    break;
                default:
                    break;
            }
        }

        void OnGameObjectCreate(GameObject* go) override
        {
            InstanceScript::OnGameObjectCreate(go);
            if (go->GetEntry() == GO_WARD_DOOR)
                _wardDoor = go->GetGUID();
        }

        // ------------------------------------------------------------------------------------------------------------
        // Boss states
        // ------------------------------------------------------------------------------------------------------------
        bool SetBossState(uint32 id, EncounterState state) override
        {
            uint32 const before = id < kBossCount ? Slot(id) : uint32(TO_BE_DECIDED);
            // RB-63: a DONE slot stays DONE (BossAI::_Reset writes NOT_STARTED on every reset); only the GM's
            // `.dbtest kraul slot` reopens it. Load and Settle go through the base.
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

            if (id == BOSS_CHARLGA)
                OnCharlgaState(before, uint32(state));
            return true;
        }

        // ------------------------------------------------------------------------------------------------------------
        // Data
        // ------------------------------------------------------------------------------------------------------------
        void SetData(uint32 type, uint32 data) override
        {
            switch (type)
            {
                case DATA_HARD_MODE:
                    DungeonKit::LogMechanic(kLogDungeon, "instance", "refused", Acore::StringFormat(
                        "DATA_HARD_MODE set {} (the vial arms through DATA_HARD_MODE_ARM)", data));
                    return;
                case DATA_HARD_MODE_ARM:
                    if (data)
                        ArmFromVial();
                    return;
                case DATA_HALMGAR_ROLL:
                case DATA_HUNTER_ROLL:
                {
                    uint32& roll = type == DATA_HALMGAR_ROLL ? _halmgarRoll : _hunterRoll;
                    if (roll == DungeonKit::Roll::Unrolled
                        && (data == DungeonKit::Roll::Present || data == DungeonKit::Roll::Absent))
                    {
                        roll = data;
                        DungeonKit::LogMechanic(kLogDungeon, type == DATA_HALMGAR_ROLL ? "halmgar" : "hunter", "roll",
                            data == DungeonKit::Roll::Present ? "present" : "absent");
                        SaveToDB();
                    }
                    return;
                }
                case DATA_AGATHELOS_WALK:
                    if (!AgathelosWalkAdvance(_walk, data))
                    {
                        LOG_DEBUG(kLog, "{} instance: refused Agathelos walk {} -> {}", kLogDungeon, _walk, data);
                        return;
                    }
                    SetWalk(data, "report");
                    return;
                case DATA_WILLIX_DEFENSE:
                    if (!WillixDefenseAdvance(_willixDefense, data))
                    {
                        LOG_DEBUG(kLog, "{} instance: refused Willix defense {} -> {}", kLogDungeon, _willixDefense,
                            data);
                        return;
                    }
                    SetWillix(data, "report");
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
                    if (!GmHardModeAllowed(Heroic(), Slot(BOSS_CHARLGA), data))
                        return;
                    _hardMode = data ? 1 : 0;
                    DungeonKit::LogMechanic(kLogDungeon, "allies", "flag", Acore::StringFormat("{} (gm)", _hardMode));
                    SaveToDB();
                    return;
                case DATA_GM_RARE:
                    GmRare(data >> 8, data & 0xFF);
                    return;
                case DATA_GM_DOOR:
                    if (data)
                        GmOpenDoor();
                    return;
                case DATA_GM_WILLIX:
                    if (data < kWillixStateCount)
                        SetWillix(data, "gm");
                    return;
                case DATA_GM_AGATHELOS_WALK:
                    if (data < kAgathelosWalkCount)
                        GmWalk(data);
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
                case DATA_HARD_MODE:
                    return _hardMode;
                case DATA_HARD_MODE_ARM:
                    return ArmAllowedNow() ? 1 : 0;
                case DATA_VIAL_USED:
                    return _vialUsed;
                case DATA_HARD_MODE_PULL:
                    return _armedPull ? 1 : 0;
                case DATA_HARD_MODE_KILLED:
                    return Slot(BOSS_OUR_NEW_ALLIES) == DONE ? 1 : 0;
                case DATA_HALMGAR_ROLL:
                    return _halmgarRoll;
                case DATA_HUNTER_ROLL:
                    return _hunterRoll;
                case DATA_AGATHELOS_WALK:
                    return _walk;
                case DATA_WILLIX_DEFENSE:
                    return _willixDefense;
                case DATA_END_GOBLIN_PRESENT:
                    return Alive(Get(_endGoblin)) ? 1 : 0;
                default:
                    return 0;
            }
        }

        ObjectGuid GetGuidData(uint32 type) const override
        {
            switch (type)
            {
                case kGuidEndGoblin:
                    return _endGoblin;
                case kGuidWillix:
                    return _willix;
                case kGuidHeralath:
                    return _heralath;
                case kGuidWardDoor:
                    return _wardDoor;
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
            RfkSave save;
            for (uint32 i = 0; i < kBossCount; ++i)
                save.states[i] = Slot(i);
            save.hardMode = _hardMode;
            save.vialUsed = _vialUsed;
            save.halmgarRoll = _halmgarRoll;
            save.hunterRoll = _hunterRoll;
            save.agathelosWalk = _walk;
            save.willixDefense = _willixDefense;
            return FormatRfkSave(save);
        }

        // Reads this script's "R F K R" string (the stock script saved nothing). Load runs before the map's objects
        // are created; an empty save never gets here (InstanceMap::CreateInstanceScript). An unknown string is
        // ignored: Settle logs the fresh start.
        void Load(char const* in) override
        {
            if (!in || !*in)
                return;

            RfkSave save;
            if (!ParseRfkSave(in, save, Heroic()))
            {
                _ignoredSave = in;
                return;
            }
            _loaded = true;
            _hardMode = save.hardMode;
            _vialUsed = save.vialUsed;
            _halmgarRoll = save.halmgarRoll;
            _hunterRoll = save.hunterRoll;
            _walk = save.agathelosWalk;
            _willixDefense = save.willixDefense;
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

        Creature* Boss(uint32 slot) const
        {
            return Get(InstanceScript::GetGuidData(kGuidBossBase + slot));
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

        // A summon of the instance, guarded on its template (Q owns the end goblin: until it lands, one error per
        // load).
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
        // from the completed-encounter mask on a fresh lockout) through the base's loading branch, so the first live
        // write saves and runs the switch. Every event restarts here (RB-2).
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
            DungeonKit::RollOnce(this, DATA_HALMGAR_ROLL, kRarePresentPct);
            DungeonKit::RollOnce(this, DATA_HUNTER_ROLL, kRarePresentPct);
            events.ScheduleEvent(EVENT_WATCH, Milliseconds(kWatchMs));
            DungeonKit::LogMechanic(kLogDungeon, "instance", "settle", Acore::StringFormat(
                "fresh={} ignored-save='{}' seeded=0x{:02X} halmgar={} hunter={} hardmode={} vial={} walk={} willix={} "
                "heroic={}", _loaded ? 0 : 1, _ignoredSave, seeded, _halmgarRoll, _hunterRoll, _hardMode, _vialUsed,
                _walk, _willixDefense, Heroic() ? 1 : 0));
            if (seeded)
                SaveToDB();
        }

        void Watch()
        {
            HoldRareAbsent(BOSS_HALMGAR);
            HoldRareAbsent(BOSS_BLIND_HUNTER);
            RefreshEndGoblin("watch");
            PlaceAgathelos("watch", false);
        }

        // ------------------------------------------------------------------------------------------------------------
        // The rares (section 3.2 item 4)
        // ------------------------------------------------------------------------------------------------------------
        uint32 RollOf(uint32 slot) const
        {
            return slot == BOSS_HALMGAR ? _halmgarRoll : _hunterRoll;
        }

        void HideIfAbsent(Creature* rare, uint32 slot, char const* when)
        {
            if (!RareHidden(DungeonKit::RollOnce(this, RollDataOf(slot), kRarePresentPct), Slot(slot)))
                return;
            DungeonKit::LogMechanic(kLogDungeon, kBossKeys[slot], "roll",
                Acore::StringFormat("absent (despawned at {})", when));
            DespawnRare(rare, Milliseconds(kRareDespawnDelayMs));
        }

        // A despawn runs no Cleanup (R-1-B n3): Halmgar's MANUAL_DESPAWN Stone Rumbler and Earthbind Totem go with him.
        void DespawnRare(Creature* rare, Milliseconds delay)
        {
            if (rare->GetEntry() == NPC_HALMGAR)
            {
                for (uint32 entry : { uint32(NPC_STONE_RUMBLER), uint32(NPC_EARTHBIND_TOTEM) })
                {
                    std::list<Creature*> found;
                    rare->GetCreatureListWithEntryInGrid(found, entry, kRareSummonSearchYd);
                    for (Creature* summon : found)
                    {
                        TempSummon* temp = summon->ToTempSummon();
                        if (temp && temp->GetSummonerGUID() == rare->GetGUID())
                            summon->DespawnOrUnsummon(delay);
                    }
                }
            }
            rare->DespawnOrUnsummon(delay);
        }

        // The backstop of his own Reset: an absent roll never leaves a living rare standing out of combat.
        void HoldRareAbsent(uint32 slot)
        {
            Creature* rare = Boss(slot);
            if (!rare || !rare->IsInWorld()
                || !RareDespawnNow(RollOf(slot), Slot(slot), rare->IsAlive(), rare->IsInCombat()))
                return;
            DungeonKit::LogMechanic(kLogDungeon, kBossKeys[slot], "roll", "absent (despawned at watch)");
            DespawnRare(rare, Milliseconds(0));
        }

        void GmRare(uint32 slot, uint32 roll)
        {
            if (slot == BOSS_TAINTED_BLOOD)
            {
                if (Slot(slot) == DONE)
                    return;     // the veto keeps him down; `.dbtest kraul slot 8 0` first
                Creature* tb = Boss(slot);
                if (tb && tb->IsAlive())
                    return;
                if (tb)
                    tb->Respawn(true);
                else
                    instance->ForceCreatureRespawn(kTaintedBloodSpawnGuid);     // RB-20
                DungeonKit::LogMechanic(kLogDungeon, kBossKeys[slot], "respawn", "gm");
                return;
            }
            if (!IsRareSlot(slot) || (roll != DungeonKit::Roll::Present && roll != DungeonKit::Roll::Absent))
                return;
            (slot == BOSS_HALMGAR ? _halmgarRoll : _hunterRoll) = roll;
            DungeonKit::LogMechanic(kLogDungeon, kBossKeys[slot], "roll", Acore::StringFormat("{} (gm)",
                roll == DungeonKit::Roll::Present ? "present" : "absent"));
            SaveToDB();
            Creature* rare = Boss(slot);
            if (roll == DungeonKit::Roll::Absent)
            {
                if (rare && rare->IsAlive() && !rare->IsInCombat())
                    DespawnRare(rare, Milliseconds(kRareDespawnDelayMs));
                return;
            }
            if (Slot(slot) == DONE)
                return;     // the veto keeps a dead rare down; `.dbtest kraul slot <slot> 0` first
            if (rare && rare->IsAlive())
                return;
            if (rare)
                rare->Respawn(true);
            else
                instance->ForceCreatureRespawn(slot == BOSS_HALMGAR ? kHalmgarSpawnGuid : kBlindHunterSpawnGuid);
        }

        // ------------------------------------------------------------------------------------------------------------
        // The hard mode (section 3.2 item 3, section 3.7)
        // ------------------------------------------------------------------------------------------------------------
        bool ArmAllowedNow() const
        {
            Creature const* charlga = Boss(BOSS_CHARLGA);
            return HardModeArmAllowed(Heroic(), _hardMode, Slot(BOSS_CHARLGA), Slot(BOSS_OUR_NEW_ALLIES))
                && Alive(charlga) && !charlga->IsInCombat();
        }

        // The vial's SpellScript (D8H) checked the user (a human, out of combat: VialArmAllowed); this is the
        // instance's half.
        void ArmFromVial()
        {
            if (!ArmAllowedNow())
            {
                DungeonKit::LogMechanic(kLogDungeon, "allies", "arm-refused", Acore::StringFormat(
                    "heroic={} flag={} charlga={} allies={}", Heroic() ? 1 : 0, _hardMode, Slot(BOSS_CHARLGA),
                    Slot(BOSS_OUR_NEW_ALLIES)));
                return;
            }
            _hardMode = 1;
            _vialUsed = 1;
            DungeonKit::LogMechanic(kLogDungeon, "allies", "armed", "vial");
            SaveToDB();
        }

        void ApplyHardModeLoot(Creature* charlga = nullptr)
        {
            if (!charlga)
                charlga = Boss(BOSS_CHARLGA);
            if (charlga && charlga->IsAlive())
                DungeonKit::SetHardModeLoot(charlga, HardModeLootLit(_armedPull, Slot(BOSS_CHARLGA)));
        }

        void OnCharlgaState(uint32 before, uint32 state)
        {
            switch (state)
            {
                case IN_PROGRESS:
                    _armedPull = HardModePull(Heroic(), _hardMode);
                    ApplyHardModeLoot();
                    DungeonKit::LogMechanic(kLogDungeon, "allies", "pull", Acore::StringFormat("armed={} flag={} "
                        "heroic={}", _armedPull ? 1 : 0, _hardMode, Heroic() ? 1 : 0));
                    break;
                case DONE:
                    if (AlliesDoneAtKill(_armedPull))
                    {
                        ForceBossState(BOSS_OUR_NEW_ALLIES, DONE);
                        DungeonKit::LogMechanic(kLogDungeon, "allies", "killed", "slot 9 DONE");
                    }
                    _hardMode = 0;      // spent: slot 4 DONE ends every arming
                    RefreshEndGoblin("kill");
                    SaveToDB();
                    break;
                default:
                    // A wipe (NOT_STARTED / FAIL from IN_PROGRESS): the flag holds (s7 #13 A); her reset body is unlit
                    // until the next pull decides again.
                    if (before == IN_PROGRESS)
                    {
                        _armedPull = false;
                        ApplyHardModeLoot();
                    }
                    break;
            }
        }

        // ------------------------------------------------------------------------------------------------------------
        // The end goblin (Q; rule 96, W32)
        // ------------------------------------------------------------------------------------------------------------
        void RefreshEndGoblin(char const* why)
        {
            bool const present = Alive(Get(_endGoblin));
            if (!EndGoblinDue(Heroic(), Slot(BOSS_CHARLGA), present, GridLoadedAt(kEndGoblinSpot)))
                return;
            Creature* goblin = SummonUnit(NPC_END_GOBLIN, FloorPosition(kEndGoblinSpot), "end goblin");
            if (!goblin)
                return;
            _endGoblin = goblin->GetGUID();
            if (goblin->IsAIEnabled)
                goblin->AI()->DoAction(kActionEndGoblinArrive);     // W32: the quest ender mark now, not at a poll
            DungeonKit::LogMechanic(kLogDungeon, "instance", "end-goblin", why);
        }

        // ------------------------------------------------------------------------------------------------------------
        // Agathelos's walk (section 3.2 item 2)
        // ------------------------------------------------------------------------------------------------------------
        void SetWalk(uint32 walk, char const* why)
        {
            _walk = walk;
            _walkingThisLoad = walk == WALK_WALKING;
            _walkAgeMs = 0;
            DungeonKit::LogMechanic(kLogDungeon, "agathelos", "walk", Acore::StringFormat("{} ({})",
                kAgathelosWalkNames[walk], why));
            SaveToDB();
        }

        // A reloaded Agathelos past Penned (his respawn put him in the pen) stands at his stop; `force` (the GM's
        // AtStop) also moves one that is walking now, and so does a walk this load that never arrived
        // (AgathelosWalkOverdue, R-1-FW m-2: the watch ages it).
        void PlaceAgathelos(char const* why, bool force)
        {
            Creature* agathelos = Boss(BOSS_AGATHELOS);
            if (!agathelos || !agathelos->IsInWorld())
                return;
            if (_walkingThisLoad && !agathelos->IsInCombat() && _walkAgeMs < kAgathelosWalkTimeoutMs)
                _walkAgeMs += kWatchMs;     // only the watch calls this unforced, every kWatchMs
            bool const overdue = AgathelosWalkOverdue(_walk, _walkingThisLoad, _walkAgeMs);
            float const dist = agathelos->GetExactDist2d(kAgathelosStop.x, kAgathelosStop.y);
            if (!PlaceAtStopDue(_walk, Slot(BOSS_AGATHELOS), agathelos->IsAlive(), agathelos->IsInCombat(), dist,
                _walkingThisLoad && !force && !overdue))
            {
                // Overdue but already within reach of the stop (the walker's 1.5 yd never met): report, no move.
                if (overdue && agathelos->IsAlive() && !agathelos->IsInCombat()
                    && Slot(BOSS_AGATHELOS) != DungeonKit::State::Done && dist <= kAgathelosStopReachYd)
                {
                    agathelos->SetHomePosition(agathelos->GetPosition());
                    SetWalk(WALK_AT_STOP, "timeout");
                    DungeonKit::LogMechanic(kLogDungeon, "agathelos", "walk-timeout", Acore::StringFormat(
                        "at-stop dist={:.1f}", dist));
                }
                return;
            }
            if (overdue)
                why = "timeout";
            Position const stop = FloorPosition(kAgathelosStop);
            agathelos->GetMotionMaster()->Clear();
            agathelos->NearTeleportTo(stop.GetPositionX(), stop.GetPositionY(), stop.GetPositionZ(),
                stop.GetOrientation());
            agathelos->SetHomePosition(stop);
            _walkingThisLoad = false;
            if (_walk != WALK_AT_STOP)
                SetWalk(WALK_AT_STOP, why);
            DungeonKit::LogMechanic(kLogDungeon, "agathelos", "placed", Acore::StringFormat("{} dist={:.1f}", why,
                dist));
        }

        void GmWalk(uint32 walk)
        {
            if (walk == WALK_PENNED)
            {
                SetWalk(WALK_PENNED, "gm");
                Creature* agathelos = Boss(BOSS_AGATHELOS);
                if (Alive(agathelos) && !agathelos->IsInCombat())
                {
                    Position const pen(kAgathelosPenSpawn.x, kAgathelosPenSpawn.y, kAgathelosPenSpawn.z,
                        kAgathelosPenSpawn.o);
                    agathelos->GetMotionMaster()->Clear();
                    agathelos->NearTeleportTo(pen.GetPositionX(), pen.GetPositionY(), pen.GetPositionZ(),
                        pen.GetOrientation());
                    agathelos->SetHomePosition(pen);
                }
                return;
            }
            SetWalk(walk, "gm");
            if (walk == WALK_AT_STOP)
                PlaceAgathelos("gm", true);
        }

        // `.dbtest kraul door open`: the door opened and his walk started as the door's SmartAI does it.
        void GmOpenDoor()
        {
            if (GameObject* door = _wardDoor ? instance->GetGameObject(_wardDoor) : nullptr)
                door->SetGoState(GO_STATE_ACTIVE);
            Creature* agathelos = Boss(BOSS_AGATHELOS);
            if (Alive(agathelos) && agathelos->IsAIEnabled)
                agathelos->AI()->SetData(kAgathelosWalkDataId, 0);
            DungeonKit::LogMechanic(kLogDungeon, "agathelos", "door", Acore::StringFormat("gm door={} agathelos={}",
                _wardDoor ? 1 : 0, Alive(agathelos) ? 1 : 0));
        }

        // ------------------------------------------------------------------------------------------------------------
        // Willix's defense (Q)
        // ------------------------------------------------------------------------------------------------------------
        void SetWillix(uint32 state, char const* why)
        {
            _willixDefense = state;
            DungeonKit::LogMechanic(kLogDungeon, "willix", "defense", Acore::StringFormat("{} ({})",
                kWillixStateNames[state], why));
            SaveToDB();
            if (state == WILLIX_RUNNING && std::string(why) == "gm")
                if (Creature* willix = Get(_willix); Alive(willix) && willix->IsAIEnabled)
                    willix->AI()->DoAction(kActionWillixStart);
        }

        // ------------------------------------------------------------------------------------------------------------
        // `.dbtest kraul reset`
        // ------------------------------------------------------------------------------------------------------------
        void GmReset()
        {
            if (Creature* goblin = Get(_endGoblin))
                goblin->DespawnOrUnsummon();
            _endGoblin.Clear();
            _hardMode = 0;
            _vialUsed = 0;
            _armedPull = false;
            _willixDefense = WILLIX_IDLE;
            for (uint32 id = 0; id < kBossCount; ++id)
                if (Slot(id) != NOT_STARTED)
                    InstanceScript::SetBossState(id, NOT_STARTED);
            GmWalk(WALK_PENNED);
            ApplyHardModeLoot();
            for (BossSpawn const& spawn : kBossSpawns)
                if (!IsRareSlot(spawn.slot) || RollOf(spawn.slot) == DungeonKit::Roll::Present)
                    instance->ForceCreatureRespawn(spawn.guid);     // RB-20: a dead stock boss comes back
            DungeonKit::LogMechanic(kLogDungeon, "instance", "reset", "gm");
            SaveToDB();
        }

        EventMap events;
        bool _settled = false;
        bool _loaded = false;
        bool _gmSlotWrite = false;
        std::string _ignoredSave;
        std::set<uint32> _missingLogged;
        // Saved run data
        uint32 _hardMode = 0;
        uint32 _vialUsed = 0;
        uint32 _halmgarRoll = DungeonKit::Roll::Unrolled;
        uint32 _hunterRoll = DungeonKit::Roll::Unrolled;
        uint32 _walk = WALK_PENNED;
        uint32 _willixDefense = WILLIX_IDLE;
        // This map's life
        bool _armedPull = false;
        bool _walkingThisLoad = false;
        uint32 _walkAgeMs = 0;      // the watch's age of this load's walk (AgathelosWalkOverdue)
        ObjectGuid _endGoblin;
        ObjectGuid _willix;
        ObjectGuid _heralath;
        ObjectGuid _wardDoor;
    };

    InstanceScript* GetInstanceScript(InstanceMap* map) const override
    {
        return new instance_razorfen_kraul_rework_InstanceMapScript(map);
    }
};

void AddSC_instance_razorfen_kraul_rework()
{
    new instance_razorfen_kraul_rework();
}
