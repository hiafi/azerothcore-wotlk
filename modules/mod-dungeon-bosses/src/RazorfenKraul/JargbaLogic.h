/*
 * mod-dungeon-bosses, Razorfen Kraul D2: Death Speaker Jargba (4428), the pure, host-testable part (no engine
 * headers). The spell ids of kSpellsJargba (220490-220549), the Stolen Body (301882), the registry tags (drill row 3,
 * block 770-779, HANDOFF s3.9; the numbers are G1's in BM MechanicDrill.h kRfkTagJb*), the bar ids, the texts, the
 * tuning (`namespace Tune`, rule 24) and the rules tests/razorfen_kraul_jargba_test.cpp pins: the kit a role gets, the
 * Break the Hold ledger (F26: the spirit's damage to him plus its healing, in full since R2 A), the shared wounds
 * and their per-hold cap, the bodies a Dominate Mind takes, the normal hold's end, the Mending cap, the kit cadence and
 * the heroic fifth body.
 *
 * Build spec: docs/dungeons/razorfen-kraul-rework.md "Death Speaker Jargba" (S:246-411, Build spec 383-411), rulings
 * 8, 9, 11, 12; HANDOFF s3.5 D2 and its kick table (Borrowed Mending the one kick; Dominate Mind and the body kits must
 * land), s3.6, s3.9 row 3, s7 #4 A (the break number; s10 R1 A lowers it), #10 A (Clone Me! 45204 cast by the
 * player), #32 A, #33 A, #35 A, s10. Health is RazorfenKraulRework.h Health::kJargba (never restated here). Mirrored
 * stock code (AGENTS.md credit rule): none (the stock unit ran SmartAI 4428: Shadow Bolt 9613 and Dominate Mind 14515,
 * dropped by the S0 rev; both are copies in the slice, rule 84).
 */

#ifndef MOD_DUNGEON_BOSSES_RAZORFEN_KRAUL_JARGBA_LOGIC_H
#define MOD_DUNGEON_BOSSES_RAZORFEN_KRAUL_JARGBA_LOGIC_H

#include "RazorfenKraulRework.h"
#include <algorithm>
#include <array>
#include <cstdint>

namespace RazorfenKraulJargba
{
    using DungeonKit::NH;

    // Every spell of this WP sits in this slice (RazorfenKraulRework.h; ids.yaml reservation `razorfen_kraul`).
    inline constexpr RazorfenKraulRework::IdSlice kSpellSlice = RazorfenKraulRework::kSpellsJargba;
    inline constexpr std::uint32_t kSlot = RazorfenKraulRework::BOSS_JARGBA;

    // Declared in apps/dbc-tools source/npcs/razorfen_kraul/death_speaker_jargba.py (same ids;
    // lib/test_razorfen_kraul_jargba.py pins each name to its offset).
    enum JargbaSpells : std::uint32_t
    {
        SPELL_DOMINATE_MIND     = kSpellSlice.first + 0,    // the 2 s bar at a player (Shadow, must land, SV 137)
        SPELL_OUT_OF_BODY       = kSpellSlice.first + 1,    // the spirit: double damage and healing (SV 886)
        SPELL_STEP_OUT          = kSpellSlice.first + 2,    // the body stepping out (look on the body, SV 7964)
        SPELL_BODY_MARK         = kSpellSlice.first + 3,    // the red State on the body (SV 90554)
        SPELL_MIGHT             = kSpellSlice.first + 4,    // the tank body's 2 s wind-up (Physical, must land)
        SPELL_MIGHT_HIT         = kSpellSlice.first + 5,    // its 8 yd cone: resolve copy
        SPELL_MIGHT_TANK_HIT    = kSpellSlice.first + 6,    // its own target's tank hit (script amount)
        SPELL_MENDING           = kSpellSlice.first + 7,    // the healer body's 2.5 s bar (Holy, the one kick)
        SPELL_MENDING_HEAL      = kSpellSlice.first + 8,    // the heal on him (script amount)
        SPELL_FURY              = kSpellSlice.first + 9,    // the melee body's 2 s spin-up (Physical, must land)
        SPELL_FURY_HIT          = kSpellSlice.first + 10,   // its 8 yd circle on the body: resolve copy
        SPELL_AIM               = kSpellSlice.first + 11,   // the ranged body's 2 s aim (Arcane, must land)
        SPELL_AIM_HIT           = kSpellSlice.first + 12,   // its 5 yd circle at a player's feet: resolve copy
        SPELL_SHARED_WOUNDS     = kSpellSlice.first + 13,   // the body's wounds on its owner (script amount)
        SPELL_REEL              = kSpellSlice.first + 14,   // a broken hold: +25% damage taken, 5 s (SV 3239)
        SPELL_WHOLE_AGAIN       = kSpellSlice.first + 15,   // Reclaim's reward: +20% damage and healing, 10 s
        SPELL_DEAD_LISTEN       = kSpellSlice.first + 16,   // the pulse while a body is out (script amount)
        SPELL_FIFTH_BODY        = kSpellSlice.first + 17,   // heroic: the kill on every spirit (INSTAKILL)
        SPELL_FIFTH_BODY_LOOK   = kSpellSlice.first + 18,   // heroic: his slam as he speaks (SV 8083)
        SPELL_SHADOW_BOLT       = kSpellSlice.first + 19,   // the 3 s bar at his victim (a copy of 9613, must land)
        SPELL_SHADOW_BOLT_HIT   = kSpellSlice.first + 20,   // its landing (script amount)
        SPELL_STOLEN_STRIKE     = kSpellSlice.first + 21,   // the body's swing (script amount)
        // kSpellSlice.first + 22 .. kSpellSlice.last (220512-220549): spare
    };
    inline constexpr std::uint32_t kSpellsUsed = 22;
    static_assert(kSpellSlice.Contains(SPELL_DOMINATE_MIND) && kSpellSlice.Contains(SPELL_STOLEN_STRIKE),
        "Jargba's spells sit in the slice");
    static_assert(kSpellsUsed == SPELL_STOLEN_STRIKE - SPELL_DOMINATE_MIND + 1, "kSpellsUsed counts the enum");

