/*
 * mod-dungeon-bosses, Sunken Temple (map 109): the rework instance (WP-S0; handoff section 3.2). It is registered
 * under the stock name "instance_sunken_temple": modules load after the core scripts, so this replaces the stock
 * script and instance_template 109 is untouched (the stock files stay as they are, section 3.1). The pure rules are
 * SunkenTempleRework.h.
 *
 * Mirrored stock code (AGENTS.md credit rule): the stock instance (src/server/scripts/EasternKingdoms/SunkenTemple/
 * instance_sunken_temple.cpp and sunken_temple.h; Kitzunu, Kargatum, Francesco Borzi, Yehonal, Winfidonarleyan,
 * Benjamin Jackson and others, see the STAGE-S0 report) is carried by hand, not copied: its save "S T R ..." (read
 * here as a legacy string), the statue light 148937 over a lit statue, the Shade made unselectable until Jammal'an's
 * death (here: until slot 3 is DONE, also after a reload, FS flag 1), the Idol of Hakkar 148838 at the stock point and
 * made selectable once Atal'alarion is DONE, and the statues' stock SmartAI punishments. Dropped (FF F2): the
 * dragonkin pull at the Shade's aggro (data 12), the forcefield and the Defender gate (data 11), the Idol at statue
 * phase 6. The stock spell scripts Hex of Jammal'an and Awaken the Soulflayer are replaced by inert ones under their
 * stock names (the Hex is D4's to rebuild, the egg path is gone: D5's start object). The area trigger
 * at_malfurion_stormrage (4016) stays the stock one.
 *
 *   slots          17: the 9 DungeonEncounter bits (4 unused), the six Defenders, the two hard mode kills. DONE stays
 *                  DONE (RB-63): only `.dbtest sunk slot` reopens one. The DB bosses stay down while DONE.
 *   encounter 488  credited by spell 224500 at slot 3 DONE (D4 writes it at the second death, rule 149, section 7 #5).
 *   the Shade      unselectable until slot 3 is DONE (at create and at the DONE).
 *   flags          IMMUNE_TO_PC cleared on 5271, 5273, 5710, 5711 and the lair's Atal'ai Priest (5269 and its map-109
 *                  copy 302226, spawn 39745: R-1 FW M1) at create and by the watch (FS flag 11).
 *   the font       GM-1: the Essence Font's GO_FLAG_INTERACT_COND is off on heroic while DATA_SHADE_HM_OPEN holds (the
 *                  hard mode's gossip is reachable), on otherwise (stock): RefreshFont at create, Settle, the watch,
 *                  every Shade state change and the GM reset.
 *   statues        go_sunk_atalai_statue sends SetGuidData(120 + statue, player); UseStatue decides (usable once its
 *                  Defender is DONE, the ring-once order 2, 5, 3, 1, 4, 6, bots refused); a right statue lights and
 *                  saves the step; the sixth right one on heroic arms The Wardens Return; a wrong one casts its stock
 *                  punishment. Statue state rebuilds at create (lights, selectability; RB-2).
 *   the Idol       at Atal'alarion's death point on every difficulty (rule 161); after a reload while DONE at the stock
 *                  point; selectable.
 *   hard modes     Wake the Dreamer: the Essence Font's gossip (D6H) sends SetGuidData(110, player); the instance
 *                  re-checks ShadeHardModeCheck and toggles the saved flag. The Wardens Return: the sixth statue. At
 *                  each boss's pull (IN_PROGRESS) the pull is the hard mode when armed on heroic; the loot bit is lit
 *                  then (rule 1). At a hard mode kill the instance writes the kill slot (15 / 16) and clears the flag.
 *                  A wipe keeps both flags.
 *   the egg        F-Q: an entering holder of The God Hakkar gets his Egg of Hakkar filled once slot 7 is DONE (the
 *                  catch-up for one off the map at the Avatar's death; OnPlayerEnter, SunkenTempleShared FillEgg).
 *   save           "S T R R" + the 17 states + 5 extras (the statue step, both flags and their armers). A stock "STR"
 *                  save is mapped (SunkenTempleRework.h ParseSunkSave); slots the completed-encounter mask marks are
 *                  seeded DONE (a fresh or legacy load).
 *
 * Every event restarts at the first Update (Settle) and the 2 s watch (RB-2). Log lines: "sunken-temple-build
 * instance <what> ...", "... atalhm ..." and "... shadehm ...".
 */

#include "AvatarOfHakkarLogic.h"
#include "Chat.h"
#include "Creature.h"
#include "CreatureAI.h"
#include "DungeonKit.h"
#include "DungeonKitWings.h"
#include "EventMap.h"
#include "GameObject.h"
#include "GameObjectAI.h"
#include "InstanceMapScript.h"
#include "InstanceScript.h"
#include "Log.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "ScriptedCreature.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "StringFormat.h"
#include "SunkenTempleRework.h"
#include "SunkenTempleShared.h"
#include <array>
#include <cmath>
#include <optional>
#include <set>
#include <string>

using namespace SunkenTempleRework;

