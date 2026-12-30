/*
 * mod-dungeon-bosses, Sunken Temple (map 109): the shared ids, boss slots, data ids, the two Finder sections, the
 * instance's pure rules (the statue puzzle, both hard mode triggers, the Idol, the Shade's gate), the measured points,
 * rooms, health, the buffed-hit and throw helpers' pure halves (P3, P4, P7) and the save string of the Sunken Temple
 * build (.agents/plans/sunken-temple-build/sunken-temple-build.HANDOFF.md sections 3.2, 3.3, 3.5 to 3.8, 3.11 and the
 * user's rulings in section 10; build spec docs/dungeons/sunken-temple-rework.md, whose later rulings win).
 *
 * Pure: no engine headers (only the shared kit's pure DungeonKit*.h), so every <Boss>Logic.h and its host test can
 * include it. Engine glue: SunkenTempleShared.h (the helpers); KT-ST's SunkenTempleKit.h (DefenderPowers, the two
 * worlds) and the shared kit (src/Kit/) under all of it.
 *
 * Ownership: this file belongs to WP-S0 until it reports, then to the orchestrator. A boss WP keeps its spell ids
 * (inside its slice below), its script-local enums and its tuning (`namespace Tune`) in its own <Boss>Logic.h, and
 * asks for a change here in its report ("Shared-file request"). The gear stage's files (sunken_temple_items.cpp,
 * sunken_temple_hard_mode_items.cpp, SunkenTempleItems{Logic,Common,Engine}.h, SunkenTempleHardModeItemsLogic.h) are
 * not this build's.
 *
 * Mirrored stock code (AGENTS.md credit rule): the stock instance (src/server/scripts/EasternKingdoms/SunkenTemple/
 * instance_sunken_temple.cpp and sunken_temple.h, untouched; Kitzunu, Kargatum, Francesco Borzi, Yehonal,
 * Winfidonarleyan, Benjamin Jackson and others, see the STAGE-S0 report) defines the rules carried here: the save
 * "S T R <Atal'alarion> <Jammal'an> <the Hakkar event> <statue phase> <Defenders killed>" (read as a legacy string),
 * the statue lights (148937 over a lit statue, the statue made unselectable), the Shade made unselectable until
 * Jammal'an dies, the Idol of Hakkar 148838 at the stock point (made selectable once Atal'alarion is DONE) and the
 * statue punishments of the stock SmartAI (148830 / 148833 Atal'ai Poison 18949, 148831 / 148834 Dark Energy 18948,
 * 148832 / 148835 Flame of Hakkar 12354).
 *
 * Frame: +x is north, +y is west (WoW's own). DB positions are exact ([DB]); every other point and room is [navmesh
 * estimate] (NAVMESH-REPORT sections 4 to 9) or [derived]. Rooms are boxes or capped boxes with about 1 yd of margin
 * and a z band round the floor; a boss WP that needs a tighter pick area cuts its own in its Logic header. The
 * playtest checks the edges with `.dbtest sunk where` and .gps.
 */

#ifndef MOD_DUNGEON_BOSSES_SUNKEN_TEMPLE_REWORK_H
#define MOD_DUNGEON_BOSSES_SUNKEN_TEMPLE_REWORK_H

