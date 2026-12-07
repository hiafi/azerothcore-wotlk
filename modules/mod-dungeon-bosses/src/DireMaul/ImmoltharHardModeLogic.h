/*
 * mod-dungeon-bosses, Dire Maul D9H: Chain Him Yourselves, Immol'thar's heroic hard mode, pure half (no engine headers;
 * tests/dire_maul_immolthar_hard_mode_test.cpp). Spec docs/dungeons/dire-maul-2-west.md "Hard mode" (978-1029: IM9
 * Forge the Chain, the Summoners as the supply, IM10 No One Left) and the Build spec's HM column (1064-1129); hub
 * rulings 56, 58, 59, 127; handoff section 3.5 D9H, 3.7, section 7 #15 A, #22 A. The engine half is
 * immolthar_hard_mode.cpp (the package D9's boss_immolthar_rework.cpp builds at an armed pull through
 * ImmoltharFight.h). D9's own hard mode column (the dark pylons at the pull, every part at 1, growth every 15 s, the
 * forged chain's 30 s hold, its strain and its 70% snap) is ImmoltharLogic.h; this header holds only what the package
 * adds: the forge's burn and look, the supply (two Summoners a snapped chain, nine chains), No One Left, the bots'
 * pick of the pylon to name, and the snap emote's count.
 *
 * Frame: WoW's map axes (+x north, +y west), as ImmoltharLogic.h.
 */

#ifndef MOD_DUNGEON_BOSSES_DIRE_MAUL_IMMOLTHAR_HARD_MODE_LOGIC_H
#define MOD_DUNGEON_BOSSES_DIRE_MAUL_IMMOLTHAR_HARD_MODE_LOGIC_H

#include "DireMaulKitLogic.h"
#include "DireMaulRework.h"
#include "ImmoltharLogic.h"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

namespace DireMaulChains
{
    using DireMaulImmolthar::Counts;
    using DireMaulImmolthar::kPartCount;
    using DireMaulImmolthar::Part;
    using DireMaulImmolthar::PartOfPylon;
    using DireMaulImmolthar::PylonOfPart;
    using DireMaulRework::kSpellsChainHim;

    // ----------------------------------------------------------------------------------------------------------------
    // Ids (DireMaulRework.h kSpellsChainHim 217900-217959; apps/dbc-tools source/npcs/dire_maul/immolthar_hard_mode.py
    // declares the same). 217902-217959 spare.
    // ----------------------------------------------------------------------------------------------------------------
    enum ChainHimSpells : std::uint32_t
    {
        SPELL_FORGE_BURN    = kSpellsChainHim.first + 0,    // IM9 12% a second to a player forging (Arcane, script)
        SPELL_FORGE_HEAT    = kSpellsChainHim.first + 1,    // IM9 the heated chain from the pylon to the forger (look)
    };
    std::uint32_t constexpr kSpellsUsed = 2;

    // Creatures 301680-301689 are D9 / D9H's (ImmoltharLogic.h: 301680 the pylon trigger, 301681 the Eye).
    // 301683-301689 spare.
    enum ChainHimCreatures : std::uint32_t
    {
        NPC_FORGE_HEAT      = 301682,   // IM9 an invisible stalker on each pylon that throws the heated chain
    };

    // Drill tags (G1-W's row 9; STAGE-G1-W-REPORT): the forge's held Soak is 544 (D9's kTagForge). 549 stays free:
    // the burn is a script hit and the heat a look, neither is a registry shape.
    std::uint32_t constexpr kTagForge = DireMaulImmolthar::kTagForge;

    // ----------------------------------------------------------------------------------------------------------------
    // Tuning (rule 24: every percent a constexpr, every timer named)
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        // IM9 Forge the Chain: "a player channels on a dark Binding Pylon for 5 sec, taking 12% per sec". The human's
        // bar is the kit's 5 s cast (217225); the bots' hold is the kit's 5 s dwell (DireMaulKitLogic.h).
        float constexpr kForgeBurnPct = 12.f;
        std::uint32_t constexpr kForgeBurnTickMs = 1000;
        std::uint32_t constexpr kForgeMs = DireMaulRework::kForgeDwellMs;
        float constexpr kForgeUseRangeYd = DireMaulRework::kForgeUseRangeYd;    // a human casting this near a pylon
        float constexpr kForgeBotRadiusYd = DireMaulRework::kForgeRadiusYd;     // a bot holding the Soak this near
        float constexpr kForgeZBandYd = 6.f;                                    // the held Soak's z band
        float constexpr kHeatHeightYd = 2.f;            // the stalker floats where D9's beam leaves the pylon
        std::uint32_t constexpr kHeatChannelMs = 10000; // the look's life; the package recasts it while the forge runs

        // The supply (hub ruling 59): "each chain that snaps kills two of them, so the group has nine chains".
        std::uint32_t constexpr kSummonersAtPull = 18;
        std::uint32_t constexpr kSummonersPerSnap = 2;
        std::uint32_t constexpr kChainsInFight = kSummonersAtPull / kSummonersPerSnap;

        // IM10 No One Left: "from then on the counts rise every 10 sec".
        std::uint32_t constexpr kNoOneLeftGrowthMs = 10000;

        // The bots (spec "Bots"): "the script names a pylon when a loose part's count reaches 3 and Summoners remain".
        std::uint32_t constexpr kNameAtCount = 3;
        // At most this many pylons named for the bots at once (one DPS bot channels at a time; designer question 2).
        std::uint32_t constexpr kBotNamedMax = 1;

