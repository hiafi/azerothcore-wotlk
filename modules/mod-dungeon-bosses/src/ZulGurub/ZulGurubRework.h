/*
 * mod-dungeon-bosses, Zul'Gurub (map 309): the shared ids, boss slots, data ids, the instance's pure rules (the
 * offerings and the altars, the hard mode kills, Hakkar's aspects, the summoned encounters, the wave switch), the
 * measured points and the save string of the Zul'Gurub build (.agents/plans/zul-gurub-build/zul-gurub-build.HANDOFF.md
 * sections 3.1, 3.2.5, 3.3, 3.5, 3.8, 7.5 and the user rulings of section 10; build spec
 * docs/dungeons/zul-gurub-rework.md, "SPEC", whose later rulings win).
 *
 * Pure: no engine headers (only the shared kit's pure DungeonKit*.h), so every <Boss>Logic.h and its host test can
 * include it. Engine glue: ZulGurubKit.h (the altars, the offering, the summons, the title), the shared kit (src/Kit/),
 * the raid boss frame DungeonKitRaid.h (KT-R).
 *
 * Ownership: this file belongs to WP-S0 until it reports, then to the orchestrator. A boss WP keeps its spell ids
 * (inside its slice below), its script-local enums and its tuning in its own <Boss>Logic.h, and asks for a change here
 * in its report ("Shared-file request").
 *
 * Mirrored stock code (AGENTS.md credit rule): none copied. The stock instance
 * (src/server/scripts/EasternKingdoms/ZulGurub/instance_zulgurub.cpp and zulgurub.h, untouched) is replaced at load;
 * its facts are kept: the 13 data ids 0-12 with their meanings (and 13, TYPE_EDGE_OF_MADNESS, which no stock code
 * reads or writes), the GetGuidData keys, Arlokk's forcefield door, the gong's selectable flag, the Spawn of Mar'li
 * hand-off, GetData(DATA_GAHZRANKA) for the lure and the "Z G" save. Its authors are credited in
 * instance_zulgurub_rework.cpp.
 *
 * Frame: +x is north, +y is west (WoW's own); bearing 0 is +x, 90 is +y. DB positions are exact ([DB]); every other
 * point is a [navmesh estimate] (NAVMESH-REPORT, HANDOFF section 3.8). The playtest checks them with .gps.
 */

#ifndef MOD_DUNGEON_BOSSES_ZUL_GURUB_REWORK_H
#define MOD_DUNGEON_BOSSES_ZUL_GURUB_REWORK_H

