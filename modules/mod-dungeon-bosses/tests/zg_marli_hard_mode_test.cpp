// Host tests for MarliHardModeLogic.h (Zul'Gurub D3H, Mar'li's hard mode, Two bodies and Into the nest): the ids
// against ZulGurubRework.h and MarliLogic.h, hard mode at least heroic, the counts at 10 / 20 / 30 / 40, the beats and
// rule 30's "when do these beats meet" table (Mend against the troll kit, the nest shocks against each other), the
// nest's geometry against the floor and the leash (section 7 #20 A, NAVMESH 3), the haul's landing room at 20 and 40,
// and the eggs' hatch (ruling 73).
#include "../src/ZulGurub/MarliHardModeLogic.h"
#include "../src/Kit/DungeonKitPoolLogic.h"
#include "check.h"
#include <cstring>
#include <numeric>
#include <set>
#include <utility>
#include <vector>

using namespace ZulGurubRework;
namespace HM = ZgMarliHardMode;
namespace ML = ZgMarli;

namespace
{
    // NAVMESH 3: the best disc at the nest has r 29.2 of floor.
    float constexpr kNestDiscYd = 29.2f;

    void TestIds()
    {
        CHECK(HM::kBossSlot == DATA_MARLI);
        CHECK(HM::kKillSlot == HardModeKillSlot(DATA_MARLI));
        CHECK(IsHardModeKillSlot(HM::kKillSlot));
        CHECK(HardModeBoss(HM::kKillSlot) == DATA_MARLI);
        CHECK(std::strcmp(HM::kKey, kHardModeKeys[HM::kKillSlot - kHardModeSlotBase]) == 0);
        CHECK(HM::kSpellSlice.first == 215670u && HM::kSpellSlice.last == 215699u);
        CHECK(HM::kSpellSlice.first >= 215400u && HM::kSpellSlice.last <= 216399u);
        // the spells are contiguous from the slice's start
        CHECK(HM::SPELL_KINSHIP == HM::kSpellSlice.first);
        CHECK(HM::SPELL_NESTING == HM::kSpellSlice.first + HM::kSpellCount - 1);
        CHECK(HM::kSpellSlice.Contains(HM::SPELL_NESTING));
        CHECK(!ML::kSpellSlice.Contains(HM::SPELL_KINSHIP));
        // the creatures: the top of Mar'li's range, the part D3 left for D3H
        CHECK(HM::kCreatureRange.first == 301427u && HM::kCreatureRange.last == 301434u);
        for (std::uint32_t entry : { std::uint32_t(HM::NPC_AVATAR_OF_SHADRA), std::uint32_t(HM::NPC_NEST_EGG) })
        {
            CHECK(HM::kCreatureRange.Contains(entry));
            CHECK(kCreaturesMarli.Contains(entry));
        }
        for (std::uint32_t entry : { std::uint32_t(ML::NPC_SILK_COCOON), std::uint32_t(ML::NPC_BROOD_LEAPER) })
            CHECK(!HM::kCreatureRange.Contains(entry));
        // texts: D3's reserved groups 10-12
        CHECK(HM::EMOTE_TWO_BODIES == 10 && HM::SAY_INTO_THE_NEST == 11);
        CHECK(int(HM::EMOTE_TWO_BODIES) >= int(ML::kFirstHardModeText)
            && int(HM::SAY_INTO_THE_NEST) <= int(ML::kFirstHardModeText) + 2);
        CHECK(HM::AVATAR_EMOTE_FEEDS == 0);
        // tags: the Mar'li block, tag = 249 + the ML number
        CHECK(HM::TAG_KINSHIP_PARK == 249u + 16u);
        CHECK(HM::TAG_EGG_RING == 249u + 18u && std::uint32_t(HM::TAG_EGG_RING) == std::uint32_t(ML::TAG_EGG_RING));
        // ML19's Spreads are D3's Poison Shock tag (BM ZulGurubDrillTags.h: "and ML19 in the nest")
        CHECK(std::uint32_t(HM::TAG_NEST_SHOCK) == std::uint32_t(ML::TAG_POISON_SHOCK));
        std::set<std::uint32_t> const d3 = { ML::TAG_WEB_SPRAY, ML::TAG_POISON_SHOCK, ML::TAG_EGG_CARRIER,
            ML::TAG_BURSTER, ML::TAG_EGG_RING };
        CHECK(HM::TAG_KINSHIP_PARK >= 250u && HM::TAG_KINSHIP_PARK <= 269u);
        CHECK(!d3.count(HM::TAG_KINSHIP_PARK));
    }

