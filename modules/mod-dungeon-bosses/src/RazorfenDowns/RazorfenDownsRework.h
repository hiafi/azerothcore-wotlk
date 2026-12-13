/*
 * mod-dungeon-bosses, Razorfen Downs (map 129): the shared ids, boss slots, data ids, the instance's pure rules (the
 * gong, the idol fires and the brazier, the rare roll, the end NPC, the hard mode The Long Cold and the Coldbringer's
 * Phylactery), the measured points, rooms, health and the save string of the Razorfen Downs build
 * (.agents/plans/razorfen-downs-build/razorfen-downs-build.HANDOFF.md sections 3.2, 3.3, 3.6 to 3.8 and the user's
 * rulings in section 10; build spec docs/dungeons/razorfen-downs-rework.md, whose later rulings win).
 *
 * Pure: no engine headers (only the shared kit's pure DungeonKit*.h), so every <Boss>Logic.h and its host test can
 * include it. Engine glue: RazorfenDownsShared.h (F76) and RazorfenDownsKit.h (P3, P6, P8, KT-RFD's Climb); the shared
 * kit (src/Kit/) under all of it.
 *
 * Ownership: this file belongs to WP-S0 until it reports, then to the orchestrator. A boss WP keeps its spell ids
 * (inside its slice below), its script-local enums and its tuning (`namespace Tune`) in its own <Boss>Logic.h, and
 * asks for a change here in its report ("Shared-file request"). The gear stage's files (razorfen_downs_items.cpp,
 * razorfen_downs_hard_mode_items.cpp, their Logic, Common and Engine headers) are not this build's.
 *
 * Mirrored stock code (AGENTS.md credit rule): the stock instance
 * (src/server/scripts/Kalimdor/RazorfenDowns/instance_razorfen_downs.cpp, untouched; Yehonal, Kargatum, Kitzunu,
 * Skjalf, Francesco Borzi) defines the data namespace this file keeps (148917 the gong phase, 152097 the idol fires)
 * and the two rules carried here: the three idol fire objects are deleted on create once the fires are DONE, and the
 * gong is not selectable once its phase is DONE. Its save "RFD <gong> <fires>" is read as a legacy string.
 *
 * Frame: +x is north, +y is west (WoW's own). DB positions are exact ([DB]); every other point and room is [navmesh
 * estimate] (NAVMESH-REPORT sections 3 to 10) or [derived]. The rooms are the NAVMESH mesh areas' boxes with 1 yd of
 * margin and a z band of about [floor - 2, top + 3]; a boss WP that needs a tighter pick area cuts its own in its
 * Logic header. The playtest checks the edges with `.dbtest rfd where` and .gps.
 */

#ifndef MOD_DUNGEON_BOSSES_RAZORFEN_DOWNS_REWORK_H
#define MOD_DUNGEON_BOSSES_RAZORFEN_DOWNS_REWORK_H

