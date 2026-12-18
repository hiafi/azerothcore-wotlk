/*
 * mod-dungeon-bosses, Maraudon D6: Rotgrip (13596), pure half (no engine headers; tests/mara_rotgrip_test.cpp). Build
 * spec docs/dungeons/maraudon-rework.md "Rotgrip" (S:1069-1236, Build spec 1200-1236), handoff section 3.5 D6 digest,
 * 3.6, 3.8, 3.9 (G1 row 6), 3.11 (P1 BarLatch, P3 KillOrderBook, P5 PuddleField) and section 10 (#27 A: a taunt holds
 * him 6 s; the healer steers him). Engine half: boss_rotgrip_rework.cpp.
 *
 *   Spells    the WP's ids, inside kSpellsRotgrip (222620-222689), declared in apps/dbc-tools
 *             source/npcs/maraudon/rotgrip.py at the same offsets (lib/test_mara_rotgrip.py pins both sides)
 *   Tags      G1-TAGS-READY.txt's numbers for the same mechanics (1300-1303); 1304-1319 free
 *   Tune      every percent and cadence (rule 24)
 *
 *   Creatures kCreaturesRotgrip 302070-302075: 302070 a Blood Slick's look (a flat helper on CDI 90980), 302071 the
 *             Young Rotjaw (heroic only, npc_young_rotjaw)
 *
 * Frame as MaraudonRework.h: +x north, +y west; the room is ArenaFor(kSlot) (40 yd round his ruling 3 point); every
 * random pick goes through the floor filter (MaraudonShared.h, rule 133).
 *
 * The rules this header owns (each host-tested):
 *   Blood Scent      his target is the player with the most Bleeding stacks; a tie goes to his current target; with
 *                    nobody bleeding he follows threat. A taunt holds him on the taunter for 6 s whatever the stacks
 *                    say (section 10 #27 A).
 *   Bleeding         1.5% (heroic 3%) of the reference row a stack every 3 s, no duration; 10 stacks at most on
 *                    normal; heroic has no design cap (the client counter's 255 is the ceiling, logged; RB-121).
 *   Stitched Shut    a player above 90% health standing outside every Blood Slick loses one stack a second.
 *   Blood Slick      4 yd where blood spilled (Puncture under his target, Snap under each victim); 30 s, heroic for the
 *                    whole fight and 1 yd wider each Thrash (a ceiling radius, logged); no wound closes inside one; he
 *                    (and a Young Rotjaw) is Frenzied while his body touches one; heroic adds a Blood Frenzy stack a
 *                    second in blood (5% each; the 255 ceiling, logged), all lost when he leaves.
 *   Snap             every 12 s, first at 8 s: a 2 s bar, then a 90 degree 12 yd cone at a random player (the tank
 *                    included): 40% (heroic 70%) and 2 (3) Bleeding stacks, a slick under each victim; no Weakened
 *                    (the stacks stand in for it).
 *   Thrash           every 20 s: 6% (heroic 12%) to everyone in the fight and a stack each.
 *   Fatal Bite       when a player is at or below 35%: the emote and a 3 s mark on the lowest; it lands only if that
 *                    player is still at or below 35%: 50% (heroic 150%) and he heals 5% (10%); 15 s apart.
 *   Young Rotjaw     heroic: each Puncture slick calls one at its edge (5,000 health, the same targeting rule, a stack
 *                    a bite every 6 s, no slicks); the kill order puts them above him.
 */

#ifndef MOD_DUNGEON_BOSSES_MARAUDON_ROTGRIP_LOGIC_H
#define MOD_DUNGEON_BOSSES_MARAUDON_ROTGRIP_LOGIC_H

#include "MaraudonRework.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>
#include <vector>

namespace Rotgrip
{
    // Every spell of this WP sits in this slice (MaraudonRework.h; ids.yaml reservation `maraudon`).
    inline constexpr MaraudonRework::IdSlice kSpellSlice = MaraudonRework::kSpellsRotgrip;
    inline constexpr MaraudonRework::IdSlice kTagBlock = MaraudonRework::kDrillTagsRotgrip;
    inline constexpr MaraudonRework::IdSlice kCreatureSlice = MaraudonRework::kCreaturesRotgrip;
    inline constexpr std::uint32_t kSlot = MaraudonRework::SLOT_ROTGRIP;
    inline constexpr std::uint32_t kEntry = MaraudonRework::NPC_ROTGRIP;
    inline constexpr char kKey[] = "rotgrip";               // the log key and `.dbtest mara rotgrip`
    inline constexpr char kRotjawScriptName[] = "npc_young_rotjaw";

