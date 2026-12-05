// Host tests for ThekalHardModeLogic.h (Zul'Gurub D4H, Tigers): the ids and slots against ZulGurubRework.h, the
// numbers against the spec (rulings 86, 95-98) and D4's heroic (hard mode at least heroic, ruling 97's exception),
// the pure rules, the rule 20 numbers and the rule 30 "when do these beats meet" table. WP-D4H owns this file.
#include "../src/ZulGurub/ThekalHardModeLogic.h"
#include "check.h"
#include <cmath>
#include <cstring>
#include <vector>

using namespace ZulGurubRework;
namespace HM = ZgThekalHardMode;
namespace T = ZgThekalHardMode::Tune;

namespace
{
    bool Near(float a, float b, float eps = 0.01f)
    {
        return std::fabs(a - b) <= eps;
    }
}

int main()
{
    // ---- slots, key, slice ----
    CHECK(HM::kBossSlot == DATA_THEKAL);
    CHECK(HM::kKillSlot == HardModeKillSlot(DATA_THEKAL));
    CHECK(IsHardModeKillSlot(HM::kKillSlot));
    CHECK(HardModeBoss(HM::kKillSlot) == DATA_THEKAL);
    CHECK(std::strcmp(HM::kKey, kHardModeKeys[HM::kKillSlot - kHardModeSlotBase]) == 0);
    CHECK(HM::kSpellSlice.first == 215770u && HM::kSpellSlice.last == 215799u);
    for (std::uint32_t id = HM::kFirstSpell; id <= HM::kLastSpell; ++id)
    {
        CHECK(id >= HM::kSpellSlice.first && id <= HM::kSpellSlice.last);
        CHECK(id > ZgThekal::kLastSpell);   // never D4's
    }
    CHECK(HM::kLastSpell - HM::kFirstSpell + 1 == 6);
    // Text group 8 follows D4's last (7).
    CHECK(HM::SAY_THREE_TIGERS == ZgThekal::EMOTE_LOST_TO_THE_TIGER + 1);
    // Tags: inside Thekal's block, apart from D4's.
    for (std::uint32_t tag : { HM::TAG_SCENT_OF_BLOOD, HM::TAG_BLOODLETTING })
    {
        CHECK(tag >= 270 && tag <= 289);
        for (std::uint32_t d4 : ZgThekal::kTags)
            CHECK(tag != d4);
    }
    CHECK(HM::TAG_SCENT_OF_BLOOD != HM::TAG_BLOODLETTING);

    // ---- health (Build spec HM column; section 3.6) ----
    CHECK(HM::HealthPerPlayer(HM::MEMBER_THEKAL) == 70000);
    CHECK(HM::HealthPerPlayer(HM::MEMBER_LORKHAN) == 57000);
    CHECK(HM::HealthPerPlayer(HM::MEMBER_ZATH) == 66000);
    CHECK(HM::HealthPerPlayer(HM::MEMBER_COUNT) == 0);
    CHECK(T::kTigerHealth == 113000);
    // Ruling 97 (98 confirms): phase 1 below the heroic; the whole fight above it (10.64M against 8.16M at 20).
    for (std::uint8_t m = 0; m < HM::MEMBER_COUNT; ++m)
        CHECK(HM::HealthPerPlayer(HM::Member(m)) < ZgThekal::HealthPerPlayer(HM::Member(m), true));
    CHECK(HM::TotalHealthPerPlayer() == 532000);
    CHECK(HM::HeroicTotalHealthPerPlayer() == 408000);
    CHECK(HM::TotalHealthPerPlayer() > HM::HeroicTotalHealthPerPlayer());
    CHECK(HM::TotalHealthPerPlayer() * 20u == 10640000u);
    CHECK(3u * T::kTigerHealth > ZgThekal::TigerHealthPerPlayer(true));

    // ---- hard mode at least heroic on every phase 2 value ----
    CHECK(T::kRoarBasePct >= ZgThekal::Tune::kRoarPctHeroic);
    CHECK(T::kPouncePct >= ZgThekal::Tune::kPouncePct && T::kPounceEveryMs <= ZgThekal::Tune::kPounceEveryMs);
    CHECK(T::kPunchPct >= ZgThekal::Tune::kPunchPct && T::kPunchEveryMs <= ZgThekal::Tune::kPunchEveryMs);
    CHECK(T::kMaulEveryMs <= ZgThekal::Tune::kMaulEveryMs);
    CHECK(T::kScentPct >= ZgThekal::Tune::kLeapPct);                // Zath's leap replaces the Guardians' (20%)
    CHECK(T::kScentEveryMs <= ZgThekal::Tune::kLeapEveryMs);
    CHECK(T::kDownWindowMs == ZgThekal::Tune::kDownWindowMs);
    CHECK(T::kFrenzyEveryMs == ZgThekal::Tune::kFrenzyEveryMs && T::kEnrageBelowPct == ZgThekal::Tune::kEnrageBelowPct);
    // The hard enrage: 7:00, before the heroic's 7:30 (ruling 97).
    CHECK(T::kHardEnrageMs == 420000 && T::kHardEnrageMs < ZgThekal::Tune::kHardEnrageMs);
    // The spirits every 20 s (ruling 96), 8 s each: one at a time.
    CHECK(T::kSpiritEveryMs == 20000 && T::kSpiritMs < T::kSpiritEveryMs);

    // ---- TK13 HM the Roar: 20% and 2% a stack; the heal check's last Roar (ten stacks) is 40% ----
    CHECK(Near(HM::RoarPct(0), 20.f));
    CHECK(Near(HM::RoarPct(1), 22.f));
    CHECK(Near(HM::RoarPct(10), 40.f));
    CHECK(Near(HM::RoarPct(99), 218.f));
    CHECK(Near(HM::RoarPct(500), 218.f));       // rule 26: Lacerate's 99 stacks cap it
    // Ten Roars in a 3:30 phase 2 (the spec's heal check).
    CHECK(210000u / T::kRoarEveryMs >= 10u);

    // ---- TK19 Bloodletting: half, rounded down ----
    CHECK(HM::BloodlettingShare(0) == 0);
    CHECK(HM::BloodlettingShare(1) == 0);
    CHECK(HM::BloodlettingShare(7) == 3);
    CHECK(HM::BloodlettingShare(10) == 5);

    // ---- TK20 Scent of Blood: the most bled, ties by the tie-break ----
    CHECK(HM::MostBled({}, 0) == -1);
    CHECK(HM::MostBled({ 0, 3, 1 }, 7) == 1);
    CHECK(HM::MostBled({ 4, 2, 4 }, 0) == 0);
    CHECK(HM::MostBled({ 4, 2, 4 }, 1) == 2);
    CHECK(HM::MostBled({ 4, 2, 4 }, 2) == 0);
    CHECK(HM::MostBled({ 0, 0, 0, 0 }, 3) == 3);

    // ---- TK17 HM the spirits' turns: Thekal, Lor'Khan, Zath, again ----
    CHECK(HM::SpiritFor(0) == HM::MEMBER_THEKAL);
    CHECK(HM::SpiritFor(1) == HM::MEMBER_LORKHAN);
    CHECK(HM::SpiritFor(2) == HM::MEMBER_ZATH);
    CHECK(HM::SpiritFor(3) == HM::MEMBER_THEKAL);

    // ---- TK16 HM the Maul swap: every second Maul on the same tank ----
    CHECK(!HM::MaulSwapDue(0));
    CHECK(!HM::MaulSwapDue(1));
    CHECK(HM::MaulSwapDue(2));

    // ---- rule 21 the polled casts ----
    CHECK(HM::CastFinished(8000, 0, 8000));
    CHECK(HM::CastFinished(7900, 0, 8000));     // inside the slack
    CHECK(!HM::CastFinished(7000, 0, 8000));    // kicked
    CHECK(HM::CastFinished(10000, 1000, 4000));
    CHECK(!HM::CastFinished(2000, 1000, 4000));

    // ---- rule 20: the kill-together floor and the phase's length at 20 ----
    CHECK(HM::BotDps20() == 16120);
    float const spec = HM::FloorClearSeconds(20, T::kOathFloorPct, T::kEffectiveRaidDps20);
    float const bots = HM::FloorClearSeconds(20, T::kOathFloorPct, HM::BotDps20());
    CHECK(spec > 2.7f && spec < 2.9f);
    CHECK(bots > 5.5f && bots < 5.7f);
    CHECK(bots * 1000.f < float(T::kDownWindowMs));
    // At 40 the floor's pool doubles with the raid's DPS (the clamp holds the ratio): still inside the window.
    CHECK(HM::FloorClearSeconds(40, T::kOathFloorPct, 2 * HM::BotDps20()) * 1000.f < float(T::kDownWindowMs));
    // Phase 2 at the spec's DPS: 3:30 (ruling 97); at the bots' about 7:00, so acceptance runs on the test scale.
    float const p2 = HM::PhaseTwoSeconds(20, T::kEffectiveRaidDps20);
    CHECK(p2 > 205.f && p2 < 215.f);
    CHECK(HM::PhaseTwoSeconds(20, HM::BotDps20()) > 400.f);
    CHECK(HM::PhaseTwoSeconds(20, 0) == 0.f);

    // ---- rule 30: when the phase 2 beats meet (seconds from the form, up to 5 min) ----
    auto meet = [](std::uint32_t fa, std::uint32_t ea, std::uint32_t fb, std::uint32_t eb)
    {
        return ZgThekal::BeatsMeet(fa, ea, fb, eb, 300000);
    };
    // The Roar never lands with a spirit's rise or a Bloodletting; it meets Lick Wounds first at 92 s (a raid hit and
    // a cast on Lor'Khan: both go).
    CHECK(meet(T::kRoarFirstMs, T::kRoarEveryMs, T::kSpiritFirstMs, T::kSpiritEveryMs) == 0);
    CHECK(meet(T::kRoarFirstMs, T::kRoarEveryMs, T::kLickFirstMs, T::kLickEveryMs) == 92000);
    CHECK(meet(T::kRoarFirstMs, T::kRoarEveryMs, T::kBloodlettingFirstMs, T::kBloodlettingEveryMs) == 0);
    // Lor'Khan's two must-kicks (Lick Wounds and his spirit's Prayer) never start together.
    CHECK(meet(T::kLickFirstMs, T::kLickEveryMs, T::kSpiritFirstMs, T::kSpiritEveryMs) == 0);
    CHECK(meet(T::kBloodlettingFirstMs, T::kBloodlettingEveryMs, T::kSpiritFirstMs, T::kSpiritEveryMs) == 0);
    // The Maul never meets the Roar or a spirit.
    CHECK(meet(T::kMaulFirstMs, T::kMaulEveryMs, T::kRoarFirstMs, T::kRoarEveryMs) == 0);
    CHECK(meet(T::kMaulFirstMs, T::kMaulEveryMs, T::kSpiritFirstMs, T::kSpiritEveryMs) == 0);
    // Scent of Blood never meets the Roar or a spirit; it meets the Maul at 30 s (different targets: both land).
    CHECK(meet(T::kScentFirstMs, T::kScentEveryMs, T::kRoarFirstMs, T::kRoarEveryMs) == 0);
    CHECK(meet(T::kScentFirstMs, T::kScentEveryMs, T::kSpiritFirstMs, T::kSpiritEveryMs) == 0);
    CHECK(meet(T::kScentFirstMs, T::kScentEveryMs, T::kMaulFirstMs, T::kMaulEveryMs) == 30000);
    // Force Punch and Pounce meet at 23 s (D4's rule: the Punch goes, the Pounce waits a beat).
    CHECK(meet(T::kPunchFirstMs, T::kPunchEveryMs, T::kPounceFirstMs, T::kPounceEveryMs) == 23000);
    // Lor'Khan's Lick Wounds and Bloodletting never start together (17 + 25k = 18 + 30j has no whole solution).
    CHECK(meet(T::kLickFirstMs, T::kLickEveryMs, T::kBloodlettingFirstMs, T::kBloodlettingEveryMs) == 0);

    // ---- the Lor'Khan tiger's tank spot (ORCH F item: D4's Zath spot was 33 yd from Thekal's, past taunt range) ----
    {
        ZgThekal::Spot const& a = ZgThekal::kThekalTankSpot;
        ZgThekal::Spot const& b = HM::kLorkhanTigerSpot;
        float const apart = std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y));
        CHECK(apart + HM::kTradeSlackYd <= HM::kTauntRangeYd);     // the trade's taunt reaches at the worst stance
        CHECK(apart >= 10.f + 5.f);                                // Force Punch's 10 yd circle stays off his tank
        CHECK(b.x > ZgThekal::kArenaHallMin.x && b.x < ZgThekal::kArenaHallMax.x);
        CHECK(b.y > ZgThekal::kArenaHallMin.y && b.y < ZgThekal::kArenaHallMax.y);
    }

    return Report("zg_thekal_hard_mode_test");
}