    // Hard mode at least heroic (mem: feedback_hard-mode-at-least-heroic) on every value it changes.
    void TestAtLeastHeroic()
    {
        CHECK(HM::Tune::kHealthPerPlayer == 335000u);
        CHECK(HM::kHealthPerPlayer >= ML::Tune::kHeroicHealthPerPlayer);
        CHECK(HM::kHealthPerPlayer >= ML::Tune::kHealthPerPlayer);
        // 6.70M at 20 (SPEC), 13.4M at 40
        CHECK(DungeonKit::RaidCount::HealthFor(20, HM::kHealthPerPlayer) == 6700000u);
        CHECK(DungeonKit::RaidCount::HealthFor(40, HM::kHealthPerPlayer) == 13400000u);
        // ruling 80: the enrage at 8:00, heroic's at 6:30
        CHECK(HM::Tune::kHardEnrageMs == 480000u);
        CHECK(ML::Tune::kHardEnrageMs == 390000u);
        // the Avatar's feeding keeps D3's heroic numbers (8 s after a wrap)
        CHECK(HM::Tune::kFeedAfterWrapMs == ML::Tune::kMotherAfterWrapMs);
        // the nest shocks are D3's Poison Shock (10 yd, 25%), more of them
        CHECK(HM::Tune::kAvatarShockEveryMs == ML::Tune::kShockEveryMs);
        for (std::uint32_t held : { 10u, 20u, 30u, 40u })
            CHECK(HM::NestShockCount(held) >= 1u);
        // Kinship and Mend
        CHECK(HM::Tune::kKinshipYd == 20.f && HM::Tune::kKinshipDamagePct == 50u);
        CHECK(HM::Tune::kMendCastMs == 3000u && HM::Tune::kMendBasisPoints == 300u);
        CHECK(HM::Tune::kNestAtPct == 40.f);
        CHECK(HM::Tune::kSwapAtStacks >= 2 && HM::Tune::kSwapAtStacks < ML::Tune::kCorrosiveMaxStacks);
    }

    void TestCounts()
    {
        std::uint32_t const sizes[] = { 10, 20, 30, 40 };
        std::uint32_t const loose[] = { 5, 10, 15, 20 };      // 1 per 2
        std::uint32_t const shocks[] = { 2, 4, 6, 8 };        // 1 per 5
        for (std::size_t i = 0; i < 4; ++i)
        {
            CHECK(HM::LooseEggCount(sizes[i]) == loose[i]);
            CHECK(HM::NestShockCount(sizes[i]) == shocks[i]);
        }
        // the count is the clamped held count (10-40)
        CHECK(HM::LooseEggCount(5) == 5u && HM::LooseEggCount(60) == 20u);
        // the ring: an egg every 4 yd at 20 yd, "about 30" (ruling 79), NAVMESH's 31
        CHECK(HM::RingEggCount(HM::Tune::kRingRadiusYd, HM::Tune::kEggSpacingYd) == 31u);
        CHECK(HM::RingEggCount(0.f, 4.f) == 0u && HM::RingEggCount(20.f, 0.f) == 0u);
        // eggs at most 51 at 40 (HANDOFF section 3.7.3: "about 51")
        CHECK(HM::RingEggCount(20.f, 4.f) + HM::LooseEggCount(40) == 51u);
    }

    void TestPhase()
    {
        CHECK(HM::NestDue(40.f) && HM::NestDue(12.f) && !HM::NestDue(40.1f) && !HM::NestDue(100.f));
        CHECK(HM::KinshipOn(0.f) && HM::KinshipOn(20.f) && !HM::KinshipOn(20.01f));
        CHECK(std::strcmp(HM::PhaseName(HM::Phase::TwoBodies), "two-bodies") == 0);
        CHECK(std::strcmp(HM::PhaseName(HM::Phase::Walking), "walking") == 0);
        CHECK(std::strcmp(HM::PhaseName(HM::Phase::Nest), "nest") == 0);
    }