    // Clone Me! (stock): cast by the player on the body, triggered, gives it the player's look (s7 #10 A, GM-probed).
    inline constexpr std::uint32_t SPELL_CLONE_ME = 45204;

    // The Stolen Body (RazorfenKraulRework.h NPC_STOLEN_BODY; DT death_speaker_jargba.py). 301883 is spare.
    inline constexpr std::uint32_t NPC_BODY = RazorfenKraulRework::NPC_STOLEN_BODY;
    static_assert(NPC_BODY == 301882, "D2's creature id");

    // Registry tags: drill row 3, block 770-779 (HANDOFF s3.9, W7). The numbers are G1's (BM MechanicDrill.h,
    // kRfkTagJb*): the live fight posts the same number for the same mechanic (rule 29). 770 and 771 are the drill's
    // own judges (a DPS on a body, a body loose on a non-tank: live, the bots read the descriptor's ignore and target
    // entries); 774 is the drill's unkicked Mending (live: the `mending-landed` log line). No live fight posts those
    // three.
    enum JargbaTags : std::uint32_t
    {
        TAG_DPS_ON_BODY = 770,  // drill only
        TAG_LOOSE       = 771,  // drill only
        TAG_MIGHT       = 772,  // Borrowed Might, the 8 yd cone from a body (both)
        TAG_FURY        = 773,  // Borrowed Fury, the 8 yd circle on a body (both)
        TAG_MENDING     = 774,  // drill only: a Mending nobody kicked
        TAG_AIM         = 775,  // Borrowed Aim, 5 yd at a player's feet (both)
        TAG_RECLAIM     = 776,  // Reclaim, the owner-only Soak on a fallen body (both; MissedSoak Never)
    };

    struct DrillTag
    {
        std::uint32_t tag;
        char const* drillName;
        bool live;          // a live fight posts it (rule 29)
    };
    inline constexpr std::array<DrillTag, 7> kDrillTags{ {
        { TAG_DPS_ON_BODY, "kRfkTagJbDpsOnBody", false },
        { TAG_LOOSE, "kRfkTagJbLoose", false },
        { TAG_MIGHT, "kRfkTagJbMight", true },
        { TAG_FURY, "kRfkTagJbFury", true },
        { TAG_MENDING, "kRfkTagJbMending", false },
        { TAG_AIM, "kRfkTagJbAim", true },
        { TAG_RECLAIM, "kRfkTagJbReclaim", true },
    } };

    // The kit latch's bar ids (DungeonKit::BarLatch, rule 86): his latch runs Dominate Mind and Shadow Bolt, each
    // body's latch its kit bar.
    enum JargbaBars : std::uint32_t
    {
        BAR_DOMINATE    = 1,
        BAR_BOLT        = 2,
        BAR_MIGHT       = 3,
        BAR_MENDING     = 4,
        BAR_FURY        = 5,
        BAR_AIM         = 6,
    };