        std::uint32_t constexpr kPollMs = 250;          // the jobs' reconcile and the naming
        std::uint32_t constexpr kStateEveryMs = 1000;   // `.dbtest` state publish

        static_assert(kChainsInFight == 9, "hub ruling 59: nine chains for the fight");
        static_assert(kSummonersAtPull % kSummonersPerSnap == 0, "the supply runs out on a snap");
        static_assert(kNoOneLeftGrowthMs < DireMaulImmolthar::Tune::kHardModeGrowthMs, "No One Left grows faster");
        static_assert(kNameAtCount > DireMaulImmolthar::Tune::kHmPartReturnCount, "a returned part is not named");
        static_assert(kForgeMs == 5000, "IM9: a 5 s channel");
        static_assert(kBotNamedMax >= 1, "the bots can forge");
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The supply (hub ruling 59)
    // ----------------------------------------------------------------------------------------------------------------

    // Chains the group may still forge: every chain on him has already reserved the two Summoners its snap will kill,
    // so the nine chains of a full ring are nine forges, never more (designer question 1).
    constexpr std::uint32_t ChainsLeft(std::uint32_t summonersAlive, std::uint32_t chainsOn)
    {
        std::uint32_t const covered = summonersAlive / Tune::kSummonersPerSnap;
        return covered > chainsOn ? covered - chainsOn : 0u;
    }

    // IM10: the supply is spent (no chain left to forge and none on him to snap). A full ring ends on the ninth snap.
    constexpr bool NoOneLeft(std::uint32_t summonersAlive, std::uint32_t chainsOn)
    {
        return chainsOn == 0 && ChainsLeft(summonersAlive, chainsOn) == 0;
    }

    // A forged chain snapped (D9's OnChain(pylon, false), the chain already off): who dies and what is left.
    struct SnapSupply
    {
        std::uint32_t kill = 0;     // Summoners to kill now
        std::uint32_t left = 0;     // alive after
        bool spent = false;         // No One Left follows (the last Summoner yells before he dies)
    };

    constexpr SnapSupply OnSnap(std::uint32_t summonersAlive, std::uint32_t chainsOnAfter)
    {
        SnapSupply s;
        s.kill = std::min(summonersAlive, Tune::kSummonersPerSnap);
        s.left = summonersAlive - s.kill;
        s.spent = NoOneLeft(s.left, chainsOnAfter);
        return s;
    }

    // The snap emote with the count (spec: "%s tears the chain free. %d Summoners remain."; ImmoltharFight::BossEmote
    // puts his name for %s).
    inline std::string SnapEmote(std::uint32_t left)
    {
        std::string text = "%s tears the chain free. ";
        if (!left)
            return text + "No Summoners remain.";
        return text + std::to_string(left) + (left == 1 ? " Summoner remains." : " Summoners remain.");
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The bots' pick (spec "Bots", Boss data "HM")
    // ----------------------------------------------------------------------------------------------------------------

    // Ties between parts at the same count go in this order: the Eyes (adds to kill and a gaze that kills), the
    // Portals and the Trample (the pair that kills), Frenzy (the tank), the Bite (the tank, ends by itself).
    inline std::array<Part, kPartCount> constexpr kNamePriority{ {
        Part::Sight, Part::Gate, Part::Limbs, Part::Rage, Part::Maw,
    } };

    constexpr std::uint32_t NameRank(Part p)
    {
        for (std::uint32_t i = 0; i < kPartCount; ++i)
            if (kNamePriority[i] == p)
                return i;
        return kPartCount;
    }

    // One pylon as the package sees it.
    struct PylonView
    {
        bool dark = false;      // Dark (usable on the hard mode)
        bool open = false;      // a Forge job is open on it
        bool named = false;     // the job is named for the bots
    };

    using PylonViews = std::array<PylonView, kPartCount>;

    // The pylon to name for the bots now: a dark pylon with an open job whose part is loose at kNameAtCount or more,
    // the highest count first (ties by kNamePriority); none while kBotNamedMax pylons are named or every chain left
    // is already named.
    constexpr std::optional<std::uint32_t> PylonToName(Counts const& counts, PylonViews const& views,
        std::uint32_t chainsLeft, std::uint32_t namedNow)
    {
        if (namedNow >= Tune::kBotNamedMax || namedNow >= chainsLeft)
            return std::nullopt;
        std::optional<std::uint32_t> best;
        for (std::uint32_t i = 0; i < kPartCount; ++i)
        {
            PylonView const& v = views[i];
            std::uint32_t const n = counts[PylonOfPart(PartOfPylon(i))];
            if (!v.dark || !v.open || v.named || n < Tune::kNameAtCount)
                continue;
            if (!best)
            {
                best = i;
                continue;
            }
            std::uint32_t const bn = counts[*best];
            if (n > bn || (n == bn && NameRank(PartOfPylon(i)) < NameRank(PartOfPylon(*best))))
                best = i;
        }
        return best;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Numbers (rule 18, the spec's checks)
    // ----------------------------------------------------------------------------------------------------------------

    // One forge's cost to the forger, in percent of the reference row (12% a second for 5 s).
    constexpr float ForgeBurnTotalPct()
    {
        return Tune::kForgeBurnPct * float(Tune::kForgeMs / Tune::kForgeBurnTickMs);
    }

    // A part never bound: its count after `seconds` from the pull at the hard mode's growth (1 at the pull).
    constexpr std::uint32_t UnboundCount(std::uint32_t seconds)
    {
        return 1u + seconds * 1000u / DireMaulImmolthar::Tune::kHardModeGrowthMs;
    }
}

#endif
