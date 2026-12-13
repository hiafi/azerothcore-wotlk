/*
 * mod-dungeon-bosses, Razorfen Downs D5: Ragglesnout (7354, the rare: no boss slot), pure half (no engine headers;
 * tests/razorfen_downs_ragglesnout_test.cpp). Build spec docs/dungeons/razorfen-downs-rework.md (Ragglesnout,
 * S:747-802, Build spec 787-802), ruling 21, handoff section 3.5 D5 digest, 3.6, 3.8, 3.9, 3.11 and section 10
 * (every s7 decision A, #23 A: the 7-pack hidden by S0's rev).
 *
 *   Spells    the WP's ids, inside kSpellsRagglesnout (221880-221899), declared in apps/dbc-tools
 *             source/npcs/razorfen_downs/ragglesnout.py (lib/test_razorfen_downs_ragglesnout.py pins both sides)
 *   Tags      kDrillTagsRagglesnout 1140-1149. G1 draws no drill row for him (G1-TAGS-READY: "all free for D5's live
 *             tags"): the Spread's tag is the one the live fight posts; the two bar tags are latch ids, never a shape
 *   Tune      every percent and cadence (rule 24)
 *
 * The fight (his one new mechanic, ruling 21; the rest is the stock kit rescaled):
 *   Dominate Mind  10 s, then every 20 s: one random player who is not his target (two on heroic) is marked for 3 s
 *                  (a Magic debuff, the emote "%s reaches into $N's mind!", a registry Spread of 8 yd carried by the
 *                  mark: SelfTrigger on its aura, so a dispel inside the 3 s takes the ring away). When the mark runs
 *                  out the marked player is seized for 2 s (a stun: the seized player takes nothing) and a burst of
 *                  shadow leaves them: 40% (heroic 60%) of the reference row and Weakened on every other player in 8
 *                  yd. Heroic, Everyone Is His: every player a burst hits (the tank excepted, as for the first mark)
 *                  is marked next, no cap
 *   Heal           below 40% of his health, a 3 s Holy cast on himself every 15 s: 10% of his health (heroic 20%).
 *                  Kickable
 *   Shadow Bolt    2 s, then every 3.5 s: a 3 s Shadow cast on his target, 15% (heroic 25%) of the reference row.
 *                  Kickable
 *   Shadow Word: Pain  8 s, then every 15 s: on a random player not already in it, 18 s, 2% (heroic 4%) of the
 *                  reference row every 3 s. Magic: a dispel is a reward
 *
 * Creatures: kCreaturesRagglesnout 301988 (the burst stalker) is left unused: the burst's look is cast by the marked
 * player on themselves (SV 94150, an InstantArea), so nothing stands on the ground to clean. The roll is the
 * instance's (DATA_RAGGLESNOUT_ROLL, 30% present); he never rolls.
 *
 * Frame as RazorfenDownsRework.h: +x north, +y west; the room is RagglesnoutArena() (the nook and the cave to the leash
 * spot).
 */

#ifndef MOD_DUNGEON_BOSSES_RAZORFEN_DOWNS_RAGGLESNOUT_LOGIC_H
#define MOD_DUNGEON_BOSSES_RAZORFEN_DOWNS_RAGGLESNOUT_LOGIC_H

#include "RazorfenDownsRework.h"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <set>
#include <vector>

namespace Ragglesnout
{
    using DungeonKit::NH;

    // Every spell of this WP sits in this slice (RazorfenDownsRework.h; ids.yaml reservation `razorfen_downs`).
    inline constexpr RazorfenDownsRework::IdSlice kSpellSlice = RazorfenDownsRework::kSpellsRagglesnout;
    inline constexpr RazorfenDownsRework::IdSlice kTagBlock = RazorfenDownsRework::kDrillTagsRagglesnout;
    inline constexpr std::uint32_t kEntry = RazorfenDownsRework::NPC_RAGGLESNOUT;
    inline constexpr char kKey[] = "ragglesnout";           // the log key and `.dbtest rfd ragglesnout`

