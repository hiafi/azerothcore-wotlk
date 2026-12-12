/*
 * mod-dungeon-bosses, Blackfathom Deeps (map 48): the rework instance (WP-S0; handoff section 3.2). It is registered
 * under the stock name "instance_blackfathom_deeps": modules load after the core scripts, so this replaces the stock
 * script and instance_template 48 is untouched (the stock file stays as it is, section 7 #2). The pure rules are
 * BlackfathomDeepsRework.h.
 *
 * Mirrored stock code (AGENTS.md credit rule): the stock instance
 * (src/server/scripts/Kalimdor/BlackfathomDeeps/instance_blackfathom_deeps.cpp; Yehonal, Kargatum, Kitzunu, Skjalf,
 * Noxies) is carried by hand, not copied: its data ids 0 to 6, the waves' death count keyed on summoned units, the
 * portal opening when the four fires are lit and the count reaches zero, the fires shown lit, the shrine and the altar
 * made selectable on create, and its save (read here as a legacy string).
 *
 *   slots          8 in DungeonEncounter bit order (Baron 4, encounter 1170). DONE stays DONE (RB-63): only the GM's
 *                  `.dbtest bfd slot` reopens one. The spawned bosses stay down while their slot is DONE.
 *   data 0 .. 6    the stock meaning: SetData(n, DONE) once (the fires' SmartAI writes 1 to 4; the S0 rev's
 *                  conditions keep a lit fire from running its SmartAI again). Gelihast's DONE writes 0 (the shrine),
 *                  Aku'mai's DONE writes 6 (the altar) and 5 (as her stock SmartAI did); the AIs need not.
 *   the portal     the waves' units (301920, 301921, 4977, 4978, summons only) are tracked by guid; a death or a
 *                  vanished unit takes one off. All four fires lit and none left: data 5 DONE, the portal opened. The
 *                  count is never saved: after a reload the waves are gone, so lit fires open the portal at once.
 *   the hard mode  The Void: the Twilight Reliquary (D8H's GO script; human users only) sets DATA_VOID_ARMED while
 *                  ReliquaryOpen (heroic, Kelris DONE, Aku'mai neither fighting nor DONE); the instance keeps the
 *                  Reliquary unselectable otherwise, decides at Aku'mai's pull that the pull is the hard mode, lights
 *                  the loot bit then (never in JustDied) and spends the flag at her DONE. A wipe keeps the flag.
 *   save           "B F D R" + the 8 states + 9 extras (the shrine, the four fires, the event, Aku'mai dead, the flag,
 *                  the Reliquary used). A stock "BFD" save loads its data values with every boss slot fresh; slots
 *                  the lockout's completed-encounter mask marks are seeded DONE (a fresh or legacy load only).
 *
 * Every event restarts at the first Update (Settle) and the 2 s watch (RB-2). Log lines: "blackfathom-deeps-build
 * instance <what> ...", "blackfathom-deeps-build fires ..." and "blackfathom-deeps-build void ...".
 */

#include "BlackfathomDeepsRework.h"
#include "BlackfathomDeepsShared.h"
#include "Creature.h"
#include "CreatureAI.h"
#include "DungeonKit.h"
#include "EventMap.h"
#include "GameObject.h"
#include "InstanceMapScript.h"
#include "InstanceScript.h"
#include "Log.h"
#include "Map.h"
#include "ScriptedCreature.h"
#include "StringFormat.h"
#include "TheVoidLogic.h"
#include <array>
#include <set>
#include <string>

using namespace BlackfathomDeepsRework;

static_assert(DungeonKit::State::NotStarted == NOT_STARTED && DungeonKit::State::InProgress == IN_PROGRESS
    && DungeonKit::State::Fail == FAIL && DungeonKit::State::Done == DONE
    && DungeonKit::State::Special == SPECIAL && DungeonKit::State::ToBeDecided == TO_BE_DECIDED,
    "DungeonKitState.h mirrors InstanceScript.h's EncounterState");
static_assert(kMapBlackfathomDeeps == MAP_BLACKFATHOM_DEEPS, "map 48");

namespace
{
    char constexpr kLog[] = "module.dungeonbosses";