    // SPELL_<NAME> = kSpellSlice.first + n (rotgrip.py names the same ids).
    enum RotgripSpells : std::uint32_t
    {
        SPELL_BLEEDING          = kSpellSlice.first + 0,    // the stack (script-set count; SV 12808 on the chest)
        SPELL_BLEED_TICK        = kSpellSlice.first + 1,    // a stack's 3 s tick: a script hit (Nature, rule 2)
        SPELL_PUNCTURE          = kSpellSlice.first + 2,    // the bite look on his target (SV 372)
        SPELL_SNAP_BAR          = kSpellSlice.first + 3,    // the 2 s bar (not kickable; the registry lands it)
        SPELL_SNAP_HIT          = kSpellSlice.first + 4,    // the cone: resolve copy (Physical), tag 1301
        SPELL_THRASH            = kSpellSlice.first + 5,    // the pulse on everyone: a script hit (Nature)
        SPELL_THRASH_LOOK       = kSpellSlice.first + 6,    // the ring on him (SV 1508)
        SPELL_FRENZIED          = kSpellSlice.first + 7,    // in blood: +25% damage done, attacks faster (SV 870)
        SPELL_BLOOD_FRENZY      = kSpellSlice.first + 8,    // heroic: +5% damage done a stack, a second in blood
        SPELL_FATAL_BITE_MARK   = kSpellSlice.first + 9,    // the 3 s mark on the lowest player (heal them)
        SPELL_FATAL_BITE        = kSpellSlice.first + 10,   // the lunge: a script hit (Nature), SV 250
        SPELL_FATAL_BITE_HEAL   = kSpellSlice.first + 11,   // his heal at a landed bite (script base point)
        SPELL_ROTJAW_BITE       = kSpellSlice.first + 12,   // a Young Rotjaw's bite look (SV 372)
    };
    inline constexpr std::uint32_t kSpellsUsed = 13;
    static_assert(SPELL_ROTJAW_BITE <= kSpellSlice.last, "Rotgrip's spells leave his slice");
    static_assert(SPELL_ROTJAW_BITE - kSpellSlice.first + 1 == kSpellsUsed, "kSpellsUsed");

    // NPC_<NAME> = kCreatureSlice.first + n.
    enum RotgripCreatures : std::uint32_t
    {
        NPC_BLOOD_SLICK         = kCreatureSlice.first + 0,     // 302070: a slick's look (CDI 90980), a flat helper
        NPC_YOUNG_ROTJAW        = kCreatureSlice.first + 1,     // 302071: heroic only (npc_young_rotjaw)
    };
    static_assert(NPC_YOUNG_ROTJAW <= kCreatureSlice.last, "Rotgrip's creatures leave his slice");

    // TAG_<NAME> = kTagBlock.first + n: G1-TAGS-READY.txt's numbers (drill row 6, cycle 5).
    enum RotgripTags : std::uint32_t
    {
        TAG_SLICK               = kTagBlock.first + 0,  // 1300 Blood Slick (gated(2); live: the PuddleField zone)
        TAG_SNAP                = kTagBlock.first + 1,  // 1301 Snap (gated; live: the registry cone)
        TAG_ROTJAW              = kTagBlock.first + 2,  // 1302 H a Young Rotjaw still standing (group; drill only,
                                                        //      the live fight logs it on the `rotjaw` line)
        TAG_SCENT               = kTagBlock.first + 3,  // 1303 Blood Scent turn / taunt hold, Fatal Bite mark
                                                        //      (live-only: a log tag)
    };
    static_assert(TAG_SCENT <= kTagBlock.last, "Rotgrip's tags leave his block");

    // creature_text groups (rotgrip.py TEXTS; the rev renders them). Boss emotes (type 41).
    enum RotgripTexts : std::uint8_t
    {
        TEXT_AGGRO              = 0,    // "%s tastes the water and turns toward you."
        TEXT_TURN               = 1,    // "%s turns on the bloodiest."
        TEXT_FATAL_BITE         = 2,    // "%s smells the dying. Heal them!"
        TEXT_FIRST_ROTJAW       = 3,    // heroic, the first Young Rotjaw (reworded: a boss emote starts with %s)
    };

    // `.dbtest mara rotgrip <subcommand>` (DoAction / GetData on the boss AI).
    enum RotgripTestActions : std::int32_t
    {
        ACTION_TEST_PUNCTURE    = 1,
        ACTION_TEST_SNAP        = 2,
        ACTION_TEST_THRASH      = 3,
        ACTION_TEST_FATAL_BITE  = 4,    // the roar and the mark on the lowest player, whatever their health
        ACTION_TEST_ROTJAW      = 5,    // a Young Rotjaw at his target's slick (any difficulty)
    };
    enum RotgripTestData : std::uint32_t
    {
        DATA_TEST_ENGAGED       = 1,
        DATA_TEST_SLICKS        = 2,
        DATA_TEST_ROTJAWS       = 3,
    };

