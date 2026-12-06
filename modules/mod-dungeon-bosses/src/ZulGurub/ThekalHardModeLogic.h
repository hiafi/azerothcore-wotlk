/*
 * mod-dungeon-bosses, Zul'Gurub D4H: High Priest Thekal's hard mode, Tigers (heroic only).
 * The pure, host-testable part (no engine headers; tests/zg_thekal_hard_mode_test.cpp). WP-D4H owns this file.
 *
 * Build spec: docs/dungeons/zul-gurub-rework.md "## High Priest Thekal", "Hard mode" (rulings 86, 95-98) and the
 * Build spec rows TK13, TK17-TK21 (HM columns); HANDOFF section 3.7.4 and section 3.5 rule 32. Phase 1 is D4's heroic
 * on the health below (ruling 97: an exception to "hard mode at least heroic"); phase 2 is this WP's: all three rise
 * as tigers at full health, the Blood Oath holds, Lacerate is the heal check (ruling 96), the troll spirits come
 * every 20 s, the hard enrage is at 7:00.
 *
 * What lives here: the ids (the slice 215770-215799, text group 8, two registry tags), Tune (every number, rule 12),
 * the pure rules (the Roar's percent, Bloodletting's share, Scent of Blood's prey, the spirits' turns, the Maul swap,
 * the rule 20 numbers).
 */

#ifndef MOD_DUNGEON_BOSSES_ZG_THEKAL_HARD_MODE_LOGIC_H
#define MOD_DUNGEON_BOSSES_ZG_THEKAL_HARD_MODE_LOGIC_H

#include "ThekalLogic.h"
#include "ZulGurubRework.h"
#include <algorithm>
#include <cstdint>
#include <vector>

namespace ZgThekalHardMode
{
    using ZulGurubRework::IdRange;
    using ZgThekal::Member;
    using ZgThekal::MEMBER_COUNT;
    using ZgThekal::MEMBER_LORKHAN;
    using ZgThekal::MEMBER_THEKAL;
    using ZgThekal::MEMBER_ZATH;

    std::uint32_t constexpr kBossSlot = ZulGurubRework::DATA_THEKAL;
    std::uint32_t constexpr kKillSlot = ZulGurubRework::HardModeKillSlot(kBossSlot);
    char constexpr kKey[] = "thekalhm";

    // Every spell of this WP sits in this slice (ZulGurubRework.h). No new creature: the troll spirits are D4's
    // 301435-301437 (NPC_SPIRIT_THEKAL was minted for this WP); 301440-301444 stay spare.
    inline constexpr IdRange kSpellSlice = ZulGurubRework::kSpellsThekalHardMode;

    // ---- spells (the slice 215770-215799; 215776-215799 spare) -----------------------------------------------------

    enum Spells : std::uint32_t
    {
        SPELL_HM_ROAR           = 215770,   // TK13 HM: 20% + 2% a Lacerate stack on the player (script amount)
        SPELL_LICK_WOUNDS       = 215771,   // TK18 Lor'Khan: 4 s cast, heals the lowest tiger 10% (script amount)
        SPELL_BLOODLETTING      = 215772,   // TK19 Lor'Khan: the marked player's tell, 6 s
        SPELL_SCENT_OF_BLOOD    = 215773,   // TK20 Zath: the prey's tell for the 1.5 s warning
        SPELL_SCENT_LEAP_HIT    = 215774,   // TK20 the leap's circle (resolve copy, Physical)
        SPELL_RAKE              = 215775,   // TK20 Zath rakes the nearest after landing (refflat, Physical)
    };
    std::uint32_t constexpr kFirstSpell = SPELL_HM_ROAR;
    std::uint32_t constexpr kLastSpell = SPELL_RAKE;

    // ---- texts (rule 35: D4's groups 0-7; this WP's group 8 is in its own rev) --------------------------------------

    enum TextsThekal : std::uint8_t
    {
        SAY_THREE_TIGERS = 8,   // "RISE, brothers! The tiger takes us all!" (yell)
    };

    // ---- registry tags (Thekal's block 270-289, TKn = 269 + n). TK20's 289 is D4's park, so Scent of Blood takes
    // TK18's 287 (Lick Wounds is not a registry mechanic). The spirit's storm, Pounce and Force Punch keep D4's tags.

    std::uint32_t constexpr TAG_SCENT_OF_BLOOD = 287;   // TK20
    std::uint32_t constexpr TAG_BLOODLETTING = 288;     // TK19

    // ---- tuning (rule 12) -------------------------------------------------------------------------------------------

