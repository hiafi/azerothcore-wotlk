/*
 * mod-dungeon-bosses, Razorfen Downs D4: Glutton (8567), the pure, host-testable part (no engine headers;
 * tests/razorfen_downs_glutton_test.cpp). The spell ids of kSpellsGlutton (221820-221879), the corpses and the Bile
 * stalker (301982-301987), the registry tags (drill row 6, block 1120-1139; the numbers are G1's in BM MechanicDrill.h
 * kRfdTagGl*), the bar, the texts, the tuning (`namespace Tune`, rule 24) and the rules the host test pins: the corpse
 * layout (five cells, heroic twins beside their pair), the kinds and what each gives, the bots' ranking, the feeding
 * cadence, the eaten menu taken in turn with its second helpings, the bite, Bile's dissolve reach and the rule 20
 * timeline.
 *
 * Build spec docs/dungeons/razorfen-downs-rework.md "Glutton" (S:602-745, Build spec 719-745), rulings 18-20; HANDOFF
 * s3.5 D4 digest, rules 116 and 117, s3.6, s3.8, s3.9 row 6, s7 #11 A, #18 A, #19 A, #24 B, #32 A, s10. Health is
 * RazorfenDownsRework.h Health::kGlutton (never restated here). Mirrored stock code (AGENTS.md credit rule): none (the
 * stock Glutton was SmartAI rows; their texts are kept by text group).
 *
 * Frame as RazorfenDownsRework.h: +x north, +y west; the hall's long axis runs toward bearing 135 degrees
 * (NAVMESH 5.5).
 */

#ifndef MOD_DUNGEON_BOSSES_RAZORFEN_DOWNS_GLUTTON_LOGIC_H
#define MOD_DUNGEON_BOSSES_RAZORFEN_DOWNS_GLUTTON_LOGIC_H