#include "DungeonKitState.h"
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ZulGurubRework
{
    std::uint32_t constexpr kMapZulGurub = 309;
    // The stock instance name (section 3.1, Df-1): modules load after the core scripts, and a database-bound script
    // registered later under the same name replaces the earlier one, so instance_template 309 is untouched. The stock
    // creature scripts (GetZulGurubAI / RegisterZulGurubCreatureAI check this name) keep binding to it while their
    // bosses are stock (wave 2 until W2-SETUP), and the stock spell and gameobject scripts stay registered.
    char constexpr kInstanceScriptName[] = "instance_zulgurub";
    // `.dbtest zg <key> <subcommand>`: the kit shell's command name, nested under the shared `.dbtest` root.
    char constexpr kTestCommand[] = "dbtest zg";
    // The raid frame's dungeon key and DungeonKit::LogMechanic's: "zg <boss> <mechanic> ..." (section 3.2.1).
    char constexpr kLogDungeon[] = "zg";

    // ----------------------------------------------------------------------------------------------------------------
    // The wave switch (section 3.2.5, section 4.3 row W2-SETUP). Wave 1 is the five priests (bound by S0); wave 2 is
    // Mandokir, Gahz'ranka, the Edge of Madness, Jin'do and Hakkar. Until it flips, the wave 2 boss files register
    // nothing (`if (kWave2Bound) RegisterDungeonReworkCreatureAI(...)`) and their entries keep the stock ScriptName,
    // so the stock scripts run against this instance. The DT twin is BIND_WAVE_2 in
    // apps/dbc-tools/source/npcs/zul_gurub/_common.py; both sides must agree (lib/test_zul_gurub_kit.py). W2-SETUP
    // flipped both in one commit (2026-12-04): every boss is bound.
    // ----------------------------------------------------------------------------------------------------------------
    inline constexpr bool kWave2Bound = true;

    // ----------------------------------------------------------------------------------------------------------------
    // Boss slots (InstanceScript::SetBossNumber(kBossCount)). Slots 0-12 keep the stock data ids and their meaning, so
    // the stock scripts (wave 2 until it binds, the zealots, the gong, the brazier, the lure) and DC read the same
    // states: the ten encounters in the stock slot order (NOT the DungeonEncounter bit order: kEncounterBit), then
    // Lor'Khan and Zath (lookups only, never written) and Ohgan (Mandokir's mount, written by the stock Mandokir).
    // Slots 13-18 are the build's: the hard mode kills of the five priests and Hakkar, slot = kHardModeSlotBase + the
    // boss's slot (stock id 13, TYPE_EDGE_OF_MADNESS, had no reader or writer and was out of range). The order is
    // fixed: the save string stores the states by position.
    // ----------------------------------------------------------------------------------------------------------------
    enum ZulGurubBosses : std::uint32_t
    {
        DATA_JEKLIK             = 0,    // D1, encounter 785 (heroic 1125), bit 1
        DATA_VENOXIS            = 1,    // D2, encounter 784 (heroic 1126), bit 0
        DATA_MARLI              = 2,    // D3, encounter 786 (heroic 1127), bit 2
        DATA_ARLOKK             = 3,    // D5, encounter 791 (heroic 1132), bit 7; Arlokk's forcefield (DoorData)
        DATA_THEKAL             = 4,    // D4, encounter 789 (heroic 1130), bit 5
        DATA_HAKKAR             = 5,    // D10, encounter 793 (heroic 1134), bit 9
        DATA_MANDOKIR           = 6,    // D6, encounter 787 (heroic 1128), bit 3; SPECIAL = the Speaker died (stock)
        DATA_JINDO              = 7,    // D9, encounter 792 (heroic 1133), bit 8
        DATA_GAHZRANKA          = 8,    // D7, encounter 790 (heroic 1131), bit 6
        DATA_EDGE_OF_MADNESS    = 9,    // D8, encounter 788 (heroic 1129), bit 4; credited by spell (Df-17)
        DATA_LORKHAN            = 10,   // stock: GetCreature(10) (Thekal, Zath); never written
        DATA_ZATH               = 11,   // stock: GetCreature(11) (Thekal, Lor'Khan); never written
        DATA_OHGAN              = 12,   // stock: written by npc_ohgan (DONE) and Mandokir's Reset (NOT_STARTED)
        BOSS_JEKLIK_HARD_MODE   = 13,   // D1H, The low flight: DONE inside slot 0's DONE when the pull was armed
        BOSS_VENOXIS_HARD_MODE  = 14,   // D2H, Serenity
        BOSS_MARLI_HARD_MODE    = 15,   // D3H, Two bodies
        BOSS_ARLOKK_HARD_MODE   = 16,   // D5H, Bethekk
        BOSS_THEKAL_HARD_MODE   = 17,   // D4H, Tigers
        BOSS_HAKKAR_HARD_MODE   = 18,   // D10H, Aspects: DONE inside slot 5's DONE on a heroic pull with an aspect
    };
    std::uint32_t constexpr kBossCount = 19;
    std::uint32_t constexpr kStockBossCount = 13;           // the stock SetBossNumber (slots 0-12)
    std::uint32_t constexpr kEncounterCount = 10;           // slots 0-9 carry a DungeonEncounter row
    std::uint32_t constexpr kHardModeSlotBase = 13;
    // Stock zulgurub.h's TYPE_EDGE_OF_MADNESS: no reader or writer anywhere (FACTS-STOCK 2.1); now slot 13.
    std::uint32_t constexpr kStockTypeEdgeOfMadness = 13;

    inline std::array<char const*, kBossCount> constexpr kBossNames{ {
        "High Priestess Jeklik", "High Priest Venoxis", "High Priestess Mar'li", "High Priestess Arlokk",
        "High Priest Thekal", "Hakkar", "Bloodlord Mandokir", "Jin'do the Hexxer", "Gahz'ranka",
        "The Edge of Madness", "Zealot Lor'Khan", "Zealot Zath", "Ohgan", "The low flight (hard mode)",
        "Serenity (hard mode)", "Two bodies (hard mode)", "Bethekk (hard mode)", "Tigers (hard mode)",
        "Aspects (hard mode)",
    } };

    // The boss keys: the raid frame's log key (RaidBossSpec::key), `.dbtest zg pull <key>` and the boss's own
    // `.dbtest zg <key> ...` table. Slots 10-12 have none.
    inline std::array<char const*, kEncounterCount> constexpr kBossKeys{ {
        "jeklik", "venoxis", "marli", "arlokk", "thekal", "hakkar", "mandokir", "jindo", "gahzranka", "edge",
    } };

    // The hard mode WPs' `.dbtest zg <key> ...` tables (slots 13-18).
    inline std::array<char const*, 6> constexpr kHardModeKeys{ {
        "jeklikhm", "venoxishm", "marlihm", "arlokkhm", "thekalhm", "hakkarhm",
    } };

    // The DungeonEncounter rows of each encounter slot (DT-RH's table, paired by OrderIndex: 1125 is Jeklik's copy of
    // 785, NOT 784's) and each slot's encounter bit (the completed-encounter mask; bits != slots).
    inline std::array<std::uint32_t, kEncounterCount> constexpr kEncounterNormal{ {
        785, 784, 786, 791, 789, 793, 787, 792, 790, 788 } };
    inline std::array<std::uint32_t, kEncounterCount> constexpr kEncounterHeroic{ {
        1125, 1126, 1127, 1132, 1130, 1134, 1128, 1133, 1131, 1129 } };
    inline std::array<std::uint32_t, kEncounterCount> constexpr kEncounterBit{ { 1, 0, 2, 7, 5, 9, 3, 8, 6, 4 } };

    // Which wave binds each encounter slot's rework (1 the priests, 2 the rest).
    inline std::array<std::uint32_t, kEncounterCount> constexpr kSlotWave{ { 1, 1, 1, 1, 1, 2, 2, 2, 2, 2 } };

    constexpr bool IsEncounterSlot(std::uint32_t slot)
    {
        return slot < kEncounterCount;
    }

    constexpr bool IsPriestSlot(std::uint32_t slot)
    {
        return slot <= DATA_THEKAL;
    }

    // A boss that has a hard mode: the five priests and Hakkar (slots 0-5).
    constexpr bool HasHardMode(std::uint32_t slot)
    {
        return slot <= DATA_HAKKAR;
    }

    // The hard mode kill slot of a boss slot (kBossCount when it has none) and back.
    constexpr std::uint32_t HardModeKillSlot(std::uint32_t slot)
    {
        return HasHardMode(slot) ? kHardModeSlotBase + slot : kBossCount;
    }

    constexpr bool IsHardModeKillSlot(std::uint32_t slot)
    {
        return slot >= kHardModeSlotBase && slot < kBossCount;
    }

    constexpr std::uint32_t HardModeBoss(std::uint32_t killSlot)
    {
        return IsHardModeKillSlot(killSlot) ? killSlot - kHardModeSlotBase : kBossCount;
    }

    // A kill that sticks (R-INST M1, m2): an encounter slot (0-9) or a hard mode kill slot (13-18) that is DONE stays
    // DONE against every write but the GM's (`.dbtest zg boss`, DATA_GM_SLOT), so a boss that stands again inside the
    // save (a respawn, BossAI::_Reset's NOT_STARTED) or a stock script's late write (the Vilebranch Speaker's SPECIAL
    // on a dead Mandokir) never reopens the encounter, its loot or its aspect. Lor'Khan, Zath and Ohgan (10-12) are
    // bookkeeping slots and move freely (Mandokir's Reset sets Ohgan back to NOT_STARTED).
    constexpr bool KillSticks(std::uint32_t slot)
    {
        return IsEncounterSlot(slot) || IsHardModeKillSlot(slot);
    }

    constexpr bool SlotWriteAllowed(std::uint32_t slot, std::uint32_t before, std::uint32_t state, bool gm)
    {
        return gm || !KillSticks(slot) || before != DungeonKit::State::Done || state == DungeonKit::State::Done;
    }

    // The DB-spawned bosses (creature guids; the same rows on normal and heroic, spawnMask 5) and their slots. The
    // instance registers them with the respawn hold (InstanceScript::RegisterBossSpawn) when it is created, so a
    // dynamic respawn after a map reload stays down while the slot is DONE even before the dead boss's AI exists
    // (BossAI registers its own spawn only once it is built). The S0 rev gives them the weekly 604,800 s respawn.
    // Arlokk, Gahz'ranka and the Edge are summoned (no spawn row; the restore path refuses a DONE slot).
    struct BossSpawn
    {
        std::uint32_t guid;
        std::uint32_t slot;
    };

    inline std::array<BossSpawn, 7> constexpr kBossSpawns{ {
        { 49199, DATA_JEKLIK },
        { 49194, DATA_VENOXIS },
        { 49258, DATA_MARLI },
        { 49310, DATA_THEKAL },
        { 49286, DATA_MANDOKIR },
        { 49655, DATA_JINDO },
        { 49678, DATA_HAKKAR },
    } };

    // The slot whose DungeonEncounter bit is `bit` (kEncounterCount when none).
    constexpr std::uint32_t SlotOfEncounterBit(std::uint32_t bit)
    {
        for (std::uint32_t slot = 0; slot < kEncounterCount; ++slot)
            if (kEncounterBit[slot] == bit)
                return slot;
        return kEncounterCount;
    }

    constexpr bool SlotBound(std::uint32_t slot, bool wave2Bound = kWave2Bound)
    {
        return IsEncounterSlot(slot) && (kSlotWave[slot] == 1 || wave2Bound);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // InstanceScript::SetData / GetData ids. 0-12 are the slots above (the stock scripts read them as boss states);
    // GetData(DATA_GAHZRANKA) keeps its stock meaning (the lure spell: Gahz'ranka summoned or DONE). The rest are the
    // build's own, numbered away from the stock ids and from every GetGuidData entry key.
    // ----------------------------------------------------------------------------------------------------------------
    enum ZulGurubData : std::uint32_t
    {
        // The offerings (rulings 34, 37; Df-8): one per priest, DATA_OFFERING_BASE + the priest's slot (20 Jeklik, 21
        // Venoxis, 22 Mar'li, 23 Arlokk, 24 Thekal). Get: 1 while the altar holds an offering (saved). Set(1) arms,
        // Set(0) cleans: the altar's GameObjectAI after its own checks (heroic, a human, out of combat); the instance
        // checks again (heroic, the priest neither fighting nor dead). An offering holds through wipes and reloads
        // until it is cleaned, its priest dies or the instance resets.
        DATA_OFFERING_BASE      = 20,
        // The pull's hard mode verdict (RB-24): DATA_PULL_ARMED_BASE + the boss's slot (30-35, 35 Hakkar). The
        // instance latches it when the slot goes IN_PROGRESS (a priest: heroic and its offering armed; Hakkar: heroic
        // and at least one aspect, or the GM's `hardmode hakkar on`) and clears it when the attempt ends; the slot's
        // DONE with the latch set records the hard mode kill. Get: the latch (a boss's IsHardModePull() reads it: the
        // frame reads IsHardModePull() right after BossAI set IN_PROGRESS).
        DATA_PULL_ARMED_BASE    = 30,
        // Hakkar's aspects (ruling 9, section 7 #4 A): bit = Loa (LOA_HIREEK 0 .. LOA_BETHEKK 4), set when that loa's
        // priest died on a hard mode pull in this instance (its hard mode kill slot is DONE). Get: the mask in force
        // (the GM override when set, else the earned one). DATA_ASPECTS: its popcount. DATA_ASPECTS_EARNED: the earned
        // mask alone.
        DATA_ASPECT_MASK        = 40,
        DATA_ASPECTS            = 41,
        DATA_ASPECTS_EARNED     = 42,
        // Hakkar's ladder (rulings 12, 13; D10H): the aspect count his hard mode kill paid out, 0 until then. Set by
        // D10H in OnKill (before the slot's DONE); saved.
        DATA_HAKKAR_LADDER      = 43,
        // The summoned encounters (Df-16, Df-36). Get(DATA_EDGE_SUMMONED): the Edge's entry summoned in this instance
        // (0 never; saved: after a reload the instance summons it again at its home until it is DONE).
        // Get(DATA_GAHZ_SUMMONED): 1 once Gahz'ranka was summoned (saved, restored the same way).
        // Set(DATA_SUMMON, kSummonEdge | kSummonGahzranka [| kSummonByGm]): the one summon path (D7's lure, D8's
        // brazier, `.dbtest zg summon`): refused when the slot is DONE or IN_PROGRESS or the body stands; Get: the last
        // answer (SummonVerdict).
        DATA_EDGE_SUMMONED      = 50,
        DATA_GAHZ_SUMMONED      = 51,
        DATA_SUMMON             = 52,
        // Get: kWave2Bound (DC and `.dbtest zg wave`).
        DATA_WAVE_2_BOUND       = 60,

        // GM test commands (`.dbtest zg`; never sent by a boss)
        DATA_GM_HARD_MODE       = 90,   // Set((slot << 8) | on): a priest's offering, heroic only, never while that
                                        // priest fights or is DONE; slot 5 (Hakkar): the aspect override, all five
                                        // (on) or cleared (off)
        DATA_GM_ASPECTS         = 91,   // Set(n 0..5): the aspect override = the first n loa in drink order; Set(
                                        // kAspectsClear): back to the earned mask. Not saved
        DATA_GM_SLOT            = 92,   // Set((slot << 8) | state): a slot's state, past every guard
        DATA_GM_LAST_REFUSAL    = 93,   // Get: the last refused GM or altar change (AltarVerdict)

        // DC's test knobs (DC-ZG §4; DC mirrors these ids in its ZulGurubData.h): the `.dbtest zg health|count`
        // knobs through instance data, for a harness with no GM on the map. Not saved.
        DATA_TEST_HEALTH        = 94,   // Set(pct 1-100): RaidTest::ArmHealth on this map (100 clears); Get: the
                                        // armed pct, 0 none
        DATA_TEST_COUNT         = 95,   // Set(n 0-80): RaidTest::ArmCount (0 clears); Get: the armed count, 0 none
    };

    std::uint32_t constexpr kAspectsClear = 255;

    constexpr std::uint32_t OfferingData(std::uint32_t priestSlot)
    {
        return DATA_OFFERING_BASE + priestSlot;
    }

    constexpr std::uint32_t PullArmedData(std::uint32_t slot)
    {
        return DATA_PULL_ARMED_BASE + slot;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // GetGuidData keys. Slots 0-12 (ObjectData: a boss by its slot; the four Edge bodies share 9), the stock keys
    // NPC_ARLOKK and GO_GONG_OF_BETHEKK, the Vilebranch Speaker by his entry (the key stock Mandokir asks for: the
    // missing case, Df-18), the altars and the stock objects by their entries, the hard mode kill slots 13-18 (their
    // boss's guid).
    // ----------------------------------------------------------------------------------------------------------------

    // ----------------------------------------------------------------------------------------------------------------
    // Creatures
    // ----------------------------------------------------------------------------------------------------------------
    enum ZulGurubCreatures : std::uint32_t
    {
        NPC_JEKLIK                  = 14517,    // boss_jeklik_rework (D1, wave 1)
        NPC_VENOXIS                 = 14507,    // boss_venoxis_rework (D2, wave 1)
        NPC_MARLI                   = 14510,    // boss_marli_rework (D3, wave 1)
        NPC_THEKAL                  = 14509,    // boss_thekal_rework (D4, wave 1)
        NPC_ARLOKK                  = 14515,    // boss_arlokk_rework (D5, wave 1); summoned by the gong (no DB spawn)
        NPC_MANDOKIR                = 11382,    // boss_mandokir_rework (D6, wave 2)
        NPC_GAHZRANKA               = 15114,    // boss_gahzranka_rework (D7, wave 2); summoned (no DB spawn)
        NPC_GRILEK                  = 15082,    // the Edge of Madness (D8, wave 2): four bodies, summoned
        NPC_HAZZARAH                = 15083,
        NPC_RENATAKI                = 15084,
        NPC_WUSHOOLAY               = 15085,
        NPC_JINDO                   = 11380,    // boss_jindo_rework (D9, wave 2)
        NPC_HAKKAR                  = 14834,    // boss_hakkar_rework (D10, wave 2)
        NPC_ZEALOT_LORKHAN          = 11347,    // Thekal's zealots (stock AIs until D4 replaces them)
        NPC_ZEALOT_ZATH             = 11348,
        NPC_OHGAN                   = 14988,    // Mandokir's raptor (summoned)
        NPC_VILEBRANCH_SPEAKER      = 11391,    // Mandokir's gate (Df-18)
        NPC_CHAINED_SPIRIT          = 15117,
        NPC_SPAWN_OF_MARLI          = 15041,
        NPC_ZULIAN_PROWLER          = 15101,
        NPC_PANTHER_TRIGGER         = 15091,
        NPC_SHADE_OF_JINDO          = 14986,
        NPC_SACRIFICED_TROLL        = 14826,
        NPC_NIGHTMARE_ILLUSION      = 15163,
        NPC_BRAIN_WASH_TOTEM        = 15112,
        NPC_POWERFUL_HEALING_WARD   = 14987,
        NPC_SON_OF_HAKKAR           = 11357,
        NPC_GURUBASHI_BAT_RIDER     = 14750,
        NPC_ZG_TRIGGER              = 14758,
        NPC_GURUBASHI_AXE_THROWER   = 11350,    // guid 51582 moves 15 yd west of Thekal's altar (Df-10, the S0 rev)
    };

    // The build's creature block (ids.yaml `zul_gurub` 301400-301519): one range per boss WP (the hard mode WP takes
    // the top of its boss's range), the framework stalkers last. A WP declares its units inside its range only.
    struct IdRange
    {
        std::uint32_t first;
        std::uint32_t last;

        constexpr bool Contains(std::uint32_t id) const { return id >= first && id <= last; }
    };

    inline constexpr IdRange kCreaturesJeklik{ 301400, 301409 };       // D1, D1H
    inline constexpr IdRange kCreaturesVenoxis{ 301410, 301419 };      // D2, D2H
    inline constexpr IdRange kCreaturesMarli{ 301420, 301434 };        // D3, D3H
    inline constexpr IdRange kCreaturesThekal{ 301435, 301444 };       // D4, D4H
    inline constexpr IdRange kCreaturesArlokk{ 301445, 301456 };       // D5, D5H
    inline constexpr IdRange kCreaturesMandokir{ 301457, 301466 };     // D6
    inline constexpr IdRange kCreaturesGahzranka{ 301467, 301472 };    // D7
    inline constexpr IdRange kCreaturesEdge{ 301473, 301480 };         // D8
    inline constexpr IdRange kCreaturesJindo{ 301481, 301490 };        // D9
    inline constexpr IdRange kCreaturesHakkar{ 301491, 301509 };       // D10, D10H
    inline constexpr IdRange kCreaturesFramework{ 301510, 301519 };    // S0 / the orchestrator (stalkers)

    // ----------------------------------------------------------------------------------------------------------------
    // Gameobjects (stock and the build's block 301420-301469)
    // ----------------------------------------------------------------------------------------------------------------
    enum ZulGurubGameObjects : std::uint32_t
    {
        GO_FORCEFIELD               = 180497,   // Arlokk's door (stock DoorData, DOOR_TYPE_ROOM on slot 3)
        GO_GONG_OF_BETHEKK          = 180526,   // go_gong_of_bethekk (stock; D5 replaces it)
        GO_GONG_GALLERY             = 180386,   // the second stock gong on the gallery (scenery, section 7 #18 A)
        GO_BRAZIER_OF_MADNESS       = 180327,   // go_brazier_of_madness (stock; D8 replaces it); a permanent spawn
                                                // from the S0 rev (Df-16)
        GO_TABLET_OF_MADNESS        = 180368,
        GO_SPIDER_EGG               = 179985,
        GO_MUDSKUNK_LURE            = 180346,
        GO_MUDDY_CHURNING_WATERS    = 180369,
        GO_ALTAR_HIREEK             = 301420,   // the five altars (S0: go_zg_altar, the S0 rev)
        GO_ALTAR_HETHISS            = 301421,
        GO_ALTAR_SHADRA             = 301422,
        GO_ALTAR_SHIRVALLAH         = 301423,
        GO_ALTAR_BETHEKK            = 301424,
        GO_GONG_FLOOR               = 301425,   // D5: the plaza floor gong (section 7 #18 A); template in D5's rev
        GO_HAKKAR_LADDER_CHEST      = 301426,   // D10H: the ladder chest (section 7 #7 A); template in D10H's rev with
                                                // KT-R's contract (data1 0, data3 1, data15 1, a stock lock)
    };
    inline constexpr IdRange kGameObjectsSpare{ 301427, 301469 };      // ask the orchestrator

    // ----------------------------------------------------------------------------------------------------------------
    // Spells: the zul_gurub reservation 215400-216399 (ids.yaml), one slice per WP (section 3.3, section 4).
    // ----------------------------------------------------------------------------------------------------------------
    inline constexpr IdRange kSpellsJeklik{ 215400, 215469 };          // D1
    inline constexpr IdRange kSpellsJeklikHardMode{ 215470, 215499 };  // D1H
    inline constexpr IdRange kSpellsVenoxis{ 215500, 215569 };         // D2
    inline constexpr IdRange kSpellsVenoxisHardMode{ 215570, 215599 }; // D2H
    inline constexpr IdRange kSpellsMarli{ 215600, 215669 };           // D3
    inline constexpr IdRange kSpellsMarliHardMode{ 215670, 215699 };   // D3H
    inline constexpr IdRange kSpellsThekal{ 215700, 215769 };          // D4
    inline constexpr IdRange kSpellsThekalHardMode{ 215770, 215799 };  // D4H
    inline constexpr IdRange kSpellsArlokk{ 215800, 215869 };          // D5
    inline constexpr IdRange kSpellsArlokkHardMode{ 215870, 215899 };  // D5H
    inline constexpr IdRange kSpellsMandokir{ 215900, 215969 };        // D6
    inline constexpr IdRange kSpellsGahzranka{ 215970, 216039 };       // D7
    inline constexpr IdRange kSpellsEdge{ 216040, 216119 };            // D8 (216040: the encounter credit)
    inline constexpr IdRange kSpellsJindo{ 216120, 216189 };           // D9
    inline constexpr IdRange kSpellsHakkar{ 216190, 216259 };          // D10
    inline constexpr IdRange kSpellsHakkarHardMode{ 216260, 216329 };  // D10H
    inline constexpr IdRange kSpellsFramework{ 216330, 216369 };       // S0: the altars, the offering, the framework
    inline constexpr IdRange kSpellsSpare{ 216370, 216399 };

    // The framework slice (S0, apps/dbc-tools/source/npcs/zul_gurub/instance.py).
    std::uint32_t constexpr SPELL_BLOOD_OFFERING = 216330;     // the altar's offering: 500 shadow on the offerer,
                                                               // SV 2376; spell_zg_blood_offering never lets it kill
    std::uint32_t constexpr SPELL_INTOXICATING_VENOM = 216331; // the Razzashi Venombrood's venom (trash, user
                                                               // 2026-12-06): fully drunk while the 1 minute aura holds
    // Df-17: the Edge of Madness credits by spell (DungeonEncounter 788 / 1129 repointed by DT-RH). D8 declares it
    // (a server-side DUMMY, the first id of its slice); the instance reports it when slot 9 goes DONE.
    std::uint32_t constexpr SPELL_EDGE_CREDIT = 216040;
    // Ruling 9: the stock Hakkar Power stacks (a priest alive empowers him) are retired: the S0 rev disables both
    // spells for creatures (`disables`), and the rework instance never casts Power Down on a priest's death.
    std::uint32_t constexpr SPELL_STOCK_HAKKAR_POWER = 24692;
    std::uint32_t constexpr SPELL_STOCK_HAKKAR_POWER_DOWN = 24693;

    // Godslayer (ruling 12, Df-21; DT-T: CharTitles id 178, bit 143, "Godslayer %s"): ZulGurubKit::GrantGodslayer.
    std::uint32_t constexpr kGodslayerTitleId = 178;

    // The altar's gossip (the S0 rev): one menu for the five altars, option 0 "Offer your blood." (a confirmation box)
    // and option 1 "Clean the altar."; the script sends the altar's own text.
    std::uint32_t constexpr kAltarGossipMenu = 5300030;
    std::uint32_t constexpr kAltarOptionOffer = 0;
    std::uint32_t constexpr kAltarOptionClean = 1;
    std::uint32_t constexpr kAltarTextFirst = 900040;           // + Loa: the loa's altar at rest (900040-900044)
    std::uint32_t constexpr kAltarTextNoAnswer = 900045;        // normal difficulty: "the loa does not answer"
    std::uint32_t constexpr kAltarTextArmed = 900046;           // an offering lies on the altar
    std::uint32_t constexpr kAltarTextSilent = 900047;          // the loa's priest is dead
    // The offering's sound (VR "Altars": SoundEntries 7594 DemonicSacrifice), played by the altar for those near.
    std::uint32_t constexpr kOfferingSound = 7594;
    std::uint32_t constexpr kOfferingDamage = 500;              // ruling 37: flavor; never lethal
    std::uint32_t constexpr kAltarPollMs = 1000;                // the altar's lit look follows the flag each second

    // ----------------------------------------------------------------------------------------------------------------
    // Points
    // ----------------------------------------------------------------------------------------------------------------
    struct Point3
    {
        float x = 0.f;
        float y = 0.f;
        float z = 0.f;
        float o = 0.f;
    };

    inline constexpr Point3 kEntrance{ -11916.1f, -1230.53f, 92.5334f, 4.71867f };          // [DB] areatrigger 3928
    // Bosses' spawns or homes [DB] and the build's fight spots (section 3.8).
    inline constexpr Point3 kJeklikLedge{ -12291.9f, -1380.08f, 144.902f, 2.29f };          // [DB] her spawn
    inline constexpr Point3 kJeklikGroundSpot{ -12209.2f, -1462.2f, 130.8f, 0.f };          // section 7 #24 A
    inline constexpr Point3 kVenoxisSpawn{ -12029.8f, -1707.93f, 39.413f, 3.72f };          // [DB]
    inline constexpr Point3 kMarliSpawn{ -12326.5f, -1577.11f, 133.588f, 4.82f };           // [DB]
    inline constexpr Point3 kMarliEggField{ -12324.3f, -1629.1f, 131.0f, 0.f };             // section 7 #20 A
    inline constexpr Point3 kThekalSpawn{ -11700.8f, -1998.94f, 62.416f, 1.61f };           // [DB]
    inline constexpr Point3 kArlokkHome{ -11561.9f, -1627.868f, 41.299f, 0.f };             // [DB] stock home
    inline constexpr Point3 kArlokkSummon{ -11507.22f, -1628.06f, 41.383f, 3.14f };         // [DB] stock gong summon
    inline constexpr Point3 kGongOfBethekk{ -11569.2f, -1627.87f, 41.2767f, 0.008726f };    // [DB] GO guid 28667
    inline constexpr Point3 kMandokirLedge{ -12167.8f, -1927.25f, 153.73f, 3.77f };         // [DB] his spawn
    inline constexpr Point3 kMandokirFightSpot{ -12197.86f, -1949.392f, 130.2745f, 0.f };   // stock walk end
    inline constexpr Point3 kMandokirPlazaEntry{ -12228.f, -1824.f, 128.4f, 0.f };
    inline constexpr Point3 kGahzrankaStockSummon{ -11688.5f, -1723.74f, -5.78f, 0.f };     // stock lure (lakebed)
    inline constexpr Point3 kGahzrankaSurfaceSpot{ -11698.f, -1707.f, 10.46f, 3.14159f };    // D7: the water edge
    inline constexpr Point3 kPaglesPointe{ -11688.5f, -1737.74f, 8.40984f, 0.f };           // [DB] spell target
    inline constexpr Point3 kEdgeBrazier{ -11887.1f, -1889.8f, 63.5037f, 0.855211f };       // [DB] GO guid 28704
    inline constexpr Point3 kEdgeStockSummon{ -11901.229f, -1906.366f, 65.358f, 0.942f };   // stock; D8 may move it
    inline constexpr Point3 kJindoSpawn{ -11515.8f, -1275.48f, 79.662f, 3.16f };            // [DB]
    inline constexpr Point3 kJindoPit{ -11583.3f, -1251.7f, 77.6f, 0.f };
    inline constexpr Point3 kHakkarSpawn{ -11787.4f, -1649.34f, 54.102f, 4.76f };           // [DB]

    // The summon path's units (Df-16, Df-36): Gahz'ranka at the bank's water edge (D7's GahzrankaLogic.h
    // kSurfaceSpot; the stock lure spot lies 9 yd under the lakebed); the Edge's first body (Gri'lek) at the stock
    // brazier summon spot (D8 kept both: one body with UpdateEntry on normal, four on heroic: section 3.7.8).
    std::uint32_t constexpr kEdgeSummonEntry = NPC_GRILEK;
    inline constexpr Point3 kEdgeSummonSpot = kEdgeStockSummon;
    inline constexpr Point3 kGahzrankaSummonSpot = kGahzrankaSurfaceSpot;

    // ----------------------------------------------------------------------------------------------------------------
    // The loa, the priests and their altars (rulings 9, 34, 37, 139; Df-8 to Df-11; NAVMESH "Altar spots")
    // ----------------------------------------------------------------------------------------------------------------
    // The drink order of Hakkar's hard mode (SPEC "Hard mode": Hir'eek, Hethiss, Shadra, Shirvallah, Bethekk): the
    // aspect mask's bit order.
    enum Loa : std::uint32_t
    {
        LOA_HIREEK      = 0,    // Jeklik, the bat
        LOA_HETHISS     = 1,    // Venoxis, the snake
        LOA_SHADRA      = 2,    // Mar'li, the spider
        LOA_SHIRVALLAH  = 3,    // Thekal, the tiger
        LOA_BETHEKK     = 4,    // Arlokk, the panther
    };
    std::uint32_t constexpr kLoaCount = 5;
    std::uint32_t constexpr kAspectMaskAll = (1u << kLoaCount) - 1;

    struct Priest
    {
        std::uint32_t slot;         // the priest's boss slot
        Loa loa;
        char const* loaName;
        char const* key;            // kBossKeys[slot]
        std::uint32_t entry;
        std::uint32_t altar;        // the altar's gameobject entry
        std::uint32_t altarGuid;    // its spawn guid (the S0 rev)
        Point3 altarSpot;           // NAVMESH "Altar spots", three moved by .gps in game; o faces the fight floor
    };

    // In loa (drink) order.
    inline std::array<Priest, kLoaCount> constexpr kPriests{ {
        { DATA_JEKLIK, LOA_HIREEK, "Hir'eek", "jeklik", NPC_JEKLIK, GO_ALTAR_HIREEK, 3014200,
          { -12183.2f, -1494.8f, 132.0f, 2.25f } },         // the plateau's south-east rim, 152 yd from her ledge
        { DATA_VENOXIS, LOA_HETHISS, "Hethiss", "venoxis", NPC_VENOXIS, GO_ALTAR_HETHISS, 3014210,
          { -12028.85f, -1666.35f, 33.98f, 4.84f } },       // the shelf's floor (moved in game 2026-12-06)
        { DATA_MARLI, LOA_SHADRA, "Shadra", "marli", NPC_MARLI, GO_ALTAR_SHADRA, 3014220,
          { -12260.8f, -1687.2f, 130.9f, 2.08f } },         // the terrace's south-east corner (the egg sits 1.5 yd up)
        { DATA_THEKAL, LOA_SHIRVALLAH, "Shirvallah", "thekal", NPC_THEKAL, GO_ALTAR_SHIRVALLAH, 3014230,
          { -11697.25f, -1944.48f, 56.42f, 5.24f } },       // in the corridor (moved in game 2026-12-06)
        { DATA_ARLOKK, LOA_BETHEKK, "Bethekk", "arlokk", NPC_ARLOKK, GO_ALTAR_BETHEKK, 3014240,
          { -11492.87f, -1600.28f, 41.30f, 3.50f } },       // the nook's corner by the door (moved 2026-12-06)
    } };

    // The priest of a boss slot / loa / altar entry (nullptr when none).
    constexpr Priest const* PriestOfSlot(std::uint32_t slot)
    {
        for (Priest const& p : kPriests)
            if (p.slot == slot)
                return &p;
        return nullptr;
    }

    constexpr Priest const* PriestOfAltar(std::uint32_t altarEntry)
    {
        for (Priest const& p : kPriests)
            if (p.altar == altarEntry)
                return &p;
        return nullptr;
    }

    constexpr std::uint32_t LoaBit(Loa loa)
    {
        return 1u << std::uint32_t(loa);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The altar's rules (Df-8, Df-9; the Gnomeregan console's verdict shape)
    // ----------------------------------------------------------------------------------------------------------------
    enum AltarVerdict : std::uint32_t
    {
        ALTAR_ACCEPTED          = 0,
        ALTAR_BOT               = 1,    // bots never use an altar (Df-9): no menu, no line
        ALTAR_NOT_HEROIC        = 2,    // normal: the loa does not answer (Df-8)
        ALTAR_PRIEST_DEAD       = 3,    // the priest's slot is DONE: the altar is silent
        ALTAR_PRIEST_FIGHTING   = 4,    // the priest's slot is IN_PROGRESS: the pull already read the altar
        ALTAR_IN_COMBAT         = 5,    // the user is in combat
        ALTAR_ALREADY           = 6,    // an offer on an armed altar, a clean on a clean one
        ALTAR_NO_ALTAR          = 7,    // no priest for this altar or slot (a GM typo, a wrong entry)
    };

    // The altar's answer to `player` wanting `arm` (true: offer, false: clean). `priestSlot` is the priest's boss state
    // (DungeonKit::State); `armed` the offering now. The instance repeats the slot and heroic checks on the Set.
    constexpr AltarVerdict AltarCheck(bool heroic, bool isBot, bool inCombat, std::uint32_t priestSlot, bool armed,
        bool arm)
    {
        if (isBot)
            return ALTAR_BOT;
        if (!heroic)
            return ALTAR_NOT_HEROIC;
        if (priestSlot == DungeonKit::State::Done)
            return ALTAR_PRIEST_DEAD;
        if (priestSlot == DungeonKit::State::InProgress)
            return ALTAR_PRIEST_FIGHTING;
        if (inCombat)
            return ALTAR_IN_COMBAT;
        if (armed == arm)
            return ALTAR_ALREADY;
        return ALTAR_ACCEPTED;
    }

    // The instance's own check on SetData(OfferingData(slot), v): heroic, and the priest neither fighting nor dead.
    constexpr bool OfferingChangeAllowed(bool heroic, std::uint32_t priestSlot)
    {
        return heroic && priestSlot != DungeonKit::State::InProgress && priestSlot != DungeonKit::State::Done;
    }

    // The refusal line a player reads (a notification; ALTAR_BOT and ALTAR_ACCEPTED have none).
    constexpr char const* AltarRefusalText(AltarVerdict v)
    {
        switch (v)
        {
            case ALTAR_NOT_HEROIC:
                return "The loa does not answer.";
            case ALTAR_PRIEST_DEAD:
                return "The priest is dead. The altar is silent.";
            case ALTAR_PRIEST_FIGHTING:
                return "The priest is already fighting. The loa will not listen now.";
            case ALTAR_IN_COMBAT:
                return "You cannot do that while in combat.";
            case ALTAR_ALREADY:
                return "The altar is already as you would have it.";
            case ALTAR_NO_ALTAR:
                return "This altar has no priest.";
            default:
                return "";
        }
    }

    // The altar's text: normal, the priest dead, armed, or the loa's own text at rest.
    constexpr std::uint32_t AltarTextFor(Priest const& p, bool heroic, std::uint32_t priestSlot, bool armed)
    {
        if (!heroic)
            return kAltarTextNoAnswer;
        if (priestSlot == DungeonKit::State::Done)
            return kAltarTextSilent;
        if (armed)
            return kAltarTextArmed;
        return kAltarTextFirst + std::uint32_t(p.loa);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Hard mode pulls, kills and the aspects (rulings 9, 12, 13, 37; section 7 #4 A; rule 32)
    // ----------------------------------------------------------------------------------------------------------------
    // The aspects a set of boss states earned: the loa of every priest whose hard mode kill slot is DONE.
    inline std::uint32_t EarnedAspectMask(std::array<std::uint32_t, kBossCount> const& states)
    {
        std::uint32_t mask = 0;
        for (Priest const& p : kPriests)
            if (states[HardModeKillSlot(p.slot)] == DungeonKit::State::Done)
                mask |= LoaBit(p.loa);
        return mask;
    }

    constexpr std::uint32_t AspectCount(std::uint32_t mask)
    {
        std::uint32_t n = 0;
        for (std::uint32_t i = 0; i < kLoaCount; ++i)
            n += (mask >> i) & 1u;
        return n;
    }

    // The first `n` loa in drink order (the GM override `aspects <n>`), n capped at five.
    constexpr std::uint32_t FirstAspects(std::uint32_t n)
    {
        return n >= kLoaCount ? kAspectMaskAll : (1u << n) - 1;
    }

    // The mask in force: the GM override when set, else the earned one.
    constexpr std::uint32_t AspectMaskInForce(std::uint32_t earned, std::optional<std::uint32_t> override)
    {
        return override ? (*override & kAspectMaskAll) : (earned & kAspectMaskAll);
    }

    // The pull's verdict when `slot` goes IN_PROGRESS (rule 32, Df-8): a priest's pull is a hard mode pull on heroic
    // with its offering armed; Hakkar's on heroic with at least one aspect (ruling 9: zero to five aspects; zero is the
    // heroic). Every other boss: never.
    constexpr bool PullArmed(std::uint32_t slot, bool heroic, bool offering, std::uint32_t aspectMask)
    {
        if (!heroic)
            return false;
        if (IsPriestSlot(slot))
            return offering;
        if (slot == DATA_HAKKAR)
            return (aspectMask & kAspectMaskAll) != 0;
        return false;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The summoned encounters (Df-16, Df-36)
    // ----------------------------------------------------------------------------------------------------------------
    std::uint32_t constexpr kSummonEdge = 1;
    std::uint32_t constexpr kSummonGahzranka = 2;
    std::uint32_t constexpr kSummonByGm = 0x100;     // `.dbtest zg summon`: logged as a test, otherwise the same

    enum SummonVerdict : std::uint32_t
    {
        SUMMON_DONE_NOW         = 0,    // summoned
        SUMMON_NONE             = 1,    // no answer yet
        SUMMON_UNKNOWN          = 2,    // not kSummonEdge / kSummonGahzranka
        SUMMON_SLOT_DONE        = 3,    // the encounter is DONE in this instance
        SUMMON_SLOT_FIGHTING    = 4,    // the encounter is IN_PROGRESS
        SUMMON_STANDS           = 5,    // its body already stands (alive): waiting at its home (Df-16)
        SUMMON_FAILED           = 6,    // the engine refused the summon (see the log)
    };

    constexpr SummonVerdict SummonCheck(std::uint32_t what, std::uint32_t slotState, bool bodyStands)
    {
        if (what != kSummonEdge && what != kSummonGahzranka)
            return SUMMON_UNKNOWN;
        if (slotState == DungeonKit::State::Done)
            return SUMMON_SLOT_DONE;
        if (slotState == DungeonKit::State::InProgress)
            return SUMMON_SLOT_FIGHTING;
        if (bodyStands)
            return SUMMON_STANDS;
        return SUMMON_DONE_NOW;
    }

    // After a reload (or the body despawned with the encounter not DONE): the instance stands it again at its home.
    constexpr bool SummonRestoreDue(bool summonedBefore, std::uint32_t slotState, bool bodyInMap)
    {
        return summonedBefore && slotState != DungeonKit::State::Done && !bodyInMap;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Instance rules (pure; the instance calls them, zul_gurub_test.cpp pins them)
    // ----------------------------------------------------------------------------------------------------------------

    // A slot no Load and no boss AI wrote is still TO_BE_DECIDED at the first Update (the BRS R-1-KIT K-m1 lesson).
    constexpr std::uint32_t SettledSlotState(std::uint32_t state)
    {
        return state == DungeonKit::State::ToBeDecided ? std::uint32_t(DungeonKit::State::NotStarted) : state;
    }

    // An attempt ended: IN_PROGRESS went back to NOT_STARTED or FAIL (a wipe or an evade).
    constexpr bool AttemptEnded(std::uint32_t before, std::uint32_t after)
    {
        return before == DungeonKit::State::InProgress
            && (after == DungeonKit::State::NotStarted || after == DungeonKit::State::Fail);
    }

    // The stock lure's GetData(DATA_GAHZRANKA): Gahz'ranka stands (a guid stored) or is DONE.
    constexpr std::uint32_t StockGahzrankaData(bool guidStored, std::uint32_t slotState)
    {
        return (guidStored || slotState == DungeonKit::State::Done) ? 1 : 0;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The instance save string: header "ZR1" (neither a prefix of the stock "ZG" nor prefixed by it: the Stratholme
    // "SR" lesson), the 19 boss states, then the extras below. The stock save (instance_zulgurub.cpp: SetHeaders("ZG"),
    // 13 boss states, no data: "Z G s0 .. s12") reads into slots 0-12 with no offering, no aspect and no summon; the
    // completed-encounter mask (set before Load, from the DBC bits) is OR-ed into the encounter slots. Not saved: the
    // pull latches (an IN_PROGRESS slot loads NOT_STARTED), the GM aspect override, the last refusal.
    // ----------------------------------------------------------------------------------------------------------------
    char constexpr kSaveHeader[] = "ZR1";
    char constexpr kStockSaveHeader[] = "ZG";

    enum SaveExtra : std::size_t
    {
        EXTRA_OFFERINGS         = 0,    // bit = Loa: the armed offerings
        EXTRA_HAKKAR_LADDER     = 1,    // DATA_HAKKAR_LADDER
        EXTRA_EDGE_SUMMONED     = 2,    // DATA_EDGE_SUMMONED (the entry, 0 never)
        EXTRA_GAHZ_SUMMONED     = 3,    // DATA_GAHZ_SUMMONED
    };
    std::size_t constexpr kSaveExtraCount = 4;

    struct ZgSave
    {
        std::array<std::uint32_t, kBossCount> states{};
        std::uint32_t offerings = 0;        // bit = Loa
        std::uint32_t hakkarLadder = 0;
        std::uint32_t edgeSummoned = 0;     // the Edge body's entry
        std::uint32_t gahzSummoned = 0;
    };

    constexpr bool IsEdgeEntry(std::uint32_t entry)
    {
        return entry == NPC_GRILEK || entry == NPC_HAZZARAH || entry == NPC_RENATAKI || entry == NPC_WUSHOOLAY;
    }

    inline std::string FormatZgSave(ZgSave const& s)
    {
        std::vector<std::uint32_t> const states(s.states.begin(), s.states.end());
        std::vector<std::uint32_t> extras(kSaveExtraCount, 0);
        extras[EXTRA_OFFERINGS] = s.offerings;
        extras[EXTRA_HAKKAR_LADDER] = s.hakkarLadder;
        extras[EXTRA_EDGE_SUMMONED] = s.edgeSummoned;
        extras[EXTRA_GAHZ_SUMMONED] = s.gahzSummoned;
        return DungeonKit::FormatStates(kSaveHeader, states, extras);
    }

    // The encounter slots a completed-encounter mask records (DONE), OR-ed into `states`.
    inline void ApplyEncounterMask(std::uint32_t mask, std::array<std::uint32_t, kBossCount>& states)
    {
        for (std::uint32_t slot = 0; slot < kEncounterCount; ++slot)
            if (mask & (1u << kEncounterBit[slot]))
                states[slot] = DungeonKit::State::Done;
    }

    // An offering never outlives its priest; a hard mode kill needs its boss DONE; the ladder is 0-5; a summon flag
    // names an Edge entry (or 0) and Gahz'ranka's is 0 / 1.
    inline void SanitizeZgSave(ZgSave& s)
    {
        s.offerings &= kAspectMaskAll;
        for (Priest const& p : kPriests)
            if (s.states[p.slot] == DungeonKit::State::Done)
                s.offerings &= ~LoaBit(p.loa);
        for (std::uint32_t slot = kHardModeSlotBase; slot < kBossCount; ++slot)
            if (s.states[HardModeBoss(slot)] != DungeonKit::State::Done)
                s.states[slot] = DungeonKit::State::NotStarted;
        if (s.hakkarLadder > kLoaCount)
            s.hakkarLadder = kLoaCount;
        if (!IsEdgeEntry(s.edgeSummoned))
            s.edgeSummoned = 0;
        s.gahzSummoned = s.gahzSummoned ? 1 : 0;
    }

    // The stock save: "Z G" and 13 boss states (fewer read as NOT_STARTED). False on anything else.
    inline bool ReadStockSave(std::string const& in, std::array<std::uint32_t, kBossCount>& states)
    {
        std::vector<std::uint32_t> fields;
        if (!DungeonKit::ReadSaveFields(in, kStockSaveHeader, 0, kStockBossCount, fields))
            return false;
        states.fill(DungeonKit::State::NotStarted);
        for (std::size_t i = 0; i < fields.size() && i < kStockBossCount; ++i)
            states[i] = DungeonKit::SanitizeLoadedState(fields[i]);
        return true;
    }

    // Reads this script's "Z R 1" string, or the stock "Z G"; `encounterMask` is the instance's completed-encounter
    // mask (OR-ed into a stock save's slots: an "Z R 1" save carries its own states). False on anything else (ignored).
    inline bool ParseZgSave(std::string const& in, ZgSave& out, std::uint32_t encounterMask = 0)
    {
        out = ZgSave{};
        DungeonKit::StateSave raw;
        bool stock = false;
        DungeonKit::LegacySaveReader const legacy = [&stock, encounterMask](std::string const& s,
            DungeonKit::StateSave& o)
        {
            std::array<std::uint32_t, kBossCount> states{};
            if (!ReadStockSave(s, states))
                return false;
            ApplyEncounterMask(encounterMask, states);
            o.states.assign(states.begin(), states.end());
            stock = true;
            return true;
        };
        if (!DungeonKit::ParseStates(in, kSaveHeader, kBossCount, kSaveExtraCount, raw, legacy))
            return false;
        for (std::size_t i = 0; i < kBossCount; ++i)
            out.states[i] = raw.states[i];
        if (!stock)
        {
            out.offerings = raw.extras[EXTRA_OFFERINGS];
            out.hakkarLadder = raw.extras[EXTRA_HAKKAR_LADDER];
            out.edgeSummoned = raw.extras[EXTRA_EDGE_SUMMONED];
            out.gahzSummoned = raw.extras[EXTRA_GAHZ_SUMMONED];
        }
        SanitizeZgSave(out);
        return true;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // `.dbtest zg go <place>` (and DC's staging): the entrance, each boss's spot and each altar.
    // ----------------------------------------------------------------------------------------------------------------
    struct Place
    {
        char const* name;
        Point3 at;
    };

    inline std::array<Place, 16> constexpr kPlaces{ {
        { "entrance", kEntrance },
        { "jeklik", kJeklikGroundSpot },
        { "venoxis", { -12003.0f, -1724.0f, 39.8f, 2.6f } },        // the shelf's tongue, 31 yd north-east of him
        { "marli", { -12304.8f, -1662.8f, 131.3f, 1.3f } },        // the best disc south of her (section 7 #20 A)
        { "arlokk", { -11540.f, -1627.9f, 41.5f, 3.14f } },        // the plaza, 22 yd north of her home
        { "thekal", { -11722.f, -1955.f, 60.0f, 0.f } },           // D4's corridor mouth, off tiger 49312 (DC-12)
        { "hakkar", { -11787.2f, -1666.8f, 53.2f, 1.57f } },        // the deck's best disc
        { "mandokir", kMandokirFightSpot },
        { "jindo", { -11530.f, -1275.5f, 79.1f, 0.f } },            // 14 yd south of him
        { "gahzranka", { -11740.f, -1690.f, 22.0f, 3.14159f } },  // the north bank, his arena (DC GAHZ_BANK)
        { "edge", kEdgeBrazier },
        { "altar-hireek", kPriests[0].altarSpot },
        { "altar-hethiss", kPriests[1].altarSpot },
        { "altar-shadra", kPriests[2].altarSpot },
        { "altar-shirvallah", kPriests[3].altarSpot },
        { "altar-bethekk", kPriests[4].altarSpot },
    } };

    // The encounter slot of a boss key ("jeklik", "gahz" and "gahzranka" both), kEncounterCount when none.
    inline std::uint32_t SlotOfKey(std::string_view key)
    {
        if (key == "gahz")
            return DATA_GAHZRANKA;
        for (std::uint32_t slot = 0; slot < kEncounterCount; ++slot)
            if (key == kBossKeys[slot])
                return slot;
        return kEncounterCount;
    }
}

#endif
