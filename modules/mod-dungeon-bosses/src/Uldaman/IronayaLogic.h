/*
 * mod-dungeon-bosses, Uldaman D3: Ironaya (7228), the pure, host-testable part (no engine headers;
 * tests/uldaman_ironaya_test.cpp). Her spell ids (UldamanRework.h kSpellsIronaya, 214820-214869, the Makers' Lights'
 * eight in MakersLightsLogic.h), the text groups, the registry tags (the drill's block 40-59, LESSONS A.3 #4, copied
 * from STAGE-G1's Bars table), the tuning (`namespace Tune`, rule 24) and the rules a host test pins: the beats
 * (hammers paused in Judgment, Wrath of Light 6 s off a hammer), the hammer colors, the four runes beside the pillars
 * and their carriers, the Judgment fall's spare rule, the Makers' Brand's end, Wrath of Light's chain and its color
 * double, the Keeper's Conduit's spot and the hard mode's human call.
 *
 * Build spec: SP 784-1065 (IR0-IR6, Build spec 991, Hard mode trigger 948-964), ruling 15, 16 and 36; handoff section
 * 3.5 row D3, rules 1-47 and the kick and dispel table, sections 3.6, 3.7, 3.8 (her chamber), 3.9 row 4, 3.10, s7 #10
 * A, #11 A, #13 B, #14 A, #26 (e) and (f) A, #27 A, section 10. Health is UldamanRework.h Health: never restated here.
 *
 * No stock code is mirrored: her stock SmartAI 7228 (Arcing Smash, Knock Away, War Stomp) is dropped by the S0 rev; the
 * stock Arcing Smash 8374 is still cast on normal (never edited), a copy on heroic (rule 16).
 */

#ifndef MOD_DUNGEON_BOSSES_ULDAMAN_IRONAYA_LOGIC_H
#define MOD_DUNGEON_BOSSES_ULDAMAN_IRONAYA_LOGIC_H