static_assert(DungeonKit::State::NotStarted == NOT_STARTED && DungeonKit::State::InProgress == IN_PROGRESS
    && DungeonKit::State::Fail == FAIL && DungeonKit::State::Done == DONE
    && DungeonKit::State::Special == SPECIAL && DungeonKit::State::ToBeDecided == TO_BE_DECIDED,
    "DungeonKitState.h mirrors InstanceScript.h's EncounterState");
static_assert(kMapSunkenTemple == MAP_SUNKEN_TEMPLE, "map 109");

namespace
{
    char constexpr kLog[] = "module.dungeonbosses";

    // The spawned units the instance names (never summoned: cpp-scripts.md, the ObjectData pitfall). The Avatar is
    // summoned (D5): tracked by guid.
    ObjectData const creatureData[] =
    {
        { NPC_ATALALARION,          kGuidBossBase + SLOT_ATALALARION        },
        { NPC_DREAMSCYTHE,          kGuidBossBase + SLOT_DREAMSCYTHE        },
        { NPC_WEAVER,               kGuidBossBase + SLOT_WEAVER             },
        { NPC_JAMMALAN,             kGuidBossBase + SLOT_JAMMALAN           },
        { NPC_MORPHAZ,              kGuidBossBase + SLOT_MORPHAZ            },
        { NPC_HAZZAS,               kGuidBossBase + SLOT_HAZZAS             },
        { NPC_SHADE_OF_ERANIKUS,    kGuidBossBase + SLOT_SHADE              },
        { NPC_GASHER,               kGuidBossBase + SLOT_DEFENDER_FIRST + 0 },
        { NPC_ZULLOR,               kGuidBossBase + SLOT_DEFENDER_FIRST + 1 },
        { NPC_ZOLO,                 kGuidBossBase + SLOT_DEFENDER_FIRST + 2 },
        { NPC_LORO,                 kGuidBossBase + SLOT_DEFENDER_FIRST + 3 },
        { NPC_HUKKU,                kGuidBossBase + SLOT_DEFENDER_FIRST + 4 },
        { NPC_MIJAN,                kGuidBossBase + SLOT_DEFENDER_FIRST + 5 },
        { NPC_OGOM,                 kGuidOgom                               },
        { 0,                        0                                       }
    };

    ObjectData const gameObjectData[] =
    {
        { GO_ESSENCE_FONT,          kGuidEssenceFont        },
        { GO_ALTAR_OF_HAKKAR,       kGuidAltar              },
        { GO_ATALAI_STATUE_FIRST,   kGuidStatueBase + 0     },
        { GO_ATALAI_STATUE_FIRST + 1, kGuidStatueBase + 1   },
        { GO_ATALAI_STATUE_FIRST + 2, kGuidStatueBase + 2   },
        { GO_ATALAI_STATUE_FIRST + 3, kGuidStatueBase + 3   },
        { GO_ATALAI_STATUE_FIRST + 4, kGuidStatueBase + 4   },
        { GO_ATALAI_STATUE_FIRST + 5, kGuidStatueBase + 5   },
        { 0,                        0                       }
    };

    enum SunkInstanceEvents
    {
        EVENT_WATCH = 1,        // every kWatchMs: the Idol, the cleared flags, the Shade's gate, the statues
    };

    uint32 constexpr kWatchMs = 2000;
}

class instance_sunken_temple_rework : public InstanceMapScript
{
public:
    instance_sunken_temple_rework() : InstanceMapScript(kInstanceScriptName, MAP_SUNKEN_TEMPLE) { }

    struct instance_sunken_temple_rework_InstanceMapScript : public InstanceScript
    {
        explicit instance_sunken_temple_rework_InstanceMapScript(Map* map) : InstanceScript(map)
        {
            SetHeaders(kSaveHeader);
            SetBossNumber(kBossCount);
            LoadObjectData(creatureData, gameObjectData);
            // RB-63: the DB bosses stay down on the dynamic respawn path while their slot is DONE.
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
                case NPC_SHADE_OF_ERANIKUS:
                    RefreshShadeGate(creature);
                    ApplyHardModeLoot(creature, _shadeHmPull, SLOT_SHADE);     // a fresh body starts unlit
                    break;
                case NPC_ATALALARION:
                    ApplyHardModeLoot(creature, _atalHmPull, SLOT_ATALALARION);
                    break;
                case NPC_ATALAI_DEATHWALKER:
                case NPC_ATALAI_HIGH_PRIEST:
                case NPC_ATALAI_PRIEST:
                case NPC_ATALAI_PRIEST_CLONE:
                    _clearedTrash.insert(creature->GetGUID());
                    ClearImmuneToPc(creature);
                    break;
                case NPC_JAMMALAN:
                case NPC_OGOM:
                    ClearImmuneToPc(creature);
                    break;
                case NPC_AVATAR_OF_HAKKAR:
                    _avatar = creature->GetGUID();
                    break;
                default:
                    break;
            }
        }

