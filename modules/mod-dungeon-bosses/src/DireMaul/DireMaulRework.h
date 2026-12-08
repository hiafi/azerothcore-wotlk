/*
 * mod-dungeon-bosses, Dire Maul (map 429): the shared ids, boss slots, data ids, the instance's pure rules (the three
 * wings' data words, the West gate, the Fel-ripe Pods, the Arcane Limiter, the North favors and yields, the three hard
 * modes, the chests, the respawn hold), measured points, first-cut rooms and the save string of the Dire Maul build
 * (.agents/plans/dire-maul-build/dire-maul-build.HANDOFF.md sections 1, 3.2, 3.3, 3.7, 3.8 and the user's rulings in
 * section 10: section 7 #2 to #39 all as recommended; build spec docs/dungeons/dire-maul-*.md, whose later rulings
 * win).
 *
 * Pure: no engine headers (only the shared kit's pure DungeonKit*.h), so every <Boss>Logic.h and its host test can
 * include it. Engine glue: DireMaulKit.h (NoAssist, LeashOptions, OnBossPull, floor bounds, instance helpers, the
 * yielded state, the GO scripts), the shared kit (src/Kit/). Contracts for the boss WPs: AlzzinFight.h,
 * ImmoltharFight.h, GordokFight.h, HenchmanMoves.h.
 *
 * Ownership: this file belongs to WP-S0 until it reports, then to the orchestrator. A boss WP keeps its spell ids
 * (inside its slice below), its script-local enums and its tuning (`namespace Tune`) in its own <Boss>Logic.h, and
 * asks for a change here in its report ("Shared-file request").
 *
 * Mirrored stock code (AGENTS.md credit rule): none. The stock instance (src/server/scripts/Kalimdor/DireMaul/
 * instance_dire_maul.cpp, untouched) is replaced at load, not copied: only its facts are kept (the data ids 0 to 4 and
 * 32 with their meanings, the "D M L" save of five words, the force field and tribute entries). Its authors (git log of
 * that file): Kargatum, UltraNix, Francesco Borzi, patou01 (adbad6fb1, the pylon gate), Nefertumm (9cc6a9aef), Kitzunu
 * (856aed6fc), Skjalf (0dbb8c814), Winfidonarleyan (eb1ecc38a), Grimdhex (221dbd3fd), Takenbacon (ee69a569c), Benjamin
 * Jackson (52799d76f), kadeshar (236c84293), bashermens (454a4f34f), bash (bc9ca38d7).
 *
 * Wings apart (ruling 12, section 3.2 item 2): every data id and every flag below belongs to one section (kDataOwners);
 * no rule of one section takes another section's value (each rule's inputs are its own section's only), and
 * kInstanceReaders lists what each part of the instance reads (tests/dire_maul_test.cpp proves both).
 *
 * Frame: +x is north, +y is west (WoW's own); bearing 0 is +x, 90 is +y. DB positions are exact ([DB]); every other
 * point and room is [navmesh estimate] (NAVMESH-REPORT). The rooms are first cuts (each room's NAVMESH bounding box
 * plus 2 yd, its measured z band): a boss WP cuts its own floor polygon in its Logic header (section 3.8).
 */

#ifndef MOD_DUNGEON_BOSSES_DIRE_MAUL_REWORK_H
#define MOD_DUNGEON_BOSSES_DIRE_MAUL_REWORK_H