    namespace Tune
    {
        // Health per player (Build spec HM column; section 3.6). Phase 1 is below the heroic's 92,000 / 75,000 /
        // 86,000 by ruling 97 (confirmed by ruling 98); the three tigers together carry the fight past the heroic.
        std::uint32_t constexpr kThekalHealth = 70000;
        std::uint32_t constexpr kLorkhanHealth = 57000;
        std::uint32_t constexpr kZathHealth = 66000;
        std::uint32_t constexpr kTigerHealth = 113000;      // each of the three

        // TK21 HM: the hard enrage at 7:00 (ruling 97), +300% (D4's aura).
        std::uint32_t constexpr kHardEnrageMs = 420000;

        // The rise of the three tigers: D4's stock timing (3 s to stand, 6 s more to the form).
        std::uint32_t constexpr kRiseStandMs = ZgThekal::Tune::kRiseStandMs;
        std::uint32_t constexpr kRiseFormMs = ZgThekal::Tune::kRiseFormMs;
        // A tiger that rises from a broken oath starts its kit this long after (no burst of overdue beats).
        std::uint32_t constexpr kRiseGraceMs = 3000;

        // The Blood Oath in phase 2 (TK1): D4's 10 s window; the fallen rise at full health (heroic rule); heroic Fury.
        std::uint32_t constexpr kDownWindowMs = ZgThekal::Tune::kDownWindowMs;

        // Thekal, the Rage: the heroic tiger's Pounce, Force Punch and Maul (D4's numbers: hard mode at least heroic).
        std::uint32_t constexpr kPounceEveryMs = ZgThekal::Tune::kPounceEveryMs;
        std::uint32_t constexpr kPounceFirstMs = ZgThekal::Tune::kPounceFirstMs;
        std::uint32_t constexpr kPounceWarnMs = ZgThekal::Tune::kPounceWarnMs;
        std::uint32_t constexpr kPounceJumpLeadMs = ZgThekal::Tune::kPounceJumpLeadMs;
        float constexpr kPounceYd = ZgThekal::Tune::kPounceYd;
        float constexpr kPounceMinRangeYd = ZgThekal::Tune::kPounceMinRangeYd;
        float constexpr kPouncePct = ZgThekal::Tune::kPouncePct;
        float constexpr kPounceJumpSpeedZ = ZgThekal::Tune::kPounceJumpSpeedZ;
        std::uint32_t constexpr kPunchEveryMs = ZgThekal::Tune::kPunchEveryMs;
        std::uint32_t constexpr kPunchFirstMs = ZgThekal::Tune::kPunchFirstMs;
        std::uint32_t constexpr kPunchCastMs = ZgThekal::Tune::kPunchCastMs;
        float constexpr kPunchYd = ZgThekal::Tune::kPunchYd;
        float constexpr kPunchPct = ZgThekal::Tune::kPunchPct;
        std::uint32_t constexpr kMaulEveryMs = ZgThekal::Tune::kMaulEveryMs;
        std::uint32_t constexpr kMaulFirstMs = ZgThekal::Tune::kMaulFirstMs;
        // "The tanks trade tigers at every second Maul stack": counted as Mauls on the tank holding him, since the
        // Roar's and Pounce's stacks land on the tanks too (a total-stack count would swap off the Roar's beat).
        std::uint32_t constexpr kMaulSwapEvery = ZgThekal::Tune::kMaulSwapEvery;
        // The heroic tiger's Frenzy and Enrage stay on Thekal (hard mode at least heroic; designer question 1).
        std::uint32_t constexpr kFrenzyEveryMs = ZgThekal::Tune::kFrenzyEveryMs;
        std::uint32_t constexpr kFrenzyFirstMs = ZgThekal::Tune::kFrenzyFirstMs;
        std::uint32_t constexpr kEnrageBelowPct = ZgThekal::Tune::kEnrageBelowPct;

        // TK13 HM: the Roar, 20% and 2% more a Lacerate stack on the player, then a stack on everyone (ruling 96).
        std::uint32_t constexpr kRoarEveryMs = ZgThekal::Tune::kRoarEveryMs;
        std::uint32_t constexpr kRoarFirstMs = ZgThekal::Tune::kRoarFirstMs;
        float constexpr kRoarBasePct = 20.f;
        float constexpr kRoarPerStackPct = 2.f;
        // Rule 26: the growth stops at Lacerate's CumulativeAura (99 stacks: 218%); the spec's heal check is 10 stacks
        // (40%) at the kill, and the 7:00 enrage comes before 17 Roars in phase 2.
        std::uint32_t constexpr kLacerateMaxStacks = 99;