    enum RagglesnoutSpells : std::uint32_t
    {
        SPELL_RG_SHADOW_BOLT    = kSpellSlice.first + 0,    // 221880 the 3 s bar on his target (script hit, Shadow)
        SPELL_RG_HEAL           = kSpellSlice.first + 1,    // 221881 the 3 s bar on himself (10% / 20% of his health)
        SPELL_RG_PAIN           = kSpellSlice.first + 2,    // 221882 Shadow Word: Pain, 18 s, Magic (script ticks)
        SPELL_RG_MARK           = kSpellSlice.first + 3,    // 221883 Dominate Mind: the 3 s mark, Magic (SV 7645)
        SPELL_RG_SEIZED         = kSpellSlice.first + 4,    // 221884 Dominate Mind: seized 2 s, a stun (SV 7645)
        SPELL_RG_BURST          = kSpellSlice.first + 5,    // 221885 Dominate Mind: the burst on the others (resolve)
        SPELL_RG_BURST_LOOK     = kSpellSlice.first + 6,    // 221886 the burst's ring on the seized player (SV 94150)
        // 221887-221899 spare
    };
    inline constexpr std::uint32_t kSpellsUsed = 7;
    static_assert(SPELL_RG_BURST_LOOK == kSpellSlice.first + kSpellsUsed - 1, "the spell count matches the list");
    static_assert(SPELL_RG_BURST_LOOK <= kSpellSlice.last, "Ragglesnout's spells must stay in his slice");

    // Registry and latch ids inside 1140-1149.
    enum RagglesnoutTags : std::uint32_t
    {
        TAG_RG_DOMINATE     = kTagBlock.first + 0,  // the Spread on the marked (live: the fight posts it; no drill row)
        TAG_RG_HEAL_BAR     = kTagBlock.first + 1,  // the Heal bar's latch id (BarSpec.tag; never a registry shape)
        TAG_RG_BOLT_BAR     = kTagBlock.first + 2,  // the Shadow Bolt bar's latch id
    };

    // Text groups (creature_text 7354: new, he had none; S:763 "No text lines").
    enum RagglesnoutTexts : std::uint8_t
    {
        EMOTE_RG_MARK       = 0,    // "%s reaches into $N's mind!" (type 41)
    };
    inline constexpr std::uint8_t kTextCount = 1;

    // ----------------------------------------------------------------------------------------------------------------
    // Tune (Build spec S:787-802; percents of the reference row: heroic 4,120 / 4,110 on the pinned 60h row, normal
    // level 37 interpolated)
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        inline constexpr std::uint32_t kWarnFloorMs = RazorfenDownsRework::kWarnFloorMs;    // rule 7
        inline constexpr NH<std::uint32_t> kHealth = RazorfenDownsRework::Health::kRagglesnout;

        // Dominate Mind: first at 10 s, then every 20 s. The ring warns for 3 s; the mark aura lasts 3.5 s so its
        // carrier still holds it when the registry resolves the ring (a tick may land late); the script removes it at
        // the burst. The seizure is 2 s. Heroic: two marks a cast and the chain.
        inline constexpr std::uint32_t kDominateFirstMs = 10000;
        inline constexpr std::uint32_t kDominateEveryMs = 20000;
        inline constexpr std::uint32_t kMarkWarnMs = 3000;
        inline constexpr std::uint32_t kMarkAuraMs = 3500;
        inline constexpr std::uint32_t kSeizeMs = 2000;
        inline constexpr float kBurstYd = 8.f;
        inline constexpr NH<float> kBurstPct{ 40.f, 60.f };         // plus Weakened, to every other player in the ring
        inline constexpr NH<std::uint32_t> kMarks{ 1, 2 };
        inline constexpr std::uint32_t kRingRetryMs = 500;          // a ring is still live: the next batch waits
        inline constexpr std::uint32_t kRingLostMs = 1500;          // past the warning by this long: the ring is gone
        inline constexpr std::uint32_t kPickRetryMs = 1000;         // rule 15: nobody to mark, again in 1 s