    // The visual picks (VISUALS-REPORT "Per-boss id constants" ROTGRIP; handoff section 3.10). WP-V's _visuals.py owns
    // the ids (a Shared-file request in the D6 report); rotgrip.py names the same numbers.
    namespace Visual
    {
        inline constexpr std::uint32_t kBodyDisplay = 13589;    // BODY_CDI, stock (albino crocodile)
        inline constexpr std::uint32_t kWhelpDisplay = 2996;    // WHELP_CDI, the Young Rotjaw
        inline constexpr std::uint32_t kBleed = 12808;          // BLEED, Jaws of Death's chest State
        inline constexpr std::uint32_t kBite = 372;             // Puncture 15976's flash (Puncture, the Rotjaw bite)
        inline constexpr std::uint32_t kFatalBite = 250;        // Fatal Bite 16495's
        inline constexpr std::uint32_t kThrash = 1508;          // THRASH, Sprint_Cast_Base (about a 7 yd ring)
        inline constexpr std::uint32_t kFrenzy = 870;           // FRENZY, the red tint State
        inline constexpr std::uint32_t kPoolDisplay = 90980;    // POOL_CDI, the Dire Maul blood pool (minted)
        // The pool's blood fills about radius 4.5 at scale 1 (R-1-LOOT M4: the m2's quad is a rotated 9.08 yd square,
        // the blood's edge at 0.82-0.90 of the half-side, and its bone scale grows 1.0 to 1.41 over each 10 s Stand
        // loop, so r / 4.5 draws 0.82 to 1.17 of the slick; r / 3.3 overdrew 1.13 to 1.6). Live-only check.
        inline constexpr float kPoolQuadRadius = 4.5f;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Tune
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        using MaraudonRework::NH;

        inline constexpr std::uint32_t kWarnFloorMs = MaraudonRework::kWarnFloorMs;     // rule 7
        inline constexpr NH<std::uint32_t> kHealth = MaraudonRework::Health::kRotgrip;
        inline constexpr std::uint32_t kRotjawHealth = 5000;        // heroic only (section 3.6)

        // Blood Scent: the poll, the taunt hold (section 10 #27 A), the turn emote's spacing.
        inline constexpr std::uint32_t kScentPollMs = 250;
        inline constexpr std::uint32_t kTauntHoldMs = 6000;
        inline constexpr std::uint32_t kTurnEmoteGapMs = 6000;

        // Bleeding.
        inline constexpr NH<float> kBleedPctPerStack{ 1.5f, 3.f };  // of the reference row, every tick
        inline constexpr std::uint32_t kBleedTickMs = 3000;
        inline constexpr NH<std::uint32_t> kBleedCap{ 10, 0 };      // 0: none (heroic)
        inline constexpr std::uint32_t kBleedCeiling = 255;         // the spell's CumulativeAura (RB-121)
        inline constexpr std::uint32_t kReassertMs = 1000;          // rule 25: the counter set from script

        // Stitched Shut.
        inline constexpr float kStitchAbovePct = 90.f;
        inline constexpr std::uint32_t kStitchEveryMs = 1000;
        inline constexpr std::uint32_t kStitchStacks = 1;

        // Puncture.
        inline constexpr std::uint32_t kPunctureEveryMs = 6000;
        inline constexpr std::uint32_t kPunctureStacks = 1;
        inline constexpr std::uint32_t kRetryMs = 1000;             // rule 15: not in reach, again in 1 s

        // Blood Slick.
        inline constexpr float kSlickRadiusYd = 4.f;
        inline constexpr NH<std::uint32_t> kSlickLifeMs{ 30000, 0 };    // 0: the whole fight (heroic)
        inline constexpr std::uint32_t kSlickArmMs = 0;             // spilled at once (no warning, spec)
        inline constexpr NH<float> kSlickGrowPerThrashYd{ 0.f, 1.f };
        inline constexpr float kSlickRadiusCeilingYd = 25.f;        // RB-121: no design cap; logged when met
        inline constexpr std::uint32_t kSlickCeiling = 60;          // live slicks: the oldest ends early, logged

        // Frenzied (in blood) and the heroic Blood Frenzy.
        inline constexpr float kFrenziedDamagePct = 25.f;
        inline constexpr float kFrenziedHastePct = 25.f;            // "attacks faster" (designer question)
        inline constexpr std::uint32_t kFrenzyStepMs = 1000;
        inline constexpr float kBloodFrenzyPct = 5.f;               // a stack, heroic
        inline constexpr std::uint32_t kBloodFrenzyCeiling = 255;   // the spell's CumulativeAura (RB-121)