#include "DungeonKitArena.h"
#include "DungeonKitMath.h"
#include "DungeonKitState.h"
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace RazorfenDownsRework
{
    using DungeonKit::Arena;
    using DungeonKit::ArenaRegion;
    using DungeonKit::NH;
    using DungeonKit::Vec2;

    std::uint32_t constexpr kMapRazorfenDowns = 129;
    // The stock instance name (section 3.2, section 7 #2): modules load after the core scripts, and a database-bound
    // script registered later under the same name replaces the earlier one, so instance_template 129 is untouched.
    char constexpr kInstanceScriptName[] = "instance_razorfen_downs";
    // `.dbtest rfd <key> <subcommand>`: the kit shell's command name, nested under the shared `.dbtest` root.
    char constexpr kTestCommand[] = "dbtest rfd";
    // DungeonKit::LogMechanic(kLogDungeon, "<key>", "<mechanic>", ...) = "razorfen-downs-build <key> <mechanic>"
    // (section 3.2: one line per firing with hp=<pct> t=<s>, one pull line per pull).
    char constexpr kLogDungeon[] = "razorfen-downs-build";

    // ----------------------------------------------------------------------------------------------------------------
    // Boss slots (InstanceScript::SetBossNumber(kBossCount)) in DungeonEncounter bit order: the client's lockout list,
    // the completed-encounter mask and DC's roster read them. The Idol takes the free bit 4 (encounter 1179, S0's row).
    // Ragglesnout has no slot (section 7 #10 A): his kill is a rare flag (DATA_RAGGLESNOUT_KILLED). The order is fixed:
    // the save string stores the states by position.
    // ----------------------------------------------------------------------------------------------------------------
    enum RazorfenDownsBosses : std::uint32_t
    {
        SLOT_TUTENKASH      = 0,    // D2, encounter 434
        SLOT_MORDRESH       = 1,    // D3, encounter 435
        SLOT_GLUTTON        = 2,    // D4, encounter 436
        SLOT_AMNENNAR       = 3,    // D6 and D6H, encounter 437: the run's end (LFG 20, heroic LFG 337)
        SLOT_IDOL           = 4,    // D1, encounter 1179 (new, S0): the controller on Belnistrasz owns it
    };
    std::uint32_t constexpr kBossCount = 5;

    inline std::array<char const*, kBossCount> constexpr kBossNames{ {
        "Tuten'kash", "Mordresh Fire Eye", "Glutton", "Amnennar the Coldbringer", "The Idol",
    } };

    // The log keys ("razorfen-downs-build <key> ...") and the `.dbtest rfd <key>` tables, by slot; then the three
    // keys without a slot.
    inline std::array<char const*, kBossCount> constexpr kBossKeys{ {
        "tutenkash", "mordresh", "glutton", "amnennar", "idol",
    } };
    char constexpr kRagglesnoutKey[] = "ragglesnout";   // D5 (the rare)
    char constexpr kLongColdKey[] = "longcold";         // D6H's log key and `.dbtest rfd longcold` table
    char constexpr kPhylacteryKey[] = "phylactery";     // D6H's GO: `.dbtest rfd phylactery`

    // The route order (section 3.12, DC's orderOverride): the Idol, Tuten'kash, Mordresh, Glutton, (Ragglesnout, no
    // slot), Amnennar.
    inline std::array<std::uint32_t, kBossCount> constexpr kRouteOrder{ {
        SLOT_IDOL, SLOT_TUTENKASH, SLOT_MORDRESH, SLOT_GLUTTON, SLOT_AMNENNAR,
    } };

    // The DungeonEncounter rows by slot (FACTS-STOCK 9): stock 434 to 437; the Idol's 1179 is S0's
    // (source/world/dungeons/razorfen_downs.py, OrderIndex -1000: first on the route, credit Plaguemaw 7356). Heroic
    // copies 1180 to 1184 are WP-H's (paired by OrderIndex and Bit; DT pins the pairing).
    inline std::array<std::uint32_t, kBossCount> constexpr kEncounterNormal{ { 434, 435, 436, 437, 1179 } };
    std::uint32_t constexpr kEncounterIdol = 1179;
    std::uint32_t constexpr kEncounterHeroicFirst = 1180;
    std::uint32_t constexpr kEncounterHeroicLast = 1184;
    std::uint32_t constexpr kLfgNormal = 20;            // its final encounter 437 (Amnennar)
    std::uint32_t constexpr kLfgHeroic = 337;           // WP-H's copy
    std::uint32_t constexpr kMapDifficultyHeroic = 1017;
    std::uint32_t constexpr kAccessRequirementHeroic = 139;

    // ----------------------------------------------------------------------------------------------------------------
    // InstanceScript::SetData / GetData ids. 148917 and 152097 keep the stock meaning (rule 113); the build's own ids
    // start at 100. A Set the rules refuse is logged and ignored.
    // ----------------------------------------------------------------------------------------------------------------
    enum RazorfenDownsData : std::uint32_t
    {
        // Stock. The gong phase (section 7 #15 A, one ring): 0 not rung, 1 rung (Tuten'kash is up), 3 DONE (he is
        // dead). Get: the phase (saved; a reload reads 0 unless DONE: his summon is gone). Set(0): reopen the gong
        // (refused while slot 0 is DONE or he lives); Set(1): rung (the instance also writes it when he is summoned
        // while the phase is 0); Set(3): DONE (the instance writes it at slot 0 DONE). The gong is selectable at 0
        // only.
        DATA_GONG               = 148917,
        // Stock. The idol fires: Set(any) DONE (the instance also writes it at slot 4 DONE); Get: NOT_STARTED or DONE.
        DATA_FIRES              = 152097,

        // The hard mode The Long Cold (section 3.7). Get: the armed flag (saved; holds through wipes and reloads
        // until Amnennar is DONE). Set(1): arm, Set(0): undo (the Phylactery's second use), each only while
        // PhylacteryOpen (refused and logged otherwise). Bots never send it (the Phylactery refuses a bot, D6H).
        DATA_LONG_COLD_ARMED    = 100,
        DATA_RAGGLESNOUT_ROLL   = 101,  // Get: DungeonKit::Roll (0 unrolled, 1 present, 2 absent), saved; Set once
        DATA_IDOL_STATE         = 102,  // Get: slot 4's state (read only, for DC)
        DATA_PHYLACTERY_USED    = 103,  // Get: 1 once the Phylactery armed the flag this lockout (saved; GM clears)
        // Get: 1 while Amnennar's current (or last) pull is the hard mode: decided by the instance at his pull (slot 3
        // IN_PROGRESS with the flag on heroic); the loot bit follows it. Not saved (a pull never survives a reload).
        DATA_LONG_COLD_PULL     = 104,
        DATA_PHYLACTERY_OPEN    = 105,  // Get: 1 while the Phylactery may be used now (PhylacteryOpen)
        DATA_RAGGLESNOUT_KILLED = 106,  // Get: 1 once Ragglesnout died this lockout (saved; the instance sets it)

        // GM test commands (.dbtest rfd; never sent by a boss)
        DATA_GM_SLOT            = 190,  // Set((slot << 8) | state): past the DONE-stays-DONE rule
        DATA_GM_LONG_COLD       = 191,  // Set(0 | 1): the armed flag (heroic only to arm; never while Amnennar fights)
        DATA_GM_RARE            = 192,  // Set(1 | 2): the roll forced present or absent (a present rare respawned)
        DATA_GM_RESET           = 193,  // Set(1): every slot NOT_STARTED, the gong, fires, flags and roll cleared
        DATA_GM_SPAWN_RAGGLESNOUT = 194,    // Set(1): the roll forced present and his spawn respawned
        DATA_GM_GONG            = 195,  // Set(0): the gong reopened whatever the rule says (Tuten'kash despawned)
        DATA_GM_FIRES           = 196,  // Set(0): the fires back (respawned on the next load); Set(1): DONE
    };

    // InstanceScript::GetGuidData ids. The spawned slot bosses come from LoadObjectData (kGuidBossBase + slot:
    // Mordresh, Glutton and Amnennar; Tuten'kash and Plaguemaw are summons, tracked by the instance under their own
    // ids).
    std::uint32_t constexpr kGuidBossBase = 200;        // + slot: 201 to 203
    std::uint32_t constexpr kGuidRagglesnout = 210;     // DB spawn (ObjectData)
    std::uint32_t constexpr kGuidBelnistrasz = 211;     // DB spawn (ObjectData): the Idol's controller
    std::uint32_t constexpr kGuidTutenkash = 212;       // the gong's summon, while it lives
    std::uint32_t constexpr kGuidPlaguemaw = 213;       // the Idol's last summon, while it lives
    std::uint32_t constexpr kGuidBrazier = 220;         // GO 152097 (the instance's summon)
    std::uint32_t constexpr kGuidGong = 221;            // GO 148917
    std::uint32_t constexpr kGuidPhylactery = 222;      // GO 301590 (D6H's spawn)
    std::uint32_t constexpr kGuidEndNpc = 223;          // creature 301997 (the instance's summon)

    // An action the instance sends the end NPC's AI on arrival (Q: the quest marks sync on it, RK W32).
    std::int32_t constexpr kActionEndNpcArrive = 1;

    // ----------------------------------------------------------------------------------------------------------------
    // Creatures and objects
    // ----------------------------------------------------------------------------------------------------------------
    enum RazorfenDownsCreatures : std::uint32_t
    {
        // Stock bosses (each bound by S0's DT stub to its rework script)
        NPC_TUTENKASH               = 7355,     // boss_tutenkash_rework (D2; the gong's summon)
        NPC_PLAGUEMAW               = 7356,     // boss_plaguemaw_rework (D1; the Idol's last summon)
        NPC_MORDRESH                = 7357,     // boss_mordresh_fire_eye_rework (D3)
        NPC_GLUTTON                 = 8567,     // boss_glutton_rework (D4)
        NPC_RAGGLESNOUT             = 7354,     // boss_ragglesnout_rework (D5; the rare)
        NPC_AMNENNAR                = 7358,     // boss_amnennar_the_coldbringer_rework (D6, D6H)
        NPC_BELNISTRASZ             = 8516,     // npc_belnistrasz_rework (D1: the Idol's controller)

        // Stock units the build touches
        NPC_FROST_SPECTRE           = 8585,     // Amnennar's spectres (D6, untargetable)
        NPC_MALCIN                  = 12865,    // Ambassador Malcin: S0 moves his spawn in, Q owns the template
        NPC_IDOL_ROOM_SPAWNER       = 8611,     // the stock idol event's spawner (unused by the rework)
        NPC_TOMB_FIEND              = 7349,     // the gong's summon group (summons only)
        NPC_TOMB_REAVER             = 7351,

        // New (section 3.3: 301970 to 302019)
        NPC_PATRON                  = 301970,   // D1: the idol waves
        NPC_FLAMECALLER             = 301971,
        NPC_CAPTAIN                 = 301972,
        NPC_CHEF                    = 301973,
        NPC_IDOL_OVEN_TRIGGER       = 301974,
        NPC_IDOL_MOUTH_TRIGGER      = 301975,
        NPC_STRAND_ANCHOR           = 301976,   // D2
        NPC_TUTENKASH_STALKER_1     = 301977,
        NPC_TUTENKASH_STALKER_2     = 301978,
        NPC_FAITHFUL_SKELETON       = 301979,   // D3
        NPC_FLAMING_SKELETON        = 301980,
        NPC_CLUSTER_STALKER         = 301981,
        NPC_CORPSE_FIRST            = 301982,   // D4: the five corpses 301982 to 301986
        NPC_CORPSE_LAST             = 301986,
        NPC_BILE_STALKER            = 301987,
        NPC_BURST_STALKER           = 301988,   // D5
        NPC_AMNENNAR_STORM          = 301989,   // D6 (301990 is free: user #47 B, the shadow turn is an aura)
        NPC_DND_STALKER             = 301991,
        NPC_RAMP_STORM              = 301992,   // D6H
        NPC_RAMP_SPECTRE            = 301993,   // reserved, unused (the ramp spectres are 8585)
        NPC_LANDING_STALKER_1       = 301994,   // reserved, unused (the landings need no stalker)
        NPC_PHYLACTERY_GLOW_STALKER = 301995,   // the armed Phylactery's glow (TheLongCold::NPC_PHYLACTERY_GLOW)
        NPC_ENTRANCE_NPC            = 301996,   // Q (normal only, section 7 #41 A)
        NPC_END_NPC                 = 301997,   // Q; the instance summons it at slot 3 DONE (both difficulties)
    };

    enum RazorfenDownsObjects : std::uint32_t
    {
        GO_GONG                     = 148917,
        GO_IDOL_OVEN_FIRE           = 151951,
        GO_IDOL_CUP_FIRE            = 151952,
        GO_IDOL_MOUTH_FIRE          = 151973,
        GO_BELNISTRASZS_BRAZIER     = 152097,   // quest 3525's ender: the instance's summon at slot 4 DONE
        GO_COLDBRINGERS_PHYLACTERY  = 301590,   // go_coldbringers_phylactery (D6H; its template and spawn rows)
    };

    constexpr bool IsIdolFire(std::uint32_t goEntry)
    {
        return goEntry == GO_IDOL_OVEN_FIRE || goEntry == GO_IDOL_CUP_FIRE || goEntry == GO_IDOL_MOUTH_FIRE;
    }

    struct IdSlice
    {
        std::uint32_t first;
        std::uint32_t last;

        constexpr bool Contains(std::uint32_t id) const { return id >= first && id <= last; }
        constexpr std::uint32_t Size() const { return last - first + 1; }
    };

    // Spells (section 3.3; ids.yaml `razorfen_downs`). A WP mints only inside its own slice.
    IdSlice constexpr kSpellsReservation{ 221600, 222199 };
    IdSlice constexpr kSpellsIdol{ 221600, 221699 };            // D1 (five units, waves, Oven Heat, Breath, Devour)
    IdSlice constexpr kSpellsTutenkash{ 221700, 221759 };       // D2
    IdSlice constexpr kSpellsMordresh{ 221760, 221819 };        // D3
    IdSlice constexpr kSpellsGlutton{ 221820, 221879 };         // D4
    IdSlice constexpr kSpellsRagglesnout{ 221880, 221899 };     // D5 (light slot)
    IdSlice constexpr kSpellsAmnennar{ 221900, 221979 };        // D6
    IdSlice constexpr kSpellsLongCold{ 221980, 222079 };        // D6H
    IdSlice constexpr kSpellsShared{ 222080, 222129 };          // S0 and KT helpers, copies (through the orchestrator)
    IdSlice constexpr kSpellsQuests{ 222130, 222159 };          // the instance and Q
    IdSlice constexpr kSpellsSpare{ 222160, 222199 };           // ask the orchestrator

    inline std::array<IdSlice, 10> constexpr kSpellSlices{ {
        kSpellsIdol, kSpellsTutenkash, kSpellsMordresh, kSpellsGlutton, kSpellsRagglesnout, kSpellsAmnennar,
        kSpellsLongCold, kSpellsShared, kSpellsQuests, kSpellsSpare,
    } };

    // Creatures (section 3.3) by owner.
    IdSlice constexpr kCreaturesReservation{ 301970, 302019 };
    IdSlice constexpr kCreaturesIdol{ 301970, 301975 };         // D1: Patron, Flamecaller, Captain, Chef, triggers
    IdSlice constexpr kCreaturesTutenkash{ 301976, 301978 };    // D2: strand anchor, stalkers
    IdSlice constexpr kCreaturesMordresh{ 301979, 301981 };     // D3: Faithful, Flaming, cluster stalker
    IdSlice constexpr kCreaturesGlutton{ 301982, 301987 };      // D4: the five corpses, Bile stalker
    IdSlice constexpr kCreaturesRagglesnout{ 301988, 301988 };  // D5: the burst stalker
    IdSlice constexpr kCreaturesAmnennar{ 301989, 301991 };     // D6: storm, Death and Decay stalker (301990 free)
    IdSlice constexpr kCreaturesLongCold{ 301992, 301995 };     // D6H: ramp storm, Phylactery glow (301993-4 unused)
    IdSlice constexpr kCreaturesQuests{ 301996, 301997 };       // Q: the entrance and end NPCs
    IdSlice constexpr kCreaturesSpare{ 301998, 302019 };        // ask the orchestrator

    IdSlice constexpr kGameObjectsReservation{ 301590, 301599 };
    IdSlice constexpr kSpellVisualsReservation{ 94140, 94169 };     // WP V
    IdSlice constexpr kDisplaysReservation{ 90400, 90419 };         // CDI / CMD (held; WP V)

    // Drill tags (section 3.9; 1050-1199): each boss header owns its block.
    IdSlice constexpr kDrillTagBlock{ 1050, 1199 };
    IdSlice constexpr kDrillTagsShared{ 1050, 1059 };
    IdSlice constexpr kDrillTagsIdol{ 1060, 1079 };                 // 1070-1079: the Idol's heroic half
    IdSlice constexpr kDrillTagsTutenkash{ 1080, 1099 };
    IdSlice constexpr kDrillTagsMordresh{ 1100, 1119 };
    IdSlice constexpr kDrillTagsGlutton{ 1120, 1139 };
    IdSlice constexpr kDrillTagsRagglesnout{ 1140, 1149 };
    IdSlice constexpr kDrillTagsAmnennar{ 1150, 1169 };
    IdSlice constexpr kDrillTagsLongCold{ 1170, 1189 };
    IdSlice constexpr kDrillTagsSpare{ 1190, 1199 };

    // The boss immunity set (section 7 #35): every reworked boss and the Chef use Wailing Caverns' 1977 (-229 + STUN +
    // HORROR); 1979 only if a boss must keep a stock school immunity.
    std::uint32_t constexpr kImmunityBoss = 1977;
    std::uint32_t constexpr kImmunityBossMask = 1234599078u;

    // ----------------------------------------------------------------------------------------------------------------
    // Points [DB] unless marked
    // ----------------------------------------------------------------------------------------------------------------
    struct Point3
    {
        float x = 0.f;
        float y = 0.f;
        float z = 0.f;
        float o = 0.f;

        constexpr Vec2 XY() const { return { x, y }; }
    };

    // Places
    Point3 constexpr kZoneIn{ 2592.55f, 1107.5f, 51.29f, 4.74f };                  // areatrigger 442, Finder start
    Point3 constexpr kEntranceNpcSpot{ 2589.4736f, 1091.4774f, 52.699f, 1.2568f };  // [GPS] Q's spawn
    Point3 constexpr kCheckpointCell6{ 2401.5f, 1053.5f, 41.9f, 0.f };             // CP-RFD (section 7 #29 A)

    // The idol room (D1). Belnistrasz channels at the channel point (the S0 rev moves him there, facing the mouth).
    Point3 constexpr kChannelPoint{ 2575.6f, 950.1f, 52.8f, 5.39f };
    Point3 constexpr kIdolMouth{ 2582.49f, 941.55f, 64.26f, 0.f };                 // GO 151973's spot
    Point3 constexpr kIdolOven{ 2586.83f, 937.34f, 54.63f, 0.f };                  // GO 151951's spot
    // The walkable exits the idol room's units enter by (section 7 #22 A) [navmesh estimate]: the waves by NW and SW,
    // Plaguemaw by NE (the user's GM answer (d), HANDOFF section 10). The east exit (2578.5, 927.5, 56.5) is dropped:
    // its spot is under the ground.
    inline std::array<Point3, 3> constexpr kIdolExits{ {
        { 2598.0f, 981.2f, 54.6f, 0.f },    // NW, 11 wide
        { 2549.8f, 975.4f, 51.1f, 0.f },    // SW, 9.8 wide
        { 2597.7f, 945.7f, 54.2f, 0.f },    // NE, 4.5 wide (Plaguemaw only)
    } };
    // The stock brazier summon point (npc_belnistrasz EVENT_COMPLETE) and its rotation.
    Point3 constexpr kBrazierSpot{ 2577.196f, 947.078f, 53.168f, 2.356f };
    std::array<float, 4> constexpr kBrazierRotation{ { 0.f, 0.f, 0.9238796f, 0.3826832f } };
    Point3 constexpr kBelnistraszHall{ 2610.66f, 730.583f, 54.652f, 0.f };         // his stock spot (vacated)

    // Tuten'kash (D2): the gong and his fight spot (his summon group's spot, the S0 rev). The user's GM spot in the
    // room west of the gong (HANDOFF section 10, GM (b) and #14 A); the web cavern (2543.0, 909.0, 46.3) is unused.
    // The name stays (DC, the tests and `.dbtest rfd go` read it).
    Point3 constexpr kGong{ 2552.44f, 856.98f, 51.49f, 2.69f };                    // guid 32045
    Point3 constexpr kWebFightSpot{ 2517.68f, 859.25f, 47.68f, 0.636f };           // [GPS] the user's .gps

    // Mordresh (D3)
    Point3 constexpr kMordreshSpawn{ 2466.62f, 671.44f, 63.47f, 0.f };             // guid 87187 (on his mound)
    Point3 constexpr kMordreshFoot{ 2472.7f, 686.6f, 55.3f, 0.f };                 // the fight spot at the foot
    // Malcin (S0 rev: guid 13987 moved in). F-Q, the user (R-Q m2): about 10 yd farther out than S0's (2451.8, 700.2),
    // so a group that pulls Mordresh with him alive does not drag him in: 35.5 yd from the foot, 45.3 from Mordresh
    // (2D), 26.6 from flock cluster D (the nearest), clearance 4.6 on the B0 mesh (floor z 55.91), facing the foot.
    Point3 constexpr kMalcinSpot{ 2449.3f, 713.3f, 55.9f, 5.43f };

    // Glutton (D4): his spawn against the NE wall and the five normal corpse cells (section 7 #24 B: the heroic
    // repeats lie beside their twins, D4's).
    Point3 constexpr kGluttonSpawn{ 2468.71f, 1006.83f, 23.76f, 0.f };             // guid 87242
    inline std::array<Point3, 5> constexpr kGluttonCorpses{ {
        { 2462.8f, 1019.2f, 25.1f, 0.f }, { 2455.2f, 1028.2f, 26.5f, 0.f }, { 2446.8f, 1035.8f, 26.0f, 0.f },
        { 2435.8f, 1041.8f, 24.7f, 0.f }, { 2430.2f, 1044.2f, 24.5f, 0.f },    // the tip's z [derived]
    } };

    // Ragglesnout (D5)
    Point3 constexpr kRagglesnoutSpawn{ 2364.75f, 904.52f, 28.77f, 0.f };          // guid 247108
    Point3 constexpr kRagglesnoutLeash{ 2402.10f, 905.32f, 30.48f, 3.071f };       // the GM's .gps (2026-12-13)

    // Amnennar (D6, D6H)
    Point3 constexpr kAmnennarSpawn{ 2403.37f, 960.93f, 55.14f, 0.f };             // guid 87209
    Point3 constexpr kAmnennarExit{ 2383.8f, 987.1f, 54.3f, 0.f };                 // the one real exit, 17.5 wide
    Point3 constexpr kLanding1{ 2398.0256f, 930.129f, 42.1578f, 0.047f };          // [GPS] the climb's first landing
    Point3 constexpr kLanding2{ 2349.2146f, 962.0936f, 42.3216f, 5.348f };         // [GPS] the second; the Phylactery
    Point3 constexpr kEndNpcSpot{ 2383.3774f, 971.5071f, 55.7461f, 5.8921f };      // [GPS] the end NPC (ruling 33)

    // The spawns that stay down while their slot is DONE (RB-63; InstanceScript::RegisterBossSpawn). Tuten'kash and
    // Plaguemaw are summons (nothing to hold); Ragglesnout has no slot (his DB respawn time keeps him dead).
    struct BossSpawn
    {
        std::uint32_t guid;
        std::uint32_t slot;
    };
    inline std::array<BossSpawn, 3> constexpr kBossSpawns{ {
        { 87187, SLOT_MORDRESH }, { 87242, SLOT_GLUTTON }, { 87209, SLOT_AMNENNAR },
    } };
    std::uint32_t constexpr kRagglesnoutSpawnGuid = 247108;
    std::uint32_t constexpr kBelnistraszSpawnGuid = 87171;
    std::uint32_t constexpr kMalcinSpawnGuid = 13987;
    // The Coldbringer's Phylactery's spawn (the S0 rev; heroic only, spawnMask 2): its entry's block, x10.
    std::uint32_t constexpr kPhylacterySpawnGuid = 3015900;

    // ----------------------------------------------------------------------------------------------------------------
    // The gong (section 3.2, section 7 #15 A: one ring)
    // ----------------------------------------------------------------------------------------------------------------
    std::uint32_t constexpr kGongNotRung = DungeonKit::State::NotStarted;     // 0
    std::uint32_t constexpr kGongRung = DungeonKit::State::InProgress;        // 1
    std::uint32_t constexpr kGongDone = DungeonKit::State::Done;              // 3

    // A loaded gong phase: DONE stays, anything else reads 0 (Tuten'kash is a summon: a reload has none, so the gong
    // rings again). Slot 0 DONE makes it DONE.
    constexpr std::uint32_t LoadedGongPhase(std::uint32_t phase, std::uint32_t tutenkashSlot)
    {
        return phase == kGongDone || tutenkashSlot == DungeonKit::State::Done ? kGongDone : kGongNotRung;
    }

    // The phase a SetData(148917, wanted) leaves, or nothing when refused.
    constexpr std::optional<std::uint32_t> GongWrite(std::uint32_t current, std::uint32_t wanted,
        std::uint32_t tutenkashSlot, bool tutenkashAlive)
    {
        switch (wanted)
        {
            case kGongNotRung:
                if (current == kGongDone || tutenkashSlot == DungeonKit::State::Done || tutenkashAlive)
                    return std::nullopt;
                return kGongNotRung;
            case kGongRung:
                if (current != kGongNotRung)
                    return std::nullopt;
                return kGongRung;
            case kGongDone:
                if (current == kGongDone)
                    return std::nullopt;
                return kGongDone;
            default:
                return std::nullopt;
        }
    }

    // The gong can be rung (the stock rule kept its NOT_SELECTABLE flag at DONE only; one ring needs it at 1 too).
    constexpr bool GongSelectable(std::uint32_t phase)
    {
        return phase == kGongNotRung;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The idol fires and the brazier (section 3.2, section 7 #16 A, #39)
    // ----------------------------------------------------------------------------------------------------------------
    // A stock fires value as stored: DONE or nothing.
    constexpr std::uint32_t FiresValue(std::uint32_t v)
    {
        return v == DungeonKit::State::Done ? DungeonKit::State::Done : DungeonKit::State::NotStarted;
    }

    // The brazier (quest 3525's ender) is summoned with no despawn at slot 4 DONE and again after a reload while it
    // is DONE; only where its grid is loaded (the watch retries).
    constexpr bool BrazierDue(std::uint32_t idolSlot, bool present, bool gridLoaded)
    {
        return idolSlot == DungeonKit::State::Done && !present && gridLoaded;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The rare (section 7 #17 A): rolled once per instance at the first Update, saved
    // ----------------------------------------------------------------------------------------------------------------
    std::uint32_t constexpr kRarePresentPct = 30;
    std::uint32_t constexpr kRareDespawnDelayMs = 1000;

    constexpr bool RareHidden(std::uint32_t roll)
    {
        return roll == DungeonKit::Roll::Absent;
    }

    constexpr bool RareDespawnNow(std::uint32_t roll, bool alive, bool inCombat)
    {
        return alive && !inCombat && RareHidden(roll);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The end NPC (ruling 33, section 7 #41 A): summoned at slot 3 DONE and on load while DONE, both difficulties
    // ----------------------------------------------------------------------------------------------------------------
    constexpr bool EndNpcDue(std::uint32_t amnennarSlot, bool present, bool gridLoaded)
    {
        return amnennarSlot == DungeonKit::State::Done && !present && gridLoaded;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The hard mode: The Long Cold (section 3.7, rule 120). The Coldbringer's Phylactery (D6H's GO script, human users
    // only, heroic only) arms the flag before Amnennar's pull and undoes it on a second use; D6H also refuses it while
    // a hostile stock unit lives within 12 yd of either landing (section 7 #27 A). The instance decides at his pull
    // whether it is the hard mode (heroic with the flag), lights the loot bit then (never in JustDied) and spends the
    // flag at his DONE.
    // ----------------------------------------------------------------------------------------------------------------
    constexpr bool PhylacteryOpen(bool heroic, std::uint32_t amnennarSlot)
    {
        return heroic && amnennarSlot != DungeonKit::State::InProgress && amnennarSlot != DungeonKit::State::Done;
    }

    // A Set of DATA_LONG_COLD_ARMED: the Phylactery open and a real change.
    constexpr bool LongColdArmAllowed(bool heroic, std::uint32_t amnennarSlot, std::uint32_t flag,
        std::uint32_t wanted)
    {
        return PhylacteryOpen(heroic, amnennarSlot) && (wanted ? 1u : 0u) != (flag ? 1u : 0u);
    }

    // Amnennar's pull is the hard mode (the instance decides at slot 3 IN_PROGRESS).
    constexpr bool LongColdPull(bool heroic, std::uint32_t flag)
    {
        return heroic && flag != 0;
    }

    // The loot bit on his body: the hard mode pull, while he fights (a wipe's reset body starts unlit again).
    constexpr bool LongColdLootLit(bool armedPull, std::uint32_t amnennarSlot)
    {
        return armedPull && amnennarSlot == DungeonKit::State::InProgress;
    }

    // `.dbtest rfd hardmode arm|undo`: heroic only to arm; never while he fights or once he is DONE.
    constexpr bool GmLongColdAllowed(bool heroic, std::uint32_t amnennarSlot, std::uint32_t value)
    {
        return (value == 0 || heroic) && amnennarSlot != DungeonKit::State::InProgress
            && amnennarSlot != DungeonKit::State::Done;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // DONE stays DONE (RB-63): BossAI::_Reset writes NOT_STARTED on every reset; only the GM reopens a slot.
    // ----------------------------------------------------------------------------------------------------------------
    constexpr bool BossStateChangeAllowed(std::uint32_t current, std::uint32_t wanted, bool gm)
    {
        return gm || current != DungeonKit::State::Done || wanted == DungeonKit::State::Done;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Rooms (section 3.8; NAVMESH sections 4, 5). Boxes with about 1 yd of margin. A boss WP that needs a tighter area
    // cuts its own.
    // ----------------------------------------------------------------------------------------------------------------
    inline ArenaRegion Box(float x0, float x1, float y0, float y1, float zMin, float zMax)
    {
        return ArenaRegion::Polygon({ { x0, y0 }, { x1, y0 }, { x1, y1 }, { x0, y1 } }, zMin, zMax);
    }

    // The idol room (t 5): x 2554.8..2602.2 by y 931.8..976.8, z 51.7..60.2 (1,220 sq yd)
    inline Arena IdolArena() { return Arena(Box(2553.8f, 2603.2f, 930.8f, 977.8f, 49.7f, 63.2f)); }
    // The Idol's wipe check (rule 112) also counts a living player in the NW or SW doorway (the user: R-1-A Q2 yes):
    // the room plus each corridor's floor out past its exit point and the waves' 3 yd jitter (F-1c,
    // navmesh/scripts/idol_door.py; NW z 53..58 rising west, SW z 50..52 between the raised ledges). NE is inside the
    // room box already. D1 reads it for every player (the wipe, Plaguemaw's arena guard, RF-1 m1, the heat, the picks
    // and the wave targeting, RF-1 Q1 B); the start's hostile count keeps IdolHostileArena (below).
    inline Arena IdolWipeArena()
    {
        return Arena(std::vector<ArenaRegion>{ Box(2553.8f, 2603.2f, 930.8f, 977.8f, 49.7f, 63.2f),
            Box(2591.0f, 2603.5f, 977.8f, 987.5f, 49.7f, 60.f), Box(2544.5f, 2553.8f, 969.5f, 979.5f, 49.7f, 55.f) });
    }
    // The Idol's start-time hostile count (section 7 #21 A): IdolArena's box with its z top cut to DC's Idol clear band
    // (z 55.1 +- 5.5, so 49.6..60.6; the floor reads 50.0..60.3, the level above starts at 63.7). Never the doorways:
    // the stock packs 12-17 yd past them stand outside DC's 40 yd clear, and a count that reached them would refuse
    // every bot start (F-1b request 1). The box's far corner is 39.1 yd from the channel point.
    inline Arena IdolHostileArena() { return Arena(Box(2553.8f, 2603.2f, 930.8f, 977.8f, 49.7f, 60.6f)); }
    // The room west of the gong (F-1c, navmesh/scripts/tuten_west.py: band z 44..50.5, t 4, capped 30 yd from the
    // spot, where its four exits leave): x 2489.2..2544.2 by y 834.8..886.2, z 46.1..52.3 (2,020 sq yd, 91% of its
    // hull), the hull out 1 yd. The gong platform (x 2544..2558) stays outside.
    inline Arena TutenkashArena()
    {
        return Arena(ArenaRegion::Polygon({ { 2506.6f, 881.5f }, { 2490.2f, 863.6f }, { 2491.8f, 842.3f },
            { 2500.3f, 833.7f }, { 2520.0f, 834.3f }, { 2540.4f, 842.4f }, { 2544.2f, 847.4f }, { 2545.3f, 873.1f },
            { 2536.8f, 883.7f }, { 2516.6f, 887.3f } }, 44.1f, 54.3f));
    }
    // The cavern at t 10: x 2442.8..2513.8 by y 642.2..742.2, z 51.8..62.0, the mound to 64.8 (3,976 sq yd)
    inline Arena MordreshArena() { return Arena(Box(2441.8f, 2514.8f, 641.2f, 743.2f, 49.8f, 67.8f)); }
    // The hall at t 8: x 2424.2..2476.2 by y 1000.2..1051.2, z 24.0..29.5 (1,370 sq yd)
    inline Arena GluttonArena() { return Arena(Box(2423.2f, 2477.2f, 999.2f, 1052.2f, 22.f, 32.5f)); }
    // The room at t 8: x 2370.8..2422.2 by y 940.2..988.2, z 53.8..66.3 (1,717 sq yd; the raised part to the north).
    // The south edge stops at y 988.0, not the mesh's 988.2 plus 1 (RF-1 m2): climb 1's ramp runs under the room's
    // edge at y about 988.5 (s 88-104, z 52.0-53.2, NAVMESH 5.8), and the guard runs mid-climb (#56 C), so a climber
    // there must never count as inside. The same edge as The Long Cold's arrival (kArrivalYMax).
    inline Arena AmnennarArena() { return Arena(Box(2369.8f, 2423.2f, 939.2f, 988.f, 51.8f, 69.3f)); }
    // The nook (t 3: x 2349.2..2367.2 by y 895.2..913.2, z 28.8..37.4) plus the cave out past the GM's leash spot
    // (2402.1, 905.3; t 8 to x 2394.2, the mesh floor at z 30.2..32.2 on to x 2408), section 7 #23 A (LS B13). The top
    // 35.7 keeps the ramp above (Captain 87201, Summoner 87202, Centurions, the Freezing Spirit paths, z 41-44) out.
    inline Arena RagglesnoutArena()
    {
        return Arena(std::vector<ArenaRegion>{ Box(2348.2f, 2368.2f, 894.2f, 914.2f, 26.8f, 40.4f),
            Box(2368.2f, 2405.2f, 894.8f, 920.2f, 26.8f, 35.7f) });
    }

    // The floor bounds the bots' shapes take (rule 14, RB-80): the rooms whose rims drop (the idol room's ledges, the
    // mound's rim, the spiral's open edge). A WP may widen the list.
    constexpr bool FloorBoundsStrict(std::uint32_t slot)
    {
        return slot == SLOT_IDOL || slot == SLOT_MORDRESH || slot == SLOT_AMNENNAR;
    }

    inline Arena ArenaFor(std::uint32_t slot)
    {
        switch (slot)
        {
            case SLOT_TUTENKASH:
                return TutenkashArena();
            case SLOT_MORDRESH:
                return MordreshArena();
            case SLOT_GLUTTON:
                return GluttonArena();
            case SLOT_AMNENNAR:
                return AmnennarArena();
            case SLOT_IDOL:
                return IdolArena();
            default:
                return Arena();
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Numbers (section 3.6): normal x2.0 of the spec's numbers, heroic per section 7 #7 A. Built health =
    // ceil(basehp0 x HealthModifier) (expansion 0, rank ignored): the modifiers below, 3 decimals, land within 5 of the
    // target.
    // ----------------------------------------------------------------------------------------------------------------
    struct ReferenceRow
    {
        std::uint32_t nonTank;
        std::uint32_t tank;
    };
    // DungeonKit::RefFlat's reference rows: heroic 60 pinned (129h:60, WP-H's conf); normal 37 unpinned (the record).
    ReferenceRow constexpr kReferenceNormal37{ 2134, 2166 };
    ReferenceRow constexpr kReferenceHeroic{ 4120, 4110 };

    // creature_classlevelstats basehp0 at level 37 (expansion 0; SELECT 2026-12-12): warrior 1, paladin 2, mage 8.
    std::uint32_t constexpr kBaseHealthWarrior37 = 1336;
    std::uint32_t constexpr kBaseHealthPaladin37 = 1093;
    std::uint32_t constexpr kBaseHealthMage37 = 970;

    // The pinned heroic bot-DPS basis (section 7 #6, LS N8): 600 per DPS bot, 3 x 600 + 0.7 x 600 = 2,220 a group.
    std::uint32_t constexpr kBotDpsBasis = 600;

    // Heroic column x1.5 by CLEAR1 R1 A (user 2026-12-13): bots at item level ~65 killed each heroic boss in 35-45 s.
    // Was Tuten'kash 180,000, Mordresh 150,000, Glutton 160,000, Amnennar 205,000, Plaguemaw 100,000.
    namespace Health
    {
        NH<std::uint32_t> constexpr kTutenkash{ 100000, 270000 };   // 74.851 on warrior 37
        NH<std::uint32_t> constexpr kMordresh{ 88000, 225000 };     // 90.722 on mage 37
        NH<std::uint32_t> constexpr kGlutton{ 124000, 240000 };     // 92.815 on warrior 37
        NH<std::uint32_t> constexpr kAmnennar{ 144000, 310000 };    // 131.748 on paladin 37
        NH<std::uint32_t> constexpr kPlaguemaw{ 80000, 150000 };    // 59.881 on warrior 37 (the Idol's last unit)
        NH<std::uint32_t> constexpr kRagglesnout{ 80000, 275000 };  // 82.475 on mage 37
        // The hard mode pull (human only; user ruling STAGE-D6H Q1 D: about 400,000). TheLongCold::Tune::kHealth
        // owns the value; this mirrors it.
        std::uint32_t constexpr kLongCold = 400000;
    }

    // The bosses' creature_template HealthModifier (the DT stubs; lib/test_razorfen_downs_npcs.py reads these lines).
    namespace HealthModifier
    {
        float constexpr kTutenkash = 74.851f;
        float constexpr kMordresh = 90.722f;
        float constexpr kGlutton = 92.815f;
        float constexpr kAmnennar = 131.748f;
        float constexpr kPlaguemaw = 59.881f;
        float constexpr kRagglesnout = 82.475f;
    }

    // Every reworked boss is level 37 (stock; section 3.6 keeps it).
    std::uint32_t constexpr kBossLevel = 37;

    // The shortest warning a telegraph gets (rule 7).
    std::uint32_t constexpr kWarnFloorMs = 1500;

    // ----------------------------------------------------------------------------------------------------------------
    // The save string (section 3.2): "R F D R <5 states> <6 extras>". The stock script wrote "RFD <gong> <fires>":
    // ParseRfdSave reads that too, keeping the gong (DONE only) and the fires and starting every boss slot fresh (the
    // instance then seeds DONE slots from the completed-encounter mask).
    // ----------------------------------------------------------------------------------------------------------------
    char constexpr kSaveHeader[] = "RFDR";
    char constexpr kStockSaveHeader[] = "RFD";
    std::size_t constexpr kStockSaveFields = 2;

    enum SaveExtra : std::size_t
    {
        EXTRA_GONG              = 0,    // data 148917
        EXTRA_FIRES             = 1,    // data 152097
        EXTRA_RARE_ROLL         = 2,    // DATA_RAGGLESNOUT_ROLL
        EXTRA_RARE_KILLED       = 3,    // DATA_RAGGLESNOUT_KILLED
        EXTRA_LONG_COLD_ARMED   = 4,    // the hard mode flag
        EXTRA_PHYLACTERY_USED   = 5,    // the Phylactery armed it this lockout
    };
    std::size_t constexpr kSaveExtraCount = 6;

    using BossStates = std::array<std::uint32_t, kBossCount>;

    struct RfdSave
    {
        BossStates states{};
        std::uint32_t gong = 0;
        std::uint32_t fires = 0;
        std::uint32_t rareRoll = 0;
        std::uint32_t rareKilled = 0;
        std::uint32_t longColdArmed = 0;
        std::uint32_t phylacteryUsed = 0;
        bool legacy = false;        // read from a stock "RFD" string (not written back)
    };

    inline std::string FormatRfdSave(RfdSave const& s)
    {
        std::vector<std::uint32_t> const states(s.states.begin(), s.states.end());
        std::vector<std::uint32_t> extras(kSaveExtraCount, 0);
        extras[EXTRA_GONG] = s.gong;
        extras[EXTRA_FIRES] = s.fires;
        extras[EXTRA_RARE_ROLL] = s.rareRoll;
        extras[EXTRA_RARE_KILLED] = s.rareKilled;
        extras[EXTRA_LONG_COLD_ARMED] = s.longColdArmed;
        extras[EXTRA_PHYLACTERY_USED] = s.phylacteryUsed;
        return DungeonKit::FormatStates(kSaveHeader, states, extras);
    }

    // The loaded values the rules allow: the gong DONE or 0 (slot 0 DONE makes it DONE); the fires DONE or nothing
    // (slot 4 DONE makes them DONE); the roll a Roll value; the kill 0 / 1; the flag 0 / 1 and off on normal or once
    // Amnennar is DONE.
    inline void SanitizeRfdSave(RfdSave& s, bool heroic)
    {
        s.gong = LoadedGongPhase(s.gong, s.states[SLOT_TUTENKASH]);
        s.fires = FiresValue(s.fires);
        if (s.states[SLOT_IDOL] == DungeonKit::State::Done)
            s.fires = DungeonKit::State::Done;
        s.rareRoll = DungeonKit::SanitizeLoadedRoll(s.rareRoll);
        s.rareKilled = s.rareKilled ? 1 : 0;
        s.longColdArmed = (s.longColdArmed && heroic && s.states[SLOT_AMNENNAR] != DungeonKit::State::Done) ? 1 : 0;
        s.phylacteryUsed = s.phylacteryUsed ? 1 : 0;
    }

    // The stock script's "RFD <gong> <fires>" (WriteSaveDataMore after the header; no boss states: the stock set no
    // boss number). Every boss slot starts fresh.
    inline bool ReadStockRfdSave(std::string const& in, DungeonKit::StateSave& out)
    {
        std::vector<std::uint32_t> fields;
        if (!DungeonKit::ReadSaveFields(in, kStockSaveHeader, kStockSaveFields, kStockSaveFields, fields))
            return false;
        out.extras.assign(kSaveExtraCount, 0);
        out.extras[EXTRA_GONG] = fields[0];
        out.extras[EXTRA_FIRES] = fields[1];
        return true;
    }

    // Reads FormatRfdSave's string, or the stock one (states pass DungeonKit::SanitizeLoadedState). False (a fresh
    // instance): empty, an unknown header, or a stock string without its two numbers.
    inline bool ParseRfdSave(std::string const& in, RfdSave& out, bool heroic)
    {
        out = RfdSave{};
        DungeonKit::StateSave raw;
        bool legacy = false;
        DungeonKit::LegacySaveReader const reader = [&legacy](std::string const& s, DungeonKit::StateSave& o)
        {
            legacy = ReadStockRfdSave(s, o);
            return legacy;
        };
        if (!DungeonKit::ParseStates(in, kSaveHeader, kBossCount, kSaveExtraCount, raw, reader))
            return false;
        for (std::size_t i = 0; i < kBossCount; ++i)
            out.states[i] = legacy ? DungeonKit::State::NotStarted : raw.states[i];
        out.gong = raw.extras[EXTRA_GONG];
        out.fires = raw.extras[EXTRA_FIRES];
        out.rareRoll = raw.extras[EXTRA_RARE_ROLL];
        out.rareKilled = raw.extras[EXTRA_RARE_KILLED];
        out.longColdArmed = raw.extras[EXTRA_LONG_COLD_ARMED];
        out.phylacteryUsed = raw.extras[EXTRA_PHYLACTERY_USED];
        out.legacy = legacy;
        SanitizeRfdSave(out, heroic);
        return true;
    }

    // A lockout whose completed-encounter mask has bits a loaded or fresh state lacks (a stock-era kill, a legacy
    // save): those slots start DONE. Bits 0 to 4 are slots 0 to 4. Returns the slots it set.
    inline std::uint32_t SeedFromCompletedMask(BossStates& states, std::uint32_t completedMask)
    {
        std::uint32_t seeded = 0;
        for (std::uint32_t slot = 0; slot < kBossCount; ++slot)
            if ((completedMask & (1u << slot)) && states[slot] != DungeonKit::State::Done)
            {
                states[slot] = DungeonKit::State::Done;
                seeded |= 1u << slot;
            }
        return seeded;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The script files and names (tests/razorfen_downs_test.cpp, lib/test_razorfen_downs_npcs.py)
    // ----------------------------------------------------------------------------------------------------------------
    // The boss files whose `struct boss_` AIs call NoAssist first in UpdateAI (rule 29): one per boss WP (the Idol's
    // holds Plaguemaw; Ragglesnout's has no slot). The hard mode package (amnennar_hard_mode.cpp) has no `struct boss_`
    // (D6H runs inside Amnennar's AI); its combat adds call NoAssist first, pinned by D6H's own test.
    inline std::array<char const*, 6> constexpr kBossFiles{ {
        "boss_tutenkash_rework.cpp", "boss_mordresh_fire_eye_rework.cpp", "boss_glutton_rework.cpp",
        "boss_amnennar_the_coldbringer_rework.cpp", "boss_the_idol_rework.cpp", "boss_ragglesnout_rework.cpp",
    } };

    // The ScriptNames the DT stubs bind (lib/test_razorfen_downs_npcs.py pins them against _common.py).
    struct ScriptBinding
    {
        std::uint32_t entry;
        char const* scriptName;
    };
    inline std::array<ScriptBinding, 10> constexpr kScriptBindings{ {
        { NPC_TUTENKASH, "boss_tutenkash_rework" },
        { NPC_MORDRESH, "boss_mordresh_fire_eye_rework" },
        { NPC_GLUTTON, "boss_glutton_rework" },
        { NPC_AMNENNAR, "boss_amnennar_the_coldbringer_rework" },
        { NPC_PLAGUEMAW, "boss_plaguemaw_rework" },
        { NPC_RAGGLESNOUT, "boss_ragglesnout_rework" },
        { NPC_BELNISTRASZ, "npc_belnistrasz_rework" },
        { NPC_TOMB_FIEND, "npc_tomb_fiend_rework" },                    // D2 (tutenkash.py)
        { NPC_TOMB_REAVER, "npc_tomb_reaver_rework" },
        { NPC_FROST_SPECTRE, "npc_rfd_frost_spectre_rework" },          // D6 (amnennar_the_coldbringer.py)
    } };
    char constexpr kPhylacteryScriptName[] = "go_coldbringers_phylactery";

    // A slot's state, TO_BE_DECIDED read as NOT_STARTED (before the first Update settles it).
    constexpr std::uint32_t SettledSlotState(std::uint32_t state)
    {
        return state == DungeonKit::State::ToBeDecided ? DungeonKit::State::NotStarted : state;
    }
}

#endif