    // Rule 30: when do these beats meet.
    void TestBeats()
    {
        // Mend: cycle offsets 5 s and 27 s
        CHECK(HM::NextMendAt(0) == 5000u);
        CHECK(HM::NextMendAt(5000) == 27000u);
        CHECK(HM::NextMendAt(27000) == 55000u);
        CHECK(HM::NextMendAt(49999) == 55000u);
        // her 3 s bar never meets the troll kit's beats or bars (Volley 10 / 30, Drain 15-22 / 35-42, Enlarge 25-27 /
        // 45-47) nor the wrap (0), over the whole fight to the hard enrage
        struct Window
        {
            std::uint32_t from;
            std::uint32_t to;
        };
        std::vector<Window> troll;
        for (std::uint32_t c = 0; c * ML::Tune::kWrapEveryMs <= HM::Tune::kHardEnrageMs; ++c)
        {
            std::uint32_t const base = c * ML::Tune::kWrapEveryMs;
            troll.push_back({ base, base + 1 });     // the wrap
            for (std::uint32_t off : ML::Tune::kVolleyOffsetsMs)
                troll.push_back({ base + off, base + off + 1 });
            for (std::uint32_t off : ML::Tune::kDrainOffsetsMs)
                troll.push_back({ base + off, base + off + ML::Tune::kDrainMs });
            for (std::uint32_t off : ML::Tune::kEnlargeOffsetsMs)
                troll.push_back({ base + off, base + off + ML::Tune::kEnlargeCastMs });
        }
        std::uint32_t mends = 0;
        for (std::uint32_t t = HM::NextMendAt(0); t < HM::Tune::kHardEnrageMs; t = HM::NextMendAt(t))
        {
            ++mends;
            std::uint32_t const end = t + HM::Tune::kMendCastMs;
            for (Window const& w : troll)
                CHECK(end <= w.from || t >= w.to);
            // and it ends before the next Mend
            CHECK(end < HM::NextMendAt(t));
        }
        // waited out behind a cast a tick late, it still ends before her next beat
        CHECK(HM::Tune::kMendOffsetsMs[0] + HM::Tune::kMendWaitMs + HM::Tune::kMendCastMs
            <= ML::Tune::kVolleyOffsetsMs[0]);
        CHECK(HM::Tune::kMendOffsetsMs[1] + HM::Tune::kMendWaitMs + HM::Tune::kMendCastMs
            <= ML::Tune::kDrainOffsetsMs[1]);
        // two a cycle: about every 25 s ("Proposal: every 30 sec")
        CHECK(mends == 20u);
        CHECK(HM::Tune::kMendOffsetsMs[1] - HM::Tune::kMendOffsetsMs[0] >= 20000u);
        CHECK(ML::Tune::kWrapEveryMs - HM::Tune::kMendOffsetsMs[1] + HM::Tune::kMendOffsetsMs[0] <= 30000u);

        // the Avatar's shocks: D3's grid (6 s, then every 8 s)
        CHECK(HM::NextAvatarShockAt(0) == 6000u);
        CHECK(HM::NextAvatarShockAt(6000) == 14000u);
        CHECK(HM::NextAvatarShockAt(13999) == 14000u);
        // the priestess's: the Volley's beats
        CHECK(HM::NextPriestessShockAt(0) == 10000u);
        CHECK(HM::NextPriestessShockAt(10000) == 30000u);
        CHECK(HM::NextPriestessShockAt(30000) == 60000u);
        // SlipOff
        CHECK(HM::SlipOff(30000, 30000, 2000) == 32000u);
        CHECK(HM::SlipOff(31000, 30000, 2000) == 32000u);
        CHECK(HM::SlipOff(29000, 30000, 2000) == 32000u);
        CHECK(HM::SlipOff(28000, 30000, 2000) == 28000u);
        CHECK(HM::SlipOff(32000, 30000, 2000) == 32000u);
        // in the nest, from any 40% moment to the enrage: a priestess beat never lands within 2 s of the Avatar's
        for (std::uint32_t start : { 60000u, 101000u, 109000u, 180000u, 250500u })
        {
            std::vector<std::uint32_t> avatar;
            for (std::uint32_t t = HM::NextAvatarShockAt(start); t < HM::Tune::kHardEnrageMs;
                t = HM::NextAvatarShockAt(t))
                avatar.push_back(t);
            std::uint32_t priestess = 0;
            for (std::uint32_t t = HM::NextNestShockAt(start); t < HM::Tune::kHardEnrageMs; t = HM::NextNestShockAt(t))
            {
                ++priestess;
                for (std::uint32_t a : avatar)
                    CHECK(t >= a + HM::Tune::kShockSlipMs || a >= t + HM::Tune::kShockSlipMs);
                // a slip keeps it within 4 s after its Volley beat
                std::uint32_t const off = t % ML::Tune::kWrapEveryMs;
                CHECK((off >= ML::Tune::kVolleyOffsetsMs[0] && off < ML::Tune::kVolleyOffsetsMs[0] + 4000)
                    || (off >= ML::Tune::kVolleyOffsetsMs[1] && off < ML::Tune::kVolleyOffsetsMs[1] + 4000));
            }
            CHECK(priestess >= 2u);
        }
        // the known meeting: 30 s is both a Volley beat and an Avatar beat (6 + 3 x 8)
        CHECK(HM::NextNestShockAt(29000) == 32000u);
        CHECK(HM::NextNestShockAt(0) == 10000u);
    }

