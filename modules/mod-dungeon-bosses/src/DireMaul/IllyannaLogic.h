/*
 * mod-dungeon-bosses, Dire Maul D6: Illyanna Ravenoak (11488) with Ferra (14308), pure half (no engine headers;
 * tests/dire_maul_illyanna_test.cpp). Build spec docs/dungeons/dire-maul-2-west.md "Illyanna Ravenoak" (IR1-IR11,
 * Build spec 370-431), hub rulings 40-43, 113-114, 130; handoff section 3.5 D6 digest, 3.6 (numbers), 3.8 (NAVMESH West
 * 2), 3.9 row 6 (G1-W's tags 520-524), section 7 #12 (her patrol and Ferra's follower row removed), #31 (a) (the
 * Unleashed charge 50% / 70%), #33 (c, d) (Ferra fights as her half; the bond as the spec says) and section 10.
 *
 * What lives here: her spell ids (inside DireMaulRework::kSpellsIllyanna; apps/dbc-tools
 * source/npcs/dire_maul/illyanna_ravenoak.py declares the same ids), her stalker, the three trap objects, the text
 * groups of both, the drill tags she registers with, every percent and timer (`namespace Tune`, rule 24), the gallery
 * (the leash polygon: the west end hall and the corridor, its three statue holes), the trap rules (IR1-IR4: kinds,
 * cadence, the cap, the throw at her feet, a valid trap spot), the lane geometry (IR5, IR10: the end 5 yd past the mark
 * clipped at the wall, Ferra's leap back, the traps her path crosses, IR6), the Explosive Trap's push (IR4), Grief's
 * rising Multi-Shot (IR9), the bond (IR9-IR11: who went down, the heroic 18 s window and the raise), the heroic
 * balance switch (bots), the beat clock (rule 11, RB-17) and the spec's numbers (rule 18).
 *
 * Frame: WoW's map axes (+x north, +y west); NAVMESH West 2 ("west_illy.out", 2026-12-07).
 */

#ifndef MOD_DUNGEON_BOSSES_DIRE_MAUL_ILLYANNA_LOGIC_H
#define MOD_DUNGEON_BOSSES_DIRE_MAUL_ILLYANNA_LOGIC_H

#include "DireMaulRework.h"
#include "DungeonKitArena.h"
#include "DungeonKitLogic.h"
#include "DungeonKitMath.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <vector>

namespace DireMaulIllyanna
{
    using DireMaulRework::kSpellsIllyanna;
    using DireMaulRework::Point3;
    using DungeonKit::Arena;
    using DungeonKit::ArenaRegion;
    using DungeonKit::NH;
    using DungeonKit::Vec2;

    // ----------------------------------------------------------------------------------------------------------------
    // Spells (217660-217681; illyanna_ravenoak.py). 217682-217719 spare.
    // ----------------------------------------------------------------------------------------------------------------
    enum IllyannaSpells : std::uint32_t
    {
        SPELL_THROW_TRAP        = kSpellsIllyanna.first + 0,    // IR1 the throw's pose (SV 3302), visual only
        SPELL_IMMOLATION_HIT    = kSpellsIllyanna.first + 1,    // IR2 the 5 yd burst (resolve copy, Fire)
        SPELL_IMMOLATION_DOT    = kSpellsIllyanna.first + 2,    // IR2 the burn: 5% / 8% a 3 s tick, 15 s (Magic)
        SPELL_FREEZING_HIT      = kSpellsIllyanna.first + 3,    // IR3 the 5 yd burst (resolve copy, Frost)
        SPELL_FREEZE            = kSpellsIllyanna.first + 4,    // IR3 the 2 s freeze (a stun, SV 4499)
        SPELL_FREEZE_SLOW       = kSpellsIllyanna.first + 5,    // IR3 the 50% slow (8 s: the freeze, then 6 s)
        SPELL_EXPLOSIVE_HIT     = kSpellsIllyanna.first + 6,    // IR4 heroic: the 8 yd burst (resolve copy, Fire)
        SPELL_EXPLOSION_LOOK    = kSpellsIllyanna.first + 7,    // IR4 the blast on the stalker (SV 1463)
        SPELL_CONCUSSIVE        = kSpellsIllyanna.first + 8,    // IR5 the mark: 50% slow 4 s (Magic, SV 94010)
        SPELL_SIC_EM_HIT        = kSpellsIllyanna.first + 9,    // IR5 the lane's hit (resolve copy, Physical)
        SPELL_KNOCKDOWN         = kSpellsIllyanna.first + 10,   // IR5 / IR10 the 1 s knockdown in a lane
        SPELL_CHARGE_LOOK       = kSpellsIllyanna.first + 11,   // IR5 / IR10 Ferra's charge (SV 867)
        SPELL_VOLLEY            = kSpellsIllyanna.first + 12,   // IR7 the 2 s bar (Arcane, not kickable)
        SPELL_VOLLEY_HIT        = kSpellsIllyanna.first + 13,   // IR7 a second of the rain (resolve copy, Arcane)
        SPELL_VOLLEY_LOOK       = kSpellsIllyanna.first + 14,   // IR7 the arrows, her to the stalker (SV 10384)
        SPELL_MULTI_SHOT_HIT    = kSpellsIllyanna.first + 15,   // IR8 / IR9 a Multi-Shot arrow (resolve copy, SV 567)
        SPELL_GRIEF             = kSpellsIllyanna.first + 16,   // IR9 her rage (a look, SV 7278)
        SPELL_UNLEASHED         = kSpellsIllyanna.first + 17,   // IR10 Ferra: + damage done, + attack speed (script)
        SPELL_RAISE_LOOK        = kSpellsIllyanna.first + 18,   // IR11 heroic: the raise (SV 344)
        SPELL_FERRA_FROZEN      = kSpellsIllyanna.first + 19,   // IR6 a Freezing Trap holds Ferra 4 s (a look)
        SPELL_FERRA_BURN        = kSpellsIllyanna.first + 20,   // IR6 an Immolation Trap burns Ferra (a look)
        SPELL_UNLEASHED_HIT     = kSpellsIllyanna.first + 21,   // IR10 the Unleashed charge's hit (resolve copy)
    };
    std::uint32_t constexpr kSpellsUsed = 22;