#include "DungeonKitMath.h"
#include "RazorfenDownsKitLogic.h"
#include "RazorfenDownsRework.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace Glutton
{
    using DungeonKit::NH;
    using DungeonKit::Vec2;
    using RazorfenDownsRework::Point3;

    // Every spell of this WP sits in this slice (RazorfenDownsRework.h; ids.yaml reservation `razorfen_downs`).
    inline constexpr RazorfenDownsRework::IdSlice kSpellSlice = RazorfenDownsRework::kSpellsGlutton;
    inline constexpr RazorfenDownsRework::IdSlice kTagBlock = RazorfenDownsRework::kDrillTagsGlutton;
    inline constexpr std::uint32_t kSlot = RazorfenDownsRework::SLOT_GLUTTON;
    inline constexpr std::uint32_t kEntry = RazorfenDownsRework::NPC_GLUTTON;
    inline constexpr char kKey[] = "glutton";               // the log key and `.dbtest rfd glutton`

    // Declared in apps/dbc-tools source/npcs/razorfen_downs/glutton.py (same ids; lib/test_razorfen_downs_glutton.py
    // pins each name to its offset).
    enum GluttonSpells : std::uint32_t
    {
        SPELL_DISEASE_CLOUD_LOOK    = kSpellSlice.first + 0,    // the fog on him from his reset (SV 90558)
        SPELL_DISEASE_CLOUD_HIT     = kSpellSlice.first + 1,    // 5 yd round him every 3 s (script hit, Nature)
        SPELL_MEAL_LOOK             = kSpellSlice.first + 2,    // the 4 s meal on him (SV 5724)
        SPELL_ON_THE_MENU           = kSpellSlice.first + 3,    // the bite's 3 s mark on its player (the pre-heal aura)
        SPELL_BITE                  = kSpellSlice.first + 4,    // the bite (script hit, Physical, unavoidable)
        SPELL_FATTENED              = kSpellSlice.first + 5,    // heroic: +10% damage a bite, no cap
        SPELL_BILE_LOOK             = kSpellSlice.first + 6,    // the vomit at the carrier as it lands (SV 2619)
        SPELL_BILE_HIT              = kSpellSlice.first + 7,    // the landing: resolve copy (Nature)
        SPELL_BILE_POOL_HIT         = kSpellSlice.first + 8,    // the pool's ticks: resolve copy (Nature)
        SPELL_BILE_POOL_LOOK        = kSpellSlice.first + 9,    // the goo on the pool's stalker (SV 90343)
        SPELL_GORE_HIT              = kSpellSlice.first + 10,   // the lane: resolve copy (Physical)
        SPELL_GORE_LOOK             = kSpellSlice.first + 11,   // the charge on him (SV 867)
        SPELL_FROST_BREATH          = kSpellSlice.first + 12,   // the 2 s bar (Frost, must land; SV 632)
        SPELL_FROST_BREATH_HIT      = kSpellSlice.first + 13,   // the cone: resolve copy (Frost)
        SPELL_VENOM_SPIT_LOOK       = kSpellSlice.first + 14,   // the spit at its player (SV 809)
        SPELL_VENOM_SPIT_HIT        = kSpellSlice.first + 15,   // the circle: resolve copy (Nature)
        SPELL_RAVENOUS              = kSpellSlice.first + 16,   // +30% attack speed a stack (SV 870)
        SPELL_THICK_HIDE            = kSpellSlice.first + 17,   // 15% less damage taken a stack (SV 90956)
        SPELL_BILE_MARK             = kSpellSlice.first + 18,   // the 2 s mark on Bile's carrier
        // kSpellSlice.first + 19 .. kSpellSlice.last (221839-221879): spare
    };
    inline constexpr std::uint32_t kSpellsUsed = 19;
    static_assert(kSpellSlice.Contains(SPELL_DISEASE_CLOUD_LOOK) && kSpellSlice.Contains(SPELL_BILE_MARK),
        "Glutton's spells sit in the slice");
    static_assert(kSpellsUsed == SPELL_BILE_MARK - SPELL_DISEASE_CLOUD_LOOK + 1, "kSpellsUsed counts the enum");

    // The corpses and the Bile stalker (RazorfenDownsRework.h kCreaturesGlutton; DT glutton.py).
    enum GluttonCreatures : std::uint32_t
    {
        NPC_CORPSE_QUILGUARD    = RazorfenDownsRework::kCreaturesGlutton.first + 0,
        NPC_CORPSE_FROSTWEAVER  = RazorfenDownsRework::kCreaturesGlutton.first + 1,
        NPC_CORPSE_TOMB_FIEND   = RazorfenDownsRework::kCreaturesGlutton.first + 2,
        NPC_CORPSE_GHOUL        = RazorfenDownsRework::kCreaturesGlutton.first + 3,
        NPC_CORPSE_BOAR         = RazorfenDownsRework::kCreaturesGlutton.first + 4,
        NPC_GLUTTON_BILE_STALKER = RazorfenDownsRework::kCreaturesGlutton.first + 5,
    };
    static_assert(std::uint32_t(NPC_CORPSE_QUILGUARD) == std::uint32_t(RazorfenDownsRework::NPC_CORPSE_FIRST)
        && std::uint32_t(NPC_CORPSE_BOAR) == std::uint32_t(RazorfenDownsRework::NPC_CORPSE_LAST)
        && std::uint32_t(NPC_GLUTTON_BILE_STALKER) == std::uint32_t(RazorfenDownsRework::NPC_BILE_STALKER),
        "D4's creature ids");

    // Registry tags: drill row 6, block 1120-1139 (HANDOFF s3.9). The numbers are G1's (BM MechanicDrill.h kRfdTagGl*):
    // the live fight posts the same number for the same mechanic (rule 29). 1120 (a corpse as a 1.5 yd marker) and 1123
    // (the drill's judge of a carrier off its corpse) are the drill's only: a live corpse is a creature, not a zone,
    // and the live Bile has no judged drop (s7 #11 A: the carrier is spared, the pool costs).
    enum GluttonTags : std::uint32_t
    {
        TAG_CORPSE      = 1120,     // drill only
        TAG_PARK        = 1121,     // the tank holds him by the best corpse left, from the emote to the pick
        TAG_BILE        = 1122,     // Bile, a 4 yd circle carried 2 s
        TAG_BILE_JUDGE  = 1123,     // drill only (DropJudgeTag(1122))
        TAG_POOL        = 1124,     // the Bile pool, 2% a second for the fight
        TAG_GORE        = 1125,     // Gore, a 4 yd lane to the farthest
        TAG_BREATH      = 1126,     // Frost Breath, a 15 yd frontal
        TAG_SPIT        = 1127,     // Venom Spit, 5 yd under a player
        // 1128-1139: free
    };

    struct DrillTag
    {
        std::uint32_t tag;
        char const* drillName;
        bool live;          // a live fight posts it (rule 29)
    };
    inline constexpr std::array<DrillTag, 8> kDrillTags{ {
        { TAG_CORPSE, "kRfdTagGlCorpse", false },
        { TAG_PARK, "kRfdTagGlPark", true },
        { TAG_BILE, "kRfdTagGlBile", true },
        { TAG_BILE_JUDGE, "kRfdTagGlBileJudge", false },
        { TAG_POOL, "kRfdTagGlPool", true },
        { TAG_GORE, "kRfdTagGlGore", true },
        { TAG_BREATH, "kRfdTagGlBreath", true },
        { TAG_SPIT, "kRfdTagGlSpit", true },
    } };

    // The kit latch's bar id (DungeonKit::BarLatch, rule 86). His only bar: Frost Breath, no kick (the kick table).
    enum GluttonBars : std::uint32_t
    {
        BAR_FROST_BREATH    = 1,
    };

    // creature_text 8567 (rev_glutton_razorfen_downs.sql; DT glutton.py TEXTS renders groups 2-11). Groups 0 and 1 are
    // the stock yells (sound 5823, 5824), untouched.
    enum GluttonTexts : std::uint8_t
    {
        TEXT_AGGRO              = 0,    // yell (stock): "Me smell stench of the living!"
        TEXT_SLAY               = 1,    // yell (stock): "Me feast on you all!"
        TEXT_HUNGRY             = 2,    // boss emote (the stock text): the meal's warning
        TEXT_VERY_HUNGRY        = 3,    // boss emote (the stock text): 20%
        TEXT_EAT_QUILGUARD      = 4,    // boss emote: the meal, naming the corpse (4-8 in CorpseKind order)
        TEXT_EAT_FROSTWEAVER    = 5,
        TEXT_EAT_TOMB_FIEND     = 6,
        TEXT_EAT_GHOUL          = 7,
        TEXT_EAT_BOAR           = 8,
        TEXT_HUNGRY_PLAYER      = 9,    // boss emote at the bite's mark: no corpse left
        TEXT_BITE               = 10,   // yell at the bite
        TEXT_BILE               = 11,   // boss emote at Bile's carrier
    };

    // `.dbtest rfd glutton <mechanic>` (DoAction) and the test reads (GetData) of the boss AI.
    enum GluttonActions : std::int32_t
    {
        ACTION_TEST_FEED    = 1,    // the hungry emote now (a meal, or a bite with no corpse left)
        ACTION_TEST_BILE    = 2,
        ACTION_TEST_GORE    = 3,    // these three whether eaten or not (one helping, two if eaten twice)
        ACTION_TEST_BREATH  = 4,
        ACTION_TEST_SPIT    = 5,
        ACTION_TEST_ABILITY = 6,    // the next eaten ability in turn
    };

    enum GluttonData : std::uint32_t
    {
        DATA_TEST_ENGAGED   = 1,
        DATA_TEST_CORPSES   = 2,    // corpses left
        DATA_TEST_MEALS     = 3,
        DATA_TEST_BITES     = 4,
        DATA_TEST_POOLS     = 5,
    };

    // ----------------------------------------------------------------------------------------------------------------
    // The leftovers: five kinds, what each gives, the bots' ranking
    // ----------------------------------------------------------------------------------------------------------------
    enum class CorpseKind : std::uint8_t
    {
        Quilguard   = 0,
        Frostweaver = 1,
        TombFiend   = 2,
        Ghoul       = 3,
        Boar        = 4,
    };
    inline constexpr std::size_t kKindCount = 5;

    enum class Gain : std::uint8_t
    {
        Gore        = 0,    // Quilguard
        FrostBreath = 1,    // Frostweaver
        VenomSpit   = 2,    // Tomb Fiend
        Ravenous    = 3,    // Ghoul (passive)
        ThickHide   = 4,    // Boar (passive)
    };

    constexpr Gain GainOf(CorpseKind kind)
    {
        return Gain(std::uint8_t(kind));
    }

    // The three dodged abilities go in the 8 s rotation; the two passives apply at the meal.
    constexpr bool IsActive(Gain gain)
    {
        return gain == Gain::Gore || gain == Gain::FrostBreath || gain == Gain::VenomSpit;
    }

    constexpr std::uint32_t CorpseEntry(CorpseKind kind)
    {
        return NPC_CORPSE_QUILGUARD + std::uint32_t(kind);
    }

    constexpr std::optional<CorpseKind> KindOfEntry(std::uint32_t entry)
    {
        if (entry < NPC_CORPSE_QUILGUARD || entry > NPC_CORPSE_BOAR)
            return std::nullopt;
        return CorpseKind(entry - NPC_CORPSE_QUILGUARD);
    }

    constexpr std::uint8_t MealText(CorpseKind kind)
    {
        return std::uint8_t(TEXT_EAT_QUILGUARD + std::uint8_t(kind));
    }

    constexpr char const* KindName(CorpseKind kind)
    {
        switch (kind)
        {
            case CorpseKind::Quilguard:
                return "quilguard";
            case CorpseKind::Frostweaver:
                return "frostweaver";
            case CorpseKind::TombFiend:
                return "tomb-fiend";
            case CorpseKind::Ghoul:
                return "ghoul";
            default:
                return "boar";
        }
    }

    constexpr char const* GainName(Gain gain)
    {
        switch (gain)
        {
            case Gain::Gore:
                return "gore";
            case Gain::FrostBreath:
                return "frost-breath";
            case Gain::VenomSpit:
                return "venom-spit";
            case Gain::Ravenous:
                return "ravenous";
            default:
                return "thick-hide";
        }
    }

    // The boss data the bots read (S Bots): Quilguard, Tomb Fiend, Frostweaver first (the dodged ones cost nothing to a
    // group that plays them); Ghoul and Boar are the ones to spoil (the passives always cost). Lower eats first.
    constexpr std::uint32_t BotRank(CorpseKind kind)
    {
        switch (kind)
        {
            case CorpseKind::Quilguard:
                return 0;
            case CorpseKind::TombFiend:
                return 1;
            case CorpseKind::Frostweaver:
                return 2;
            case CorpseKind::Ghoul:
                return 3;
            default:
                return 4;
        }
    }

    // A corpse the bots' Bile carrier stands on (the next to spoil); the others it keeps off.
    constexpr bool ToSpoil(CorpseKind kind)
    {
        return kind == CorpseKind::Ghoul || kind == CorpseKind::Boar;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Tune (rule 24): every percent and cadence. Percent of the reference row, the tank row on the tank (rule 17).
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        inline constexpr std::uint32_t kWarnFloorMs = RazorfenDownsRework::kWarnFloorMs;    // rule 7
        inline constexpr NH<std::uint32_t> kHealth = RazorfenDownsRework::Health::kGlutton;

        // Feeding (S: the emote every 25 s from 22 s, the meal 3 s later, 4 s eating, heals 5%; heroic every 18 s;
        // VERY hungry below 20%: every 12 s / 9 s)
        inline constexpr std::uint32_t kFeedFirstMs = 22000;
        inline constexpr NH<std::uint32_t> kFeedEveryMs{ 25000, 18000 };
        inline constexpr NH<std::uint32_t> kVeryHungryEveryMs{ 12000, 9000 };
        inline constexpr float kVeryHungryPct = 20.f;
        inline constexpr std::uint32_t kFeedWarnMs = 3000;      // the emote to the pick (rule 117) and to the bite
        inline constexpr std::uint32_t kMealMs = 4000;
        inline constexpr float kMealHealPct = 5.f;
        inline constexpr float kMealReachYd = 3.f;
        inline constexpr std::uint32_t kMealApproachMs = 8000;  // then he is placed by the corpse and eats
        // The bots' park (P7, rule 117): from kParkLeadMs before the emote to the pick, a circle of kParkRadiusYd on
        // the best corpse left. Rule 117 registers it at the emote (lead 0); designer question 2. The radius stays
        // under half the closest gap between two cells that can hold different kinds (cell 4 to cell 5's twin, 5.7 yd),
        // so every point of the circle is nearest its own corpse and the pick never feeds him a neighbor (R-1-B M2).
        inline constexpr std::uint32_t kParkLeadMs = 0;
        inline constexpr float kParkRadiusYd = 2.5f;

        // The bite (S: no corpse left; the nearest player at the emote; 40% / 80%, heals 5%; heroic Fattened +10% a
        // bite, no cap, ruling 20: the soft enrage). Bots pre-heal the marked player (P8).
        inline constexpr NH<float> kBitePct{ 40.f, 80.f };
        inline constexpr float kBiteHealPct = 5.f;
        inline constexpr float kPreHealPct = 95.f;
        inline constexpr std::uint32_t kFattenedPct = 10;           // the spell's own value (DT FATTENED_PCT)
        inline constexpr std::uint32_t kFattenedMaxStacks = 255;    // the aura stack cap: no cap in practice
        inline constexpr float kFattenedScalePerStack = 0.04f;      // the visual cap (LS s9 #4): his scale grows to
        inline constexpr float kFattenedScaleMax = 1.3f;            // 1.3 by the 8th bite and stops there

        // The eaten abilities (S: one every 8 s / 6 s in turn from the first meal; each a 2 s warning; 30% / 50% and
        // Weakened)
        inline constexpr NH<std::uint32_t> kAbilityEveryMs{ 8000, 6000 };
        inline constexpr NH<float> kAbilityPct{ 30.f, 50.f };
        inline constexpr std::uint32_t kAbilityWarnMs = 2000;
        inline constexpr std::uint32_t kRetryMs = 1000;
        // Gore: a 4 yd lane at the farthest player, 5 yd past them; he runs it after the warning
        inline constexpr float kGoreWidthYd = 4.f;
        inline constexpr float kGoreOverrunYd = 5.f;
        inline constexpr float kGoreRayYd = 60.f;
        inline constexpr float kGoreSpeed = 24.f;
        // Frost Breath: a 15 yd frontal; a second helping widens it (60 to 90 degrees)
        inline constexpr float kBreathYd = 15.f;
        inline constexpr float kBreathDeg = 60.f;
        inline constexpr float kBreathWideDeg = 90.f;
        inline constexpr std::uint32_t kBreathCastMs = kAbilityWarnMs;
        // Venom Spit: 5 yd under two random players (the tank included); a second helping throws a second volley as
        // the first lands
        inline constexpr float kSpitRadiusYd = 5.f;
        inline constexpr std::uint32_t kSpitPerVolley = 2;
        // Ravenous and Thick Hide: the spells' own values (DT RAVENOUS_PCT, THICK_HIDE_PCT), a stack a meal
        inline constexpr std::uint32_t kRavenousPct = 30;
        inline constexpr std::uint32_t kThickHidePct = 15;

        // Bile (S: from 10 s every 15 s / 12 s, a random player tank included; 4 yd carried 2 s; 30% / 50% and
        // Weakened; s7 #11 A: the carrier is spared, the pool ticks 2% a second for the fight from the landing; a
        // corpse it lands on dissolves)
        inline constexpr std::uint32_t kBileFirstMs = 10000;
        inline constexpr NH<std::uint32_t> kBileEveryMs{ 15000, 12000 };
        inline constexpr float kBileRadiusYd = 4.f;
        inline constexpr std::uint32_t kBileCarryMs = 2000;
        inline constexpr NH<float> kBilePct{ 30.f, 50.f };
        inline constexpr float kPoolPct = 2.f;
        inline constexpr std::uint32_t kPoolTickMs = 1000;
        inline constexpr std::uint32_t kPoolLifeMs = 600000;    // the fight (a wipe cancels them)
        inline constexpr std::uint32_t kPoolCap = 12;           // RB-57: the oldest goes first
        inline constexpr float kCorpseRadiusYd = 0.5f;          // a corpse dissolves when its center is in reach
        inline constexpr float kBilePreferYd = 1.5f;            // the bots' carrier stands this near a spoil corpse
        inline constexpr float kBileAvoidYd = kBileRadiusYd + kCorpseRadiusYd + 0.5f;  // and this far off a keeper

        // Disease Cloud (S: 1% every 3 s within 5 yd, always)
        inline constexpr float kCloudYd = 5.f;
        inline constexpr std::uint32_t kCloudTickMs = 3000;
        inline constexpr float kCloudPct = 1.f;

        // The corpses (s7 #24 B: the heroic repeats lie beside their twins; s7 #32 A: stand state DEAD, the dies-on-
        // spawn fallback behind kCorpsesDieOnSpawn and `.dbtest rfd glutton corpselook die`)
        inline constexpr float kTwinOffsetYd = 2.5f;
        inline constexpr bool kCorpsesDieOnSpawn = false;
        inline constexpr std::uint32_t kCorpseKeepSec = 3600;   // the fallback's corpse delay (outlasts any pull)

        // The fight's tracked registry handles: dropped once this old (the longest tracked one, the park, lives
        // kFeedWarnMs + kParkLeadMs); Cleanup still cancels whatever is younger. Pools are kept apart.
        inline constexpr std::uint32_t kTrackKeepMs = 15000;
        static_assert(kTrackKeepMs > 2 * (kFeedWarnMs + kParkLeadMs) && kTrackKeepMs > 2 * kAbilityWarnMs,
            "a tracked handle outlives its mechanic before it is dropped");
    }

    // A tracked handle: `at` is the fight clock when it was registered.
    template <typename Handle>
    struct Tracked
    {
        Handle handle;
        std::uint32_t at = 0;
    };

    // Drops the entries registered kTrackKeepMs or more before `now` (the list stays bounded in a long pull).
    template <typename Handle>
    void PruneTracked(std::vector<Tracked<Handle>>& tracked, std::uint32_t now)
    {
        tracked.erase(std::remove_if(tracked.begin(), tracked.end(), [now](Tracked<Handle> const& t)
        {
            return now >= t.at && now - t.at >= Tune::kTrackKeepMs;
        }), tracked.end());
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Rules (pinned by the host test)
    // ----------------------------------------------------------------------------------------------------------------

    // The next beat of a period: never sooner than half a period from now (a late beat does not double up).
    constexpr std::uint32_t NextDue(std::uint32_t due, std::uint32_t period, std::uint32_t now)
    {
        return std::max(due + period, now + period / 2);
    }

    constexpr std::uint32_t FeedEveryMs(bool heroic, bool veryHungry)
    {
        return veryHungry ? Tune::kVeryHungryEveryMs(heroic) : Tune::kFeedEveryMs(heroic);
    }

    constexpr bool VeryHungry(float healthPct)
    {
        return healthPct <= Tune::kVeryHungryPct;
    }

    // A second helping doubles a kind (only heroic has repeats): Gore runs `helpings` lanes back to back, Venom Spit
    // throws `helpings` volleys of two, Frost Breath widens.
    constexpr std::uint32_t GoreCount(std::uint32_t helpings)
    {
        return std::max<std::uint32_t>(1, helpings);
    }

    constexpr std::uint32_t SpitVolleys(std::uint32_t helpings)
    {
        return std::max<std::uint32_t>(1, helpings);
    }

    constexpr float BreathDeg(std::uint32_t helpings)
    {
        return helpings >= 2 ? Tune::kBreathWideDeg : Tune::kBreathDeg;
    }

    // The bite's damage (40% / 80% of the reference row, the tank row on the tank).
    constexpr float BitePct(bool heroic)
    {
        return Tune::kBitePct(heroic);
    }

    // His scale after `stacks` Fattened (a multiplier on his own scale), capped (the visual cap).
    constexpr float FattenedScale(std::uint32_t stacks)
    {
        return std::min(1.f + Tune::kFattenedScalePerStack * float(stacks), Tune::kFattenedScaleMax);
    }

    // Does Bile landing at `landing` dissolve a corpse at `corpse`?
    inline bool Dissolves(Vec2 landing, Vec2 corpse)
    {
        return DungeonKit::Distance(landing, corpse) <= Tune::kBileRadiusYd + Tune::kCorpseRadiusYd;
    }

    // What he has eaten: the dodged abilities in the order eaten (the rotation), each with its helpings; the passives'
    // helpings (their stacks).
    class Menu
    {
    public:
        // One meal of `kind`: the gain's helpings after it.
        std::uint32_t Eat(CorpseKind kind)
        {
            Gain const gain = GainOf(kind);
            std::uint32_t& n = _helpings[std::size_t(gain)];
            ++n;
            if (n == 1 && IsActive(gain))
                _turns.push_back(gain);
            return n;
        }

        std::uint32_t Helpings(Gain gain) const { return _helpings[std::size_t(gain)]; }
        std::size_t Actives() const { return _turns.size(); }
        bool Empty() const { return _turns.empty(); }

        // The next dodged ability in turn (nothing before one is eaten); Advance() after it fires.
        std::optional<Gain> Peek() const
        {
            if (_turns.empty())
                return std::nullopt;
            return _turns[_next % _turns.size()];
        }

        void Advance()
        {
            if (!_turns.empty())
                _next = (_next + 1) % _turns.size();
        }

        void Reset()
        {
            _helpings = {};
            _turns.clear();
            _next = 0;
        }

    private:
        std::array<std::uint32_t, kKindCount> _helpings{};
        std::vector<Gain> _turns;
        std::size_t _next = 0;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // The layout: five cells (RazorfenDownsRework.h kGluttonCorpses, NAVMESH 5.5), a random kind order each pull;
    // heroic adds two repeats of two different kinds, each lying beside its twin (s7 #24 B)
    // ----------------------------------------------------------------------------------------------------------------
    struct CorpseCell
    {
        CorpseKind kind = CorpseKind::Quilguard;
        Point3 at;
        bool twin = false;      // the heroic repeat beside its pair
    };

    // The hall's cross axis (perpendicular to its long axis at bearing 135 degrees): the twin lies kTwinOffsetYd along
    // it, toward bearing 45 degrees (the hall's wider side at every cell, NAVMESH 5.5 clearances 5.8 to 13.2 yd).
    inline Point3 TwinSpot(Point3 const& cell)
    {
        float const bearing = DungeonKit::kPi / 4.f;
        return { cell.x + Tune::kTwinOffsetYd * std::cos(bearing), cell.y + Tune::kTwinOffsetYd * std::sin(bearing),
            cell.z, cell.o };
    }

    // A uniform permutation of the five kinds from four draws in [0, 1) (Fisher-Yates).
    inline std::array<std::uint8_t, kKindCount> KindOrder(std::array<float, kKindCount - 1> const& u)
    {
        std::array<std::uint8_t, kKindCount> order{ { 0, 1, 2, 3, 4 } };
        for (std::size_t i = kKindCount - 1; i > 0; --i)
        {
            float const v = std::clamp(u[kKindCount - 1 - i], 0.f, 0.999999f);
            std::size_t const j = std::min(std::size_t(v * float(i + 1)), i);
            std::swap(order[i], order[j]);
        }
        return order;
    }

    // The two heroic repeats: two different kinds from two draws in [0, 1) (uniform over the ten pairs).
    inline std::array<std::uint8_t, 2> Repeats(float u0, float u1)
    {
        std::size_t const a = std::min(std::size_t(std::clamp(u0, 0.f, 0.999999f) * float(kKindCount)),
            kKindCount - 1);
        std::size_t b = std::min(std::size_t(std::clamp(u1, 0.f, 0.999999f) * float(kKindCount - 1)), kKindCount - 2);
        if (b >= a)
            ++b;
        return { { std::uint8_t(a), std::uint8_t(b) } };
    }

    // The cells: `order[i]` lies on cell i; heroic, each repeat kind gets a twin beside its cell.
    inline std::vector<CorpseCell> Layout(bool heroic, std::array<std::uint8_t, kKindCount> const& order,
        std::array<std::uint8_t, 2> const& repeats)
    {
        std::vector<CorpseCell> cells;
        cells.reserve(kKindCount + 2);
        for (std::size_t i = 0; i < kKindCount; ++i)
            cells.push_back({ CorpseKind(order[i] % kKindCount), RazorfenDownsRework::kGluttonCorpses[i], false });
        if (!heroic)
            return cells;
        for (std::uint8_t const r : repeats)
            for (std::size_t i = 0; i < kKindCount; ++i)
                if (std::uint8_t(cells[i].kind) == r % kKindCount)
                {
                    cells.push_back({ cells[i].kind, TwinSpot(cells[i].at), true });
                    break;
                }
        return cells;
    }

    // The bots' park: the best-ranked valid corpse (BotRank, then the nearest to him, then the guid).
    inline std::optional<std::size_t> BestCorpse(std::vector<RazorfenDownsKit::FoodView> const& corpses, Vec2 from)
    {
        std::optional<std::size_t> best;
        float bestYd = 0.f;
        for (std::size_t i = 0; i < corpses.size(); ++i)
        {
            RazorfenDownsKit::FoodView const& c = corpses[i];
            if (!c.valid)
                continue;
            float const yd = DungeonKit::Distance(c.at, from);
            bool better = !best;
            if (best)
            {
                RazorfenDownsKit::FoodView const& b = corpses[*best];
                if (c.rank != b.rank)
                    better = c.rank < b.rank;
                else if (yd < bestYd - RazorfenDownsKit::kFoodTieYd)
                    better = true;
                else if (yd <= bestYd + RazorfenDownsKit::kFoodTieYd)
                    better = c.guid < b.guid;
            }
            if (better)
            {
                best = i;
                bestYd = yd;
            }
        }
        return best;
    }

    // Where the meal pick measures from (rule 117's "nearest corpse"; RF-1 m3). With the bots' park live and his victim
    // inside its circle, from the victim: he stands a chase distance (about 5-7 yd) off the parked tank, so measured
    // from him the neighbor cell can be nearer than the parked corpse, while every point of the circle is nearest its
    // own corpse (kParkRadiusYd). Otherwise, from him.
    inline Vec2 MealPickFrom(Vec2 boss, std::optional<Vec2> park, std::optional<Vec2> victim)
    {
        if (park && victim && DungeonKit::Distance(*park, *victim) <= Tune::kParkRadiusYd)
            return *victim;
        return boss;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Rule 20 (rule 111, HANDOFF s3.6): the kill on paper at a steady group damage. Every feed (a meal or a bite) heals
    // 5%; the first `eatable` feeds are meals, the rest bites; VERY hungry below 20% shortens the cadence (latched).
    // Thick Hide and Ravenous are left out (the bots spoil them).
    // ----------------------------------------------------------------------------------------------------------------
    struct Timeline
    {
        std::uint32_t killMs = 0;           // 0: not dead by kSimCapMs
        std::uint32_t feeds = 0;
        std::uint32_t meals = 0;
        std::uint32_t bites = 0;
        std::uint32_t veryHungryMs = 0;     // 0: never
    };

    inline constexpr std::uint32_t kSimStepMs = 100;
    inline constexpr std::uint32_t kSimCapMs = 600000;

    inline Timeline Simulate(bool heroic, double health, double groupDps, std::uint32_t eatable)
    {
        Timeline t;
        double hp = health;
        std::uint32_t feedAt = Tune::kFeedFirstMs + Tune::kFeedWarnMs;
        bool veryHungry = false;
        for (std::uint32_t ms = kSimStepMs; ms <= kSimCapMs; ms += kSimStepMs)
        {
            hp -= groupDps * double(kSimStepMs) / 1000.0;
            if (hp <= 0.0)
            {
                t.killMs = ms;
                return t;
            }
            if (!veryHungry && VeryHungry(float(100.0 * hp / health)))
            {
                veryHungry = true;
                t.veryHungryMs = ms;
                feedAt = std::min(feedAt, ms + Tune::kVeryHungryEveryMs(heroic));
            }
            if (ms >= feedAt)
            {
                ++t.feeds;
                hp = std::min(health, hp + health * double(Tune::kMealHealPct) / 100.0);
                if (t.meals < eatable)
                    ++t.meals;
                else
                    ++t.bites;
                feedAt += FeedEveryMs(heroic, veryHungry);
            }
        }
        return t;
    }
}

#endif
