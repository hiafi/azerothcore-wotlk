/*
 * mod-dungeon-bosses, Sunken Temple D2: Weaver (5720), pure half (no engine headers;
 * tests/sunk_weaver_test.cpp). Build spec docs/dungeons/sunken-temple-rework.md S:598-756 (Build spec 741), handoff
 * section 3.5 D2 digest, 3.6, 3.8, 3.9 (G1 row 2), 3.11 and section 10. The engine half is boss_weaver_rework.cpp.
 *
 *   Spells    the WP's ids, inside kSpellsWeaver (223680-223759), declared in apps/dbc-tools
 *             source/npcs/sunken_temple/weaver.py
 *   Tags      the WP's drill and registry tags, inside kDrillTagsWeaver (1430-1449): G1-TAGS-READY's numbers
 *   Tune      every percent and cadence (rule 24)
 *
 *   Creatures kCreaturesWeaver 302130-302134 (302130 the Acid Pool's look carrier, 302131 the Fate Stalker)
 *
 * The fight (normal / heroic):
 *   Bound Fates   at the pull and every 15 s: two random players (the tank included) are bound (heroic: two pairs, a
 *                 fifth player free). A debuff on both and a thread between them. Each thread sees two casts, at 3
 *                 and 9 s of it, in the rotation Spit, Lance, Buffet. Each cast picks one of a pair; the echo lands
 *                 on the other 2 s after the first lands. Heroic: both pairs at once, the spells differ (cast c:
 *                 the first pair rot[c], the second rot[c + 1]).
 *   Acid Spit     a 2 s cast: a 5 yd Spread on the target, then on the partner (both registered at the cast). The
 *                 carrier takes 15% either way; anyone else inside 40% / 50% and Weakened. Each landing leaves a 4 yd
 *                 pool (5% a second) for 45 s / the fight, all in one ZoneSet (rule 154), a ceiling of 40 on heroic.
 *   Dream Lance   a 3 s cast with the emote: a count-1 helper Soak (5 yd) on the target, then on the partner. 50% split
 *                 among everyone within 5 yd; alone 50% / 75%; everyone hit is Lanced 5 s, and a Lanced player takes
 *                 500% more (x6) from the next Lance.
 *   Wing Buffet   a 2 s cast: an 8 yd Spread on the target, then on the partner. The carrier takes 15%, is not thrown;
 *                 anyone else inside 40% / 50%, Weakened, and thrown 15 yd straight away from the carrier.
 */

#ifndef MOD_DUNGEON_BOSSES_SUNKEN_TEMPLE_WEAVER_LOGIC_H
#define MOD_DUNGEON_BOSSES_SUNKEN_TEMPLE_WEAVER_LOGIC_H

