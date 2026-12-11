/*
 * mod-dungeon-bosses, Razorfen Kraul D4: Overlord Ramtusk (4420), the War Banner (301885), his Spearhides (4438) and
 * the heroic war band (Totemic 301886, Berserker 301887), the pure, host-testable part (no engine headers). Build spec
 * docs/dungeons/razorfen-kraul-rework.md "Overlord Ramtusk" (S:550-719, Build spec 690-719), rulings 17-19 and 35, gap
 * 6; handoff .agents/plans/razorfen-kraul-build/razorfen-kraul-build.HANDOFF.md section 3.5 D4 digest, 3.6, 3.8, 3.9
 * drill row 5 and section 10 (s7 #11 A: the banner is a creature; #31-35 A). Tested by
 * tests/razorfen_kraul_ramtusk_test.cpp; the DT side is apps/dbc-tools source/npcs/razorfen_kraul/overlord_ramtusk.py
 * (lib/test_razorfen_kraul_ramtusk.py pins the two together).
 *
 *   Spells          the WP's ids, inside kSpellsRamtusk (220590-220649)
 *   Tags            drill row 5's block (790-799): the same numbers G1's `razorfen-kraul-shapes` row 5 draws
 *   Tune            NH<> constants, one number per difficulty, straight from the Build spec
 *   StepHolder      one poll of the banner's holder: kept, passed, thrown away (a human's cancel), dead or gone
 *   PickCatcher     the human throw's pick when no friend is selected (the bots' Pass ranks the same way)
 *   ReclaimHits     the Reclaim lands: a hit if its target still holds the banner, else a whiff
 *   NextThrower     whose spear (or, heroic, whose axe) comes next
 *   PickLowest      the Totemic's Healing Wave target: the lowest of the war band
 *
 * Mirrored stock code (AGENTS.md credit rule): none (stock Ramtusk was SmartAI: Battle Shout 9128 and Thunderclap
 * 15548; the Spearhides' Thorns Aura, Whirling Barrage and flee are dropped by the S0 rev).
 */

#ifndef MOD_DUNGEON_BOSSES_RAZORFEN_KRAUL_RAMTUSK_LOGIC_H
#define MOD_DUNGEON_BOSSES_RAZORFEN_KRAUL_RAMTUSK_LOGIC_H