#include "DungeonKitArena.h"
#include "DungeonKitMath.h"
#include "DungeonKitState.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace SunkenTempleRework
{
    using DungeonKit::Arena;
    using DungeonKit::ArenaRegion;
    using DungeonKit::NH;
    using DungeonKit::Vec2;

    std::uint32_t constexpr kMapSunkenTemple = 109;
    // The stock instance name (section 3.1): modules load after the core scripts, and a database-bound script
    // registered later under the same name replaces the earlier one, so instance_template 109 is untouched.
    char constexpr kInstanceScriptName[] = "instance_sunken_temple";
    // `.dbtest sunk <key> <subcommand>`: the kit shell's command name, nested under the shared `.dbtest` root.
    char constexpr kTestCommand[] = "dbtest sunk";
    // DungeonKit::LogMechanic(kLogDungeon, "<key>", "<mechanic>", ...) = "sunken-temple-build <key> <mechanic>".
    char constexpr kLogDungeon[] = "sunken-temple-build";

    // ----------------------------------------------------------------------------------------------------------------
    // Boss slots (InstanceScript::SetBossNumber(kBossCount)). Slots 0 to 8 are the DungeonEncounter rows in bit order
    // (the client's lockout list, the completed-encounter mask; bit 4 has no row), then the six statue Defenders (no
    // encounter rows: the RFK mini-boss shape, slot 9 + statue - 1), then the two hard mode kills. The order is fixed:
    // the save string stores the states by position.
    // ----------------------------------------------------------------------------------------------------------------
    enum SunkenTempleBosses : std::uint32_t
    {
        SLOT_ATALALARION    = 0,    // D7 (D7H), encounter 485 (the optional wing)
        SLOT_DREAMSCYTHE    = 1,    // D1, encounter 486 (the ring)
        SLOT_WEAVER         = 2,    // D2, encounter 487 (the ring's end: LFG 341)
        SLOT_JAMMALAN       = 3,    // D4, encounter 488: Jammal'an and Ogom, DONE at the second death (rule 149)
        SLOT_UNUSED         = 4,    // bit 4: no DungeonEncounter row (stays NOT_STARTED)
        SLOT_MORPHAZ        = 5,    // D3, encounter 490 (the pair)
        SLOT_HAZZAS         = 6,    // D3, encounter 491 (the pair)
        SLOT_AVATAR         = 7,    // D5, encounter 492
        SLOT_SHADE          = 8,    // D6 (D6H), encounter 493 (the main level's end: LFG 28)
        SLOT_DEFENDER_FIRST = 9,    // D8: statue 1's Defender (Gasher) .. statue 6's (Mijan)
        SLOT_DEFENDER_LAST  = 14,
        SLOT_HM_SHADE       = 15,   // Wake the Dreamer's kill (the instance writes it, D6H never does)
        SLOT_HM_ATALALARION = 16,   // The Wardens Return's kill (the instance writes it, D7H never does)
    };
    std::uint32_t constexpr kBossCount = 17;
    std::uint32_t constexpr kEncounterSlotCount = 9;        // slots 0 to 8 = completed-mask bits 0 to 8
    std::uint32_t constexpr kStatueCount = 6;

    inline std::array<char const*, kBossCount> constexpr kBossNames{ {
        "Atal'alarion", "Dreamscythe", "Weaver", "Jammal'an and Ogom", "(unused)", "Morphaz", "Hazzas",
        "Avatar of Hakkar", "Shade of Eranikus", "Gasher", "Zul'Lor", "Zolo", "Loro", "Hukku", "Mijan",
        "Wake the Dreamer", "The Wardens Return",
    } };

    // The `.dbtest sunk boss <key>` names, by slot (the boss tables' keys are below).
    inline std::array<char const*, kBossCount> constexpr kSlotKeys{ {
        "atalalarion", "dreamscythe", "weaver", "jammalan", "unused", "morphaz", "hazzas", "avatar", "shade",
        "gasher", "zullor", "zolo", "loro", "hukku", "mijan", "shade-hardmode", "atal-hardmode",
    } };

    // The log keys ("sunken-temple-build <key> ...") and the `.dbtest sunk <key>` boss tables (one table per key, each
    // registered by its WP's AddSC_; S0's own keys are status, statues, boss, go, where, slot and reset).
    char constexpr kKeyDreamscythe[] = "dreamscythe";       // D1
    char constexpr kKeyWeaver[] = "weaver";                 // D2
    char constexpr kKeyPair[] = "pair";                     // D3: Morphaz and Hazzas
    char constexpr kKeyJammalan[] = "jammalan";             // D4: Jammal'an and Ogom
    char constexpr kKeyAvatar[] = "avatar";                 // D5
    char constexpr kKeyShade[] = "shade";                   // D6 (+ `hardmode`, S0's handler)
    char constexpr kKeyShadeHardMode[] = "shadehm";         // D6H: Wake the Dreamer
    char constexpr kKeyAtalalarion[] = "atal";              // D7 (+ `hardmode`, S0's handler)
    char constexpr kKeyAtalHardMode[] = "atalhm";           // D7H: The Wardens Return
    char constexpr kKeyDefenders[] = "defenders";           // D8: the six statue Defenders
    char constexpr kKeyInstance[] = "instance";             // the instance's own lines

    // The DungeonEncounter rows by slot (FACTS-STOCK 4; stock 485 to 493, 489 unused). The heroic copies 1193 to 1200
    // are WP-H's (positional, section 3.3).
    inline std::array<std::uint32_t, kEncounterSlotCount> constexpr kEncounterNormal{ { 485, 486, 487, 488, 0, 490,
        491, 492, 493 } };
    std::uint32_t constexpr kEncounterHeroicFirst = 1193;
    std::uint32_t constexpr kEncounterHeroicLast = 1200;
    std::uint32_t constexpr kMapDifficultyHeroic = 1019;
    std::uint32_t constexpr kAccessRequirementHeroic = 141;

    // The client's lockout order (section 4.1 S0 bullet: the eight rows in walking order). DungeonEncounter OrderIndex
    // by slot: Dreamscythe 1000, Weaver 2000, the Avatar 7000 and the Shade 8000 are the stock values (left
    // undeclared: Weaver's row ends Finder 341); source/world/dungeons/sunken_temple.py repoints the other four
    // (lib/test_sunk_npcs.py pins both).
    inline std::array<std::uint32_t, kEncounterSlotCount> constexpr kOrderIndex{ { 9000, 1000, 2000, 3000, 0, 1250,
        1500, 7000, 8000 } };

    // ----------------------------------------------------------------------------------------------------------------
    // The two Finder sections (ruling 13; rule 143: each stands alone, no rule reads another section's state). The
    // optional wing (the statues, the Defenders and Atal'alarion) belongs to the main level.
    // ----------------------------------------------------------------------------------------------------------------
    enum SunkenTempleSection : std::uint32_t
    {
        SECTION_RING        = 0,    // the ring: Dreamscythe, the pair, Weaver (B-first, section 7 #6 A)
        SECTION_MAIN        = 1,    // the main level: Jammal'an and Ogom, the Avatar, the Shade; the wing
    };
    std::uint32_t constexpr kSectionCount = 2;
    inline std::array<char const*, kSectionCount> constexpr kSectionNames{ { "The ring", "The main level" } };
    inline std::array<std::uint32_t, kSectionCount> constexpr kSectionLfgNormal{ { 341, 28 } };
    inline std::array<std::uint32_t, kSectionCount> constexpr kSectionLfgHeroic{ { 343, 342 } };      // WP-H
    inline std::array<std::uint32_t, kSectionCount> constexpr kSectionEnd{ { SLOT_WEAVER, SLOT_SHADE } };

    constexpr std::uint32_t SectionOfSlot(std::uint32_t slot)
    {
        switch (slot)
        {
            case SLOT_DREAMSCYTHE:
            case SLOT_WEAVER:
            case SLOT_MORPHAZ:
            case SLOT_HAZZAS:
                return SECTION_RING;
            default:
                return SECTION_MAIN;
        }
    }

    // The route inside each section (section 3.12, DC's order).
    inline std::array<std::uint32_t, 4> constexpr kRouteRing{ { SLOT_DREAMSCYTHE, SLOT_MORPHAZ, SLOT_HAZZAS,
        SLOT_WEAVER } };
    inline std::array<std::uint32_t, 3> constexpr kRouteMain{ { SLOT_JAMMALAN, SLOT_AVATAR, SLOT_SHADE } };

    // ----------------------------------------------------------------------------------------------------------------
    // InstanceScript::SetData / GetData ids. The stock ids (0, 1, 2, 10, 11, 12) are answered for a kept stock reader
    // (FS 1.3); a Set on them is ignored, except a stock Hakkar-event write (2), kept for its readers until D5 drops
    // them. The build's start at 100. A Set the rules refuse is logged and ignored.
    // ----------------------------------------------------------------------------------------------------------------
    enum SunkenTempleData : std::uint32_t
    {
        // Stock (sunken_temple.h), read only
        DATA_STOCK_ATAL_ALARION     = 0,    // 3 once slot 0 is DONE
        DATA_STOCK_JAMMAL_AN        = 1,    // 3 once slot 3 is DONE
        DATA_STOCK_HAKKAR_EVENT     = 2,    // slot 7's state (a stock write is mirrored until slot 7 decides)
        DATA_STOCK_STATUES          = 10,   // the puzzle step 0 to 6
        DATA_STOCK_DEFENDER_KILLED  = 11,   // the Defenders DONE, 0 to 6
        DATA_STOCK_ERANIKUS_FIGHT   = 12,   // 0 (the dragonkin pull is dropped, FF F2)

        DATA_STATUE_STEP            = 100,  // Get: the puzzle step 0 to 6 (saved)
        DATA_DEFENDERS_DEAD         = 101,  // Get: the Defenders-dead mask (bit i = statue i + 1)
        DATA_SHADE_HM_ARMED         = 102,  // Get: the Wake the Dreamer flag (saved; survives wipes)
        DATA_SHADE_HM_PULL          = 103,  // Get: 1 while the Shade's current pull is the hard mode (not saved)
        DATA_ATAL_HM_ARMED          = 104,  // Get: The Wardens Return flag (saved; armed until he dies)
        DATA_ATAL_HM_PULL           = 105,  // Get: 1 while Atal'alarion's current pull is the hard mode (not saved)
        DATA_SHADE_SELECTABLE       = 106,  // Get: 1 once slot 3 is DONE (the Shade's gate, rule 144)
        DATA_IDOL_SHOWN             = 107,  // Get: 1 while the Idol of Hakkar is out (slot 0 DONE)
        DATA_SHADE_HM_OPEN          = 108,  // Get: 1 while the Essence Font's option may show (heroic, Shade free)

        // SetGuidData(DATA_SHADE_HM_TOGGLE, the player's guid): the Essence Font's gossip (D6H) toggles the flag. The
        // instance checks ShadeHardModeCheck again (no other caller arms past the rules).
        DATA_SHADE_HM_TOGGLE        = 110,
        // SetGuidData(DATA_STATUE_USE_BASE + statue, the player's guid): a click on statue 1 to 6 (S0's
        // go_sunk_atalai_statue); the instance runs UseStatue (121 to 126).
        DATA_STATUE_USE_BASE        = 120,

        // GM test commands (.dbtest sunk; never sent by a boss)
        DATA_GM_SLOT                = 190,  // Set((slot << 8) | state): past the DONE-stays-DONE rule
        DATA_GM_SHADE_HM            = 191,  // Set(0 | 1): the Wake the Dreamer flag (heroic only to arm)
        DATA_GM_ATAL_HM             = 192,  // Set(0 | 1): The Wardens Return flag (heroic only to arm)
        DATA_GM_RESET               = 193,  // Set(1): every slot NOT_STARTED, both flags and the puzzle cleared
        DATA_GM_STATUE_STEP         = 194,  // Set(0 to 6): the puzzle step (the lights follow)
    };

    // InstanceScript::GetGuidData ids. The spawned slot units come from LoadObjectData (kGuidBossBase + slot; the
    // Avatar 207 is summoned, so never ObjectData: the instance tracks it by guid).
    std::uint32_t constexpr kGuidBossBase = 200;            // + slot: 200 to 214 (Jammal'an is 203)
    std::uint32_t constexpr kGuidOgom = 220;
    std::uint32_t constexpr kGuidIdol = 221;                // the Idol of Hakkar the instance summons
    std::uint32_t constexpr kGuidShadeHmArmer = 222;        // the player who armed Wake the Dreamer (may be offline)
    std::uint32_t constexpr kGuidAtalHmArmer = 223;         // the player who lit the sixth statue on heroic
    std::uint32_t constexpr kGuidEssenceFont = 224;         // GO 148512 (DB spawn)
    std::uint32_t constexpr kGuidAltar = 225;               // GO 148836 (DB spawn)
    std::uint32_t constexpr kGuidStatueBase = 230;          // + statue - 1: GO 148830 .. 148835 (230 to 235)

    // ----------------------------------------------------------------------------------------------------------------
    // Creatures, objects and spells
    // ----------------------------------------------------------------------------------------------------------------
    enum SunkenTempleCreatures : std::uint32_t
    {
        // Stock bosses (each bound by S0's DT stub to its rework script)
        NPC_ATALALARION             = 8580,     // boss_atalalarion_rework (D7, D7H)
        NPC_DREAMSCYTHE             = 5721,     // boss_dreamscythe_rework (D1)
        NPC_WEAVER                  = 5720,     // boss_weaver_rework (D2)
        NPC_JAMMALAN                = 5710,     // boss_jammalan_rework (D4)
        NPC_OGOM                    = 5711,     // boss_ogom_rework (D4)
        NPC_MORPHAZ                 = 5719,     // boss_morphaz_rework (D3)
        NPC_HAZZAS                  = 5722,     // boss_hazzas_rework (D3)
        NPC_AVATAR_OF_HAKKAR        = 8443,     // boss_avatar_of_hakkar_rework (D5; summoned, never spawned)
        NPC_SHADE_OF_ERANIKUS       = 5709,     // boss_shade_of_eranikus_rework (D6, D6H)
        // The statue Defenders (D8; boss_atalai_defender_rework), statue 1 to 6 (section 7 #8 A: the chain order)
        NPC_GASHER                  = 5713,
        NPC_ZULLOR                  = 5716,
        NPC_ZOLO                    = 5712,
        NPC_LORO                    = 5714,
        NPC_HUKKU                   = 5715,
        NPC_MIJAN                   = 5717,

        // Stock units the skeleton touches
        NPC_ATALAI_DEATHWALKER      = 5271,     // IMMUNE_TO_PC cleared at create (FS flag 11)
        NPC_ATALAI_HIGH_PRIEST      = 5273,     // IMMUNE_TO_PC cleared at create (FS flag 11)
        NPC_ATALAI_PRIEST           = 5269,     // spawn 39745 (P030): IMMUNE_TO_PC cleared at create (R-1 FW M1)
        NPC_MUMMIFIED_ATALAI        = 5263,
        // Map-109 copies of the two entries shared with map 0 (R-1 ruling 3 C; kCreaturesHeroicClones): the four kept
        // lair spawns name them, so their heroic bodies are level 60; on normal they are the stock units.
        NPC_MUMMIFIED_ATALAI_CLONE  = 302225,   // spawns 39828, 39833, 39840
        NPC_ATALAI_PRIEST_CLONE     = 302226,   // spawn 39745
        NPC_SHADE_OF_HAKKAR         = 8440,     // the stock event's caster (D5's)
        NPC_MALFURION_STORMRAGE     = 15362,    // at_malfurion_stormrage (stock, kept: trigger 4016)

        // S0 / KT-ST units (kCreaturesS0 302120-302124)
        NPC_SLEEPING_DREAMER        = 302124,   // KT-ST's DreamStandIns stand-in (D3: StandInSpec::entry)
    };

    enum SunkenTempleObjects : std::uint32_t
    {
        GO_ATALAI_STATUE_FIRST      = 148830,   // statue 1 .. statue 6 = 148830 .. 148835 (go_sunk_atalai_statue)
        GO_ATALAI_STATUE_LAST       = 148835,
        GO_ALTAR_OF_HAKKAR          = 148836,   // the Altar (its SmartAI shows the puzzle order; the S0 rev reorders)
        GO_IDOL_OF_HAKKAR           = 148838,   // at Atal'alarion's death on every difficulty (rule 161)
        GO_ATALAI_LIGHT             = 148937,   // over a lit statue (stock)
        GO_ATALAI_LIGHT_SMALL       = 148883,   // the Altar's order lights (stock SmartAI)
        GO_FORCEFIELD               = 149431,   // spawn 268932: hidden by the S0 rev (spawnMask 0)
        GO_ESSENCE_FONT             = 148512,   // spawn 14724: go_essence_font_wake (D6H's trigger)
        GO_AVATAR_FOCUS             = 301620,   // D5's start object (D5 owns 301620-301622)
        GO_SEAL_LIGHT_FIRST         = 301623,   // D7's six seal lights 301623 .. 301628 (if not decals)
        GO_SEAL_LIGHT_LAST          = 301628,
        GO_FONT_TWIN                = 301629,   // D6H's fallback twin of the font (section 7 #3 A)
    };

    // The statue punishments of the stock SmartAI (smart_scripts 148830-148835 id 3, cast on the invoker). Stock ids:
    // the statues are not a boss (rule 15 copies a boss's kept spells), and the rev keeps the stock look.
    enum SunkenTempleSpells : std::uint32_t
    {
        SPELL_ATALAI_POISON         = 18949,    // statues 1 and 4
        SPELL_DARK_ENERGY           = 18948,    // statues 2 and 5
        SPELL_FLAME_OF_HAKKAR       = 12354,    // statues 3 and 6
        // Encounter 488's credit (section 7 #5 A, rule 149): a server-side DUMMY never cast (DT
        // source/npcs/sunken_temple/instance.py); the instance credits it at slot 3 DONE (CreditEncounterBySpell)
        // and sunken_temple.py repoints row 488 to it (creditType 1).
        SPELL_JAMMALAN_CREDIT       = 224500,
    };

    struct IdSlice
    {
        std::uint32_t first;
        std::uint32_t last;

        constexpr bool Contains(std::uint32_t id) const { return id >= first && id <= last; }
        constexpr std::uint32_t Size() const { return last - first + 1; }
    };

    // Spells (section 3.3; ids.yaml `sunken_temple`). A WP mints only inside its own slice.
    IdSlice constexpr kSpellsReservation{ 223600, 224599 };
    IdSlice constexpr kSpellsDreamscythe{ 223600, 223679 };     // D1
    IdSlice constexpr kSpellsWeaver{ 223680, 223759 };          // D2
    IdSlice constexpr kSpellsPair{ 223760, 223859 };            // D3
    IdSlice constexpr kSpellsJammalan{ 223860, 223959 };        // D4
    IdSlice constexpr kSpellsAvatar{ 223960, 224059 };          // D5
    IdSlice constexpr kSpellsShade{ 224060, 224159 };           // D6
    IdSlice constexpr kSpellsShadeHardMode{ 224160, 224239 };   // D6H
    IdSlice constexpr kSpellsAtalalarion{ 224240, 224309 };     // D7
    IdSlice constexpr kSpellsDefenders{ 224310, 224369 };       // D8
    IdSlice constexpr kSpellsAtalHardMode{ 224370, 224449 };    // D7H
    IdSlice constexpr kSpellsShared{ 224450, 224499 };          // S0 and KT-ST helpers, copies (the orchestrator)
    IdSlice constexpr kSpellsInstance{ 224500, 224559 };        // the instance (S0: 224500-224509) and Q
    IdSlice constexpr kSpellsSpare{ 224560, 224599 };           // ask the orchestrator

    inline std::array<IdSlice, 13> constexpr kSpellSlices{ {
        kSpellsDreamscythe, kSpellsWeaver, kSpellsPair, kSpellsJammalan, kSpellsAvatar, kSpellsShade,
        kSpellsShadeHardMode, kSpellsAtalalarion, kSpellsDefenders, kSpellsAtalHardMode, kSpellsShared,
        kSpellsInstance, kSpellsSpare,
    } };

    // Creatures (section 3.3) by owner.
    IdSlice constexpr kCreaturesReservation{ 302120, 302239 };
    IdSlice constexpr kCreaturesS0{ 302120, 302124 };           // S0 / KT-ST stand-ins
    IdSlice constexpr kCreaturesDreamscythe{ 302125, 302129 };  // D1
    IdSlice constexpr kCreaturesWeaver{ 302130, 302134 };       // D2
    IdSlice constexpr kCreaturesPair{ 302135, 302144 };         // D3
    IdSlice constexpr kCreaturesJammalan{ 302145, 302149 };     // D4
    IdSlice constexpr kCreaturesAvatar{ 302150, 302159 };       // D5
    IdSlice constexpr kCreaturesShade{ 302160, 302174 };        // D6
    IdSlice constexpr kCreaturesShadeHardMode{ 302175, 302189 };    // D6H
    IdSlice constexpr kCreaturesAtalalarion{ 302190, 302194 };  // D7
    IdSlice constexpr kCreaturesAtalHardMode{ 302195, 302209 }; // D7H: six pit Defenders and their adds
    IdSlice constexpr kCreaturesDefenders{ 302210, 302219 };    // D8: Guardians, ward, totem, skeleton
    IdSlice constexpr kCreaturesQuests{ 302220, 302224 };       // Q
    IdSlice constexpr kCreaturesHeroicClones{ 302225, 302229 }; // F-1a: the lair's map-109 copies (ruling 3 C)
    IdSlice constexpr kCreaturesSpare{ 302230, 302239 };        // ask the orchestrator

    inline std::array<IdSlice, 14> constexpr kCreatureSlices{ {
        kCreaturesS0, kCreaturesDreamscythe, kCreaturesWeaver, kCreaturesPair, kCreaturesJammalan, kCreaturesAvatar,
        kCreaturesShade, kCreaturesShadeHardMode, kCreaturesAtalalarion, kCreaturesAtalHardMode, kCreaturesDefenders,
        kCreaturesQuests, kCreaturesHeroicClones, kCreaturesSpare,
    } };

    IdSlice constexpr kGameObjectsReservation{ 301620, 301649 };
    IdSlice constexpr kGameObjectsAvatar{ 301620, 301622 };     // D5 (the start object)
    IdSlice constexpr kGameObjectsAtalalarion{ 301623, 301628 };    // D7 (six seal lights)
    IdSlice constexpr kGameObjectsShadeHardMode{ 301629, 301629 };  // D6H (the font's fallback twin)
    IdSlice constexpr kGameObjectsQuests{ 301630, 301639 };     // Q: 301630 the map-109 tablet chest (F-Q)
    IdSlice constexpr kGameObjectsSpare{ 301640, 301649 };
    IdSlice constexpr kSpellVisualsReservation{ 94210, 94259 }; // WP V
    IdSlice constexpr kDisplaysReservation{ 90430, 90439 };     // none needed (VR 1)

    // Drill tags (section 3.9; 1400-1599).
    IdSlice constexpr kDrillTagBlock{ 1400, 1599 };
    IdSlice constexpr kDrillTagsShared{ 1400, 1409 };
    IdSlice constexpr kDrillTagsDreamscythe{ 1410, 1429 };
    IdSlice constexpr kDrillTagsWeaver{ 1430, 1449 };
    IdSlice constexpr kDrillTagsPair{ 1450, 1469 };
    IdSlice constexpr kDrillTagsJammalan{ 1470, 1489 };
    IdSlice constexpr kDrillTagsAvatar{ 1490, 1509 };
    IdSlice constexpr kDrillTagsShade{ 1510, 1529 };
    IdSlice constexpr kDrillTagsShadeHardMode{ 1530, 1539 };
    IdSlice constexpr kDrillTagsAtalalarion{ 1540, 1559 };
    IdSlice constexpr kDrillTagsAtalHardMode{ 1560, 1569 };
    IdSlice constexpr kDrillTagsDefenders{ 1570, 1589 };
    IdSlice constexpr kDrillTagsSpare{ 1590, 1599 };

    inline std::array<IdSlice, 12> constexpr kDrillTagBlocks{ {
        kDrillTagsShared, kDrillTagsDreamscythe, kDrillTagsWeaver, kDrillTagsPair, kDrillTagsJammalan,
        kDrillTagsAvatar, kDrillTagsShade, kDrillTagsShadeHardMode, kDrillTagsAtalalarion, kDrillTagsAtalHardMode,
        kDrillTagsDefenders, kDrillTagsSpare,
    } };

    // The immunity sets (section 3.5 kick table, rule 152). S0's rev writes rows 1981 and 1982 and binds them.
    std::int32_t constexpr kImmunityStockBoss = -325;       // the four drakes, the Avatar (no kick)
    std::int32_t constexpr kImmunityKickable = 1981;        // -325 minus INTERRUPT and SILENCE: Jammal'an, Ogom, the
                                                            // Shade, D6H's Wyrmkin
    std::int32_t constexpr kImmunityDefender = 1982;        // -93 + STUN: the statue and pit Defenders
    std::int32_t constexpr kImmunityAtalalarion = 1977;     // CLEAR2: 1972 + HORROR (Wailing Caverns): snare, root
    // creature_immunities.MechanicsMask (bit = 1 << Mechanics): -325 is 1293319870 (SELECT 2026-12-19); SILENCE 9,
    // INTERRUPT 26, STUN 12; -93 is FEAR | HORROR = 16777248.
    std::uint64_t constexpr kMechanicsStock325 = 1293319870ull;
    std::uint64_t constexpr kMechanicsKickable = kMechanicsStock325 & ~((1ull << 9) | (1ull << 26));
    std::uint64_t constexpr kMechanicsDefender = 16777248ull | (1ull << 12);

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

    // The zone-in (areatrigger 446's target): both Finder starts (sections 3.8, 7 #6 A) and the entrance NPC beside it.
    Point3 constexpr kZoneIn{ -319.24f, 99.9f, -131.85f, 3.19f };
    Point3 constexpr kEntranceNpc{ -323.8841f, 91.74792f, -131.85f, 1.37057f };

    // The ring (z -53.95): the two stair tops [navmesh estimate], the boss spots, the mist line and the re-homes.
    Point3 constexpr kStairATop{ -372.62f, 111.52f, -53.95f, 0.f };
    Point3 constexpr kStairBTop{ -408.91f, 19.33f, -53.95f, 0.f };
    Point3 constexpr kDreamscytheSpot{ -505.46f, 5.99f, -53.95f, 6.076f };    // [GPS] (the S0 rev moves 239020)
    Point3 constexpr kRunwayBend{ -465.5f, -3.5f, -53.5f, 0.f };               // the hall's bend, 41 yd ahead of him
    Point3 constexpr kMistLine{ -421.03f, 8.61f, -53.95f, 0.f };               // [GPS] 87 yd ahead, round the bend
    Point3 constexpr kPairSpot{ -559.37f, 119.40f, -53.95f, 6.053f };         // [GPS] (33657, 33658)
    // The pair's spawns (the S0 rev): 3 yd either side of kPairSpot across its facing, on the mesh (-53.73).
    Point3 constexpr kMorphazSpawn{ -560.05f, 116.48f, -53.95f, 6.053f };     // guid 33657
    Point3 constexpr kHazzasSpawn{ -558.69f, 122.32f, -53.95f, 6.053f };      // guid 33658
    Point3 constexpr kWeaverSpot{ -464.85f, 193.80f, -53.95f, 6.041f };       // [GPS] (239021)
    Point3 constexpr kWeaverExit{ -467.4f, 166.0f, -66.7f, 0.f };             // Zul'Lor's balcony (the jump)
    inline std::array<Point3, 4> constexpr kRingRehomes{ {
        { -457.1f, 3.8f, -53.73f, 0.31f },       // R1: stair B to Dreamscythe (33653, 33654)
        { -547.6f, 55.9f, -53.40f, 5.41f },      // R2: Dreamscythe to the pair (33655, 33656)
        { -519.5f, 169.5f, -54.0f, 4.04f },      // R3: the pair to Weaver (39796, 39736)
        { -408.5f, 163.5f, -53.44f, 2.65f },     // R4: Weaver's exit (39734, 39812, 39823, 39824)
    } };
    // The balcony landings (a drop from each balcony to the disc, NM 5.4), by statue (Gasher's .. Mijan's).
    inline std::array<Point3, kStatueCount> constexpr kBalconyLandings{ {
        { -520.4f, 64.3f, -91.f, 0.f }, { -468.2f, 157.8f, -91.f, 0.f }, { -520.8f, 126.7f, -91.f, 0.f },
        { -467.5f, 33.2f, -91.f, 0.f }, { -413.8f, 62.9f, -91.f, 0.f }, { -413.1f, 126.9f, -91.f, 0.f },
    } };

    // The lair
    Point3 constexpr kJammalanSpawn{ -425.894f, -86.0747f, -88.224f, 3.11157f };     // guid 39737
    Point3 constexpr kOgomSpawn{ -425.694f, -93.5241f, -88.224f, 2.51817f };         // guid 39827

    // The Avatar's chamber (doors: south 149432 at x -518.23, north 149433 at x -416.01)
    Point3 constexpr kAvatarFocus{ -467.09f, 276.58f, -90.47f, 0.f };                // the focus (GO 148422 spawn)
    inline std::array<Point3, 4> constexpr kAvatarFlames{ {
        { -435.4f, 248.9f, -90.47f, 0.f }, { -499.1f, 248.6f, -90.47f, 0.f }, { -499.1f, 303.5f, -90.47f, 0.f },
        { -434.9f, 303.8f, -90.47f, 0.f },
    } };
    Point3 constexpr kAvatarDoorNorth{ -416.01f, 275.86f, -90.47f, 0.f };
    Point3 constexpr kAvatarDoorSouth{ -518.23f, 276.04f, -90.47f, 0.f };

    // The Shade's chamber (82 x 82): his spot, the Essence Font, the three openings (gap 9, section 7 #19)
    Point3 constexpr kShadeSpawn{ -658.379f, -35.7623f, -90.8352f, 1.57592f };       // guid 39842
    Point3 constexpr kEssenceFont{ -634.352f, -51.915f, -90.8352f, 2.11185f };       // GO spawn 14724
    Point3 constexpr kShadeWestOpening{ -660.5f, 18.f, -90.8352f, 0.f };              // 38 yd wide (the HM waves)
    inline std::array<Point3, 2> constexpr kShadeNorthOpenings{ {                   // 26.5 yd wide (the whelps)
        { -621.4f, -41.25f, -90.8352f, 0.f }, { -621.4f, -3.25f, -90.8352f, 0.f },
    } };

    // The statue level and the pit (the hexagon's center; the pit floor z -189.73, water 0.83 yd: a wade)
    Point3 constexpr kPitCenter{ -467.59f, 94.85f, -189.73f, 0.f };
    Point3 constexpr kAtalalarionSpawn{ -480.4f, 96.5663f, -189.73f, 6.19797f };     // guid 34521
    Point3 constexpr kAltar{ -420.848f, 94.7487f, -174.196f, 3.14159f };            // GO spawn 11922
    // The stock Idol point (instance_sunken_temple.cpp; rotation 0, 0, 0.71325016, 0.70090955)
    Point3 constexpr kIdolStock{ -476.269318f, 94.411987f, -189.729660f, 1.588249f };
    float constexpr kIdolRotZ = 0.71325016f;
    float constexpr kIdolRotW = 0.70090955f;
    // The statues 1 to 6 (GO 148830 .. 148835, spawns 27898, 27899, 28111 .. 28114; z -148.74)
    inline std::array<Point3, kStatueCount> constexpr kStatues{ {
        { -515.553f, 95.2582f, -148.74f, -1.50098f }, { -419.849f, 94.4837f, -148.74f, 1.53589f },
        { -491.4f, 135.97f, -148.74f, -2.68781f }, { -491.491f, 53.4818f, -148.74f, -0.610865f },
        { -443.855f, 136.101f, -148.74f, 2.53073f }, { -443.417f, 53.8312f, -148.74f, 0.471239f },
    } };
    inline std::array<std::uint32_t, kStatueCount> constexpr kStatueSpawnGuids{ { 27898, 27899, 28111, 28112,
        28113, 28114 } };
    // The seals (25 yd from the center toward each statue; seal 2 at 17 yd, section 7 #9 A) [navmesh estimate]
    inline std::array<Point3, kStatueCount> constexpr kSeals{ {
        { -492.6f, 95.1f, -189.73f, 0.f }, { -450.6f, 94.7f, -189.73f, 0.f }, { -480.1f, 116.5f, -189.73f, 0.f },
        { -480.1f, 73.2f, -189.73f, 0.f }, { -455.1f, 116.5f, -189.73f, 0.f }, { -454.9f, 73.3f, -189.73f, 0.f },
    } };
    // The Defender spots (5 yd outward of each statue on its ledge, NM 5.9; z the mesh floor -148.66), facing the pit
    inline std::array<Point3, kStatueCount> constexpr kDefenderSpots{ {
        { -520.6f, 95.3f, -148.66f, 0.f }, { -414.8f, 94.4f, -148.66f, 3.14159f },
        { -493.9f, 140.3f, -148.66f, 5.236f }, { -494.0f, 49.2f, -148.66f, 1.047f },
        { -441.4f, 140.4f, -148.66f, 4.189f }, { -440.9f, 49.5f, -148.66f, 2.094f },
    } };

    // The Defenders by statue (section 7 #8 A: the chain order 1 to 6 is Gasher, Zul'Lor, Zolo, Loro, Hukku, Mijan;
    // a Defender guards the statue of his number) and their DB spawns.
    inline std::array<std::uint32_t, kStatueCount> constexpr kDefenderEntries{ { NPC_GASHER, NPC_ZULLOR, NPC_ZOLO,
        NPC_LORO, NPC_HUKKU, NPC_MIJAN } };
    inline std::array<std::uint32_t, kStatueCount> constexpr kDefenderSpawnGuids{ { 39844, 34522, 39843, 39845,
        39846, 39847 } };

    // The slot of a statue Defender entry; kBossCount for any other entry.
    constexpr std::uint32_t DefenderSlot(std::uint32_t entry)
    {
        for (std::uint32_t i = 0; i < kStatueCount; ++i)
            if (kDefenderEntries[i] == entry)
                return SLOT_DEFENDER_FIRST + i;
        return kBossCount;
    }

    constexpr bool IsDefenderSlot(std::uint32_t slot)
    {
        return slot >= SLOT_DEFENDER_FIRST && slot <= SLOT_DEFENDER_LAST;
    }

    // The statue (1 to 6) of a statue GO entry; 0 for any other entry.
    constexpr std::uint32_t StatueOfEntry(std::uint32_t goEntry)
    {
        return goEntry >= GO_ATALAI_STATUE_FIRST && goEntry <= GO_ATALAI_STATUE_LAST
            ? goEntry - GO_ATALAI_STATUE_FIRST + 1 : 0;
    }

    // The stock punishment of a wrong statue.
    constexpr std::uint32_t StatuePunishment(std::uint32_t statue)
    {
        switch (statue)
        {
            case 1:
            case 4:
                return SPELL_ATALAI_POISON;
            case 2:
            case 5:
                return SPELL_DARK_ENERGY;
            case 3:
            case 6:
                return SPELL_FLAME_OF_HAKKAR;
            default:
                return 0;
        }
    }

    // The spawns that stay down while their slot is DONE (RB-63; InstanceScript::RegisterBossSpawn). The Avatar has no
    // spawn; Jammal'an and Ogom share slot 3.
    struct BossSpawn
    {
        std::uint32_t guid;
        std::uint32_t slot;
    };
    inline std::array<BossSpawn, 14> constexpr kBossSpawns{ {
        { 34521, SLOT_ATALALARION }, { 239020, SLOT_DREAMSCYTHE }, { 239021, SLOT_WEAVER }, { 39737, SLOT_JAMMALAN },
        { 39827, SLOT_JAMMALAN }, { 33657, SLOT_MORPHAZ }, { 33658, SLOT_HAZZAS }, { 39842, SLOT_SHADE },
        { 39844, SLOT_DEFENDER_FIRST + 0 }, { 34522, SLOT_DEFENDER_FIRST + 1 }, { 39843, SLOT_DEFENDER_FIRST + 2 },
        { 39845, SLOT_DEFENDER_FIRST + 3 }, { 39846, SLOT_DEFENDER_FIRST + 4 }, { 39847, SLOT_DEFENDER_FIRST + 5 },
    } };
    std::uint32_t constexpr kForcefieldSpawnGuid = 268932;      // hidden (spawnMask 0) by the S0 rev
    std::uint32_t constexpr kEssenceFontSpawnGuid = 14724;
    std::uint32_t constexpr kAltarSpawnGuid = 11922;

    // ----------------------------------------------------------------------------------------------------------------
    // The statue puzzle (section 7 #8 A, rules 145, 160, 161). Statue n is usable once its Defender (slot 8 + n) is
    // DONE; the puzzle lights the statues in the ring-once order 2, 5, 3, 1, 4, 6 (the Altar shows it); a right statue
    // lights (148937) and advances the saved step; a wrong one casts its stock punishment and changes nothing. Bots
    // never light a statue. The sixth right statue on heroic arms The Wardens Return (out of combat, Atal'alarion
    // neither fighting nor DONE); on normal it does nothing new. The heroic chains and the hard mode's Defenders keep
    // the number order 1 to 6 (kChainOrder).
    // ----------------------------------------------------------------------------------------------------------------
    inline std::array<std::uint32_t, kStatueCount> constexpr kStatueOrder{ { 2, 5, 3, 1, 4, 6 } };
    inline std::array<std::uint32_t, kStatueCount> constexpr kChainOrder{ { 1, 2, 3, 4, 5, 6 } };

    // The puzzle position (0 to 5) of a statue (1 to 6); kStatueCount for anything else.
    constexpr std::uint32_t PuzzleIndex(std::uint32_t statue)
    {
        for (std::uint32_t i = 0; i < kStatueCount; ++i)
            if (kStatueOrder[i] == statue)
                return i;
        return kStatueCount;
    }

    // The statue the puzzle wants next at `step` (0 when the puzzle is done).
    constexpr std::uint32_t NextStatue(std::uint32_t step)
    {
        return step < kStatueCount ? kStatueOrder[step] : 0;
    }

    constexpr bool StatueLit(std::uint32_t statue, std::uint32_t step)
    {
        std::uint32_t const at = PuzzleIndex(statue);
        return at < kStatueCount && at < step;
    }

    // Bit i: the Defender of statue i + 1 is DONE.
    constexpr bool DefenderDead(std::uint32_t mask, std::uint32_t statue)
    {
        return statue >= 1 && statue <= kStatueCount && (mask & (1u << (statue - 1)));
    }

    // The statue takes clicks: its Defender is dead and it is not lit yet (a lit or guarded statue is unselectable).
    constexpr bool StatueSelectable(std::uint32_t statue, std::uint32_t defendersDeadMask, std::uint32_t step)
    {
        return DefenderDead(defendersDeadMask, statue) && !StatueLit(statue, step);
    }

    enum class StatueUse : std::uint8_t
    {
        Right = 0,      // lit; the step advances
        RightArms,      // the sixth right statue on heroic: lit, and The Wardens Return is armed
        Wrong,          // the stock punishment; nothing changes
        Guarded,        // its Defender is alive (the statue is unselectable; a stale click)
        AlreadyLit,
        Bot,            // refused (rule 160)
        Busy,           // the sixth statue on heroic while the arming is refused (combat, Atal'alarion fighting): the
                        // click is refused so the player can try again out of combat
        Done,           // the puzzle is complete
    };

    constexpr char const* StatueUseName(StatueUse u)
    {
        switch (u)
        {
            case StatueUse::Right:
                return "right";
            case StatueUse::RightArms:
                return "right-arms";
            case StatueUse::Wrong:
                return "wrong";
            case StatueUse::Guarded:
                return "guarded";
            case StatueUse::AlreadyLit:
                return "already-lit";
            case StatueUse::Bot:
                return "bot";
            case StatueUse::Busy:
                return "busy";
            case StatueUse::Done:
                return "done";
        }
        return "?";
    }

    // The Wardens Return's arm check at the sixth right statue (rule 145): heroic, a human, out of combat,
    // Atal'alarion neither fighting nor DONE, not armed already.
    enum class ArmCheck : std::uint8_t
    {
        Ok = 0,
        NotHeroic,
        Bot,
        InCombat,
        Done,           // the boss is DONE: nothing left to arm
        Fighting,       // the boss is in combat
        AlreadyArmed,
    };

    constexpr char const* ArmCheckName(ArmCheck c)
    {
        switch (c)
        {
            case ArmCheck::Ok:
                return "ok";
            case ArmCheck::NotHeroic:
                return "not-heroic";
            case ArmCheck::Bot:
                return "bot";
            case ArmCheck::InCombat:
                return "in-combat";
            case ArmCheck::Done:
                return "done";
            case ArmCheck::Fighting:
                return "fighting";
            case ArmCheck::AlreadyArmed:
                return "already-armed";
        }
        return "?";
    }

    constexpr ArmCheck AtalHardModeArmCheck(bool heroic, std::uint32_t atalSlot, bool armed, bool bot, bool inCombat)
    {
        if (!heroic)
            return ArmCheck::NotHeroic;
        if (bot)
            return ArmCheck::Bot;
        if (atalSlot == DungeonKit::State::Done)
            return ArmCheck::Done;
        if (atalSlot == DungeonKit::State::InProgress)
            return ArmCheck::Fighting;
        if (inCombat)
            return ArmCheck::InCombat;
        if (armed)
            return ArmCheck::AlreadyArmed;
        return ArmCheck::Ok;
    }

    // One click on statue `statue`. `armCheck` is AtalHardModeArmCheck for the clicker now (read only for the sixth).
    constexpr StatueUse UseStatue(std::uint32_t statue, std::uint32_t defendersDeadMask, std::uint32_t step, bool bot,
        bool heroic, ArmCheck armCheck)
    {
        if (bot)
            return StatueUse::Bot;
        if (step >= kStatueCount)
            return StatueUse::Done;
        if (StatueLit(statue, step))
            return StatueUse::AlreadyLit;
        if (!DefenderDead(defendersDeadMask, statue))
            return StatueUse::Guarded;
        if (NextStatue(step) != statue)
            return StatueUse::Wrong;
        if (step + 1 < kStatueCount || !heroic)
            return StatueUse::Right;
        switch (armCheck)
        {
            case ArmCheck::Ok:
                return StatueUse::RightArms;
            case ArmCheck::InCombat:
            case ArmCheck::Fighting:
            case ArmCheck::Bot:
                return StatueUse::Busy;
            default:
                return StatueUse::Right;    // DONE or already armed: the puzzle completes, nothing new
        }
    }

    // The step after a use.
    constexpr std::uint32_t StepAfter(StatueUse u, std::uint32_t step)
    {
        return (u == StatueUse::Right || u == StatueUse::RightArms) ? std::min(step + 1, kStatueCount) : step;
    }

    // The loaded step the rules allow: 0 to 6, and never past the dead Defenders' statues in puzzle order (a step
    // is only reachable with every lit statue's Defender dead).
    constexpr std::uint32_t SanitizeStep(std::uint32_t step, std::uint32_t defendersDeadMask)
    {
        std::uint32_t s = std::min(step, kStatueCount);
        for (std::uint32_t i = 0; i < s; ++i)
            if (!DefenderDead(defendersDeadMask, kStatueOrder[i]))
                return i;
        return s;
    }

    // `.dbtest sunk atal hardmode arm|clear` (the GM path): heroic only to arm; never while he fights or once DONE.
    constexpr bool GmAtalHardModeAllowed(bool heroic, std::uint32_t atalSlot, std::uint32_t value)
    {
        return (value == 0 || heroic) && atalSlot != DungeonKit::State::InProgress
            && atalSlot != DungeonKit::State::Done;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Wake the Dreamer (section 3.7, rule 145, D6H): the Essence Font's gossip "Wake the dreamer" toggles the saved
    // flag (the font is the saver and the clearer; the flag survives wipes), heroic, a human, out of combat, the Shade
    // neither fighting nor DONE. The arming player is saved.
    // ----------------------------------------------------------------------------------------------------------------
    constexpr ArmCheck ShadeHardModeCheck(bool heroic, std::uint32_t shadeSlot, bool bot, bool inCombat)
    {
        if (!heroic)
            return ArmCheck::NotHeroic;
        if (bot)
            return ArmCheck::Bot;
        if (shadeSlot == DungeonKit::State::Done)
            return ArmCheck::Done;
        if (shadeSlot == DungeonKit::State::InProgress)
            return ArmCheck::Fighting;
        if (inCombat)
            return ArmCheck::InCombat;
        return ArmCheck::Ok;
    }

    // The font's option shows (D6H's gossip menu): heroic, the Shade neither fighting nor DONE.
    constexpr bool ShadeHardModeOpen(bool heroic, std::uint32_t shadeSlot)
    {
        return heroic && shadeSlot != DungeonKit::State::InProgress && shadeSlot != DungeonKit::State::Done;
    }

    // GM-1 (HANDOFF section 10, ruled A): the Essence Font 148512 is a quest ender (3373) with GO_FLAG_INTERACT_COND,
    // so the client offers no click without the quest. On heroic the instance clears that flag exactly while the hard
    // mode can be armed (DATA_SHADE_HM_OPEN's rule: the Shade neither fighting nor DONE); normal stays stock.
    constexpr bool FontInteractOpen(bool heroic, std::uint32_t shadeSlot)
    {
        return ShadeHardModeOpen(heroic, shadeSlot);
    }

    constexpr bool GmShadeHardModeAllowed(bool heroic, std::uint32_t shadeSlot, std::uint32_t value)
    {
        return (value == 0 || heroic) && shadeSlot != DungeonKit::State::InProgress
            && shadeSlot != DungeonKit::State::Done;
    }

    // A pull is the hard mode (the instance decides at the slot's IN_PROGRESS): heroic with the flag on.
    constexpr bool HardModePull(bool heroic, bool armed)
    {
        return heroic && armed;
    }

    // The loot bit on the body: the hard mode pull, while the slot fights (rule 1: set at the pull, never JustDied).
    constexpr bool HardModeLootLit(bool hardModePull, std::uint32_t slotState)
    {
        return hardModePull && slotState == DungeonKit::State::InProgress;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The Shade's gate (rule 144, FS flag 1): selectable once slot 3 is DONE (read from the slot at create, never from
    // Jammal'an's body). The Idol of Hakkar (rule 161): out once Atal'alarion is DONE, on every difficulty, beside his
    // body (after a reload: the stock point), selectable.
    // ----------------------------------------------------------------------------------------------------------------
    constexpr bool ShadeSelectable(std::uint32_t jammalanSlot)
    {
        return jammalanSlot == DungeonKit::State::Done;
    }

    constexpr bool IdolDue(std::uint32_t atalSlot, bool present, bool gridLoaded)
    {
        return atalSlot == DungeonKit::State::Done && !present && gridLoaded;
    }

    // The stock data values the kept readers see (FS 1.3).
    constexpr std::uint32_t StockEncounterValue(std::uint32_t slotState)
    {
        return slotState == DungeonKit::State::Done ? DungeonKit::State::Done
            : (slotState == DungeonKit::State::InProgress ? DungeonKit::State::InProgress
                : DungeonKit::State::NotStarted);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // DONE stays DONE (RB-63): BossAI::_Reset writes NOT_STARTED on every reset; only the GM reopens a slot.
    // ----------------------------------------------------------------------------------------------------------------
    constexpr bool BossStateChangeAllowed(std::uint32_t current, std::uint32_t wanted, bool gm)
    {
        return gm || current != DungeonKit::State::Done || wanted == DungeonKit::State::Done;
    }

    template <typename States>
    constexpr bool SectionDone(States const& states, std::uint32_t section)
    {
        return section < kSectionCount && states[kSectionEnd[section]] == DungeonKit::State::Done;
    }

    template <typename States>
    constexpr std::uint32_t DefendersDeadMask(States const& states)
    {
        std::uint32_t mask = 0;
        for (std::uint32_t i = 0; i < kStatueCount; ++i)
            if (states[SLOT_DEFENDER_FIRST + i] == DungeonKit::State::Done)
                mask |= 1u << i;
        return mask;
    }

    constexpr std::uint32_t CountBits(std::uint32_t mask)
    {
        std::uint32_t n = 0;
        for (; mask; mask &= mask - 1)
            ++n;
        return n;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // P7, rule 148 (FF flag 12): every heroic or hard mode buff that grows an avoidable hit multiplies the registry
    // `pct` through BuffedPct (the registry's hits ignore caster buffs). Nightmare's Fury +10% per 10 s, Devoured +20%
    // per death, Fury +2% per s, Unbound +10% per missed chain: BuffedPct(pct, StackBonusPct(stacks, per)). No Way
    // Back's x1.5 per cycle on a throw length: base x GrowthFactor(cycles, 1.5f).
    // ----------------------------------------------------------------------------------------------------------------
    // `pct` grown by `bonusPct` percent (a negative bonus never takes it below 0).
    constexpr float BuffedPct(float pct, float bonusPct)
    {
        float const v = pct * (100.f + bonusPct) / 100.f;
        return v < 0.f ? 0.f : v;
    }

    // The bonus of `stacks` stacks of `perStackPct` each; `capStacks` 0 is no cap (the heroic "no cap" rule).
    constexpr float StackBonusPct(std::uint32_t stacks, float perStackPct, std::uint32_t capStacks = 0)
    {
        std::uint32_t const n = (capStacks && stacks > capStacks) ? capStacks : stacks;
        return float(n) * perStackPct;
    }

    // `factor` to the power `steps` (`capSteps` 0: no cap).
    constexpr float GrowthFactor(std::uint32_t steps, float factor, std::uint32_t capSteps = 0)
    {
        std::uint32_t const n = (capSteps && steps > capSteps) ? capSteps : steps;
        float v = 1.f;
        for (std::uint32_t i = 0; i < n; ++i)
            v *= factor;
        return v;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // P3 (pure half): a throw of a set length straight away from a point (Dreamscythe's Turn Back and Gale, Weaver's
    // Buffet, the Shade's Tail Sweep, Atal'alarion's Slam). A unit on the point (closer than kThrowOnPointYd) flies
    // along `onPointBearing`. The engine half (SunkenTempleShared.h ThrowFrom) lands it on the room's floor.
    // ----------------------------------------------------------------------------------------------------------------
    float constexpr kThrowOnPointYd = 0.5f;

    inline float ThrowBearing(Vec2 from, Vec2 unit, float onPointBearing)
    {
        if (DungeonKit::Distance(from, unit) < kThrowOnPointYd)
            return onPointBearing;
        return DungeonKit::BearingTo(from, unit);
    }

    inline Vec2 ThrowLanding(Vec2 from, Vec2 unit, float yd, float onPointBearing)
    {
        return DungeonKit::Advance(unit, ThrowBearing(from, unit, onPointBearing), yd);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // P4 (pure half): a beat clock for held kills (D6H's Nightmares, D7H's pit Defenders: `HoldEntry::Attacks` with
    // `AllOf(BelowPct(20), Custom(held))`). Times are game-time ms; `beatAtMs` 0 is no beat scheduled (never due).
    // ----------------------------------------------------------------------------------------------------------------
    constexpr bool BeatDueWithin(std::uint64_t nowMs, std::uint64_t beatAtMs, std::uint32_t windowMs)
    {
        return beatAtMs != 0 && (nowMs >= beatAtMs || beatAtMs - nowMs <= windowMs);
    }

    constexpr std::uint32_t MsToBeat(std::uint64_t nowMs, std::uint64_t beatAtMs)
    {
        if (beatAtMs == 0)
            return 0xFFFFFFFFu;
        return nowMs >= beatAtMs ? 0u : std::uint32_t(std::min<std::uint64_t>(beatAtMs - nowMs, 0xFFFFFFFEull));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Rooms (section 3.8; NAVMESH sections 4, 5). Boxes with about 1 yd of margin; a capped room is the box cut to a
    // circle round the fight point; a ledge is a rotated rectangle. A boss WP that needs a tighter area cuts its own.
    // ----------------------------------------------------------------------------------------------------------------
    inline ArenaRegion Box(float x0, float x1, float y0, float y1, float zMin, float zMax)
    {
        return ArenaRegion::Polygon({ { x0, y0 }, { x1, y0 }, { x1, y1 }, { x0, y1 } }, zMin, zMax);
    }

    inline ArenaRegion CappedBox(Vec2 center, float cap, float x0, float x1, float y0, float y1, float zMin, float zMax)
    {
        std::uint32_t constexpr kSides = 32;
        std::vector<Vec2> points;
        points.reserve(kSides);
        for (std::uint32_t i = 0; i < kSides; ++i)
        {
            Vec2 p = DungeonKit::Advance(center, float(i) * DungeonKit::kTwoPi / float(kSides), cap);
            p.x = std::clamp(p.x, x0, x1);
            p.y = std::clamp(p.y, y0, y1);
            if (points.empty() || DungeonKit::Distance(points.back(), p) > 0.05f)
                points.push_back(p);
        }
        if (points.size() > 1 && DungeonKit::Distance(points.front(), points.back()) <= 0.05f)
            points.pop_back();
        return ArenaRegion::Polygon(std::move(points), zMin, zMax);
    }

    // A rectangle `depth` long along `bearing` from `near` (the edge nearest the pit) and `width` across.
    inline ArenaRegion RotatedRect(Vec2 nearMid, float bearing, float depth, float width, float zMin, float zMax)
    {
        float const half = width / 2.f;
        float const side = bearing + DungeonKit::kPi / 2.f;
        Vec2 const farMid = DungeonKit::Advance(nearMid, bearing, depth);
        return ArenaRegion::Polygon({ DungeonKit::Advance(nearMid, side, half), DungeonKit::Advance(farMid, side, half),
            DungeonKit::Advance(farMid, side, -half), DungeonKit::Advance(nearMid, side, -half) }, zMin, zMax);
    }

    // The ring's floor band (z -53.95; the balconies at -65..-67 stay out).
    float constexpr kRingZMin = -58.f;
    float constexpr kRingZMax = -49.f;
    float constexpr kRingCapYd = 60.f;

    // Dreamscythe's hall [derived]: the north-south hall from stair B round to the pair, capped 60 yd round his spot
    // (NM 5.1: 46 yd behind him), and the rest of his runway: past the cap to the mist line and stair B's top, where
    // a cast-out player lands.
    inline Arena DreamscytheArena()
    {
        Arena arena(CappedBox(kDreamscytheSpot.XY(), kRingCapYd, -570.f, -400.f, -30.f, 70.f, kRingZMin, kRingZMax));
        arena.Add(Box(-470.f, -400.f, -30.f, 40.f, kRingZMin, kRingZMax));
        return arena;
    }
    // Weaver's hall [derived]: from the pair round to stair A, capped 60 yd round her spot (NM 5.2: rays 81.5 / 76).
    inline Arena WeaverArena()
    {
        return Arena(CappedBox(kWeaverSpot.XY(), kRingCapYd, -570.f, -365.f, 120.f, 245.f, kRingZMin, kRingZMax));
    }
    // The pair's hall [derived]: the east-west hall at the ring's south point, capped 60 yd (NM 5.3: rays 74 / 75.5).
    inline Arena PairArena()
    {
        return Arena(CappedBox(kPairSpot.XY(), kRingCapYd, -610.f, -515.f, 40.f, 200.f, kRingZMin, kRingZMax));
    }
    // Jammal'an's lair (NM 5.5): the octagon x -519..-418 by y -127..-44, z -88.2 (the lair floor), less a pocket
    // round the three kept packs (P030 x -457..-448 y -98..-90, P032 x -450 y -80..-74, P038 x -450..-443 y -56..-52;
    // z -90.8), at least 2.99 yd clear of every pack spawn (P038's x -442.985 against the north box's -440; D4's cut,
    // R-1 GA-m11, GA-n7). Three boxes: the north strip with both bosses (x -440..-417), the east corridor past the
    // pocket (y -128..-102) and the south part (x -520..-462). More than one region, so FloorPolygon(SLOT_JAMMALAN) is
    // empty (a throw never runs on one strip alone); FloorBounds is the union.
    float constexpr kLairPocketX0 = -462.f;
    float constexpr kLairPocketX1 = -440.f;
    float constexpr kLairPocketY0 = -102.f;     // the pocket runs from here to the lair's west edge (y -43)
    float constexpr kLairZMin = -94.f;
    float constexpr kLairZMax = -83.f;
    inline Arena LairArena()
    {
        Arena arena(Box(kLairPocketX1, -417.f, -128.f, -43.f, kLairZMin, kLairZMax));          // north
        arena.Add(Box(kLairPocketX0, kLairPocketX1, -128.f, kLairPocketY0, kLairZMin, kLairZMax));    // east
        arena.Add(Box(-520.f, kLairPocketX0, -128.f, -43.f, kLairZMin, kLairZMax));             // south
        return arena;
    }
    // The Avatar's chamber [derived] (NM 5.6: an octagon 78 x 82 round the focus; the door alcoves outside).
    inline Arena AvatarArena() { return Arena(Box(-508.f, -426.f, 237.5f, 315.5f, -95.f, -85.f)); }
    // The Shade's chamber [derived] (NM 5.7: 82 x 82; he stands 26 yd from the east wall, 55 west, 37 north, 44
    // south).
    inline Arena ShadeArena() { return Arena(Box(-703.4f, -620.4f, -62.8f, 20.2f, -95.f, -85.f)); }
    // The pit (NM 5.8: round, r 50 to 52 around the center, floor z -189.73; the ramp enters at bearing 0).
    float constexpr kPitRadiusYd = 50.f;
    inline Arena PitArena()
    {
        return Arena(CappedBox(kPitCenter.XY(), kPitRadiusYd, -530.f, -405.f, 30.f, 160.f, -193.f, -183.f));
    }

    // A statue's ledge (NM 5.8: 26 to 26.5 wide, 18.5 to 19 deep radially, the statue 3 yd inside the floor edge):
    // the Defender's leash (D8). `statue` 1 to 6.
    float constexpr kLedgeDepthYd = 19.f;
    float constexpr kLedgeWidthYd = 26.f;
    float constexpr kLedgeStatueInsetYd = 3.f;
    inline Arena LedgeArena(std::uint32_t statue)
    {
        if (statue < 1 || statue > kStatueCount)
            return Arena();
        Point3 const& s = kStatues[statue - 1];
        float const out = DungeonKit::BearingTo(kPitCenter.XY(), s.XY());
        Vec2 const nearMid = DungeonKit::Advance(s.XY(), out, -kLedgeStatueInsetYd);
        return Arena(RotatedRect(nearMid, out, kLedgeDepthYd, kLedgeWidthYd, -153.f, -144.f));
    }

    // The outline of a room of one polygon; empty for none and for a room of several regions (the lair), so a throw or
    // a grip never runs on one part alone (SunkenTempleShared FloorPolygon; R-1 GA-m11).
    inline std::vector<Vec2> SoleFloorPolygon(Arena const& arena)
    {
        if (arena.regions.size() != 1 || arena.regions.front().kind != ArenaRegion::Kind::Polygon)
            return {};
        return arena.regions.front().polygon;
    }

    inline Arena ArenaFor(std::uint32_t slot)
    {
        switch (slot)
        {
            case SLOT_ATALALARION:
            case SLOT_HM_ATALALARION:
                return PitArena();
            case SLOT_DREAMSCYTHE:
                return DreamscytheArena();
            case SLOT_WEAVER:
                return WeaverArena();
            case SLOT_JAMMALAN:
                return LairArena();
            case SLOT_MORPHAZ:
            case SLOT_HAZZAS:
                return PairArena();
            case SLOT_AVATAR:
                return AvatarArena();
            case SLOT_SHADE:
            case SLOT_HM_SHADE:
                return ShadeArena();
            default:
                if (IsDefenderSlot(slot))
                    return LedgeArena(slot - SLOT_DEFENDER_FIRST + 1);
                return Arena();
        }
    }

    // The fight point of a slot (the arena's center for `.dbtest sunk boss` and the leash).
    inline Point3 BossSpot(std::uint32_t slot)
    {
        switch (slot)
        {
            case SLOT_ATALALARION:
            case SLOT_HM_ATALALARION:
                return kAtalalarionSpawn;
            case SLOT_DREAMSCYTHE:
                return kDreamscytheSpot;
            case SLOT_WEAVER:
                return kWeaverSpot;
            case SLOT_JAMMALAN:
                return kJammalanSpawn;
            case SLOT_MORPHAZ:
            case SLOT_HAZZAS:
                return kPairSpot;
            case SLOT_AVATAR:
                return kAvatarFocus;
            case SLOT_SHADE:
            case SLOT_HM_SHADE:
                return kShadeSpawn;
            default:
                if (IsDefenderSlot(slot))
                    return kDefenderSpots[slot - SLOT_DEFENDER_FIRST];
                return kZoneIn;
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Numbers (section 3.6): normal x2.0 of the spec (section 7 #15 A; the Shade 300,000 so no heroic is below its
    // normal, rule 153), heroic the spec's as written (section 7 #16 A), the hard modes the spec's. Built health =
    // ceil(basehp0 x HealthModifier) (expansion 0): the modifiers below, 3 decimals, land within 5 of the target. The
    // heroic column is WP-H's to emit; the survivors and hard mode bodies are set by the scripts.
    // ----------------------------------------------------------------------------------------------------------------
    // creature_classlevelstats basehp0 (expansion 0; SELECT 2026-12-19): warrior 49 / 50, paladin 49 / 50, mage 49.
    std::uint32_t constexpr kBaseHealthWarrior49 = 2138;
    std::uint32_t constexpr kBaseHealthWarrior50 = 2215;
    std::uint32_t constexpr kBaseHealthPaladin49 = 1710;
    std::uint32_t constexpr kBaseHealthPaladin50 = 1772;
    std::uint32_t constexpr kBaseHealthMage49 = 1497;

    // The pinned heroic bot-DPS basis (section 3.6, rule 20): 1,250 per DPS, group 4,625, about 3,930 effective.
    std::uint32_t constexpr kHeroicDpsPerDps = 1250;
    std::uint32_t constexpr kHeroicGroupDps = 4625;
    std::uint32_t constexpr kHeroicEffectiveDps = 3930;

    namespace Health
    {
        NH<std::uint32_t> constexpr kDreamscythe{ 280000, 355000 };
        NH<std::uint32_t> constexpr kWeaver{ 280000, 355000 };
        NH<std::uint32_t> constexpr kPairPool{ 340000, 390000 };        // Morphaz and Hazzas share one pool
        NH<std::uint32_t> constexpr kJammalanOgomEach{ 150000, 175000 };
        NH<std::uint32_t> constexpr kJammalanOgomSurvivor{ 230000, 275000 };
        NH<std::uint32_t> constexpr kAvatar{ 280000, 290000 };
        NH<std::uint32_t> constexpr kBloodkeeper{ 12000, 20000 };
        NH<std::uint32_t> constexpr kShade{ 300000, 315000 };
        NH<std::uint32_t> constexpr kDreamwalker{ 12000, 20000 };
        NH<std::uint32_t> constexpr kAtalalarion{ 370000, 550000 };
        NH<std::uint32_t> constexpr kStatueDefender{ 38000, 79000 };
        // The hard modes (human only; the spec's): D6H / D7H's Tune own the values, these mirror them.
        std::uint32_t constexpr kShadeHardMode = 400000;
        std::uint32_t constexpr kAtalHardMode = 610000;
        std::uint32_t constexpr kPitDefender = 40000;
    }

    // The bosses' creature_template HealthModifier (the DT stubs; lib/test_sunk_npcs.py reads these lines).
    namespace HealthModifier
    {
        float constexpr kDreamscythe = 126.411f;     // warrior 50
        float constexpr kWeaver = 126.411f;          // warrior 50
        float constexpr kMorphaz = 153.499f;         // warrior 50 (the pool)
        float constexpr kHazzas = 153.499f;          // warrior 50 (the pool)
        float constexpr kJammalan = 84.651f;         // paladin 50
        float constexpr kOgom = 87.720f;             // paladin 49
        float constexpr kAvatar = 126.411f;          // warrior 50 (stock level 49-50: 270,267 at 49, D5's call)
        float constexpr kShade = 135.441f;           // warrior 50
        float constexpr kAtalalarion = 173.059f;     // warrior 49
        float constexpr kDefenderWarrior = 17.774f;  // Gasher, Loro, Zul'Lor (warrior 49)
        float constexpr kDefenderPaladin = 22.223f;  // Zolo, Mijan (paladin 49)
        float constexpr kDefenderMage = 25.385f;     // Hukku (mage 49)
    }

    // The shortest warning a telegraph gets (rule 7).
    std::uint32_t constexpr kWarnFloorMs = 1500;

    // ----------------------------------------------------------------------------------------------------------------
    // The save string (section 3.2): "S T R R <17 states> <5 extras>". The stock script wrote "S T R <Atal'alarion>
    // <Jammal'an> <the Hakkar event> <statue phase> <Defenders killed>" (no boss states: it set no boss number):
    // ParseSunkSave maps it (data 0 DONE -> slot 0, data 1 DONE -> slot 3, data 2 DONE -> slot 7, data 11 == 6 -> the
    // six Defender slots, data 10 == 6 -> the statue step 6 (else 0: the old order is not the new one)); the instance
    // then seeds DONE slots from the completed-encounter mask.
    // ----------------------------------------------------------------------------------------------------------------
    char constexpr kSaveHeader[] = "STRR";
    char constexpr kStockSaveHeader[] = "STR";
    std::size_t constexpr kStockSaveFields = 5;

    enum SaveExtra : std::size_t
    {
        EXTRA_STATUE_STEP       = 0,    // DATA_STATUE_STEP
        EXTRA_SHADE_HM_ARMED    = 1,    // DATA_SHADE_HM_ARMED
        EXTRA_SHADE_HM_ARMER    = 2,    // the arming player's guid counter (0: none or the GM)
        EXTRA_ATAL_HM_ARMED     = 3,    // DATA_ATAL_HM_ARMED
        EXTRA_ATAL_HM_ARMER     = 4,    // the sixth statue's player guid counter (0: none or the GM)
    };
    std::size_t constexpr kSaveExtraCount = 5;

    using BossStates = std::array<std::uint32_t, kBossCount>;

    struct SunkSave
    {
        BossStates states{};
        std::uint32_t statueStep = 0;
        std::uint32_t shadeHmArmed = 0;
        std::uint32_t shadeHmArmer = 0;
        std::uint32_t atalHmArmed = 0;
        std::uint32_t atalHmArmer = 0;
        bool legacy = false;        // read from a stock "STR" string (not written back)
    };

    inline std::string FormatSunkSave(SunkSave const& s)
    {
        std::vector<std::uint32_t> const states(s.states.begin(), s.states.end());
        std::vector<std::uint32_t> extras(kSaveExtraCount, 0);
        extras[EXTRA_STATUE_STEP] = s.statueStep;
        extras[EXTRA_SHADE_HM_ARMED] = s.shadeHmArmed;
        extras[EXTRA_SHADE_HM_ARMER] = s.shadeHmArmer;
        extras[EXTRA_ATAL_HM_ARMED] = s.atalHmArmed;
        extras[EXTRA_ATAL_HM_ARMER] = s.atalHmArmer;
        return DungeonKit::FormatStates(kSaveHeader, states, extras);
    }

    // The loaded values the rules allow: the step within the dead Defenders; each flag 0 / 1, off on normal and once
    // its boss is DONE; an armer only with its flag; slot 4 never anything but NOT_STARTED.
    inline void SanitizeSunkSave(SunkSave& s, bool heroic)
    {
        s.states[SLOT_UNUSED] = DungeonKit::State::NotStarted;
        s.statueStep = SanitizeStep(s.statueStep, DefendersDeadMask(s.states));
        s.shadeHmArmed = (s.shadeHmArmed && heroic && s.states[SLOT_SHADE] != DungeonKit::State::Done) ? 1 : 0;
        if (!s.shadeHmArmed)
            s.shadeHmArmer = 0;
        s.atalHmArmed = (s.atalHmArmed && heroic && s.states[SLOT_ATALALARION] != DungeonKit::State::Done) ? 1 : 0;
        if (!s.atalHmArmed)
            s.atalHmArmer = 0;
    }

    // The stock script's string (WriteSaveDataMore after the header; no boss states).
    inline bool ReadStockSunkSave(std::string const& in, DungeonKit::StateSave& out)
    {
        std::vector<std::uint32_t> fields;
        if (!DungeonKit::ReadSaveFields(in, kStockSaveHeader, kStockSaveFields, kStockSaveFields, fields))
            return false;
        auto const done = [](std::uint32_t v)
        {
            return v == DungeonKit::State::Done ? DungeonKit::State::Done : DungeonKit::State::NotStarted;
        };
        out.states.assign(kBossCount, DungeonKit::State::NotStarted);
        out.states[SLOT_ATALALARION] = done(fields[0]);
        out.states[SLOT_JAMMALAN] = done(fields[1]);
        out.states[SLOT_AVATAR] = done(fields[2]);
        if (fields[4] >= kStatueCount)
            for (std::uint32_t i = 0; i < kStatueCount; ++i)
                out.states[SLOT_DEFENDER_FIRST + i] = DungeonKit::State::Done;
        out.extras.assign(kSaveExtraCount, 0);
        out.extras[EXTRA_STATUE_STEP] = fields[3] >= kStatueCount ? kStatueCount : 0;
        return true;
    }

    // Reads FormatSunkSave's string, or the stock one (states pass DungeonKit::SanitizeLoadedState). False (a fresh
    // instance): empty, an unknown header, or a stock string short of its five numbers.
    inline bool ParseSunkSave(std::string const& in, SunkSave& out, bool heroic)
    {
        out = SunkSave{};
        DungeonKit::StateSave raw;
        bool legacy = false;
        DungeonKit::LegacySaveReader const reader = [&legacy](std::string const& s, DungeonKit::StateSave& o)
        {
            legacy = ReadStockSunkSave(s, o);
            return legacy;
        };
        if (!DungeonKit::ParseStates(in, kSaveHeader, kBossCount, kSaveExtraCount, raw, reader))
            return false;
        for (std::size_t i = 0; i < kBossCount; ++i)
            out.states[i] = raw.states[i];
        out.statueStep = raw.extras[EXTRA_STATUE_STEP];
        out.shadeHmArmed = raw.extras[EXTRA_SHADE_HM_ARMED];
        out.shadeHmArmer = raw.extras[EXTRA_SHADE_HM_ARMER];
        out.atalHmArmed = raw.extras[EXTRA_ATAL_HM_ARMED];
        out.atalHmArmer = raw.extras[EXTRA_ATAL_HM_ARMER];
        out.legacy = legacy;
        SanitizeSunkSave(out, heroic);
        return true;
    }

    // A lockout whose completed-encounter mask has bits a loaded or fresh state lacks (a stock-era kill, a legacy
    // save): those slots start DONE. Bits 0 to 8 are slots 0 to 8 (bit 4 has no row and is never seeded). Returns
    // the slots it set.
    inline std::uint32_t SeedFromCompletedMask(BossStates& states, std::uint32_t completedMask)
    {
        std::uint32_t seeded = 0;
        for (std::uint32_t slot = 0; slot < kEncounterSlotCount; ++slot)
            if (slot != SLOT_UNUSED && (completedMask & (1u << slot)) && states[slot] != DungeonKit::State::Done)
            {
                states[slot] = DungeonKit::State::Done;
                seeded |= 1u << slot;
            }
        return seeded;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The script files and names (tests/sunk_test.cpp, lib/test_sunk_npcs.py)
    // ----------------------------------------------------------------------------------------------------------------
    // The boss files whose `struct boss_` AIs call NoAssist first in UpdateAI (rule 29). The hard mode packages
    // (shade_of_eranikus_hard_mode.cpp, atalalarion_hard_mode.cpp) run inside their boss's AI; go_essence_font_wake.cpp
    // is the font's GameObjectAI; their combat adds call NoAssist first, pinned by their own tests.
    inline std::array<char const*, 8> constexpr kBossFiles{ {
        "boss_dreamscythe_rework.cpp", "boss_weaver_rework.cpp", "boss_morphaz_hazzas_rework.cpp",
        "boss_jammalan_ogom_rework.cpp", "boss_avatar_of_hakkar_rework.cpp", "boss_shade_of_eranikus_rework.cpp",
        "boss_atalalarion_rework.cpp", "defenders_sunken_temple.cpp",
    } };
    inline std::array<char const*, 3> constexpr kHardModeFiles{ {
        "shade_of_eranikus_hard_mode.cpp", "go_essence_font_wake.cpp", "atalalarion_hard_mode.cpp",
    } };

    // The ScriptNames the DT stubs bind (lib/test_sunk_npcs.py pins them against _common.py). A boss WP adds its add
    // bindings in its report (the registered and bound sets stay equal).
    struct ScriptBinding
    {
        std::uint32_t entry;
        char const* scriptName;
    };
    char constexpr kDefenderScriptName[] = "boss_atalai_defender_rework";
    inline std::array<ScriptBinding, 15> constexpr kScriptBindings{ {
        { NPC_DREAMSCYTHE, "boss_dreamscythe_rework" },
        { NPC_WEAVER, "boss_weaver_rework" },
        { NPC_MORPHAZ, "boss_morphaz_rework" },
        { NPC_HAZZAS, "boss_hazzas_rework" },
        { NPC_JAMMALAN, "boss_jammalan_rework" },
        { NPC_OGOM, "boss_ogom_rework" },
        { NPC_AVATAR_OF_HAKKAR, "boss_avatar_of_hakkar_rework" },
        { NPC_SHADE_OF_ERANIKUS, "boss_shade_of_eranikus_rework" },
        { NPC_ATALALARION, "boss_atalalarion_rework" },
        { NPC_GASHER, kDefenderScriptName },
        { NPC_ZULLOR, kDefenderScriptName },
        { NPC_ZOLO, kDefenderScriptName },
        { NPC_LORO, kDefenderScriptName },
        { NPC_HUKKU, kDefenderScriptName },
        { NPC_MIJAN, kDefenderScriptName },
    } };
    // The GameObject scripts (gameobject_template.ScriptName, set by the S0 rev).
    char constexpr kStatueScriptName[] = "go_sunk_atalai_statue";
    char constexpr kEssenceFontScriptName[] = "go_essence_font_wake";

    // A slot's state, TO_BE_DECIDED read as NOT_STARTED (before the first Update settles it).
    constexpr std::uint32_t SettledSlotState(std::uint32_t state)
    {
        return state == DungeonKit::State::ToBeDecided ? DungeonKit::State::NotStarted : state;
    }
}

#endif