    // Stock spells kept as they are (Build spec "Shoot, Multi-Shot, Maul: Keep"; the stock rows are cast unchanged).
    std::uint32_t constexpr SPELL_SHOOT = 16100;    // her steady pressure on her target, 5 to 30 yd
    std::uint32_t constexpr SPELL_MAUL = 17156;     // Ferra's tank hit

    // ----------------------------------------------------------------------------------------------------------------
    // Creatures and objects (handoff section 3.3: creatures 301665-301669 and GOs 301503-301505 are D6's).
    // ----------------------------------------------------------------------------------------------------------------
    enum IllyannaCreatures : std::uint32_t
    {
        NPC_GALLERY_STALKER     = 301665,   // a kit helper: the Explosive Trap's blast and the Volley's rain land on it
    };

    enum IllyannaObjects : std::uint32_t
    {
        GO_TRAP_IMMOLATION      = DireMaulRework::GO_ILLYANNA_TRAP_FIRST + 0,     // 301503, GODI 3074
        GO_TRAP_FREEZING        = DireMaulRework::GO_ILLYANNA_TRAP_FIRST + 1,     // 301504, GODI 3073
        GO_TRAP_EXPLOSIVE       = DireMaulRework::GO_ILLYANNA_TRAP_FIRST + 2,     // 301505, GODI 7121
    };

    // The DB guids (stock spawns, kept in place: section 7 #12 removes only her path and Ferra's follower row).
    std::uint32_t constexpr kSpawnIllyanna = 248034;
    std::uint32_t constexpr kSpawnFerra = 248036;

    // ----------------------------------------------------------------------------------------------------------------
    // Texts (creature_text 11488 and 14308, all new; the spec's lines, hub ruling 130)
    // ----------------------------------------------------------------------------------------------------------------
    enum IllyannaTexts : std::uint8_t
    {
        YELL_AGGRO          = 0,    // "Poachers in the Prince's gardens. Ferra, to me!"
        YELL_SIC_EM         = 1,    // "Ferra, that one!" (IR5)
        YELL_GRIEF          = 2,    // "Ferra! No... you will all burn for her!" (IR9)
        YELL_RAISE          = 3,    // "Up, old friend. We are not finished." (IR11, heroic)
        YELL_DEATH          = 4,    // "The gardens... are yours..."
    };
    std::uint8_t constexpr kIllyannaTextGroups = 5;

    enum FerraTexts : std::uint8_t
    {
        EMOTE_TRAPPED       = 0,    // "%s howls as the trap closes on her." (IR6)
        EMOTE_UNLEASHED     = 1,    // "%s roars over her fallen mistress." (IR10)
    };
    std::uint8_t constexpr kFerraTextGroups = 2;