        void OnUnitDeath(Unit* unit) override
        {
            InstanceScript::OnUnitDeath(unit);
            // The Idol stands where he fell (rule 161); the slot's DONE follows this call. A forced despawn also runs
            // this: only the point is kept, never a state.
            if (unit && unit->IsCreature() && unit->GetEntry() == NPC_ATALALARION)
                _atalFell = Position(unit->GetPositionX(), unit->GetPositionY(), unit->GetPositionZ(),
                    unit->GetOrientation());
        }

        // F-Q (Q-BATCH #4 A): the Egg of Hakkar catch-up. A holder of The God Hakkar who was off the map at the
        // Avatar's death (released to the graveyard, logged out) or took the quest later is filled as he enters, once
        // slot 7 is DONE (AvatarOfHakkarLogic.h Egg::CatchUpFill; SunkenTempleShared FillEgg decides per player). Only
        // the entering player, on this map: never another map's player.
        void OnPlayerEnter(Player* player) override
        {
            InstanceScript::OnPlayerEnter(player);
            if (!player || !AvatarOfHakkar::Egg::CatchUpFill(Slot(SLOT_AVATAR) == DONE, player->FindMap() == instance))
                return;
            if (FillEgg(player))
                DungeonKit::LogMechanic(kLogDungeon, kKeyInstance, "egg-filled", Acore::StringFormat(
                    "catch-up player={}", player->GetName()));
        }