        // Snap.
        inline constexpr std::uint32_t kSnapFirstMs = 8000;
        inline constexpr std::uint32_t kSnapEveryMs = 12000;
        inline constexpr std::uint32_t kSnapCastMs = 2000;
        inline constexpr float kSnapArcDeg = 90.f;
        inline constexpr float kSnapLengthYd = 12.f;
        inline constexpr NH<float> kSnapPct{ 40.f, 70.f };
        inline constexpr NH<std::uint32_t> kSnapStacks{ 2, 3 };

        // Thrash.
        inline constexpr std::uint32_t kThrashEveryMs = 20000;
        inline constexpr NH<float> kThrashPct{ 6.f, 12.f };
        inline constexpr std::uint32_t kThrashStacks = 1;
        inline constexpr float kThrashYd = 60.f;                    // everyone in the fight (the room is 40 yd)

        // Fatal Bite.
        inline constexpr float kFatalBiteAtPct = 35.f;
        inline constexpr std::uint32_t kFatalBiteWarnMs = 3000;
        inline constexpr std::uint32_t kFatalBiteGapMs = 15000;     // roar to roar
        inline constexpr NH<float> kFatalBitePct{ 50.f, 150.f };
        inline constexpr NH<float> kFatalBiteHealPct{ 5.f, 10.f };  // of his maximum health
        inline constexpr float kFatalBiteHealUntilPct = 60.f;       // the bots' HealUntilEntry on the mark

        // Young Rotjaw (heroic).
        inline constexpr std::uint32_t kRotjawBiteMs = 6000;
        inline constexpr std::uint32_t kRotjawBiteStacks = 1;
        inline constexpr std::uint32_t kRotjawCeiling = 40;         // RB-121: no design cap; past it none, logged
        inline constexpr std::uint32_t kRotjawLogEvery = 5;
        inline constexpr std::uint32_t kRotjawCorpseMs = 3000;

        // The kill order (KT-MAR's KillOrderBook): the Young Rotjaws above him, the nearest him first.
        inline constexpr std::uint8_t kOrderTop = 5;
        inline constexpr std::uint8_t kOrderFloor = 1;
        inline constexpr std::uint32_t kOrderPeriodMs = 1000;

        // Rule 108's switch: draw the floor circles (section 7 #32 A: the GM water check ticked Rotgrip's shallows).
        inline constexpr bool kDrawFloorMarkers = true;

        static_assert(kSnapCastMs >= kWarnFloorMs, "Snap's warning is under the floor (rule 7)");
        static_assert(kFatalBiteWarnMs >= kWarnFloorMs, "Fatal Bite's warning is under the floor (rule 7)");
        static_assert(kSnapCastMs < kSnapEveryMs, "Snap's bar overlaps the next one");
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Rules
    // ----------------------------------------------------------------------------------------------------------------

    // The next time a beat is due after `due` fired at `now` (never in the past; RFD and Gnomeregan's argument order).
    constexpr std::uint64_t NextDue(std::uint64_t due, std::uint32_t period, std::uint64_t now)
    {
        std::uint64_t next = due + period;
        if (next <= now)
            next = now + period;
        return next;
    }

    // Blood Scent: the candidate with the most stacks (raw guids); a tie with the current target keeps him, other ties
    // go to the first listed. 0: nobody bleeds (he follows threat).
    using ScentCandidate = std::pair<std::uint64_t, std::uint32_t>;     // (guid, stacks)

    inline std::uint64_t BloodScentPick(std::vector<ScentCandidate> const& candidates, std::uint64_t current)
    {
        std::uint64_t best = 0;
        std::uint32_t most = 0;
        for (ScentCandidate const& c : candidates)
        {
            if (!c.first || !c.second)
                continue;
            if (c.second > most || (c.second == most && c.first == current))
            {
                best = c.first;
                most = c.second;
            }
        }
        return best;
    }

    // A taunt holds him on the taunter until `untilMs`.
    constexpr bool TauntHolds(std::uint64_t nowMs, std::uint64_t untilMs)
    {
        return nowMs < untilMs;
    }

    // The stack limit: 10 on normal; heroic none (the ceiling).
    constexpr std::uint32_t BleedLimit(bool heroic)
    {
        return Tune::kBleedCap(heroic) ? Tune::kBleedCap(heroic) : Tune::kBleedCeiling;
    }