    // The drill tags of G1-W's `dire-maul-west-shapes` row 6 block (mod-boss-mechanics src/MechanicDrill.h kDmwTag*,
    // STAGE-G1-W-REPORT.md: West 510-549, Illyanna 520-527). 525-527 are D6's live-only tags.
    std::uint32_t constexpr kTagTrap = 520;         // kDmwTagTrap: a trap's 3 yd trigger (persistent until sprung)
    std::uint32_t constexpr kTagSicEm = 521;        // kDmwTagSicEm: Ferra's 4 yd lane to the marked spot, 5 yd past
    std::uint32_t constexpr kTagVolley = 522;       // kDmwTagVolley: the 8 yd rain, 6 s
    std::uint32_t constexpr kTagCharge = 523;       // kDmwTagCharge: Unleashed Ferra's charge lane
    std::uint32_t constexpr kTagTrapBurst = 524;    // kDmwTagTrapBurst: a trap's burst ring (5 yd, Explosive 8 yd)
    std::uint32_t constexpr kTagHit = 525;          // live only: her script-picked hits (Multi-Shot, Grief's barrage)

    // ----------------------------------------------------------------------------------------------------------------
    // The gallery (NAVMESH West 2): the corridor x -60..80 is 56 wide (y 523.2..578.8); the west end hall
    // (x -117.2..-60) is 130 wide (y 448.2..578.8). She stands in the west end hall. Every edge is a wall (gap 14
    // closed) except the openings at y 448 (the leash line here) and the corridor's east end at x 80 (the east hall,
    // left out). Floor z 28.6 (the band 24..33). Statue holes of 44 to 47 sq yd: three inside the polygon.
    // ----------------------------------------------------------------------------------------------------------------
    inline Point3 constexpr kSpawn{ -84.3469f, 543.958f, 28.6151f, 0.838618f };     // [DB] 248034
    inline Point3 constexpr kFerraSpawn{ -87.3427f, 543.798f, 28.6151f, 0.838618f };  // [DB] 248036
    float constexpr kFloorZ = 28.62f;
    float constexpr kZMin = 24.f;
    float constexpr kZMax = 33.f;

    inline std::array<Vec2, 6> constexpr kGallery{ {
        { -117.2f, 448.2f }, { -60.f, 448.2f }, { -60.f, 523.2f }, { 80.f, 523.2f }, { 80.f, 578.8f },
        { -117.2f, 578.8f } } };

    // The bots' bounds: the gallery kept 2 yd off every edge.
    inline std::array<Vec2, 6> constexpr kGalleryBots{ {
        { -115.2f, 450.2f }, { -62.f, 450.2f }, { -62.f, 525.2f }, { 78.f, 525.2f }, { 78.f, 576.8f },
        { -115.2f, 576.8f } } };

    // The statue holes inside the polygon (centers; 44 to 47 sq yd, a radius of about 3.8 yd).
    inline std::array<Vec2, 3> constexpr kHoles{ { { -113.8f, 453.3f }, { -61.4f, 572.5f }, { 13.2f, 572.1f } } };
    float constexpr kHoleYd = 4.f;

    inline Arena GalleryArena()
    {
        return Arena(ArenaRegion::Polygon(std::vector<Vec2>(kGallery.begin(), kGallery.end()), kZMin, kZMax));
    }

