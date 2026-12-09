/*
 * mod-dungeon-bosses, Wailing Caverns D9: Mutanus the Devourer (3654) with the reworked Naralex awakening, the pure
 * rules (no engine headers; host-tested by tests/wailing_caverns_mutanus_test.cpp). The fight is
 * boss_mutanus_the_devourer_rework.cpp (Mutanus, the Nightmare Ectoplasm 5763 and the waking Nightmare Thorn); the
 * scene is npc_naralex_awakening_rework.cpp (the Disciple of Naralex 3678 and Naralex 3679); the hard mode's hooks are
 * MutanusFight.h; the data apps/dbc-tools source/npcs/wailing_caverns/mutanus_the_devourer.py and the rev
 * data/sql/updates/pending_db_world/rev_mutanus_wailing_caverns.sql (texts, the dream thorn GO).
 *
 * Spec: docs/dungeons/wailing-caverns-rework.md "## Mutanus the Devourer" (Build spec, the reworked awakening, the
 * stock awakening); handoff section 3.5 D9 digest, rules 76-84, the kick table (no kick; Naralex's Nightmare,
 * Thundercrack, Terrify and Devour are bars that land; Terrify's fear is Magic, a dispel reward), sections 3.6, 3.7,
 * 3.8, 3.9 rows 1 and 9; s7 #9 A, #10 A, #12 A, #13 A, #18 A, #27 A, #30 (f, g), #35 A.
 *
 *   The awakening   from Waiting, the Disciple's gossip "Wake him." (and "Wake him all at once." on heroic at four
 *                   Fragments, a confirm box, which arms the hard mode): a 10 s channel while he cannot be attacked,
 *                   Naralex thrashes, Mutanus tears out of the nightmare beside the bed (his stop). A wipe despawns him
 *                   and every add and gives the Disciple his gossip back. At his death Naralex wakes (his stock lines 3
 *                   to 5) and stays at his bed with the Disciple (normal; heroic he leaves after his lines).
 *   MU1 Naralex's Nightmare  a 2 s bar at 15 s and every 30 s: 3 / 6 Nightmare Thorns grow on dream Naralex
 *                   (heroic: +1 for every thing he has eaten, Nothing Wasted), the Disciple opens the red Nightmare
 *                   Portal by the bed (1 / 2 places, 10 s; a dream lasts up to 12 s) and one Nightmare Ectoplasm spills
 *                   from the bed.
 *   MU2 The thorns  a 1 s use each (in the dream): each pulled makes him take 10% more for 15 s (a stack); the last one
 *                   wakes the dreamers clean. Each thorn left when the dream is over spills an ectoplasm. Heroic: a
 *                   pulled thorn lands in the waking world where its dreamer stands, a Nightmare Thorn (5,000, withers
 *                   after 20 s).
 *   MU3 The Devourer in the dream  his dream-self (twice his size) over Naralex lunges at a dreamer every 5 / 4
 *                   s: a 2 s wind-up, a 60 degree cone 12 yd, 20% / 50% (hard mode 60%) plus Weakened.
 *   MU4 Ectoplasm and Devour  ectoplasms crawl to him at half speed; one that reaches him is eaten: he heals 5% and
 *                   gains a stack of Fed (+10% damage, normal cap 5; heroic no cap; hard mode 15%). Heroic: Devour
 *                   every 20 s after a 2.5 s wind-up eats every thorn and ectoplasm within 20 yd; Nothing Wasted adds a
 *                   thorn to every later dream per thing eaten; the bot tank keeps him 20 yd off the pile (tank-only
 *                   circles).
 *   MU5 Thundercrack  every 18 / 15 s from 10 s: a 2 s wind-up, then 10 / 12 / 12 yd round him, 30 / 60 / 75% plus
 *                   Weakened (awake players; both worlds during the hard mode's swallow).
 *   MU6 Terrify     every 25 / 20 s from 20 s: a 2 s cast; anyone facing him is feared 2 s (Magic) and Weakened, the
 *                   tank included; 0 / 30 / 40%.
 */