        void OnGameObjectCreate(GameObject* go) override
        {
            InstanceScript::OnGameObjectCreate(go);

            switch (go->GetEntry())
            {
                case GO_IDOL_OF_HAKKAR:
                    if (Slot(SLOT_ATALALARION) == DONE)
                        go->RemoveGameObjectFlag(GO_FLAG_NOT_SELECTABLE);
                    break;
                case GO_FORCEFIELD:
                    // Hidden by the S0 rev (spawnMask 0); a stray spawn stands open (FF F2).
                    go->SetGoState(GO_STATE_ACTIVE);
                    break;
                case GO_ESSENCE_FONT:
                    RefreshFont(go, "create");
                    break;
                default:
                    if (uint32 const statue = StatueOfEntry(go->GetEntry()))
                        RefreshStatue(statue, go);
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
            // `.dbtest sunk slot` reopens it. Slot 4 has no encounter: it never changes.
            if (id < kBossCount && (id == SLOT_UNUSED || !BossStateChangeAllowed(before, uint32(state), _gmSlotWrite)))
            {
                LOG_DEBUG(kLog, "{} instance: refused slot {} ({}) {} -> {}", kLogDungeon, id, kBossNames[id], before,
                    uint32(state));
                return false;
            }
            // Loading, or a slot's first write: the base stores it onto TO_BE_DECIDED and returns false, so nothing
            // below fires from it. The base saves before the code below runs; every branch that changes saved data
            // saves again (RB-2).
            if (!InstanceScript::SetBossState(id, state))
                return false;

            switch (id)
            {
                case SLOT_JAMMALAN:
                    if (state == DONE)
                        OnJammalanDone();
                    break;
                case SLOT_ATALALARION:
                    OnAtalalarionState(before, uint32(state));
                    break;
                case SLOT_SHADE:
                    OnShadeState(before, uint32(state));
                    break;
                default:
                    if (IsDefenderSlot(id) && (state == DONE || before == DONE))
                    {
                        DungeonKit::LogMechanic(kLogDungeon, kKeyInstance, "defender", Acore::StringFormat(
                            "{} {} (statue {}) dead={}", kBossNames[id], state == DONE ? "done" : "reopened",
                            id - SLOT_DEFENDER_FIRST + 1, CountBits(DefendersMask())));
                        RefreshStatues();
                    }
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
                case DATA_STOCK_HAKKAR_EVENT:
                    // A stock writer of the Hakkar event (until D5 drops it): mirrored for its stock readers.
                    _stockHakkar = data;
                    return;
                case DATA_GM_SLOT:
                {
                    uint32 const slot = data >> 8;
                    uint32 const state = data & 0xFF;
                    if (slot >= kBossCount || slot == SLOT_UNUSED || state >= TO_BE_DECIDED)
                        return;

                    _gmSlotWrite = true;
                    SetBossState(slot, EncounterState(state));
                    _gmSlotWrite = false;
                    DungeonKit::LogMechanic(kLogDungeon, kKeyInstance, "gm-slot", Acore::StringFormat(
                        "slot={} state={}", slot, state));
                    return;
                }
                case DATA_GM_SHADE_HM:
                    if (!GmShadeHardModeAllowed(Heroic(), Slot(SLOT_SHADE), data))
                        return;
                    _shadeHmArmed = data ? 1 : 0;
                    _shadeHmArmer.Clear();
                    DungeonKit::LogMechanic(kLogDungeon, kKeyShadeHardMode, "flag", Acore::StringFormat("{} (gm)",
                        _shadeHmArmed));
                    SaveToDB();
                    return;
                case DATA_GM_ATAL_HM:
                    if (!GmAtalHardModeAllowed(Heroic(), Slot(SLOT_ATALALARION), data))
                        return;
                    _atalHmArmed = data ? 1 : 0;
                    _atalHmArmer.Clear();
                    DungeonKit::LogMechanic(kLogDungeon, kKeyAtalHardMode, "flag", Acore::StringFormat("{} (gm)",
                        _atalHmArmed));
                    SaveToDB();
                    return;
                case DATA_GM_STATUE_STEP:
                    _statueStep = std::min(data, kStatueCount);
                    DungeonKit::LogMechanic(kLogDungeon, kKeyInstance, "statue-step", Acore::StringFormat("{} (gm)",
                        _statueStep));
                    RefreshStatues();
                    SaveToDB();
                    return;
                case DATA_GM_RESET:
                    if (data)
                        GmReset();
                    return;
                default:
                    return;     // the stock ids 0, 1, 10, 11, 12: the build's state answers them (FS 1.3)
            }
        }

        uint32 GetData(uint32 type) const override
        {
            switch (type)
            {
                case DATA_STOCK_ATAL_ALARION:
                    return StockEncounterValue(Slot(SLOT_ATALALARION));
                case DATA_STOCK_JAMMAL_AN:
                    return StockEncounterValue(Slot(SLOT_JAMMALAN));
                case DATA_STOCK_HAKKAR_EVENT:
                    return Slot(SLOT_AVATAR) == DONE ? uint32(DONE) : _stockHakkar;
                case DATA_STOCK_STATUES:
                case DATA_STATUE_STEP:
                    return _statueStep;
                case DATA_STOCK_DEFENDER_KILLED:
                    return CountBits(DefendersMask());
                case DATA_DEFENDERS_DEAD:
                    return DefendersMask();
                case DATA_SHADE_HM_ARMED:
                    return _shadeHmArmed;
                case DATA_SHADE_HM_PULL:
                    return _shadeHmPull ? 1 : 0;
                case DATA_ATAL_HM_ARMED:
                    return _atalHmArmed;
                case DATA_ATAL_HM_PULL:
                    return _atalHmPull ? 1 : 0;
                case DATA_SHADE_SELECTABLE:
                    return ShadeSelectable(Slot(SLOT_JAMMALAN)) ? 1 : 0;
                case DATA_IDOL_SHOWN:
                    return IdolPresent() ? 1 : 0;
                case DATA_SHADE_HM_OPEN:
                    return ShadeHardModeOpen(Heroic(), Slot(SLOT_SHADE)) ? 1 : 0;
                default:
                    return 0;
            }
        }

        void SetGuidData(uint32 type, ObjectGuid data) override
        {
            if (type == DATA_SHADE_HM_TOGGLE)
                ToggleShadeHardMode(data);
            else if (type > DATA_STATUE_USE_BASE && type <= DATA_STATUE_USE_BASE + kStatueCount)
                StatueClicked(type - DATA_STATUE_USE_BASE, data);
        }

        ObjectGuid GetGuidData(uint32 type) const override
        {
            switch (type)
            {
                case kGuidIdol:
                    return _idol;
                case kGuidShadeHmArmer:
                    return _shadeHmArmer;
                case kGuidAtalHmArmer:
                    return _atalHmArmer;
                case kGuidBossBase + SLOT_AVATAR:
                    return _avatar;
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
                if (eventId == EVENT_WATCH)
                {
                    Watch();
                    events.ScheduleEvent(EVENT_WATCH, Milliseconds(kWatchMs));
                }
            }
        }

        // ------------------------------------------------------------------------------------------------------------
        // Save
        // ------------------------------------------------------------------------------------------------------------
        std::string GetSaveData() override
        {
            SunkSave save;
            for (uint32 i = 0; i < kBossCount; ++i)
                save.states[i] = Slot(i);
            save.statueStep = _statueStep;
            save.shadeHmArmed = _shadeHmArmed;
            save.shadeHmArmer = _shadeHmArmed ? uint32(_shadeHmArmer.GetCounter()) : 0;
            save.atalHmArmed = _atalHmArmed;
            save.atalHmArmer = _atalHmArmed ? uint32(_atalHmArmer.GetCounter()) : 0;
            return FormatSunkSave(save);
        }

        // Reads this script's "S T R R" string or the stock "S T R" one. Load runs before the map's objects are
        // created; an unknown string is ignored (Settle logs the fresh start).
        void Load(char const* in) override
        {
            if (!in || !*in)
                return;

            SunkSave save;
            if (!ParseSunkSave(in, save, Heroic()))
            {
                _ignoredSave = in;
                return;
            }
            _loaded = !save.legacy;
            _legacyLoaded = save.legacy;
            _statueStep = save.statueStep;
            _shadeHmArmed = save.shadeHmArmed;
            if (save.shadeHmArmer)
                _shadeHmArmer = ObjectGuid::Create<HighGuid::Player>(save.shadeHmArmer);
            _atalHmArmed = save.atalHmArmed;
            if (save.atalHmArmer)
                _atalHmArmer = ObjectGuid::Create<HighGuid::Player>(save.atalHmArmer);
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

        uint32 DefendersMask() const
        {
            uint32 mask = 0;
            for (uint32 i = 0; i < kStatueCount; ++i)
                if (Slot(SLOT_DEFENDER_FIRST + i) == DONE)
                    mask |= 1u << i;
            return mask;
        }

        // GM-1: the font's click on heroic while the hard mode can be armed (FontInteractOpen), stock otherwise. Logs a
        // change only (the watch calls it every 2 s).
        void RefreshFont(GameObject* font, char const* why)
        {
            if (!font)
                font = GetGameObject(kGuidEssenceFont);
            if (!font)
                return;
            bool const open = FontInteractOpen(Heroic(), Slot(SLOT_SHADE));
            bool const flagged = font->HasGameObjectFlag(GO_FLAG_INTERACT_COND);
            if (open == !flagged)
                return;
            if (open)
                font->RemoveGameObjectFlag(GO_FLAG_INTERACT_COND);
            else
                font->SetGameObjectFlag(GO_FLAG_INTERACT_COND);
            DungeonKit::LogMechanic(kLogDungeon, kKeyShadeHardMode, "font", Acore::StringFormat(
                "interact={} why={} heroic={} shade={}", open ? "open" : "quest-only", why, Heroic() ? 1 : 0,
                Slot(SLOT_SHADE)));
        }

        static void ClearImmuneToPc(Creature* creature)
        {
            if (creature && creature->HasUnitFlag(UNIT_FLAG_IMMUNE_TO_PC))
                creature->RemoveUnitFlag(UNIT_FLAG_IMMUNE_TO_PC);
        }

        // The first Update (Load, if any, ran before it): every slot still TO_BE_DECIDED becomes NOT_STARTED (or DONE
        // from the completed-encounter mask on a fresh or legacy load) through the base's loading branch, so the first
        // live write saves and runs the switch. Every rule restarts here (RB-2).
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
            // A seeded kill ends its arming (SanitizeSunkSave's rule).
            if (states[SLOT_SHADE] == DONE && _shadeHmArmed)
            {
                _shadeHmArmed = 0;
                _shadeHmArmer.Clear();
            }
            if (states[SLOT_ATALALARION] == DONE && _atalHmArmed)
            {
                _atalHmArmed = 0;
                _atalHmArmer.Clear();
            }
            // Never lit past the dead Defenders (a legacy phase, a seeded or reopened Defender).
            uint32 const step = SanitizeStep(_statueStep, DefendersMask());
            bool const stepCut = step != _statueStep;
            _statueStep = step;
            RefreshShadeGate(nullptr);
            RefreshStatues();
            RefreshFont(nullptr, "settle");
            events.ScheduleEvent(EVENT_WATCH, Milliseconds(kWatchMs));
            DungeonKit::LogMechanic(kLogDungeon, kKeyInstance, "settle", Acore::StringFormat(
                "fresh={} legacy={} ignored-save='{}' seeded=0x{:03X} step={} defenders=0x{:02X} shadehm={} atalhm={} "
                "heroic={}", (_loaded || _legacyLoaded) ? 0 : 1, _legacyLoaded ? 1 : 0, _ignoredSave, seeded,
                _statueStep, DefendersMask(), _shadeHmArmed, _atalHmArmed, Heroic() ? 1 : 0));
            if (seeded || _legacyLoaded || stepCut)
                SaveToDB();
        }

        void Watch()
        {
            RefreshIdol("watch");
            RefreshShadeGate(nullptr);
            RefreshStatues();
            RefreshFont(nullptr, "watch");
            // FS flag 11: the stock gate kept these IMMUNE_TO_PC until the Defenders died; a reset body gets the
            // template's flags back.
            for (ObjectGuid const& guid : _clearedTrash)
                if (Creature* trash = instance->GetCreature(guid))
                    if (trash->IsAlive() && !trash->IsInCombat())
                        ClearImmuneToPc(trash);
            for (uint32 const id : { kGuidBossBase + SLOT_JAMMALAN, kGuidOgom })
                if (Creature* priest = GetCreature(id))
                    if (priest->IsAlive() && !priest->IsInCombat())
                        ClearImmuneToPc(priest);
        }

        // ------------------------------------------------------------------------------------------------------------
        // Jammal'an and Ogom: encounter 488's credit (rule 149) and the Shade's gate (rule 144)
        // ------------------------------------------------------------------------------------------------------------
        void OnJammalanDone()
        {
            Unit* source = GetCreature(kGuidBossBase + SLOT_JAMMALAN);
            if (!source)
                source = GetCreature(kGuidOgom);
            DungeonKit::CreditEncounterBySpell(instance, SPELL_JAMMALAN_CREDIT, source, kLogDungeon, kKeyJammalan);
            RefreshShadeGate(nullptr);
        }

        void RefreshShadeGate(Creature* shade)
        {
            if (!shade)
                shade = GetCreature(kGuidBossBase + SLOT_SHADE);
            if (!shade || !shade->IsAlive())
                return;

            bool const selectable = ShadeSelectable(Slot(SLOT_JAMMALAN));
            if (selectable == !shade->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE))
                return;
            if (selectable)
            {
                shade->RemoveUnitFlag(UNIT_FLAG_NOT_SELECTABLE);
                DungeonKit::LogMechanic(kLogDungeon, kKeyInstance, "shade-gate", "open");
            }
            else
                shade->SetUnitFlag(UNIT_FLAG_NOT_SELECTABLE);
        }

