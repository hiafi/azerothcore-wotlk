/*
 * mod-dungeon-bosses, Wailing Caverns D1: Lady Anacondra (3671), the pure rules (no engine headers; host-tested by
 * tests/wailing_caverns_anacondra_test.cpp). The fight is boss_lady_anacondra_rework.cpp; the data (spells, the two
 * helpers, texts) apps/dbc-tools source/npcs/wailing_caverns/lady_anacondra.py and the rev
 * data/sql/updates/pending_db_world/rev_lady_anacondra_wailing_caverns.sql.
 *
 * Spec: docs/dungeons/wailing-caverns-rework.md "## Lady Anacondra" (Build spec), "## The Shared Dream"; handoff
 * section 3.5 D1 digest, rules 76-84, the kick table (Healing Touch kickable, Druid's Slumber never), section 3.6
 * (health, reference rows), 3.8 (her cavern), 3.9 row 2; s7 #21 A (floor-validated picks), #22 A (Overgrowth 1 yd per
 * 15 s), #25 A, #28 A, #29 A (Lightning Bolt 8% / 16% of the tank row), #30 (j) (her kneel).
 *
 *   AN1 Sow             a 5 yd marker, 2 s; N from 5 s every 10 s alternating a random awake player's feet (the tank
 *                       included) and her own; H from 10 s every 20 s at her own feet only. 20% / 50% + Weakened,
 *                       then a Bramble Patch and a Thorn Volley.
 *   AN2 Bramble Patch   a persistent 5 yd zone: 5% / 20% a second and a 50% slow. N: in both worlds, at most 12 (the
 *                       oldest withers). H: Overgrowth, 1 yd per 15 s (s7 #22 A), no cap; the awake zone at its radius,
 *                       the dream's 5 yd wider (rule 78: two registrations).
 *   AN3 Thorn Volley    every landing: 5% / 8% to every player of the fight in either world, dreamers too (U5 B;
 *                       unavoidable).
 *   AN4 Thorns          while she stands in a patch: a thorn wreath (melee attackers take 3% / 6%) and her Lightning
 *                       Bolt hits 50% / 100% harder.
 *   AN5 Lightning Bolt  a 3 s Nature bar at her victim (not kickable, s7 #28 A), 8% / 16% of the tank row.
 *   AN6 Healing Touch   a 2.5 s kickable bar (the reward, s7 #28 A), from 12 s every 20 s: heals 5% / 10%; H also grows
 *                       every patch 2 yd.
 *   AN7 Seeds           Druid's Slumber (2.5 s, never kickable, rule 83) opens the Dream Portal (N 1 place from 20 s, H
 *                       2 from 15 s, every 30 s). A dreamer sees N 3 / H 6 seeds (N 1 / H 2 within 8 yd of her, the
 *                       rest near awake players); walking over a seed stomps it; all stomped wakes them clean. At
 *                       the limit (12 / 10 s) or any other unclean wake the seeds left sprout awake; a place nobody
 *                       took sprouts its whole set at the portal's close. A sprout: 2 / 1.5 s, 5 yd, 20% / 50% +
 *                       Weakened, a patch and a volley.
 */

#ifndef MOD_DUNGEON_BOSSES_WAILING_CAVERNS_ANACONDRA_LOGIC_H
#define MOD_DUNGEON_BOSSES_WAILING_CAVERNS_ANACONDRA_LOGIC_H