#ifndef MOD_DUNGEON_BOSSES_WAILING_CAVERNS_MUTANUS_LOGIC_H
#define MOD_DUNGEON_BOSSES_WAILING_CAVERNS_MUTANUS_LOGIC_H

#include "DungeonKitMath.h"
#include "WailingCavernsRework.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <utility>
#include <vector>

namespace WailingCavernsMutanus
{
    using DungeonKit::Vec2;
    using WailingCavernsRework::IdSlice;

    // ----------------------------------------------------------------------------------------------------------------
    // Ids (section 3.3: spells 219830-219889, creatures 301810-301824, GOs 301554-301556)
    // ----------------------------------------------------------------------------------------------------------------
    IdSlice constexpr kSpellSlice = WailingCavernsRework::kSpellsMutanus;
    IdSlice constexpr kCreatureSlice{ 301810, 301824 };
    IdSlice constexpr kGameObjectSlice{ 301554, 301556 };

    enum MutanusSpells : std::uint32_t
    {
        SPELL_NARALEX_NIGHTMARE     = 219830,   // MU1 the 2 s bar (a copy of 7967, rule 84; Shadow, InterruptFlags 0)
        SPELL_DREAM_SELF            = 219831,   // look: the ghost (SV 14991) on dream Mutanus and dream Naralex
        SPELL_PULL_THORN            = 219832,   // MU2 a dreaming human's 1 s use of a thorn (go_wc_dwell_object)
        SPELL_THORN_PULLED          = 219833,   // MU2 its hidden 2 s marker (the job's poll)
        SPELL_THORN_PULL_LOOK       = 219834,   // look: the splinters (SV 90344) on dream Naralex at each pull
        SPELL_UNRAVELING            = 219835,   // MU2 +10% damage taken a stack, 15 s (a stack per thorn pulled)
        SPELL_DREAM_LUNGE           = 219836,   // MU3 the lunge's hit (resolve copy, Shadow)
        SPELL_FED                   = 219837,   // MU4 +10% damage done a stack (SV 90554)
        SPELL_FED_HARD_MODE         = 219838,   // MU4 the hard mode's Fed, +15% a stack
        SPELL_DEVOUR                = 219839,   // MU4 heroic: the 2.5 s bar (InterruptFlags 0)
        SPELL_DEVOUR_PULL           = 219840,   // look: the Death Grip chain (SV 10906) on each thing he drags in
        SPELL_NIGHTMARE_PORTAL      = 219841,   // look: the red Nightmare Portal (SV 15214) on its stalker
        SPELL_THUNDERCRACK          = 219842,   // MU5 the 2 s wind-up bar (a copy of 8150, rule 84; SV 358)
        SPELL_THUNDERCRACK_HIT      = 219843,   // MU5 the circle round him (resolve copy, Nature)
        SPELL_TERRIFY               = 219844,   // MU6 the 2 s bar (a copy of 7399, rule 84; SV 736)
        SPELL_TERRIFY_HIT           = 219845,   // MU6 the look-away's hit (resolve copy, Shadow)
        SPELL_TERRIFY_FEAR          = 219846,   // MU6 the 2 s fear (Magic: a dispel reward)
    };
    std::uint32_t constexpr kSpellCount = 17;       // 219847-219889 spare

    enum MutanusCreatures : std::uint32_t
    {
        NPC_DREAM_MUTANUS       = 301810,   // his dream-self over Naralex (phase 2, CDI 4088 at scale 2, the ghost)
        NPC_DREAM_NARALEX       = 301811,   // Naralex's dream-self on the bed (phase 2, CDI 4216 asleep, the ghost)
        NPC_NIGHTMARE_THORN     = 301812,   // heroic: a pulled thorn in the waking world (CDI 19034 at 1.5)
        NPC_NIGHTMARE_PORTAL    = 301813,   // the portal's look stalker (phase 1, SV 15214 while it is open)
    };