#include "RazorfenKraulRework.h"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace RazorfenKraulRamtusk
{
    using DungeonKit::NH;
    using DungeonKit::Vec2;

    // Every spell of this WP sits in this slice (RazorfenKraulRework.h; ids.yaml reservation `razorfen_kraul`).
    inline constexpr RazorfenKraulRework::IdSlice kSpellSlice = RazorfenKraulRework::kSpellsRamtusk;
    inline constexpr std::uint32_t kSlot = RazorfenKraulRework::BOSS_RAMTUSK;

    enum RamtuskSpells : std::uint32_t
    {
        SPELL_RT_PLANT_LOOK         = kSpellSlice.first + 0,    // 220590 his hands as he plants it (SV 4363, self)
        SPELL_RT_SHOUT_LOOK         = kSpellSlice.first + 1,    // 220591 the war shout at the plant (SV 246, self)
        SPELL_RT_WAR_BANNER         = kSpellSlice.first + 2,    // 220592 planted: the band's damage done (bp 25 / 50)
        SPELL_RT_BANNER_MEND        = kSpellSlice.first + 3,    // 220593 planted: 1% / 2% every 2 s (script heal)
        SPELL_RT_TEAR_OUT           = kSpellSlice.first + 4,    // 220594 a human's 1 s click (npc_spellclick_spells)
        SPELL_RT_HELD               = kSpellSlice.first + 5,    // 220595 normal: the banner on a player's back
        SPELL_RT_HELD_CURSED        = kSpellSlice.first + 6,    // 220596 heroic: the cursed banner (burns, script)
        SPELL_RT_RALLY              = kSpellSlice.first + 7,    // 220597 normal: the party's +10% while it is held
        SPELL_RT_MARK               = kSpellSlice.first + 8,    // 220598 heroic: Mark of the Dead, one per hold
        SPELL_RT_BURN               = kSpellSlice.first + 9,    // 220599 heroic: the cursed banner's burn (script)
        SPELL_RT_RECLAIM            = kSpellSlice.first + 10,   // 220600 Reclaim, the 3 s roar at the holder
        SPELL_RT_WAR_CRY            = kSpellSlice.first + 11,   // 220601 each roar: 4% / 6% to everyone (script)
        SPELL_RT_CHARGE_LOOK        = kSpellSlice.first + 12,   // 220602 the charge streak on him (SV 867)
        SPELL_RT_RECLAIM_HIT        = kSpellSlice.first + 13,   // 220603 a failed pass: 45% / 70% (script hit)
        SPELL_RT_OFF_BALANCE        = kSpellSlice.first + 14,   // 220604 a whiff: +20% damage taken for 4 s
        SPELL_RT_SPEAR_HIT          = kSpellSlice.first + 15,   // 220605 Spear Throw's circle (resolve copy)
        SPELL_RT_SPEAR_LOOK         = kSpellSlice.first + 16,   // 220606 the spear missile (SV 11993)
        SPELL_RT_CLAP_BAR           = kSpellSlice.first + 17,   // 220607 Thunderclap's 2 s wind-up (must land)
        SPELL_RT_CLAP_HIT           = kSpellSlice.first + 18,   // 220608 Thunderclap's circle (resolve copy)
        SPELL_RT_CLAP_SLOW          = kSpellSlice.first + 19,   // 220609 the 4 s slow (the registry's rider)
        SPELL_RT_HEALING_WAVE       = kSpellSlice.first + 20,   // 220610 heroic: the Totemic's 2.5 s bar (kickable)
        SPELL_RT_HEALING_WAVE_HEAL  = kSpellSlice.first + 21,   // 220611 heroic: its 15% heal (script amount)
        SPELL_RT_BANDAGE            = kSpellSlice.first + 22,   // 220612 heroic: his own 2.5 s bandage (kickable)
        SPELL_RT_BANDAGE_HEAL       = kSpellSlice.first + 23,   // 220613 heroic: its 5% heal (script amount)
        SPELL_RT_AXE_LOOK           = kSpellSlice.first + 24,   // 220614 heroic: his axe missile (SV 3962)
        SPELL_RT_AXE_HIT            = kSpellSlice.first + 25,   // 220615 heroic: the axe's circle (resolve copy)
        SPELL_RT_FRENZY             = kSpellSlice.first + 26,   // 220616 heroic: +30% attack speed (Berserker dead)
        SPELL_RT_FIXATE_LOOK        = kSpellSlice.first + 27,   // 220617 heroic: the Berserker's mark on the holder
        SPELL_RT_BERSERKER_SWING    = kSpellSlice.first + 28,   // 220618 heroic: his swing at the holder (script hit)
        // 220619-220649 spare
    };
    inline constexpr std::uint32_t kSpellsUsed = 29;
    static_assert(SPELL_RT_BERSERKER_SWING == kSpellSlice.first + kSpellsUsed - 1, "the spell count matches the list");
    static_assert(SPELL_RT_BERSERKER_SWING <= kSpellSlice.last, "Ramtusk's spells must stay in his slice");

    // The held banner by difficulty (heroic: the cursed one).
    constexpr std::uint32_t HeldSpell(bool heroic)
    {
        return heroic ? std::uint32_t(SPELL_RT_HELD_CURSED) : std::uint32_t(SPELL_RT_HELD);
    }

    // The units (RazorfenKraulRework.h). 301888 stays spare.
    inline constexpr std::uint32_t NPC_BANNER = RazorfenKraulRework::NPC_WAR_BANNER;
    static_assert(NPC_BANNER == 301885 && RazorfenKraulRework::NPC_TOTEMIC == 301886
        && RazorfenKraulRework::NPC_BERSERKER == 301887, "D4's creature ids");
    // The two Spearhide spawns (creature guids): A throws first; B is hidden on heroic, the Totemic stands there.
    inline constexpr std::uint32_t kSpearhideGuidA = 87387;
    inline constexpr std::uint32_t kSpearhideGuidB = 87388;

    // Registry tags: drill row 5's block (handoff section 3.9, 790-799; G1's `razorfen-kraul-shapes` row 5 draws the
    // same numbers: kRfkTagRt* in BM MechanicDrill.h), so the live fight posts the same number for the same mechanic
    // (rule 29). 790, 793 and 794 are the drill's own judges: live, the Berserker's catch is his scripted swing, the
    // Reclaim cut is the `reclaim` log line (and the bots' Pass) and the charge is a scripted move with no shape.
    enum RamtuskTags : std::uint32_t
    {
        TAG_RT_CATCH    = 790,  // drill only: the Berserker catching the holder
        TAG_RT_SPEAR    = 791,  // Spear Throw (and the heroic axe), 5 yd at the holder's feet (both)
        TAG_RT_CLAP     = 792,  // Thunderclap, 10 yd on him (both)
        TAG_RT_RECLAIM  = 793,  // drill only: the Reclaim's cast cut
        TAG_RT_CHARGE   = 794,  // drill only: the charge at the holder (reported)
        TAG_RT_RETAKE   = 795,  // the planted banner's held 1 s Soak (both: the ClickJob's Soak)
    };
    inline constexpr std::uint32_t kTagFirst = 790;
    inline constexpr std::uint32_t kTagLast = 799;

    struct RamtuskDrillTag
    {
        std::uint32_t tag;
        char const* drillName;
        bool live;          // a live fight posts it (rule 29)
    };
    // Named apart from RazorfenKraulRework::kDrillTagBlock (both namespaces are open in the script).
    inline constexpr std::array<RamtuskDrillTag, 6> kRamtuskDrillTags{ {
        { TAG_RT_CATCH, "kRfkTagRtCatch", false },
        { TAG_RT_SPEAR, "kRfkTagRtSpear", true },
        { TAG_RT_CLAP, "kRfkTagRtClap", true },
        { TAG_RT_RECLAIM, "kRfkTagRtReclaim", false },
        { TAG_RT_CHARGE, "kRfkTagRtCharge", false },
        { TAG_RT_RETAKE, "kRfkTagRtRetake", true },
    } };

    // The kit latches' bar ids (DungeonKit::BarLatch, rule 86): his latch runs Reclaim, Thunderclap and the heroic
    // bandage; the Totemic's own latch its Healing Wave.
    enum RamtuskBars : std::uint32_t
    {
        BAR_RT_RECLAIM  = 1,
        BAR_RT_CLAP     = 2,
        BAR_RT_BANDAGE  = 3,
        BAR_RT_WAVE     = 4,
    };

    // creature_text 4420 (rev_overlord_ramtusk_razorfen_kraul.sql; DT overlord_ramtusk.py TEXTS renders groups 1-7).
    // Group 0 is the stock yell (BroadcastText 6178, sound 5812), kept and spoken at a reclaim.
    enum RamtuskTexts : std::uint8_t
    {
        YELL_RT_VICTORY         = 0,    // stock: "Victory! For Agamaggan!" (he takes the banner back)
        YELL_RT_AGGRO           = 1,    // "Raise the banner! Razorfen, to me!"
        EMOTE_RT_RECLAIM        = 2,    // "%s wants his banner back, $N!" (type 41)
        YELL_RT_WHIFF           = 3,    // "Hold still, thief!"
        YELL_RT_DEATH           = 4,    // "The banner... do not let it fall..."
        YELL_RT_SPEARHIDE_DOWN  = 5,    // heroic, D4's draft: he throws his own axes
        YELL_RT_TOTEMIC_DOWN    = 6,    // heroic, D4's draft: he binds his own wounds
        YELL_RT_BERSERKER_DOWN  = 7,    // heroic, D4's draft: he frenzies
    };
    inline constexpr std::uint8_t kTextCount = 8;

    // ----------------------------------------------------------------------------------------------------------------
    // Tuning (Build spec S:690-719; percents of the reference row: normal level 27 1,644 / 1,655, heroic 4,120 / 4,110)
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        inline constexpr std::uint32_t kWarningFloorMs = 1500;     // rule 53: warnings at least 1.5 s

        // RT1 the War Banner. Planted at the pull beside him (a clean floor spot this near), after a failed Reclaim
        // where he stands, and where a holder dies. Planted: the band deals 25% / 50% more and regains 1% / 2% of its
        // health every 2 s. Taken by a 1 s click (humans) or a 1 s Soak (bots, 3 yd; ruling 35: both for everyone).
        inline constexpr float kPlantNearYd = 4.f;
        inline constexpr float kPlantSearchYd = 6.f;
        inline constexpr NH<float> kPlantedDamagePct{ 25.f, 50.f };
        // s10 R4 A (rule 20): normal about 150 health a second on him (0.625% of 48,000 every 2 s = 300 a tick), so
        // a failed take costs the bots time, not the kill (was the spec's 1%, 240 a second over their 216 DPS).
        inline constexpr NH<float> kMendPct{ 0.625f, 2.f };
        inline constexpr std::uint32_t kMendEveryMs = 2000;
        inline constexpr std::uint32_t kTearOutMs = 1000;           // the click's cast (DT pins it)
        inline constexpr std::uint32_t kSoakDwellMs = 1000;
        inline constexpr float kSoakYd = 3.f;
        inline constexpr float kClickUseYd = 10.f;                  // a completed click counts within this (2D)
        // Held. Normal: the party deals 10% more (gone on heroic, ruling 19). Heroic: the holder burns 2% a second
        // plus 0.25% per Mark of the Dead; each hold leaves a Mark (no cap: the client counter tops at 255, logged).
        // s10 R5 B (rule 20): Marks stay uncapped, 0.25% per Mark (was the spec's 1%) so the bots' about 8 holds a
        // player stay survivable: the eighth 6 s hold costs 22.5% (was 54%).
        inline constexpr float kRallyPct = 10.f;
        inline constexpr float kBurnBasePct = 2.f;
        inline constexpr float kBurnPerMarkPct = 0.25f;
        inline constexpr std::uint32_t kBurnTickMs = 1000;
        inline constexpr std::uint32_t kMarkCeiling = 255;
        // A throw (a human cancels the held aura; the bots' Pass moves it): to a friend within 30 yd; a new holder
        // cannot throw for 3 s (a cancel inside it puts the banner back on them).
        inline constexpr float kPassRangeYd = 30.f;
        inline constexpr std::uint32_t kNoThrowMs = 3000;

        // RT2 Reclaim: every 12 s while it is held (heroic with the Berserker dead: 9 s), the first 12 s after a take.
        // A 3 s roar at the holder (must land), War Cry 4% / 6% to everyone with it, then the charge at that player:
        // still holding, 45% / 70% and Weakened, he takes the banner and plants it where he stands; passed, he whiffs
        // and is Off Balance 4 s (+20% taken).
        inline constexpr std::uint32_t kReclaimCastMs = 3000;
        inline constexpr std::uint32_t kReclaimEveryMs = 12000;
        inline constexpr std::uint32_t kReclaimFrenzyMs = 9000;
        inline constexpr NH<float> kReclaimPct{ 45.f, 70.f };
        inline constexpr NH<float> kWarCryPct{ 4.f, 6.f };
        inline constexpr std::uint32_t kOffBalanceMs = 4000;
        inline constexpr float kOffBalancePct = 20.f;
        inline constexpr float kChargeSpeed = 30.f;                 // yd/s: the room's 79 yd in 2.6 s
        inline constexpr float kChargeRayYd = 80.f;                 // the navmesh raycast (W24)
        inline constexpr float kChargeReachYd = 5.f;                // the hit lands within this of the target

        // RT3 Spear Throw: every 8 s from 8 s, one Spearhide in turn (a dead one throws nothing on normal; heroic, the
        // one Spearhide, then his axe), a 5 yd circle at the holder's feet (planted: a random player), 2 s, 30% / 50%
        // and Weakened.
        inline constexpr std::uint32_t kSpearFirstMs = 8000;
        inline constexpr std::uint32_t kSpearEveryMs = 8000;
        inline constexpr std::uint32_t kSpearWarnMs = 2000;
        inline constexpr float kSpearYd = 5.f;
        inline constexpr NH<float> kSpearPct{ 30.f, 50.f };

        // RT4 Thunderclap: every 15 s from 8 s, a 2 s wind-up, 10 yd on him: 30% / 50%, Weakened and a 4 s slow.
        inline constexpr std::uint32_t kClapFirstMs = 8000;
        inline constexpr std::uint32_t kClapEveryMs = 15000;
        inline constexpr std::uint32_t kClapWarnMs = 2000;
        inline constexpr float kClapYd = 10.f;
        inline constexpr NH<float> kClapPct{ 30.f, 50.f };
        inline constexpr std::uint32_t kSlowMs = 4000;

        // RT5 heroic, the war band. The Totemic: Healing Wave, 2.5 s, every 10 s from 6 s, the lowest of the band 15%
        // (kickable). The Berserker: fixates the holder, 30% a swing, 50% faster under half health.
        inline constexpr std::uint32_t kWaveCastMs = 2500;
        inline constexpr std::uint32_t kWaveFirstMs = 6000;
        inline constexpr std::uint32_t kWaveEveryMs = 10000;
        inline constexpr float kWaveHealPct = 15.f;
        inline constexpr float kSwingPct = 30.f;
        inline constexpr std::uint32_t kSwingMs = 2000;
        inline constexpr float kSwingFastBelowPct = 50.f;
        inline constexpr float kSwingFasterPct = 50.f;              // 50% faster: 2,000 / 1.5 = 1,333 ms
        inline constexpr float kSwingReachYd = 5.f;
        // RT6 heroic, the fallen's jobs: an axe (the spear's circle) every 8 s; a bandage, 2.5 s, 5% every 10 s
        // (kickable); a frenzy, +30% attack speed and Reclaim every 9 s.
        inline constexpr std::uint32_t kBandageCastMs = 2500;
        inline constexpr std::uint32_t kBandageEveryMs = 10000;
        inline constexpr float kBandagePct = 5.f;
        inline constexpr float kFrenzyHastePct = 30.f;
        // The Berserker's spot beside him at the pull (a clean floor spot this near).
        inline constexpr float kBandNearYd = 5.f;

        inline constexpr std::uint32_t kRetryMs = 1000;            // rule 15: nobody to aim at
        inline constexpr std::uint32_t kPollMs = 1000;             // the band's buffs, the band summon (heroic)

        static_assert(kReclaimCastMs >= kWarningFloorMs, "Reclaim's bar is at least 1.5 s (rule 53)");
        static_assert(kSpearWarnMs >= kWarningFloorMs && kClapWarnMs >= kWarningFloorMs, "warnings at least 1.5 s");
        static_assert(kWaveCastMs >= kWarningFloorMs && kBandageCastMs >= kWarningFloorMs, "kick windows at 1.5 s");
        static_assert(kNoThrowMs <= kReclaimEveryMs - kReclaimCastMs, "a catcher can still pass before the next roar");
        static_assert(kNoThrowMs <= kReclaimFrenzyMs - kReclaimCastMs, "and under the frenzy");
    }

    // ----------------------------------------------------------------------------------------------------------------
    // RT1 the banner
    // ----------------------------------------------------------------------------------------------------------------

    // The band's damage multiplier for the registry and script percents (the aura covers their melee).
    constexpr float DamageMult(bool planted, bool heroic)
    {
        return planted ? 1.f + Tune::kPlantedDamagePct(heroic) / 100.f : 1.f;
    }

    // Heroic: the holder's burn per second.
    constexpr float BurnPct(std::uint32_t marks)
    {
        return Tune::kBurnBasePct + Tune::kBurnPerMarkPct * float(marks);
    }

    // A hold of `seconds` costs this much (the spec's "holds of about 6 sec cost 12%, 18%, 24%").
    constexpr float HoldCostPct(std::uint32_t marks, std::uint32_t seconds)
    {
        return BurnPct(marks) * float(seconds);
    }

    // A holder may throw after the 3 s hold.
    constexpr bool CanThrow(std::uint64_t heldMs)
    {
        return heldMs >= Tune::kNoThrowMs;
    }

    // One poll of the holder. `prev`: last poll's holder (0: none); `holders`: the players with the held aura now (in
    // the fight's order); `prevAlive`, `prevInMap`: the last holder's state now.
    enum class HolderKind : std::uint8_t
    {
        None,       // nobody held it and nobody holds it
        Same,       // the same player still holds it
        Taken,      // nobody held it, someone holds it now (a take the script did not see: a GM)
        Passed,     // another player holds it now (the bots' Pass, a GM move)
        Thrown,     // the holder lost it alive and nobody has it: a human's cancel (the throw)
        Died,       // the holder died: planted where they fell
        Gone,       // the holder left the fight (a log out, a map change): planted where they were
    };

    struct HolderStep
    {
        HolderKind kind = HolderKind::None;
        std::uint64_t holder = 0;               // the holder after this poll (0: none)
        std::vector<std::uint64_t> extra;       // more than one holder: strip these (keep the first)
    };

    inline HolderStep StepHolder(std::uint64_t prev, std::vector<std::uint64_t> const& holders, bool prevAlive,
        bool prevInMap)
    {
        HolderStep out;
        std::uint64_t now = 0;
        if (!holders.empty())
        {
            // the previous holder wins a tie (a stale copy elsewhere is the extra)
            bool const prevHolds = prev && std::find(holders.begin(), holders.end(), prev) != holders.end();
            now = prevHolds ? prev : holders.front();
            for (std::uint64_t h : holders)
                if (h != now)
                    out.extra.push_back(h);
        }
        out.holder = now;
        if (!prev)
        {
            out.kind = now ? HolderKind::Taken : HolderKind::None;
            return out;
        }
        if (now == prev)
            out.kind = HolderKind::Same;
        else if (now)
            out.kind = HolderKind::Passed;
        else if (!prevInMap)
            out.kind = HolderKind::Gone;
        else if (!prevAlive)
            out.kind = HolderKind::Died;
        else
            out.kind = HolderKind::Thrown;
        return out;
    }

    // A human throw's catcher when no friend is selected, and the order the bots' Pass ranks in: in range and not the
    // holder; heroic the fewest Marks first; then not slowed (Thunderclap's slow is the worst thing to carry into a
    // Reclaim); then the farthest from Ramtusk.
    struct CatchCandidate
    {
        std::uint64_t id = 0;
        std::uint32_t marks = 0;
        bool slowed = false;
        bool inRange = false;
        float fromBossYd = 0.f;
    };

    inline std::optional<std::size_t> PickCatcher(std::vector<CatchCandidate> const& cands, std::uint64_t holder,
        bool heroic)
    {
        std::optional<std::size_t> best;
        auto better = [heroic](CatchCandidate const& a, CatchCandidate const& b)
        {
            if (heroic && a.marks != b.marks)
                return a.marks < b.marks;
            if (a.slowed != b.slowed)
                return !a.slowed;
            return a.fromBossYd > b.fromBossYd;
        };
        for (std::size_t i = 0; i < cands.size(); ++i)
        {
            CatchCandidate const& c = cands[i];
            if (!c.inRange || c.id == holder)
                continue;
            if (!best || better(c, cands[*best]))
                best = i;
        }
        return best;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // RT2 Reclaim
    // ----------------------------------------------------------------------------------------------------------------

    constexpr std::uint32_t ReclaimEveryMs(bool heroic, bool berserkerDead)
    {
        return heroic && berserkerDead ? Tune::kReclaimFrenzyMs : Tune::kReclaimEveryMs;
    }

    // The roar landed: a hit if its target still holds the banner; anything else (passed, thrown, dropped) whiffs.
    constexpr bool ReclaimHits(std::uint64_t target, std::uint64_t holderNow)
    {
        return target != 0 && holderNow == target;
    }

    // R-1-A m3: he charges only at a target standing on his floor (inside the room's box and z band, and clean of the
    // open drops); otherwise no charge: the Reclaim lands where he stands (a hit plants the banner there), as for a
    // target that is gone.
    constexpr bool ChargeAllowed(bool inRoom, bool clean)
    {
        return inRoom && clean;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // RT3 Spear Throw (and the heroic axe)
    // ----------------------------------------------------------------------------------------------------------------

    enum class Thrower : std::uint8_t
    {
        None,       // normal: this turn's Spearhide is dead (it throws nothing)
        SpearhideA,
        SpearhideB,
        Axe,        // heroic: the Spearhide is dead, Ramtusk throws an axe
    };

    // Normal: A and B in turn. Heroic: one Spearhide (A; B is hidden), his axe once it is dead.
    constexpr Thrower NextThrower(bool heroic, std::uint32_t turn, bool aliveA, bool aliveB)
    {
        if (heroic)
            return aliveA ? Thrower::SpearhideA : Thrower::Axe;
        if (turn % 2 == 0)
            return aliveA ? Thrower::SpearhideA : Thrower::None;
        return aliveB ? Thrower::SpearhideB : Thrower::None;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // RT5 the war band
    // ----------------------------------------------------------------------------------------------------------------

    struct BandMember
    {
        std::uint64_t id = 0;
        float healthPct = 100.f;
        bool alive = true;
    };

    // Healing Wave's target: the living member with the lowest health percent (first in order on a tie); none when
    // everyone is whole.
    inline std::optional<std::size_t> PickLowest(std::vector<BandMember> const& band)
    {
        std::optional<std::size_t> best;
        for (std::size_t i = 0; i < band.size(); ++i)
        {
            if (!band[i].alive || band[i].healthPct >= 100.f)
                continue;
            if (!best || band[i].healthPct < band[*best].healthPct)
                best = i;
        }
        return best;
    }

    // The Berserker's swing period: 50% faster under half health.
    constexpr std::uint32_t SwingMs(float healthPct)
    {
        return healthPct < Tune::kSwingFastBelowPct
            ? std::uint32_t(float(Tune::kSwingMs) / (1.f + Tune::kSwingFasterPct / 100.f))
            : Tune::kSwingMs;
    }

    // RB-17: a beat is never starved: max(due + period, now + period / 2).
    constexpr std::uint64_t NextBeat(std::uint64_t due, std::uint64_t now, std::uint64_t period)
    {
        return std::max(due + period, now + period / 2);
    }
}

#endif
