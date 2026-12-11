/*
 * mod-dungeon-bosses, Wailing Caverns (map 43): the shared ids, boss slots, sections, data ids and the instance's pure
 * rules (the stock data ids kept as aliases, the reworked Naralex awakening's state machine, the Fragments of
 * Nightmare, the hard mode's arm, verdict and loot bit, the rare's saved roll, the dream look, the ledge helper's
 * boxes), measured points, rooms, health and the "WCR" save string of the Wailing Caverns build
 * (.agents/plans/wailing-caverns-build/wailing-caverns-build.HANDOFF.md sections 3.1 to 3.3, 3.6 to 3.8, 7 and the
 * user's rulings in section 10; build spec docs/dungeons/wailing-caverns-rework.md, "S", whose later rulings win).
 *
 * Pure: no engine headers (only the shared kit's pure DungeonKit*.h), so every <Boss>Logic.h and its host test can
 * include it. Engine glue: WailingCavernsKit.h; the lords' dream and Fragment contract FangLordDream.h; the awakening
 * contract NaralexAwakening.h; Mutanus's hard mode hooks MutanusFight.h; the shared kit (src/Kit/) under all of it.
 *
 * Ownership: this file belongs to WP-S0 until it reports, then to the orchestrator. A boss WP keeps its spell ids
 * (inside its slice below), its script-local enums and its tuning (`namespace Tune`) in its own <Boss>Logic.h, and asks
 * for a change here in its report ("Shared-file request"). The gear stage's files (wailing_caverns_items.cpp,
 * wailing_caverns_hard_mode_items.cpp and their Logic headers) are not this build's.
 *
 * Mirrored stock code (AGENTS.md credit rule): none copied. The stock instance
 * (src/server/scripts/Kalimdor/WailingCaverns/instance_wailing_caverns.cpp, untouched) is replaced at load; its two
 * side effects (Serpentis's line at Cobrahn's death, the Disciple's line at the fourth lord's) and its five data ids
 * are re-implemented here from FACTS-STOCK 1 and 2.8, and its GetData(4) bug is fixed.
 *
 * Frame: +x is north, +y is west (WoW's own); bearing 0 is +x, 90 is +y. DB positions are exact ([DB]); every other
 * point and room is [navmesh estimate] (NAVMESH-REPORT) or [derived] (computed here from those).
 */

#ifndef MOD_DUNGEON_BOSSES_WAILING_CAVERNS_REWORK_H
#define MOD_DUNGEON_BOSSES_WAILING_CAVERNS_REWORK_H