    // creature_text 4428 (rev_death_speaker_jargba_razorfen_kraul.sql; DT death_speaker_jargba.py TEXTS renders the
    // same rows).
    enum JargbaTexts : std::uint8_t
    {
        TEXT_AGGRO      = 0,    // yell: "The dead have spoken your names."
        TEXT_DOMINATE   = 1,    // yell at each Dominate Mind: "Your flesh is mine. Keep the rest."
        TEXT_TAKES      = 2,    // boss emote per body: "%s takes $N's body!"
        TEXT_BROKEN     = 3,    // yell on a broken hold: "No! Be still!"
        TEXT_DEATH      = 4,    // yell: "I hear them... calling."
        TEXT_FIFTH      = 5,    // heroic yell before the fifth body (D2's draft)
    };

    // The body's move by its owner's role (the role provider: tank, healer; melee or ranged for the rest).
    enum class Kit : std::uint8_t
    {
        Might,      // the tank's body
        Mending,    // the healer's body
        Fury,       // a melee damage dealer's body
        Aim,        // a ranged damage dealer's body
    };

    constexpr Kit KitFor(bool tank, bool healer, bool melee)
    {
        if (tank)
            return Kit::Might;
        if (healer)
            return Kit::Mending;
        return melee ? Kit::Fury : Kit::Aim;
    }

    // The tank's body pickup (CLEAR1 2026-12-12, DIAG-JARGBA Q2): the tank takes a body only while it is not already
    // on Jargba's victim. Once a body attacks the tank (every body is armed on his victim), the tank goes back to
    // Jargba, so a held tank's spirit damages him and can break its hold, instead of hitting its own Might body for
    // nothing (bodies take no break credit) until the hold runs out.
    constexpr bool TankPicksUpBody(bool bodyOnTank)
    {
        return !bodyOnTank;
    }

    constexpr char const* KitName(Kit kit)
    {
        switch (kit)
        {
            case Kit::Might:
                return "might";
            case Kit::Mending:
                return "mending";
            case Kit::Fury:
                return "fury";
            case Kit::Aim:
                return "aim";
        }
        return "?";
    }

    // A hold's life: Active (the body fights, the owner is a spirit), Fallen (broken: the body lies there for Reclaim),
    // Collapsed (the owner died or left, s7 #35 A: the body falls with no Reclaim), Done (gone; erased).
    enum class HoldState : std::uint8_t
    {
        Active,
        Fallen,
        Collapsed,
        Done,
    };

    // D2's tuning (rule 24): one line each. Percents of the reference row are in hundredths where a script sets the
    // amount (CastCustomSpell base point 0 through DungeonKit::RefFlatOn: the tank row on the tank).
    namespace Tune
    {
        // Dominate Mind: first at 10 s, then every 30 s (heroic 20 s); two bodies from 50%.
        inline constexpr std::uint32_t kDominateFirstMs = 10000;
        inline constexpr NH<std::uint32_t> kDominateEveryMs{ 30000, 20000 };
        inline constexpr std::uint32_t kDominateCastMs = 2000;
        inline constexpr std::uint32_t kDominateRetryMs = 1000;
        inline constexpr std::uint32_t kTwoBodiesBelowPct = 50;
        inline constexpr float kDominateRangeYd = 100.f;

        // A hold: normal ends at 15 s with nothing; heroic never ends.
        inline constexpr std::uint32_t kHoldMs = 15000;
        inline constexpr std::uint32_t kSpiritRefreshMs = 1000;     // Out of Body re-applied (a 4 s aura, rule 25)
        inline constexpr std::uint32_t kSpiritAuraMs = 4000;

        // The kit: first 3 s after the body steps out, then every 6 s; Mending every 6 s (heroic 10 s).
        inline constexpr std::uint32_t kKitFirstMs = 3000;
        inline constexpr std::uint32_t kKitEveryMs = 6000;
        inline constexpr NH<std::uint32_t> kMendingEveryMs{ 6000, 10000 };
        inline constexpr std::uint32_t kKitRetryMs = 1000;          // a kit bar that did not start or land
        inline constexpr std::uint32_t kKitCastMs = 2000;           // Might, Fury, Aim
        inline constexpr std::uint32_t kMendingCastMs = 2500;
        inline constexpr NH<float> kMightPct{ 40.f, 70.f };
        inline constexpr float kMightConeDeg = 90.f;                // VR Jargba (the spec gives 8 yd, no angle)
        inline constexpr float kMightConeYd = 8.f;
        inline constexpr NH<std::uint32_t> kMightTankHitHundredths{ 1500, 2000 };   // designer question 1
        inline constexpr NH<float> kFuryPct{ 40.f, 70.f };
        inline constexpr float kFuryYd = 8.f;
        inline constexpr NH<float> kAimPct{ 30.f, 50.f };
        inline constexpr float kAimYd = 5.f;
        inline constexpr NH<std::uint32_t> kMendingHealPct{ 3, 10 };
        inline constexpr NH<std::uint32_t> kMendingCap{ 2, 0 };     // landed heals per hold (0: no cap)