    // The spawned bosses (never summoned: cpp-scripts.md, the ObjectData pitfall).
    ObjectData const creatureData[] =
    {
        { NPC_GHAMOORA,     kGuidBossBase + SLOT_GHAMOORA   },
        { NPC_SAREVESS,     kGuidBossBase + SLOT_SAREVESS   },
        { NPC_GELIHAST,     kGuidBossBase + SLOT_GELIHAST   },
        { NPC_LORGUS,       kGuidBossBase + SLOT_LORGUS     },
        { NPC_BARON,        kGuidBossBase + SLOT_BARON      },
        { NPC_SERRAKIS,     kGuidBossBase + SLOT_SERRAKIS   },
        { NPC_KELRIS,       kGuidBossBase + SLOT_KELRIS     },
        { NPC_AKUMAI,       kGuidBossBase + SLOT_AKUMAI     },
        { 0,                0                               }
    };

    enum BfdInstanceEvents
    {
        EVENT_WATCH = 1,    // every kWatchMs: the waves' units, the portal, the Reliquary's flag
    };

    uint32 constexpr kWatchMs = 2000;
}

class instance_blackfathom_deeps_rework : public InstanceMapScript
{
public:
    instance_blackfathom_deeps_rework() : InstanceMapScript(kInstanceScriptName, MAP_BLACKFATHOM_DEEPS) { }

    struct instance_blackfathom_deeps_rework_InstanceMapScript : public InstanceScript
    {
        explicit instance_blackfathom_deeps_rework_InstanceMapScript(Map* map) : InstanceScript(map)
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

            // The stock death count: summoned wave units only (a DB spawn of the same entry never holds the portal).
            if (creature->IsSummon() && IsWaveEntry(creature->GetEntry()))
                _waveUnits.insert(creature->GetGUID());
            else if (creature->GetEntry() == NPC_AKUMAI)
            {
                ApplyVoidLoot(creature);    // a fresh body starts unlit
                // The wreath is read at her spawn (D8H): the Reliquary's poll only runs while its grid does.
                TheVoidRework::SyncWreath(creature, TheVoid::WreathWanted(Heroic(), _voidArmed, Slot(SLOT_AKUMAI)),
                    "spawn");
            }
        }

        void OnUnitDeath(Unit* unit) override
        {
            InstanceScript::OnUnitDeath(unit);
            if (unit && _waveUnits.erase(unit->GetGUID()))
                CheckPortal("death");
        }