    void TestGeometry()
    {
        HM::Point2 const nest = HM::NestPoint();
        HM::Point2 const spawn = HM::SpawnPoint();
        HM::Point2 const field = HM::FieldPoint();
        // section 7 #20 A: the nest at the best disc, 39 yd from the field's centroid
        CHECK(nest.x == -12304.8f && nest.y == -1662.8f);
        CHECK(HM::Dist(nest, field) > 38.f && HM::Dist(nest, field) < 40.f);

        // the bodies: 22 yd apart across the way in, each 11 yd from the nest, Kinship off
        HM::BodySpots const b = HM::NestBodySpots();
        CHECK(HM::Dist(b.priestess, b.avatar) > HM::Tune::kKinshipYd);
        CHECK(!HM::KinshipOn(HM::Dist(b.priestess, b.avatar)));
        CHECK(std::fabs(HM::Dist(b.priestess, nest) - 11.f) < 0.01f);
        CHECK(std::fabs(HM::Dist(b.avatar, nest) - 11.f) < 0.01f);
        float const wayX = nest.x - spawn.x;
        float const wayY = nest.y - spawn.y;
        float const acrossX = b.avatar.x - b.priestess.x;
        float const acrossY = b.avatar.y - b.priestess.y;
        CHECK(std::fabs(wayX * acrossX + wayY * acrossY) < 1.f);
        // her leash is 100 yd from her spawn (D3's OnBeat): both bodies rooted inside it, with room
        CHECK(HM::Dist(b.priestess, spawn) < ML::Tune::kLeashYd - 5.f);
        CHECK(HM::Dist(b.avatar, spawn) < ML::Tune::kLeashYd - 5.f);
        // rule 14: every player inside the ring is a player of her fight (90 yd)
        CHECK(HM::Dist(b.priestess, nest) + HM::Tune::kRingRadiusYd < ML::Tune::kFightYd);
        // rule 19: the ring and its touch radius sit on the disc with 2 yd to spare
        CHECK(HM::Tune::kRingRadiusYd + HM::Tune::kEggTouchYd + 2.f <= kNestDiscYd);
        // the wave hatches outside the ring's eggs, on the disc
        HM::Point2 const wave = HM::NestWavePoint();
        CHECK(HM::Dist(wave, nest) > HM::Tune::kRingRadiusYd + HM::Tune::kEggTouchYd);
        CHECK(HM::Dist(wave, nest) + 2.f <= kNestDiscYd);
        CHECK(HM::Dist(wave, field) < HM::Dist(nest, field));
        // the Avatar's park: 30 yd from her spawn (Kinship off while she stands there), toward the field
        HM::Point2 const park = HM::AvatarParkPoint();
        CHECK(std::fabs(HM::Dist(park, spawn) - 30.f) < 0.01f);
        CHECK(!HM::KinshipOn(HM::Dist(park, spawn) - HM::Tune::kAvatarParkRadiusYd));
        CHECK(HM::Dist(park, field) < HM::Dist(spawn, field));
        // Toward
        HM::Point2 const t = HM::Toward({ 0.f, 0.f }, { 10.f, 0.f }, 4.f);
        CHECK(t.x == 4.f && t.y == 0.f);
        HM::Point2 const same = HM::Toward({ 1.f, 1.f }, { 1.f, 1.f }, 4.f);
        CHECK(same.x == 1.f && same.y == 1.f);

        // the ring: 31 eggs at 20 yd, about 4 yd apart (a player crossing it passes within 3 yd of one)
        std::vector<HM::Point2> const ring = HM::RingSpots(nest, 20.f, 31, 0.3f);
        CHECK(ring.size() == 31u);
        for (std::size_t i = 0; i < ring.size(); ++i)
        {
            CHECK(std::fabs(HM::Dist(ring[i], nest) - 20.f) < 0.01f);
            float const gap = HM::Dist(ring[i], ring[(i + 1) % ring.size()]);
            CHECK(gap > 3.9f && gap < 4.2f);
            CHECK(gap / 2.f < HM::Tune::kEggTouchYd);
        }
        // DiscGrid
        std::vector<HM::Point2> const grid = HM::DiscGrid(nest, 3.f, 15.f, 1.5f);
        CHECK(!grid.empty());
        for (HM::Point2 const& p : grid)
            CHECK(HM::Dist(p, nest) >= 3.f && HM::Dist(p, nest) <= 15.f);
        CHECK(HM::DiscGrid(nest, 5.f, 4.f, 1.f).empty() && HM::DiscGrid(nest, 0.f, 4.f, 0.f).empty());
    }