        // TK18 Lick Wounds (Lor'Khan): a 4 s cast, the lowest tiger 10%; the spec's proposal every 25 s.
        std::uint32_t constexpr kLickEveryMs = 25000;
        std::uint32_t constexpr kLickFirstMs = 17000;     // off the spirits' 20 s grid (rule 30)
        std::uint32_t constexpr kLickCastMs = 4000;
        std::uint32_t constexpr kLickHealPct = 10;

        // TK19 Bloodletting (Lor'Khan): 1 per 5 marked for 6 s; then everyone within 8 yd of a marked player gains
        // half that player's stacks (rounded down); the spec's proposal every 30 s.
        std::uint32_t constexpr kBloodlettingEveryMs = 30000;
        std::uint32_t constexpr kBloodlettingFirstMs = 18000;
        std::uint32_t constexpr kBloodlettingPer = 5;
        std::uint32_t constexpr kBloodlettingMs = 6000;
        float constexpr kBloodlettingYd = 8.f;

        // TK20 Scent of Blood (Zath, no tank): a hunt every 8 s on the most-bled player; he leaps at their spot,
        // 1.5 s warning, a 6 yd circle, 30% and a stack; then he rakes whoever is nearest.
        std::uint32_t constexpr kScentEveryMs = 8000;
        std::uint32_t constexpr kScentFirstMs = 6000;
        std::uint32_t constexpr kScentWarnMs = 1500;
        std::uint32_t constexpr kScentJumpLeadMs = 500;
        float constexpr kScentYd = 6.f;
        float constexpr kScentPct = 30.f;
        float constexpr kScentJumpSpeedZ = 8.f;
        // The rake: the spec gives no number (designer question 2): one hit on the nearest player within reach.
        float constexpr kRakePct = 15.f;
        float constexpr kRakeReachYd = 8.f;

        // TK17 HM: every 20 s the troll spirit of one oathbrother rises for 8 s, in turn Thekal (Bladestorm), Lor'Khan
        // (Prayer of Healing on the three tigers), Zath (Shadowstrike), with the heroic's blessed move.
        std::uint32_t constexpr kSpiritEveryMs = 20000;
        std::uint32_t constexpr kSpiritFirstMs = 20000;
        std::uint32_t constexpr kSpiritMs = ZgThekal::Tune::kSpiritMs;
        // The spirit's Prayer is polled (rule 21): the cast counts as finished when it leaves the bar within this
        // much of its full time (a kick earlier is a kick).
        std::uint32_t constexpr kCastEndSlackMs = 150;

        // The Lor'Khan tiger's tank spot (kLorkhanTigerSpot below), renewed on D4's park clock.
        std::uint32_t constexpr kParkMs = ZgThekal::Tune::kParkMs;
        std::uint32_t constexpr kParkRenewMs = ZgThekal::Tune::kParkRenewMs;

        // TK1 bots in phase 2 (BM-Z1 AddKillTogether). Rule 20: the hard mode band at 20 is 32,240 effective (section
        // 3.6); bots about half (16,120). The last two tigers from a 2% floor hold 2 x 113,000 x 20 x 2% = 90,400:
        // 5.6 s at the bots' rate, 2.8 s at the spec's, inside the 10 s window. Leveled within 10%.
        float constexpr kOathFloorPct = 2.f;
        float constexpr kOathLevelPct = 10.f;
        std::uint32_t constexpr kEffectiveRaidDps20 = 32240;
        std::uint32_t constexpr kBotThroughputPct = 50;
    }

    // The Lor'Khan tiger's tank spot: tanked by the other tank, apart from Thekal, but the tanks trade the two at every
    // second Maul, so the spot sits within taunt range (30 yd) of Thekal's tank with room for both park circles and
    // melee reach (D4's Zath spot was 33 yd away: ORCH F item, D4H Q3). NM 4 (maps.txt 5): the hall's north-east
    // corner on Thekal's side of the cut-out's east rim (y below -2007), floor z about 62.4-63.4, 18 yd from
    // kThekalTankSpot: Thekal's 10 yd Force Punch circle stays off the other tank.
    inline constexpr ZgThekal::Spot kLorkhanTigerSpot{ -11683.0f, -2011.0f, 63.0f };
    float constexpr kTauntRangeYd = 30.f;
    // How far a taunting tank can stand off the line between the spots: each tank anywhere in its park circle.
    float constexpr kTradeSlackYd = 2.f * ZgThekal::kParkYd;