        void OnGameObjectCreate(GameObject* go) override
        {
            InstanceScript::OnGameObjectCreate(go);

            switch (go->GetEntry())
            {
                case GO_FIRE_OF_AKUMAI_1:
                case GO_FIRE_OF_AKUMAI_2:
                case GO_FIRE_OF_AKUMAI_3:
                case GO_FIRE_OF_AKUMAI_4:
                {
                    uint32 const index = FireDataOf(go->GetEntry()) - DATA_FIRE_1;
                    _fireGos[index] = go->GetGUID();
                    if (_fires[index] == DONE)
                        ShowFireLit(go);
                    break;
                }
                case GO_SHRINE_OF_GELIHAST:
                    _shrineGo = go->GetGUID();
                    if (ShrineUsable(_shrine, Slot(SLOT_GELIHAST)))
                        go->RemoveGameObjectFlag(GO_FLAG_NOT_SELECTABLE);
                    break;
                case GO_ALTAR_OF_THE_DEEPS:
                    _altarGo = go->GetGUID();
                    if (AltarUsable(_akumaiDead, Slot(SLOT_AKUMAI)))
                        go->RemoveGameObjectFlag(GO_FLAG_NOT_SELECTABLE);
                    break;
                case GO_PORTAL_OF_AKUMAI:
                    _portalGo = go->GetGUID();
                    if (PortalOpen(_akumaiEvent))
                        HandleGameObject(ObjectGuid::Empty, true, go);
                    break;
                case GO_TWILIGHT_RELIQUARY:
                    _reliquaryGo = go->GetGUID();
                    RefreshReliquary(go);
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
            uint32 const before = id < kBossCount ? Slot(id) : uint32(TO_BE_DECIDED);
            // RB-63: a DONE slot stays DONE (BossAI::_Reset writes NOT_STARTED on every reset); only the GM's
            // `.dbtest bfd slot` reopens it. Load and Settle go through the base.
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
                case SLOT_GELIHAST:
                    if (state == DONE)
                        SetShrine("gelihast");
                    break;
                case SLOT_KELRIS:
                    RefreshReliquary();
                    break;
                case SLOT_AKUMAI:
                    OnAkumaiState(before, uint32(state));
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
                case DATA_SHRINE:
                    if (StockDataWrite(_shrine, data))
                        SetShrine("data");
                    return;
                case DATA_FIRE_1:
                case DATA_FIRE_2:
                case DATA_FIRE_3:
                case DATA_FIRE_4:
                {
                    uint32& fire = _fires[type - DATA_FIRE_1];
                    if (!StockDataWrite(fire, data))
                    {
                        DungeonKit::LogMechanic(kLogDungeon, "fires", "refused", Acore::StringFormat(
                            "fire {} value {} (lit {})", type, data, fire == DONE ? 1 : 0));
                        return;
                    }
                    fire = DONE;
                    // The wave is summoned by the same SmartAI right after this write: the portal is checked at the
                    // waves' deaths and by the watch, never here.
                    DungeonKit::LogMechanic(kLogDungeon, "fires", "lit", Acore::StringFormat("fire={} lit={}", type,
                        LitCount()));
                    SaveToDB();
                    return;
                }
                case DATA_AKUMAI_EVENT:
                    if (StockDataWrite(_akumaiEvent, data))
                        OpenPortal("data");
                    return;
                case DATA_AKUMAI_DEAD:
                    if (StockDataWrite(_akumaiDead, data))
                        SetAkumaiDead("data");
                    return;
                case DATA_VOID_ARMED:
                    SetVoidFromReliquary(data);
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
                case DATA_GM_VOID:
                    if (!GmVoidAllowed(Heroic(), Slot(SLOT_AKUMAI), data))
                        return;
                    _voidArmed = data ? 1 : 0;
                    DungeonKit::LogMechanic(kLogDungeon, kVoidKey, "flag", Acore::StringFormat("{} (gm)", _voidArmed));
                    TheVoidRework::SyncWreath(Boss(SLOT_AKUMAI), TheVoid::WreathWanted(Heroic(), _voidArmed,
                        Slot(SLOT_AKUMAI)), "gm");
                    SaveToDB();
                    return;
                case DATA_GM_FIRES:
                    GmFires(data != 0);
                    return;
                case DATA_GM_RESET:
                    if (data)
                        GmReset();
                    return;
                case DATA_GM_SPAWN_BARON:
                    if (data)
                        GmSpawnBaron();
                    return;
                default:
                    return;
            }
        }

        uint32 GetData(uint32 type) const override
        {
            switch (type)
            {
                case DATA_SHRINE:
                    return _shrine;
                case DATA_FIRE_1:
                case DATA_FIRE_2:
                case DATA_FIRE_3:
                case DATA_FIRE_4:
                    return _fires[type - DATA_FIRE_1];
                case DATA_AKUMAI_EVENT:
                    return _akumaiEvent;
                case DATA_AKUMAI_DEAD:
                    return _akumaiDead;
                case DATA_VOID_ARMED:
                    return _voidArmed;
                case DATA_RELIQUARY_USED:
                    return _reliquaryUsed;
                case DATA_REQUIRED_DEATHS:
                    return uint32(_waveUnits.size());
                case DATA_VOID_PULL:
                    return _voidPull ? 1 : 0;
                case DATA_RELIQUARY_OPEN:
                    return ReliquaryOpen(Heroic(), Slot(SLOT_KELRIS), Slot(SLOT_AKUMAI)) ? 1 : 0;
                default:
                    return 0;
            }
        }