    enum MutanusGameObjects : std::uint32_t
    {
        GO_DREAM_THORN          = 301554,   // a Nightmare Thorn on dream Naralex (GODI 6946 at size 2; the 1 s use)
    };

    // The looks the script sets (_visuals.py): the dream Mutanus's scale; the waking thorn's display scale; the jaws.
    float constexpr kDreamMutanusScale = 2.0f;              // DREAM_MUTANUS_SCALE
    float constexpr kWakingThornScale = 1.5f;               // WAKING_THORN_SCALE
    std::uint32_t constexpr kDisplayWakingThorn = 19034;    // DISPLAY_THORN_WAKING
    std::uint32_t constexpr kEmoteStateJaws = 451;          // EMOTE_SPECIAL_UNARMED (anim 118, the murloc has it)
    std::uint32_t constexpr kEmoteEmerge = 449;             // EMOTE_EMERGE (the Lasher has it)
    std::uint32_t constexpr kEmoteSubmerge = 374;           // EMOTE_SUBMERGE

    // creature_text (the rev): Mutanus 3654 has none in stock; the Disciple 3678 keeps 0-11 stock and gets 12-15;
    // Naralex 3679 keeps his stock 0-5.
    enum MutanusTexts : std::uint8_t
    {
        EMOTE_DEVOUR                = 0,    // Mutanus: "%s opens his jaws wide." (raid boss emote)
        SAY_DISCIPLE_FOUR_LORDS     = 0,    // the Disciple, stock (the instance says it at the fourth lord)
        SAY_DISCIPLE_AWAKE          = 10,   // the Disciple, stock (unused in stock): "At last! Naralex awakes ..."
        SAY_DISCIPLE_RITUAL         = 12,   // "Stand close. When he wakes, the nightmare will not go quietly."
        SAY_DISCIPLE_PORTAL         = 13,   // "The way is open! Pull the thorns from him!" (yell)
        SAY_DISCIPLE_SWALLOWED      = 14,   // D9H: "He has taken Naralex! I will hold the way. Finish it!" (yell)
        SAY_DISCIPLE_OUT_OF_TIME    = 15,   // D9H: "I cannot hold it! Out, all of you!" (yell)
        EMOTE_NARALEX_TOSSES        = 0,    // Naralex, stock: "%s tosses fitfully in troubled sleep."
        EMOTE_NARALEX_WRITHES       = 1,    // Naralex, stock: "%s writhes in agony. The Disciple seems to be ..."
        EMOTE_NARALEX_VISION        = 2,    // Naralex, stock: "%s dreams up a horrendous vision. ..."
        SAY_NARALEX_AWAKE           = 3,    // Naralex, stock: "I AM AWAKE, AT LAST!" (yell)
        SAY_NARALEX_PULLED          = 4,    // Naralex, stock: "Ah, to be pulled from the dreaded nightmare! ..."
        SAY_NARALEX_FAREWELL        = 5,    // Naralex, stock: "We must go and gather with the other Disciples. ..."
    };

    // Registry tags (drill row 9's block 720-729; G1-B's provisional names re-aligned to these).
    enum MutanusTags : std::uint32_t
    {
        TAG_KEEP_AWAY       = 720,  // MU4 heroic: a tank-only, no-damage 20 yd circle on each pile unit (awake)
        TAG_KEEP_AWAY_DRILL = 721,  // drill only: the stand-in inside a keep-away circle (Devour's reach)
        TAG_PORTAL          = 722,  // MU1 the portal's bot Soak (the kit's DreamPortal)
        TAG_THORN           = 723,  // MU2 a thorn's Use job (the bots' held 1 s Soak, dream only)
        TAG_THUNDERCRACK    = 724,  // MU5 a RunOut from him (awake; both worlds while swallowed)
        TAG_TERRIFY         = 725,  // MU6 a Gaze on him (awake; both worlds while swallowed)
        TAG_LUNGE           = 726,  // MU3 the dream lunge's cone (dream only)
        TAG_DEVOUR          = 727,  // MU4 heroic: Devour's 20 yd reach, a Decoy ring (humans see it; bots never)
    };