#include "DungeonKitMath.h"
#include "MakersLightsLogic.h"
#include "UldamanRework.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace UldamanIronaya
{
    using DungeonKit::NH;
    using DungeonKit::Vec2;
    using MakersLights::Color;
    using UldamanRework::kSpellsIronaya;
    using UldamanRework::kWarningFloorMs;

    // ----------------------------------------------------------------------------------------------------------------
    // Spells (apps/dbc-tools source/npcs/uldaman/ironaya.py; lib/test_uldaman_ironaya.py pins each id and name).
    // 214820 / 214821 the Infusion auras and 214830-214835 the hammer's hits and looks are MakersLightsLogic.h's.
    // ----------------------------------------------------------------------------------------------------------------
    enum IronayaSpells : std::uint32_t
    {
        SPELL_HAMMER_BAR            = 214822,   // IR2 her 3 s bar (Holy, InterruptFlags 0: the kick table)
        SPELL_JUDGMENT              = 214823,   // IR3 her 12 s self channel (Holy, InterruptFlags 0)
        SPELL_JUDGMENT_BEAM         = 214824,   // IR3 each rune stalker's gold chain to her (SV 10165), a look
        SPELL_SHIELD                = 214825,   // IR3a the absorb on her (every school, amount by script; SV 784)
        SPELL_SANCTIFIED            = 214826,   // IR3 spared: a buff for the rest of the channel (no effect)
        SPELL_JUDGED                = 214827,   // IR3 turned to stone: a 2 s stun (mechanic stun; SV 2111)
        SPELL_JUDGMENT_HIT          = 214828,   // IR3 the fall's hit on the judged (script hit, Holy)
        SPELL_STONE_PULSE           = 214829,   // IR3 the pulse every 2 s on the judged (script hit, Holy)
        // 214830-214835: MakersLightsLogic.h (the hammer's share, other color and looks)
        SPELL_WRATH_OF_THE_MAKERS   = 214836,   // IR3b the channel finished: everyone (script hit, Holy)
        SPELL_EXPOSED               = 214837,   // IR3a broken: +25% damage taken on her for 6 s
        SPELL_MAKERS_BRAND          = 214838,   // IR4 the Magic debuff (dispel expected; 12 s; SV 3400 at the apply)
        SPELL_MAKERS_BRAND_TICK     = 214839,   // IR4 its tick every 2 s (script hit, Holy)
        SPELL_WRATH_OF_LIGHT        = 214840,   // IR5 heroic: the 2 s cast at a player (Holy, InterruptFlags 0)
        SPELL_WRATH_OF_LIGHT_HIT    = 214841,   // IR5 each struck player (script hit, Holy; SV 12986)
        SPELL_ARCING_SMASH_HEROIC   = 214842,   // IR0 heroic: the 5 yd cone, 10% of the tank row (Physical)
        SPELL_CONDUIT_RISE          = 214843,   // IR6 the Conduit's rise look (SV 90563, a holy pillar)
        // 214844-214869: spare
    };
    std::uint32_t constexpr SPELL_ARCING_SMASH_STOCK = 8374;   // IR0 normal: the stock spell, cast as it is
    // IR6 the Keeper's Conduit's look (V's _visuals.py DISPLAY_CONDUIT: UL_TitanEnergy_02, model info 0.9 / 1.5).
    std::uint32_t constexpr DISPLAY_CONDUIT = 90877;
    static_assert(kSpellsIronaya.Contains(SPELL_HAMMER_BAR) && kSpellsIronaya.Contains(SPELL_CONDUIT_RISE),
        "D3's slice");

    // creature_text 7228 (rule 33: 0-based as SP prints them; group 0 is stock and stays the Keystone's line).
    enum IronayaTexts : std::uint8_t
    {
        SAY_RELEASE                 = 0,    // stock, said by the Keystone's SmartAI (row 5), never by the script
        EMOTE_HAMMER_HOLY           = 1,
        EMOTE_HAMMER_ARCANE         = 2,
        YELL_JUDGMENT               = 3,
        EMOTE_RESHUFFLE             = 4,
        EMOTE_CONDUIT               = 5,    // heroic
        YELL_CONDUIT_KILLED         = 6,    // heroic: the hard mode's latch
        YELL_DEATH                  = 7,
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Registry tags: the drill's block for Ironaya (STAGE-G1 Bars, `uldaman-shapes` cycle 2; LESSONS A.3 #4: diffed at
    // WP close). The live fight posts 40, 41 (the hammer, through MakersLights::TagsFor), 42 and 44; 43 and 45 are the
    // drill's alone (the stone is judged by the Stack, the Conduit has no registry shape).
    // ----------------------------------------------------------------------------------------------------------------
    enum IronayaTags : std::uint32_t
    {
        TAG_HAMMER_SOAK             = 40,   // Soak/40 group: a hammer its color did not fill
        TAG_HAMMER_OTHER            = 41,   // Zone/41: the other color in a hammer
        TAG_RUNE                    = 42,   // Stack/42: a carrier out of its own rune
        TAG_STONE                   = 43,   // Zone/43 reported (drill only)
        TAG_WRATH_OF_LIGHT          = 44,   // Spread/44: Wrath of Light
        TAG_CONDUIT                 = 45,   // Zone/45: a DPS on the unmarked Conduit (drill only)
    };
    static_assert(TAG_HAMMER_SOAK == MakersLights::kTagIronayaHammerSoak
        && TAG_HAMMER_OTHER == MakersLights::kTagIronayaHammerZone, "one tag per shape");
    inline std::array<std::uint32_t, 6> constexpr kDrillTags{ { TAG_HAMMER_SOAK, TAG_HAMMER_OTHER, TAG_RUNE, TAG_STONE,
        TAG_WRATH_OF_LIGHT, TAG_CONDUIT } };
    std::uint32_t constexpr kTagBlockFirst = 40;
    std::uint32_t constexpr kTagBlockLast = 59;

    // ----------------------------------------------------------------------------------------------------------------
    // Tuning (rule 24: every percent a constant, timers named, the 1.5 s warning floor asserted; percents are of the
    // reference row of her level, N = level 39 normal, H = level 60 heroic; s3.6)
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        // IR0 Arcing Smash (stock cadence; heroic about 10% of the tank row per hit)
        std::uint32_t constexpr kSmashFirstMinMs = 7000;
        std::uint32_t constexpr kSmashFirstMaxMs = 9000;
        std::uint32_t constexpr kSmashMinMs = 6000;
        std::uint32_t constexpr kSmashMaxMs = 10000;
        float constexpr kSmashHeroicTankPct = 10.f;

        // IR1 Infusion: the pull's split waits this long so the whole group is in combat (a switch, not in SP).
        std::uint32_t constexpr kInfusionAssignDelayMs = 1000;

        // IR2 Hammer of the Makers
        NH<std::uint32_t> constexpr kHammerFirstMs{ 10000, 10000 };
        NH<std::uint32_t> constexpr kHammerEveryMs{ 20000, 15000 };
        std::uint32_t constexpr kHammerCastMs = 3000;
        static_assert(kHammerCastMs >= kWarningFloorMs, "SYS 4");
        float constexpr kHammerRadiusYd = 8.f;
        NH<float> constexpr kHammerSoakPct{ 75.f, 100.f };
        NH<float> constexpr kHammerOtherColorPct{ 40.f, 45.f };
        NH<float> constexpr kHammerUnsoakedPct{ 25.f, 40.f };
        // Heroic: from the second hammer on, both colors at once (SP Heroic).
        std::uint32_t constexpr kHeroicPairFromHammer = 1;      // the hammer index (0 = the first)
        // The second hammer of a pair lands on a player this far from the first's when one stands there (a switch:
        // two overlapping circles of the two colors would hit a soaker with the other one).
        float constexpr kPairApartYd = 16.f;
        // Hammers pause during Judgment (SP IR2): none starts this close before a Judgment is due, and one due during
        // it comes this long after it ends (switches).
        std::uint32_t constexpr kHammerJudgmentLeadMs = kHammerCastMs + 1000;
        std::uint32_t constexpr kHammerAfterJudgmentMs = 3000;

        // IR3 Judgment
        NH<std::uint32_t> constexpr kJudgmentFirstMs{ 30000, 30000 };
        NH<std::uint32_t> constexpr kJudgmentEveryMs{ 45000, 40000 };
        std::uint32_t constexpr kJudgmentChannelMs = 12000;
        std::uint32_t constexpr kJudgmentFallMs = 3000;         // the yell, then the fall
        static_assert(kJudgmentFallMs >= kWarningFloorMs, "SYS 4");
        NH<float> constexpr kRuneRadiusYd{ 5.f, 4.f };
        // Each rune's center: this far from its pillar's center toward the chamber's middle. s3.8 reads 5 yd (heroic
        // 4 yd) with every disc at least 85% floor; a heroic 4 yd rune 4 yd out keeps only 80% (the pillar's corner
        // cuts it), 5 yd out 89% (the host test measures it): heroic keeps the 5 yd center (D3 designer question 1).
        NH<float> constexpr kRuneOffsetYd{ 5.f, 5.f };
        float constexpr kRuneMinFloorShare = 0.85f;
        NH<float> constexpr kJudgedPct{ 35.f, 45.f };
        NH<float> constexpr kStonePulsePct{ 8.f, 12.f };
        std::uint32_t constexpr kStoneMs = 2000;                // the stun (the aura's duration)
        std::uint32_t constexpr kStonePulseMs = 2000;
        NH<float> constexpr kWrathOfTheMakersPct{ 40.f, 60.f };
        std::uint32_t constexpr kExposedMs = 6000;              // the aura's duration (+25%: the aura's amount)
        float constexpr kExposedTakenPct = 25.f;
        // s7 #26 (e) A: Holy on one diagonal pair of pillars, Arcane on the other; which diagonal is Holy is rolled at
        // every Judgment (a switch: false keeps Holy on pillars 0 and 3).
        bool constexpr kRuneDiagonalRolled = true;
        // Judgment waits for a hammer or a Wrath of Light in flight; it never waits longer than this past its due time
        // (RB-17: the hammers never start inside kHammerJudgmentLeadMs, so a wait is at most one bar).
        std::uint32_t constexpr kJudgmentMaxWaitMs = 5000;

        // IR4 Makers' Brand
        std::uint32_t constexpr kBrandFirstMs = 6000;
        std::uint32_t constexpr kBrandEveryMs = 15000;
        std::uint32_t constexpr kBrandMs = 12000;
        std::uint32_t constexpr kBrandTickMs = 2000;
        NH<float> constexpr kBrandTickPct{ 5.f, 8.f };
        // The aura gone this close to its end counts as expired (the flip), earlier as dispelled.
        std::uint32_t constexpr kBrandExpiryMarginMs = 400;

        // IR5 Wrath of Light (heroic)
        std::uint32_t constexpr kWrathFirstMs = 12000;
        std::uint32_t constexpr kWrathEveryMs = 12000;
        std::uint32_t constexpr kWrathCastMs = 2000;
        static_assert(kWrathCastMs >= kWarningFloorMs, "SYS 4");
        float constexpr kWrathHopYd = 8.f;
        std::uint32_t constexpr kWrathMaxJumps = 4;
        float constexpr kWrathPct = 30.f;
        float constexpr kWrathOtherColorPct = 60.f;             // ruling 36: double to the other color
        // "6 s off the hammer": no Wrath starts within this long of a hammer's start, nor so late that its bar would
        // run into the next hammer's (kWrathHammerGapMs before it).
        std::uint32_t constexpr kWrathOffHammerMs = 6000;
        std::uint32_t constexpr kWrathHammerGapMs = 1000;
        // A switch: no Wrath of Light during Judgment (its 8 yd jumps would chain the rune stacks).
        bool constexpr kWrathPausedInJudgment = true;

        // IR6 the Keeper's Conduit (heroic)
        float constexpr kConduitDistanceYd = 12.f;
        float constexpr kConduitPillarClearYd = 1.5f;           // its body off a pillar's face
        float constexpr kConduitRuneClearYd = 1.f;              // its body off a rune's rim
        float constexpr kConduitScale = 2.5f;                   // V: CONDUIT_SCALE_RANGE (2, 3)
        // Ruling 16, the human call at the kill (s7 #14 A: no opt-out, so a slip must not arm it): a human (or a
        // human's pet) dealt it at least this share of its health, or a human kept it targeted this long without a
        // break (a deliberate "attack" call), or it carries a human group's skull when it dies. A tab-target or one
        // splash hit is neither.
        float constexpr kHumanCallDamagePct = 10.f;
        std::uint32_t constexpr kHumanCallTargetMs = 3000;
        std::uint32_t constexpr kHumanCallPollMs = 500;

        // Rule 15: a refused bar is tried again this much later.
        std::uint32_t constexpr kBarRetryMs = 1000;
    }

    // RB-17: the next due time after a beat that was due at `due` and fired at `now` (due, period, now).
    constexpr std::uint32_t NextDue(std::uint32_t due, std::uint32_t period, std::uint32_t now)
    {
        return std::max(due + period, now + period / 2);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // IR2: which hammers a beat casts
    // ----------------------------------------------------------------------------------------------------------------

    // How many hammers hammer `index` (0 = the first) is: normal one; heroic two (both colors) from the second.
    constexpr std::uint32_t HammersAt(bool heroic, std::uint32_t index)
    {
        return (heroic && index >= Tune::kHeroicPairFromHammer) ? 2 : 1;
    }

    // The color of a single hammer `index`: alternating from `first` (SP IR2).
    constexpr Color HammerColor(Color first, std::uint32_t index)
    {
        return (index % 2 == 0) ? first : MakersLights::Other(first);
    }

    // A hammer may start now: due, no Judgment running, and not so close before the next Judgment that it would land
    // inside it (SP IR2: paused during Judgment).
    constexpr bool HammerMayStart(std::uint32_t now, std::uint32_t hammerAt, std::uint32_t judgmentAt,
        bool judgmentRunning)
    {
        return !judgmentRunning && now >= hammerAt && now + Tune::kHammerJudgmentLeadMs <= judgmentAt;
    }

    // IR5: Wrath of Light may start now (heroic): due, 6 s after the last hammer's start, and its bar done a second
    // before the next hammer is due.
    constexpr bool WrathMayStart(std::uint32_t now, std::uint32_t wrathAt, bool hadHammer, std::uint32_t lastHammerAt,
        std::uint32_t nextHammerAt, bool judgmentRunning)
    {
        if (now < wrathAt || (judgmentRunning && Tune::kWrathPausedInJudgment))
            return false;
        if (hadHammer && now < lastHammerAt + Tune::kWrathOffHammerMs)
            return false;
        return now + Tune::kWrathCastMs + Tune::kWrathHammerGapMs <= nextHammerAt;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // IR3: the four runes beside the pillars (s7 #13 B, #26 (e) A; s3.8)
    // ----------------------------------------------------------------------------------------------------------------
    struct Rune
    {
        Vec2 center;
        Color color = Color::None;
    };

    // A pillar's 5 by 5 yd block (NAVMESH 3b: mesh holes 5.0 by 5.0 yd at the four centers, 14.8 yd tall).
    float constexpr kPillarHalfYd = 2.5f;
    // The chamber's floor (NAVMESH 3b "chamber proper": x -253.8..-215.2, y 296.2..331.2, z band -52..-44).
    float constexpr kChamberMinX = -253.8f;
    float constexpr kChamberMaxX = -215.2f;
    float constexpr kChamberMinY = 296.2f;
    float constexpr kChamberMaxY = 331.2f;
    float constexpr kChamberFloorZ = -47.6f;

    inline Vec2 PillarAt(std::size_t i)
    {
        return UldamanRework::kIronayaPillars[i].XY();
    }

    // The rune beside pillar `i`: `offset` yd from its center toward the chamber's middle.
    inline Vec2 RuneCenter(std::size_t i, float offset)
    {
        Vec2 const p = PillarAt(i);
        Vec2 const m = UldamanRework::kIronayaChamberMiddle.XY();
        float const d = DungeonKit::Distance(p, m);
        if (d <= 0.f)
            return p;
        return { p.x + (m.x - p.x) * offset / d, p.y + (m.y - p.y) * offset / d };
    }

    // The four runes, by pillar index: Holy on one diagonal pair (pillars 0 and 3 when `holyOnFirstDiagonal`, else 1
    // and 2), Arcane on the other (s7 #26 (e) A). The pillars: 0 (-245.5, 306.2), 1 (-245.5, 322.2), 2 (-224.2, 306.2),
    // 3 (-224.2, 322.2): 0 and 3 are one diagonal.
    inline std::array<Rune, 4> RunesFor(bool heroic, bool holyOnFirstDiagonal)
    {
        float const offset = Tune::kRuneOffsetYd(heroic);
        std::array<Rune, 4> runes{};
        for (std::size_t i = 0; i < 4; ++i)
        {
            bool const firstDiagonal = (i == 0 || i == 3);
            runes[i].center = RuneCenter(i, offset);
            runes[i].color = (firstDiagonal == holyOnFirstDiagonal) ? Color::Holy : Color::Arcane;
        }
        return runes;
    }

    // Inside rune `r` (2D within its radius, on its floor: rule 39).
    inline bool InsideRune(Rune const& r, float radius, Vec2 pos, float z)
    {
        return DungeonKit::Distance(pos, r.center) <= radius && UldamanRework::SameFloor(z, kChamberFloorZ);
    }

    // The Judgment fall's one rule (RB-36): a player is spared when they stand inside a rune of their own color (any
    // of the two). A player with no color is never spared.
    inline bool Spared(std::array<Rune, 4> const& runes, float radius, Color color, Vec2 pos, float z)
    {
        if (color == Color::None)
            return false;
        for (Rune const& r : runes)
            if (r.color == color && InsideRune(r, radius, pos, z))
                return true;
        return false;
    }

    // The carriers of each rune (s7 #11 A: one Stack per rune with carriers the script assigns, so no bot is bound to
    // both runes of its color, FACTS-FRAMEWORK F19): every colored player to the nearer rune of their color. A carrier
    // inside its rune is Spared (the same rune set and radius). -1: no color, no rune.
    struct RunePlayer
    {
        Vec2 pos;
        Color color = Color::None;
    };

    inline std::vector<int> AssignRunes(std::vector<RunePlayer> const& players, std::array<Rune, 4> const& runes)
    {
        std::vector<int> out(players.size(), -1);
        for (std::size_t p = 0; p < players.size(); ++p)
        {
            float best = 1e9f;
            for (std::size_t r = 0; r < runes.size(); ++r)
            {
                if (runes[r].color != players[p].color || players[p].color == Color::None)
                    continue;
                float const d = DungeonKit::Distance(players[p].pos, runes[r].center);
                if (d < best)
                {
                    best = d;
                    out[p] = int(r);
                }
            }
        }
        return out;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // IR4: the Makers' Brand's end
    // ----------------------------------------------------------------------------------------------------------------
    enum class BrandEnd : std::uint8_t
    {
        Running,
        Dispelled,      // gone early (a dispel, a death, an immunity): nothing more
        Expired,        // ran out: the player's color flips until the next reshuffle (s7 #26 (f) A)
    };

    constexpr BrandEnd BrandState(bool hasAura, std::uint32_t now, std::uint32_t expireAt)
    {
        if (hasAura)
            return BrandEnd::Running;
        return now + Tune::kBrandExpiryMarginMs >= expireAt ? BrandEnd::Expired : BrandEnd::Dispelled;
    }

    // A Brand this close to its end counts as run out (the script ends it on that tick: the fall never races the
    // player's own aura update).
    constexpr bool BrandDueBy(std::uint32_t expireAt, std::uint32_t at)
    {
        return at + Tune::kBrandExpiryMarginMs >= expireAt;
    }

    // IR3 / IR4 (RB-36, rule 11): the color a player will have when Judgment falls at `fallAt`: a Makers' Brand that
    // runs out by then has flipped it (the script ends such a Brand at the fall at the latest). The rune carriers are
    // assigned by this color, so a branded player is sent to the rune that will spare them.
    constexpr Color ColorAtFall(Color now, bool branded, std::uint32_t brandExpireAt, std::uint32_t fallAt)
    {
        return branded && BrandDueBy(brandExpireAt, fallAt) ? MakersLights::Other(now) : now;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // IR5: Wrath of Light's chain (heroic; ruling 36: the bolt takes its first target's color, and every player of the
    // other color it jumps to takes double)
    // ----------------------------------------------------------------------------------------------------------------
    struct ChainPlayer
    {
        Vec2 pos;
        float z = 0.f;
        Color color = Color::None;
    };

    // The struck players in order: `first`, then up to kWrathMaxJumps jumps, each to the nearest unstruck player within
    // kWrathHopYd of the last struck (2D, same floor). Empty when `first` is out of range.
    inline std::vector<std::size_t> WrathChain(std::vector<ChainPlayer> const& players, std::size_t first)
    {
        std::vector<std::size_t> out;
        if (first >= players.size())
            return out;
        out.push_back(first);
        std::vector<bool> struck(players.size(), false);
        struck[first] = true;
        for (std::uint32_t jump = 0; jump < Tune::kWrathMaxJumps; ++jump)
        {
            ChainPlayer const& last = players[out.back()];
            std::size_t best = players.size();
            float bestYd = Tune::kWrathHopYd;
            for (std::size_t i = 0; i < players.size(); ++i)
            {
                if (struck[i] || !UldamanRework::SameFloor(players[i].z, last.z))
                    continue;
                float const d = DungeonKit::Distance(players[i].pos, last.pos);
                if (d <= bestYd)
                {
                    bestYd = d;
                    best = i;
                }
            }
            if (best == players.size())
                break;
            struck[best] = true;
            out.push_back(best);
        }
        return out;
    }

    // The percent on a struck player: 30%, 60% when the bolt's color (its first target's) and theirs are two colors.
    constexpr float WrathPct(Color boltColor, Color struckColor)
    {
        return (boltColor != Color::None && struckColor != Color::None && boltColor != struckColor)
            ? Tune::kWrathOtherColorPct : Tune::kWrathPct;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // IR6: the Keeper's Conduit (heroic) and the hard mode's latch
    // ----------------------------------------------------------------------------------------------------------------

    inline bool InChamber(Vec2 p, float margin)
    {
        return p.x >= kChamberMinX + margin && p.x <= kChamberMaxX - margin && p.y >= kChamberMinY + margin
            && p.y <= kChamberMaxY - margin;
    }

    inline bool InPillar(Vec2 p, float clear)
    {
        for (std::size_t i = 0; i < 4; ++i)
        {
            Vec2 const c = PillarAt(i);
            if (std::fabs(p.x - c.x) <= kPillarHalfYd + clear && std::fabs(p.y - c.y) <= kPillarHalfYd + clear)
                return true;
        }
        return false;
    }

    // Its spot (SP IR6, s7 #13 B, s3.8): on the floor 12 yd from her, the bearing nearest the one toward the chamber's
    // middle, out of the pillars and the runes. Nullopt when no bearing of the ring fits (she was dragged to the Seal
    // mouth): the caller puts it at the chamber's middle.
    inline std::optional<Vec2> ConduitSpot(Vec2 boss, std::array<Rune, 4> const& runes, float runeRadius)
    {
        Vec2 const middle = UldamanRework::kIronayaChamberMiddle.XY();
        float const toMiddle = DungeonKit::Distance(boss, middle) > 0.5f ? DungeonKit::BearingTo(boss, middle) : 0.f;
        std::optional<Vec2> best;
        float bestTurn = 1e9f;
        for (int step = 0; step < 72; ++step)
        {
            float const o = float(step) * DungeonKit::kTwoPi / 72.f;
            Vec2 const p{ boss.x + Tune::kConduitDistanceYd * std::cos(o), boss.y + Tune::kConduitDistanceYd
                * std::sin(o) };
            if (!InChamber(p, 2.f) || InPillar(p, Tune::kConduitPillarClearYd))
                continue;
            bool onRune = false;
            for (Rune const& r : runes)
                if (DungeonKit::Distance(p, r.center) <= runeRadius + Tune::kConduitRuneClearYd)
                    onRune = true;
            if (onRune)
                continue;
            float turn = std::fabs(o - toMiddle);
            turn = std::min(turn, DungeonKit::kTwoPi - turn);
            if (turn < bestTurn)
            {
                bestTurn = turn;
                best = p;
            }
        }
        return best;
    }

    // The Conduit's kill counts for the hard mode (rule 45, s7 #14 A, ruling 16: a human call, bots never set it): on
    // heroic, while the Judgment's shield still holds, and a human called it (HumanCallCounts). It is then pending
    // until the shield breaks (ConduitCommits); the instance checks heroic, her slot and the flag again
    // (ConduitLatchAllowed).
    constexpr bool ConduitKillCounts(bool heroic, bool shieldHolds, bool humanCall)
    {
        return heroic && shieldHolds && humanCall;
    }

    // SP "Hard mode trigger": "kill the Conduit, then break the shield". A Conduit kill that counted is pending for
    // its Judgment; the latch is set only when that Judgment's shield then breaks (Wrath of the Makers at the channel's
    // end wastes it; the next Judgment raises a new Conduit).
    constexpr bool ConduitCommits(bool killPending, bool shieldBroken)
    {
        return killPending && shieldBroken;
    }

    // Ruling 16, the human call at the Conduit's death (Tune::kHumanCall*): a human damage share, a sustained human
    // target, or a human group's skull. `targetRunMs` is the longest unbroken run of polls a human targeted it.
    constexpr bool HumanCallCounts(std::uint32_t humanDamage, std::uint32_t maxHealth, std::uint32_t targetRunMs,
        bool skullAtDeath)
    {
        return skullAtDeath || targetRunMs >= Tune::kHumanCallTargetMs
            || (maxHealth && float(humanDamage) * 100.f >= Tune::kHumanCallDamagePct * float(maxHealth));
    }

    // The raid target icon the bots read first (mod-playerbots RtiValue "skull"; Group target icon index 7).
    std::uint8_t constexpr kSkullIcon = 7;
}

#endif