        // ------------------------------------------------------------------------------------------------------------
        // The statues (section 7 #8 A, rules 145, 160)
        // ------------------------------------------------------------------------------------------------------------
        void RefreshStatues()
        {
            for (uint32 statue = 1; statue <= kStatueCount; ++statue)
                RefreshStatue(statue, nullptr);
        }

        void RefreshStatue(uint32 statue, GameObject* go)
        {
            if (!go)
                go = GetGameObject(kGuidStatueBase + statue - 1);
            if (!go)
                return;

            bool const lit = StatueLit(statue, _statueStep);
            if (StatueSelectable(statue, DefendersMask(), _statueStep))
                go->RemoveGameObjectFlag(GO_FLAG_NOT_SELECTABLE);
            else
                go->SetGameObjectFlag(GO_FLAG_NOT_SELECTABLE);

            ObjectGuid& lightGuid = _lights[statue - 1];
            GameObject* light = lightGuid ? instance->GetGameObject(lightGuid) : nullptr;
            if (lit && !light)
            {
                if (GameObject* summoned = instance->SummonGameObject(GO_ATALAI_LIGHT, go->GetPositionX(),
                    go->GetPositionY(), go->GetPositionZ(), 0.f, 0.f, 0.f, 0.f, 0.f, 0))
                    lightGuid = summoned->GetGUID();
            }
            else if (!lit && light)
            {
                light->Delete();
                lightGuid.Clear();
            }
        }