    // ---- pure rules -------------------------------------------------------------------------------------------------

    // Phase 1 health per player (the hard mode's; D4 reads it through ThekalHardMode::HealthPerPlayer).
    inline std::uint32_t HealthPerPlayer(Member m)
    {
        switch (m)
        {
            case MEMBER_THEKAL: return Tune::kThekalHealth;
            case MEMBER_LORKHAN: return Tune::kLorkhanHealth;
            case MEMBER_ZATH: return Tune::kZathHealth;
            default: return 0;
        }
    }

    // The whole fight's health per player: the three, then three tigers.
    inline std::uint32_t TotalHealthPerPlayer()
    {
        return Tune::kThekalHealth + Tune::kLorkhanHealth + Tune::kZathHealth + 3 * Tune::kTigerHealth;
    }

    // The heroic's, for the "at least heroic" check: the three, then the tiger (D4's numbers).
    inline std::uint32_t HeroicTotalHealthPerPlayer()
    {
        return ZgThekal::HealthPerPlayer(MEMBER_THEKAL, true) + ZgThekal::HealthPerPlayer(MEMBER_LORKHAN, true)
            + ZgThekal::HealthPerPlayer(MEMBER_ZATH, true) + ZgThekal::TigerHealthPerPlayer(true);
    }

    // TK13 HM: the Roar's percent on a player carrying `stacks` Lacerate stacks (before the Roar's own stack).
    inline float RoarPct(std::uint32_t stacks)
    {
        return Tune::kRoarBasePct + Tune::kRoarPerStackPct * float(std::min(stacks, Tune::kLacerateMaxStacks));
    }

    // TK19: what a player within 8 yd of a marked player gains when the mark ends (half, rounded down).
    inline std::uint32_t BloodlettingShare(std::uint32_t markedStacks)
    {
        return markedStacks / 2;
    }

    // TK20: the prey, the index of the most Lacerate stacks; a tie goes to the `tieBreak`-th (mod the tied count) of
    // the tied players in order (the script passes a random number). Empty: -1.
    inline int MostBled(std::vector<std::uint32_t> const& stacks, std::uint32_t tieBreak)
    {
        if (stacks.empty())
            return -1;
        std::uint32_t const best = *std::max_element(stacks.begin(), stacks.end());
        std::vector<int> tied;
        for (std::size_t i = 0; i < stacks.size(); ++i)
            if (stacks[i] == best)
                tied.push_back(int(i));
        return tied[tieBreak % tied.size()];
    }

    // TK17 HM: the spirit of turn `turn` (0, 1, 2, ... in the order Thekal, Lor'Khan, Zath; every turn has one).
    inline Member SpiritFor(std::uint32_t turn)
    {
        return static_cast<Member>(turn % MEMBER_COUNT);
    }

    // TK16 HM: the swap after the `maulsOnHolder`-th Maul on the tank holding Thekal (2, then 2 again on the next).
    inline bool MaulSwapDue(std::uint32_t maulsOnHolder)
    {
        return maulsOnHolder >= Tune::kMaulSwapEvery;
    }

    // Rule 21: a polled cast that left the bar at `now` (started at `start`, `castMs` long) finished, not kicked.
    inline bool CastFinished(std::uint32_t now, std::uint32_t start, std::uint32_t castMs)
    {
        return std::uint64_t(now) + Tune::kCastEndSlackMs >= std::uint64_t(start) + castMs;
    }

    // Rule 20: seconds to clear the last two tigers from the floor at `dps` (players clamped 10-40).
    inline float FloorClearSeconds(std::uint32_t players, float floorPct, std::uint32_t dps)
    {
        if (!dps)
            return 0.f;
        float const pool = 2.f * float(Tune::kTigerHealth) * float(std::clamp<std::uint32_t>(players, 10, 40))
            * floorPct / 100.f;
        return pool / float(dps);
    }

    // Seconds of phase 2 (three tigers) at `dps`, with no broken oath.
    inline float PhaseTwoSeconds(std::uint32_t players, std::uint32_t dps)
    {
        if (!dps)
            return 0.f;
        return 3.f * float(Tune::kTigerHealth) * float(std::clamp<std::uint32_t>(players, 10, 40)) / float(dps);
    }

    // The bots' measured rate at 20 (section 3.6: about half the spec's).
    inline std::uint32_t BotDps20()
    {
        return Tune::kEffectiveRaidDps20 * Tune::kBotThroughputPct / 100;
    }
}

#endif