#include "DungeonKitArena.h"
#include "DungeonKitMath.h"
#include "DungeonKitState.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace DireMaulRework
{
    using DungeonKit::Arena;
    using DungeonKit::ArenaRegion;
    using DungeonKit::NH;
    using DungeonKit::Vec2;

    std::uint32_t constexpr kMapDireMaul = 429;
    // The stock instance name (section 7 #3 A): modules load after the core scripts, and a database-bound script
    // registered later under the same name replaces the earlier one, so instance_template 429 is untouched. The stock
    // boss_isalien (BossAI id 32 through GetDireMaulAI) keeps working: 32 is past the last slot, and the engine's
    // SetBossState / GetBossState bound-check the id (a no-op, as in stock).
    char constexpr kInstanceScriptName[] = "instance_dire_maul";
    // `.dbtest diremaul <key> <subcommand>`: the kit shell's command name, nested under the shared `.dbtest` root.
    char constexpr kTestCommand[] = "dbtest diremaul";
    // DungeonKit::LogMechanic(kLogDungeon, "<boss>", "<mechanic>", ...) = "dire-maul-build <boss> <mechanic> ...".
    char constexpr kLogDungeon[] = "dire-maul-build";

    // ----------------------------------------------------------------------------------------------------------------
    // Sections (the three Finder wings; ruling 12: each its own dungeon)
    // ----------------------------------------------------------------------------------------------------------------
    enum Section : std::uint32_t
    {
        SECTION_NONE    = 0,    // the run as a whole (the Finder section word, GM ids)
        SECTION_EAST    = 1,    // Finder 34 (heroic 329)
        SECTION_WEST    = 2,    // Finder 36 (heroic 330)
        SECTION_NORTH   = 3,    // Finder 38 (heroic 331)
    };
    std::uint32_t constexpr kSectionCount = 3;
    inline std::array<char const*, 4> constexpr kSectionNames{ { "none", "east", "west", "north" } };

    // ----------------------------------------------------------------------------------------------------------------
    // Boss slots (InstanceScript::SetBossNumber(kBossCount)). The order follows the kill order wing by wing, not the
    // DBC bits (section 1): the credit comes from instance_encounters (a kill, or the instance's yield commit), so slot
    // and bit need not match; kSlotDbcBit maps them for the legacy save. Slots 15 to 17 are the hard mode kills (no DBC
    // row). The order is fixed: the save string stores the states by position.
    // ----------------------------------------------------------------------------------------------------------------
    enum DireMaulBosses : std::uint32_t
    {
        BOSS_ZEVRIM             = 0,    // D1, encounter 343
        BOSS_HYDROSPAWN         = 1,    // D2, encounter 344
        BOSS_LETHTENDRIS        = 2,    // D3, encounter 345 (Pimgib is her half)
        BOSS_ALZZIN             = 3,    // D4, encounter 346: East's end (Finder 34)
        BOSS_TENDRIS            = 4,    // D5, encounter 350
        BOSS_ILLYANNA           = 5,    // D6, encounter 347 (Ferra is her half)
        BOSS_KALENDRIS          = 6,    // D7, encounter 348
        BOSS_PRINCE             = 7,    // D8, encounter 361: his DONE opens the West gate
        BOSS_IMMOLTHAR          = 8,    // D9, encounter 349: West's end (Finder 36, the lfg_override)
        BOSS_MOLDAR             = 9,    // D10, encounter 362 (a henchman: may yield)
        BOSS_KREEG              = 10,   // D11, encounter 363 (a henchman)
        BOSS_FENGUS             = 11,   // D12, encounter 364 (a henchman)
        BOSS_SLIPKIK            = 12,   // D13, encounter 365 (a henchman)
        BOSS_KROMCRUSH          = 13,   // D14, encounter 366 (a henchman)
        BOSS_GORDOK             = 14,   // D15, encounter 368 with Cho'Rush's 367 (s7 #8 A): North's end (Finder 38)
        BOSS_NIGHTMARE_GROVE    = 15,   // D4H: the East hard mode kill (DONE inside slot 3's DONE on an armed pull)
        BOSS_CHAIN_HIM          = 16,   // D9H: the West hard mode kill (inside slot 8's DONE)
        BOSS_DA_COURT           = 17,   // D15H: the North hard mode kill (inside slot 14's DONE)
    };
    std::uint32_t constexpr kBossCount = 18;
    std::uint32_t constexpr kEncounterBossCount = 15;   // slots 0 to 14 carry a DungeonEncounter row
    std::uint32_t constexpr kDataIsalien = 32;          // stock boss_isalien's BossAI id: past kBossCount, a no-op

    inline std::array<char const*, kBossCount> constexpr kBossNames{ {
        "Zevrim Thornhoof", "Hydrospawn", "Lethtendris", "Alzzin the Wildshaper", "Tendris Warpwood",
        "Illyanna Ravenoak", "Magister Kalendris", "Prince Tortheldrin", "Immol'thar", "Guard Mol'dar", "Stomper Kreeg",
        "Guard Fengus", "Guard Slip'kik", "Captain Kromcrush", "King Gordok", "The Nightmare Grove (hard mode)",
        "Chain Him Yourselves (hard mode)", "Da Court (hard mode)",
    } };

    inline std::array<std::uint32_t, kBossCount> constexpr kSlotSection{ {
        SECTION_EAST, SECTION_EAST, SECTION_EAST, SECTION_EAST,
        SECTION_WEST, SECTION_WEST, SECTION_WEST, SECTION_WEST, SECTION_WEST,
        SECTION_NORTH, SECTION_NORTH, SECTION_NORTH, SECTION_NORTH, SECTION_NORTH, SECTION_NORTH,
        SECTION_EAST, SECTION_WEST, SECTION_NORTH,
    } };

    constexpr std::uint32_t SectionOf(std::uint32_t slot)
    {
        return slot < kBossCount ? kSlotSection[slot] : std::uint32_t(SECTION_NONE);
    }

    // The normal DungeonEncounter row of each encounter slot and its encounter index (the bit of the completed mask;
    // FACTS-STOCK 0.3). The heroic copies 1140-1155 are WP-H's (paired by OrderIndex, Bit and ID).
    inline std::array<std::uint32_t, kEncounterBossCount> constexpr kEncounterNormal{ {
        343, 344, 345, 346, 350, 347, 348, 361, 349, 362, 363, 364, 365, 366, 368 } };
    inline std::array<std::uint32_t, kEncounterBossCount> constexpr kSlotDbcBit{ {
        0, 1, 2, 3, 7, 4, 5, 8, 6, 9, 10, 11, 12, 13, 15 } };
    // Cho'Rush's stock row (s7 #8 A): he joins the King and is never killed, so the instance credits it at the King's
    // DONE (Map::UpdateEncounterState with his entry).
    std::uint32_t constexpr kChoRushEncounter = 367;
    std::uint32_t constexpr kChoRushDbcBit = 14;

    // ----------------------------------------------------------------------------------------------------------------
    // Creatures
    // ----------------------------------------------------------------------------------------------------------------
    enum DireMaulCreatures : std::uint32_t
    {
        // The bosses (stock entries; each WP binds its own ScriptName in DT)
        NPC_ZEVRIM              = 11490,
        NPC_HYDROSPAWN          = 13280,
        NPC_HYDROLING           = 14350,    // D2 (stock entry, in place)
        NPC_LETHTENDRIS         = 14327,
        NPC_PIMGIB              = 14349,    // her half (D3)
        NPC_ALZZIN              = 11492,
        NPC_ALZZINS_MINION      = 11460,    // D4 (stock entry, in place)
        NPC_OLD_IRONBARK        = 11491,    // stock SmartAI reads data 0 == 1 (kept)
        NPC_IRONBARK_REDEEMED   = 14241,    // stock SmartAI writes data 0 = 2 (kept)
        NPC_TENDRIS             = 11489,
        NPC_ILLYANNA            = 11488,
        NPC_FERRA               = 14308,    // her half (D6)
        NPC_KALENDRIS           = 11487,
        NPC_PRINCE              = 11486,
        NPC_IMMOLTHAR           = 11496,
        NPC_HIGHBORNE_SUMMONER  = 11466,    // D9 (18 spawns, never despawned: s7 #9 A)
        NPC_MOLDAR              = 14326,
        NPC_KREEG               = 14322,
        NPC_FENGUS              = 14321,
        NPC_SLIPKIK             = 14323,
        NPC_KROMCRUSH           = 14325,
        NPC_GORDOK              = 11501,
        NPC_CHORUSH             = 14324,    // the King's judge (D15): no slot of his own, never held down
        NPC_MIZZLE              = 14353,    // stock flavor (his tribute summon row goes: s7 #17 A)
        NPC_KNOT                = 14338,    // D13 / Q (stock, in place)

        // The build's own (section 3.3; creature 301620-301749). S0 and KT-DM share 301620-301629.
        NPC_FEL_RIPE_GLOW       = 301620,   // S0: the stalker under each ripe pod (the fel ring, the burst)
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Game objects
    // ----------------------------------------------------------------------------------------------------------------
    enum DireMaulGameObjects : std::uint32_t
    {
        // Stock objects the instance keeps or reads
        GO_FORCE_FIELD          = 179503,   // Immol'thar's force field: opened at the Prince's DONE (s7 #9 A)
        GO_PRINCES_CHEST        = 179545,   // its stock condition (data 1 == 2) unlocks it
        GO_GORDOK_TRIBUTE       = 179564,   // the tribute chest (s7 #17 A): placed at the Da Court kill only
        GO_CONSERVATORY_DOOR    = 176907,   // stock SmartGameObjectAI (data 0 == 2, 3, 4)
        GO_CRUMBLE_WALL         = 177220,   // stock (data 0 == 3, 4)
        GO_CORRUPT_VINE         = 179502,   // stock (data 0 == 4): Felvine Shards
        GO_CRESCENT_DOOR_WEST   = 177221,   // s7 #14 A: opens freely (the S0 rev: lock 0, flags 32)
        GO_CRESCENT_DOOR_WEST_2 = 179550,   // s7 #14 A: opens freely
        GO_CRESCENT_DOOR_NORTH  = 179549,   // s7 #14 A: sealed (locked, not selectable)
        GO_GORDOK_COURTYARD     = 177219,   // stock key door (data 3 = 1 at its gossip)
        GO_GORDOK_INNER         = 177217,   // stock key door (data 3 = 2)
        GO_WARPWOOD_POD_A       = 179526,   // the stock Warpwood Pods (four entries, 57 rows)
        GO_WARPWOOD_POD_B       = 179528,
        GO_WARPWOOD_POD_C       = 179532,
        GO_WARPWOOD_POD_D       = 179533,

        // The build's own (gameobject 301490-301539)
        GO_YIELD_CHEST_MOLDAR   = 301490,   // the yield chests (five, by favor order), placed by the instance
        GO_YIELD_CHEST_KREEG    = 301491,
        GO_YIELD_CHEST_FENGUS   = 301492,
        GO_YIELD_CHEST_SLIPKIK  = 301493,
        GO_YIELD_CHEST_KROMCRUSH = 301494,
        GO_HARD_MODE_CHEST_EAST = 301495,   // one hard mode item per kill (s7 #34 A), placed by the instance
        GO_HARD_MODE_CHEST_WEST = 301496,
        GO_HARD_MODE_CHEST_NORTH = 301497,
        GO_TRIBUTE_SPARE        = 301498,   // reserved (s7 #17 A uses the stock 179564)
        GO_THE_WEB              = 301499,   // D3
        GO_FELVINE_SHARD        = 301500,   // D4
        GO_FEL_RIPE_POD         = 301501,   // S0: the ripe pod (heroic, the gossip with a confirm)
        GO_FEL_RIPE_POD_USED    = 301502,   // S0: the pod after its use (no gossip)
        GO_ILLYANNA_TRAP_FIRST  = 301503,   // D6: 301503-301505
        GO_BINDING_PYLON_FIRST  = 301506,   // D9: 301506-301508 (lit, dark, shattered)
        GO_ARCANE_LIMITER       = 301509,   // S0: the West hard mode trigger (heroic, the gossip with a confirm)
        GO_MOLDAR_FIRST         = 301510,   // D10: 301510-301511
        GO_KREEG_MUG_FIRST      = 301512,   // D11: 301512-301516
        GO_SLIPKIK_TRAP_FIRST   = 301517,   // D13: 301517-301519
        GO_YIELD_CHEST_HEROIC_FIRST = 301520,   // L: heroic yield chests 301520-301524 (by favor order, Heroic tier)
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Gossip menus and texts (WP-0 picks: menus 5300031-5300060, npc_text 900100-900119; S0 takes the first three
    // menus and texts 900100-900111; the rest are spare: ask the orchestrator).
    // ----------------------------------------------------------------------------------------------------------------
    std::uint32_t constexpr kPodGossipMenu = 5300031;        // option 0: break the pod open (the box asks first)
    std::uint32_t constexpr kLimiterGossipMenu = 5300032;    // option 0: overload the pylons (the box asks first)
    std::uint32_t constexpr kKromcrushGossipMenu = 5300033;  // option 0: call Da Court (the box asks first)
    std::uint32_t constexpr kGossipOptionArm = 0;
    std::uint32_t constexpr kTextPodRipe = 900100;           // heroic, the flag not set: the option shows
    std::uint32_t constexpr kTextPodNormal = 900101;         // normal: a pod and nothing more
    std::uint32_t constexpr kTextPodSet = 900102;            // the flag is set (any pod)
    std::uint32_t constexpr kTextPodClosed = 900103;         // Alzzin fights or is dead
    std::uint32_t constexpr kTextLimiterReady = 900104;      // heroic, the Prince dead, the flag not set
    std::uint32_t constexpr kTextLimiterNormal = 900105;     // normal
    std::uint32_t constexpr kTextLimiterPrince = 900106;     // the Prince is alive
    std::uint32_t constexpr kTextLimiterSet = 900107;        // the flag is set
    std::uint32_t constexpr kTextLimiterClosed = 900108;     // Immol'thar fights or is dead
    std::uint32_t constexpr kTextKromcrushReady = 900109;    // heroic, five favors, the flag not set
    std::uint32_t constexpr kTextKromcrushMissing = 900110;  // fewer favors (or normal): he says how many are missing
    std::uint32_t constexpr kTextKromcrushSet = 900111;      // the flag is set, or the King fights or is dead

    // ----------------------------------------------------------------------------------------------------------------
    // Id slices (section 3.3; ids.yaml reservation `dire_maul`). Each WP declares its spells inside its own slice.
    // ----------------------------------------------------------------------------------------------------------------
    struct IdSlice
    {
        std::uint32_t first;
        std::uint32_t last;

        constexpr bool Contains(std::uint32_t id) const { return id >= first && id <= last; }
        constexpr std::uint32_t Size() const { return last - first + 1; }
    };

    IdSlice constexpr kSpellsReservation{ 217160, 218559 };
    IdSlice constexpr kSpellsShared{ 217160, 217219 };          // S0: the Weakened copy, the favor buffs, the pods
    IdSlice constexpr kSpellsKit{ 217220, 217249 };             // KT-DM: Turned base, the dwell channel
    IdSlice constexpr kSpellsZevrim{ 217250, 217309 };          // D1
    IdSlice constexpr kSpellsHydrospawn{ 217310, 217369 };      // D2
    IdSlice constexpr kSpellsLethtendris{ 217370, 217429 };     // D3
    IdSlice constexpr kSpellsAlzzin{ 217430, 217499 };          // D4
    IdSlice constexpr kSpellsNightmareGrove{ 217500, 217599 };  // D4H
    IdSlice constexpr kSpellsTendris{ 217600, 217659 };         // D5
    IdSlice constexpr kSpellsIllyanna{ 217660, 217719 };        // D6
    IdSlice constexpr kSpellsKalendris{ 217720, 217779 };       // D7
    IdSlice constexpr kSpellsPrince{ 217780, 217839 };          // D8
    IdSlice constexpr kSpellsImmolthar{ 217840, 217899 };       // D9
    IdSlice constexpr kSpellsChainHim{ 217900, 217959 };        // D9H
    IdSlice constexpr kSpellsMoldar{ 217960, 218019 };          // D10
    IdSlice constexpr kSpellsKreeg{ 218020, 218079 };           // D11
    IdSlice constexpr kSpellsFengus{ 218080, 218139 };          // D12
    IdSlice constexpr kSpellsSlipkik{ 218140, 218199 };         // D13
    IdSlice constexpr kSpellsKromcrush{ 218200, 218269 };       // D14
    IdSlice constexpr kSpellsGordok{ 218270, 218339 };          // D15
    IdSlice constexpr kSpellsDaCourt{ 218340, 218459 };         // D15H
    IdSlice constexpr kSpellsSpare{ 218460, 218559 };           // spare (ask the orchestrator)

    // In id order, contiguous, covering the reservation (tests/dire_maul_test.cpp).
    inline std::array<IdSlice, 21> constexpr kSpellSlices{ {
        kSpellsShared, kSpellsKit, kSpellsZevrim, kSpellsHydrospawn, kSpellsLethtendris, kSpellsAlzzin,
        kSpellsNightmareGrove, kSpellsTendris, kSpellsIllyanna, kSpellsKalendris, kSpellsPrince, kSpellsImmolthar,
        kSpellsChainHim, kSpellsMoldar, kSpellsKreeg, kSpellsFengus, kSpellsSlipkik, kSpellsKromcrush, kSpellsGordok,
        kSpellsDaCourt, kSpellsSpare,
    } };

    IdSlice constexpr kCreaturesReservation{ 301620, 301749 };
    IdSlice constexpr kCreaturesShared{ 301620, 301629 };       // S0 and KT-DM
    IdSlice constexpr kGameObjectsReservation{ 301490, 301539 };

    // S0's spells (apps/dbc-tools source/npcs/dire_maul/instance.py)
    std::uint32_t constexpr kSpellWeakenedCopy = 217160;        // reserved (rule 22): a script-applied Weakened copy
    std::uint32_t constexpr SPELL_MOLDARS_MOXIE = 217161;       // favor buffs (s7 #16 A), by favor order
    std::uint32_t constexpr SPELL_KREEGS_ROUND = 217162;
    std::uint32_t constexpr SPELL_FENGUS_FEROCITY = 217163;
    std::uint32_t constexpr SPELL_SLIPKIKS_SAVVY = 217164;
    std::uint32_t constexpr SPELL_KROMCRUSHS_ORDERS = 217165;
    std::uint32_t constexpr SPELL_FEL_RIPE_GLOW = 217166;       // the ripe pod's fel ring (on the glow stalker)
    std::uint32_t constexpr SPELL_FEL_RIPE_BURST = 217167;      // the pod's use (one burst on the glow stalker)
    // 217168-217219: spare (the yield and judge auras if KT-DM or D15 need a shared one: ask the orchestrator)

    // ----------------------------------------------------------------------------------------------------------------
    // InstanceScript::SetData / GetData ids. 0 to 4 keep their stock numbers because SmartAI action 34 rows and
    // `conditions` type 22 still read them (section 3.2 item 1); the build's own start at 100.
    // ----------------------------------------------------------------------------------------------------------------
    enum DireMaulData : std::uint32_t
    {
        // Stock East word (readers: Old Ironbark 11491 and Ironbark 14241 conditions, GO 176907, 177220, 179502). The
        // instance writes 1 at Zevrim's DONE and 4 at Alzzin's DONE; Ironbark's stock SmartAI writes 2; Alzzin's WP
        // (D4) writes 3 when he enters phase 2. A write only raises it (RaiseWord). Saved.
        DATA_EAST_WING          = 0,
        // Stock West word (reader: the Prince's Chest 179545, == 2). The instance writes 2 at the Prince's DONE and 3
        // at Immol'thar's (nothing reads 3; logged). A write only raises it: Immol'thar's stock death row (1) can
        // never make it 1 again (the Prince's stock hostility row read == 1; the S0 rev drops it). Saved.
        DATA_WEST_WING          = 1,
        // Stock pylon word: retired (s7 #9 A). Every write is ignored (logged once per load); Get 0.
        DATA_PYLONS             = 2,
        // Stock North word (readers: the Gordok doors 177219 / 177217, Kromcrush and Cho'Rush rows 19-20, gossip 5739).
        // The doors' gossip writes 1 and 2; the instance writes 3 at the King's DONE. A write only raises it. Saved.
        DATA_NORTH_WING         = 3,
        // Stock tribute counter: retired (FF flag 17, s7 #17 A). Every write is ignored; Get 0.
        DATA_NORTH_BOSSES       = 4,

        // The run's Finder section (the first entering LFG group's dungeon, 0 when none): 1, 2 or 3. Get only (saved).
        DATA_SECTION            = 100,

        // North: the favors (section 3.2 item 5, s7 #16 A). Get: the five favor bits (FavorBit), saved. A Set is
        // refused (the yield commit and the GM set them).
        DATA_FAVOR_MASK         = 101,
        // North: the yielded henchmen (FavorBit), saved; a yielded henchman is friendly at his throne spot. Get only.
        DATA_YIELDED_MASK       = 102,
        // North: the yield commit (section 3.2 item 7). Set(slot) from KT-DM's Yield (a henchman slot 9 to 13, not
        // DONE, his body alive): the favor and yielded bits, the slot DONE, his encounter credit, the favor buff, the
        // yield chest at his feet, saved. Get: 0.
        DATA_YIELD              = 103,

        // The hard mode flags (section 3.7, s7 #15 A): Get the flag (saved; holds through wipes until the instance
        // resets; never undone in play). Set(1) is the trigger's arm request (the pod, the Limiter, Kromcrush's
        // gossip): the instance checks it again (HardModeArmCheck) and logs a refusal. Set(0) is refused.
        DATA_HARD_MODE_EAST     = 110,
        DATA_HARD_MODE_WEST     = 111,
        DATA_HARD_MODE_NORTH    = 112,
        // The end boss's pull is armed (heroic and the flag at his IN_PROGRESS): Get 1 from the pull until the end of
        // the encounter. The boss WP reads it at its pull (JustEngagedWith, after BossAI's _JustEngagedWith) to build
        // the hard mode package; the instance lights the loot bit and writes the kill slot from it.
        DATA_HARD_MODE_PULL_EAST = 113,
        DATA_HARD_MODE_PULL_WEST = 114,
        DATA_HARD_MODE_PULL_NORTH = 115,

        // East: the five ripe pods. Get(DATA_POD_FIRST + i): kPodSpots index + 1 of ripe pod i (0 = none), saved.
        DATA_POD_FIRST          = 120,  // 120 to 124
        // East: the pod used (1 to 5, the ripe pod's number; 0 none), saved.
        DATA_POD_USED           = 125,
        // West: Get 1 once the gate is open (the Prince DONE: the force field open, Immol'thar attackable).
        DATA_WEST_GATE          = 130,

        // GM test commands (.dbtest diremaul; never sent by a boss)
        DATA_GM_HARD_MODE       = 190,  // Set(section x 10 + 0|1): a flag, never while that end boss fights or is DONE
        DATA_GM_FAVORS          = 191,  // Set(mask): the favor mask (no yield, no slot change; buffs follow)
        DATA_GM_PODS            = 192,  // Set(1): pick five new spots and place them; Set(2): place the ripe pods
                                        // now on any difficulty (normal included, for a look)
        DATA_GM_SECTION         = 193,  // Set(0|1|2|3): the run's section
        DATA_GM_YIELD           = 194,  // Set(slot): a yield now (the unit part included: DireMaulKit's yielded
                                        // state and the throne)
        DATA_GM_CHESTS          = 195,  // Set(1): place every chest due now
        DATA_GM_SLOT            = 196,  // Set(slot << 8 | state): a slot's state, past the DONE-stays-DONE rule
    };

    // Stock data word values (FACTS-STOCK 0.2)
    std::uint32_t constexpr kEastZevrimDead = 1;
    std::uint32_t constexpr kEastIronbark = 2;
    std::uint32_t constexpr kEastAlzzinHalf = 3;
    std::uint32_t constexpr kEastAlzzinDead = 4;
    std::uint32_t constexpr kWestPrinceDead = 2;
    std::uint32_t constexpr kWestImmoltharDead = 3;
    std::uint32_t constexpr kNorthCourtyardDoor = 1;
    std::uint32_t constexpr kNorthInnerDoor = 2;
    std::uint32_t constexpr kNorthKingDead = 3;

    constexpr std::uint32_t PullArmedData(std::uint32_t section)
    {
        return section == SECTION_EAST ? std::uint32_t(DATA_HARD_MODE_PULL_EAST)
            : section == SECTION_WEST ? std::uint32_t(DATA_HARD_MODE_PULL_WEST)
            : section == SECTION_NORTH ? std::uint32_t(DATA_HARD_MODE_PULL_NORTH) : 0u;
    }

    constexpr std::uint32_t HardModeFlagData(std::uint32_t section)
    {
        return section == SECTION_EAST ? std::uint32_t(DATA_HARD_MODE_EAST)
            : section == SECTION_WEST ? std::uint32_t(DATA_HARD_MODE_WEST)
            : section == SECTION_NORTH ? std::uint32_t(DATA_HARD_MODE_NORTH) : 0u;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Guid keys (GetGuidData): the spawned bosses by slot through ObjectData (100 + slot; the hard mode slots answer
    // their end boss), Cho'Rush, the force field, the Limiter and the tribute chest.
    // ----------------------------------------------------------------------------------------------------------------
    std::uint32_t constexpr kGuidBossBase = 100;        // + slot: 100 to 114 (115 to 117 = the end bosses)
    std::uint32_t constexpr kGuidPimgib = 120;
    std::uint32_t constexpr kGuidFerra = 121;
    std::uint32_t constexpr kGuidChoRush = 122;
    std::uint32_t constexpr kGuidForceField = 130;
    std::uint32_t constexpr kGuidPrincesChest = 131;
    std::uint32_t constexpr kGuidLimiter = 132;         // placed by the instance (tracked by hand)
    std::uint32_t constexpr kGuidPodFirst = 140;        // + ripe pod i (0 to 4): placed by the instance

    // ----------------------------------------------------------------------------------------------------------------
    // Section of a slot's boss and of an entry
    // ----------------------------------------------------------------------------------------------------------------
    inline std::array<std::uint32_t, kBossCount> constexpr kSlotBossEntry{ {
        NPC_ZEVRIM, NPC_HYDROSPAWN, NPC_LETHTENDRIS, NPC_ALZZIN, NPC_TENDRIS, NPC_ILLYANNA, NPC_KALENDRIS, NPC_PRINCE,
        NPC_IMMOLTHAR, NPC_MOLDAR, NPC_KREEG, NPC_FENGUS, NPC_SLIPKIK, NPC_KROMCRUSH, NPC_GORDOK,
        NPC_ALZZIN, NPC_IMMOLTHAR, NPC_GORDOK,
    } };

    // The slot a boss entry's DB spawn reports (the hard mode slots are never a creature's own). nullopt: not a boss.
    constexpr std::optional<std::uint32_t> SlotOfBossEntry(std::uint32_t entry)
    {
        for (std::uint32_t slot = 0; slot < kEncounterBossCount; ++slot)
            if (kSlotBossEntry[slot] == entry)
                return slot;
        return std::nullopt;
    }

    // The section of a unit the build knows (the bosses, their halves, the stock units the instance touches).
    constexpr std::uint32_t SectionOfEntry(std::uint32_t entry)
    {
        if (std::optional<std::uint32_t> const slot = SlotOfBossEntry(entry))
            return SectionOf(*slot);
        switch (entry)
        {
            case NPC_HYDROLING:
            case NPC_PIMGIB:
            case NPC_ALZZINS_MINION:
            case NPC_OLD_IRONBARK:
            case NPC_IRONBARK_REDEEMED:
                return SECTION_EAST;
            case NPC_FERRA:
            case NPC_HIGHBORNE_SUMMONER:
                return SECTION_WEST;
            case NPC_CHORUSH:
            case NPC_MIZZLE:
            case NPC_KNOT:
                return SECTION_NORTH;
            default:
                return SECTION_NONE;
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Points (section 3.8, NAVMESH; [DB] exact, the rest [navmesh estimate], z the floor's)
    // ----------------------------------------------------------------------------------------------------------------
    struct Point3
    {
        float x = 0.f;
        float y = 0.f;
        float z = 0.f;
        float o = 0.f;

        constexpr Vec2 XY() const { return { x, y }; }
    };

    // The bosses' spawns [DB] (by slot; FACTS-STOCK, NAVMESH section headers)
    inline std::array<Point3, kEncounterBossCount> constexpr kBossSpawnPoints{ {
        { -35.0f, -448.0f, -37.88f, 0.f },         // Zevrim 248429
        { 4.6f, -438.4f, -59.95f, 0.f },           // Hydrospawn 248418
        { -5.5f, -441.1f, 16.42f, 0.f },           // Lethtendris 248299
        { 274.8f, -427.3f, -119.96f, 0.f },        // Alzzin 248561
        { 14.4f, 475.8f, -23.3f, 0.f },            // Tendris 248035
        { -84.3f, 544.0f, 28.62f, 0.f },           // Illyanna 248034
        { 33.1f, 575.6f, -4.31f, 0.f },            // Kalendris 248025
        { 132.63f, 625.91f, -48.38f, 0.f },        // the Prince 248022
        { -38.08f, 812.44f, -29.45f, 0.f },        // Immol'thar 248037
        { 410.7f, -3.2f, -24.56f, 0.f },           // Mol'dar 248077
        { 491.2f, 97.4f, -2.5f, 0.f },             // Kreeg 248078
        { 356.8f, 258.3f, 11.65f, 0.f },           // Fengus 248079
        { 550.4f, 533.7f, -25.32f, 0.f },          // Slip'kik 248080
        { 627.59f, 481.72f, 29.46f, 0.f },         // Kromcrush 248081
        { 828.07f, 480.75f, 37.32f, 3.18f },       // King Gordok 248076
    } };
    Point3 constexpr kChoRushSpawn{ 833.99f, 489.54f, 37.40f, 3.18f };     // [DB] guid 248082

    // The Finder starts (section 3.8, equal to area triggers 3183, 3186, 3189) [DB]
    Point3 constexpr kEastStart{ 44.4499f, -154.822f, -2.71201f, 0.f };
    Point3 constexpr kWestStart{ -62.9658f, 159.867f, -3.46206f, 0.f };
    Point3 constexpr kNorthStart{ 255.249f, -16.0561f, -2.58737f, 0.f };

    // The Arcane Limiter (s7 #33 A (h); NAVMESH: the spec's spot is the Prince's own), facing the Prince.
    Point3 constexpr kLimiterSpot{ 125.0f, 632.0f, -48.4f, 5.61f };
    // The tribute chest (Mizzle's stock summon position [DB], s7 #17 A) and the North hard mode chest beside it.
    Point3 constexpr kTributeChestSpot{ 808.37f, 482.13f, 37.32f, 0.f };
    Point3 constexpr kHardModeChestNorthSpot{ 808.4f, 476.6f, 37.32f, 0.f };
    // The East and West hard mode chests after a reload: at the end boss's spawn (the live kill places them at his
    // body).
    Point3 constexpr kHardModeChestEastSpot{ 270.8f, -427.3f, -119.96f, 0.f };
    Point3 constexpr kHardModeChestWestSpot{ -42.1f, 812.4f, -29.45f, 0.f };

    // ----------------------------------------------------------------------------------------------------------------
    // Sections by position (ruling 12; `.dbtest diremaul where`, the spot checks) [navmesh estimate]: East is its own
    // mesh component (y -843..-147); West and North share one (comp 0): North's rooms all lie at x >= 313 (the start
    // corridor from x 250), West's at x <= 214 (the Athenaeum's edge). A position in none of the wings' rooms still
    // gets a section by these lines; `.dbtest diremaul where` prints it.
    // ----------------------------------------------------------------------------------------------------------------
    float constexpr kEastMaxY = -140.f;
    float constexpr kNorthMinX = 230.f;

    constexpr std::uint32_t SectionAt(float x, float y)
    {
        if (y < kEastMaxY)
            return SECTION_EAST;
        return x >= kNorthMinX ? std::uint32_t(SECTION_NORTH) : std::uint32_t(SECTION_WEST);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The Finder sections (s7 #6 A): the LFG ids (WP-H writes the heroic rows), the start, the end slot whose kill
    // completes the section, the hard mode kill slot.
    // ----------------------------------------------------------------------------------------------------------------
    struct FinderSection
    {
        std::uint32_t number;
        char const* name;
        std::uint32_t lfgNormal;
        std::uint32_t lfgHeroic;
        Point3 start;
        std::uint32_t endSlot;
        std::uint32_t killSlot;
    };

    inline std::array<FinderSection, kSectionCount> constexpr kSections{ {
        { SECTION_EAST, "Dire Maul - East", 34, 329, kEastStart, BOSS_ALZZIN, BOSS_NIGHTMARE_GROVE },
        { SECTION_WEST, "Dire Maul - West", 36, 330, kWestStart, BOSS_IMMOLTHAR, BOSS_CHAIN_HIM },
        { SECTION_NORTH, "Dire Maul - North", 38, 331, kNorthStart, BOSS_GORDOK, BOSS_DA_COURT },
    } };

    constexpr FinderSection const* SectionByNumber(std::uint32_t number)
    {
        for (FinderSection const& s : kSections)
            if (s.number == number)
                return &s;
        return nullptr;
    }

    constexpr std::uint32_t SectionOfLfgDungeon(std::uint32_t lfgDungeon)
    {
        for (FinderSection const& s : kSections)
            if (lfgDungeon && (lfgDungeon == s.lfgNormal || lfgDungeon == s.lfgHeroic))
                return s.number;
        return 0;
    }

    constexpr std::uint32_t EndSlotOf(std::uint32_t section)
    {
        FinderSection const* s = SectionByNumber(section);
        return s ? s->endSlot : kBossCount;
    }

    constexpr std::uint32_t KillSlotOf(std::uint32_t section)
    {
        FinderSection const* s = SectionByNumber(section);
        return s ? s->killSlot : kBossCount;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The stock data words (section 3.2 items 3 to 5): a write only raises a word, and the values beyond the stock
    // range are refused. The boss slots imply a floor (a reload, a legacy save, a GM `boss` write).
    // ----------------------------------------------------------------------------------------------------------------
    constexpr std::uint32_t RaiseWord(std::uint32_t current, std::uint32_t wanted, std::uint32_t max)
    {
        return wanted > max ? current : std::max(current, wanted);
    }

    // East: Zevrim DONE -> at least 1; Alzzin DONE -> 4.
    constexpr std::uint32_t EastWordFloor(std::uint32_t word, std::uint32_t zevrimSlot, std::uint32_t alzzinSlot)
    {
        if (alzzinSlot == DungeonKit::State::Done)
            return kEastAlzzinDead;
        if (zevrimSlot == DungeonKit::State::Done)
            return std::max(word, kEastZevrimDead);
        return word;
    }

    // West: the Prince DONE -> at least 2; Immol'thar DONE -> 3.
    constexpr std::uint32_t WestWordFloor(std::uint32_t word, std::uint32_t princeSlot, std::uint32_t immoltharSlot)
    {
        if (immoltharSlot == DungeonKit::State::Done)
            return kWestImmoltharDead;
        if (princeSlot == DungeonKit::State::Done)
            return std::max(word, kWestPrinceDead);
        return word == kWestPrinceDead || word == kWestImmoltharDead ? 0u : word;   // a 1 or a 2 without the Prince
    }

    // North: the King DONE -> 3.
    constexpr std::uint32_t NorthWordFloor(std::uint32_t word, std::uint32_t kingSlot)
    {
        return kingSlot == DungeonKit::State::Done ? kNorthKingDead : std::min(word, kNorthInnerDoor);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The West gate (section 3.2 item 4, s7 #9 A, F5): the Prince is hostile on sight (the S0 rev); his DONE opens the
    // force field and makes Immol'thar attackable; the pylon bits gate nothing; the Summoners never despawn.
    // ----------------------------------------------------------------------------------------------------------------
    constexpr bool WestGateOpen(std::uint32_t princeSlot)
    {
        return princeSlot == DungeonKit::State::Done;
    }

    // Immol'thar's NON_ATTACKABLE (UNIT_FLAG_NON_ATTACKABLE 0x2): held until the gate opens.
    std::uint32_t constexpr kImmoltharHeldFlag = 0x00000002;

    constexpr bool ImmoltharHeld(std::uint32_t princeSlot)
    {
        return !WestGateOpen(princeSlot);
    }

    // The Prince's Chest 179545 (template flags 20 = NOT_SELECTABLE 0x10 | INTERACT_COND 0x04): its stock SmartAI
    // clears flag 16 only while the West word is exactly 2, so a chest created after Immol'thar's DONE (word 3, a
    // reload) would stay locked. The instance clears the flag itself whenever the Prince's slot is DONE (create, the
    // slot change, the watch).
    std::uint32_t constexpr kGoFlagNotSelectable = 0x00000010;

    constexpr bool PrincesChestOpen(std::uint32_t princeSlot)
    {
        return princeSlot == DungeonKit::State::Done;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The North favors (section 3.2 item 5, s7 #16 A, #18 A; rulings 63, 104, 108, 121, 124). The five henchmen by
    // favor order (slots 9 to 13). A favor is committed only by a yield (the instance's DATA_YIELD); a wipe commits
    // nothing.
    // ----------------------------------------------------------------------------------------------------------------
    enum Favor : std::uint32_t
    {
        FAVOR_MOLDAR    = 0,
        FAVOR_KREEG     = 1,
        FAVOR_FENGUS    = 2,
        FAVOR_SLIPKIK   = 3,
        FAVOR_KROMCRUSH = 4,
    };
    std::uint32_t constexpr kFavorCount = 5;
    std::uint32_t constexpr kFavorMaskAll = (1u << kFavorCount) - 1;
    inline std::array<char const*, kFavorCount> constexpr kFavorNames{ {
        "moldar", "kreeg", "fengus", "slipkik", "kromcrush" } };
    inline std::array<std::uint32_t, kFavorCount> constexpr kFavorBuffs{ {
        SPELL_MOLDARS_MOXIE, SPELL_KREEGS_ROUND, SPELL_FENGUS_FEROCITY, SPELL_SLIPKIKS_SAVVY,
        SPELL_KROMCRUSHS_ORDERS } };
    inline std::array<std::uint32_t, kFavorCount> constexpr kYieldChests{ {
        GO_YIELD_CHEST_MOLDAR, GO_YIELD_CHEST_KREEG, GO_YIELD_CHEST_FENGUS, GO_YIELD_CHEST_SLIPKIK,
        GO_YIELD_CHEST_KROMCRUSH } };

    constexpr bool IsHenchmanSlot(std::uint32_t slot)
    {
        return slot >= BOSS_MOLDAR && slot <= BOSS_KROMCRUSH;
    }

    constexpr std::optional<std::uint32_t> FavorOfSlot(std::uint32_t slot)
    {
        if (!IsHenchmanSlot(slot))
            return std::nullopt;
        return slot - BOSS_MOLDAR;
    }

    constexpr std::uint32_t SlotOfFavor(std::uint32_t favor)
    {
        return BOSS_MOLDAR + favor;
    }

    constexpr std::uint32_t FavorBit(std::uint32_t favor)
    {
        return favor < kFavorCount ? (1u << favor) : 0u;
    }

    constexpr std::uint32_t FavorCount(std::uint32_t mask)
    {
        std::uint32_t n = 0;
        for (std::uint32_t f = 0; f < kFavorCount; ++f)
            if (mask & FavorBit(f))
                ++n;
        return n;
    }

    // The throne line-up (section 3.2 item 5; NAVMESH "Henchmen before the throne", 14 yd from the throne on bearings
    // 135 to 225, facing south like the King; Kromcrush before the arena at (758, 482, 28.6), facing the arena: 0,
    // +x, R-1-N Q5 as built). The two middle spots (823.7, 484.8) and (823.7, 477.6) are spare.
    inline std::array<Point3, kFavorCount> constexpr kThroneSpots{ {
        { 827.3f, 491.1f, 37.4f, 3.14f },      // Mol'dar
        { 825.1f, 488.2f, 37.4f, 3.14f },      // Kreeg
        { 825.1f, 474.2f, 37.4f, 3.14f },      // Fengus
        { 827.3f, 471.3f, 37.4f, 3.14f },      // Slip'kik
        { 758.0f, 482.0f, 28.6f, 0.f },        // Kromcrush, before the arena
    } };

    // The yield chest's spot after a reload: 2.5 yd in front of his spot (the live yield places it at his feet).
    inline Point3 YieldChestReloadSpot(std::uint32_t favor)
    {
        Point3 const& s = kThroneSpots[favor < kFavorCount ? favor : 0];
        return { s.x + 2.5f * std::cos(s.o), s.y + 2.5f * std::sin(s.o), s.z, s.o };
    }

    // The yield commit (DATA_YIELD): a henchman slot that is not DONE and not yielded already.
    enum YieldVerdict : std::uint32_t
    {
        YIELD_OK                = 0,
        YIELD_NOT_HENCHMAN      = 1,
        YIELD_ALREADY_DONE      = 2,
        YIELD_NO_BODY           = 3,    // the henchman's body is not found alive
    };
    inline std::array<char const*, 4> constexpr kYieldVerdictNames{ { "ok", "not-a-henchman", "already-done",
        "no-body" } };

    constexpr YieldVerdict YieldCheck(std::uint32_t slot, std::uint32_t slotState, bool bodyAlive)
    {
        if (!IsHenchmanSlot(slot))
            return YIELD_NOT_HENCHMAN;
        if (slotState == DungeonKit::State::Done)
            return YIELD_ALREADY_DONE;
        if (!bodyAlive)
            return YIELD_NO_BODY;
        return YIELD_OK;
    }

    // A henchman stands friendly at his throne spot (a create, a reload, the watch): his slot DONE by a yield.
    constexpr bool HenchmanYielded(std::uint32_t slotState, std::uint32_t yieldedMask, std::uint32_t favor)
    {
        return slotState == DungeonKit::State::Done && (yieldedMask & FavorBit(favor)) != 0;
    }

    // The favor buffs (s7 #16 A, R11 A): on every living player standing in the North wing (SectionAt, the player's
    // position at apply time) while the favor is held and the King is not DONE, on any difficulty; re-applied on
    // zone-in and every watch, taken off a player who leaves North (ruling 12: no stat effect crosses wings), gone on
    // leaving map 429 (the spell's CHANGE_MAP interrupt), never taken at the King's death (only not put on again).
    constexpr bool FavorBuffDue(std::uint32_t favorMask, std::uint32_t favor, std::uint32_t kingSlot,
        std::uint32_t playerSection)
    {
        return playerSection == SECTION_NORTH && (favorMask & FavorBit(favor)) && kingSlot != DungeonKit::State::Done;
    }

    // A player who has the favor buff loses it: the favor is gone (GM) or the player is outside North (R11 A). The
    // King's death alone never takes it.
    constexpr bool FavorBuffOff(std::uint32_t favorMask, std::uint32_t favor, std::uint32_t playerSection)
    {
        return playerSection != SECTION_NORTH || !(favorMask & FavorBit(favor));
    }

    // Knot Thingan 14338 (R-1-N M4): his quests wait for Slip'kik's slot DONE (a yield or a kill). An early Shackle
    // Key would free him (Free Knot! 5525 / 7429) and despawn him (his SmartAI, 13 s after the reward), and Slip'kik's
    // Trap Part hand-in (D13 GS8) would have no one to take it. The flag is all or nothing, so his Gordok Ogre Suit
    // quests 5518 / 5519 wait too.
    constexpr bool KnotQuestsOpen(std::uint32_t slipkikSlot)
    {
        return slipkikSlot == DungeonKit::State::Done;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The hard modes (section 3.7, s7 #15 A, #17 A): heroic only, armed by a human, held through wipes until the
    // instance resets (no stand-down), the loot bit at the pull, the kill slot inside the end boss's DONE. Each rule
    // takes its own section's values only (wings apart).
    // ----------------------------------------------------------------------------------------------------------------
    enum ArmVerdict : std::uint32_t
    {
        ARM_OK                  = 0,
        ARM_NOT_HEROIC          = 1,
        ARM_BOT                 = 2,
        ARM_ALREADY_SET         = 3,
        ARM_BOSS_FIGHTING       = 4,    // the end boss is IN_PROGRESS
        ARM_BOSS_DONE           = 5,
        ARM_PRINCE_ALIVE        = 6,    // West: the Limiter waits for the Prince's DONE
        ARM_FAVORS_MISSING      = 7,    // North: five favors (and Kromcrush yielded: his own favor is one of them)
        ARM_IN_COMBAT           = 8,
    };
    inline std::array<char const*, 9> constexpr kArmVerdictNames{ { "ok", "not-heroic", "bot", "already-set",
        "boss-fighting", "boss-done", "prince-alive", "favors-missing", "in-combat" } };

    struct ArmInputs
    {
        bool heroic = false;
        bool bot = false;
        bool inCombat = false;
        std::uint32_t flag = 0;                                         // this section's flag
        std::uint32_t endSlot = DungeonKit::State::NotStarted;          // this section's end boss slot
        // West only: the Prince's slot. North only: the favor mask. Ignored by the other sections.
        std::uint32_t princeSlot = DungeonKit::State::NotStarted;
        std::uint32_t favorMask = 0;
    };

    constexpr ArmVerdict HardModeArmCheck(std::uint32_t section, ArmInputs const& in)
    {
        if (in.bot)
            return ARM_BOT;
        if (!in.heroic)
            return ARM_NOT_HEROIC;
        if (in.flag)
            return ARM_ALREADY_SET;
        if (in.endSlot == DungeonKit::State::Done)
            return ARM_BOSS_DONE;
        if (in.endSlot == DungeonKit::State::InProgress)
            return ARM_BOSS_FIGHTING;
        if (in.inCombat)
            return ARM_IN_COMBAT;
        if (section == SECTION_WEST && !WestGateOpen(in.princeSlot))
            return ARM_PRINCE_ALIVE;
        if (section == SECTION_NORTH && (in.favorMask & kFavorMaskAll) != kFavorMaskAll)
            return ARM_FAVORS_MISSING;
        return ARM_OK;
    }

    // The end boss's pull is armed: heroic and the flag at his IN_PROGRESS (snapshot; the flag cannot change while he
    // fights: HardModeArmCheck refuses).
    constexpr bool PullArmed(bool heroic, std::uint32_t flag)
    {
        return heroic && flag != 0;
    }

    // The loot bit (LootMode 2 on the end boss's heroic lootid): lit while the pull is armed and he is not dead; set
    // at the pull, never in JustDied (rule 1). L put no rows at LootMode 2 (s7 #34 A: the hard mode items are only in
    // the caches 301495-301497), so the bit marks the pull and drops nothing.
    constexpr bool HardModeLootLit(bool pullArmed, std::uint32_t endSlot)
    {
        return pullArmed && endSlot != DungeonKit::State::Done;
    }

    // `.dbtest diremaul hardmode <section> arm|clear`: heroic only to set; never while the end boss fights or is DONE.
    constexpr bool GmHardModeAllowed(bool heroic, std::uint32_t endSlot, std::uint32_t value)
    {
        return (value == 0 || heroic) && endSlot != DungeonKit::State::InProgress
            && endSlot != DungeonKit::State::Done;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The Fel-ripe Pods (section 3.2 item 3, F38, s7 #15 A): at instance creation five of the stock pod spots reachable
    // from the East start, pairwise at least 60 yd apart in 3D, saved (never re-rolled by a reload); spawned on heroic
    // only. NAVMESH misfit 13: 57 rows, two in the North wing (73453, 73454: unreachable from the East start), and
    // 73452 / 73477 on one spot: 55 reachable rows on 54 spots. A picked spot hides its stock pod(s) while the ripe
    // one stands there.
    // ----------------------------------------------------------------------------------------------------------------
    struct PodSpot
    {
        std::uint32_t guid;
        std::uint32_t guid2;    // a second stock row on the same spot (0 = none)
        float x;
        float y;
        float z;
    };

    inline std::array<PodSpot, 54> constexpr kPodSpots{ {
        { 73440, 0, -7.83484f, -199.983f, -4.12879f },
        { 73441, 0, 102.549f, -246.011f, -56.3647f },
        { 73442, 0, 134.767f, -262.46f, -4.14639f },
        { 73443, 0, -114.736f, -199.653f, -4.1244f },
        { 73444, 0, -112.021f, -258.887f, -56.2501f },
        { 73445, 0, -61.5861f, -306.311f, -55.7067f },
        { 73446, 0, -5.54965f, -393.198f, -58.6137f },
        { 73447, 0, 21.9326f, -409.795f, -58.6142f },
        { 73448, 0, 117.148f, -408.461f, -3.27357f },
        { 73449, 0, 36.7152f, -467.008f, -4.24876f },
        { 73450, 0, 353.105f, -447.005f, -90.0577f },
        { 73451, 0, 66.2358f, -633.758f, -25.163f },
        { 73452, 73477, -22.3061f, -349.882f, -4.07224f },
        { 73455, 0, 101.961f, -247.727f, -4.01977f },
        { 73456, 0, 127.199f, -272.801f, -4.14639f },
        { 73457, 0, -168.656f, -271.912f, -4.12082f },
        { 73458, 0, -156.299f, -321.1f, -4.14717f },
        { 73459, 0, -99.5965f, -395.866f, -4.2207f },
        { 73460, 0, -109.888f, -404.549f, -4.21786f },
        { 73461, 0, -42.6484f, -341.5f, -52.6547f },
        { 73462, 0, -27.0036f, -404.283f, -58.614f },
        { 73463, 0, -10.2151f, -349.267f, -53.8632f },
        { 73464, 0, 34.9096f, -365.079f, -4.14052f },
        { 73465, 0, 34.5069f, -391.211f, -58.6113f },
        { 73466, 0, 47.8125f, -334.275f, -52.0553f },
        { 73467, 0, 71.7209f, -409.745f, -4.21656f },
        { 73468, 0, 64.8074f, -400.448f, -58.6044f },
        { 73469, 0, 71.7946f, -437.261f, -58.5956f },
        { 73470, 0, 263.393f, -568.436f, -111.976f },
        { 73471, 0, 59.0392f, -760.028f, -25.0955f },
        { 73472, 0, 32.7576f, -775.236f, -25.1416f },
        { 73473, 0, 2.64945f, -210.379f, -52.3845f },
        { 73474, 0, 50.4484f, -241.885f, -53.2931f },
        { 73475, 0, -148.661f, -210.009f, -4.1514f },
        { 73476, 0, -131.851f, -319.414f, -56.7906f },
        { 73478, 0, -6.16094f, -433.403f, -4.22212f },
        { 73479, 0, 55.8777f, -438.434f, -58.5981f },
        { 73480, 0, 126.758f, -296.279f, -4.14639f },
        { 73481, 0, 4.90084f, -450.306f, -58.6295f },
        { 73482, 0, 189.484f, -482.115f, -100.601f },
        { 73483, 0, 44.9141f, -626.477f, -25.1061f },
        { 73484, 0, 31.0736f, -681.584f, -25.1616f },
        { 73485, 0, -124.622f, -234.072f, -55.1133f },
        { 73486, 0, -75.923f, -358.893f, -4.14481f },
        { 73487, 0, -51.4662f, -358.168f, -4.13823f },
        { 73488, 0, -94.2365f, -406.708f, -58.6073f },
        { 73489, 0, -14.44f, -309.911f, -52.1458f },
        { 73490, 0, 36.7851f, -402.629f, -4.21849f },
        { 73491, 0, 119.36f, -336.64f, -4.14986f },
        { 73492, 0, 66.1826f, -315.416f, -54.2518f },
        { 73493, 0, -32.8264f, -463.171f, -58.6176f },
        { 73494, 0, 242.178f, -420.788f, -119.962f },
        { 73495, 0, 17.3334f, -704.192f, -12.6426f },
        { 73496, 0, 41.8712f, -744.931f, -25.1339f },
    } };
    std::uint32_t constexpr kPodCount = 5;
    float constexpr kPodSpacingYd = 60.f;
    std::uint32_t constexpr kPodPickTries = 200;
    using PodPick = std::array<std::uint32_t, kPodCount>;   // kPodSpots indices
    std::uint32_t constexpr kPodNone = 0xFFFFFFFFu;

    inline float PodDistance(std::uint32_t a, std::uint32_t b)
    {
        PodSpot const& p = kPodSpots[a];
        PodSpot const& q = kPodSpots[b];
        float const dx = p.x - q.x;
        float const dy = p.y - q.y;
        float const dz = p.z - q.z;
        return std::sqrt(dx * dx + dy * dy + dz * dz);
    }

    // A saved pick is usable: five distinct indices in range, pairwise at least kPodSpacingYd apart in 3D.
    inline bool PodPickValid(PodPick const& pick)
    {
        for (std::uint32_t i = 0; i < kPodCount; ++i)
        {
            if (pick[i] >= kPodSpots.size())
                return false;
            for (std::uint32_t j = 0; j < i; ++j)
                if (pick[i] == pick[j] || PodDistance(pick[i], pick[j]) < kPodSpacingYd)
                    return false;
        }
        return true;
    }

    // The pick (rejection sampling: a random order, each spot taken when it is far enough from the ones taken; a
    // fresh order when five do not fit). `rand(n)` returns 0..n-1 (urand in the instance, a seeded generator in the
    // host test). nullopt only if kPodPickTries orders all fail (the host test shows they do not).
    inline std::optional<PodPick> PickPods(std::function<std::uint32_t(std::uint32_t)> const& rand)
    {
        std::array<std::uint32_t, kPodSpots.size()> order{};
        for (std::uint32_t i = 0; i < order.size(); ++i)
            order[i] = i;
        for (std::uint32_t attempt = 0; attempt < kPodPickTries; ++attempt)
        {
            for (std::uint32_t i = std::uint32_t(order.size()) - 1; i > 0; --i)
                std::swap(order[i], order[rand(i + 1) % (i + 1)]);
            PodPick pick{};
            std::uint32_t taken = 0;
            for (std::uint32_t candidate : order)
            {
                bool far = true;
                for (std::uint32_t j = 0; j < taken && far; ++j)
                    far = PodDistance(candidate, pick[j]) >= kPodSpacingYd;
                if (far)
                    pick[taken++] = candidate;
                if (taken == kPodCount)
                    return pick;
            }
        }
        return std::nullopt;
    }

    // The ripe pod of a stock pod row (the row is hidden while its spot is picked). nullopt: not picked.
    constexpr std::optional<std::uint32_t> PickedPodOfGuid(PodPick const& pick, std::uint32_t guid)
    {
        for (std::uint32_t i = 0; i < kPodCount; ++i)
            if (pick[i] < kPodSpots.size() && guid && (kPodSpots[pick[i]].guid == guid
                || kPodSpots[pick[i]].guid2 == guid))
                return i;
        return std::nullopt;
    }

    // The ripe pods stand on heroic until one is used or Alzzin is DONE (the used one becomes the used look).
    constexpr bool RipePodsStand(bool heroic, std::uint32_t alzzinSlot)
    {
        return heroic && alzzinSlot != DungeonKit::State::Done;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The chests the instance places (s7 #17 A, #34 A): the five yield chests (at the yield), the three hard mode
    // chests (at the hard mode kill) and the tribute chest (at the Da Court kill). Placed once, placed again after a
    // reload until emptied (the Uldaman Keepers' chest rule).
    // ----------------------------------------------------------------------------------------------------------------
    enum ChestIndex : std::uint32_t
    {
        CHEST_YIELD_FIRST       = 0,    // + favor: 0 to 4
        CHEST_HARD_MODE_EAST    = 5,
        CHEST_HARD_MODE_WEST    = 6,
        CHEST_HARD_MODE_NORTH   = 7,
        CHEST_TRIBUTE           = 8,
    };
    std::uint32_t constexpr kChestCount = 9;
    std::uint32_t constexpr kChestMaskAll = (1u << kChestCount) - 1;
    inline std::array<std::uint32_t, kChestCount> constexpr kChestEntries{ {
        GO_YIELD_CHEST_MOLDAR, GO_YIELD_CHEST_KREEG, GO_YIELD_CHEST_FENGUS, GO_YIELD_CHEST_SLIPKIK,
        GO_YIELD_CHEST_KROMCRUSH, GO_HARD_MODE_CHEST_EAST, GO_HARD_MODE_CHEST_WEST, GO_HARD_MODE_CHEST_NORTH,
        GO_GORDOK_TRIBUTE } };
    inline std::array<std::uint32_t, kChestCount> constexpr kChestSection{ {
        SECTION_NORTH, SECTION_NORTH, SECTION_NORTH, SECTION_NORTH, SECTION_NORTH, SECTION_EAST, SECTION_WEST,
        SECTION_NORTH, SECTION_NORTH } };
    inline std::array<char const*, kChestCount> constexpr kChestNames{ { "yield-moldar", "yield-kreeg",
        "yield-fengus", "yield-slipkik", "yield-kromcrush", "hardmode-east", "hardmode-west", "hardmode-north",
        "tribute" } };

    // The entry a chest is placed as: on heroic a yield chest takes its heroic twin (GO_YIELD_CHEST_HEROIC_FIRST + the
    // favor: the Heroic tier list); the hard mode chests and the tribute have one entry each.
    constexpr std::uint32_t ChestEntry(std::uint32_t chest, bool heroic)
    {
        if (chest >= kChestCount)
            return 0;
        if (heroic && chest < CHEST_HARD_MODE_EAST)
            return GO_YIELD_CHEST_HEROIC_FIRST + (chest - CHEST_YIELD_FIRST);
        return kChestEntries[chest];
    }

    constexpr std::uint32_t ChestBit(std::uint32_t chest)
    {
        return chest < kChestCount ? (1u << chest) : 0u;
    }

    constexpr std::uint32_t HardModeChestOf(std::uint32_t section)
    {
        return section == SECTION_EAST ? std::uint32_t(CHEST_HARD_MODE_EAST)
            : section == SECTION_WEST ? std::uint32_t(CHEST_HARD_MODE_WEST) : std::uint32_t(CHEST_HARD_MODE_NORTH);
    }

    // Is the chest earned (its event happened)? The yield chest: the favor's henchman yielded. A hard mode chest: its
    // kill slot DONE. The tribute: slot 17 DONE.
    struct ChestInputs
    {
        std::uint32_t yieldedMask = 0;
        std::array<std::uint32_t, kSectionCount> killSlots{};   // the kill slots' states, East, West, North
    };

    constexpr bool ChestEarned(std::uint32_t chest, ChestInputs const& in)
    {
        if (chest < CHEST_HARD_MODE_EAST)
            return (in.yieldedMask & FavorBit(chest - CHEST_YIELD_FIRST)) != 0;
        if (chest == CHEST_TRIBUTE)
            return in.killSlots[SECTION_NORTH - 1] == DungeonKit::State::Done;
        return in.killSlots[chest - CHEST_HARD_MODE_EAST] == DungeonKit::State::Done;
    }

    // The watch places a chest when it is earned, not looted, not standing, and its spot's grid is loaded.
    constexpr bool ChestPlaceDue(bool earned, bool looted, bool standing, bool gridLoaded)
    {
        return earned && !looted && !standing && gridLoaded;
    }

    // Emptied: a chest placed during this load that is gone (consumed chests are deleted) or despawned.
    constexpr bool ChestEmptied(bool tracked, bool found, bool spawned)
    {
        return tracked && (!found || !spawned);
    }

    inline Point3 ChestReloadSpot(std::uint32_t chest)
    {
        switch (chest)
        {
            case CHEST_HARD_MODE_EAST:
                return kHardModeChestEastSpot;
            case CHEST_HARD_MODE_WEST:
                return kHardModeChestWestSpot;
            case CHEST_HARD_MODE_NORTH:
                return kHardModeChestNorthSpot;
            case CHEST_TRIBUTE:
                return kTributeChestSpot;
            default:
                return YieldChestReloadSpot(chest - CHEST_YIELD_FIRST);
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The respawn hold (RB-63, s7 #18 A): a spawn registered here stays down while its slot is DONE (Map.cpp
    // IsBossSpawnDone vetoes the dynamic respawn; BossAI::CanRespawn the compat one). The bosses and their halves;
    // Cho'Rush is never held (he lives through the King's fight and turns friendly). [DB] guids.
    // ----------------------------------------------------------------------------------------------------------------
    struct BossSpawn
    {
        std::uint32_t guid;
        std::uint32_t slot;
    };

    inline std::array<BossSpawn, 18> constexpr kBossSpawns{ {
        { 248429, BOSS_ZEVRIM }, { 248418, BOSS_HYDROSPAWN }, { 248299, BOSS_LETHTENDRIS },
        { 248300, BOSS_LETHTENDRIS }, { 248561, BOSS_ALZZIN }, { 248035, BOSS_TENDRIS }, { 248034, BOSS_ILLYANNA },
        { 248036, BOSS_ILLYANNA }, { 248025, BOSS_KALENDRIS }, { 248022, BOSS_PRINCE }, { 248037, BOSS_IMMOLTHAR },
        { 248077, BOSS_MOLDAR }, { 248078, BOSS_KREEG }, { 248079, BOSS_FENGUS }, { 248080, BOSS_SLIPKIK },
        { 248081, BOSS_KROMCRUSH }, { 248076, BOSS_GORDOK },
        { 248082, kBossCount },     // Cho'Rush: listed to prove he is not held (slot kBossCount is never DONE)
    } };
    std::uint32_t constexpr kChoRushSpawnGuid = 248082;

    // ----------------------------------------------------------------------------------------------------------------
    // Wings apart (ruling 12, section 3.2 item 2): the owner of every data id, and what each part of the instance
    // reads. A reader reads its own section's ids and the run-wide ones (SECTION_NONE) only.
    // ----------------------------------------------------------------------------------------------------------------
    struct DataOwner
    {
        std::uint32_t id;
        std::uint32_t section;
    };

    inline std::array<DataOwner, 20> constexpr kDataOwners{ {
        { DATA_EAST_WING, SECTION_EAST }, { DATA_WEST_WING, SECTION_WEST }, { DATA_PYLONS, SECTION_WEST },
        { DATA_NORTH_WING, SECTION_NORTH }, { DATA_NORTH_BOSSES, SECTION_NORTH }, { DATA_SECTION, SECTION_NONE },
        { DATA_FAVOR_MASK, SECTION_NORTH }, { DATA_YIELDED_MASK, SECTION_NORTH }, { DATA_YIELD, SECTION_NORTH },
        { DATA_HARD_MODE_EAST, SECTION_EAST }, { DATA_HARD_MODE_WEST, SECTION_WEST },
        { DATA_HARD_MODE_NORTH, SECTION_NORTH }, { DATA_HARD_MODE_PULL_EAST, SECTION_EAST },
        { DATA_HARD_MODE_PULL_WEST, SECTION_WEST }, { DATA_HARD_MODE_PULL_NORTH, SECTION_NORTH },
        { DATA_POD_FIRST, SECTION_EAST }, { DATA_POD_USED, SECTION_EAST }, { DATA_WEST_GATE, SECTION_WEST },
        { DATA_GM_HARD_MODE, SECTION_NONE }, { DATA_GM_SECTION, SECTION_NONE },
    } };

    constexpr std::optional<std::uint32_t> OwnerOfData(std::uint32_t id)
    {
        if (id >= DATA_POD_FIRST && id < DATA_POD_FIRST + kPodCount)
            return SECTION_EAST;
        for (DataOwner const& o : kDataOwners)
            if (o.id == id)
                return o.section;
        return std::nullopt;
    }

    // A reader's inputs: data ids (as above) and slots (+ 1000, so one list holds both).
    std::uint32_t constexpr kSlotRef = 1000;

    struct Reader
    {
        char const* name;
        std::uint32_t section;
        std::array<std::uint32_t, 8> reads;     // 0xFFFFFFFF = unused
    };
    std::uint32_t constexpr kNoRead = 0xFFFFFFFFu;

    inline std::array<Reader, 12> constexpr kInstanceReaders{ {
        { "east-word", SECTION_EAST, { { DATA_EAST_WING, kSlotRef + BOSS_ZEVRIM, kSlotRef + BOSS_ALZZIN, kNoRead,
            kNoRead, kNoRead, kNoRead, kNoRead } } },
        { "pods", SECTION_EAST, { { DATA_POD_FIRST, DATA_POD_USED, DATA_HARD_MODE_EAST, kSlotRef + BOSS_ALZZIN,
            kNoRead, kNoRead, kNoRead, kNoRead } } },
        { "east-hardmode", SECTION_EAST, { { DATA_HARD_MODE_EAST, DATA_HARD_MODE_PULL_EAST, kSlotRef + BOSS_ALZZIN,
            kSlotRef + BOSS_NIGHTMARE_GROVE, kNoRead, kNoRead, kNoRead, kNoRead } } },
        { "west-word", SECTION_WEST, { { DATA_WEST_WING, kSlotRef + BOSS_PRINCE, kSlotRef + BOSS_IMMOLTHAR, kNoRead,
            kNoRead, kNoRead, kNoRead, kNoRead } } },
        { "west-gate", SECTION_WEST, { { DATA_WEST_GATE, kSlotRef + BOSS_PRINCE, kSlotRef + BOSS_IMMOLTHAR, kNoRead,
            kNoRead, kNoRead, kNoRead, kNoRead } } },
        { "limiter", SECTION_WEST, { { DATA_HARD_MODE_WEST, kSlotRef + BOSS_PRINCE, kSlotRef + BOSS_IMMOLTHAR,
            kNoRead, kNoRead, kNoRead, kNoRead, kNoRead } } },
        { "west-hardmode", SECTION_WEST, { { DATA_HARD_MODE_WEST, DATA_HARD_MODE_PULL_WEST, kSlotRef + BOSS_IMMOLTHAR,
            kSlotRef + BOSS_CHAIN_HIM, kNoRead, kNoRead, kNoRead, kNoRead } } },
        { "north-word", SECTION_NORTH, { { DATA_NORTH_WING, kSlotRef + BOSS_GORDOK, kNoRead, kNoRead, kNoRead,
            kNoRead, kNoRead, kNoRead } } },
        { "favors", SECTION_NORTH, { { DATA_FAVOR_MASK, DATA_YIELDED_MASK, DATA_YIELD, kSlotRef + BOSS_MOLDAR,
            kSlotRef + BOSS_KROMCRUSH, kSlotRef + BOSS_GORDOK, kNoRead, kNoRead } } },
        { "kromcrush-opt-in", SECTION_NORTH, { { DATA_FAVOR_MASK, DATA_HARD_MODE_NORTH, kSlotRef + BOSS_GORDOK,
            kNoRead, kNoRead, kNoRead, kNoRead, kNoRead } } },
        { "north-hardmode", SECTION_NORTH, { { DATA_HARD_MODE_NORTH, DATA_HARD_MODE_PULL_NORTH,
            kSlotRef + BOSS_GORDOK, kSlotRef + BOSS_DA_COURT, kNoRead, kNoRead, kNoRead, kNoRead } } },
        { "finder-section", SECTION_NONE, { { DATA_SECTION, kNoRead, kNoRead, kNoRead, kNoRead, kNoRead, kNoRead,
            kNoRead } } },
    } };

    // The section a reference (a data id, or kSlotRef + slot) belongs to.
    constexpr std::optional<std::uint32_t> SectionOfRef(std::uint32_t ref)
    {
        if (ref >= kSlotRef && ref < kSlotRef + kBossCount)
            return SectionOf(ref - kSlotRef);
        return OwnerOfData(ref);
    }

    constexpr bool ReaderStaysInItsWing(Reader const& r)
    {
        for (std::uint32_t ref : r.reads)
        {
            if (ref == kNoRead)
                continue;
            std::optional<std::uint32_t> const s = SectionOfRef(ref);
            if (!s || (*s != r.section && *s != SECTION_NONE))
                return false;
        }
        return true;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Rooms (first cuts, see the file comment): the NAVMESH room bounding box plus 2 yd, the measured z band. The
    // leash and the bots' bounds of a boss WP start here and are cut tighter in its own Logic header.
    // ----------------------------------------------------------------------------------------------------------------
    struct RoomBox
    {
        float minX;
        float maxX;
        float minY;
        float maxY;
        float zMin;
        float zMax;

        constexpr bool Contains(float x, float y, float z) const
        {
            return x >= minX && x <= maxX && y >= minY && y <= maxY && z >= zMin && z <= zMax;
        }
    };

    inline std::array<RoomBox, kEncounterBossCount> constexpr kRooms{ {
        { -56.2f, 24.8f, -476.2f, -418.2f, -42.f, -32.f },      // Zevrim's room
        { -150.8f, 117.8f, -474.8f, -377.8f, -63.f, -50.f },    // Hydrospawn's cavern (with its water)
        { -65.8f, 20.2f, -474.8f, -425.2f, 12.f, 22.f },        // Lethtendris's floor
        { 215.8f, 305.2f, -535.2f, -372.2f, -125.f, -108.f },   // Alzzin's cavern
        { -43.8f, 70.8f, 413.8f, 499.8f, -27.f, -17.f },        // Tendris's hall
        { -119.f, 147.f, 446.2f, 580.8f, 22.f, 34.f },          // Illyanna's gallery (both end halls)
        { -64.f, 91.f, 488.8f, 586.2f, -10.f, 3.f },            // Kalendris's hall
        { 105.2f, 215.2f, 412.2f, 642.8f, -53.f, -43.f },       // the Athenaeum (the Prince)
        { -108.2f, 44.2f, 744.8f, 876.2f, -35.f, -24.f },       // Immol'thar's basin
        { 324.8f, 443.2f, -81.8f, 90.2f, -31.f, -17.f },        // Mol'dar's pit
        { 444.f, 500.f, -127.5f, 135.f, -7.f, 1.f },            // Kreeg's hall with its alcoves
        { 311.8f, 460.2f, 190.2f, 321.8f, 7.f, 16.f },          // Fengus's courtyard
        { 446.2f, 602.2f, 518.8f, 615.8f, -29.f, -21.f },       // Slip'kik's hall
        { 531.8f, 812.2f, 403.8f, 552.8f, 24.f, 37.f },         // Kromcrush's corridor and hall
        { 770.f, 895.f, 418.f, 550.f, 30.f, 43.f },             // the King's hall
    } };

    inline ArenaRegion BoxRegion(RoomBox const& b)
    {
        return ArenaRegion::Polygon({ { b.minX, b.minY }, { b.maxX, b.minY }, { b.maxX, b.maxY }, { b.minX, b.maxY } },
            b.zMin, b.zMax);
    }

    // The arena of a slot (a hard mode kill is its end boss's room).
    inline Arena ArenaFor(std::uint32_t slot)
    {
        if (slot >= BOSS_NIGHTMARE_GROVE && slot < kBossCount)
            slot = EndSlotOf(SectionOf(slot));
        if (slot >= kEncounterBossCount)
            return Arena();
        return Arena(BoxRegion(kRooms[slot]));
    }

    // Section 3.5 rule 24: no hit under a 1.5 s warning on normal (SYS 4).
    std::uint32_t constexpr kWarningFloorMs = 1500;

    // ----------------------------------------------------------------------------------------------------------------
    // The instance save string (section 3.2 item 1): header "DMR" (the stock "D M L" fails at "L" against "R" and goes
    // to the legacy reader), the 18 boss states, then the extras. New fields go in as new extras (an older save loads
    // them as 0).
    // ----------------------------------------------------------------------------------------------------------------
    char constexpr kSaveHeader[] = "DMR";
    char constexpr kStockSaveHeader[] = "DML";

    enum SaveExtra : std::size_t
    {
        EXTRA_EAST_WORD         = 0,
        EXTRA_WEST_WORD         = 1,
        EXTRA_NORTH_WORD        = 2,
        EXTRA_SECTION           = 3,
        EXTRA_FAVOR_MASK        = 4,
        EXTRA_YIELDED_MASK      = 5,
        EXTRA_HARD_MODE_EAST    = 6,
        EXTRA_HARD_MODE_WEST    = 7,
        EXTRA_HARD_MODE_NORTH   = 8,
        EXTRA_POD_FIRST         = 9,    // 9 to 13: kPodSpots index + 1 (0 = none)
        EXTRA_POD_USED          = 14,
        EXTRA_CHESTS_PLACED     = 15,   // ChestBit mask
        EXTRA_CHESTS_LOOTED     = 16,
    };
    std::size_t constexpr kSaveExtraCount = 17;

    using BossStates = std::array<std::uint32_t, kBossCount>;

    struct DmSave
    {
        BossStates states{};
        std::uint32_t eastWord = 0;
        std::uint32_t westWord = 0;
        std::uint32_t northWord = 0;
        std::uint32_t section = 0;
        std::uint32_t favorMask = 0;
        std::uint32_t yieldedMask = 0;
        std::array<std::uint32_t, kSectionCount> hardMode{};    // East, West, North
        PodPick pods{ { kPodNone, kPodNone, kPodNone, kPodNone, kPodNone } };
        std::uint32_t podUsed = 0;
        std::uint32_t chestsPlaced = 0;
        std::uint32_t chestsLooted = 0;
        bool legacy = false;                                    // read from a stock "D M L" save
    };

    inline std::string FormatDmSave(DmSave const& s)
    {
        std::vector<std::uint32_t> const states(s.states.begin(), s.states.end());
        std::vector<std::uint32_t> extras(kSaveExtraCount, 0);
        extras[EXTRA_EAST_WORD] = s.eastWord;
        extras[EXTRA_WEST_WORD] = s.westWord;
        extras[EXTRA_NORTH_WORD] = s.northWord;
        extras[EXTRA_SECTION] = s.section;
        extras[EXTRA_FAVOR_MASK] = s.favorMask;
        extras[EXTRA_YIELDED_MASK] = s.yieldedMask;
        extras[EXTRA_HARD_MODE_EAST] = s.hardMode[0];
        extras[EXTRA_HARD_MODE_WEST] = s.hardMode[1];
        extras[EXTRA_HARD_MODE_NORTH] = s.hardMode[2];
        for (std::uint32_t i = 0; i < kPodCount; ++i)
            extras[EXTRA_POD_FIRST + i] = s.pods[i] == kPodNone ? 0 : s.pods[i] + 1;
        extras[EXTRA_POD_USED] = s.podUsed;
        extras[EXTRA_CHESTS_PLACED] = s.chestsPlaced;
        extras[EXTRA_CHESTS_LOOTED] = s.chestsLooted;
        return DungeonKit::FormatStates(kSaveHeader, states, extras);
    }

    // The states a completed-encounter mask records (DONE): each encounter slot's DBC bit.
    inline void ApplyEncounterMask(std::uint32_t mask, BossStates& states)
    {
        for (std::uint32_t slot = 0; slot < kEncounterBossCount; ++slot)
            if (mask & (1u << kSlotDbcBit[slot]))
                states[slot] = DungeonKit::State::Done;
    }

    // One consistent run (states already through SanitizeLoadedState). `heroic`: the instance's difficulty (the flags
    // and the kill slots exist on heroic only).
    inline void SanitizeDmSave(DmSave& s, bool heroic)
    {
        // The hard modes: flags 0 or 1 and heroic only; a kill slot only with its end boss DONE and its flag.
        for (std::uint32_t i = 0; i < kSectionCount; ++i)
        {
            std::uint32_t const section = i + 1;
            s.hardMode[i] = (heroic && s.hardMode[i]) ? 1 : 0;
            std::uint32_t const kill = KillSlotOf(section);
            bool const killed = s.states[EndSlotOf(section)] == DungeonKit::State::Done && s.hardMode[i]
                && s.states[kill] == DungeonKit::State::Done;
            s.states[kill] = killed ? DungeonKit::State::Done : DungeonKit::State::NotStarted;
        }
        // The favors: five bits; a yielded henchman's slot is DONE (a yielded bit without it goes).
        s.favorMask &= kFavorMaskAll;
        s.yieldedMask &= kFavorMaskAll;
        for (std::uint32_t f = 0; f < kFavorCount; ++f)
            if ((s.yieldedMask & FavorBit(f)) && s.states[SlotOfFavor(f)] != DungeonKit::State::Done)
                s.yieldedMask &= ~FavorBit(f);
        // The words follow the slots.
        s.eastWord = EastWordFloor(std::min(s.eastWord, kEastAlzzinDead), s.states[BOSS_ZEVRIM], s.states[BOSS_ALZZIN]);
        s.westWord = WestWordFloor(std::min(s.westWord, kWestImmoltharDead), s.states[BOSS_PRINCE],
            s.states[BOSS_IMMOLTHAR]);
        s.northWord = NorthWordFloor(std::min(s.northWord, kNorthKingDead), s.states[BOSS_GORDOK]);
        if (s.section > kSectionCount)
            s.section = 0;
        if (s.podUsed > kPodCount)
            s.podUsed = 0;
        // The chests: placed only once earned; looted only once placed.
        ChestInputs in;
        in.yieldedMask = s.yieldedMask;
        for (std::uint32_t i = 0; i < kSectionCount; ++i)
            in.killSlots[i] = s.states[KillSlotOf(i + 1)];
        s.chestsPlaced &= kChestMaskAll;
        for (std::uint32_t c = 0; c < kChestCount; ++c)
            if (!ChestEarned(c, in))
                s.chestsPlaced &= ~ChestBit(c);
        s.chestsLooted &= s.chestsPlaced;
    }

    // The stock save (instance_dire_maul.cpp: SetHeaders("DML"), no boss states, then "east west pylons north
    // northBosses"; section 3.2 item 1): a fresh run that keeps the East and North words (sanitized to the stock
    // range) and drops the rest; the completed-encounter mask the engine kept marks its slots DONE (the corpses and
    // the lockout agree). The West word is not read: it starts at 0 and WestWordFloor (SanitizeDmSave here, then the
    // instance's ApplyWordFloors at Settle) raises it to 2 for a DONE Prince and 3 for a DONE Immol'thar; the East
    // and North words take EastWordFloor and NorthWordFloor the same way. False on anything else.
    inline bool ReadStockSave(std::string const& in, std::uint32_t encounterMask, DmSave& out)
    {
        std::vector<std::uint32_t> fields;
        if (!DungeonKit::ReadSaveFields(in, kStockSaveHeader, 5, 5, fields))
            return false;
        out = DmSave{};
        out.legacy = true;
        ApplyEncounterMask(encounterMask, out.states);
        out.eastWord = fields[0] <= kEastAlzzinDead ? fields[0] : 0;
        out.northWord = fields[3] <= kNorthKingDead ? fields[3] : 0;
        return true;
    }

    // Reads this script's "D M R" string or the stock "D M L" one; `encounterMask` is the instance's
    // completed-encounter mask (Map::CreateInstanceScript sets it before Load), applied to a stock save only. False on
    // anything else.
    inline bool ParseDmSave(std::string const& in, DmSave& out, bool heroic, std::uint32_t encounterMask = 0)
    {
        out = DmSave{};
        DungeonKit::StateSave raw;
        bool stock = false;
        DmSave stockSave;
        DungeonKit::LegacySaveReader const legacy = [&](std::string const& s, DungeonKit::StateSave& o)
        {
            if (!ReadStockSave(s, encounterMask, stockSave))
                return false;
            o.states.assign(stockSave.states.begin(), stockSave.states.end());
            stock = true;
            return true;
        };
        if (!DungeonKit::ParseStates(in, kSaveHeader, kBossCount, kSaveExtraCount, raw, legacy))
            return false;
        if (stock)
            out = stockSave;
        else
        {
            out.eastWord = raw.extras[EXTRA_EAST_WORD];
            out.westWord = raw.extras[EXTRA_WEST_WORD];
            out.northWord = raw.extras[EXTRA_NORTH_WORD];
            out.section = raw.extras[EXTRA_SECTION];
            out.favorMask = raw.extras[EXTRA_FAVOR_MASK];
            out.yieldedMask = raw.extras[EXTRA_YIELDED_MASK];
            out.hardMode[0] = raw.extras[EXTRA_HARD_MODE_EAST];
            out.hardMode[1] = raw.extras[EXTRA_HARD_MODE_WEST];
            out.hardMode[2] = raw.extras[EXTRA_HARD_MODE_NORTH];
            for (std::uint32_t i = 0; i < kPodCount; ++i)
            {
                std::uint32_t const v = raw.extras[EXTRA_POD_FIRST + i];
                out.pods[i] = v == 0 ? kPodNone : v - 1;
            }
            out.podUsed = raw.extras[EXTRA_POD_USED];
            out.chestsPlaced = raw.extras[EXTRA_CHESTS_PLACED];
            out.chestsLooted = raw.extras[EXTRA_CHESTS_LOOTED];
        }
        for (std::size_t i = 0; i < kBossCount; ++i)
            out.states[i] = raw.states[i];
        SanitizeDmSave(out, heroic);
        return true;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // A DONE slot stays DONE (RB-63; BossAI::_Reset writes NOT_STARTED on every reset, a yielded henchman's included):
    // the instance refuses any change out of DONE but the GM's `boss` command.
    // ----------------------------------------------------------------------------------------------------------------
    constexpr bool BossStateChangeAllowed(std::uint32_t current, std::uint32_t wanted, bool gm)
    {
        return gm || current != DungeonKit::State::Done || wanted == DungeonKit::State::Done;
    }

    // A slot's state, TO_BE_DECIDED read as NOT_STARTED (before the first Update settles it).
    constexpr std::uint32_t SettledSlotState(std::uint32_t state)
    {
        return state == DungeonKit::State::ToBeDecided ? DungeonKit::State::NotStarted : state;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Section 3.5 rule 29 (LESSONS L1): every boss calls DireMaulRework::NoAssist (DireMaulKit.h) each UpdateAI, before
    // UpdateVictim. The files of the boss WPs (host-tested: each `struct boss_...` in a listed file that exists calls
    // it; every boss_*.cpp of the folder is listed). A WP renaming its file asks for the change here.
    // ----------------------------------------------------------------------------------------------------------------
    inline std::array<char const*, 15> constexpr kBossFiles{ {
        "boss_zevrim_thornhoof_rework.cpp", "boss_hydrospawn_rework.cpp", "boss_lethtendris_rework.cpp",
        "boss_alzzin_rework.cpp", "boss_tendris_warpwood_rework.cpp", "boss_illyanna_ravenoak_rework.cpp",
        "boss_magister_kalendris_rework.cpp", "boss_prince_tortheldrin_rework.cpp", "boss_immolthar_rework.cpp",
        "boss_guard_moldar_rework.cpp", "boss_stomper_kreeg_rework.cpp", "boss_guard_fengus_rework.cpp",
        "boss_guard_slipkik_rework.cpp", "boss_captain_kromcrush_rework.cpp", "boss_king_gordok_rework.cpp",
    } };
}

#endif