        // Shared wounds: 50% of the body's damage to its owner, at most 50% of the reference row a hold; heroic all
        // of it, no cap. The tank's damage (and its pets') never passes (s10 R-1-A Q1 B): the tank picks the bodies up.
        inline constexpr NH<std::uint32_t> kWoundSharePct{ 50, 100 };
        inline constexpr NH<std::uint32_t> kWoundCapPct{ 50, 0 };
        inline constexpr bool kTankWoundsPass = false;
        // R1 A (user 2026-12-12, CLEAR1 DIAG-JARGBA Q1): only an attacker who chose the body (its victim or selected
        // target) passes wounds. Splash aimed at Jargba (AoE, cleaves) does not: the bodies stand beside him and BM has
        // no AoE hold near an ignored unit, so splash killed owners. Heroic stays 100%, uncapped, for chosen hits.
        inline constexpr bool kSplashWoundsPass = false;

        // Break the Hold: the spirit's damage to him plus its healing since the hold began (R2 A: healing in full).
        // s10 R1 A (rule 20, the bots' speed): a bot spirit breaks in about 10 s on normal (doubled bot DPS 60-120,
        // mid 90: 900). Heroic, s10 RF-1 Q1 A (about 600 per DPS bot, 1,200 doubled): 21,500 (5% of the heroic 430,000,
        // s7 #4 A's number) breaks in about 18 s (17.9). Normal was 1,400 (s7 #4 A); heroic was 8,400 in F-1c.
        inline constexpr NH<std::uint32_t> kBreakAt{ 900, 21500 };
        static_assert(kBreakAt.heroic * 20 == RazorfenKraulRework::Health::kJargba.heroic, "heroic break: 5% of him");
        // R2 A (user 2026-12-12, CLEAR1 DIAG-JARGBA Q4): heroic healing counts in full, as on normal (was 50). The
        // ledger reads effective healing only, capped by what the party is missing, so at half a held healer never
        // reached 21,500 (34 s held in tr-20261212-223519-4).
        inline constexpr NH<std::uint32_t> kHealWeightPct{ 100, 100 };
        inline constexpr std::uint32_t kReelPct = 25;
        inline constexpr std::uint32_t kReelMs = 5000;

        // Reclaim: the fallen body lies 6 s; the owner within 3 yd takes Whole Again (+20%, 10 s). Rule 88: the Soak
        // sits on the fallen body, which can lie in another body's Fury or Aim circle; the default is skip (no
        // MustMeet: the owner's bot keeps out of the hazard and lets the claim lapse, the claim is optional).
        inline constexpr bool kReclaimMustMeet = false;
        inline constexpr std::uint32_t kReclaimMs = 6000;
        inline constexpr float kReclaimYd = 3.f;
        inline constexpr float kReclaimReachYd = 3.5f;              // the poll's margin over the Soak circle
        inline constexpr std::uint32_t kWholeAgainPct = 20;
        inline constexpr std::uint32_t kWholeAgainMs = 10000;
        inline constexpr std::uint32_t kCollapseMs = 2000;          // s7 #35 A: an owner gone, the body falls

        // The Dead Listen: 3% (heroic 5%) every 3 s to everyone while a body is out.
        inline constexpr std::uint32_t kListenEveryMs = 3000;
        inline constexpr NH<std::uint32_t> kListenHundredths{ 300, 500 };
        inline constexpr float kListenRangeYd = 100.f;

        // Heroic: the fifth body, 3 s after his yell when still no player has a body.
        inline constexpr std::uint32_t kFifthDelayMs = 3000;

        // Shadow Bolt (a copy of 9613): a 3 s bar at his victim between his other casts. Normal: the stock 65-87
        // (mean 76) over the level 27 tank row 1,655 = 4.6%; heroic about 8% of the tank row (spec guess).
        inline constexpr std::uint32_t kBoltFirstMs = 5000;
        inline constexpr std::uint32_t kBoltEveryMs = 8000;
        inline constexpr std::uint32_t kBoltCastMs = 3000;
        inline constexpr NH<std::uint32_t> kBoltHundredths{ 460, 800 };