    // `current` plus `add` stacks, at most the limit.
    constexpr std::uint32_t AddStacks(std::uint32_t current, std::uint32_t add, bool heroic)
    {
        return std::min<std::uint32_t>(BleedLimit(heroic), current + add);
    }

    // A tick's percent of the reference row for `stacks`.
    constexpr float BleedTickPct(bool heroic, std::uint32_t stacks)
    {
        return Tune::kBleedPctPerStack(heroic) * float(stacks);
    }

    // Stitched Shut: the wounds close (a stack a second) above 90% health, outside every slick.
    constexpr bool StitchCloses(float healthPct, bool inSlick)
    {
        return healthPct > Tune::kStitchAbovePct && !inSlick;
    }

    // A slick's end: normal 30 s; heroic never.
    constexpr bool SlickEnds(std::uint64_t ageMs, bool heroic)
    {
        return Tune::kSlickLifeMs(heroic) && ageMs >= Tune::kSlickLifeMs(heroic);
    }

    // A slick's radius after `thrashes` Thrashes since it spilled (heroic grows; never past the ceiling).
    constexpr float SlickRadius(bool heroic, std::uint32_t thrashes)
    {
        return std::min(Tune::kSlickRadiusCeilingYd, Tune::kSlickRadiusYd
            + Tune::kSlickGrowPerThrashYd(heroic) * float(thrashes));
    }

    constexpr bool SlickOverCeiling(std::uint32_t live)
    {
        return live >= Tune::kSlickCeiling;
    }

    // A unit whose body (a circle of `bodyYd`) touches a slick is in blood. Slicks as (x, y, radius).
    struct SlickCircle
    {
        float x = 0.f;
        float y = 0.f;
        float radius = 0.f;
    };

    inline bool TouchesSlick(float x, float y, float bodyYd, std::vector<SlickCircle> const& slicks)
    {
        for (SlickCircle const& s : slicks)
        {
            float const reach = s.radius + std::max(0.f, bodyYd);
            float const dx = x - s.x;
            float const dy = y - s.y;
            if (dx * dx + dy * dy <= reach * reach)
                return true;
        }
        return false;
    }

    // The Blood Frenzy stacks after one more second in blood (heroic), never past the ceiling.
    constexpr std::uint32_t NextBloodFrenzy(std::uint32_t stacks)
    {
        return std::min(Tune::kBloodFrenzyCeiling, stacks + 1);
    }

    // Fatal Bite: a roar is due when a player is at or below 35%, no bite is pending and 15 s passed since the last.
    constexpr bool FatalBiteLow(float healthPct)
    {
        return healthPct <= Tune::kFatalBiteAtPct;
    }

    constexpr bool FatalBiteDue(std::uint64_t nowMs, std::uint64_t lastRoarMs, bool roared, bool pending,
        bool anyLow)
    {
        return anyLow && !pending && (!roared || nowMs >= lastRoarMs + Tune::kFatalBiteGapMs);
    }

    // It lands only on a marked player still at or below 35% (a heal above it spares them).
    constexpr bool FatalBiteLands(float markedHealthPct, bool markedAlive)
    {
        return markedAlive && FatalBiteLow(markedHealthPct);
    }

    // The slick's look: the Dire Maul pool's scale for a radius.
    constexpr float PoolScale(float radiusYd)
    {
        return radiusYd / Visual::kPoolQuadRadius;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Counts and the rule 20 row (section 3.6: the pinned heroic basis 3,930 effective)
    // ----------------------------------------------------------------------------------------------------------------

    // Young Rotjaws called a second (heroic: one a Puncture).
    constexpr float RotjawsPerSec()
    {
        return 1000.f / float(Tune::kPunctureEveryMs);
    }

    // Seconds to kill him and the Rotjaws called meanwhile at `groupDps` (the Rotjaws' health joins as they come).
    constexpr float HeroicKillSec(float groupDps)
    {
        float const rotjawDps = RotjawsPerSec() * float(Tune::kRotjawHealth);
        return groupDps > rotjawDps ? float(Tune::kHealth.heroic) / (groupDps - rotjawDps) : 0.f;
    }

    // Normal: him alone.
    constexpr float NormalKillSec(float groupDps)
    {
        return groupDps > 0.f ? float(Tune::kHealth.normal) / groupDps : 0.f;
    }

    // Beats by `sec` from the pull.
    constexpr std::uint32_t BeatsBy(float sec, std::uint32_t firstMs, std::uint32_t everyMs)
    {
        float const ms = sec * 1000.f;
        return ms < float(firstMs) ? 0u : 1u + std::uint32_t((ms - float(firstMs)) / float(everyMs));
    }
}

#endif