#include "SunkenTempleRework.h"
#include <algorithm>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace Weaver
{
    // Every spell of this WP sits in this slice (SunkenTempleRework.h; ids.yaml reservation `sunken_temple`).
    inline constexpr SunkenTempleRework::IdSlice kSpellSlice = SunkenTempleRework::kSpellsWeaver;
    inline constexpr SunkenTempleRework::IdSlice kTagBlock = SunkenTempleRework::kDrillTagsWeaver;
    inline constexpr SunkenTempleRework::IdSlice kCreatureSlice = SunkenTempleRework::kCreaturesWeaver;
    inline constexpr std::uint32_t kSlot = SunkenTempleRework::SLOT_WEAVER;
    inline constexpr std::uint32_t kEntry = SunkenTempleRework::NPC_WEAVER;
    inline constexpr char kKey[] = "weaver";                // the log key and `.dbtest sunk weaver`

    // D2: SPELL_<NAME> = kSpellSlice.first + n (source/npcs/sunken_temple/weaver.py declares the same ids).
    enum WeaverSpells : std::uint32_t
    {
        SPELL_BOUND_FATES       = kSpellSlice.first + 0,    // the debuff on both bound players (16 s, script-removed)
        SPELL_FATE_THREAD       = kSpellSlice.first + 1,    // the thread: the stalker's channel at the partner (7859)
        SPELL_SPIT_BAR          = kSpellSlice.first + 2,    // Acid Spit's 2 s bar (not kickable)
        SPELL_SPIT              = kSpellSlice.first + 3,    // the Spread's hit (resolve copy, Nature)
        SPELL_SPIT_SPLASH       = kSpellSlice.first + 4,    // the carrier's 15% (script amount, Nature)
        SPELL_SPIT_POOL         = kSpellSlice.first + 5,    // the pools' tick (resolve copy, Nature)
        SPELL_SPIT_POOL_LOOK    = kSpellSlice.first + 6,    // the pool's lasting look on its carrier (90343)
        SPELL_LANCE_BAR         = kSpellSlice.first + 7,    // Dream Lance's 3 s bar (not kickable)
        SPELL_LANCE_BEAM        = kSpellSlice.first + 8,    // the lance's beam: a stalker's channel (94211)
        SPELL_LANCE             = kSpellSlice.first + 9,    // a share of the Lance (script amount, Nature)
        SPELL_LANCED            = kSpellSlice.first + 10,   // Lanced, 5 s
        SPELL_BUFFET_BAR        = kSpellSlice.first + 11,   // Wing Buffet's 2 s bar (not kickable; 94210's precast)
        SPELL_BUFFET            = kSpellSlice.first + 12,   // the Spread's hit (resolve copy, Nature)
        SPELL_BUFFET_SPLASH     = kSpellSlice.first + 13,   // the carrier's 15% (script amount, Nature)
    };
    inline constexpr std::uint32_t kSpellsUsed = 14;
    static_assert(SPELL_BUFFET_SPLASH <= kSpellSlice.last);
    static_assert(SPELL_BOUND_FATES + kSpellsUsed - 1 == SPELL_BUFFET_SPLASH);

    enum WeaverCreatures : std::uint32_t
    {
        NPC_ACID_POOL           = kCreatureSlice.first + 0, // the pool's look carrier (kit helper, invisible)
        NPC_FATE_STALKER        = kCreatureSlice.first + 1, // the thread's and the lance's beam caster (kit helper)
    };
    static_assert(NPC_FATE_STALKER <= kCreatureSlice.last);

    // D2: TAG_<NAME> = kTagBlock.first + n. 1430-1436 are G1-TAGS-READY's numbers for the same mechanics; 1437-1439
    // are this WP's live-only bar ids (BarSpec::tag, no registry mechanic).
    enum WeaverTags : std::uint32_t
    {
        TAG_SPIT                = kTagBlock.first + 0,      // 1430 Acid Spit: two 5 yd Spreads              gated
        TAG_SPIT_POOL           = kTagBlock.first + 1,      // 1431 the pools (one ZoneSet)                    gated(2)
        TAG_LANCE               = kTagBlock.first + 2,      // 1432 Dream Lance's helper Soaks               group
        TAG_BUFFET              = kTagBlock.first + 3,      // 1433 Wing Buffet: two 8 yd Spreads + throw    gated
        TAG_LANCE_CROSSED       = kTagBlock.first + 4,      // 1434 H the echo Lance's ClaimWindow Soak      group
        TAG_BOUND               = kTagBlock.first + 5,      // 1435 Bound Fates (beam, echo)                 live-only
        TAG_LANCED              = kTagBlock.first + 6,      // 1436 Lanced                                    live-only
        TAG_BAR_SPIT            = kTagBlock.first + 7,      // 1437 the bars (BarLatch ids)                  live-only
        TAG_BAR_LANCE           = kTagBlock.first + 8,      // 1438
        TAG_BAR_BUFFET          = kTagBlock.first + 9,      // 1439
    };
    static_assert(TAG_BAR_BUFFET <= kTagBlock.last);

    // The texts (creature_text 5720, the D2 rev; weaver.py TEXTS). Bound Fates' emote names two players, which
    // creature_text cannot: the script builds it (BindEmote) and sends it as a boss emote (type 41's channel).
    enum WeaverTexts : std::uint8_t
    {
        YELL_WV_AGGRO           = 0,    // "Hold still. I am not finished with you."
        EMOTE_WV_LANCE          = 1,    // "%s draws a Dream Lance. Share it with one other, and only once!"
        YELL_WV_LANCED_DEATH    = 2,    // "One thread, pulled twice."
        YELL_WV_DEATH           = 3,    // "The cloth... unravels..."
    };

    // Visuals (V's _visuals.py WV_*; the DT file wires them, the header keeps them for the tests).
    inline constexpr std::uint32_t WV_BEAM = 7859;          // the thin green thread (Green Beam 31628's)
    inline constexpr std::uint32_t WV_LANCE = 94211;        // Dream Lance's thick green beam (V's copy of SV 8940)
    inline constexpr std::uint32_t WV_SPIT_STATE = 90343;   // the 8 yd green goo State (the 4 yd pool)
    inline constexpr std::uint32_t WV_WING_BUFFET = 94210;  // Wing Buffet without its healing ring

    // ----------------------------------------------------------------------------------------------------------------
    // Tune
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        using SunkenTempleRework::NH;

        inline constexpr std::uint32_t kWarnFloorMs = SunkenTempleRework::kWarnFloorMs;     // rule 7
        inline constexpr NH<std::uint32_t> kHealth = SunkenTempleRework::Health::kWeaver;

        // Bound Fates (S:625-629, Build spec 744).
        inline constexpr std::uint32_t kThreadMs = 15000;
        inline constexpr std::uint32_t kBoundAuraMs = kThreadMs + 1000;     // outlives its thread (RB-153); removed
        inline constexpr std::uint32_t kFirstCastMs = 3000;                 // into each thread
        inline constexpr std::uint32_t kSecondCastMs = 9000;
        inline constexpr std::uint32_t kEchoDelayMs = 2000;                 // the echo lands 2 s after the first
        inline constexpr std::uint32_t kThreadSnapMs = 250;                 // the thread stalker's follow poll
        inline constexpr float kThreadSnapYd = 1.f;
        inline constexpr float kFightRangeYd = 100.f;                       // the hall: every pick reaches it

        // Acid Spit.
        inline constexpr std::uint32_t kSpitCastMs = 2000;
        inline constexpr float kSpitRadiusYd = 5.f;
        inline constexpr float kTargetPct = 15.f;                           // Spit's and Buffet's carrier, unavoidable
        inline constexpr NH<float> kSpitPct{ 40.f, 50.f };
        inline constexpr float kPoolRadiusYd = 4.f;
        inline constexpr NH<std::uint32_t> kPoolLifeMs{ 45000, 0 };         // 0: the fight
        inline constexpr std::uint32_t kPoolTickMs = 1000;
        inline constexpr float kPoolPct = 5.f;                              // a second
        inline constexpr std::uint32_t kPoolCeiling = 40;                   // heroic: the oldest goes (RB-121)

        // Dream Lance (ruling 19).
        inline constexpr std::uint32_t kLanceCastMs = 3000;
        inline constexpr float kLanceRadiusYd = 5.f;
        inline constexpr std::uint8_t kLanceHelpers = 1;                    // a count-1 helper Soak (2 bodies)
        inline constexpr float kLanceSplitPct = 50.f;                       // shared among everyone inside
        inline constexpr NH<float> kLanceAlonePct{ 50.f, 75.f };
        inline constexpr float kLancedMultiplier = 6.f;                     // "500% more from the next Lance"
        inline constexpr std::uint32_t kLancedMs = 5000;
        inline constexpr std::uint32_t kCrossedLeadMs = 1500;               // heroic echo: the claimer's get-in
        inline constexpr std::uint32_t kCrossedStayMs = 250;

        // Wing Buffet.
        inline constexpr std::uint32_t kBuffetCastMs = 2000;
        inline constexpr float kBuffetRadiusYd = 8.f;
        inline constexpr NH<float> kBuffetPct{ 40.f, 50.f };
        inline constexpr float kBuffetThrowYd = 15.f;
        inline constexpr float kThrowWallMarginYd = 1.f;                    // stop short of a wall on the throw
        inline constexpr float kThrowMinYd = 2.f;                           // a shorter clear run: no throw
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Pure rules
    // ----------------------------------------------------------------------------------------------------------------
    enum class Cast : std::uint8_t
    {
        Spit,
        Lance,
        Buffet,
    };

    inline char const* CastName(Cast c)
    {
        switch (c)
        {
            case Cast::Spit:
                return "spit";
            case Cast::Lance:
                return "lance";
            case Cast::Buffet:
                return "buffet";
        }
        return "?";
    }

    // The rotation Spit, Lance, Buffet (S:627): cast number `castIndex` (from 0 at the pull) on pair `pair` (heroic:
    // the second pair takes the next spell, so the two pairs' spells always differ).
    inline Cast CastFor(std::uint32_t castIndex, std::uint32_t pair = 0)
    {
        switch ((castIndex + pair) % 3)
        {
            case 0:
                return Cast::Spit;
            case 1:
                return Cast::Lance;
            default:
                return Cast::Buffet;
        }
    }

    // The cast's bar length (its warning; the echo lands kEchoDelayMs after it).
    inline std::uint32_t CastMs(Cast c)
    {
        return c == Cast::Lance ? Tune::kLanceCastMs : (c == Cast::Spit ? Tune::kSpitCastMs : Tune::kBuffetCastMs);
    }

    inline std::uint32_t EchoWarnMs(Cast c)
    {
        return CastMs(c) + Tune::kEchoDelayMs;
    }

    // Heroic: one bar shows for both pairs; the Lance's when one of them is a Lance (its emote and its 3 s), else the
    // first pair's spell. The other spell runs on its registry circles alone.
    inline Cast BarFor(Cast first, Cast second, bool twoPairs)
    {
        if (twoPairs && second == Cast::Lance)
            return Cast::Lance;
        return first;
    }

    // How many pairs a thread binds out of `players` fight players: normal one (two players needed), heroic two when
    // four are there, else one.
    inline std::uint32_t PairsFor(std::uint32_t players, bool heroic)
    {
        if (players < 2)
            return 0;
        if (heroic && players >= 4)
            return 2;
        return 1;
    }

    // The thread's casts start at 3 and 9 s; `msIntoThread` is the time since the thread was bound.
    inline bool CastDue(std::uint32_t msIntoThread, std::uint32_t castsDone)
    {
        if (castsDone == 0)
            return msIntoThread >= Tune::kFirstCastMs;
        if (castsDone == 1)
            return msIntoThread >= Tune::kSecondCastMs;
        return false;
    }

    // One player's share of a Lance with `inside` players within 5 yd of its anchor (the anchor included): alone the
    // alone percent, else the split; a Lanced player x6 (ruling 19: done right, 25% each; a helper who shares both
    // 25% then 150%; five stacked 10% then 60%).
    inline float LanceSharePct(std::uint32_t inside, bool heroic, bool lanced)
    {
        float const base = inside <= 1 ? Tune::kLanceAlonePct(heroic) : Tune::kLanceSplitPct / float(inside);
        return lanced ? base * Tune::kLancedMultiplier : base;
    }

    // The Lance's helpers (raw guids): normal everyone fighting but the bound pair; heroic the first Lance goes to
    // the free player (the other pair when nobody is free), the echo to the other pair (after their own spell).
    struct LanceCarriers
    {
        std::vector<std::uint64_t> first;
        std::vector<std::uint64_t> echo;
    };

    inline LanceCarriers LanceCarriersFor(std::vector<std::uint64_t> const& fight, std::uint64_t a, std::uint64_t b,
        std::vector<std::uint64_t> const& otherPair, std::uint64_t freePlayer, bool heroic)
    {
        LanceCarriers out;
        auto fights = [&fight](std::uint64_t g) { return std::find(fight.begin(), fight.end(), g) != fight.end(); };
        if (!heroic || otherPair.empty())
        {
            for (std::uint64_t g : fight)
                if (g != a && g != b)
                    out.first.push_back(g);
            out.echo = out.first;
            return out;
        }
        for (std::uint64_t g : otherPair)
            if (fights(g))
                out.echo.push_back(g);
        if (freePlayer != 0 && fights(freePlayer))
            out.first.push_back(freePlayer);
        else
            out.first = out.echo;
        return out;
    }

    // The pool life for ZoneSetAdd and the look (0: the fight).
    inline std::uint32_t PoolLifeMs(bool heroic)
    {
        return Tune::kPoolLifeMs(heroic);
    }

    // Heroic pools last the fight: past the ceiling the oldest goes (its look and its circle).
    inline bool PoolOverCeiling(std::size_t live)
    {
        return live > Tune::kPoolCeiling;
    }

    // The thrown length: the throw's own 15 yd when nothing stops it (`clearYd`, the collision-free distance along
    // the throw's bearing, reaches it), else cut short of the wall by the margin; 0 when less than kThrowMinYd is
    // left (no throw).
    inline float ThrowYd(float clearYd)
    {
        if (clearYd >= Tune::kBuffetThrowYd - 0.01f)
            return Tune::kBuffetThrowYd;
        float const yd = std::min(Tune::kBuffetThrowYd, clearYd - Tune::kThrowWallMarginYd);
        return yd < Tune::kThrowMinYd ? 0.f : yd;
    }

    // Bound Fates' boss emote (sent as CHAT_MSG_RAID_BOSS_EMOTE: "%s" is the speaker's name). One line per thread;
    // heroic names both pairs.
    inline std::string BindEmote(std::vector<std::pair<std::string, std::string>> const& pairs)
    {
        if (pairs.empty())
            return {};
        std::string text = "%s binds the fates of " + pairs[0].first + " and " + pairs[0].second;
        if (pairs.size() > 1)
            text += ", and of " + pairs[1].first + " and " + pairs[1].second;
        return text + ".";
    }

    // Rule 156: the fight's mechanic counters, one line at its end.
    struct Counters
    {
        std::uint32_t threads = 0;
        std::uint32_t pairs = 0;
        std::uint32_t spits = 0;
        std::uint32_t lances = 0;
        std::uint32_t buffets = 0;
        std::uint32_t echoes = 0;
        std::uint32_t lanceAlone = 0;
        std::uint32_t lanceShared = 0;
        std::uint32_t lancedDoubles = 0;
        std::uint32_t thrown = 0;
        std::uint32_t throwBlocked = 0;
        std::uint32_t pools = 0;
        std::uint32_t poolsRetired = 0;
        std::uint32_t lancedDeaths = 0;
        std::uint32_t barsLost = 0;
    };

    inline std::string SummaryLine(Counters const& c)
    {
        return "threads=" + std::to_string(c.threads) + " pairs=" + std::to_string(c.pairs) + " spit="
            + std::to_string(c.spits) + " lance=" + std::to_string(c.lances) + " buffet=" + std::to_string(c.buffets)
            + " echoes=" + std::to_string(c.echoes) + " lance_alone=" + std::to_string(c.lanceAlone)
            + " lance_shared=" + std::to_string(c.lanceShared) + " lanced_twice=" + std::to_string(c.lancedDoubles)
            + " thrown=" + std::to_string(c.thrown) + " throw_blocked=" + std::to_string(c.throwBlocked) + " pools="
            + std::to_string(c.pools) + " pools_retired=" + std::to_string(c.poolsRetired) + " lanced_deaths="
            + std::to_string(c.lancedDeaths) + " bars_lost=" + std::to_string(c.barsLost);
    }
}

#endif