        // The body's swing: about 8% of the tank row every 2 s (its BaseAttackTime), in melee range.
        inline constexpr std::uint32_t kStrikeHundredths = 800;

        // s7 #10 A: the look is Clone Me! cast by the player. True ships the fallback (the owner's native display set
        // by the script) for every body; false uses it only when the clone did not take.
        inline constexpr bool kCloneFallbackOnly = false;

        static_assert(kDominateCastMs >= 1500 && kKitCastMs >= 1500 && kMendingCastMs >= 1500,
            "rule 4: every warning at least 1.5 s");
        static_assert(kSpiritRefreshMs < kSpiritAuraMs, "the spirit never flickers");
        static_assert(kKitFirstMs + kKitCastMs < kHoldMs, "a normal hold shows its first move");
        static_assert(kReclaimReachYd >= kReclaimYd, "the poll reaches the Soak's rim");
    }

    // ---- pure rules ----------------------------------------------------------------------------------------------

    // The bodies one Dominate Mind takes at `healthPct` (whole percent).
    constexpr std::uint32_t BodiesFor(std::uint32_t healthPct)
    {
        return healthPct < Tune::kTwoBodiesBelowPct ? 2 : 1;
    }

    // The normal hold's end (heroic never).
    constexpr bool HoldExpired(std::uint32_t elapsedMs, bool heroic)
    {
        return !heroic && elapsedMs >= Tune::kHoldMs;
    }

    // Another Mending may land in this hold (normal: two per hold; heroic: no cap).
    constexpr bool MendingAllowed(std::uint32_t landed, bool heroic)
    {
        std::uint32_t const cap = Tune::kMendingCap(heroic);
        return cap == 0 || landed < cap;
    }

    // The delay to the body's next move from a bar's start.
    constexpr std::uint32_t KitEveryMs(Kit kit, bool heroic)
    {
        return kit == Kit::Mending ? Tune::kMendingEveryMs(heroic) : Tune::kKitEveryMs;
    }

    // F26: the spirit's ledger since the hold began.
    struct HoldLedger
    {
        std::uint64_t damage = 0;       // its damage to Jargba
        std::uint64_t healing = 0;      // its effective healing on players

        constexpr void AddDamage(std::uint32_t amount) { damage += amount; }
        constexpr void AddHealing(std::uint32_t amount) { healing += amount; }

        // Healing counts at kHealWeightPct (in full on both, R2 A).
        constexpr std::uint64_t Credit(bool heroic) const
        {
            return damage + healing * Tune::kHealWeightPct(heroic) / 100;
        }

        constexpr bool Broken(bool heroic) const { return Credit(heroic) >= Tune::kBreakAt(heroic); }
    };

    // The shared wounds: the part of `damage` (dealt to the body) its owner takes now, given what this hold already
    // passed and its cap (`capAmount` 0: no cap; heroic passes in full with no cap).
    constexpr std::uint32_t WoundShare(std::uint32_t damage, bool heroic, std::uint32_t passed, std::uint32_t capAmount)
    {
        std::uint64_t const share = std::uint64_t(damage) * Tune::kWoundSharePct(heroic) / 100;
        if (capAmount == 0)
            return std::uint32_t(share);
        if (passed >= capAmount)
            return 0;
        return std::uint32_t(std::min<std::uint64_t>(share, capAmount - passed));
    }

    // Shared wounds from one hit on a body: none from the tank (s10 R-1-A Q1 B), none from splash by an attacker that
    // did not choose the body (R1 A).
    constexpr bool WoundsPass(bool attackerIsTank, bool attackerChoseBody)
    {
        return (!attackerIsTank || Tune::kTankWoundsPass) && (attackerChoseBody || Tune::kSplashWoundsPass);
    }

    // Rule 88: does the owner's bot walk into a Reclaim Soak that lies in a hazard? Clean floor: always; in a hazard:
    // only when the Soak is MustMeet (pay), never by default (skip).
    constexpr bool ReclaimEntered(bool soakInHazard, bool mustMeet = Tune::kReclaimMustMeet)
    {
        return !soakInHazard || mustMeet;
    }

    // Heroic: the fifth body comes when living players remain and none of them still has a body.
    constexpr bool NoBodyLeft(std::uint32_t alivePlayers, std::uint32_t alivePlayersWithBody)
    {
        return alivePlayers > 0 && alivePlayersWithBody == 0;
    }
}

#endif