    inline Arena GalleryBotArena()
    {
        return Arena(ArenaRegion::Polygon(std::vector<Vec2>(kGalleryBots.begin(), kGalleryBots.end()), kZMin,
            kZMax));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Tuning (rule 24: every percent a constexpr, every timer named, warnings checked against the 1.5 s floor)
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        // Health (section 3.6; HealthModifier in illyanna_ravenoak.py, heroic WP-H's)
        inline constexpr NH<std::uint32_t> kHealth{ 100000, 180000 };
        inline constexpr NH<std::uint32_t> kFerraHealth{ 110000, 190000 };

        // IR1 the traps
        std::uint32_t constexpr kTrapFirstMs = 6000;
        inline constexpr NH<std::uint32_t> kTrapEveryMs{ 8000, 6000 };
        std::uint32_t constexpr kGriefTrapDivisor = 2;          // IR9: twice as fast
        std::uint32_t constexpr kTrapArmMs = 2000;              // the throw, then 2 s to arm
        std::uint32_t constexpr kTrapGraceMs = 250;             // armed: this long inside the trigger springs it
        float constexpr kTrapTriggerYd = 3.f;
        float constexpr kTrapThrowMinYd = 2.f;                  // [unset] never right under the player
        float constexpr kTrapThrowMaxYd = 8.f;                  // "within 8 yd of a random player"
        float constexpr kTrapSpacingYd = 4.f;                   // [unset] two traps' centers at least this far apart
        std::uint32_t constexpr kTrapSpotTries = 16;
        std::uint32_t constexpr kTrapCapNormal = 8;             // the oldest goes when a ninth lands
        std::uint32_t constexpr kTrapCeilingHeroic = 48;        // rule 48: technical (the registry's 256), logged
        std::uint32_t constexpr kFeetEvery = 3;                 // every third throw at her feet...
        float constexpr kMeleeYd = 5.f;                         // ...while a player stands within this of her
        float constexpr kFeetYd = 2.f;                          // at her feet: within this of her
        std::uint32_t constexpr kTrapObjectLifeSec = 900;       // the object's safety net (removed with its trap)

        // IR2 Immolation Trap
        float constexpr kImmolationBlastYd = 5.f;
        inline constexpr NH<float> kImmolationPct{ 50.f, 70.f };
        inline constexpr NH<float> kImmolationDotPct{ 5.f, 8.f };   // a 3 s tick, 15 s (Magic)
        std::uint32_t constexpr kImmolationDotTickMs = 3000;
        std::uint32_t constexpr kImmolationDotMs = 15000;

        // IR3 Freezing Trap
        float constexpr kFreezingBlastYd = 5.f;
        inline constexpr NH<float> kFreezingPct{ 30.f, 50.f };
        std::uint32_t constexpr kFreezeMs = 2000;
        std::uint32_t constexpr kFreezeSlowPct = 50;
        std::uint32_t constexpr kFreezeSlowAfterMs = 6000;          // the slow after the freeze
        std::uint32_t constexpr kFreezeSlowAuraMs = kFreezeMs + kFreezeSlowAfterMs;     // both from the same moment

        // IR4 Explosive Trap (heroic)
        float constexpr kExplosiveBlastYd = 8.f;
        inline constexpr NH<float> kExplosivePct{ 70.f, 70.f };     // heroic only (the normal value is never used)
        float constexpr kExplosivePushYd = 12.f;
        float constexpr kPushSpeedXY = 20.f;
        float constexpr kPushSpeedZ = 7.f;

        // Rule 67 (K21): a stun never lands in the burst's tick; the freeze and the knockdown come this much later.
        std::uint32_t constexpr kControlDelayMs = 300;

        // IR5 Sic 'Em
        std::uint32_t constexpr kSicEmFirstMs = 12000;
        std::uint32_t constexpr kSicEmEveryMs = 16000;
        std::uint32_t constexpr kSicEmLaneMs = 2500;            // Ferra leaves the tank; 2.5 s later she charges
        float constexpr kLaneWidthYd = 4.f;
        float constexpr kLaneOverrunYd = 5.f;                   // 5 yd past the marked spot
        float constexpr kLaneWallInsetYd = 1.f;                 // a lane clipped at the wall stops this short of it
        inline constexpr NH<float> kSicEmPct{ 60.f, 90.f };
        std::uint32_t constexpr kKnockdownMs = 1000;
        std::uint32_t constexpr kMarkSlowPct = 50;
        std::uint32_t constexpr kMarkMs = 4000;
        float constexpr kLeapBackYd = 15.f;                     // the tank marked: Ferra leaps back first
        float constexpr kLeapSpeedXY = 22.f;
        float constexpr kLeapSpeedZ = 8.f;
        std::uint32_t constexpr kLeapMs = 1000;                 // the leap's flight before the lane is drawn from it
        float constexpr kChargeSpeed = 35.f;                    // yd/s
        float constexpr kLandClearYd = 1.5f;                    // a landing this far inside the floor and off a hole

        // IR6 Spring It on the Bear
        float constexpr kSpringYd = kTrapTriggerYd;             // her path within the trigger springs it
        float constexpr kSpringBurnPct = 4.f;                   // Immolation and Explosive: 4% of her health
        std::uint32_t constexpr kSpringHoldMs = 4000;           // Freezing: held 4 s

        // IR7 Volley
        std::uint32_t constexpr kVolleyFirstMs = 15000;
        std::uint32_t constexpr kVolleyEveryMs = 20000;
        std::uint32_t constexpr kVolleyCastMs = 2000;
        float constexpr kVolleyYd = 8.f;
        std::uint32_t constexpr kVolleyMs = 6000;
        std::uint32_t constexpr kVolleyTickMs = 1000;
        inline constexpr NH<float> kVolleyPct{ 20.f, 30.f };

        // IR8 Shoot, Multi-Shot, Maul
        std::uint32_t constexpr kShootEveryMs = 2000;
        float constexpr kShootMinYd = 5.f;
        float constexpr kShootMaxYd = 30.f;
        std::uint32_t constexpr kMultiFirstMs = 4000;
        std::uint32_t constexpr kMultiEveryMs = 8000;
        std::uint32_t constexpr kMultiTargets = 3;              // her target and 2 more
        inline constexpr NH<float> kMultiPct{ 15.f, 20.f };
        std::uint32_t constexpr kMaulFirstMs = 4000;
        std::uint32_t constexpr kMaulMinMs = 6000;
        std::uint32_t constexpr kMaulMaxMs = 9000;

        // IR9 Grief (Ferra down): traps twice as fast, Multi-Shot on everyone every 3 s, 10% / 15% harder each time
        std::uint32_t constexpr kGriefMultiEveryMs = 3000;
        inline constexpr NH<float> kGriefStepPct{ 10.f, 15.f };     // of the base Multi-Shot, a shot
        float constexpr kGriefCeilingPct = 1000.f;                  // rule 48: technical, logged

        // IR10 Unleashed (Illyanna down): no new traps; Ferra hits harder and faster and charges every 8 s
        inline constexpr NH<std::int32_t> kUnleashedDamagePct{ 50, 75 };
        std::int32_t constexpr kUnleashedHastePct = 30;         // [unset] "attacks faster": +30% attack speed
        std::uint32_t constexpr kUnleashedFirstMs = 4000;       // [unset] the first charge after the fall
        std::uint32_t constexpr kUnleashedEveryMs = 8000;
        std::uint32_t constexpr kUnleashedLaneMs = 1500;
        inline constexpr NH<float> kUnleashedPct{ 50.f, 70.f };    // section 7 #31 (a)

        // IR11 Die Together (heroic). R1 B (was 15 s): the bots' leveling leaves the second half at most 15% (Ferra
        // 28,500) when the first falls; bots (half of 4,625 x 0.8) deal 33,300 in 18 s, about 17% to spare.
        std::uint32_t constexpr kWindowMs = 18000;
        float constexpr kRaisePct = 50.f;
        std::uint8_t constexpr kHeldBodyHolds = 200;            // rule 48: the raises' technical ceiling (no cap)

        // The bots' kill order (boss data): Ferra first; heroic below 35% the two leveled and evened (F42)
        std::int8_t constexpr kFerraPriority = 1;
        float constexpr kBalanceBelowPct = 35.f;
        float constexpr kBalanceLevelPct = 10.f;
        float constexpr kBalanceEvenPct = 5.f;
        float constexpr kBalanceLevelHoldPct = 15.f;

        std::uint32_t constexpr kRetryMs = 1000;                // a refused cast tries again (rule 15)
        std::uint32_t constexpr kReassertMs = 1000;             // rule 25: Unleashed's amounts, every second
        std::uint32_t constexpr kBarLostSlackMs = 500;

        static_assert(kTrapArmMs >= DireMaulRework::kWarningFloorMs, "IR1 warning under the 1.5 s floor");
        static_assert(kSicEmLaneMs >= DireMaulRework::kWarningFloorMs, "IR5 warning under the 1.5 s floor");
        static_assert(kVolleyCastMs >= DireMaulRework::kWarningFloorMs, "IR7 warning under the 1.5 s floor");
        static_assert(kUnleashedLaneMs >= DireMaulRework::kWarningFloorMs, "IR10 warning under the 1.5 s floor");
        static_assert(kFreezeMs <= 2000 && kKnockdownMs <= 2000, "loss of control at the 2 s limit (SYS)");
        static_assert(kControlDelayMs > 0 && kControlDelayMs < kKnockdownMs, "K21: the stun a tick after the hit");
        static_assert(kSpringYd >= kTrapTriggerYd, "her body springs what a player's would");
        static_assert(kTrapSpacingYd >= kTrapTriggerYd, "two triggers never share a center");
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The beat clock (rule 11, RB-17): a beat that ran late never starves the next one.
    // ----------------------------------------------------------------------------------------------------------------
    constexpr std::uint64_t NextDue(std::uint64_t due, std::uint64_t period, std::uint64_t now)
    {
        return std::max(due + period, now + period / 2);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The gallery's geometry
    // ----------------------------------------------------------------------------------------------------------------
    inline bool OnGallery(Vec2 p)
    {
        return DungeonKit::PointInPolygon(kGallery, p);
    }

    // The distance from p to the nearest polygon edge (meaningful for a point inside).
    inline float EdgeClearance(Vec2 p)
    {
        float best = std::numeric_limits<float>::max();
        for (std::size_t i = 0, j = kGallery.size() - 1; i < kGallery.size(); j = i++)
            best = std::min(best, DungeonKit::SegmentDistance(kGallery[j], kGallery[i], p));
        return best;
    }

    // On the floor with `clearYd` to spare: inside the polygon, `clearYd` off every edge and off every statue hole.
    inline bool SpotClear(Vec2 p, float clearYd)
    {
        if (!OnGallery(p) || EdgeClearance(p) < clearYd)
            return false;
        for (Vec2 const& hole : kHoles)
            if (DungeonKit::Distance(hole, p) < kHoleYd + clearYd)
                return false;
        return true;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // IR1-IR4 the traps
    // ----------------------------------------------------------------------------------------------------------------
    enum class TrapKind : std::uint8_t
    {
        Immolation,
        Freezing,
        Explosive,
    };
    std::uint8_t constexpr kTrapKinds = 3;

    inline char const* TrapKindName(TrapKind k)
    {
        switch (k)
        {
            case TrapKind::Immolation:
                return "immolation";
            case TrapKind::Freezing:
                return "freezing";
            default:
                return "explosive";
        }
    }

    // Normal: Immolation or Freezing; heroic: the three (IR4 heroic only). `roll` is any random number.
    constexpr TrapKind TrapKindOf(std::uint32_t roll, bool heroic)
    {
        return TrapKind(roll % (heroic ? 3u : 2u));
    }

    constexpr std::uint32_t TrapObjectOf(TrapKind k)
    {
        return k == TrapKind::Immolation ? std::uint32_t(GO_TRAP_IMMOLATION)
            : k == TrapKind::Freezing ? std::uint32_t(GO_TRAP_FREEZING) : std::uint32_t(GO_TRAP_EXPLOSIVE);
    }

    constexpr float BlastYdOf(TrapKind k)
    {
        return k == TrapKind::Explosive ? Tune::kExplosiveBlastYd
            : k == TrapKind::Freezing ? Tune::kFreezingBlastYd : Tune::kImmolationBlastYd;
    }

    constexpr float BlastPctOf(TrapKind k, bool heroic)
    {
        return k == TrapKind::Explosive ? Tune::kExplosivePct(heroic)
            : k == TrapKind::Freezing ? Tune::kFreezingPct(heroic) : Tune::kImmolationPct(heroic);
    }

    constexpr std::uint32_t HitSpellOf(TrapKind k)
    {
        return k == TrapKind::Explosive ? std::uint32_t(SPELL_EXPLOSIVE_HIT)
            : k == TrapKind::Freezing ? std::uint32_t(SPELL_FREEZING_HIT) : std::uint32_t(SPELL_IMMOLATION_HIT);
    }

    // IR1: the throw cadence (IR9: twice as fast in Grief).
    constexpr std::uint32_t ThrowEveryMs(bool heroic, bool grief)
    {
        return Tune::kTrapEveryMs(heroic) / (grief ? Tune::kGriefTrapDivisor : 1u);
    }

    // IR1: the live cap (normal: the oldest goes when a ninth lands); heroic has none, only the technical ceiling.
    constexpr std::uint32_t TrapCap(bool heroic)
    {
        return heroic ? Tune::kTrapCeilingHeroic : Tune::kTrapCapNormal;
    }

    // IR1: the n-th throw of the pull (1-based) lands at her feet when it is a third one and a player is in melee.
    constexpr bool ThrowAtFeet(std::uint32_t throwNumber, bool playerInMelee)
    {
        return playerInMelee && throwNumber > 0 && throwNumber % Tune::kFeetEvery == 0;
    }

    struct TrapPoint
    {
        Vec2 p;
        bool armed = false;
    };

    // A thrown trap's spot: its trigger on the floor, off the holes, and no nearer than the spacing to a live trap.
    inline bool TrapSpotOk(Vec2 p, std::span<TrapPoint const> live)
    {
        if (!SpotClear(p, Tune::kTrapTriggerYd))
            return false;
        for (TrapPoint const& t : live)
            if (DungeonKit::Distance(t.p, p) < Tune::kTrapSpacingYd)
                return false;
        return true;
    }

    // The traps a path from `a` to `b` springs (IR6): armed ones whose center lies within kSpringYd of the segment,
    // nearest the start first. Returns indexes into `traps`.
    inline std::vector<std::size_t> TrapsOnPath(std::span<TrapPoint const> traps, Vec2 a, Vec2 b)
    {
        std::vector<std::pair<float, std::size_t>> hits;
        for (std::size_t i = 0; i < traps.size(); ++i)
        {
            if (!traps[i].armed)
                continue;
            float along = 0.f;
            if (DungeonKit::SegmentDistance(a, b, traps[i].p, &along) <= Tune::kSpringYd)
                hits.emplace_back(along, i);
        }
        std::sort(hits.begin(), hits.end());
        std::vector<std::size_t> out;
        for (auto const& h : hits)
            out.push_back(h.second);
        return out;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // IR5 / IR10 the lanes
    // ----------------------------------------------------------------------------------------------------------------

    // Distance along the ray from `origin` (bearing `o`) to the rim of the first statue hole it meets (rule 44),
    // nullopt when it meets none. A hole the origin already stands in is ignored (the ray is leaving it).
    inline std::optional<float> RayToHole(Vec2 origin, float o)
    {
        float const dx = std::cos(o);
        float const dy = std::sin(o);
        std::optional<float> best;
        for (Vec2 const& hole : kHoles)
        {
            float const vx = hole.x - origin.x;
            float const vy = hole.y - origin.y;
            float const c = vx * vx + vy * vy - kHoleYd * kHoleYd;
            if (c <= 0.f)
                continue;
            float const along = vx * dx + vy * dy;
            if (along <= 0.f)
                continue;
            float const disc = along * along - c;
            if (disc < 0.f)
                continue;
            float const t = along - std::sqrt(disc);
            if (!best || t < *best)
                best = t;
        }
        return best;
    }

    // The lane's far end: `overrun` past `mark` along from -> mark, stopped kLaneWallInsetYd short of the gallery's
    // edge or of a statue hole's rim when one comes first (rule 44, R-1-W m5: her charge runs this lane, so she never
    // runs into a hole). `from` == `mark` (nothing to aim along) ends at the mark.
    inline Vec2 LaneEnd(Vec2 from, Vec2 mark, float overrun = Tune::kLaneOverrunYd)
    {
        float const dist = DungeonKit::Distance(from, mark);
        if (dist < 0.01f)
            return mark;
        float const o = DungeonKit::BearingTo(from, mark);
        float want = dist + overrun;
        if (std::optional<float> const wall = DungeonKit::RayToPolygonEdge(kGallery, from, o))
            want = std::min(want, std::max(0.f, *wall - Tune::kLaneWallInsetYd));
        if (std::optional<float> const hole = RayToHole(from, o))
            want = std::min(want, std::max(0.f, *hole - Tune::kLaneWallInsetYd));
        return DungeonKit::Advance(from, o, want);
    }

    // Ferra's leap back (IR5, the tank marked): `yd` from her, away from the tank; the straight bearing first, then
    // bearings turned 30 degrees at a time either side, the first whose landing (and the leap's midpoint) is clear.
    inline std::optional<Vec2> LeapSpot(Vec2 ferra, Vec2 tank, float yd = Tune::kLeapBackYd)
    {
        float const away = DungeonKit::Distance(ferra, tank) < 0.01f ? 0.f : DungeonKit::BearingTo(tank, ferra);
        float constexpr kStep = DungeonKit::kPi / 6.f;
        for (int k = 0; k <= 6; ++k)
        {
            for (int sign : { 1, -1 })
            {
                if (k == 0 && sign < 0)
                    continue;
                if (k == 6 && sign < 0)
                    continue;   // 180 degrees once
                float const o = away + float(sign * k) * kStep;
                Vec2 const land = DungeonKit::Advance(ferra, o, yd);
                Vec2 const mid = DungeonKit::Advance(ferra, o, yd * 0.5f);
                if (SpotClear(land, Tune::kLandClearYd) && SpotClear(mid, 0.f))
                    return land;
            }
        }
        return std::nullopt;
    }

    // IR4: the Explosive Trap's push: `yd` from the trap through the player, pulled back a yard at a time until the
    // landing is clear; nullopt when no step of it is (the player stays). A player on the trap's center goes along
    // `fallback` (radians).
    inline std::optional<Vec2> PushSpot(Vec2 trap, Vec2 player, float yd = Tune::kExplosivePushYd,
        float fallback = 0.f)
    {
        float const o = DungeonKit::Distance(trap, player) < 0.01f ? fallback : DungeonKit::BearingTo(trap, player);
        for (float d = yd; d >= 1.f; d -= 1.f)
        {
            Vec2 const land = DungeonKit::Advance(player, o, d);
            if (SpotClear(land, Tune::kLandClearYd))
                return land;
        }
        return std::nullopt;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // IR8 / IR9 Multi-Shot
    // ----------------------------------------------------------------------------------------------------------------

    // Grief's n-th barrage (0-based): the base Multi-Shot plus `step` of it per barrage before (rule 48: the technical
    // ceiling, never a design cap).
    constexpr float GriefMultiPct(bool heroic, std::uint32_t n)
    {
        float const pct = Tune::kMultiPct(heroic) * (1.f + Tune::kGriefStepPct(heroic) / 100.f * float(n));
        return std::min(pct, Tune::kGriefCeilingPct);
    }

    constexpr bool GriefCeilingHit(bool heroic, std::uint32_t n)
    {
        return Tune::kMultiPct(heroic) * (1.f + Tune::kGriefStepPct(heroic) / 100.f * float(n))
            >= Tune::kGriefCeilingPct;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // IR9-IR11 the bond
    //
    //   Together -> (Ferra down) Grief | (Illyanna down) Unleashed -> normal: until the survivor goes down -> Over.
    //   Heroic (Die Together): a survivor still up kWindowMs after the first went down raises the other (Together
    //   again, no cap); the survivor down inside the window -> Over. Both down in one update -> Over.
    // ----------------------------------------------------------------------------------------------------------------
    enum class Half : std::uint8_t
    {
        Illyanna,
        Ferra,
    };

    enum class BondPhase : std::uint8_t
    {
        Idle,
        Together,
        Grief,          // Ferra is down: Illyanna grieves
        Unleashed,      // Illyanna is down: Ferra is unleashed
        Over,           // both down: the encounter ends
    };

    inline char const* BondPhaseName(BondPhase p)
    {
        switch (p)
        {
            case BondPhase::Idle:
                return "idle";
            case BondPhase::Together:
                return "together";
            case BondPhase::Grief:
                return "grief";
            case BondPhase::Unleashed:
                return "unleashed";
            case BondPhase::Over:
                return "over";
            default:
                return "?";
        }
    }

    class Bond
    {
    public:
        BondPhase Phase() const { return _phase; }
        bool Heroic() const { return _heroic; }
        std::uint32_t Falls() const { return _falls; }
        std::uint32_t Raises() const { return _raises; }
        std::uint64_t DownAtMs() const { return _downAt; }
        std::uint64_t WindowEndsMs() const { return _downAt + Tune::kWindowMs; }
        bool Split() const { return _phase == BondPhase::Grief || _phase == BondPhase::Unleashed; }

        // The half that is down while split (the one a raise brings back).
        Half Down() const { return _phase == BondPhase::Grief ? Half::Ferra : Half::Illyanna; }

        void Start(bool heroic)
        {
            *this = Bond();
            _heroic = heroic;
            _phase = BondPhase::Together;
        }

        // `h` went down (a fall or a death). Returns the new phase when it changed.
        std::optional<BondPhase> WentDown(Half h, std::uint64_t now)
        {
            ++_falls;
            if (_phase == BondPhase::Together)
            {
                _phase = h == Half::Ferra ? BondPhase::Grief : BondPhase::Unleashed;
                _downAt = now;
                return _phase;
            }
            if (Split() && h != Down())
            {
                _phase = BondPhase::Over;
                return _phase;
            }
            return std::nullopt;
        }

        // Heroic: the survivor stood the whole window; the half to raise (the phase goes back to Together on Raised).
        std::optional<Half> RaiseDue(std::uint64_t now) const
        {
            if (!_heroic || !Split() || now < WindowEndsMs())
                return std::nullopt;
            return Down();
        }

        bool Raised()
        {
            if (!Split())
                return false;
            _phase = BondPhase::Together;
            ++_raises;
            return true;
        }

        void Stop() { _phase = BondPhase::Idle; }

    private:
        BondPhase _phase = BondPhase::Idle;
        std::uint64_t _downAt = 0;
        std::uint32_t _falls = 0;
        std::uint32_t _raises = 0;
        bool _heroic = false;
    };

    // The heroic balance switch (boss data, F42): both standing and either under 35%.
    constexpr bool BalanceDue(bool heroic, bool bothUp, float illyannaPct, float ferraPct)
    {
        return heroic && bothUp && std::min(illyannaPct, ferraPct) < Tune::kBalanceBelowPct;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The spec's numbers (rule 18): seconds to kill `health` at `dps` x `uptime`; the most a pool may hold when the
    // first half goes down so that `dps` finishes it inside the window; the share of the spec's group a bot group
    // brings (about half, LESSONS 5).
    // ----------------------------------------------------------------------------------------------------------------
    constexpr float KillSeconds(float health, float dps, float uptime)
    {
        return dps * uptime > 0.f ? health / (dps * uptime) : 0.f;
    }

    constexpr float WindowHealth(float dps, float uptime)
    {
        return dps * uptime * float(Tune::kWindowMs) / 1000.f;
    }

    float constexpr kNormalGroupDps = 2900.f;
    float constexpr kHeroicGroupDps = 4625.f;
    float constexpr kNormalUptime = 0.85f;
    float constexpr kHeroicUptime = 0.8f;
    float constexpr kBotShare = 0.5f;
}

#endif
