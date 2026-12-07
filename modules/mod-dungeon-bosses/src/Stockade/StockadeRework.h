/*
 * mod-dungeon-bosses, Stormwind Stockade (map 34): the shared ids, boss slots, data ids, the instance's pure rules (the
 * rescued mask and its commit, the hostages' trios, the Bazil gate, the door roster, Bruegal's saved roll, the hard
 * mode's opt-in, verdict and loot bit), measured points, rooms, health and the save string of the Stockade build
 * (.agents/plans/stormwind-stockade-build/stormwind-stockade-build.HANDOFF.md sections 3.1 to 3.3, 3.6 to 3.8, 7 and
 * the user's rulings in section 10; build spec docs/dungeons/stormwind-stockade-rework.md, "SP", whose later rulings
 * win).
 *
 * Pure: no engine headers (only the shared kit's pure DungeonKit*.h), so every <Boss>Logic.h and its host test can
 * include it. Engine glue: StockadeKit.h; the hostage tricks contract HostageTricks.h; Bazil's hard mode hooks
 * BazilFight.h; the shared kit (src/Kit/) under all of it.
 *
 * Ownership: this file belongs to WP-S0 until it reports, then to the orchestrator. A boss WP keeps its spell ids
 * (inside its slice below), its script-local enums and its tuning (`namespace Tune`, section 3.5 rule 24) in its own
 * <Boss>Logic.h, and asks for a change here in its report ("Shared-file request"). The gear stage's files
 * (stockade_items.cpp, StockadeItemsLogic.h, namespace StockadeItems) are not this build's.
 *
 * Mirrored stock code (AGENTS.md credit rule): none. The stock instance
 * (src/server/scripts/EasternKingdoms/TheStockade/instance_the_stockade.cpp, untouched; boilerplate by Yehonal and
 * Kargatum) is an empty InstanceScript: no data ids, no save, no boss count. It is replaced at load, not copied.
 *
 * Frame: +x is north, +y is west (WoW's own); bearing 0 is +x, 90 is +y. DB positions are exact ([DB]); every other
 * point and room is [navmesh estimate] (NAVMESH-REPORT) or [derived] (computed here from those). The rooms are boxes,
 * turned rectangles and discs around NAVMESH's mesh areas (1 yd of margin: the mesh edge sits 1 yd inside the wall),
 * not mesh polygons; a boss WP that needs a tighter pick area cuts its own in its Logic header. The playtest checks
 * the edges with `.dbtest stockade where` and .gps.
 */

#ifndef MOD_DUNGEON_BOSSES_STOCKADE_REWORK_H
#define MOD_DUNGEON_BOSSES_STOCKADE_REWORK_H