    void TestPickSpaced()
    {
        std::vector<HM::Point2> const cand = { { 0.f, 0.f }, { 1.f, 0.f }, { 3.f, 0.f }, { 10.f, 0.f }, { 20.f, 0.f } };
        std::vector<std::size_t> const order = { 0, 1, 2, 3, 4 };
        // spacing 2.5: 0, 3, 10, 20 (1 is too near 0)
        std::vector<std::size_t> const a = HM::PickSpaced(cand, order, 9, {}, 2.5f);
        CHECK((a == std::vector<std::size_t>{ 0, 2, 3, 4 }));
        // a keepout of 2 yd round (10, 0) and the count cap
        std::vector<std::size_t> const b = HM::PickSpaced(cand, order, 2, { { { 10.f, 0.f }, 2.f } }, 2.5f);
        CHECK((b == std::vector<std::size_t>{ 0, 2 }));
        std::vector<std::size_t> const c = HM::PickSpaced(cand, { 3, 4, 7 }, 9, { { { 10.f, 0.f }, 2.f } }, 0.f);
        CHECK((c == std::vector<std::size_t>{ 4 }));
        // InsideAny is strict at the edge
        CHECK(!HM::InsideAny({ 2.f, 0.f }, { { { 0.f, 0.f }, 2.f } }));
        CHECK(HM::InsideAny({ 1.9f, 0.f }, { { { 0.f, 0.f }, 2.f } }));
    }

    // A shuffle of 0..n-1 (a stride coprime with n, the seed's offset): the C++'s RandomShuffle stands in.
    std::vector<std::size_t> Perm(std::size_t n, std::size_t seed)
    {
        std::size_t stride = 7919 * (2 * seed + 1);
        while (n > 1 && std::gcd(stride, n) != 1)
            ++stride;
        std::vector<std::size_t> out(n);
        for (std::size_t i = 0; i < n; ++i)
            out[i] = (i * stride + seed) % n;
        return out;
    }