        void StatueClicked(uint32 statue, ObjectGuid playerGuid)
        {
            Player* player = playerGuid ? ObjectAccessor::GetPlayer(instance, playerGuid) : nullptr;
            if (!player)
                return;

            bool const bot = IsBotPlayer(player);
            ArmCheck const arm = AtalHardModeArmCheck(Heroic(), Slot(SLOT_ATALALARION), _atalHmArmed != 0, bot,
                player->IsInCombat());
            StatueUse const use = UseStatue(statue, DefendersMask(), _statueStep, bot, Heroic(), arm);
            std::string const line = Acore::StringFormat("{} by {} -> {} (step {}, wanted {}, arm {})", statue,
                player->GetName(), StatueUseName(use), _statueStep, NextStatue(_statueStep), ArmCheckName(arm));
            // One line a use (R-1 FW nit 2): the arming use logs under the hard mode's key only.
            if (use != StatueUse::RightArms)
                DungeonKit::LogMechanic(kLogDungeon, kKeyInstance, "statue", line);

            switch (use)
            {
                case StatueUse::Right:
                case StatueUse::RightArms:
                    _statueStep = StepAfter(use, _statueStep);
                    if (use == StatueUse::RightArms)
                    {
                        _atalHmArmed = 1;
                        _atalHmArmer = playerGuid;
                        DungeonKit::LogMechanic(kLogDungeon, kKeyAtalHardMode, "armed", Acore::StringFormat(
                            "statue {}", line));
                    }
                    RefreshStatue(statue, nullptr);
                    SaveToDB();
                    break;
                case StatueUse::Wrong:
                    if (GameObject* go = GetGameObject(kGuidStatueBase + statue - 1))
                        go->CastSpell(player, StatuePunishment(statue));
                    break;
                case StatueUse::Busy:
                    ChatHandler(player->GetSession()).SendNotification("The statue will not answer while you fight.");
                    break;
                default:
                    break;
            }
        }

        // ------------------------------------------------------------------------------------------------------------
        // The Idol of Hakkar (rule 161)
        // ------------------------------------------------------------------------------------------------------------
        bool IdolPresent() const
        {
            GameObject const* idol = _idol ? instance->GetGameObject(_idol) : nullptr;
            return idol && idol->isSpawned();
        }

        void RefreshIdol(char const* why)
        {
            Point3 at = kIdolStock;
            if (_atalFell)
                at = Point3{ _atalFell->GetPositionX(), _atalFell->GetPositionY(), _atalFell->GetPositionZ(),
                    kIdolStock.o };
            if (!IdolDue(Slot(SLOT_ATALALARION), IdolPresent(), instance->IsGridLoaded(at.x, at.y)))
                return;

            GameObject* idol = instance->SummonGameObject(GO_IDOL_OF_HAKKAR, at.x, at.y, at.z, at.o, 0.f, 0.f,
                kIdolRotZ, kIdolRotW, 0);
            if (!idol)
            {
                LOG_ERROR(kLog, "{} instance: the Idol of Hakkar at ({:.1f}, {:.1f}, {:.1f}) failed", kLogDungeon,
                    at.x, at.y, at.z);
                return;
            }
            idol->RemoveGameObjectFlag(GO_FLAG_NOT_SELECTABLE);
            _idol = idol->GetGUID();
            DungeonKit::LogMechanic(kLogDungeon, kKeyInstance, "idol", Acore::StringFormat("{} at ({:.1f}, {:.1f})",
                why, at.x, at.y));
        }