#include "DungeonKitArena.h"
#include "DungeonKitMath.h"
#include "DungeonKitState.h"
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace StockadeRework
{
    using DungeonKit::Arena;
    using DungeonKit::ArenaRegion;
    using DungeonKit::NH;
    using DungeonKit::Vec2;

    std::uint32_t constexpr kMapStockade = 34;
    // The stock instance name (section 7 #3 A): modules load after the core scripts, and a database-bound script
    // registered later under the same name replaces the earlier one, so instance_template 34 is untouched.
    char constexpr kInstanceScriptName[] = "instance_the_stockade";
    // `.dbtest stockade <key> <subcommand>`: the kit shell's command name, nested under the shared `.dbtest` root.
    char constexpr kTestCommand[] = "dbtest stockade";
    // DungeonKit::LogMechanic(kLogDungeon, "<boss>", "<mechanic>", ...) = "stockade-build <boss> <mechanic> ..."
    // (section 3.5).
    char constexpr kLogDungeon[] = "stockade-build";

    // ----------------------------------------------------------------------------------------------------------------
    // Boss slots (InstanceScript::SetBossNumber(kBossCount)). Slot = the DungeonEncounter bit (section 1): the
    // completed-encounter mask and the slots agree for 0 to 4; Bruegal (5) has no DBC row (s7 #7 A, ruling 3); 6 is the
    // hard mode kill. The order is fixed: the save string stores the states by position.
    // ----------------------------------------------------------------------------------------------------------------
    enum StockadeBosses : std::uint32_t
    {
        BOSS_TARGORR            = 0,    // D1, encounter 536 (heroic 1135)
        BOSS_KAM                = 1,    // D4, encounter 537 (heroic 1136)
        BOSS_HAMHOCK            = 2,    // D5, encounter 538 (heroic 1137)
        BOSS_BAZIL              = 3,    // D6, encounter 539: the run's end (LFG 12, heroic 1139 for LFG 328)
        BOSS_DEXTREN            = 4,    // D3, encounter 540 (heroic 1138)
        BOSS_BRUEGAL            = 5,    // D2, the 30% rare: no encounter row (ruling 3)
        BOSS_STORM_THE_ROOM     = 6,    // D6H: the hard mode kill (DONE inside slot 3's DONE with the pull armed)
    };
    std::uint32_t constexpr kBossCount = 7;
    std::uint32_t constexpr kEncounterBossCount = 5;    // slots 0 to 4 carry DungeonEncounter bits 0 to 4

    inline std::array<char const*, kBossCount> constexpr kBossNames{ {
        "Targorr the Dread", "Kam Deepfury", "Hamhock", "Bazil Thredd", "Dextren Ward", "Bruegal Ironknuckle",
        "Storm the Room (hard mode)",
    } };

    // The DungeonEncounter rows by slot (FACTS-STOCK 4.1): normal stock, heroic WP-H's copies paired by (OrderIndex,
    // Bit, ID): 536 Targorr (0, 0) 1135, 537 Kam (1000, 1) 1136, 538 Hamhock (2000, 2) 1137, 540 Dextren (4000, 4)
    // 1138, 539 Bazil (5000, 3) 1139.
    inline std::array<std::uint32_t, kEncounterBossCount> constexpr kEncounterNormal{ { 536, 537, 538, 539, 540 } };
    inline std::array<std::uint32_t, kEncounterBossCount> constexpr kEncounterHeroic{ {
        1135, 1136, 1137, 1139, 1138 } };
    std::uint32_t constexpr kLfgNormal = 12;    // its final encounter 539 (Bazil)
    std::uint32_t constexpr kLfgHeroic = 328;   // WP-H's copy (lfg_classic_heroic.py)

    // ----------------------------------------------------------------------------------------------------------------
    // InstanceScript::SetData / GetData ids (the stock script has none, FACTS-STOCK 1: nothing outside the build reads
    // a Stockade data id). A Set the rules refuse is logged and ignored.
    // ----------------------------------------------------------------------------------------------------------------
    enum StockadeData : std::uint32_t
    {
        // The rescued mask (section 3.2 item 2, F1): 12 bits, bit = trio x 3 + guard (HostageBit). Get: the committed
        // mask (saved). A Set is refused: the instance commits a trio inside its boss's DONE (GM: DATA_GM_MASK).
        DATA_RESCUED_MASK       = 10,
        DATA_RESCUED_COUNT      = 11,   // Get: the committed mask's bit count (0 to 12)
        // Get: the bits the instance counts as lost this boss life (a hostage died, a boss reported one, a GM kill);
        // cleared when its trio resets. Not saved (a restart re-summons every trio whose boss is not DONE).
        DATA_LOST_MASK          = 12,
        // Get(DATA_LIVE_TRIO_BASE + trio): the 3-bit live mask of that trio now (guard 0 = bit 0): summoned, alive and
        // not lost. 0 once its boss is DONE (the trio is committed). 13 to 16.
        DATA_LIVE_TRIO_BASE     = 13,

        // A boss reports one of its trio lost (rule 39: a boss reads and reports, the instance commits): Set(bit).
        // Taken only while that trio's boss is IN_PROGRESS (or NOT_STARTED: a trick before the pull, never on DONE).
        DATA_HOSTAGE_LOST       = 20,

        // Bruegal's saved 30% roll (section 3.2 item 7, s7 #7 A): DungeonKit::Roll (0 unrolled, 1 present, 2 absent).
        // Get: the roll. Set(1 | 2): only from Unrolled (DungeonKit::RollOnce); GM: DATA_GM_BRUEGAL.
        DATA_BRUEGAL_ROLL       = 30,

        // The Bazil gate (section 3.2 item 4, ruling 46, s7 #11 A): Get: 1 while Bazil's party should stand (Hamhock
        // DONE, Bazil not DONE). DC's WaitForSpawn(1716) reads the creature, not this.
        DATA_BAZIL_GATE         = 31,
        DATA_BAZIL_PRESENT      = 32,   // Get: 1 while the summoned Bazil is in the world and alive
        DATA_COMPANIONS_DEAD    = 33,   // Get: bit 0 the Insurgent, bit 1 the Convict killed (saved: not re-summoned)

        // The hard mode (section 3.2 item 6, section 3.7, s7 #13 A). Get: the armed flag (saved; holds through wipes
        // and reloads until Bazil is DONE). A Set is refused (log): the dialogue guard arms through DATA_HARD_MODE_ARM.
        DATA_HARD_MODE          = 40,
        // The dialogue guard's gossip: Set(1) arms (HardModeArmAllowed), Set(0) stands down (StandDownAllowed).
        DATA_HARD_MODE_ARM      = 41,
        // Bazil's pull (RB-24): D6 sends kVerdictArmed when his pull built D6H's package, kVerdictPlain when it did
        // not; only while slot 3 is IN_PROGRESS. The loot bit and slot 6 follow the verdict. Get: the pull's verdict.
        DATA_HARD_MODE_VERDICT  = 42,
        DATA_HARD_MODE_KILLED   = 43,   // Get: 1 when slot 6 is DONE
        DATA_HARD_MODE_OFFERED  = 44,   // Get: 1 when the dialogue guard offers "take the room" now
        DATA_STAND_DOWN_OFFERED = 45,   // Get: 1 when the dialogue guard offers "stand down" now

        // GM test commands (.dbtest stockade; never sent by a boss)
        DATA_GM_MASK            = 90,   // Set(mask): the committed mask (& 0xFFF), saved
        DATA_GM_KILL_HOSTAGE    = 91,   // Set(bit): kill that bound hostage now (counted lost)
        DATA_GM_BRUEGAL         = 92,   // Set(1 present | 2 absent): the saved roll; present also respawns him
        DATA_GM_BAZIL           = 93,   // Set(1): Bazil's party now, as at Hamhock's DONE (any slot); Set(0): gone
        DATA_GM_HARD_MODE       = 94,   // Set(0 | 1): the armed flag (heroic only to arm; never while Bazil fights)
        DATA_GM_RESET           = 95,   // Set(1): every slot NOT_STARTED, mask, flag, roll kept; summons rebuilt
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Guid keys (GetGuidData): the spawned bosses by slot through ObjectData; Bazil (summoned) and every instance
    // summon are tracked by hand (rule 3: no summoned unit in ObjectData).
    // ----------------------------------------------------------------------------------------------------------------
    std::uint32_t constexpr kGuidBossBase = 100;        // + slot: 100 to 105 (106 = Bazil, the hard mode)
    std::uint32_t constexpr kGuidHostageBase = 110;     // + HostageBit: 110 to 121 (the bound Captured Stockade Guards)
    std::uint32_t constexpr kGuidRescuedBase = 130;     // + HostageBit: 130 to 141 (the Rescued Stockade Guards)
    std::uint32_t constexpr kGuidAnchorBase = 150;      // + trio: 150 to 153 (the chain anchor; Kam's: D4's kegs)
    std::uint32_t constexpr kGuidInsurgent = 160;       // Bazil's Defias Insurgent (summoned)
    std::uint32_t constexpr kGuidConvict = 161;         // Bazil's Defias Convict (summoned)
    std::uint32_t constexpr kGuidDialogueGuard = 162;   // the hard mode's dialogue guard (heroic, summoned)

    // ----------------------------------------------------------------------------------------------------------------
    // Creatures
    // ----------------------------------------------------------------------------------------------------------------
    enum StockadeCreatures : std::uint32_t
    {
        // Stock units the rework scripts or reads
        NPC_TARGORR                 = 1696,     // boss_targorr_rework (D1)
        NPC_KAM                     = 1666,     // boss_kam_deepfury_rework (D4)
        NPC_HAMHOCK                 = 1717,     // boss_hamhock_rework (D5)
        NPC_BAZIL                   = 1716,     // boss_bazil_thredd_rework (D6; summoned by the instance)
        NPC_DEXTREN                 = 1663,     // boss_dextren_ward_rework (D3)
        NPC_BRUEGAL                 = 1720,     // boss_bruegal_ironknuckle_rework (D2; the saved roll)
        NPC_DEFIAS_INSURGENT        = 1715,     // Bazil's companion (summoned), stock trash elsewhere
        NPC_DEFIAS_CONVICT          = 1711,     // Bazil's companion (summoned), stock trash elsewhere
        NPC_DEFIAS_INMATE           = 1708,     // stock trash (79054 moved by the S0 rev, s7 #17 A)
        NPC_DEFIAS_PRISONER         = 1706,     // stock trash
        NPC_DEFIAS_CAPTIVE          = 1707,     // stock trash
        // The gear's Riot Leader's Whistle guard (stormwind_stockade_items): wears the hostages' looks 2989-2992, so
        // never key a hostage rule on a display or a name (rule 32).
        NPC_WHISTLE_GUARD_GEAR      = 301350,

        // The build's own (section 3.3; ids.yaml reservation `stormwind_stockade`, creature 301520-301619)
        NPC_CAPTURED_GUARD          = 301520,   // S0: the 12 hostages (bound, faction 35, not selectable)
        NPC_RISEN_INMATE            = 301521,   // D3
        NPC_RISEN_STOCKADE_GUARD    = 301522,   // D3 (heroic)
        NPC_POWDER_SPARK            = 301523,   // D4
        NPC_POWDER_KEG              = 301524,   // D4 (the kegs are creatures, s7 #27 A)
        NPC_DEAD_INMATE             = 301525,   // D5 (heroic prop)
        NPC_STOCKADE_RIOTER         = 301526,   // D6
        NPC_RESCUED_GUARD           = 301527,   // S0: the door roster (the instance summons them), D6 / D6H use them
        NPC_DIALOGUE_GUARD          = 301528,   // S0: the hard mode's opt-in (heroic, the instance summons him)
        NPC_HEADSMAN                = 301529,   // D6H
        NPC_BOTTLE_MAN              = 301530,   // D6H
        NPC_SAPPER                  = 301531,   // D6H
        NPC_BRUTE                   = 301532,   // D6H
        NPC_RAISED_RIOTER           = 301533,   // D6H
        NPC_MARZON_COPY             = 301534,   // D6H (display 2045)
        NPC_MARLOWE                 = 301535,   // Q: Guard Sergeant Marlowe
        NPC_CHAIN_ANCHOR            = 301536,   // S0: the chains' caster (one per trio; shared plain stalker)
        NPC_CLOUD_STALKER           = 301537,   // S0-declared plain stalker: smoke and dust clouds (D3, D6, D6H)
        NPC_FIRE_STALKER            = 301538,   // S0-declared plain stalker: keg fire, burning floor (D4, D6H)
        NPC_ROOM_SMOKE_STALKER      = 301539,   // S0-declared plain stalker: Lights Out's room smoke (D6H)
        NPC_LANTERN_STALKER         = 301540,   // reserved: D6H's lantern spare (declared by D6H if used)
    };
    // 301541-301619 spare (ask the orchestrator).

    // ----------------------------------------------------------------------------------------------------------------
    // Id slices (section 3.3; ids.yaml reservation `stormwind_stockade`). Each WP declares its spells in its own slice.
    // ----------------------------------------------------------------------------------------------------------------
    struct IdSlice
    {
        std::uint32_t first;
        std::uint32_t last;

        constexpr bool Contains(std::uint32_t id) const { return id >= first && id <= last; }
        constexpr std::uint32_t Size() const { return last - first + 1; }
    };

    IdSlice constexpr kSpellsReservation{ 216540, 217039 };
    IdSlice constexpr kSpellsShared{ 216540, 216579 };          // S0: the Weakened copy, the hostage auras, the chain
    IdSlice constexpr kSpellsTargorr{ 216580, 216639 };         // D1 (the Execution trick included)
    IdSlice constexpr kSpellsBruegal{ 216640, 216689 };         // D2
    IdSlice constexpr kSpellsDextren{ 216690, 216749 };         // D3 (the Gnaw trick included)
    IdSlice constexpr kSpellsKam{ 216750, 216809 };             // D4 (the keg trick included)
    IdSlice constexpr kSpellsHamhock{ 216810, 216869 };         // D5 (the toss trick included)
    IdSlice constexpr kSpellsBazil{ 216870, 216929 };           // D6
    IdSlice constexpr kSpellsStormTheRoom{ 216930, 217009 };    // D6H
    IdSlice constexpr kSpellsSpare{ 217010, 217039 };           // ask the orchestrator

    inline std::array<IdSlice, 9> constexpr kSpellSlices{ {
        kSpellsShared, kSpellsTargorr, kSpellsBruegal, kSpellsDextren, kSpellsKam, kSpellsHamhock, kSpellsBazil,
        kSpellsStormTheRoom, kSpellsSpare,
    } };

    IdSlice constexpr kCreaturesReservation{ 301520, 301619 };
    IdSlice constexpr kGameObjectsReservation{ 301470, 301489 };    // reserved; none planned (kegs are creatures)

    // The shared slice (apps/dbc-tools source/npcs/stormwind_stockade/instance.py).
    std::uint32_t constexpr kSpellWeakenedCopy = 216540;    // reserved (rule 22): a script-applied Weakened copy
    std::uint32_t constexpr SPELL_SHACKLED = 216541;        // the bound hostage's aura (DUMMY, NO_IMMUNITIES)
    std::uint32_t constexpr SPELL_BROKEN_CHAINS = 216542;   // the freeing flash (SV 4343), cast by the freed guard
    std::uint32_t constexpr SPELL_CHAINED = 216543;         // the chain beam: a DUMMY aura whose State (SV 12156) draws
                                                            // from its caster (the anchor or a keg) to the holder

    // ----------------------------------------------------------------------------------------------------------------
    // Points (section 3.5 digests, 3.8; [DB] exact, the rest [navmesh estimate] or [derived]; z the vmap floor)
    // ----------------------------------------------------------------------------------------------------------------
    struct Point3
    {
        float x = 0.f;
        float y = 0.f;
        float z = 0.f;
        float o = 0.f;

        constexpr Vec2 XY() const { return { x, y }; }
    };

    // The bosses' spawns [DB] (Bazil's row 79124 is deleted by the S0 rev: the instance summons him at this spot).
    Point3 constexpr kTargorrSpawn{ 159.582f, 1.25311f, -25.6062f, 6.25925f };      // guid 84027
    Point3 constexpr kKamSpawn{ 142.644f, -71.8536f, -34.8562f, 4.49228f };         // guid 79088
    Point3 constexpr kHamhockSpawn{ 105.523f, -105.795f, -35.1062f, 1.09956f };     // guid 79098
    Point3 constexpr kBazilSpawn{ 89.5518f, -136.922f, -33.9396f, 5.00727f };       // stock guid 79124 (deleted)
    Point3 constexpr kDextrenSpawn{ 166.789f, 134.787f, -33.9396f, 1.78929f };      // guid 79116
    Point3 constexpr kBruegalSpawn{ 153.25f, 47.25f, -34.7729f, 3.3091f };         // guid 79090, moved by D2 (s7 #18)
    // Bazil's companions at their stock spots [DB] (stock rows 79125 and 79126 deleted by the S0 rev, s7 #11 A).
    Point3 constexpr kInsurgentSpot{ 91.7954f, -126.047f, -33.9396f, 4.01449f };
    Point3 constexpr kConvictSpot{ 95.3684f, -128.729f, -33.9396f, 2.07435f };

    // The spawn guids the instance vetoes respawning while their slot is DONE (RB-63, s7 #15 A).
    struct BossSpawn
    {
        std::uint32_t guid;
        std::uint32_t slot;
    };
    inline std::array<BossSpawn, 5> constexpr kBossSpawns{ {
        { 84027, BOSS_TARGORR }, { 79088, BOSS_KAM }, { 79098, BOSS_HAMHOCK }, { 79116, BOSS_DEXTREN },
        { 79090, BOSS_BRUEGAL },
    } };
    std::uint32_t constexpr kBruegalSpawnGuid = 79090;

    // The S0 rev's stock rows (s7 #11 A, #14 A, #17 A) [DB]: deleted, and the moved Inmate's new spot.
    inline std::array<std::uint32_t, 5> constexpr kDeletedSpawns{ { 79124, 79125, 79126, 79099, 79101 } };
    std::uint32_t constexpr kMovedInmateGuid = 79054;
    Point3 constexpr kMovedInmateSpot{ 84.5f, 0.3f, -25.5229f, 3.49974f };  // 8 yd up the corridor, beside 79046

    // Bazil's door (gap 10) and Hamhock's hall (section 3.8, s10 #20): Bazil fights in the hall from the pull.
    Point3 constexpr kBazilDoor{ 97.5f, -121.2f, -33.94f, 0.f };            // the neck (1.0 yd of mesh)
    Point3 constexpr kRioterEntry{ 98.91f, -118.55f, -34.60f, 1.10f };      // 3 yd out on the hall side (D6)
    Vec2 constexpr kHamhockHallCenter{ 105.1f, -106.1f };
    float constexpr kHamhockHallRadius = 16.5f;                             // mesh 14.5 to 16.5 (doors at 16.9)
    // The hard mode hallway (gap 11) where rescued guards come out and run to the door (s7 #12 A).
    Point3 constexpr kHallway{ 115.667f, -85.738f, -33.94f, 4.17f };
    // The dialogue guard (gap 11, s7 #13 A): across Hamhock's hall, heroic only.
    Point3 constexpr kDialogueGuardSpot{ 113.544f, -97.546f, -35.190f, 3.829f };
    // The Finder start (areatrigger 101's target) and the quest NPC's spot (Q).
    Point3 constexpr kFinderStart{ 54.23f, 0.28f, -18.34f, 6.26f };
    Point3 constexpr kMarloweSpot{ 59.207f, 4.457f, -20.240f, 3.563f };

    // The door roster (s7 #12 A): 12 stand spots on the hall side of Bazil's door, facing it [derived from the door
    // and the hall's center: three rows 4.5, 6.5 and 8 yd out, four each, about 2 yd apart, the rioters' lane through
    // the middle]. The spot of a rescued guard is his HostageBit's. z is snapped to the floor at the summon (rule 51:
    // never mesh z); kRosterZ is the fallback.
    float constexpr kRosterZ = -34.9f;
    inline std::array<Point3, 12> constexpr kRosterSpots{ {
        { 101.55f, -119.24f, kRosterZ, 3.592f }, { 100.35f, -117.71f, kRosterZ, 4.028f },
        { 98.61f, -116.84f, kRosterZ, 4.464f }, { 96.66f, -116.78f, kRosterZ, 4.901f },
        { 102.74f, -117.35f, kRosterZ, 3.775f }, { 101.29f, -115.92f, kRosterZ, 4.089f },
        { 99.48f, -115.01f, kRosterZ, 4.403f }, { 97.47f, -114.70f, kRosterZ, 4.717f },
        { 103.42f, -115.82f, kRosterZ, 3.880f }, { 101.94f, -114.55f, kRosterZ, 4.124f },
        { 100.20f, -113.67f, kRosterZ, 4.368f }, { 98.30f, -113.24f, kRosterZ, 4.613f },
    } };

    // ----------------------------------------------------------------------------------------------------------------
    // The hostages (section 3.2 items 2 and 3, rulings 8, 11, 12): three Captured Stockade Guards at each of four
    // bosses. Trio = the boss they kneel for; guard = their place in the trio (the order each boss's spec uses).
    // ----------------------------------------------------------------------------------------------------------------
    enum StockadeTrio : std::uint32_t
    {
        TRIO_TARGORR    = 0,
        TRIO_DEXTREN    = 1,
        TRIO_KAM        = 2,
        TRIO_HAMHOCK    = 3,
    };
    std::uint32_t constexpr kTrioCount = 4;
    std::uint32_t constexpr kGuardsPerTrio = 3;
    std::uint32_t constexpr kHostageCount = kTrioCount * kGuardsPerTrio;
    std::uint32_t constexpr kMaskAll = (1u << kHostageCount) - 1u;
    inline std::array<char const*, kTrioCount> constexpr kTrioNames{ { "targorr", "dextren", "kam", "hamhock" } };

    constexpr std::uint32_t HostageBit(std::uint32_t trio, std::uint32_t guard)
    {
        return trio * kGuardsPerTrio + guard;
    }

    constexpr std::uint32_t TrioOfBit(std::uint32_t bit) { return bit / kGuardsPerTrio; }
    constexpr std::uint32_t GuardOfBit(std::uint32_t bit) { return bit % kGuardsPerTrio; }

    // The trio's three bits in the 12-bit mask.
    constexpr std::uint32_t TrioMask(std::uint32_t trio)
    {
        return trio < kTrioCount ? (0x7u << (trio * kGuardsPerTrio)) : 0u;
    }

    // A trio's 3-bit value (guard 0 = bit 0) in the 12-bit mask, and back.
    constexpr std::uint32_t TrioBits(std::uint32_t mask, std::uint32_t trio)
    {
        return trio < kTrioCount ? ((mask >> (trio * kGuardsPerTrio)) & 0x7u) : 0u;
    }

    constexpr std::uint32_t ShiftTrioBits(std::uint32_t bits3, std::uint32_t trio)
    {
        return trio < kTrioCount ? ((bits3 & 0x7u) << (trio * kGuardsPerTrio)) : 0u;
    }

    // The slot whose death commits a trio, and the trio a slot holds (Bruegal, Bazil and the hard mode hold none).
    inline std::array<std::uint32_t, kTrioCount> constexpr kTrioSlot{ { BOSS_TARGORR, BOSS_DEXTREN, BOSS_KAM,
        BOSS_HAMHOCK } };

    constexpr std::optional<std::uint32_t> TrioOfSlot(std::uint32_t slot)
    {
        for (std::uint32_t trio = 0; trio < kTrioCount; ++trio)
            if (kTrioSlot[trio] == slot)
                return trio;
        return std::nullopt;
    }

    constexpr std::uint32_t RescuedCount(std::uint32_t mask)
    {
        return std::uint32_t(std::popcount(mask & kMaskAll));
    }

    // Ruling 11: alive at his death = rescued. At the boss's DONE the instance writes the trio's live bits (summoned,
    // alive and not lost) into the committed mask, replacing that trio's bits; every other trio's bits stand. A wipe or
    // a restart mid-fight commits nothing (the commit happens only in the DONE branch), and nothing ever lowers another
    // trio's bits (a Bazil wipe included, SP 1531).
    constexpr std::uint32_t CommitTrio(std::uint32_t committed, std::uint32_t trio, std::uint32_t liveBits3)
    {
        return ((committed & ~TrioMask(trio)) | ShiftTrioBits(liveBits3, trio)) & kMaskAll;
    }

    // A boss's report of a lost hostage (DATA_HOSTAGE_LOST) counts while its trio is in the room: the boss is not DONE.
    constexpr bool HostageLossAccepted(std::uint32_t bit, std::uint32_t bossSlotState)
    {
        return bit < kHostageCount && bossSlotState != DungeonKit::State::Done;
    }

    // The trio stands bound in its boss's room while the boss is not DONE (a DONE boss's survivors belong to Bazil's
    // door, s7 #12 A).
    constexpr bool TrioBoundInRoom(std::uint32_t bossSlotState)
    {
        return bossSlotState != DungeonKit::State::Done;
    }

    // Ruling 11: dead hostages come back when their boss resets. A slot leaving IN_PROGRESS for NOT_STARTED or FAIL is
    // a wipe or an evade: the whole trio is rebuilt (despawned, every lost bit cleared, summoned bound).
    constexpr bool TrioResetsOn(std::uint32_t oldState, std::uint32_t newState)
    {
        return oldState == DungeonKit::State::InProgress
            && (newState == DungeonKit::State::NotStarted || newState == DungeonKit::State::Fail);
    }

    // The watch summons a hostage that is missing (never summoned this load, or removed with its grid) only outside
    // a fight and only when it is not lost: a dead hostage never comes back mid-fight or between a death and a reset.
    constexpr bool HostageSummonDue(std::uint32_t bossSlotState, bool present, bool lost, bool gridLoaded)
    {
        return TrioBoundInRoom(bossSlotState) && bossSlotState != DungeonKit::State::InProgress && !present && !lost
            && gridLoaded;
    }

    // A committed trio's room bodies leave this long after the commit (they "go to Bazil's door").
    std::uint32_t constexpr kTrioReleaseMs = 8000;

    // Where each hostage kneels, by HostageBit, and where its trio's chain anchor stands.
    // - Targorr (gap 3, closed [DB-grade paste]): the three along the north wall, executed left to right as seen
    //   facing north (y 5.155 first), facing him (o 3.1); the block (heroic grip) is guard 1's spot.
    // - Dextren (gap 6, the corner (159.777, 133.108) closed; the other two [derived]: 1.5 yd toward him and 1.5 yd
    //   toward the door, both within 2 yd of the corner), facing him.
    // - Kam (gap 8): each guard 1.5 yd room-side of his keg (kegs 1 and 3 on the north wall, 2 on the east wall),
    //   facing the room; guard n is keg n + 1's (trail n + 1). D4's keg creatures cast the chain (no anchor here).
    // - Hamhock (gap 9, s7 #19 A): P1 to P3, 8 yd behind him, facing him (1.100).
    inline std::array<Point3, kHostageCount> constexpr kHostageSpots{ {
        { 170.918f, 5.155f, -25.606f, 3.1f }, { 170.794f, 1.067f, -25.606f, 3.1f },
        { 170.728f, -1.363f, -25.606f, 3.1f },
        { 159.777f, 133.108f, -33.940f, 0.235f }, { 161.236f, 133.457f, -33.940f, 0.235f },
        { 159.921f, 131.615f, -33.940f, 0.433f },
        { 153.342f, -73.644f, -34.856f, 3.1416f }, { 151.804f, -81.256f, -34.856f, 1.5708f },
        { 155.175f, -66.518f, -34.856f, 3.1416f },
        { 103.317f, -113.649f, -35.190f, 1.100f }, { 101.891f, -112.923f, -35.190f, 1.100f },
        { 100.465f, -112.197f, -35.190f, 1.100f },
    } };

    // Targorr's block (gap 3): guard 1's spot; a player is gripped there only once no guard is chained.
    Point3 constexpr kTargorrBlock{ 170.794f, 1.067f, -25.606f, 3.1f };
    // Kam's kegs by trail (gap 8 [DB-grade paste]); D4 owns the keg creatures.
    inline std::array<Point3, 3> constexpr kKamKegs{ {
        { 154.842f, -73.644f, -34.856f, 3.1416f }, { 151.804f, -82.756f, -34.856f, 1.5708f },
        { 156.675f, -66.518f, -34.856f, 3.1416f },
    } };

    struct TrioAnchor
    {
        bool present;
        Point3 at;
    };
    // The chain anchors (VR: SV 12156 from a stalker at the wall, the corner, the pile; the keg creatures for Kam)
    // [derived]: behind the trio, away from its boss.
    inline std::array<TrioAnchor, kTrioCount> constexpr kTrioAnchors{ {
        { true, { 172.8f, 1.067f, -25.606f, 3.1f } },
        { true, { 158.804f, 132.875f, -33.940f, 0.235f } },
        { false, {} },
        { true, { 101.21f, -114.26f, -35.190f, 1.100f } },
    } };

    // ----------------------------------------------------------------------------------------------------------------
    // The Bazil gate (section 3.2 item 4, ruling 46, s7 #11 A, s10 #20): Bazil, his Insurgent and his Convict (and on
    // heroic the dialogue guard) are summoned at Hamhock's DONE and again after a restart until Bazil is DONE.
    // ----------------------------------------------------------------------------------------------------------------
    constexpr bool BazilPartyStands(std::uint32_t hamhockSlot, std::uint32_t bazilSlot)
    {
        return hamhockSlot == DungeonKit::State::Done && bazilSlot != DungeonKit::State::Done;
    }

    // A restore never summons a second Bazil while one fights (a missing body while IN_PROGRESS is the fight's).
    constexpr bool BazilSummonDue(std::uint32_t hamhockSlot, std::uint32_t bazilSlot, bool present, bool gridLoaded)
    {
        return BazilPartyStands(hamhockSlot, bazilSlot) && bazilSlot != DungeonKit::State::InProgress && !present
            && gridLoaded;
    }

    // R-1-FW N-1: clearing the party (`.dbtest stockade bazil 0`, `.dbtest stockade reset`) never despawns a Bazil in
    // combat, so the instance keeps tracking him (forgetting him let the next watch summon a second Bazil after he
    // evaded).
    constexpr bool BazilKeptOnClear(bool alive, bool inCombat)
    {
        return alive && inCombat;
    }

    // Companions: bit 0 the Insurgent, bit 1 the Convict; a killed one is saved and not summoned again.
    std::uint32_t constexpr kCompanionInsurgent = 0x1;
    std::uint32_t constexpr kCompanionConvict = 0x2;
    std::uint32_t constexpr kCompanionsAll = 0x3;

    constexpr bool CompanionSummonDue(std::uint32_t hamhockSlot, std::uint32_t bazilSlot, std::uint32_t deadBits,
        std::uint32_t companionBit, bool present, bool gridLoaded)
    {
        return BazilPartyStands(hamhockSlot, bazilSlot) && !(deadBits & companionBit) && !present && gridLoaded;
    }

    // The dialogue guard: heroic only (s7 #30 h), from Hamhock's DONE until Bazil is DONE.
    constexpr bool DialogueGuardStands(bool heroic, std::uint32_t hamhockSlot, std::uint32_t bazilSlot)
    {
        return heroic && BazilPartyStands(hamhockSlot, bazilSlot);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The door roster (section 3.2 item 5, s7 #12 A): one Rescued Stockade Guard per committed bit at his roster spot,
    // from Hamhock's DONE on. At Hamhock's DONE (and a trio committed later) they come out of the hallway and run to
    // their spots; a restart places them. Refreshed only while Bazil is neither fighting nor DONE; a Bazil wipe sends
    // every roster guard back to the door (the hard mode's losses return, s3.7).
    // ----------------------------------------------------------------------------------------------------------------
    constexpr bool DoorRosterStands(std::uint32_t hamhockSlot)
    {
        return hamhockSlot == DungeonKit::State::Done;
    }

    constexpr bool DoorRosterRefreshAllowed(std::uint32_t hamhockSlot, std::uint32_t bazilSlot)
    {
        return DoorRosterStands(hamhockSlot) && bazilSlot != DungeonKit::State::InProgress
            && bazilSlot != DungeonKit::State::Done;
    }

    // R-1-BZ n1: a Bazil wipe despawns and runs in the whole door roster only after an armed pull (the hard mode
    // freed, moved and lost guards); after a plain pull only a missing or dead guard is run in again.
    constexpr bool DoorRosterRebuiltOnWipe(bool armedPull)
    {
        return armedPull;
    }

    constexpr std::uint32_t DoorRosterMask(std::uint32_t committed, std::uint32_t hamhockSlot)
    {
        return DoorRosterStands(hamhockSlot) ? (committed & kMaskAll) : 0u;
    }

    // Bazil's rioter stop (SP BT1 normal): one rioter of each wave stopped per three guards at the door.
    constexpr std::uint32_t RioterStopCount(std::uint32_t rescuedCount)
    {
        return rescuedCount / 3u;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Bruegal's roll (section 3.2 item 7, s7 #7 A, ruling 3): 30% present, rolled once per instance and saved, on
    // normal and heroic; slot 5 DONE keeps him dead (the respawn veto).
    // ----------------------------------------------------------------------------------------------------------------
    std::uint32_t constexpr kBruegalPresentPct = 30;
    std::uint32_t constexpr kBruegalDespawnDelayMs = 1000;

    constexpr bool BruegalHidden(std::uint32_t roll, std::uint32_t bruegalSlot)
    {
        return roll == DungeonKit::Roll::Absent && bruegalSlot != DungeonKit::State::Done;
    }

    // CLEAR1 DIAG Q3: the create-time despawn is an event on his own queue, and BossAI::_Reset (KillAllEvents) on his
    // first update cancels it, so an absent roll never held. His Reset() queues it again after _Reset, and the
    // instance's watch is the backstop: a living Bruegal out of combat goes while the roll hides him.
    constexpr bool BruegalDespawnNow(std::uint32_t roll, std::uint32_t bruegalSlot, bool alive, bool inCombat)
    {
        return alive && !inCombat && BruegalHidden(roll, bruegalSlot);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The hard mode (section 3.2 item 6, section 3.7, rulings 32, 33, s7 #13 A; RB-24): the gossip arms the flag
    // (saved) -> Bazil's pull: D6 sends the verdict -> armed -> the loot bit at the verdict -> slot 6 at his kill.
    // ----------------------------------------------------------------------------------------------------------------
    std::uint32_t constexpr kHardModeThreshold = 9;     // ruling 32: 9 of 12 rescued

    // The option shows on heroic with 9 or more rescued, Hamhock DONE, Bazil neither fighting nor DONE, not armed.
    constexpr bool HardModeOffered(bool heroic, std::uint32_t mask, std::uint32_t hamhockSlot, std::uint32_t bazilSlot,
        std::uint32_t flag)
    {
        return heroic && RescuedCount(mask) >= kHardModeThreshold && hamhockSlot == DungeonKit::State::Done
            && bazilSlot != DungeonKit::State::InProgress && bazilSlot != DungeonKit::State::Done && !flag;
    }

    // "Stand down" (s7 #13 A): out of combat, armed, Bazil neither fighting nor DONE.
    constexpr bool StandDownOffered(std::uint32_t flag, std::uint32_t bazilSlot)
    {
        return flag && bazilSlot != DungeonKit::State::InProgress && bazilSlot != DungeonKit::State::Done;
    }

    // DATA_HARD_MODE_VERDICT values (RB-24: the pull passes its decision as data).
    std::uint32_t constexpr kVerdictNone = 0;
    std::uint32_t constexpr kVerdictPlain = 1;      // a heroic pull with no package (or no flag), or normal
    std::uint32_t constexpr kVerdictArmed = 2;      // the pull built D6H's package: 375,000, the loot bit, slot 6

    constexpr bool HardModeArmed(bool heroic, std::uint32_t flag, std::uint32_t verdict)
    {
        return heroic && flag && verdict == kVerdictArmed;
    }

    // The loot bit (LootMode 2 on Bazil's heroic lootid): lit while the pull is armed and he is not dead yet; at the
    // verdict, never in JustDied (rule 1).
    constexpr bool HardModeLootLit(bool armed, std::uint32_t bazilSlot)
    {
        return armed && bazilSlot != DungeonKit::State::Done;
    }

    // `.dbtest stockade hardmode arm|clear`: heroic only to arm (any count: the GM path); never while Bazil fights or
    // once he is DONE.
    constexpr bool GmHardModeAllowed(bool heroic, std::uint32_t bazilSlot, std::uint32_t value)
    {
        return (value == 0 || heroic) && bazilSlot != DungeonKit::State::InProgress
            && bazilSlot != DungeonKit::State::Done;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Rooms (section 3.8): one per boss, the leash and the bots' bounds (`.Within`). Mesh areas plus 1 yd, the door
    // side kept at the mesh line so a pull from the corridor stays outside.
    // ----------------------------------------------------------------------------------------------------------------
    // Targorr: x 146.8-173.2, y -6.8-8.2 (414 sq yd), door (145.5, 0.5) on the south side.
    inline Arena TargorrArena()
    {
        return Arena(ArenaRegion::Polygon({ { 146.8f, -7.8f }, { 174.2f, -7.8f }, { 174.2f, 9.2f }, { 146.8f, 9.2f } },
            -28.f, -22.f));
    }

    // Bruegal: the cell x 137.2-163.8, y 35.8-51.2 (318 sq yd), door (136.4, 44.4) on the south side.
    inline Arena BruegalArena()
    {
        return Arena(ArenaRegion::Polygon({ { 137.2f, 34.8f }, { 164.8f, 34.8f }, { 164.8f, 52.2f },
            { 137.2f, 52.2f } }, -38.f, -31.f));
    }

    // Dextren: the chamber (a 29.1 by 15.7 rectangle turned 62 degrees about (167.8, 135.1), 386 sq yd) and the west
    // hall (round, r 13 to 16 at (153.2, 108.3), 752 sq yd): the fight's arena is both (D3 digest).
    Vec2 constexpr kWestHallCenter{ 153.2f, 108.3f };
    float constexpr kWestHallRadius = 16.f;
    inline ArenaRegion DextrenChamberRegion()
    {
        return ArenaRegion::Polygon({ { 167.70f, 151.63f }, { 181.56f, 144.26f }, { 167.90f, 118.57f },
            { 154.04f, 125.94f } }, -37.f, -30.f);
    }

    inline Arena DextrenArena()
    {
        Arena arena(DextrenChamberRegion());
        arena.Add(ArenaRegion::Circle(kWestHallCenter, kWestHallRadius, -38.f, -31.f));
        return arena;
    }

    // Kam: x 130.2-157.8, y -83.8 to -59.8 (443 sq yd), door (129.4, -66.8) on the south side.
    inline Arena KamArena()
    {
        return Arena(ArenaRegion::Polygon({ { 130.2f, -84.8f }, { 158.8f, -84.8f }, { 158.8f, -58.8f },
            { 130.2f, -58.8f } }, -38.f, -31.f));
    }

    // Hamhock's hall: round, r 14.5 to 16.5 at (105.1, -106.1), 767 sq yd, no pillars, four doors at r 16.9.
    inline ArenaRegion HamhockHallRegion()
    {
        return ArenaRegion::Circle(kHamhockHallCenter, kHamhockHallRadius, -38.f, -31.f);
    }

    inline Arena HamhockArena() { return Arena(HamhockHallRegion()); }

    // Bazil's chamber (a 28.7 by 15.8 rectangle turned 63 degrees about (90.4, -133.7), 382 sq yd) and its door neck:
    // the walk out of it at the pull (s10 #20). Not his leash.
    inline ArenaRegion BazilChamberRegion()
    {
        return ArenaRegion::Polygon({ { 89.88f, -117.33f }, { 103.95f, -124.50f }, { 90.92f, -150.07f },
            { 76.85f, -142.90f } }, -37.f, -30.f);
    }

    float constexpr kBazilDoorNeckRadius = 3.f;

    // Bazil's leash (s10 #20): Hamhock's hall. He fights there from the pull on every difficulty; dragged out of it he
    // resets (rule 47).
    inline Arena BazilArena() { return HamhockArena(); }

    // The hall plus his chamber and its door neck: the arena a guard uses while he walks out (D6 decides when the
    // leash narrows to BazilArena; the S0 stub uses this one so the walk never reads as a leash).
    inline Arena BazilPullArena()
    {
        Arena arena(HamhockHallRegion());
        arena.Add(BazilChamberRegion());
        arena.Add(ArenaRegion::Circle(kBazilDoor.XY(), kBazilDoorNeckRadius, -37.f, -30.f));
        return arena;
    }

    // The bots' floor bounds of a slot are Strict (BM SpotBounds::Strict: a bot standing outside walks in, and a
    // Fallback ranks a spot outside as one more broken rule) where the fight only works with the party on the floor:
    // Kam (his bombs pick players in the room, a Fallback walked a bot out onto the corridor's trash) and Hamhock's
    // hall (Hamhock and Bazil, and the hard mode in it: their chains, catches, Crushes and marks pick players on the
    // floor; CLEAR1 DIAG: four bots held in the corridor and the tank fought alone). Targorr, Bruegal and Dextren stay
    // loose: their beats pick from the threat list (Bruegal's cuffs from his cell), and the clear killed each of them.
    constexpr bool FloorBoundsStrict(std::uint32_t slot)
    {
        return slot == BOSS_KAM || slot == BOSS_HAMHOCK || slot == BOSS_BAZIL || slot == BOSS_STORM_THE_ROOM;
    }

    // The arena of a slot (the hard mode is Bazil's).
    inline Arena ArenaFor(std::uint32_t slot)
    {
        switch (slot)
        {
            case BOSS_TARGORR:
                return TargorrArena();
            case BOSS_KAM:
                return KamArena();
            case BOSS_HAMHOCK:
                return HamhockArena();
            case BOSS_BAZIL:
            case BOSS_STORM_THE_ROOM:
                return BazilArena();
            case BOSS_DEXTREN:
                return DextrenArena();
            case BOSS_BRUEGAL:
                return BruegalArena();
            default:
                return Arena();
        }
    }

    // The trio's room (the hostages and the anchor stand in it).
    inline Arena TrioRoom(std::uint32_t trio)
    {
        return trio < kTrioCount ? ArenaFor(kTrioSlot[trio]) : Arena();
    }

    // The open-frame props (rule 50): no spot, landing or pick inside them. Centers [navmesh estimate].
    struct Prop
    {
        Vec2 center;
        float radius;
    };
    inline std::array<Prop, 5> constexpr kProps{ {
        { { 167.2f, 140.7f }, 2.f }, { { 172.8f, 138.4f }, 2.f },       // Dextren's chamber
        { { 148.0f, -68.7f }, 2.5f }, { { 146.5f, -75.8f }, 2.f },      // Kam's room, A and B
        { { 91.0f, -139.3f }, 2.f },                                    // Bazil's chamber
    } };

    inline bool InsideProp(Vec2 p)
    {
        for (Prop const& prop : kProps)
            if (DungeonKit::Distance(p, prop.center) < prop.radius)
                return true;
        return false;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Health (section 3.6, s7 #2 A: normal x2.0 of the spec on the class and level base; heroic and the hard mode at
    // the spec's numbers, ruling 42's +25% already in them). Normal = the engine's ceil(base x HealthModifier) of the
    // DT rows on creature_classlevelstats' basehp0 (warrior 1: 651 at 24, 699 at 25, 3,052 at 60; paladin 2: 610 at
    // 25, 2,442 at 60; SELECT 2026-12-06); heroic = WP-H's overrides. A boss WP reads these and never restates one.
    // ----------------------------------------------------------------------------------------------------------------
    struct ReferenceRow
    {
        std::uint32_t nonTank;
        std::uint32_t tank;
    };
    // BM conf ReferenceHealth: normal unpinned (Targorr's level 24 and the rest's 25 interpolate 20 -> 35), heroic
    // pinned "34h:60" (s7 #5 A). Host arithmetic only.
    ReferenceRow constexpr kReferenceNormal24{ 1497, 1499 };
    ReferenceRow constexpr kReferenceNormal25{ 1546, 1551 };
    ReferenceRow constexpr kReferenceHeroic{ 4120, 4110 };

    std::uint32_t constexpr kBaseHealthWarrior24 = 651;
    std::uint32_t constexpr kBaseHealthWarrior25 = 699;
    std::uint32_t constexpr kBaseHealthPaladin25 = 610;
    std::uint32_t constexpr kBaseHealthWarrior60 = 3052;
    std::uint32_t constexpr kBaseHealthPaladin60 = 2442;

    namespace Health
    {
        NH<std::uint32_t> constexpr kTargorr{ 37003, 375000 };      // 56.84 on 651 (spec 18,500 x2.0)
        NH<std::uint32_t> constexpr kBruegal{ 26800, 350000 };      // 38.34 on 699 (13,400 x2.0)
        NH<std::uint32_t> constexpr kDextren{ 35999, 250000 };      // 51.50 on 699 (18,000 x2.0)
        NH<std::uint32_t> constexpr kKam{ 39997, 325000 };          // 57.22 on 699 (20,000 x2.0)
        NH<std::uint32_t> constexpr kHamhock{ 44000, 312500 };      // 72.13 on 610 (22,000 x2.0)
        NH<std::uint32_t> constexpr kBazil{ 42003, 250000 };        // 60.09 on 699 (21,000 x2.0)
        std::uint32_t constexpr kStormTheRoom = 375000;             // ruling 42

        // Kit adds at the spec's numbers (s3.6: never scaled with the boss).
        NH<std::uint32_t> constexpr kRisenInmate{ 900, 11875 };
        std::uint32_t constexpr kRisenStockadeGuard = 35625;        // heroic only
        NH<std::uint32_t> constexpr kStockadeRioter{ 600, 7500 };
        std::uint32_t constexpr kLieutenant = 15000;                // hard mode
        std::uint32_t constexpr kRaisedRioter = 3750;               // hard mode
        std::uint32_t constexpr kMarzon = 112500;                   // hard mode
        std::uint32_t constexpr kHeadsmansShield = 5000;            // the HM Headsman's flat absorb
        std::uint32_t constexpr kStalkWindow = 11250;               // Marzon's Stalk (DamageLedger)
    }

    // The normal HealthModifier of each boss's DT row (S0 binds all six; s3.6 "Normal built (x2.0)").
    namespace HealthModifier
    {
        float constexpr kTargorr = 56.84f;
        float constexpr kBruegal = 38.34f;
        float constexpr kDextren = 51.50f;
        float constexpr kKam = 57.22f;
        float constexpr kHamhock = 72.13f;
        float constexpr kBazil = 60.09f;
    }

    // Freed guards' damage on a boss per second (s3.6): Targorr's TG5 normal / heroic; the hard mode's free guards
    // (s7 #30 b A).
    NH<std::uint32_t> constexpr kFreedGuardDps{ 45, 625 };
    std::uint32_t constexpr kHardModeGuardDps = 190;

    // Section 3.5 rule 24: no hit under a 1.5 s warning on normal (SYS 4, ruling: teaching below 35).
    std::uint32_t constexpr kWarningFloorMs = 1500;

    // ----------------------------------------------------------------------------------------------------------------
    // The instance save string (section 3.2 item 1): header "STK" (new; the stock script saves nothing, so there is no
    // legacy reader), the 7 boss states, then the extras. New fields go in as new extras (an older save loads them as
    // 0).
    // ----------------------------------------------------------------------------------------------------------------
    char constexpr kSaveHeader[] = "STK";

    enum SaveExtra : std::size_t
    {
        EXTRA_RESCUED_MASK      = 0,    // the committed 12-bit mask
        EXTRA_HARD_MODE         = 1,    // the armed flag
        EXTRA_BRUEGAL_ROLL      = 2,    // DungeonKit::Roll
        EXTRA_COMPANIONS_DEAD   = 3,    // kCompanionInsurgent | kCompanionConvict
    };
    std::size_t constexpr kSaveExtraCount = 4;

    using BossStates = std::array<std::uint32_t, kBossCount>;

    struct StkSave
    {
        BossStates states{};
        std::uint32_t rescuedMask = 0;
        std::uint32_t hardMode = 0;
        std::uint32_t bruegalRoll = DungeonKit::Roll::Unrolled;
        std::uint32_t companionsDead = 0;
    };

    inline std::string FormatStkSave(StkSave const& s)
    {
        std::vector<std::uint32_t> const states(s.states.begin(), s.states.end());
        std::vector<std::uint32_t> extras(kSaveExtraCount, 0);
        extras[EXTRA_RESCUED_MASK] = s.rescuedMask;
        extras[EXTRA_HARD_MODE] = s.hardMode;
        extras[EXTRA_BRUEGAL_ROLL] = s.bruegalRoll;
        extras[EXTRA_COMPANIONS_DEAD] = s.companionsDead;
        return DungeonKit::FormatStates(kSaveHeader, states, extras);
    }

    // One consistent run (states already through SanitizeLoadedState): the mask is 12 bits (a GM may set bits of a
    // trio whose boss lives: kept, the GM path); the flag 0 or 1; slot 6 only with slot 3 DONE and the flag; the roll
    // one of the three values; companions dead only once Hamhock is DONE (before that they do not exist).
    inline void SanitizeStkSave(StkSave& s)
    {
        s.rescuedMask &= kMaskAll;
        s.hardMode = s.hardMode ? 1 : 0;
        if (s.states[BOSS_BAZIL] != DungeonKit::State::Done || !s.hardMode)
            s.states[BOSS_STORM_THE_ROOM] = DungeonKit::State::NotStarted;
        s.bruegalRoll = DungeonKit::SanitizeLoadedRoll(s.bruegalRoll);
        s.companionsDead &= kCompanionsAll;
        if (s.states[BOSS_HAMHOCK] != DungeonKit::State::Done)
            s.companionsDead = 0;
    }

    // Reads this script's "S T K" string. False on anything else (no stock save exists: FACTS-STOCK 1, zero saved
    // instances on map 34).
    inline bool ParseStkSave(std::string const& in, StkSave& out)
    {
        out = StkSave{};
        DungeonKit::StateSave raw;
        if (!DungeonKit::ParseStates(in, kSaveHeader, kBossCount, kSaveExtraCount, raw))
            return false;
        for (std::size_t i = 0; i < kBossCount; ++i)
            out.states[i] = raw.states[i];
        out.rescuedMask = raw.extras[EXTRA_RESCUED_MASK];
        out.hardMode = raw.extras[EXTRA_HARD_MODE];
        out.bruegalRoll = raw.extras[EXTRA_BRUEGAL_ROLL];
        out.companionsDead = raw.extras[EXTRA_COMPANIONS_DEAD];
        SanitizeStkSave(out);
        return true;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Section 3.5 rule 29 (LESSONS L1): every boss calls NoAssist (StockadeKit.h) each UpdateAI, before UpdateVictim.
    // The files of the boss WPs (host-tested: each `struct boss_` in them has a StockadeRework::NoAssist(me) call;
    // every boss_*.cpp of the folder is listed).
    // ----------------------------------------------------------------------------------------------------------------
    inline std::array<char const*, 6> constexpr kBossFiles{ {
        "boss_targorr_rework.cpp", "boss_bruegal_ironknuckle_rework.cpp", "boss_dextren_ward_rework.cpp",
        "boss_kam_deepfury_rework.cpp", "boss_hamhock_rework.cpp", "boss_bazil_thredd_rework.cpp",
    } };

    // A slot's state, TO_BE_DECIDED read as NOT_STARTED (before the first Update settles it).
    constexpr std::uint32_t SettledSlotState(std::uint32_t state)
    {
        return state == DungeonKit::State::ToBeDecided ? DungeonKit::State::NotStarted : state;
    }
}

#endif