#include "DungeonKitDreamLogic.h"
#include "DungeonKitMath.h"
#include "WailingCavernsRework.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace WailingCavernsAnacondra
{
    using DungeonKit::NH;
    using DungeonKit::Vec2;
    using WailingCavernsRework::IdSlice;

    // ----------------------------------------------------------------------------------------------------------------
    // Ids (section 3.3: spells 219470-219519, creatures 301765-301769, GOs 301545-301546)
    // ----------------------------------------------------------------------------------------------------------------
    IdSlice constexpr kSpellSlice = WailingCavernsRework::kSpellsAnacondra;
    IdSlice constexpr kCreatureSlice{ 301765, 301769 };
    IdSlice constexpr kGameObjectSlice{ 301545, 301546 };

    enum AnacondraSpells : std::uint32_t
    {
        SPELL_SOW                   = 219470,   // AN1 the landing (resolve copy, Nature)
        SPELL_BRAMBLE_PATCH         = 219471,   // AN2 a patch's tick (resolve copy, Nature)
        SPELL_BRAMBLE_SLOW          = 219472,   // AN2 the 50% slow rider on every tick that hits
        SPELL_THORN_VOLLEY          = 219473,   // AN3 the volley (resolve copy, Nature)
        SPELL_THORNS_IN_THE_GARDEN  = 219474,   // AN4 her wreath (damage shield, SV 7460; never SV 201)
        SPELL_LIGHTNING_BOLT        = 219475,   // AN5 the 3 s bar (a copy of 9532; InterruptFlags 0)
        SPELL_LIGHTNING_BOLT_HIT    = 219476,   // AN5 its hit (resolve copy, Nature)
        SPELL_HEALING_TOUCH         = 219477,   // AN6 the 2.5 s kickable heal (a copy of 5187, the amount by script)
        SPELL_DRUIDS_SLUMBER        = 219478,   // AN7 the 2.5 s portal bar (Physical, InterruptFlags 0, rule 83)
        SPELL_SPROUT                = 219479,   // AN7 a sprout's landing (resolve copy, Nature)
        SPELL_SEED_STOMP            = 219480,   // look: a seed stomped (SV 12200), on the seed's anchor
        SPELL_SOW_LAND              = 219481,   // look: the roots at a landing (SV 838), on the patch's look
        SPELL_VOLLEY_LOOK           = 219482,   // look: the volley's missiles (SV 6159), on her
    };
    std::uint32_t constexpr kSpellCount = 13;       // 219483-219519 spare

    enum AnacondraCreatures : std::uint32_t
    {
        NPC_DREAM_SEED      = 301765,   // a seed's anchor in the dream (phase 2): the bots' held Soak sits on it
        NPC_BRAMBLE_PATCH   = 301766,   // a patch's ground look: the nature disc CDI 90850 at DiscScale(radius)
    };

    enum AnacondraGameObjects : std::uint32_t
    {
        GO_DREAM_SEED       = 301545,   // the seed in the dream: GODI 6946 Nightmare Vine at size 1.5 (VR, s3.10)
    };

    // Stock data she keeps (creature_template_addon 3671: bytes1 8 kneel, aura 13236): cleared at the pull, restored on
    // the reset (s7 #30 (j) A, VR flag 16, RB-1).
    std::uint32_t constexpr SPELL_NATURE_CHANNELING = 13236;
    std::uint32_t constexpr kStandStateKneel = 8;   // UNIT_STAND_STATE_KNEEL
    std::uint32_t constexpr kStandStateStand = 0;

    // The looks the script sets (_visuals.py): the nature disc for the patches (scale = radius / 4.8).
    std::uint32_t constexpr kDisplayNatureDisc = 90850;     // SHIPPED_NATURE_DISC_DISPLAY
    float constexpr kDiscQuadRadiusYd = 4.8f;               // DISC_QUAD_RADIUS

    constexpr float DiscScale(float radiusYd)
    {
        return radiusYd / kDiscQuadRadiusYd;
    }

    // creature_text 3671 (the stock aggro line is group 0; the rev adds 1-4).
    enum AnacondraTexts : std::uint8_t
    {
        SAY_AGGRO       = 0,    // stock: "None can stand against the Serpent Lords!"
        EMOTE_SLUMBER   = 1,    // "%s tears open a door into the dream. Her seeds are stirring!"
        SAY_SLUMBER     = 2,    // "Come. See what the dreamer sees."
        EMOTE_SPROUT    = 3,    // "The seeds left in the dream take root!"
        SAY_DEATH       = 4,    // "The garden... will outlive you..."
    };

    // Registry tags (drill row 2's block 650-659; row 1's 640-649 belong to G1-A's phased-bot drill).
    enum AnacondraTags : std::uint32_t
    {
        TAG_SOW             = 650,  // AN1 the 5 yd marker (awake only)
        TAG_PATCH           = 651,  // AN2 a patch: both worlds on normal, the awake zone on heroic
        TAG_PATCH_DREAM     = 652,  // AN2 heroic: the dream's zone, 5 yd wider (dream only)
        TAG_VOLLEY          = 653,  // AN3
        TAG_SEED            = 654,  // AN7 a seed's held one-seat Soak (dream only, that dreamer)
        TAG_SPROUT          = 655,  // AN7 a sprout's 5 yd marker (awake only)
        TAG_BOLT            = 656,  // AN5
        TAG_PORTAL          = 657,  // AN7 the portal's bot Soak (the kit's DreamPortal)
    };

    struct DrillTag
    {
        std::uint32_t tag;
        char const* name;
    };
    inline std::array<DrillTag, 8> constexpr kDrillTags{ {
        { TAG_SOW, "sow" }, { TAG_PATCH, "patch" }, { TAG_PATCH_DREAM, "patch-dream" }, { TAG_VOLLEY, "volley" },
        { TAG_SEED, "seed" }, { TAG_SPROUT, "sprout" }, { TAG_BOLT, "bolt" }, { TAG_PORTAL, "portal" },
    } };

    // ----------------------------------------------------------------------------------------------------------------
    // Numbers (Build spec; section 3.6 reference rows 1,300 / 1,290 normal, 4,120 / 4,110 heroic; s7 #29 A guesses)
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        // AN1 Sow
        NH<std::uint32_t> constexpr kSowFirstMs{ 5000, 10000 };
        NH<std::uint32_t> constexpr kSowEveryMs{ 10000, 20000 };
        std::uint32_t constexpr kSowWarnMs = 2000;
        float constexpr kSowRadiusYd = 5.f;
        NH<float> constexpr kSowPct{ 20.f, 50.f };

        // AN2 Bramble Patch
        float constexpr kPatchStartYd = 5.f;
        std::uint32_t constexpr kPatchTickMs = 1000;
        std::uint32_t constexpr kPatchFirstWarnMs = 1000;   // live a second after its landing
        std::uint32_t constexpr kPatchStepWarnMs = 1000;    // each grown zone's hand-over
        NH<float> constexpr kPatchPct{ 5.f, 20.f };
        std::uint32_t constexpr kPatchSlowPct = 50;
        std::uint32_t constexpr kPatchCapNormal = 12;       // the oldest withers
        std::uint32_t constexpr kPatchSafetyHeroic = 60;    // no cap (spec); a ceiling never reached in a 110 s fight
        std::uint32_t constexpr kOvergrowthStepMs = 15000;  // s7 #22 A
        float constexpr kOvergrowthStepYd = 1.f;
        float constexpr kMissedHealGrowYd = 2.f;            // heroic: a Healing Touch that lands
        float constexpr kDreamWiderYd = 5.f;                // heroic: the dream's registration
        float constexpr kPatchCeilingYd = 40.f;             // a radius past the cavern's long axis (logged)
        float constexpr kPatchZBandYd = 4.f;                // her "inside" test (the cavern's floor is one level)

        // AN3 Thorn Volley
        NH<float> constexpr kVolleyPct{ 5.f, 8.f };
        // R-C4 B (user 2026-12-10, CLEAR3): sprouts landing within this window of a sprout volley share it, so a
        // dream's leftover seeds cost one volley, not one each (10-12 at 8% killed groups in run tr-20261210-084431-1)
        std::uint32_t constexpr kSproutVolleyShareMs = 1000;

        // AN4 Thorns in the Garden
        NH<float> constexpr kThornsPct{ 3.f, 6.f };         // of the non-tank row, per melee hit on her
        NH<float> constexpr kBoltWreathedMul{ 1.5f, 2.f };
        std::uint32_t constexpr kThornsPollMs = 500;

        // AN5 Lightning Bolt
        std::uint32_t constexpr kBoltCastMs = 3000;
        std::uint32_t constexpr kBoltFirstMs = 2000;
        std::uint32_t constexpr kBoltEveryMs = 6000;        // from a cast's start: 3 s bar, 3 s melee (designer Q2)
        NH<float> constexpr kBoltPct{ 8.f, 16.f };          // of the tank row (s7 #29 A)

        // AN6 Healing Touch
        std::uint32_t constexpr kHealCastMs = 2500;
        std::uint32_t constexpr kHealFirstMs = 12000;
        std::uint32_t constexpr kHealEveryMs = 20000;
        NH<float> constexpr kHealPct{ 5.f, 10.f };          // of her max health
        std::uint8_t constexpr kHealKickPriority = 1;

        // AN7 Druid's Slumber, the seeds and the sprouts (the portal's places, window, limit and timers are
        // WailingCavernsRework.h kDreamPlans[LORD_ANACONDRA], read through FangLordDream.h DreamPlanFor)
        std::uint32_t constexpr kSlumberCastMs = 2500;
        std::uint32_t constexpr kBarRetryMs = 1000;         // a bar that failed to start (moving, a CC) tries again
        NH<std::uint32_t> constexpr kSeedsPerPlace{ 3, 6 };
        NH<std::uint32_t> constexpr kSeedsNearHer{ 1, 2 };
        float constexpr kSeedNearHerMinYd = 3.f;
        float constexpr kSeedNearHerMaxYd = 8.f;
        float constexpr kSeedNearPlayerMinYd = 2.f;
        float constexpr kSeedNearPlayerMaxYd = 6.f;
        float constexpr kSeedSpacingYd = 4.f;               // seeds of one dreamer apart
        float constexpr kSeedStompYd = 2.f;                 // walking over it: within 2 yd
        float constexpr kSeedZBandYd = 4.f;
        // R-C4 A (user 2026-12-10, CLEAR3): a seed placed within this of its dreamer is a MustMeet Soak (bots stomp
        // it even through a patch); a farther one is not (R-C2 A: the long walks killed dreamers)
        float constexpr kSeedMustMeetYd = 8.f;
        NH<std::uint32_t> constexpr kSproutWarnMs{ 2000, 1500 };
        float constexpr kSproutRadiusYd = 5.f;
        NH<float> constexpr kSproutPct{ 20.f, 50.f };
        std::uint32_t constexpr kSproutLineEveryMs = 3000;  // the "take root" emote at most this often

        // The portal (s7 #21 A): the plan's spot while she stands 10-20 yd from it, else the floor point 15 yd from her
        // nearest the plan's spot (36 bearings).
        float constexpr kPortalFromHerYd = 15.f;
        float constexpr kPortalPlanMinYd = 10.f;
        float constexpr kPortalPlanMaxYd = 20.f;
        std::uint32_t constexpr kPortalBearings = 36;

        // The south-west rim (NM: open drops of 8-20 yd at x -38..-16, y 301..312): no patch center within 3 yd.
        Vec2 constexpr kRimFrom{ -38.f, 312.f };
        Vec2 constexpr kRimTo{ -16.f, 301.f };
        float constexpr kRimMarginYd = 3.f;
        Vec2 constexpr kCavernCenter{ 6.1f, 294.2f };       // NM's largest inscribed circle's center

        std::uint32_t constexpr kLiveHandleCap = 48;
    }

    // Rule 81 (the teaching tier): no normal hit under 1.5 s of warning.
    static_assert(Tune::kSowWarnMs >= WailingCavernsRework::kWarningFloorMs);
    static_assert(Tune::kSproutWarnMs.normal >= WailingCavernsRework::kWarningFloorMs);
    static_assert(Tune::kBoltCastMs >= WailingCavernsRework::kWarningFloorMs);
    static_assert(Tune::kSproutWarnMs.heroic < Tune::kSproutWarnMs.normal);
    // Rule 81's ladder on normal: 20% at 2 s (the ladder allows 40% at 2 s).
    static_assert(Tune::kSowPct.normal <= 40.f && Tune::kSproutPct.normal <= 40.f);
    static_assert(SPELL_VOLLEY_LOOK - SPELL_SOW + 1 == kSpellCount);
    static_assert(kSpellSlice.first == SPELL_SOW && kSpellCount <= kSpellSlice.Size());

    // ----------------------------------------------------------------------------------------------------------------
    // AN1 Sow: where it lands
    // ----------------------------------------------------------------------------------------------------------------
    enum class SowAt : std::uint8_t
    {
        Player,     // a random awake player's feet (the tank included, s7 #30 h A)
        Boss,       // her own feet
    };

    // The `index`th Sow of the pull (0 first): normal alternates a player and her (a player first); heroic: hers only.
    constexpr SowAt SowTargetFor(bool heroic, std::uint32_t index)
    {
        if (heroic)
            return SowAt::Boss;
        return index % 2 == 0 ? SowAt::Player : SowAt::Boss;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // AN2 Bramble Patch: radius, the dream's width and the cap
    // ----------------------------------------------------------------------------------------------------------------

    // A patch's radius now: 5 yd; heroic grows 1 yd per full 15 s since its landing, plus the missed heals' bonus (2 yd
    // each that landed while it stood). No cap but a safety ceiling past the cavern.
    constexpr float PatchRadius(bool heroic, std::uint32_t ageMs, float bonusYd)
    {
        float r = Tune::kPatchStartYd + bonusYd;
        if (heroic)
            r += float(ageMs / Tune::kOvergrowthStepMs) * Tune::kOvergrowthStepYd;
        return r < Tune::kPatchCeilingYd ? r : Tune::kPatchCeilingYd;
    }

    // The dream's registration of a patch (heroic: 5 yd wider; normal: the same zone in both worlds).
    constexpr float DreamRadius(bool heroic, float awakeYd)
    {
        float const r = heroic ? awakeYd + Tune::kDreamWiderYd : awakeYd;
        return r < Tune::kPatchCeilingYd + Tune::kDreamWiderYd ? r : Tune::kPatchCeilingYd + Tune::kDreamWiderYd;
    }

    // How many of the oldest patches wither when one more lands among `live` (normal: the cap of 12; heroic: none but
    // the safety ceiling).
    constexpr std::uint32_t PatchesToWither(std::size_t live, bool heroic)
    {
        std::uint32_t const cap = heroic ? Tune::kPatchSafetyHeroic : Tune::kPatchCapNormal;
        return live + 1 > cap ? std::uint32_t(live + 1 - cap) : 0u;
    }

    struct PatchCircle
    {
        Vec2 center;
        float z = 0.f;
        float radius = 0.f;
    };

    // AN4: she stands in a patch (its awake radius, 2D, within the z band).
    inline bool InAnyPatch(Vec2 p, float z, std::vector<PatchCircle> const& patches)
    {
        for (PatchCircle const& c : patches)
            if (std::fabs(c.z - z) <= Tune::kPatchZBandYd && DungeonKit::Distance(c.center, p) <= c.radius)
                return true;
        return false;
    }

    // The south-west rim rule: a patch center closer than 3 yd to the rim moves to 3 yd from it on her cavern's side
    // (a center past the rim, on the drops' side, comes back across it; a center already 3 yd off stays put).
    inline Vec2 ClampOffRim(Vec2 p)
    {
        float along = 0.f;
        float const d = DungeonKit::SegmentDistance(Tune::kRimFrom, Tune::kRimTo, p, &along);
        if (d >= Tune::kRimMarginYd)
            return p;
        Vec2 const seg{ Tune::kRimTo.x - Tune::kRimFrom.x, Tune::kRimTo.y - Tune::kRimFrom.y };
        float const len = std::hypot(seg.x, seg.y);
        if (len <= 0.f)
            return p;
        Vec2 const foot{ Tune::kRimFrom.x + seg.x * along / len, Tune::kRimFrom.y + seg.y * along / len };
        // the rim's normal, turned to her cavern's side
        Vec2 n{ -seg.y / len, seg.x / len };
        if (n.x * (Tune::kCavernCenter.x - foot.x) + n.y * (Tune::kCavernCenter.y - foot.y) < 0.f)
            n = { -n.x, -n.y };
        Vec2 const off{ p.x - foot.x, p.y - foot.y };
        float const side = off.x * n.x + off.y * n.y;
        float const offLen = std::hypot(off.x, off.y);
        if (side <= 0.01f || offLen < 0.01f)
            return { foot.x + n.x * Tune::kRimMarginYd, foot.y + n.y * Tune::kRimMarginYd };
        // on her side: straight away from the nearest rim point (the nearest point stays the nearest)
        return { foot.x + off.x / offLen * Tune::kRimMarginYd, foot.y + off.y / offLen * Tune::kRimMarginYd };
    }

    inline bool NearRim(Vec2 p)
    {
        return DungeonKit::SegmentDistance(Tune::kRimFrom, Tune::kRimTo, p) < Tune::kRimMarginYd;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // AN4 / AN5 / AN6 numbers
    // ----------------------------------------------------------------------------------------------------------------
    constexpr float BoltPct(bool heroic, bool wreathed)
    {
        return Tune::kBoltPct(heroic) * (wreathed ? Tune::kBoltWreathedMul(heroic) : 1.f);
    }

    // The wreath's damage shield per melee hit: thorns % of the non-tank reference row.
    constexpr std::uint32_t ThornsAmount(bool heroic)
    {
        WailingCavernsRework::ReferenceRow const row = heroic ? WailingCavernsRework::kReferenceHeroic
            : WailingCavernsRework::kReferenceNormal20;
        return std::uint32_t(float(row.nonTank) * Tune::kThornsPct(heroic) / 100.f + 0.5f);
    }

    constexpr std::uint32_t HealAmount(bool heroic, std::uint32_t maxHealth)
    {
        return std::uint32_t(float(maxHealth) * Tune::kHealPct(heroic) / 100.f + 0.5f);
    }

    // Her next bar when she is free: the portal first (a set piece on a timer), then the heal, then the bolt.
    enum class Bar : std::uint8_t
    {
        None,
        Slumber,
        Heal,
        Bolt,
    };

    constexpr Bar NextBar(bool slumberDue, bool healDue, bool boltDue)
    {
        if (slumberDue)
            return Bar::Slumber;
        if (healDue)
            return Bar::Heal;
        if (boltDue)
            return Bar::Bolt;
        return Bar::None;
    }

    inline char const* BarName(Bar bar)
    {
        switch (bar)
        {
            case Bar::Slumber:
                return "slumber";
            case Bar::Heal:
                return "heal";
            case Bar::Bolt:
                return "bolt";
            default:
                return "none";
        }
    }

    // F-1c (R-1-N M1, R-1-S M1): a bar that ended without OnSpellCast or OnSpellFailed. The engine fails a cast on
    // completion (CheckCast: the target dreaming, dead, out of line of sight or range) and calls neither hook, so the
    // bar state would gate every later bar and the melee for good. Checked every tick before the gate.
    constexpr bool BarLost(Bar bar, bool castRunning)
    {
        return bar != Bar::None && !castRunning;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // AN7 the seeds and the sprouts
    // ----------------------------------------------------------------------------------------------------------------

    // One dreamer's seeds: N 3 (1 near her), H 6 (2 near her); the rest near awake players.
    struct SeedLayout
    {
        std::uint32_t nearHer = 0;
        std::uint32_t nearPlayers = 0;

        constexpr std::uint32_t Total() const { return nearHer + nearPlayers; }
    };

    constexpr SeedLayout SeedLayoutFor(bool heroic)
    {
        return { Tune::kSeedsNearHer(heroic), Tune::kSeedsPerPlace(heroic) - Tune::kSeedsNearHer(heroic) };
    }

    // R1-Q2 B (HANDOFF s10, R-1 batch): heroic, her near-her seeds avoid only a patch's awake radius, so they may sit
    // in its dream-only rim (her heroic Sow lands at her feet and the dream draws every patch 5 yd wider: avoiding the
    // dream radius left them rarely a clear spot). Every other seed (the near-player ones, the near-her fallback, every
    // normal seed: there the two radii are equal) avoids the dream's radius.
    constexpr float SeedAvoidRadius(bool heroic, bool nearHer, float awakeYd)
    {
        return heroic && nearHer ? awakeYd : DreamRadius(heroic, awakeYd);
    }

    // CP-11 (CLEAR1-DIAG-ANACONDRA): an empty portal's sprout keeps this far from every live seed, so its dream patch
    // (the sprout's radius, dream-wide) never covers a seed's stomp circle.
    constexpr float SproutKeepOffSeedYd(bool heroic)
    {
        return DreamRadius(heroic, Tune::kSproutRadiusYd) + Tune::kSeedStompYd;
    }

    // The portal shut with `taken` of its `places` used: every place nobody took sprouts its whole set ("whether or not
    // anyone takes it"; normal: all 3 when nobody went in).
    constexpr std::uint32_t UntakenSprouts(bool heroic, std::uint32_t places, std::uint32_t taken)
    {
        return places > taken ? (places - taken) * Tune::kSeedsPerPlace(heroic) : 0u;
    }

    // A dreamer woke: do the seeds still standing sprout? The job never leaves any; the timer, a death, a logout or a
    // lost aura (the job not done) sprout them; the end of the fight (evade, reset, her death, a wipe) and a wake-all
    // only clear them.
    constexpr bool SproutsOnWake(DungeonKit::DreamWake why)
    {
        switch (why)
        {
            case DungeonKit::DreamWake::Timer:
            case DungeonKit::DreamWake::Died:
            case DungeonKit::DreamWake::Left:
            case DungeonKit::DreamWake::Lost:
            case DungeonKit::DreamWake::Script:
                return true;
            default:
                return false;
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The portal spot (s7 #21 A, the digest): the plan's spot (15.3, 282.2), bearing 270 and 15 yd from her spawn,
    // while she stands 10-20 yd from it; else the 36 points 15 yd round her, the nearest to the plan's spot first.
    // ----------------------------------------------------------------------------------------------------------------
    constexpr bool PlanSpotFits(float herToPlanYd)
    {
        return herToPlanYd >= Tune::kPortalPlanMinYd && herToPlanYd <= Tune::kPortalPlanMaxYd;
    }

    inline std::vector<Vec2> PortalRing(Vec2 her, Vec2 plan)
    {
        std::vector<Vec2> out;
        out.reserve(Tune::kPortalBearings);
        for (std::uint32_t i = 0; i < Tune::kPortalBearings; ++i)
        {
            float const a = float(i) * DungeonKit::kTwoPi / float(Tune::kPortalBearings);
            out.push_back({ her.x + std::cos(a) * Tune::kPortalFromHerYd,
                her.y + std::sin(a) * Tune::kPortalFromHerYd });
        }
        std::stable_sort(out.begin(), out.end(), [plan](Vec2 a, Vec2 b)
        {
            return DungeonKit::Distance(a, plan) < DungeonKit::Distance(b, plan);
        });
        return out;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Rule 18 numbers (the report's table): the heroic seed route and the window checks
    // ----------------------------------------------------------------------------------------------------------------
    float constexpr kBotRunYdPerSec = 7.f;                  // a bot's run speed (7 yd/s, NM "The drop")
    float constexpr kHeroicSeedRouteYd = 40.f;              // the spec's route (6 seeds in 10 s)

    constexpr float SeedRouteSeconds(float routeYd)
    {
        return routeYd / kBotRunYdPerSec;
    }

    static_assert(SeedRouteSeconds(kHeroicSeedRouteYd) < 10.f);

    // ----------------------------------------------------------------------------------------------------------------
    // The hard mode's echo (MutanusFight.h, D9H layer 1 at 80%): Anacondra's garden, 3 seeds sprout under players,
    // 5 yd, 2 s, 50% plus Weakened (S:1687). D9H registers its own zones from this; the spell is this slice's sprout
    // hit.
    // ----------------------------------------------------------------------------------------------------------------
    struct GardenEcho
    {
        std::uint32_t count;
        float radiusYd;
        std::uint32_t warnMs;
        float pct;
        bool weakened;
        std::uint32_t spellId;
        std::uint32_t tag;
    };
    GardenEcho constexpr kGardenEcho{ 3, Tune::kSproutRadiusYd, 2000, 50.f, true, SPELL_SPROUT, TAG_SPROUT };
}

#endif