        ObjectGuid GetGuidData(uint32 type) const override
        {
            switch (type)
            {
                case kGuidPortal:
                    return _portalGo;
                case kGuidShrine:
                    return _shrineGo;
                case kGuidAltar:
                    return _altarGo;
                case kGuidReliquary:
                    return _reliquaryGo;
                default:
                    if (type >= kGuidFireBase && type < kGuidFireBase + kFireCount)
                        return _fireGos[type - kGuidFireBase];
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
            BfdSave save;
            for (uint32 i = 0; i < kBossCount; ++i)
                save.states[i] = Slot(i);
            save.shrine = _shrine;
            save.fires = _fires;
            save.akumaiEvent = _akumaiEvent;
            save.akumaiDead = _akumaiDead;
            save.voidArmed = _voidArmed;
            save.reliquaryUsed = _reliquaryUsed;
            return FormatBfdSave(save);
        }

        // Reads this script's "B F D R" string or the stock "BFD" one. Load runs before the map's objects are created;
        // an empty save never gets here (InstanceMap::CreateInstanceScript). An unknown string is ignored: Settle logs
        // the fresh start.
        void Load(char const* in) override
        {
            if (!in || !*in)
                return;

            BfdSave save;
            if (!ParseBfdSave(in, save, Heroic()))
            {
                _ignoredSave = in;
                return;
            }
            _loaded = !save.legacy;
            _legacyLoaded = save.legacy;
            _shrine = save.shrine;
            _fires = save.fires;
            _akumaiEvent = save.akumaiEvent;
            _akumaiDead = save.akumaiDead;
            _voidArmed = save.voidArmed;
            _reliquaryUsed = save.reliquaryUsed;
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

        Creature* Boss(uint32 slot) const
        {
            ObjectGuid const guid = InstanceScript::GetGuidData(kGuidBossBase + slot);
            return guid ? instance->GetCreature(guid) : nullptr;
        }

        GameObject* Go(ObjectGuid guid) const
        {
            return guid ? instance->GetGameObject(guid) : nullptr;
        }

        uint32 LitCount() const
        {
            uint32 lit = 0;
            for (uint32 const f : _fires)
                lit += f == DONE ? 1 : 0;
            return lit;
        }

        // The first Update (Load, if any, ran before it): every slot still TO_BE_DECIDED becomes NOT_STARTED (or DONE
        // from the completed-encounter mask on a fresh or legacy load) through the base's loading branch, so the first
        // live write saves and runs the switch. The portal is checked (a reload's lit fires have no waves left). Every
        // event restarts here (RB-2).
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
            if (states[SLOT_GELIHAST] == DONE)
                _shrine = DONE;
            if (states[SLOT_AKUMAI] == DONE)
                _akumaiDead = DONE;
            events.ScheduleEvent(EVENT_WATCH, Milliseconds(kWatchMs));
            DungeonKit::LogMechanic(kLogDungeon, "instance", "settle", Acore::StringFormat(
                "fresh={} legacy={} ignored-save='{}' seeded=0x{:02X} fires={} event={} shrine={} akumai-dead={} "
                "void={} reliquary-used={} heroic={}", (_loaded || _legacyLoaded) ? 0 : 1, _legacyLoaded ? 1 : 0,
                _ignoredSave, seeded, LitCount(), _akumaiEvent, _shrine, _akumaiDead, _voidArmed, _reliquaryUsed,
                Heroic() ? 1 : 0));
            CheckPortal("load");
            if (seeded || _legacyLoaded)
                SaveToDB();
        }

        void Watch()
        {
            // A wave unit that vanished without a death (a despawn, an unloaded grid) counts as cleared.
            for (auto it = _waveUnits.begin(); it != _waveUnits.end();)
            {
                Creature* unit = instance->GetCreature(*it);
                if (!unit || !unit->IsAlive())
                    it = _waveUnits.erase(it);
                else
                    ++it;
            }
            CheckPortal("watch");
            RefreshReliquary();
        }

        // ------------------------------------------------------------------------------------------------------------
        // The Fires of Aku'mai and the portal
        // ------------------------------------------------------------------------------------------------------------
        void ShowFireLit(GameObject* fire)
        {
            fire->SetGameObjectFlag(GO_FLAG_IN_USE);
            fire->SetGoState(GO_STATE_ACTIVE);
        }

        void CheckPortal(char const* why)
        {
            if (PortalOpenDue(_fires, _waveUnits.size(), _akumaiEvent))
                OpenPortal(why);
        }

        void OpenPortal(char const* why)
        {
            _akumaiEvent = DONE;
            if (GameObject* portal = Go(_portalGo))
                HandleGameObject(ObjectGuid::Empty, true, portal);
            DungeonKit::LogMechanic(kLogDungeon, "fires", "portal-open", why);
            SaveToDB();
        }

        // ------------------------------------------------------------------------------------------------------------
        // The shrine and the altar
        // ------------------------------------------------------------------------------------------------------------
        void SetShrine(char const* why)
        {
            bool const changed = _shrine != DONE;
            _shrine = DONE;
            if (GameObject* shrine = Go(_shrineGo))
                shrine->RemoveGameObjectFlag(GO_FLAG_NOT_SELECTABLE);
            if (changed)
            {
                DungeonKit::LogMechanic(kLogDungeon, "instance", "shrine-usable", why);
                SaveToDB();
            }
        }

        void SetAkumaiDead(char const* why)
        {
            bool const changed = _akumaiDead != DONE;
            _akumaiDead = DONE;
            if (GameObject* altar = Go(_altarGo))
                altar->RemoveGameObjectFlag(GO_FLAG_NOT_SELECTABLE);
            if (changed)
            {
                DungeonKit::LogMechanic(kLogDungeon, "instance", "altar-usable", why);
                SaveToDB();
            }
        }

        // ------------------------------------------------------------------------------------------------------------
        // The hard mode: The Void and the Twilight Reliquary
        // ------------------------------------------------------------------------------------------------------------
        // The Reliquary's GO script (D8H) refused bots and checked the user; this is the instance's half.
        void SetVoidFromReliquary(uint32 data)
        {
            uint32 const wanted = data ? 1 : 0;
            if (!VoidArmAllowed(Heroic(), Slot(SLOT_KELRIS), Slot(SLOT_AKUMAI), _voidArmed, wanted))
            {
                DungeonKit::LogMechanic(kLogDungeon, kVoidKey, "arm-refused", Acore::StringFormat(
                    "wanted={} heroic={} flag={} kelris={} akumai={}", wanted, Heroic() ? 1 : 0, _voidArmed,
                    Slot(SLOT_KELRIS), Slot(SLOT_AKUMAI)));
                return;
            }
            _voidArmed = wanted;
            if (wanted)
                _reliquaryUsed = 1;
            DungeonKit::LogMechanic(kLogDungeon, kVoidKey, wanted ? "armed" : "disarmed", "reliquary");
            SaveToDB();
        }

        // Selectable only while the Reliquary is open (heroic, Kelris DONE, Aku'mai neither fighting nor DONE).
        void RefreshReliquary(GameObject* reliquary = nullptr)
        {
            if (!reliquary)
                reliquary = Go(_reliquaryGo);
            if (!reliquary)
                return;
            bool const open = ReliquaryOpen(Heroic(), Slot(SLOT_KELRIS), Slot(SLOT_AKUMAI));
            bool const flagged = reliquary->HasGameObjectFlag(GO_FLAG_NOT_SELECTABLE);
            if (open && flagged)
                reliquary->RemoveGameObjectFlag(GO_FLAG_NOT_SELECTABLE);
            else if (!open && !flagged)
                reliquary->SetGameObjectFlag(GO_FLAG_NOT_SELECTABLE);
        }

        void ApplyVoidLoot(Creature* akumai = nullptr)
        {
            if (!akumai)
                akumai = Boss(SLOT_AKUMAI);
            if (akumai && akumai->IsAlive())
                DungeonKit::SetHardModeLoot(akumai, VoidLootLit(_voidPull, Slot(SLOT_AKUMAI)));
        }

        void OnAkumaiState(uint32 before, uint32 state)
        {
            switch (state)
            {
                case IN_PROGRESS:
                    _voidPull = VoidPull(Heroic(), _voidArmed);
                    ApplyVoidLoot();
                    RefreshReliquary();
                    DungeonKit::LogMechanic(kLogDungeon, kVoidKey, "pull", Acore::StringFormat("armed={} flag={} "
                        "heroic={}", _voidPull ? 1 : 0, _voidArmed, Heroic() ? 1 : 0));
                    break;
                case DONE:
                    _voidArmed = 0;     // spent: slot 7 DONE ends every arming
                    if (_akumaiEvent != DONE)
                        OpenPortal("akumai");   // her stock SmartAI wrote data 5 at her death
                    SetAkumaiDead("akumai");
                    RefreshReliquary();
                    SaveToDB();
                    break;
                default:
                    // A wipe (NOT_STARTED / FAIL from IN_PROGRESS): the flag holds; her reset body is unlit until the
                    // next pull decides again.
                    if (before == IN_PROGRESS)
                    {
                        _voidPull = false;
                        ApplyVoidLoot();
                        RefreshReliquary();
                    }
                    break;
            }
        }

        // ------------------------------------------------------------------------------------------------------------
        // GM (`.dbtest bfd`)
        // ------------------------------------------------------------------------------------------------------------
        void ResetFireGos()
        {
            for (ObjectGuid const& guid : _fireGos)
                if (GameObject* fire = Go(guid))
                {
                    fire->RemoveGameObjectFlag(GO_FLAG_IN_USE);
                    fire->SetGoState(GO_STATE_READY);
                }
            if (GameObject* portal = Go(_portalGo))
                HandleGameObject(ObjectGuid::Empty, false, portal);
        }

        void GmFires(bool lit)
        {
            if (lit)
            {
                _fires.fill(DONE);
                for (ObjectGuid const& guid : _fireGos)
                    if (GameObject* fire = Go(guid))
                        ShowFireLit(fire);
                DungeonKit::LogMechanic(kLogDungeon, "fires", "gm", "all lit");
                CheckPortal("gm");
            }
            else
            {
                _fires.fill(NOT_STARTED);
                _akumaiEvent = NOT_STARTED;
                ResetFireGos();
                DungeonKit::LogMechanic(kLogDungeon, "fires", "gm", "all unlit, portal closed");
            }
            SaveToDB();
        }

        void GmSpawnBaron()
        {
            if (Slot(SLOT_BARON) == DONE)
            {
                _gmSlotWrite = true;
                SetBossState(SLOT_BARON, NOT_STARTED);
                _gmSlotWrite = false;
            }
            instance->ForceCreatureRespawn(kBaronSpawnGuid);      // RB-20
            DungeonKit::LogMechanic(kLogDungeon, "instance", "spawn", "baron (gm)");
        }

        void GmReset()
        {
            _voidArmed = 0;
            _reliquaryUsed = 0;
            _voidPull = false;
            _shrine = NOT_STARTED;
            _fires.fill(NOT_STARTED);
            _akumaiEvent = NOT_STARTED;
            _akumaiDead = NOT_STARTED;
            ResetFireGos();
            if (GameObject* shrine = Go(_shrineGo))
                shrine->SetGameObjectFlag(GO_FLAG_NOT_SELECTABLE);
            if (GameObject* altar = Go(_altarGo))
                altar->SetGameObjectFlag(GO_FLAG_NOT_SELECTABLE);
            for (uint32 id = 0; id < kBossCount; ++id)
                if (Slot(id) != NOT_STARTED)
                    InstanceScript::SetBossState(id, NOT_STARTED);
            ApplyVoidLoot();
            RefreshReliquary();
            for (BossSpawn const& spawn : kBossSpawns)
                instance->ForceCreatureRespawn(spawn.guid);     // RB-20: a dead stock boss comes back
            DungeonKit::LogMechanic(kLogDungeon, "instance", "reset", "gm");
            SaveToDB();
        }

        EventMap events;
        bool _settled = false;
        bool _loaded = false;           // a "BFDR" save was read
        bool _legacyLoaded = false;     // a stock "BFD" save was read
        bool _gmSlotWrite = false;
        std::string _ignoredSave;
        // Saved run data
        uint32 _shrine = NOT_STARTED;
        std::array<uint32, kFireCount> _fires{};
        uint32 _akumaiEvent = NOT_STARTED;
        uint32 _akumaiDead = NOT_STARTED;
        uint32 _voidArmed = 0;
        uint32 _reliquaryUsed = 0;
        // This map's life
        bool _voidPull = false;
        std::set<ObjectGuid> _waveUnits;
        std::array<ObjectGuid, kFireCount> _fireGos;
        ObjectGuid _portalGo;
        ObjectGuid _shrineGo;
        ObjectGuid _altarGo;
        ObjectGuid _reliquaryGo;
    };

    InstanceScript* GetInstanceScript(InstanceMap* map) const override
    {
        return new instance_blackfathom_deeps_rework_InstanceMapScript(map);
    }
};

void AddSC_instance_blackfathom_deeps_rework()
{
    new instance_blackfathom_deeps_rework();
}