#include "DungeonKitArena.h"
#include "DungeonKitMath.h"
#include "DungeonKitState.h"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace WailingCavernsRework
{
    using DungeonKit::Arena;
    using DungeonKit::ArenaRegion;
    using DungeonKit::NH;
    using DungeonKit::Vec2;
    namespace State = DungeonKit::State;

    std::uint32_t constexpr kMapWailingCaverns = 43;
    // The stock instance name (section 3.1): modules load after the core scripts, and a database-bound script
    // registered later under the same name replaces the earlier one, so instance_template 43 is untouched.
    char constexpr kInstanceScriptName[] = "instance_wailing_caverns";
    // `.dbtest wailing <key> <subcommand>`: the kit shell's command name, nested under the shared `.dbtest` root.
    char constexpr kTestCommand[] = "dbtest wailing";
    // DungeonKit::LogMechanic(kLogDungeon, "<boss>", "<mechanic>", ...) = "wailing-caverns-build <boss> <mechanic> ..."
    char constexpr kLogDungeon[] = "wailing-caverns-build";
    // The kit's job object script (portal, rod, thorns: any DungeonKit::ObjectJobs object of this dungeon).
    char constexpr kDwellObjectScript[] = "go_wc_dwell_object";

    // ----------------------------------------------------------------------------------------------------------------
    // Boss slots (InstanceScript::SetBossNumber(kBossCount)). Slots 0 to 7 are the DungeonEncounter bits (DC's roster
    // and the client's lockout list read that order, FS 4.1); 8 is the rare (no DBC row, the Stockade's Bruegal
    // shape); 9 is the hard mode kill (DONE inside Mutanus's DONE with the pull armed). The order is fixed: the save
    // string stores the states by position.
    // ----------------------------------------------------------------------------------------------------------------
    enum WailingCavernsBosses : std::uint32_t
    {
        BOSS_ANACONDRA      = 0,    // D1, encounter 585 (heroic 1156)
        BOSS_COBRAHN        = 1,    // D3, encounter 586: section 1's end (LFG 1, heroic 333)
        BOSS_KRESH          = 2,    // D2, encounter 587
        BOSS_PYTHAS         = 3,    // D4, encounter 588
        BOSS_SKUM           = 4,    // D5, encounter 589
        BOSS_SERPENTIS      = 5,    // D7, encounter 590
        BOSS_VERDAN         = 6,    // D8, encounter 591: section 2's end (LFG 332, heroic 334)
        BOSS_MUTANUS        = 7,    // D9, encounter 592: the full clear (no Finder entry ends on him)
        BOSS_FAERIE_DRAGON  = 8,    // D6, the 15% rare: no encounter row
        BOSS_WAKE_ALL       = 9,    // D9H: Wake Him All at Once, the hard mode kill
    };
    std::uint32_t constexpr kBossCount = 10;
    std::uint32_t constexpr kEncounterBossCount = 8;    // slots 0 to 7 carry DungeonEncounter bits 0 to 7

    inline std::array<char const*, kBossCount> constexpr kBossNames{ {
        "Lady Anacondra", "Lord Cobrahn", "Kresh", "Lord Pythas", "Skum", "Lord Serpentis", "Verdan the Everliving",
        "Mutanus the Devourer", "Deviate Faerie Dragon", "Wake Him All at Once (hard mode)",
    } };
    // The `.dbtest wailing` keys of the boss WPs, by slot (also the `go` names); the hard mode's own key last.
    inline std::array<char const*, kBossCount> constexpr kBossKeys{ {
        "anacondra", "cobrahn", "kresh", "pythas", "skum", "serpentis", "verdan", "mutanus", "dragon", "wakeall",
    } };

    // The DungeonEncounter rows by slot (FS 4.1): stock 585 to 592, heroic H's copies 1156 to 1163 paired by
    // (OrderIndex, Bit, ID).
    inline std::array<std::uint32_t, kEncounterBossCount> constexpr kEncounterNormal{ {
        585, 586, 587, 588, 589, 590, 591, 592 } };
    inline std::array<std::uint32_t, kEncounterBossCount> constexpr kEncounterHeroic{ {
        1156, 1157, 1158, 1159, 1160, 1161, 1162, 1163 } };

    // ----------------------------------------------------------------------------------------------------------------
    // Sections (section 1, rulings 1, 7, 24): two Finder sections and the full clear. Rule 76: nothing of one section
    // reads another's state except the instance's awakening and Fragment fields.
    // ----------------------------------------------------------------------------------------------------------------
    enum WailingCavernsSection : std::uint32_t
    {
        SECTION_NONE    = 0,
        SECTION_NORTH   = 1,    // The Pit of Fangs (LFG 1): Anacondra, Kresh, Cobrahn
        SECTION_SOUTH   = 2,    // The Winding Chasm (LFG 332): Pythas, Skum, the rare, Serpentis, Verdan
        SECTION_FULL    = 3,    // the full clear: Mutanus (and his hard mode kill)
    };
    inline std::array<char const*, 4> constexpr kSectionNames{ { "none", "north", "south", "full" } };

    inline std::array<std::uint32_t, kBossCount> constexpr kSlotSection{ {
        SECTION_NORTH, SECTION_NORTH, SECTION_NORTH, SECTION_SOUTH, SECTION_SOUTH, SECTION_SOUTH, SECTION_SOUTH,
        SECTION_FULL, SECTION_SOUTH, SECTION_FULL,
    } };

    constexpr std::uint32_t SectionOf(std::uint32_t slot)
    {
        return slot < kBossCount ? kSlotSection[slot] : std::uint32_t(SECTION_NONE);
    }

    struct Point3
    {
        float x = 0.f;
        float y = 0.f;
        float z = 0.f;
        float o = 0.f;

        constexpr Vec2 XY() const { return { x, y }; }
    };

    struct FinderSection
    {
        std::uint32_t number;
        char const* name;
        std::uint32_t lfgNormal;
        std::uint32_t lfgHeroic;
        Point3 start;
        std::uint32_t endSlot;
    };

    // Section 3.8: section 1 lands at the stock entrance (area trigger 228's target); section 2 at ruling 24's spot.
    inline std::array<FinderSection, 2> constexpr kFinderSections{ {
        { SECTION_NORTH, "The Pit of Fangs", 1, 333, { -163.49f, 132.9f, -73.66f, 5.83f }, BOSS_COBRAHN },
        { SECTION_SOUTH, "The Winding Chasm", 332, 334, { -118.1f, -73.1f, -68.1f, 4.94f }, BOSS_VERDAN },
    } };

    constexpr FinderSection const* SectionByNumber(std::uint32_t number)
    {
        for (FinderSection const& s : kFinderSections)
            if (s.number == number)
                return &s;
        return nullptr;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Creatures
    // ----------------------------------------------------------------------------------------------------------------
    enum WailingCavernsCreatures : std::uint32_t
    {
        // Stock units the rework scripts or reads
        NPC_ANACONDRA           = 3671,     // boss_lady_anacondra_rework (D1)
        NPC_COBRAHN             = 3669,     // boss_lord_cobrahn_rework (D3)
        NPC_KRESH               = 3653,     // boss_kresh_rework (D2; faction 7 stays, s10 #14 B)
        NPC_PYTHAS              = 3670,     // boss_lord_pythas_rework (D4)
        NPC_SKUM                = 3674,     // boss_skum_rework (D5)
        NPC_SERPENTIS           = 3673,     // boss_lord_serpentis_rework (D7)
        NPC_VERDAN              = 5775,     // boss_verdan_the_everliving_rework (D8)
        NPC_MUTANUS             = 3654,     // boss_mutanus_the_devourer_rework (D9; summoned by D9's scene)
        NPC_FAERIE_DRAGON       = 5912,     // boss_deviate_faerie_dragon_rework (D6; the saved roll)
        NPC_DISCIPLE            = 3678,     // npc_disciple_of_naralex_rework (D9; S0 flies him)
        NPC_NARALEX             = 3679,     // npc_naralex_rework (D9; S0 restores him after a restart)
        NPC_NIGHTMARE_ECTOPLASM = 5763,     // D9's add (stock entry reused, its SmartAI dropped by S0)
        NPC_DEVIATE_SHAMBLER    = 5761,     // stock trash (guid 45724 hidden by S0, s7 #24 A)

        // The build's own (section 3.3; ids.yaml reservation `wailing_caverns`, creature 301750-301869)
        NPC_DREAM_PORTAL_ANCHOR = 301750,   // S0 / KT-WC: the bots' Soak anchor on a portal (DungeonKit::ObjectJobs)
        NPC_DREAM_STALKER       = 301751,   // S0 / KT-WC: a plain stalker in phase 2 (dream-only shapes' owner)
        NPC_BOTH_WORLDS_STALKER = 301752,   // S0 / KT-WC: a plain stalker in phase 3 (both-world shapes' owner)
        NPC_LEDGE_STALKER       = 301753,   // S0: reserved (the ledge helper needs none today)
        NPC_FRAGMENT            = 301754,   // S0 / KT-WC: the Fragment of Nightmare (heroic, phase 2, rule 79)
        NPC_TAMRA               = 301760,   // Q: Disciple Tamra (entrance, normal only)
        NPC_HALWEN              = 301761,   // Q: Disciple Halwen (south, normal only)
    };
    // 301755-301759: KT-WC's spare; 301762-301764 Q; 301765 on: the boss WPs' slices (section 3.3).

    enum WailingCavernsGameObjects : std::uint32_t
    {
        GO_DREAM_PORTAL         = 301540,   // S0: the lords' green Dream Portal (a kDwellObjectScript job object)
        GO_NIGHTMARE_PORTAL     = 301541,   // S0: Mutanus's red Nightmare Portal (the same, red)
    };
    // 301542-301544: S0 spare; 301545 on: the boss WPs' (section 3.3).
    // 301551-301553: D5 Skum (301551 the stalagmite, 301552 the falling piece, 301553 spare).

    // Phase masks (FF 1.1: every map 43 spawn is phase 1, so bit 2 is free). The dream is phase 2 (KT-WC's Dreaming
    // aura); a both-world unit or marker owner is phase 3.
    std::uint32_t constexpr kPhaseAwake = 1;
    std::uint32_t constexpr kPhaseDream = 2;
    std::uint32_t constexpr kPhaseBoth = kPhaseAwake | kPhaseDream;

    // ----------------------------------------------------------------------------------------------------------------
    // Id slices (section 3.3; ids.yaml reservation `wailing_caverns`). Each WP declares its spells in its own slice.
    // ----------------------------------------------------------------------------------------------------------------
    struct IdSlice
    {
        std::uint32_t first;
        std::uint32_t last;

        constexpr bool Contains(std::uint32_t id) const { return id >= first && id <= last; }
        constexpr std::uint32_t Size() const { return last - first + 1; }
    };

    IdSlice constexpr kSpellsReservation{ 219400, 219999 };
    IdSlice constexpr kSpellsShared{ 219400, 219439 };          // S0
    IdSlice constexpr kSpellsKit{ 219440, 219469 };             // KT-WC: Dreaming x3, portal use, wake, click job
    IdSlice constexpr kSpellsAnacondra{ 219470, 219519 };       // D1
    IdSlice constexpr kSpellsKresh{ 219520, 219559 };           // D2
    IdSlice constexpr kSpellsCobrahn{ 219560, 219619 };         // D3
    IdSlice constexpr kSpellsPythas{ 219620, 219669 };          // D4
    IdSlice constexpr kSpellsSkum{ 219670, 219709 };            // D5
    IdSlice constexpr kSpellsFaerieDragon{ 219710, 219729 };    // D6
    IdSlice constexpr kSpellsSerpentis{ 219730, 219789 };       // D7
    IdSlice constexpr kSpellsVerdan{ 219790, 219829 };          // D8
    IdSlice constexpr kSpellsMutanus{ 219830, 219889 };         // D9 (the awakening's scene included)
    IdSlice constexpr kSpellsWakeAll{ 219890, 219949 };         // D9H
    IdSlice constexpr kSpellsSpare{ 219950, 219999 };           // ask the orchestrator

    inline std::array<IdSlice, 13> constexpr kSpellSlices{ {
        kSpellsShared, kSpellsKit, kSpellsAnacondra, kSpellsKresh, kSpellsCobrahn, kSpellsPythas, kSpellsSkum,
        kSpellsFaerieDragon, kSpellsSerpentis, kSpellsVerdan, kSpellsMutanus, kSpellsWakeAll, kSpellsSpare,
    } };

    IdSlice constexpr kCreaturesReservation{ 301750, 301869 };
    IdSlice constexpr kCreaturesShared{ 301750, 301759 };       // S0 and KT-WC
    IdSlice constexpr kGameObjectsReservation{ 301540, 301569 };
    IdSlice constexpr kGameObjectsShared{ 301540, 301544 };     // S0
    IdSlice constexpr kGossipMenus{ 5300061, 5300063 };         // S0: the Disciple's three menus
    IdSlice constexpr kNpcTexts{ 900120, 900122 };              // S0: their texts

    // The shared slice (apps/dbc-tools source/npcs/wailing_caverns/instance.py).
    std::uint32_t constexpr kSpellWeakenedCopy = 219400;        // reserved (rule 22): a script-applied Weakened copy
    std::uint32_t constexpr SPELL_NIGHTMARE_FRAGMENT = 219401;  // the group marker: stacks = the Fragments killed
    std::uint32_t constexpr SPELL_DISCIPLE_OWL_FORM = 219402;   // Owl Form 8153's copy: the Disciple's flight look
    std::uint32_t constexpr SPELL_DISCIPLE_AWAKENING = 219403;  // Naralex's Awakening 6271's copy: D9's 10 s channel
    std::uint32_t constexpr SPELL_LEDGE_SLOW_FALL = 219404;     // Slow Fall 130's copy: the way down (15 s)
    // 219405-219439: spare (the stock gossip's Mark of the Wild 5232 is not part of the rework: not copied)

    // The Disciple's gossip (the S0 rev; D9's AI builds the menu from these rows): menu 5300061 is the Waiting menu
    // (option 0 "Wake him.", option 1 "Wake him all at once." with its confirm box), 5300062 before the four lords,
    // 5300063 after Mutanus. Their npc_text 900120 to 900122 in the same order. DC-WC's Gossip step selects
    // (kGossipMenuWaiting, kGossipOptionWake).
    std::uint32_t constexpr kGossipMenuWaiting = 5300061;
    std::uint32_t constexpr kGossipMenuIdle = 5300062;
    std::uint32_t constexpr kGossipMenuDone = 5300063;
    std::uint32_t constexpr kGossipOptionWake = 0;
    std::uint32_t constexpr kGossipOptionWakeAll = 1;
    std::uint32_t constexpr kNpcTextWaiting = 900120;
    std::uint32_t constexpr kNpcTextIdle = 900121;
    std::uint32_t constexpr kNpcTextDone = 900122;

    // Stock creature_text groups the instance says (FS 2.5; the boss WPs keep these groups as they are).
    std::uint8_t constexpr kSaySerpentisOnCobrahn = 0;     // "I am the serpent king! I can do anything!"
    std::uint8_t constexpr kSayDiscipleFourLords = 0;      // "At last! Naralex can be awakened! Come aid me, ..."

    // ----------------------------------------------------------------------------------------------------------------
    // InstanceScript::SetData / GetData ids. 0 to 4 are the stock ids kept as aliases (Get answers 3 when the slot is
    // DONE, else 0: the stock GetData(4) bug fixed; a Set is ignored and logged: the slots are the record). The rest
    // start at 100. A Set the rules refuse is logged and ignored.
    // ----------------------------------------------------------------------------------------------------------------
    enum WailingCavernsData : std::uint32_t
    {
        DATA_STOCK_COBRAHN      = 0,
        DATA_STOCK_PYTHAS       = 1,
        DATA_STOCK_ANACONDRA    = 2,
        DATA_STOCK_SERPENTIS    = 3,
        DATA_STOCK_MUTANUS      = 4,

        // The awakening (section 3.2 item 2, NaralexAwakening.h): Get the state (AwakeningState). Set(state): D9's
        // writes from Waiting on (AwakeningSetAllowed); Flying and Done are the instance's own.
        DATA_AWAKENING          = 100,
        DATA_FANG_LORDS_DONE    = 101,  // Get: how many of the four fang lords are DONE (0 to 4)

        // The Fragments (section 3.2 item 3, rule 79, FangLordDream.h). Heroic only.
        DATA_FRAGMENT_COUNT     = 110,  // Get: the Fragments killed (0 to 4) = the marker's stacks
        DATA_FRAGMENT_KILLED    = 111,  // Get: the killed mask (bit = FangLord)
        DATA_FRAGMENT_LOST      = 112,  // Get: the lost mask (its lord died first)
        // Get(DATA_FRAGMENT_HEALTH_BASE + lord): the carried health (30,000 down to 0). Set(..., healthLeft): the
        // lord's Fragment reports (ReportFragment): at every wake and at its death (0 = killed). 113 to 116.
        DATA_FRAGMENT_HEALTH_BASE = 113,

        // The hard mode (section 3.7). Get: the armed flag (saved; holds through wipes until Mutanus is DONE).
        DATA_HARD_MODE          = 120,
        DATA_HARD_MODE_ARM      = 121,  // Set(1): the Disciple's second gossip (HardModeArmAllowed); never a bot
        DATA_HARD_MODE_OFFERED  = 122,  // Get: 1 while the second gossip shows ("Wake him all at once.")
        // Mutanus's pull (RB-24): D9 sends kVerdictArmed when his pull built D9H's package, kVerdictPlain when it did
        // not; only while slot 7 is IN_PROGRESS. The loot bit and slot 9 follow the verdict. Get: the verdict.
        DATA_HARD_MODE_VERDICT  = 123,
        DATA_HARD_MODE_KILLED   = 124,  // Get: 1 when slot 9 is DONE
        // Set(1): the Disciple's stand-down after a wipe (s10 U8 B; HardModeStandDownAllowed); never a bot
        DATA_HARD_MODE_STAND_DOWN = 125,

        // The rare's saved 15% roll (section 3.2 item 5, s7 #15 A): DungeonKit::Roll. Set(1 | 2) from Unrolled only.
        DATA_RARE_ROLL          = 130,
        // The dream look variant (s7 #25 A: 0 screen effect 282, 1 382, 2 123), saved; KT-WC's Dreaming reads it.
        // Get only (the GM writes it through DATA_GM_DREAM_LOOK).
        DATA_DREAM_LOOK         = 131,

        // GM test commands (.dbtest wailing; never sent by a boss)
        DATA_GM_SLOT            = 190,  // Set((slot << 8) | state): a slot's state past the DONE-stays-DONE rule
        DATA_GM_FRAGMENTS       = 191,  // Set(n): Fragments 0 .. n-1 killed, the rest whole and not lost (heroic)
        DATA_GM_HARD_MODE       = 192,  // Set(0 | 1): the flag (heroic only to arm; never while Mutanus fights)
        DATA_GM_AWAKENING       = 193,  // Set(state): the awakening state as a GM forces it (Flying starts a flight)
        DATA_GM_RARE            = 194,  // Set(1 present | 2 absent): the saved roll; present also respawns him
        DATA_GM_RESET           = 195,  // Set(1): every slot NOT_STARTED, Fragments whole, flag off, awakening Idle
        DATA_GM_DREAM_LOOK      = 196,  // Set(n < 3): the dream look variant (`.dbtest wailing dream look <n>`)
        // Set(1 | 0): a GM's dream outside a fight is on (`.dbtest wailing dream enter`) or over (`wake`): the watch's
        // dream backstop holds while it is on (DreamBackstopDue). Not saved; the GM reset clears it.
        DATA_GM_DREAM_HOLD      = 197,
    };

    // The stock ids' slots: 0 Cobrahn, 1 Pythas, 2 Anacondra, 3 Serpentis, 4 Mutanus.
    inline std::array<std::uint32_t, 5> constexpr kStockDataSlot{ {
        BOSS_COBRAHN, BOSS_PYTHAS, BOSS_ANACONDRA, BOSS_SERPENTIS, BOSS_MUTANUS } };

    // The stock GetData answer: 3 (DONE) when the alias's slot is DONE, else 0. Ids past 4 are not stock aliases.
    constexpr std::optional<std::uint32_t> StockDataAnswer(std::uint32_t type, std::uint32_t slotState)
    {
        if (type >= kStockDataSlot.size())
            return std::nullopt;
        return slotState == State::Done ? State::Done : State::NotStarted;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Guid keys (GetGuidData): the spawned bosses by slot through ObjectData; Mutanus (summoned) by hand (rule 3: no
    // summoned unit in ObjectData).
    // ----------------------------------------------------------------------------------------------------------------
    std::uint32_t constexpr kGuidBossBase = 200;        // + slot: 200 to 208 (207 = Mutanus, 209 = his too)
    std::uint32_t constexpr kGuidDisciple = 220;
    std::uint32_t constexpr kGuidNaralex = 221;

    // ----------------------------------------------------------------------------------------------------------------
    // The four fang lords (rulings 7, 57, 59): Mutanus needs all four; each one's heroic dream holds a Fragment.
    // ----------------------------------------------------------------------------------------------------------------
    enum FangLord : std::uint32_t
    {
        LORD_ANACONDRA  = 0,
        LORD_COBRAHN    = 1,
        LORD_PYTHAS     = 2,
        LORD_SERPENTIS  = 3,
    };
    std::uint32_t constexpr kLordCount = 4;
    std::uint32_t constexpr kLordMaskAll = (1u << kLordCount) - 1u;
    inline std::array<std::uint32_t, kLordCount> constexpr kLordSlot{ {
        BOSS_ANACONDRA, BOSS_COBRAHN, BOSS_PYTHAS, BOSS_SERPENTIS } };
    inline std::array<char const*, kLordCount> constexpr kLordKeys{ { "anacondra", "cobrahn", "pythas", "serpentis" } };

    constexpr std::optional<std::uint32_t> LordOfSlot(std::uint32_t slot)
    {
        for (std::uint32_t lord = 0; lord < kLordCount; ++lord)
            if (kLordSlot[lord] == slot)
                return lord;
        return std::nullopt;
    }

    constexpr std::uint32_t LordBit(std::uint32_t lord) { return lord < kLordCount ? 1u << lord : 0u; }

    using BossStates = std::array<std::uint32_t, kBossCount>;

    // How many fang lords are DONE (rulings 7, 54: any order, either section).
    constexpr std::uint32_t FangLordsDone(BossStates const& s)
    {
        std::uint32_t n = 0;
        for (std::uint32_t slot : kLordSlot)
            if (s[slot] == State::Done)
                ++n;
        return n;
    }

    // The instance's dream backstop (R-1-FW m4, R-1-MU n3): every dream lives inside an engaged boss, so with no slot
    // IN_PROGRESS nobody should be dreaming. The watch then strips every dream aura on the map (owner-free: a dream
    // whose owner was removed without its end path, a GM despawn or reset) and puts the Disciple back in the waking
    // world. It reads only whether any fight runs, never a section's progress (rule 76). A GM's own dream outside a
    // fight (DATA_GM_DREAM_HOLD) holds it.
    constexpr bool DreamBackstopDue(BossStates const& s, bool gmDreamHold)
    {
        if (gmDreamHold)
            return false;
        for (std::uint32_t state : s)
            if (state == State::InProgress)
                return false;
        return true;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The reworked awakening (section 3.2 item 2, rulings 2, 54, 55, s7 #13 A). S0 owns Idle -> Flying -> Waiting
    // (the flight and its watchdog) and the reload rule; D9 owns Waiting -> Ritual -> Fight -> Waiting | Done (the
    // gossip, the 10 s channel, Mutanus, the wipe). The instance writes Done at Mutanus's DONE and puts a Fight or a
    // Ritual back to Waiting when his slot leaves IN_PROGRESS without DONE (a backstop of D9's wipe).
    // ----------------------------------------------------------------------------------------------------------------
    enum AwakeningState : std::uint32_t
    {
        AWAKE_IDLE      = 0,    // fewer than four lords: the Disciple at his spawn, his idle menu
        AWAKE_FLYING    = 1,    // the fourth lord fell: the Disciple flies to the ritual spot (Owl Form)
        AWAKE_WAITING   = 2,    // at the ritual spot: "Wake him." (and the hard mode's gossip)
        AWAKE_RITUAL    = 3,    // D9: the 10 s channel (the Disciple unattackable)
        AWAKE_FIGHT     = 4,    // D9: Mutanus is up
        AWAKE_DONE      = 5,    // Mutanus is DONE: Naralex awake at his bed (normal), the Disciple beside him
    };
    std::uint32_t constexpr kAwakeningStateCount = 6;
    inline std::array<char const*, kAwakeningStateCount> constexpr kAwakeningNames{ {
        "idle", "flying", "waiting", "ritual", "fight", "done" } };

    // The state a load (or a GM slot write) settles on: Mutanus DONE is Done; four lords is Waiting (a flight, a
    // ritual or a fight cut by a restart starts over at the ritual spot); otherwise Idle.
    constexpr std::uint32_t AwakeningSettled(std::uint32_t fangLordsDone, std::uint32_t mutanusSlot)
    {
        if (mutanusSlot == State::Done)
            return AWAKE_DONE;
        return fangLordsDone >= kLordCount ? std::uint32_t(AWAKE_WAITING) : std::uint32_t(AWAKE_IDLE);
    }

    // At a fang lord's DONE: the fourth starts the flight (only from Idle: a GM-forced state is left alone).
    constexpr bool FlightStarts(std::uint32_t state, std::uint32_t fangLordsDone)
    {
        return state == AWAKE_IDLE && fangLordsDone >= kLordCount;
    }

    // D9's writes (DATA_AWAKENING): Waiting -> Ritual (the gossip), Ritual -> Fight (Mutanus up), Ritual -> Waiting
    // (the channel cut), Fight -> Waiting (a wipe). Flying and Done are the instance's; nothing leaves Done.
    constexpr bool AwakeningSetAllowed(std::uint32_t from, std::uint32_t to)
    {
        switch (from)
        {
            case AWAKE_WAITING:
                return to == AWAKE_RITUAL;
            case AWAKE_RITUAL:
                return to == AWAKE_FIGHT || to == AWAKE_WAITING;
            case AWAKE_FIGHT:
                return to == AWAKE_WAITING;
            default:
                return false;
        }
    }

    // The backstop at Mutanus's slot change: a Ritual or a Fight goes back to Waiting when his slot leaves
    // IN_PROGRESS (or is written NOT_STARTED / FAIL) without DONE; DONE is Done whatever the state.
    constexpr std::uint32_t AwakeningOnMutanusState(std::uint32_t state, std::uint32_t newSlotState)
    {
        if (newSlotState == State::Done)
            return AWAKE_DONE;
        if ((state == AWAKE_RITUAL || state == AWAKE_FIGHT)
            && (newSlotState == State::NotStarted || newSlotState == State::Fail))
            return AWAKE_WAITING;
        return state;
    }

    // The Disciple's menu by state (D9 adds the options on the Waiting menu).
    constexpr std::uint32_t DiscipleMenu(std::uint32_t state)
    {
        if (state == AWAKE_DONE)
            return kGossipMenuDone;
        return state == AWAKE_IDLE || state == AWAKE_FLYING ? kGossipMenuIdle : kGossipMenuWaiting;
    }

    // Where the Disciple belongs: his spawn while Idle; the ritual spot from Waiting on; in the air while Flying.
    constexpr bool DiscipleAtRitualSpot(std::uint32_t state)
    {
        return state == AWAKE_WAITING || state == AWAKE_RITUAL || state == AWAKE_FIGHT || state == AWAKE_DONE;
    }

    // Naralex after a restart (s3.5 D9, acceptance 11; HANDOFF s10 U11 B): asleep on his bed until Mutanus is DONE;
    // then awake at his bed on normal and heroic alike (the quest ender on normal only: the quest NPCs are normal
    // only).
    enum NaralexLook : std::uint32_t
    {
        NARALEX_ASLEEP  = 0,
        NARALEX_AWAKE   = 1,
    };

    constexpr std::uint32_t NaralexRestored(bool /*heroic*/, std::uint32_t mutanusSlot)
    {
        return mutanusSlot == State::Done ? std::uint32_t(NARALEX_AWAKE) : std::uint32_t(NARALEX_ASLEEP);
    }

    // The flight (section 3.2 item 2): Owl Form, a straight line to the ritual spot, a watchdog that places him.
    std::uint32_t constexpr kFlightWatchdogMs = 20000;
    // The flight's speed: Owl Form's +150% on a 7 yd/s run (a flying spline reads the flight speed, which the aura
    // does not raise, so the instance passes it to the MovePoint).
    float constexpr kFlightSpeedYdS = 17.5f;
    float constexpr kFlightArrivedYd = 3.f;
    float constexpr kFlightHeightYd = 4.f;          // flown this far above the ritual spot, then set down
    float constexpr kDisciplePlacedYd = 5.f;        // farther than this from where his state puts him: placed there

    // ----------------------------------------------------------------------------------------------------------------
    // The Fragments of Nightmare (section 3.2 item 3, section 3.7, rules 79, rulings 57, 59, s7 #30 a A): heroic only;
    // 30,000 health carried between dreams and across a wipe of its lord, lost for the run when its lord dies first;
    // each kill is a stack of the group marker (1 to 4).
    // ----------------------------------------------------------------------------------------------------------------
    std::uint32_t constexpr kFragmentHealth = 30000;
    float constexpr kFragmentFromArrivalYd = 15.f;

    struct Fragments
    {
        std::uint32_t killed = 0;                                   // LordBit mask
        std::uint32_t lost = 0;                                     // LordBit mask
        std::array<std::uint32_t, kLordCount> damage{};             // taken so far (health = kFragmentHealth - damage)

        constexpr std::uint32_t Count() const { return std::uint32_t(std::popcount(killed & kLordMaskAll)); }
        constexpr std::uint32_t Health(std::uint32_t lord) const
        {
            if (lord >= kLordCount || (killed & LordBit(lord)) || (lost & LordBit(lord)))
                return 0;
            return kFragmentHealth - std::min(damage[lord], kFragmentHealth);
        }
    };

    // A lord's Fragment stands in his heroic dream while it is neither killed nor lost and he is not DONE.
    constexpr bool FragmentDue(bool heroic, Fragments const& f, std::uint32_t lord, std::uint32_t lordSlotState)
    {
        return heroic && lord < kLordCount && !(f.killed & LordBit(lord)) && !(f.lost & LordBit(lord))
            && lordSlotState != State::Done;
    }

    enum FragmentReport : std::uint32_t
    {
        FRAGMENT_REFUSED    = 0,
        FRAGMENT_CARRIED    = 1,    // its health stored (never raised: a report above the carried health is ignored)
        FRAGMENT_KILLED     = 2,    // health 0: killed, one more stack
    };

    // A Fragment's report (ReportFragment): heroic, its lord not DONE, it neither killed nor lost.
    constexpr std::uint32_t ApplyFragmentReport(Fragments& f, bool heroic, std::uint32_t lord,
        std::uint32_t lordSlotState, std::uint32_t healthLeft)
    {
        if (!FragmentDue(heroic, f, lord, lordSlotState))
            return FRAGMENT_REFUSED;
        if (healthLeft == 0)
        {
            f.killed |= LordBit(lord);
            f.damage[lord] = kFragmentHealth;
            return FRAGMENT_KILLED;
        }
        std::uint32_t const left = std::min(healthLeft, kFragmentHealth);
        f.damage[lord] = std::max(f.damage[lord], kFragmentHealth - left);
        return FRAGMENT_CARRIED;
    }

    // At a lord's DONE (heroic): his Fragment, if not killed, is lost for the run. True when it was lost now.
    constexpr bool LoseFragmentAtLordDone(Fragments& f, bool heroic, std::uint32_t lord)
    {
        if (!heroic || lord >= kLordCount || (f.killed & LordBit(lord)) || (f.lost & LordBit(lord)))
            return false;
        f.lost |= LordBit(lord);
        return true;
    }

    // `.dbtest wailing fragments set <n>`: lords 0 .. n-1 killed, the rest whole and not lost.
    constexpr Fragments GmFragments(std::uint32_t n)
    {
        Fragments f;
        for (std::uint32_t lord = 0; lord < kLordCount && lord < n; ++lord)
        {
            f.killed |= LordBit(lord);
            f.damage[lord] = kFragmentHealth;
        }
        return f;
    }

    // The marker's stacks a player should carry (heroic only; 0 removes it).
    constexpr std::uint32_t FragmentMarkerStacks(bool heroic, Fragments const& f)
    {
        return heroic ? f.Count() : 0;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The hard mode (section 3.7, rulings 3, 56, 60, 63; RB-24): the Disciple's second gossip arms the flag (saved,
    // holds through wipes) and starts the ritual -> Mutanus's pull: D9 sends the verdict -> armed -> the loot bit at
    // the verdict -> slot 9 at his kill. Bots never arm it (rule 34).
    // ----------------------------------------------------------------------------------------------------------------
    // The second gossip shows on heroic with four Fragments, the four lords DONE and the awakening Waiting, Mutanus
    // neither fighting nor DONE. It shows again after a wipe with the flag armed (section 3.7 "Wipe").
    constexpr bool HardModeOffered(bool heroic, std::uint32_t fragmentCount, std::uint32_t fangLordsDone,
        std::uint32_t awakening, std::uint32_t mutanusSlot)
    {
        return heroic && fragmentCount >= kLordCount && fangLordsDone >= kLordCount && awakening == AWAKE_WAITING
            && mutanusSlot != State::InProgress && mutanusSlot != State::Done;
    }

    // While the flag is armed the plain "Wake him." is not offered: every pull is the hard mode until Mutanus is DONE.
    // `wakeAllShows` (R-1-MU n2): the plain wake hides only behind a "Wake him all at once." that shows, so a flag the
    // count cannot back (a GM arm below four Fragments) never leaves the Waiting menu empty.
    constexpr bool PlainWakeOffered(std::uint32_t awakening, std::uint32_t flag, bool wakeAllShows = true)
    {
        return awakening == AWAKE_WAITING && (!flag || !wakeAllShows);
    }

    std::uint32_t constexpr kVerdictNone = 0;
    std::uint32_t constexpr kVerdictPlain = 1;      // a pull with no package (or no flag), or normal
    std::uint32_t constexpr kVerdictArmed = 2;      // the pull built D9H's package: 800,000, the loot bit, slot 9

    constexpr bool HardModeArmed(bool heroic, std::uint32_t flag, std::uint32_t verdict)
    {
        return heroic && flag && verdict == kVerdictArmed;
    }

    // The loot bit (LootMode 2 on Mutanus's heroic lootid): lit while the pull is armed and he is not dead yet; at the
    // verdict, never in JustDied (rule 1).
    constexpr bool HardModeLootLit(bool armed, std::uint32_t mutanusSlot)
    {
        return armed && mutanusSlot != State::Done;
    }

    // The stand-down after a wipe (s10 U8 B): D9's Disciple AI offers it (R-1-MU M1) and sends
    // DATA_HARD_MODE_STAND_DOWN; the instance turns the armed flag off on heroic while the awakening is Waiting and
    // Mutanus neither fights nor is DONE. The Fragments stay spent: no re-arm offer (the instance's spent bit).
    constexpr bool HardModeStandDownAllowed(bool heroic, std::uint32_t flag, std::uint32_t awakening,
        std::uint32_t mutanusSlot)
    {
        return heroic && flag && awakening == AWAKE_WAITING && mutanusSlot != State::InProgress
            && mutanusSlot != State::Done;
    }

    // `.dbtest wailing hardmode arm|clear`: heroic only to arm (any count: the GM path); never while Mutanus fights or
    // once he is DONE.
    constexpr bool GmHardModeAllowed(bool heroic, std::uint32_t mutanusSlot, std::uint32_t value)
    {
        return (value == 0 || heroic) && mutanusSlot != State::InProgress && mutanusSlot != State::Done;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The rare (section 3.2 item 5, s7 #15 A): the Deviate Faerie Dragon up 15% of runs, rolled once per instance and
    // saved; slot 8 DONE keeps him dead (the respawn veto). His Reset() queues the despawn after _Reset (BF
    // 2026-12-07) and the instance's watch is the backstop.
    // ----------------------------------------------------------------------------------------------------------------
    std::uint32_t constexpr kRarePresentPct = 15;
    std::uint32_t constexpr kRareDespawnDelayMs = 1000;

    constexpr bool RareHidden(std::uint32_t roll, std::uint32_t rareSlot)
    {
        return roll == DungeonKit::Roll::Absent && rareSlot != State::Done;
    }

    constexpr bool RareDespawnNow(std::uint32_t roll, std::uint32_t rareSlot, bool alive, bool inCombat)
    {
        return alive && !inCombat && RareHidden(roll, rareSlot);
    }

    // The dream look variants (s7 #25 A): KT-WC's Dreaming aura copies by index (screen effect 282, 382, 123).
    std::uint32_t constexpr kDreamLookCount = 3;

    // ----------------------------------------------------------------------------------------------------------------
    // Points (section 3.8; [DB] exact, the rest [navmesh estimate] or [derived])
    // ----------------------------------------------------------------------------------------------------------------
    Point3 constexpr kAnacondraSpawn{ 15.3449f, 297.176f, -87.7016f, 2.80998f };     // guid 27366
    Point3 constexpr kKreshSpawn{ -64.4082f, 319.084f, -106.699f, 5.7292f };         // guid 27368 (path 273680)
    Point3 constexpr kCobrahnSpawn{ -151.139f, 414.367f, -72.6294f, 0.279253f };     // guid 27380
    Point3 constexpr kPythasSpawn{ 36.8074f, -241.064f, -79.4989f, 3.26377f };       // guid 87107
    Point3 constexpr kSkumSpawn{ -285.579f, -312.968f, -69.1933f, 3.38678f };        // guid 87131
    Point3 constexpr kFaerieDragonSpawn{ 0.00823113f, -55.9339f, -67.0312f, 4.01711f };  // guid 517
    Point3 constexpr kSerpentisSpawn{ -120.163f, -24.624f, -28.5832f, 2.83035f };    // guid 38148
    Point3 constexpr kVerdanSpawn{ -81.8554f, 32.2565f, -30.9939f, 3.71755f };       // guid 33974
    Point3 constexpr kDiscipleSpawn{ -134.965f, 125.402f, -78.0945f, 3.07178f };     // guid 18675
    Point3 constexpr kNaralexBed{ 115.408f, 240.017f, -94.021f, 3.08923f };          // guid 33973
    // The ritual spot (S0's flight ends here) and Mutanus's stop beside the bed (D9 summons him there, NM misfit 2).
    Point3 constexpr kRitualSpot{ 114.8f, 237.2f, -96.0f, 1.6f };
    Point3 constexpr kMutanusStop{ 115.8f, 236.5f, -96.0f, 3.38f };

    // Each slot's spot by slot 0 to 8 (`.dbtest wailing go <boss>`; Mutanus: his stop by the bed).
    inline std::array<Point3, 9> constexpr kBossSpots{ {
        kAnacondraSpawn, kCobrahnSpawn, kKreshSpawn, kPythasSpawn, kSkumSpawn, kSerpentisSpawn, kVerdanSpawn,
        kMutanusStop, kFaerieDragonSpawn,
    } };

    // The spawn guids the instance vetoes respawning while their slot is DONE (RB-63, s7 #30 f A).
    struct BossSpawn
    {
        std::uint32_t guid;
        std::uint32_t slot;
    };
    inline std::array<BossSpawn, 8> constexpr kBossSpawns{ {
        { 27366, BOSS_ANACONDRA }, { 27380, BOSS_COBRAHN }, { 27368, BOSS_KRESH }, { 87107, BOSS_PYTHAS },
        { 87131, BOSS_SKUM }, { 38148, BOSS_SERPENTIS }, { 33974, BOSS_VERDAN }, { 517, BOSS_FAERIE_DRAGON },
    } };
    std::uint32_t constexpr kFaerieDragonSpawnGuid = 517;
    std::uint32_t constexpr kDiscipleSpawnGuid = 18675;
    std::uint32_t constexpr kNaralexSpawnGuid = 33973;
    std::uint32_t constexpr kHiddenShamblerGuid = 45724;    // the S0 rev's spawnMask 0 (s7 #24 A)

    // ----------------------------------------------------------------------------------------------------------------
    // The ledge helper and the way down (section 3.2 item 6, s7 #16 A, #17 A; NAVMESH "The island"). An instance poll
    // on two boxes; no mmap change. Up: a human member lands on the pad having been on the main side within the last
    // 3 s: the group's way up opens, and stays open while a human member is on the island (and kLedgeUpHoldMs after,
    // a wipe's respawn). While it is open, every poll gives each bot of that group on the main side within 20 yd of the
    // lip a scripted jump to DC's landing, staggered: a bot that reaches the lip late (it follows its master there) or
    // was in combat is helped as soon as it is there and out of combat (R-1-S m1). Down: anyone at the top of the shaft
    // (within 8 yd of the mouth, or 3 yd of DC's lip) or falling down its column gets the Slow Fall copy (R-1-S m2); a
    // human member in the pool box below opens the group's way down for kLedgeDownHoldMs: the bots still on the island
    // come down the same way, each once it is out of combat. Opening one way closes the other. A group with no human is
    // a DC-led run: DC moves it (its Jump and DropInHole events), the helper leaves it alone.
    // ----------------------------------------------------------------------------------------------------------------
    Point3 constexpr kDropSpot{ -291.5797f, -5.584662f, -58.554615f, 0.9959512f };  // ruling 70 [spec]
    Vec2 constexpr kDropHeading{ 0.544f, 0.839f };                                   // cos, sin of 0.996 [derived]
    float constexpr kDropEdgeYd = 3.5f;             // the vmap edge along the heading from the drop spot [navmesh]
    Point3 constexpr kLedgeLip{ -290.65567f, -3.8297224f, -58.30473f, 0.9959512f };  // DC event 1 [DC]
    Point3 constexpr kLedgeLanding{ -285.45773f, 4.021016f, -63.919395f, 0.9959512f };   // DC event 1 [DC]
    Point3 constexpr kShaftMouth{ -49.5f, 47.6f, -29.0f, 0.f };                       // DC event 3 over-hole [DC]
    Point3 constexpr kShaftLip{ -55.89f, 44.32f, -29.01f, 0.f };                      // DC event 3 lip [DC]
    Point3 constexpr kPoolLanding{ -49.5f, 47.6f, -105.83f, 0.f };                    // DC event 3 landing [DC]

    std::uint32_t constexpr kLedgePollMs = 500;
    std::uint32_t constexpr kLedgeMainRecentMs = 3000;      // "on the main side in the last 3 s"
    float constexpr kLedgeBotRadiusYd = 20.f;               // bots within this of the lip are helped up
    std::uint32_t constexpr kLedgeStaggerMs = 400;
    std::uint32_t constexpr kLedgeUpHoldMs = 120000;        // the way up stays open this long after a human was up
    std::uint32_t constexpr kLedgeDownHoldMs = 30000;       // the way down stays open this long after a human landed
    std::uint32_t constexpr kLedgeRequeueMs = 3000;         // a bot moved by the helper is not moved again before this
    float constexpr kShaftRadiusYd = 3.f;                   // round DC's lip
    float constexpr kShaftTopRadiusYd = 8.f;                // round the mouth: the opening's rim (DC's lip is 7.2 yd)
    float constexpr kShaftColumnRadiusYd = 6.f;             // the open column below the mouth
    float constexpr kShaftColumnTopZ = -33.f;               // the column: below the shelf band ...
    float constexpr kShaftColumnBottomZ = -100.f;           // ... above the pool (its surface -105.8, Kresh's water)
    float constexpr kPoolRadiusYd = 12.f;
    std::uint32_t constexpr kSlowFallMs = 15000;

    struct Box3
    {
        float xMin, xMax, yMin, yMax, zMin, zMax;

        constexpr bool Contains(float x, float y, float z) const
        {
            return x >= xMin && x <= xMax && y >= yMin && y <= yMax && z >= zMin && z <= zMax;
        }
    };

    Box3 constexpr kPadBox{ -291.f, -277.f, -1.f, 26.f, -66.f, -60.f };            // section 3.2 item 6 [navmesh]
    Box3 constexpr kIslandBox{ -291.f, -30.f, -43.f, 77.f, -64.5f, -20.5f };       // NM island bounds [navmesh]

    inline float Dist2D(float x, float y, Point3 const& p)
    {
        return std::hypot(x - p.x, y - p.y);
    }

    // The main side by the lip: within `radius` of it, at its floor's height and short of the vmap edge along the
    // drop's heading (the island starts 8 yd along it, NM "The drop, projected").
    inline bool MainSideNearLip(float x, float y, float z, float radius = kLedgeBotRadiusYd)
    {
        if (Dist2D(x, y, kLedgeLip) > radius || z < -61.f || z > -54.f)
            return false;
        float const along = (x - kDropSpot.x) * kDropHeading.x + (y - kDropSpot.y) * kDropHeading.y;
        return along < kDropEdgeYd && !kPadBox.Contains(x, y, z);
    }

    inline bool OnPad(float x, float y, float z)
    {
        return kPadBox.Contains(x, y, z);
    }

    // On the island (above the main floors under it; the main side by the lip excluded).
    inline bool OnIsland(float x, float y, float z)
    {
        return kIslandBox.Contains(x, y, z) && !MainSideNearLip(x, y, z);
    }

    // At the top of the way down, at the shelf's height: the opening's rim (8 yd round the mouth: a step into the hole
    // from any side of it, R-1-S m2) or 3 yd round DC's lip.
    inline bool AtShaftTop(float x, float y, float z)
    {
        if (z < -33.f || z > -25.f)
            return false;
        return Dist2D(x, y, kShaftMouth) <= kShaftTopRadiusYd || Dist2D(x, y, kShaftLip) <= kShaftRadiusYd;
    }

    // Falling down the shaft: the open column under the mouth, between the shelf band and the pool (R-1-S m2: a fall
    // the top's 500 ms poll missed still gets the Slow Fall before the landing; feather fall works mid-fall).
    inline bool InShaftColumn(float x, float y, float z)
    {
        return z < kShaftColumnTopZ && z > kShaftColumnBottomZ && Dist2D(x, y, kShaftMouth) <= kShaftColumnRadiusYd;
    }

    // In the pool below (the way down's landing).
    inline bool InPool(float x, float y, float z)
    {
        return z >= -112.f && z <= -100.f && Dist2D(x, y, kShaftMouth) <= kPoolRadiusYd;
    }

    // The up rule: the member landed on the pad and was on the main side within the window.
    constexpr bool LedgeUpFires(bool onPadNow, bool wasOnPad, std::uint32_t msSinceMainSide)
    {
        return onPadNow && !wasOnPad && msSinceMainSide <= kLedgeMainRecentMs;
    }

    // A way (up or down) is open while it is latched and a human member was seen on its far side within `holdMs`.
    constexpr bool LedgeWayOpen(bool latched, std::uint32_t msSinceSeen, std::uint32_t holdMs)
    {
        return latched && msSinceSeen <= holdMs;
    }

    // A bot is moved through an open way when it stands at the near end (the main side by the lip, or the island) and
    // is out of combat, with no move of its own pending and none run within kLedgeRequeueMs (a jump still in the air).
    // A bot in combat waits: the next poll asks again (R-1-S m1).
    constexpr bool LedgeMoveDue(bool open, bool atNearEnd, bool inCombat, bool pending, std::uint32_t msSinceMove)
    {
        return open && atNearEnd && !inCombat && !pending && msSinceMove >= kLedgeRequeueMs;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Rooms (section 3.8, NM "Arena guard proposals": 12-vertex hulls with their z bands; every room stacks levels, so
    // the z band is kept). One per boss: the leash and the bots' bounds (`.Within`). A boss WP that needs a tighter
    // pick area cuts its own in its Logic header.
    // ----------------------------------------------------------------------------------------------------------------
    inline Arena AnacondraArena()
    {
        return Arena(ArenaRegion::Polygon({ { 12.2f, 257.8f }, { 29.8f, 253.8f }, { 48.8f, 263.2f }, { 51.8f, 268.8f },
            { 48.8f, 275.2f }, { 14.8f, 317.8f }, { 4.2f, 324.8f }, { -31.8f, 325.8f }, { -38.8f, 320.8f },
            { -39.8f, 317.2f }, { -37.8f, 310.8f }, { 7.2f, 260.8f } }, -93.0f, -79.6f));
    }

    inline Arena CobrahnArena()
    {
        return Arena(ArenaRegion::Polygon({ { -167.8f, 409.8f }, { -157.8f, 401.8f }, { -133.8f, 394.8f },
            { -122.2f, 398.2f }, { -108.2f, 407.8f }, { -107.2f, 409.2f }, { -90.2f, 448.2f }, { -95.8f, 457.2f },
            { -105.2f, 467.2f }, { -115.2f, 470.8f }, { -122.8f, 465.8f }, { -167.2f, 416.8f } }, -79.9f, -57.7f));
    }

    inline Arena PythasArena()
    {
        return Arena(ArenaRegion::Polygon({ { -25.8f, -209.8f }, { -21.2f, -247.2f }, { -11.8f, -254.2f },
            { 27.2f, -258.2f }, { 39.2f, -256.2f }, { 49.2f, -247.8f }, { 49.2f, -240.8f }, { 39.2f, -174.8f },
            { 38.2f, -171.2f }, { 17.8f, -173.8f }, { -3.2f, -183.8f }, { -17.8f, -197.2f } }, -87.0f, -62.4f));
    }

    // CLEAR6 run 1 (tr-20261211-015615-1): the bots' bounds are the leash polygon itself, so a tank dodging onto
    // its edge left Pythas a melee reach outside it, and he evaded at 15.5% after the 2 s grace. His own leash is the
    // room grown by this much on every side (the ZG Venoxis precedent: ArenaGuardOptions::bossLeashArena); the
    // bots' bounds, grips and hold keep the room.
    float constexpr kPythasBossLeashOutsetYd = 5.f;

    // `arena` grown by `yd` on every side, z bands kept: each polygon plus a band along each edge and a disc at each
    // vertex (its Minkowski sum with a disc, exact for any polygon); a circle grows its radius. Frame boxes are kept
    // as they are.
    inline Arena OutsetArena(Arena const& arena, float yd)
    {
        Arena out;
        for (ArenaRegion const& r : arena.regions)
        {
            if (r.kind == ArenaRegion::Kind::Circle)
            {
                out.Add(ArenaRegion::Circle(r.center, r.radius + yd, r.zMin, r.zMax));
                continue;
            }
            out.Add(r);
            if (r.kind != ArenaRegion::Kind::Polygon)
                continue;
            for (std::size_t i = 0, j = r.polygon.size() - 1; i < r.polygon.size(); j = i++)
            {
                Vec2 const a = r.polygon[j];
                Vec2 const b = r.polygon[i];
                out.Add(ArenaRegion::Circle(b, yd, r.zMin, r.zMax));
                float const len = std::hypot(b.x - a.x, b.y - a.y);
                if (len <= 0.f)
                    continue;
                float const nx = -(b.y - a.y) / len * yd;
                float const ny = (b.x - a.x) / len * yd;
                out.Add(ArenaRegion::Polygon({ { a.x + nx, a.y + ny }, { b.x + nx, b.y + ny }, { b.x - nx, b.y - ny },
                    { a.x - nx, a.y - ny } }, r.zMin, r.zMax));
            }
        }
        return out;
    }

    inline Arena PythasBossLeashArena()
    {
        return OutsetArena(PythasArena(), kPythasBossLeashOutsetYd);
    }

    inline Arena SkumArena()
    {
        return Arena(ArenaRegion::Polygon({ { -299.2f, -295.8f }, { -302.2f, -309.8f }, { -298.2f, -319.8f },
            { -294.8f, -323.8f }, { -273.8f, -332.8f }, { -266.2f, -332.2f }, { -260.8f, -327.2f },
            { -257.8f, -317.8f }, { -258.8f, -315.2f }, { -280.8f, -289.2f }, { -283.8f, -287.8f },
            { -298.2f, -294.2f } }, -71.5f, -57.0f));
    }

    inline Arena FaerieDragonArena()
    {
        return Arena(ArenaRegion::Polygon({ { -74.8f, -59.2f }, { -54.2f, -107.2f }, { -36.8f, -121.2f },
            { -27.2f, -125.8f }, { -13.8f, -129.2f }, { 0.2f, -91.2f }, { 8.2f, -66.2f }, { 9.8f, -48.8f },
            { 3.2f, -42.2f }, { -54.2f, -21.8f }, { -66.8f, -21.8f }, { -72.8f, -37.8f } }, -75.7f, -52.2f));
    }

    // Serpentis's half of the island cavern (45 yd cap); Verdan's half beside it (ruling 23, s7 #23 A).
    inline Arena SerpentisArena()
    {
        return Arena(ArenaRegion::Polygon({ { -140.2f, -31.2f }, { -136.8f, -34.8f }, { -128.2f, -37.8f },
            { -107.2f, -41.8f }, { -101.8f, -38.8f }, { -82.8f, -16.2f }, { -80.8f, -10.2f }, { -124.8f, 19.8f },
            { -132.2f, 18.8f }, { -145.2f, 12.8f }, { -154.2f, 4.8f }, { -159.2f, -3.2f } }, -39.5f, -15.9f));
    }

    inline Arena VerdanArena()
    {
        return Arena(ArenaRegion::Polygon({ { -126.8f, 33.8f }, { -125.2f, 20.2f }, { -80.8f, -9.8f },
            { -80.2f, -9.8f }, { -45.2f, 6.2f }, { -42.2f, 11.2f }, { -54.8f, 53.8f }, { -60.8f, 64.8f },
            { -65.8f, 67.8f }, { -95.2f, 67.2f }, { -104.8f, 63.2f }, { -108.2f, 59.8f } }, -33.4f, -17.4f));
    }

    // Naralex's chamber (ground plus the wading rivers, 97% fill, s7 #18 A): Mutanus and the hard mode.
    inline Arena NaralexChamberArena()
    {
        return Arena(ArenaRegion::Polygon({ { 83.8f, 271.8f }, { 74.2f, 241.2f }, { 76.2f, 218.2f }, { 86.2f, 205.8f },
            { 110.8f, 195.2f }, { 127.8f, 196.8f }, { 147.8f, 208.8f }, { 158.8f, 228.2f }, { 156.8f, 257.8f },
            { 146.2f, 272.8f }, { 127.8f, 283.2f }, { 98.8f, 281.8f } }, -103.8f, -85.7f));
    }

    // Kresh's corridor (section 3.8): his path 273680 through the channel and the cave, 22 yd either side of the line
    // through his five points, inside the water band. A quad per leg and a disc at each point.
    inline std::array<Vec2, 5> constexpr kKreshPathPoints{ {
        { -64.4f, 319.1f }, { -33.3f, 299.3f }, { -3.6f, 229.3f }, { -16.9f, 143.1f }, { -55.8f, 93.6f } } };
    float constexpr kKreshCorridorHalfWidth = 22.f;
    float constexpr kKreshZMin = -112.f;
    float constexpr kKreshZMax = -98.f;

    inline Arena KreshArena()
    {
        Arena arena;
        for (std::size_t i = 0; i < kKreshPathPoints.size(); ++i)
        {
            Vec2 const a = kKreshPathPoints[i];
            arena.Add(ArenaRegion::Circle(a, kKreshCorridorHalfWidth, kKreshZMin, kKreshZMax));
            if (i + 1 == kKreshPathPoints.size())
                break;
            Vec2 const b = kKreshPathPoints[i + 1];
            float const dx = b.x - a.x;
            float const dy = b.y - a.y;
            float const len = std::hypot(dx, dy);
            float const nx = -dy / len * kKreshCorridorHalfWidth;
            float const ny = dx / len * kKreshCorridorHalfWidth;
            arena.Add(ArenaRegion::Polygon({ { a.x + nx, a.y + ny }, { b.x + nx, b.y + ny }, { b.x - nx, b.y - ny },
                { a.x - nx, a.y - ny } }, kKreshZMin, kKreshZMax));
        }
        return arena;
    }

    // The arena of a slot (the hard mode is Mutanus's).
    inline Arena ArenaFor(std::uint32_t slot)
    {
        switch (slot)
        {
            case BOSS_ANACONDRA:
                return AnacondraArena();
            case BOSS_COBRAHN:
                return CobrahnArena();
            case BOSS_KRESH:
                return KreshArena();
            case BOSS_PYTHAS:
                return PythasArena();
            case BOSS_SKUM:
                return SkumArena();
            case BOSS_SERPENTIS:
                return SerpentisArena();
            case BOSS_VERDAN:
                return VerdanArena();
            case BOSS_MUTANUS:
            case BOSS_WAKE_ALL:
                return NaralexChamberArena();
            case BOSS_FAERIE_DRAGON:
                return FaerieDragonArena();
            default:
                return Arena();
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The Shared Dream per lord (rulings 27, 28, 57; each Build spec's Druid's Slumber row; NM "The Shared Dream").
    // Places 0 = no limit; a dream limit of 0 = the fight (Cobrahn heroic: the portal opens at the pull and never
    // closes). The portal spot is NM's proposed spot; the Fragment stands 15 yd from the portal's arrival
    // (FangLordDream picks the floor). The boss WPs read these and never restate one (a change is a shared-file
    // request).
    // ----------------------------------------------------------------------------------------------------------------
    struct DreamPlan
    {
        std::uint32_t lord;
        Point3 portal;                  // [navmesh estimate]
        NH<std::uint32_t> places;       // 0: no limit
        std::uint32_t openMs;           // the portal's window
        NH<std::uint32_t> dreamLimitMs; // 0: the whole fight
        NH<std::uint32_t> firstMs;      // the first portal after the pull (heroic 0: at the pull)
        std::uint32_t everyMs;          // then every
    };

    std::uint32_t constexpr kPortalOpenMs = 10000;      // ruling 28
    std::uint32_t constexpr kPortalHumansFirstMs = 3000;

    inline std::array<DreamPlan, kLordCount> constexpr kDreamPlans{ {
        // S:587: 1 / 2 places; dream up to 12 / 10 s; N first 20 s, H 15 s, then every 30 s.
        { LORD_ANACONDRA, { 15.3f, 282.2f, -86.7f, 1.571f }, { 1, 2 }, kPortalOpenMs, { 12000, 10000 },
            { 20000, 15000 }, 30000 },
        // S:868: N 1 place, H no limit; N dream 20 s, H the fight; N first 15 s then every 30 s, H at the pull.
        { LORD_COBRAHN, { -136.1f, 414.4f, -71.9f, 3.142f }, { 1, 0 }, kPortalOpenMs, { 20000, 0 }, { 15000, 0 },
            30000 },
        // S:1024: 1 place; dream up to 12 s; first 15 s, then every 30 s.
        { LORD_PYTHAS, { 22.0f, -238.5f, -77.4f, 6.109f }, { 1, 1 }, kPortalOpenMs, { 12000, 12000 }, { 15000, 15000 },
            30000 },
        // S:1393: 1 / 2 places; dream up to 12 s; first 20 s, then every 30 s.
        { LORD_SERPENTIS, { -122.8f, -9.8f, -28.3f, 4.887f }, { 1, 2 }, kPortalOpenMs, { 12000, 12000 },
            { 20000, 20000 }, 30000 },
    } };

    // Mutanus's red portal by the bed (S:1762): 1 / 2 places (2 on the hard mode), dream up to 12 s, first 15 s, every
    // 30 s. D9 owns it; the numbers sit here so the four lords' and his read as one table. The spot is a placeholder
    // [derived: 4.5 yd west of the bed, inside the 100% floor ring of NM's chamber]: D9 confirms it in game.
    DreamPlan constexpr kMutanusDreamPlan{ kLordCount, { 113.4f, 244.0f, -95.5f, 4.712f }, { 1, 2 }, kPortalOpenMs,
        { 12000, 12000 }, { 15000, 15000 }, 30000 };

    // The Fragment's candidate spots: 36 bearings at 15 yd from the arrival, starting `startBearing` (the caller
    // passes a uniform random index: rule 82, RB-103) and keeping the first on floor.
    std::uint32_t constexpr kFragmentBearings = 36;

    inline Vec2 FragmentCandidate(Vec2 arrival, std::uint32_t index)
    {
        float const bearing = float(index % kFragmentBearings) * (2.f * 3.14159265f / float(kFragmentBearings));
        return { arrival.x + std::cos(bearing) * kFragmentFromArrivalYd,
            arrival.y + std::sin(bearing) * kFragmentFromArrivalYd };
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Health (section 3.6, s7 #5 A: normal x2.0 of the spec on the class and level base; heroic at the spec's numbers,
    // the +25% already in them). Normal = the engine's ceil(base x HealthModifier) of S0's bindings on
    // creature_classlevelstats basehp0 (warrior 1: 449 at 19, 484 at 20; paladin 2: 433 at 20; SELECT 2026-12-08);
    // heroic = H's overrides. A boss WP reads these and never restates one.
    // ----------------------------------------------------------------------------------------------------------------
    struct ReferenceRow
    {
        std::uint32_t nonTank;
        std::uint32_t tank;
    };
    ReferenceRow constexpr kReferenceNormal20{ 1300, 1290 };
    ReferenceRow constexpr kReferenceNormal19{ 1250, 1238 };    // the rare [derived]
    ReferenceRow constexpr kReferenceHeroic{ 4120, 4110 };      // BM MapLevels "43h:60" (s7 #4 A)

    std::uint32_t constexpr kBaseHealthWarrior19 = 449;
    std::uint32_t constexpr kBaseHealthWarrior20 = 484;
    std::uint32_t constexpr kBaseHealthPaladin20 = 433;
    std::uint32_t constexpr kBaseHealthWarrior60 = 3052;
    std::uint32_t constexpr kBaseHealthPaladin60 = 2442;

    namespace Health
    {
        NH<std::uint32_t> constexpr kAnacondra{ 28000, 420000 };
        NH<std::uint32_t> constexpr kKresh{ 35000, 350000 };
        NH<std::uint32_t> constexpr kCobrahn{ 32000, 200000 };      // normal: the shared pool; heroic: each body
        NH<std::uint32_t> constexpr kPythas{ 27000, 380000 };
        NH<std::uint32_t> constexpr kSkum{ 30000, 340000 };          // R-C7 (CLEAR5): heroic was 400,000
        NH<std::uint32_t> constexpr kFaerieDragon{ 16000, 235000 };
        NH<std::uint32_t> constexpr kSerpentis{ 20000, 220000 };    // gap 10: a guess, set from the clears
        NH<std::uint32_t> constexpr kSerpentisPet{ 2000, 40000 };
        NH<std::uint32_t> constexpr kVerdan{ 34000, 430000 };
        NH<std::uint32_t> constexpr kMutanus{ 38000, 500000 };
        std::uint32_t constexpr kWakeAll = 800000;
        NH<std::uint32_t> constexpr kNightmareEctoplasm{ 600, 12000 };
        std::uint32_t constexpr kWakeAllEctoplasm = 15000;
    }

    // The normal HealthModifier of each boss's S0 binding (DT `boss_columns`): built / base, two decimals.
    namespace HealthModifier
    {
        float constexpr kAnacondra = 64.67f;        // 28,003 on 433
        float constexpr kKresh = 72.32f;            // 35,003 on 484
        float constexpr kCobrahn = 73.91f;          // 32,004 on 433
        float constexpr kPythas = 62.36f;           // 27,002 on 433
        float constexpr kSkum = 61.99f;             // 30,004 on 484
        float constexpr kFaerieDragon = 35.64f;     // 16,003 on 449 (level 19)
        float constexpr kSerpentis = 46.19f;        // 20,001 on 433
        float constexpr kVerdan = 70.25f;           // 34,001 on 484
        float constexpr kMutanus = 78.52f;          // 38,004 on 484
    }

    // Section 3.5 rule 81: no hit under a 1.5 s warning on normal (bosses at 20).
    std::uint32_t constexpr kWarningFloorMs = 1500;

    // ----------------------------------------------------------------------------------------------------------------
    // The instance save string (section 3.2 item 1): header "WCR" (new; the stock script saved five plain numbers with
    // no header, which go to the legacy reader), the 10 boss states, then the extras. New fields go in as new extras
    // (an older save loads them as 0, so every extra's 0 is its fresh value: the Fragments store damage, not health).
    // ----------------------------------------------------------------------------------------------------------------
    char constexpr kSaveHeader[] = "WCR";

    enum SaveExtra : std::size_t
    {
        EXTRA_AWAKENING         = 0,
        EXTRA_FRAGMENT_KILLED   = 1,
        EXTRA_FRAGMENT_LOST     = 2,
        EXTRA_FRAGMENT_DAMAGE   = 3,    // 3 to 6, by FangLord
        EXTRA_HARD_MODE         = 7,
        EXTRA_RARE_ROLL         = 8,
        EXTRA_DREAM_LOOK        = 9,
    };
    std::size_t constexpr kSaveExtraCount = 10;

    struct WcSave
    {
        BossStates states{};
        std::uint32_t awakening = AWAKE_IDLE;
        Fragments fragments;
        std::uint32_t hardMode = 0;
        std::uint32_t rareRoll = DungeonKit::Roll::Unrolled;
        std::uint32_t dreamLook = 0;
        bool legacy = false;                // read from a stock five-number save
    };

    inline std::string FormatWcSave(WcSave const& s)
    {
        std::vector<std::uint32_t> const states(s.states.begin(), s.states.end());
        std::vector<std::uint32_t> extras(kSaveExtraCount, 0);
        extras[EXTRA_AWAKENING] = s.awakening;
        extras[EXTRA_FRAGMENT_KILLED] = s.fragments.killed;
        extras[EXTRA_FRAGMENT_LOST] = s.fragments.lost;
        for (std::uint32_t lord = 0; lord < kLordCount; ++lord)
            extras[EXTRA_FRAGMENT_DAMAGE + lord] = s.fragments.damage[lord];
        extras[EXTRA_HARD_MODE] = s.hardMode;
        extras[EXTRA_RARE_ROLL] = s.rareRoll;
        extras[EXTRA_DREAM_LOOK] = s.dreamLook;
        return DungeonKit::FormatStates(kSaveHeader, states, extras);
    }

    // The states a completed-encounter mask records (DONE): slots 0 to 7 are the DBC bits.
    inline void ApplyEncounterMask(std::uint32_t mask, BossStates& states)
    {
        for (std::uint32_t slot = 0; slot < kEncounterBossCount; ++slot)
            if (mask & (1u << slot))
                states[slot] = State::Done;
    }

    // One consistent run (states already through SanitizeLoadedState). `heroic`: the instance's difficulty (the
    // Fragments, the flag and the kill slot exist on heroic only).
    inline void SanitizeWcSave(WcSave& s, bool heroic)
    {
        Fragments& f = s.fragments;
        f.killed &= kLordMaskAll;
        f.lost &= kLordMaskAll & ~f.killed;
        if (!heroic)
            f = Fragments{};
        for (std::uint32_t lord = 0; lord < kLordCount; ++lord)
        {
            if (f.killed & LordBit(lord))
                f.damage[lord] = kFragmentHealth;
            else
            {
                f.damage[lord] = std::min(f.damage[lord], kFragmentHealth - 1);
                // A lord DONE with his Fragment not killed lost it (a restart between his death and the save).
                if (heroic && s.states[kLordSlot[lord]] == State::Done)
                    f.lost |= LordBit(lord);
            }
        }
        s.hardMode = (heroic && s.hardMode) ? 1 : 0;
        bool const killed = s.states[BOSS_MUTANUS] == State::Done && s.hardMode
            && s.states[BOSS_WAKE_ALL] == State::Done;
        s.states[BOSS_WAKE_ALL] = killed ? State::Done : State::NotStarted;
        s.awakening = AwakeningSettled(FangLordsDone(s.states), s.states[BOSS_MUTANUS]);
        s.rareRoll = DungeonKit::SanitizeLoadedRoll(s.rareRoll);
        if (s.dreamLook >= kDreamLookCount)
            s.dreamLook = 0;
    }

    // The stock save (instance_wailing_caverns.cpp: no SetHeaders, no boss states, then "cobrahn pythas anacondra
    // serpentis mutanus"; FS 1.1): a value of 3 (DONE) marks the alias's slot DONE (0 Cobrahn -> slot 1, 1 Pythas -> 3,
    // 2 Anacondra -> 0, 3 Serpentis -> 5, 4 Mutanus -> 7); the completed-encounter mask the engine kept marks its slots
    // DONE too (the corpses and the lockout agree). Everything else starts fresh. False on anything else.
    inline bool ReadStockSave(std::string const& in, std::uint32_t encounterMask, WcSave& out)
    {
        std::vector<std::uint32_t> fields;
        if (!DungeonKit::ReadSaveFields(in, "", 5, 5, fields))
            return false;
        // A save of this script with a missing header reads as numbers too: the stock one is exactly five values.
        std::vector<std::uint32_t> more;
        if (DungeonKit::ReadSaveFields(in, "", 6, 6, more))
            return false;
        out = WcSave{};
        out.legacy = true;
        for (std::size_t i = 0; i < kStockDataSlot.size(); ++i)
            if (fields[i] == State::Done)
                out.states[kStockDataSlot[i]] = State::Done;
        ApplyEncounterMask(encounterMask, out.states);
        return true;
    }

    // Reads this script's "W C R" string or the stock five numbers; `encounterMask` is the instance's
    // completed-encounter mask (Map::CreateInstanceScript sets it before Load), applied to a stock save only. False on
    // anything else.
    inline bool ParseWcSave(std::string const& in, WcSave& out, bool heroic, std::uint32_t encounterMask = 0)
    {
        out = WcSave{};
        DungeonKit::StateSave raw;
        bool stock = false;
        WcSave stockSave;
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
            out.awakening = raw.extras[EXTRA_AWAKENING];
            out.fragments.killed = raw.extras[EXTRA_FRAGMENT_KILLED];
            out.fragments.lost = raw.extras[EXTRA_FRAGMENT_LOST];
            for (std::uint32_t lord = 0; lord < kLordCount; ++lord)
                out.fragments.damage[lord] = raw.extras[EXTRA_FRAGMENT_DAMAGE + lord];
            out.hardMode = raw.extras[EXTRA_HARD_MODE];
            out.rareRoll = raw.extras[EXTRA_RARE_ROLL];
            out.dreamLook = raw.extras[EXTRA_DREAM_LOOK];
        }
        for (std::size_t i = 0; i < kBossCount; ++i)
            out.states[i] = raw.states[i];
        SanitizeWcSave(out, heroic);
        return true;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // A DONE slot stays DONE (RB-63; BossAI::_Reset writes NOT_STARTED on every reset): the instance refuses any change
    // out of DONE but the GM's `boss` command.
    // ----------------------------------------------------------------------------------------------------------------
    constexpr bool BossStateChangeAllowed(std::uint32_t current, std::uint32_t wanted, bool gm)
    {
        return gm || current != State::Done || wanted == State::Done;
    }

    // A slot's state, TO_BE_DECIDED read as NOT_STARTED (before the first Update settles it).
    constexpr std::uint32_t SettledSlotState(std::uint32_t state)
    {
        return state == State::ToBeDecided ? State::NotStarted : state;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Section 3.5 rule 29 (LESSONS L1): every boss calls WailingCavernsRework::NoAssist(me) (WailingCavernsKit.h) each
    // UpdateAI, before UpdateVictim. The files of the boss WPs (host-tested: each `struct boss_` in a listed file that
    // exists calls it; every boss_*.cpp of the folder is listed). A WP renaming its file asks for the change here.
    // ----------------------------------------------------------------------------------------------------------------
    inline std::array<char const*, 9> constexpr kBossFiles{ {
        "boss_lady_anacondra_rework.cpp", "boss_kresh_rework.cpp", "boss_lord_cobrahn_rework.cpp",
        "boss_lord_pythas_rework.cpp", "boss_skum_rework.cpp", "boss_deviate_faerie_dragon_rework.cpp",
        "boss_lord_serpentis_rework.cpp", "boss_verdan_the_everliving_rework.cpp",
        "boss_mutanus_the_devourer_rework.cpp",
    } };

    // The ScriptNames S0 binds (DT boss_columns), by slot 0 to 8.
    inline std::array<char const*, 9> constexpr kBossScriptNames{ {
        "boss_lady_anacondra_rework", "boss_lord_cobrahn_rework", "boss_kresh_rework", "boss_lord_pythas_rework",
        "boss_skum_rework", "boss_lord_serpentis_rework", "boss_verdan_the_everliving_rework",
        "boss_mutanus_the_devourer_rework", "boss_deviate_faerie_dragon_rework",
    } };
    char constexpr kDiscipleScriptName[] = "npc_disciple_of_naralex_rework";
    char constexpr kNaralexScriptName[] = "npc_naralex_rework";
}

#endif