        // ------------------------------------------------------------------------------------------------------------
        // The hard modes (section 3.7, rule 145)
        // ------------------------------------------------------------------------------------------------------------
        void ApplyHardModeLoot(Creature* boss, bool hardModePull, uint32 slot)
        {
            if (boss && boss->IsAlive())
                DungeonKit::SetHardModeLoot(boss, HardModeLootLit(hardModePull, Slot(slot)));
        }

        // The Essence Font's gossip (D6H) refused bots already; this is the instance's half (the same check again).
        void ToggleShadeHardMode(ObjectGuid playerGuid)
        {
            Player* player = playerGuid ? ObjectAccessor::GetPlayer(instance, playerGuid) : nullptr;
            bool const bot = !player || IsBotPlayer(player);
            ArmCheck const check = ShadeHardModeCheck(Heroic(), Slot(SLOT_SHADE), bot, player && player->IsInCombat());
            if (check != ArmCheck::Ok)
            {
                DungeonKit::LogMechanic(kLogDungeon, kKeyShadeHardMode, "toggle-refused", Acore::StringFormat(
                    "{} reason={} heroic={} flag={} shade={}", player ? player->GetName() : std::string("none"),
                    ArmCheckName(check), Heroic() ? 1 : 0, _shadeHmArmed, Slot(SLOT_SHADE)));
                return;
            }
            _shadeHmArmed = _shadeHmArmed ? 0 : 1;
            _shadeHmArmer = _shadeHmArmed ? playerGuid : ObjectGuid::Empty;
            DungeonKit::LogMechanic(kLogDungeon, kKeyShadeHardMode, _shadeHmArmed ? "armed" : "cleared",
                Acore::StringFormat("by {}", player->GetName()));
            SaveToDB();
        }

        void OnShadeState(uint32 before, uint32 state)
        {
            RefreshFont(nullptr, "shade-state");
            switch (state)
            {
                case IN_PROGRESS:
                    _shadeHmPull = HardModePull(Heroic(), _shadeHmArmed != 0);
                    ApplyHardModeLoot(GetCreature(kGuidBossBase + SLOT_SHADE), _shadeHmPull, SLOT_SHADE);
                    DungeonKit::LogMechanic(kLogDungeon, kKeyShadeHardMode, "pull", Acore::StringFormat(
                        "hardmode={} flag={} heroic={}", _shadeHmPull ? 1 : 0, _shadeHmArmed, Heroic() ? 1 : 0));
                    break;
                case DONE:
                    if (_shadeHmPull)
                        SetBossState(SLOT_HM_SHADE, DONE);
                    _shadeHmPull = false;
                    _shadeHmArmed = 0;
                    _shadeHmArmer.Clear();
                    SaveToDB();
                    break;
                default:
                    // A wipe: the flag holds; the reset body is unlit until the next pull decides again.
                    if (before == IN_PROGRESS)
                    {
                        _shadeHmPull = false;
                        ApplyHardModeLoot(GetCreature(kGuidBossBase + SLOT_SHADE), false, SLOT_SHADE);
                    }
                    break;
            }
        }

        void OnAtalalarionState(uint32 before, uint32 state)
        {
            switch (state)
            {
                case IN_PROGRESS:
                    _atalHmPull = HardModePull(Heroic(), _atalHmArmed != 0);
                    ApplyHardModeLoot(GetCreature(kGuidBossBase + SLOT_ATALALARION), _atalHmPull, SLOT_ATALALARION);
                    DungeonKit::LogMechanic(kLogDungeon, kKeyAtalHardMode, "pull", Acore::StringFormat(
                        "hardmode={} flag={} heroic={}", _atalHmPull ? 1 : 0, _atalHmArmed, Heroic() ? 1 : 0));
                    break;
                case DONE:
                    // The flag is spent by his death (section 7 #20: armed until he dies).
                    if (_atalHmPull)
                        SetBossState(SLOT_HM_ATALALARION, DONE);
                    _atalHmPull = false;
                    _atalHmArmed = 0;
                    _atalHmArmer.Clear();
                    if (!_atalFell)
                        if (Creature* body = GetCreature(kGuidBossBase + SLOT_ATALALARION))
                            _atalFell = Position(body->GetPositionX(), body->GetPositionY(), body->GetPositionZ(),
                                body->GetOrientation());
                    RefreshIdol("kill");
                    SaveToDB();
                    break;
                default:
                    if (before == IN_PROGRESS)
                    {
                        _atalHmPull = false;
                        ApplyHardModeLoot(GetCreature(kGuidBossBase + SLOT_ATALALARION), false, SLOT_ATALALARION);
                    }
                    break;
            }
        }