        // Heal: below 40% of his health, a 3 s cast every 15 s, 10% (heroic 20%) of his own health.
        inline constexpr float kHealBelowPct = 40.f;
        inline constexpr std::uint32_t kHealEveryMs = 15000;
        inline constexpr std::uint32_t kHealCastMs = 3000;
        inline constexpr NH<float> kHealPct{ 10.f, 20.f };

        // Shadow Bolt: first at 2 s, then every 3.5 s, a 3 s cast on his target.
        inline constexpr std::uint32_t kBoltFirstMs = 2000;
        inline constexpr std::uint32_t kBoltEveryMs = 3500;
        inline constexpr std::uint32_t kBoltCastMs = 3000;
        inline constexpr NH<float> kBoltPct{ 15.f, 25.f };

        // Shadow Word: Pain: first at 8 s, then every 15 s, 18 s long, a tick every 3 s.
        inline constexpr std::uint32_t kPainFirstMs = 8000;
        inline constexpr std::uint32_t kPainEveryMs = 15000;
        inline constexpr std::uint32_t kPainDurationMs = 18000;
        inline constexpr std::uint32_t kPainTickMs = 3000;
        inline constexpr NH<float> kPainPct{ 2.f, 4.f };            // per tick

        // The bots: the interrupt list (Heal, then Shadow Bolt) and the dispel list (the mark, then Pain).
        inline constexpr NH<std::uint8_t> kHealKickPriority{ 2, 4 };
        inline constexpr std::uint8_t kBoltKickPriority = 1;
        inline constexpr std::uint8_t kMarkDispelPriority = 2;
        inline constexpr std::uint8_t kPainDispelPriority = 1;

        static_assert(kMarkWarnMs >= kWarnFloorMs, "the mark's warning is at least 1.5 s (rule 7)");
        static_assert(kHealCastMs >= kWarnFloorMs && kBoltCastMs >= kWarnFloorMs, "the bars are at least 1.5 s");
        static_assert(kMarkAuraMs > kMarkWarnMs, "the carrier still holds the mark when the ring lands");
        static_assert(kMarkWarnMs + kRingLostMs < kDominateEveryMs, "a lost ring is given up before the next beat");
        static_assert(kBoltEveryMs > kBoltCastMs, "he swings between two bolts");
        static_assert(kPainDurationMs % kPainTickMs == 0, "Pain ends on a tick");
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Beats
    // ----------------------------------------------------------------------------------------------------------------

    // RB-17: a beat is never starved: max(due + period, now + period / 2).
    constexpr std::uint64_t NextBeat(std::uint64_t due, std::uint64_t now, std::uint64_t period)
    {
        return std::max(due + period, now + period / 2);
    }

    // The Heal: only below 40% of his health, and only once its own 15 s have passed.
    constexpr bool HealWanted(float healthPct, std::uint64_t now, std::uint64_t due)
    {
        return healthPct < Tune::kHealBelowPct && now >= due;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Everyone Is His (heroic): the chain
    // ----------------------------------------------------------------------------------------------------------------

    // One player a burst hit (the registry's ResolveResult::hits, players only).
    struct BurstHit
    {
        std::uint64_t id = 0;
        bool tank = false;      // his victim: exempt, as from the first mark (the spread would push the melee off)
        bool alive = true;
        bool busy = false;      // marked or seized already (a ring or a seizure is theirs)
    };

    // The players marked next, in the order the burst hit them, each once. Normal: nobody (a burst marks no one).
    inline std::vector<std::uint64_t> ChainMarks(bool heroic, std::vector<BurstHit> const& hits)
    {
        std::vector<std::uint64_t> out;
        if (!heroic)
            return out;
        std::set<std::uint64_t> seen;
        for (BurstHit const& hit : hits)
            if (hit.alive && !hit.tank && !hit.busy && seen.insert(hit.id).second)
                out.push_back(hit.id);
        return out;
    }
}

#endif