    struct DrillTag
    {
        std::uint32_t tag;
        char const* name;
        bool live;                  // a live fight posts it (rule 29); false: the drill only
    };

    inline std::array<DrillTag, 8> constexpr kDrillTags{ {
        { TAG_KEEP_AWAY, "keep-away", true }, { TAG_KEEP_AWAY_DRILL, "keep-away-stand-in", false },
        { TAG_PORTAL, "portal", true }, { TAG_THORN, "thorn", true }, { TAG_THUNDERCRACK, "thundercrack", true },
        { TAG_TERRIFY, "terrify", true }, { TAG_LUNGE, "lunge", true }, { TAG_DEVOUR, "devour", true },
    } };

    // Actions between the scene's units and the fight (CreatureAI::DoAction): the Disciple's ritual ends -> Mutanus
    // emerges and engages the chamber; his death -> Naralex wakes; Devour drags an add in -> it stops on its own;
    // `.dbtest wailing mutanus ritual` -> the Disciple starts the scene from Waiting.
    enum SceneActions : std::int32_t
    {
        ACTION_EMERGE           = 0x4D5501,
        ACTION_NARALEX_WAKES    = 0x4D5502,
        ACTION_DEVOURED         = 0x4D5503,
        ACTION_TEST_RITUAL      = 0x4D5504,
    };

    // ----------------------------------------------------------------------------------------------------------------
    // The tiers: normal, heroic and the hard mode (the Build spec's three columns)
    // ----------------------------------------------------------------------------------------------------------------
    enum class Tier : std::uint8_t
    {
        Normal,
        Heroic,
        HardMode,
    };

    constexpr Tier TierOf(bool heroic, bool hardMode)
    {
        return hardMode && heroic ? Tier::HardMode : (heroic ? Tier::Heroic : Tier::Normal);
    }

    template <class T>
    struct NHM
    {
        T normal;
        T heroic;
        T hardMode;

        constexpr T operator()(Tier t) const
        {
            return t == Tier::HardMode ? hardMode : (t == Tier::Heroic ? heroic : normal);
        }
    };