        // ------------------------------------------------------------------------------------------------------------
        // GM (`.dbtest sunk reset`)
        // ------------------------------------------------------------------------------------------------------------
        void GmReset()
        {
            _shadeHmArmed = 0;
            _shadeHmPull = false;
            _shadeHmArmer.Clear();
            _atalHmArmed = 0;
            _atalHmPull = false;
            _atalHmArmer.Clear();
            _statueStep = 0;
            _stockHakkar = 0;
            _atalFell.reset();
            if (GameObject* idol = _idol ? instance->GetGameObject(_idol) : nullptr)
                idol->Delete();
            _idol.Clear();
            for (uint32 id = 0; id < kBossCount; ++id)
                if (Slot(id) != NOT_STARTED)
                    InstanceScript::SetBossState(id, NOT_STARTED);
            RefreshStatues();
            RefreshShadeGate(nullptr);
            RefreshFont(nullptr, "gm-reset");
            for (BossSpawn const& spawn : kBossSpawns)
                instance->ForceCreatureRespawn(spawn.guid);     // RB-20: a dead stock boss comes back
            DungeonKit::LogMechanic(kLogDungeon, kKeyInstance, "reset", "gm");
            SaveToDB();
        }

        EventMap events;
        bool _settled = false;
        bool _loaded = false;           // a "STRR" save was read
        bool _legacyLoaded = false;     // a stock "STR" save was read
        bool _gmSlotWrite = false;
        std::string _ignoredSave;
        // Saved run data
        uint32 _statueStep = 0;
        uint32 _shadeHmArmed = 0;
        ObjectGuid _shadeHmArmer;       // saved as its counter while armed
        uint32 _atalHmArmed = 0;
        ObjectGuid _atalHmArmer;        // saved as its counter while armed
        // This map's life
        bool _shadeHmPull = false;
        bool _atalHmPull = false;
        uint32 _stockHakkar = 0;
        std::optional<Position> _atalFell;
        ObjectGuid _idol;
        ObjectGuid _avatar;
        std::array<ObjectGuid, kStatueCount> _lights{};
        std::set<ObjectGuid> _clearedTrash;
    };

    InstanceScript* GetInstanceScript(InstanceMap* map) const override
    {
        return new instance_sunken_temple_rework_InstanceMapScript(map);
    }
};

// ---------------------------------------------------------------------------------------------------------------------
// The six Atal'ai statues (148830-148835): S0's C++ in place of the stock SmartAI (the S0 rev clears AIName and binds
// this script). A click goes to the instance (SetGuidData(120 + statue, player)); the default use never runs.
// ---------------------------------------------------------------------------------------------------------------------
struct go_sunk_atalai_statue : public GameObjectAI
{
    explicit go_sunk_atalai_statue(GameObject* go) : GameObjectAI(go) { }

    // GameObject::Use (reportUse false) acts; the client's report-use call (true) only stops the default.
    bool GossipHello(Player* player, bool reportUse) override
    {
        if (reportUse || !player)
            return true;

        uint32 const statue = StatueOfEntry(me->GetEntry());
        if (InstanceScript* instance = me->GetInstanceScript())
            if (statue)
                instance->SetGuidData(DATA_STATUE_USE_BASE + statue, player->GetGUID());
        return true;
    }
};

// ---------------------------------------------------------------------------------------------------------------------
// The stock spell scripts, replaced by inert ones under their stock names (a later registration with the same name
// replaces the earlier: the spell_script_names rows stay valid, nothing logs "not assigned"). Internal linkage keeps
// the class names apart from the stock file's.
// ---------------------------------------------------------------------------------------------------------------------
namespace
{
    // Hex of Jammal'an (12479): the stock re-hex on removal goes (D4 rebuilds Jammal'an's kit; FF F2).
    class spell_temple_of_atal_hakkar_hex_of_jammal_an_aura : public AuraScript
    {
        PrepareAuraScript(spell_temple_of_atal_hakkar_hex_of_jammal_an_aura);

        void Register() override { }
    };

    // Awaken the Soulflayer (12346, the egg): the stock event summon goes (D5's start object; FF F2).
    class spell_temple_of_atal_hakkar_awaken_the_soulflayer : public SpellScript
    {
        PrepareSpellScript(spell_temple_of_atal_hakkar_awaken_the_soulflayer);

        void HandleSendEvent(SpellEffIndex effIndex)
        {
            PreventHitDefaultEffect(effIndex);
        }

        void Register() override
        {
            OnEffectHit += SpellEffectFn(spell_temple_of_atal_hakkar_awaken_the_soulflayer::HandleSendEvent, EFFECT_0,
                SPELL_EFFECT_SEND_EVENT);
        }
    };
}

void AddSC_instance_sunken_temple_rework()
{
    new instance_sunken_temple_rework();
    RegisterDungeonReworkGameObjectAI(go_sunk_atalai_statue, kInstanceScriptName);
    RegisterSpellScript(spell_temple_of_atal_hakkar_hex_of_jammal_an_aura);
    RegisterSpellScript(spell_temple_of_atal_hakkar_awaken_the_soulflayer);
}