    // The haul's landing room (the C++ order: ring, loose eggs off the bodies and the tank spots, then the landing
    // grid off every egg): 20 and 40 players get spaced spots; the tanks land beside their bodies, clear of eggs.
    void TestLandingRoom()
    {
        HM::Point2 const nest = HM::NestPoint();
        HM::BodySpots const b = HM::NestBodySpots();
        HM::Point2 const herTank = HM::Toward(b.priestess, nest, HM::Tune::kTankLandYd);
        HM::Point2 const itsTank = HM::Toward(b.avatar, nest, HM::Tune::kTankLandYd);
        for (std::uint32_t held : { 10u, 20u, 30u, 40u })
            for (std::uint32_t seed : { 1u, 7u, 13u })
            {
                std::vector<HM::Point2> eggs = HM::RingSpots(nest, HM::Tune::kRingRadiusYd,
                    HM::RingEggCount(HM::Tune::kRingRadiusYd, HM::Tune::kEggSpacingYd), 0.1f * float(seed));
                std::vector<HM::Point2> const looseCand = HM::DiscGrid(nest, HM::Tune::kLooseEggMinYd,
                    HM::Tune::kLooseEggMaxYd, HM::Tune::kGridStepYd);
                std::vector<std::size_t> const order = Perm(looseCand.size(), seed);
                std::vector<HM::Keepout> const looseKeep = { { b.priestess, HM::Tune::kLooseEggBodyClearYd },
                    { b.avatar, HM::Tune::kLooseEggBodyClearYd }, { herTank, HM::Tune::kLandEggClearYd },
                    { itsTank, HM::Tune::kLandEggClearYd } };
                std::vector<std::size_t> const loose = HM::PickSpaced(looseCand, order, HM::LooseEggCount(held),
                    looseKeep, HM::Tune::kLooseEggSpacingYd);
                // every loose egg the count asks for fits
                CHECK(loose.size() == HM::LooseEggCount(held));
                for (std::size_t i : loose)
                    eggs.push_back(looseCand[i]);
                // the tanks' spots stay clear of every egg's touch
                for (HM::Point2 const& e : eggs)
                {
                    CHECK(HM::Dist(e, herTank) >= HM::Tune::kEggTouchYd);
                    CHECK(HM::Dist(e, itsTank) >= HM::Tune::kEggTouchYd);
                }
                std::vector<HM::Keepout> keep;
                for (HM::Point2 const& e : eggs)
                    keep.push_back({ e, HM::Tune::kLandEggClearYd });
                keep.push_back({ b.priestess, HM::Tune::kLandBodyClearYd });
                keep.push_back({ b.avatar, HM::Tune::kLandBodyClearYd });
                keep.push_back({ herTank, HM::Tune::kLandSpacingYd });
                keep.push_back({ itsTank, HM::Tune::kLandSpacingYd });
                std::vector<HM::Point2> const cand = HM::DiscGrid(nest, 0.f, HM::Tune::kLandMaxYd,
                    HM::Tune::kGridStepYd);
                std::vector<std::size_t> const landOrder = Perm(cand.size(), seed + 1);
                std::uint32_t const others = DungeonKit::RaidCount::Clamp(held) - 2;
                std::vector<std::size_t> const spaced = HM::PickSpaced(cand, landOrder, others, keep,
                    HM::Tune::kLandSpacingYd);
                std::vector<std::size_t> const any = HM::PickSpaced(cand, landOrder, cand.size(), keep, 0.f);
                // up to 30 players land 2.5 yd apart; 40 have at least a clear spot each (about half closer)
                if (held <= 30)
                    CHECK(spaced.size() == others);
                CHECK(any.size() >= others);
                for (std::size_t i : any)
                {
                    CHECK(HM::Dist(cand[i], nest) <= HM::Tune::kLandMaxYd);
                    for (HM::Point2 const& e : eggs)
                        CHECK(HM::Dist(cand[i], e) > HM::Tune::kEggTouchYd);
                }
            }
    }