    inline char const* TierName(Tier t)
    {
        return t == Tier::HardMode ? "hardmode" : (t == Tier::Heroic ? "heroic" : "normal");
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Tuning (the Build spec, S:1751-1776; handoff section 3.6; s7 #5 A)
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        // Health: normal 38,000 (S0's binding, x2.0), heroic 500,000 (H's override), the hard mode 800,000 (here).
        std::uint32_t constexpr kHardModeHealth = WailingCavernsRework::Health::kWakeAll;
        NHM<std::uint32_t> constexpr kEctoplasmHealth{ WailingCavernsRework::Health::kNightmareEctoplasm.normal,
            WailingCavernsRework::Health::kNightmareEctoplasm.heroic, WailingCavernsRework::Health::kWakeAllEctoplasm };
        NHM<std::uint32_t> constexpr kThornHealth{ 0, 5000, 6000 };     // the waking thorn (heroic only)
        std::uint32_t constexpr kAddLevelHeroic = 60;

        // MU1 Naralex's Nightmare: a 2 s bar, the portal at 15 s and every 30 s (the plan's numbers, S:1762).
        std::uint32_t constexpr kNightmareCastMs = 2000;
        NHM<std::uint32_t> constexpr kThornsBase{ 3, 6, 6 };
        std::uint32_t constexpr kThornsCeiling = 24;        // rule 48: a technical ceiling (logged), not a cap
        std::uint32_t constexpr kEctoplasmsPerCast = 1;

        // MU2 the thorns: a 1 s use; the dreamers' held Soak matches it.
        std::uint32_t constexpr kThornUseMs = 1000;
        std::uint32_t constexpr kThornMarkerMs = 2000;
        float constexpr kThornUseRangeYd = 5.f;
        float constexpr kThornSoakYd = 1.5f;                // the bots' Soak round a thorn (no two overlap)
        float constexpr kThornSpacingYd = 3.2f;             // > 2 x the Soak: a bot never counts two thorns at once
        float constexpr kThornRingMinYd = 4.f;              // round dream Naralex's bed
        std::uint32_t constexpr kUnravelPct = 10;
        std::uint32_t constexpr kUnravelMs = 15000;
        std::uint32_t constexpr kUnravelStackCeiling = 255;
        std::uint32_t constexpr kWakingThornLifeMs = 20000;
        std::uint32_t constexpr kWitherMs = 1500;           // the submerge before the body goes

        // MU3 the lunge (dream only): first 1 s after a dreamer enters, then every 5 / 4 s.
        std::uint32_t constexpr kLungeWindupMs = 2000;
        std::uint32_t constexpr kLungeFirstMs = 1000;
        NHM<std::uint32_t> constexpr kLungeEveryMs{ 5000, 4000, 4000 };
        NHM<float> constexpr kLungePct{ 20.f, 50.f, 60.f };
        float constexpr kLungeAngleDeg = 60.f;
        float constexpr kLungeLengthYd = 12.f;

        // MU4 the ectoplasms, eating, Fed and Devour.
        float constexpr kCrawlSpeedYdS = 1.25f;             // half a creature's 2.5 yd/s walk (designer question 1)
        float constexpr kEatReachYd = 3.5f;                 // his bounding 1.67 + its 0.6 + 1: "reaches him"
        float constexpr kSpillMinYd = 12.f;                 // the spill ring round the bed (uniform floor, rule 82)
        float constexpr kSpillMaxYd = 20.f;
        std::uint32_t constexpr kSpillTries = 48;
        std::uint32_t constexpr kEatHealPct = 5;
        NHM<std::uint32_t> constexpr kFedPct{ 10, 10, 15 };
        NHM<std::uint32_t> constexpr kFedCap{ 5, 255, 255 };    // normal 5; heroic and the hard mode: the client's 255
        std::uint32_t constexpr kDevourCastMs = 2500;
        std::uint32_t constexpr kDevourFirstMs = 25000;     // after the first spill (designer default)
        std::uint32_t constexpr kDevourEveryMs = 20000;
        float constexpr kDevourReachYd = 20.f;
        float constexpr kDevourPullSpeedXY = 20.f;
        float constexpr kDevourPullSpeedZ = 6.f;
        std::uint32_t constexpr kDevourEatPadMs = 400;      // the jump's flight plus this, then eaten
        float constexpr kKeepAwayYd = 20.f;                 // s7 #10 A: tank-only circles on each pile unit
        std::uint32_t constexpr kKeepAwayLive = 12;         // drill row 9: at most a dozen live
        std::uint32_t constexpr kKeepAwayEctoplasmMs = 30000;   // an ectoplasm's circle, renewed while it lives
        std::uint32_t constexpr kKeepAwayTickMs = 1000;
        std::uint32_t constexpr kPilePollMs = 250;

        // MU5 Thundercrack (S:1770): 2 s, first 10 s, every 18 / 15 s.
        std::uint32_t constexpr kCrackWindupMs = 2000;
        std::uint32_t constexpr kCrackFirstMs = 10000;
        NHM<std::uint32_t> constexpr kCrackEveryMs{ 18000, 15000, 15000 };
        NHM<float> constexpr kCrackRadiusYd{ 10.f, 12.f, 12.f };
        NHM<float> constexpr kCrackPct{ 30.f, 60.f, 75.f };

        // MU6 Terrify (S:1771): 2 s, first 20 s, every 25 / 20 s; the fear 2 s.
        std::uint32_t constexpr kTerrifyCastMs = 2000;
        std::uint32_t constexpr kTerrifyFirstMs = 20000;
        NHM<std::uint32_t> constexpr kTerrifyEveryMs{ 25000, 20000, 20000 };
        NHM<float> constexpr kTerrifyPct{ 0.f, 30.f, 40.f };
        std::uint32_t constexpr kFearMs = 2000;
        float constexpr kTerrifyRangeYd = 40.f;             // the whole chamber's fight
        float constexpr kTerrifyArcDeg = 180.f;             // the front half (the Gaze default)

        std::uint32_t constexpr kBarRetryMs = 1000;         // rule 15: a refused bar tries again in a second
        std::uint32_t constexpr kSwallowNightmareMs = 15000;    // after the hard mode's swallow ends
        std::uint32_t constexpr kSwallowDevourMs = 20000;
        float constexpr kFightRangeYd = 80.f;               // a dreamer within this of the bed is his fight's
        float constexpr kFloorProbeYd = 4.f;

        // The awakening's scene (ruling 54, s7 #13 A).
        std::uint32_t constexpr kRitualMs = 10000;          // the Disciple's channel
        std::uint32_t constexpr kStatePollMs = 1000;        // the Disciple's look follows the state
        std::uint32_t constexpr kWipeDespawnMs = 1000;
        std::uint32_t constexpr kNaralexPulledMs = 7000;    // his stock line 4, then 5 (367900's delays)
        std::uint32_t constexpr kNaralexFarewellMs = 14000;
        std::uint32_t constexpr kDiscipleAwakeMs = 3000;    // the Disciple's stock line 10
        std::uint32_t constexpr kNaralexLeaveMs = 17000;    // heroic: Owl Form and gone (367900's 17 s)
        std::uint32_t constexpr kNaralexAwaySec = 7 * 24 * 3600;
    }

    // Rule 81 (bosses at 20): no normal warning under 1.5 s; the ladder (30% at 1.5 s, 40% at 2 s).
    static_assert(Tune::kLungeWindupMs >= WailingCavernsRework::kWarningFloorMs);
    static_assert(Tune::kCrackWindupMs >= WailingCavernsRework::kWarningFloorMs);
    static_assert(Tune::kTerrifyCastMs >= WailingCavernsRework::kWarningFloorMs);
    static_assert(Tune::kLungePct.normal <= 40.f && Tune::kCrackPct.normal <= 40.f && Tune::kTerrifyPct.normal <= 40.f);
    // The hard mode matches or exceeds heroic on every value (s3.7, the hard-mode-at-least-heroic rule).
    static_assert(Tune::kLungePct.hardMode >= Tune::kLungePct.heroic
        && Tune::kCrackPct.hardMode >= Tune::kCrackPct.heroic && Tune::kTerrifyPct.hardMode >= Tune::kTerrifyPct.heroic
        && Tune::kFedPct.hardMode >= Tune::kFedPct.heroic);
    static_assert(Tune::kThornHealth.hardMode >= Tune::kThornHealth.heroic
        && Tune::kEctoplasmHealth.hardMode >= Tune::kEctoplasmHealth.heroic);
    static_assert(Tune::kHardModeHealth >= WailingCavernsRework::Health::kMutanus.heroic);
    // The heroic order against normal (S:1677): places 1 to 2, thorns 3 to 6, lunge faster, Thundercrack faster.
    static_assert(Tune::kThornsBase.heroic > Tune::kThornsBase.normal);
    static_assert(Tune::kLungeEveryMs.heroic < Tune::kLungeEveryMs.normal
        && Tune::kCrackEveryMs.heroic < Tune::kCrackEveryMs.normal);
    // Bots: a thorn's held Soak lasts its use; two neighbouring Soaks never overlap.
    static_assert(Tune::kThornSpacingYd > 2.f * Tune::kThornSoakYd);
    // Devour's reach and the keep-away are one number (s7 #10 A).
    static_assert(Tune::kKeepAwayYd == Tune::kDevourReachYd);

    // ----------------------------------------------------------------------------------------------------------------
    // MU1 / MU2 the thorns of one dream
    // ----------------------------------------------------------------------------------------------------------------
    struct ThornCount
    {
        std::uint32_t count = 0;
        bool ceiling = false;       // the technical ceiling bound (logged)
    };

    // Nothing Wasted (heroic, the hard mode): +1 thorn per thing he has eaten this pull, for every later dream.
    constexpr ThornCount ThornsThisDream(Tier t, std::uint32_t eaten)
    {
        std::uint32_t const base = Tune::kThornsBase(t);
        std::uint64_t const want = std::uint64_t(base) + (t == Tier::Normal ? 0u : eaten);
        if (want > Tune::kThornsCeiling)
            return { Tune::kThornsCeiling, true };
        return { std::uint32_t(want), false };
    }

    // The ring round the bed the thorns lie on: wide enough that neighbours stay kThornSpacingYd apart.
    inline float ThornRingRadius(std::uint32_t n)
    {
        if (n < 2)
            return Tune::kThornRingMinYd;
        float const need = Tune::kThornSpacingYd / (2.f * std::sin(3.14159265f / float(n)));
        return std::max(Tune::kThornRingMinYd, need);
    }

    // Thorn `i` of `n` round `center`, the ring turned by `startRad` (a uniform start: rule 82).
    inline Vec2 ThornSpot(Vec2 center, std::uint32_t i, std::uint32_t n, float startRad)
    {
        float const r = ThornRingRadius(n);
        float const a = startRad + (n ? float(i) * 2.f * 3.14159265f / float(n) : 0.f);
        return { center.x + std::cos(a) * r, center.y + std::sin(a) * r };
    }

    // The stake at a dream's end: one ectoplasm per thorn left.
    constexpr std::uint32_t EctoplasmsForLeft(std::uint32_t total, std::uint32_t pulled)
    {
        return pulled >= total ? 0 : total - pulled;
    }

    // The last thorn pulled ends the dream: every dreamer wakes clean (designer question 2).
    constexpr bool DreamDoneByThorns(std::uint32_t total, std::uint32_t pulled)
    {
        return total > 0 && pulled >= total;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // MU4 the spill, eating and Fed
    // ----------------------------------------------------------------------------------------------------------------

    // A spill candidate in the ring round `center` from two uniform numbers in [0, 1): uniform over the ring's area
    // (rule 82: rejection against the floor keeps it uniform over the valid floor).
    inline Vec2 SpillCandidate(Vec2 center, float u, float v)
    {
        float const r0 = Tune::kSpillMinYd;
        float const r1 = Tune::kSpillMaxYd;
        float const r = std::sqrt(r0 * r0 + std::clamp(u, 0.f, 1.f) * (r1 * r1 - r0 * r0));
        float const a = std::clamp(v, 0.f, 1.f) * 2.f * 3.14159265f;
        return { center.x + std::cos(a) * r, center.y + std::sin(a) * r };
    }

    struct EatResult
    {
        std::uint32_t fedStacks = 0;        // after this one
        bool capped = false;                // Fed was at its cap (the heal still lands)
        std::uint32_t eaten = 0;            // this pull, after this one
        std::uint32_t nextThorns = 0;       // the next dream's thorns
    };

    constexpr EatResult Eat(Tier t, std::uint32_t fedStacks, std::uint32_t eaten)
    {
        EatResult r;
        std::uint32_t const cap = Tune::kFedCap(t);
        r.capped = fedStacks >= cap;
        r.fedStacks = r.capped ? cap : fedStacks + 1;
        r.eaten = eaten + 1;
        r.nextThorns = ThornsThisDream(t, r.eaten).count;
        return r;
    }

    // The keep-away (s7 #10 A, heroic): the kKeepAwayLive pile units nearest him get a circle. `dist` holds each pile
    // unit's distance; returns the indices that get one (nearest first; ties by index).
    inline std::vector<std::size_t> KeepAwayPick(std::vector<float> const& dist)
    {
        std::vector<std::size_t> order(dist.size());
        for (std::size_t i = 0; i < order.size(); ++i)
            order[i] = i;
        std::stable_sort(order.begin(), order.end(), [&dist](std::size_t a, std::size_t b)
        {
            return dist[a] < dist[b];
        });
        if (order.size() > Tune::kKeepAwayLive)
            order.resize(Tune::kKeepAwayLive);
        return order;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The bars: one at a time; when several are due the order is Nightmare, Devour, Thundercrack, Terrify. A delayed
    // bar keeps its cadence from its own start (RB-66).
    // ----------------------------------------------------------------------------------------------------------------
    enum class Bar : std::uint8_t
    {
        None,
        Nightmare,
        Devour,
        Crack,
        Terrify,
    };

    inline char const* BarName(Bar b)
    {
        switch (b)
        {
            case Bar::Nightmare:
                return "nightmare";
            case Bar::Devour:
                return "devour";
            case Bar::Crack:
                return "thundercrack";
            case Bar::Terrify:
                return "terrify";
            default:
                return "none";
        }
    }

    constexpr Bar NextBar(bool nightmareDue, bool devourDue, bool crackDue, bool terrifyDue)
    {
        if (nightmareDue)
            return Bar::Nightmare;
        if (devourDue)
            return Bar::Devour;
        if (crackDue)
            return Bar::Crack;
        if (terrifyDue)
            return Bar::Terrify;
        return Bar::None;
    }

    // The first Nightmare's bar starts this long after the pull, so the portal opens at the plan's first time.
    constexpr std::uint32_t FirstNightmareBarMs(std::uint32_t firstPortalMs)
    {
        return firstPortalMs > Tune::kNightmareCastMs ? firstPortalMs - Tune::kNightmareCastMs : 0;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The hard mode's thresholds (MutanusFight.h): fire once per downward crossing; re-armed above when asked.
    // ----------------------------------------------------------------------------------------------------------------
    struct Threshold
    {
        float pct = 0.f;
        bool fired = false;
    };

    // Returns the thresholds that fire now (highest first) and updates `t`.
    template <class Rearm>
    std::vector<float> StepThresholds(std::vector<Threshold>& t, float pctNow, Rearm&& rearmAbove)
    {
        std::sort(t.begin(), t.end(), [](Threshold const& a, Threshold const& b) { return a.pct > b.pct; });
        std::vector<float> fire;
        for (Threshold& th : t)
        {
            if (th.fired && pctNow > th.pct && rearmAbove(th.pct))
                th.fired = false;
            if (!th.fired && pctNow <= th.pct)
            {
                th.fired = true;
                fire.push_back(th.pct);
            }
        }
        return fire;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The awakening's scene (NaralexAwakening.h): what the Disciple shows and how he looks, by the state.
    // ----------------------------------------------------------------------------------------------------------------
    struct DiscipleLook
    {
        bool gossip = true;             // UNIT_NPC_FLAG_GOSSIP on him
        bool attackable = true;         // false: UNIT_FLAG_NON_ATTACKABLE (the ritual and the fight: never lost)
        bool touch = true;              // false: Idle and Flying belong to the instance (no flag change at all)
    };

    constexpr DiscipleLook DiscipleLookFor(std::uint32_t state)
    {
        using namespace WailingCavernsRework;
        if (state == AWAKE_IDLE || state == AWAKE_FLYING)
            return { true, true, false };
        if (state == AWAKE_RITUAL || state == AWAKE_FIGHT)
            return { false, false, true };
        return { true, true, true };
    }

    // The options the Waiting menu shows this player (option 0 "Wake him.", option 1 "Wake him all at once.").
    struct WakeOptions
    {
        bool plain = false;
        bool all = false;
    };

    constexpr WakeOptions WakeOptionsFor(bool plainOffered, bool hardModeOffered, bool bot)
    {
        return { plainOffered, hardModeOffered && !bot };   // rule 34: a bot never sees option 1
    }
}

#endif