    void TestEggs()
    {
        std::vector<HM::Point2> const eggs = { { 0.f, 0.f }, { 10.f, 0.f } };
        std::vector<bool> live = { true, true };
        HM::EggWatch w;
        w.Reset(eggs.size());
        // a player 2 yd from egg 0: 11 steps of 250 ms are 2.75 s, the 12th hatches it (3 s)
        std::vector<HM::Walker> const near = { { 1, { 2.f, 0.f } } };
        for (int i = 0; i < 11; ++i)
            CHECK(w.Update(eggs, live, near, 250).empty());
        CHECK(w.Longest(0) == 2750u);
        std::vector<std::size_t> const h = w.Update(eggs, live, near, 250);
        CHECK(h.size() == 1u && h[0] == 0u);
        CHECK(w.Longest(0) == 0u);
        // stepping out starts the clock again
        w.Reset(eggs.size());
        for (int i = 0; i < 10; ++i)
            w.Update(eggs, live, near, 250);
        CHECK(w.Update(eggs, live, { { 1, { 5.f, 0.f } } }, 250).empty());
        CHECK(w.Longest(0) == 0u);
        for (int i = 0; i < 11; ++i)
            CHECK(w.Update(eggs, live, near, 250).empty());
        // two players taking turns never add up (per player)
        w.Reset(eggs.size());
        std::vector<HM::Walker> const a = { { 1, { 1.f, 0.f } } };
        std::vector<HM::Walker> const b = { { 2, { -1.f, 0.f } } };
        for (int i = 0; i < 20; ++i)
            CHECK(w.Update(eggs, live, (i / 4) % 2 ? b : a, 250).empty());
        // two players together: the first to reach 3 s hatches it once
        w.Reset(eggs.size());
        std::vector<HM::Walker> const both = { { 1, { 1.f, 0.f } }, { 2, { 0.f, 2.9f } } };
        std::size_t hatches = 0;
        for (int i = 0; i < 24; ++i)
            hatches += w.Update(eggs, live, both, 250).size();
        CHECK(hatches == 2u);   // hatched at 3 s, the clocks start over, hatched again at 6 s (the script kills it)
        // the edge: exactly 3 yd counts, past it does not
        w.Reset(eggs.size());
        std::size_t edge = 0;
        for (int i = 0; i < 12; ++i)
            edge += w.Update(eggs, live, { { 3, { 13.f, 0.f } } }, 250).size();
        CHECK(edge == 1u);
        w.Reset(eggs.size());
        for (int i = 0; i < 20; ++i)
            CHECK(w.Update(eggs, live, { { 3, { 13.1f, 0.f } } }, 250).empty());
        // a hatched egg is never watched
        live = { false, true };
        w.Reset(eggs.size());
        for (int i = 0; i < 20; ++i)
            CHECK(w.Update(eggs, live, near, 250).empty());

        // a Poison Shock landing within 5 yd
        live = { true, true };
        std::vector<std::size_t> const s = HM::EggsWithin(eggs, live, { 5.f, 0.f }, HM::Tune::kShockHatchYd);
        CHECK(s.size() == 2u);
        CHECK(HM::EggsWithin(eggs, live, { 5.1f, 0.f }, HM::Tune::kShockHatchYd).size() == 1u);
        live = { false, true };
        CHECK(HM::EggsWithin(eggs, live, { 5.f, 0.f }, HM::Tune::kShockHatchYd).size() == 1u);
        // the shock's radius reaches past the touch (the carrier must find 5 yd, not 3)
        CHECK(HM::Tune::kShockHatchYd > HM::Tune::kEggTouchYd);
        CHECK(HM::Tune::kShockRoomYd < HM::Tune::kRingRadiusYd);
    }

    // R-PRI-A M1: Mar'li's half of a hit now carries the engine's damage type (a Spell or Melee kind), so one cleave or
    // AoE over both bodies joins one cast and comes off the shared bar once; the old NODAMAGE path (Other) counted
    // it twice.
    // R-PRI-A m2: the haul keeps a player in the air 2 s at most (ruling 15), at 30 yd/s or faster.
    void TestHaulAirtime()
    {
        CHECK(HM::HaulSpeed(0.f) == HM::Tune::kHaulSpeedXY);
        CHECK(HM::HaulSpeed(60.f) == HM::Tune::kHaulSpeedXY);
        for (float d : { 61.f, 90.f, 100.f, 140.f })
        {
            CHECK(HM::HaulSpeed(d) > HM::Tune::kHaulSpeedXY);
            CHECK(d / HM::HaulSpeed(d) * 1000.f <= float(HM::Tune::kHaulMaxAirMs) + 0.5f);
        }
        CHECK(HM::Tune::kHaulMaxAirMs <= 2000u);
    }

    void TestSharedBarOnce()
    {
        using DungeonKit::HealthPool;
        using DungeonKit::PoolHit;
        using DungeonKit::PoolHitKind;
        std::uint64_t const attacker = 7;
        std::uint64_t const marli = 1;
        std::uint64_t const avatar = 2;
        for (PoolHitKind kind : { PoolHitKind::Spell, PoolHitKind::Melee })
        {
            HealthPool pool(1000000);
            pool.Damage(PoolHit{ attacker, kind, marli, 10000, 5000 });
            HealthPool::Result const second = pool.Damage(PoolHit{ attacker, kind, avatar, 10000, 5100 });
            CHECK(second.merged && second.change == 0);
            CHECK(pool.Current() == 990000u);
        }
        HealthPool old(1000000);
        old.Damage(PoolHit{ attacker, PoolHitKind::Other, marli, 10000, 5000 });
        old.Damage(PoolHit{ attacker, PoolHitKind::Spell, avatar, 10000, 5100 });
        CHECK(old.Current() == 980000u);
    }
}

int main()
{
    TestIds();
    TestAtLeastHeroic();
    TestCounts();
    TestPhase();
    TestBeats();
    TestGeometry();
    TestPickSpaced();
    TestLandingRoom();
    TestEggs();
    TestHaulAirtime();
    TestSharedBarOnce();
    return Report("zg_marli_hard_mode_test");
}
