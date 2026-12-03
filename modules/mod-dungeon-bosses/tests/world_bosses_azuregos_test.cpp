// Host tests for T1 world bosses W1, Azuregos (HANDOFF section 3.7.1, section 5): AzuregosLogic.h against the build
// spec (AZ1-AZ14) and section 3.6: the slice, the rotating answer (never the same twice running, every answer seen),
// the attunement each answer sets, the cycle's clock (the landing, the answer, storms 10 / 22 s, Chill 8 s, bombs 8 /
// 18 s, the Blast window to the next Vacuum), the beat rule (RB-17), the Stolen Mana feed and its threshold at 10-40,
// Arcane Blast's restart, Arcane Charge and Ascendant Magic adding up, Ascendant Magic over a 540 s bot kill, Brittle's
// double and its 75% cap, Chill's growing slow, the picks (Living Bomb never the current tank, Chill takes the tanks),
// the F-1c fixes (Backlash out of the Blast window, storms off the landing ring and the safe center, the Vacuum's
// center reach, the discs, a Blast failing with neither hook), the F-2 rulings (Brittle 90 s meets a 60 s repeat Frost
// Breath; 4 Stolen Mana per player gives two Backlashes in 7 of 8 clean 270 s kills; the Vacuum's reach on the plane)
// and the boss file's wiring (the descriptor, the drill tags, the kick flag, no test knob).
#include "../src/WorldBosses/AzuregosLogic.h"
#include "DungeonKitRaidCount.h"
#include "check.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <regex>
#include <set>
#include <sstream>
#include <string>
#include <vector>

using namespace WorldBossesRework;
using namespace WorldBossesAzuregos;

namespace
{
    std::string ReadFile(std::filesystem::path const& path)
    {
        std::ifstream in(path);
        std::stringstream text;
        text << in.rdbuf();
        return text.str();
    }

    std::filesystem::path SourceDir()
    {
        return std::filesystem::absolute(std::filesystem::path(__FILE__)).parent_path().parent_path() / "src"
            / "WorldBosses";
    }

    std::size_t Count(std::string const& text, std::string const& what)
    {
        std::size_t n = 0;
        for (std::size_t at = text.find(what); at != std::string::npos; at = text.find(what, at + what.size()))
            ++n;
        return n;
    }

    bool Near(float a, float b, float eps = 0.001f)
    {
        return std::fabs(a - b) <= eps;
    }

    // A deterministic rng(n) -> [0, n) for the picker.
    struct Lcg
    {
        std::uint64_t state = 12345;
        std::uint32_t operator()(std::uint32_t n)
        {
            state = state * 6364136223846793005ULL + 1442695040888963407ULL;
            return std::uint32_t((state >> 33) % n);
        }
    };

    void TestSlice()
    {
        CHECK(kSpellSlice.first == 215220 && kSpellSlice.last == 215289);
        CHECK(SPELL_VACUUM_BAR == 215220);
        CHECK(SPELL_BOMB_CARRIER == kSpellSlice.first + kSpellCount - 1);
        CHECK(SPELL_MARK_OF_FROST == 215244 && SPELL_AURA_OF_FROST == 215245);
        CHECK(NPC_MANASTORM == 301305 && kCreatureSlice.Contains(NPC_MANASTORM));
        // The answers' looks are distinct and inside the slice.
        std::set<std::uint32_t> ids;
        for (std::uint32_t i = 0; i < kAnswerCount; ++i)
        {
            AnswerLook const l = LookOf(static_cast<Answer>(i));
            for (std::uint32_t id : { l.bar, l.hit, l.glow })
            {
                CHECK(kSpellSlice.Contains(id));
                ids.insert(id);
            }
            CHECK(l.emote >= kAzuregos.firstNewTextGroup && l.emote <= EMOTE_IMPLOSION);
        }
        CHECK(ids.size() == 9);
        CHECK(LookOf(Answer::Frost).tag == TAG_FROST_BREATH && LookOf(Answer::Fire).tag == TAG_FLAME_NOVA
            && LookOf(Answer::Arcane).tag == TAG_IMPLOSION);
        CHECK(EMOTE_BACKLASH == 6);
        // Text groups 3-6 are W1's (section 3.3); 0-2 stock.
        CHECK(SAY_VACUUM == 0 && SAY_AGGRO == 1 && SAY_KILL == 2);
        CHECK(std::string(AnswerName(Answer::Arcane)) == "arcane");
        CHECK(AnswerByName("frost") == Answer::Frost && AnswerByName("fire") == Answer::Fire);
        CHECK(!AnswerByName("fir") && !AnswerByName("frosty"));
    }

    void TestAnswerPicker()
    {
        AnswerPicker picker;
        Lcg rng;
        std::map<Answer, std::uint32_t> seen;
        std::optional<Answer> last;
        for (int i = 0; i < 3000; ++i)
        {
            Answer const a = picker.Next(rng);
            if (last)
                CHECK(a != *last);
            ++seen[a];
            last = a;
        }
        CHECK(seen.size() == 3);
        for (auto const& [a, n] : seen)
            CHECK(n > 800 && n < 1200);
        // An rng returning its top value never repeats or overflows.
        AnswerPicker top;
        auto high = [](std::uint32_t n) { return n - 1; };
        Answer const first = top.Next(high);
        CHECK(first == Answer::Arcane);
        CHECK(top.Next(high) == Answer::Fire);
        CHECK(top.Next(high) == Answer::Arcane);
        auto low = [](std::uint32_t) { return 0u; };
        AnswerPicker bottom;
        CHECK(bottom.Next(low) == Answer::Frost);
        CHECK(bottom.Next(low) == Answer::Fire);
        CHECK(bottom.Next(low) == Answer::Frost);
        // Out-of-range rng values are clamped.
        AnswerPicker wild;
        auto huge = [](std::uint32_t) { return 99u; };
        CHECK(wild.Next(huge) == Answer::Arcane);
        CHECK(wild.Next(huge) == Answer::Fire);
        // Force refuses a repeat.
        AnswerPicker forced;
        CHECK(forced.Force(Answer::Fire));
        CHECK(!forced.Force(Answer::Fire));
        CHECK(forced.Force(Answer::Frost));
        CHECK(forced.Next(low) == Answer::Fire);
        forced.Reset();
        CHECK(!forced.Last());
    }

    void TestCycle()
    {
        Cycle const c = CycleFrom(30000);
        CHECK(c.landingAt == 32000);
        CHECK(c.answerAt == 32500);
        CHECK(c.resolveAt == 35500);
        CHECK(c.stormAt[0] == 40000 && c.stormAt[1] == 52000);
        CHECK(c.chillAt == 43500);
        CHECK(c.bombAt[0] == 43500 && c.bombAt[1] == 53500);
        CHECK(c.nextVacuumAt == 60000);
        // Every timer of a cycle happens before the next Vacuum; the last bomb's fuse ends before it too.
        CHECK(c.bombAt[1] + Tune::kBombFuseMs < c.nextVacuumAt);
        CHECK(c.chillAt + Tune::kChillMs < c.nextVacuumAt);
        // The second wave's storms outlive the cycle (20 s), the first ends with it.
        CHECK(c.stormAt[0] + Tune::kStormMarkerMs + Tune::kStormLifeMs <= c.nextVacuumAt + 2000);
        // Storms at 20 players: about 3.3 up on average (two waves of 2, 20 s each, every 30 s: 8 x 20 / 30 / 2 ...).
        float const avgUp = float(2 * 2 * Tune::kStormLifeMs) / float(Tune::kVacuumEveryMs);
        CHECK(avgUp > 2.6f && avgUp < 2.7f);

        // RB-17: a late beat never starves the next.
        CHECK(NextBeat(30000, 30000, 30000) == 60000);
        CHECK(NextBeat(30000, 33000, 30000) == 60000);
        CHECK(NextBeat(30000, 50000, 30000) == 65000);

        // AZ10: about 8 Blasts a window from the landing (5.5 s) to the Vacuum (30 s), one every 3 s.
        std::uint32_t at = c.resolveAt;
        std::uint32_t blasts = 0;
        while (BlastFits(at, c.nextVacuumAt))
        {
            ++blasts;
            at += Tune::kBlastCastMs + Tune::kBlastGapAfterLandMs;
        }
        CHECK(blasts == 8);
        CHECK(!BlastFits(c.nextVacuumAt - 1999, c.nextVacuumAt));
        CHECK(BlastFits(c.nextVacuumAt - 2000, c.nextVacuumAt));
        // Every Blast kicked at 1.5 s: about 10 tries a window (the restart is 1 s).
        at = c.resolveAt;
        std::uint32_t tries = 0;
        while (BlastFits(at, c.nextVacuumAt))
        {
            ++tries;
            at += 1500 + Tune::kBlastRestartMs;
        }
        CHECK(tries == 10);
        CHECK(Tune::kBlastRestartMs == 1000);
        // When the next answer cannot be Arcane, a Backlash only has to end before the Vacuum.
        CHECK(BacklashFits(c.nextVacuumAt - 3000, c.nextVacuumAt, false, false));
        CHECK(!BacklashFits(c.nextVacuumAt - 2999, c.nextVacuumAt, false, false));
        // Design batch 5 A (R-1 AZ m2): never inside a Blast window, whatever the time.
        CHECK(!BacklashFits(c.resolveAt, c.nextVacuumAt, true, false));
        CHECK(!BacklashFits(c.resolveAt + 10000, c.nextVacuumAt, true, true));
        // And when the next answer may be Arcane, Reflection (10 s) is gone when that window opens (the next
        // landing + 0.5 s + 3 s): the last start is 7.5 s before the next Vacuum.
        CHECK(NextWindowOpensAt(c.nextVacuumAt) == c.nextVacuumAt + 5500);
        CHECK(BacklashFits(c.nextVacuumAt - 7500, c.nextVacuumAt, false, true));
        CHECK(!BacklashFits(c.nextVacuumAt - 7499, c.nextVacuumAt, false, true));
        CHECK(c.nextVacuumAt - 7500 + Tune::kBacklashBarMs + Tune::kReflectionMs
            <= CycleFrom(c.nextVacuumAt).resolveAt);
        // A Backlash right after a non-Arcane landing always fits (it has the cycle to itself).
        CHECK(BacklashFits(c.resolveAt, c.nextVacuumAt, false, true));
    }

    void TestStormsAndLanding()
    {
        // Design batch 6 A: the +22 s wave outlives the next landing and is kept out; the +10 s wave ends with it.
        Cycle const c = CycleFrom(30000);
        CHECK(!StormOutlivesLanding(c.stormAt[0], c.nextVacuumAt));
        CHECK(StormOutlivesLanding(c.stormAt[1], c.nextVacuumAt));
        // A late first wave (within the slack) is still not kept out; a storm forced late in the cycle is.
        CHECK(!StormOutlivesLanding(c.stormAt[0] + 400, c.nextVacuumAt));
        CHECK(StormOutlivesLanding(c.stormAt[0] + 600, c.nextVacuumAt));
        // The kept-out radius clears the landing ring and the Implosion's safe center.
        CHECK(Near(Tune::kStormKeepOutYd, 18.f));
        CHECK(Tune::kStormKeepOutYd - Tune::kStormRadiusYd >= Tune::kImplosionInnerYd);
        CHECK(Tune::kStormKeepOutYd - Tune::kStormRadiusYd - Tune::kStormLandingMarginYd >= Tune::kRingMaxYd);

        Point2 const center{ 100.f, 200.f };
        // A spot inside is pushed out along his bearing to it; one already outside stays.
        Point2 const in = KeepOut(center, { 105.f, 200.f }, Tune::kStormKeepOutYd, 0.f);
        CHECK(Near(in.x, 118.f) && Near(in.y, 200.f));
        Point2 const diag = KeepOut(center, { 103.f, 204.f }, Tune::kStormKeepOutYd, 0.f);
        CHECK(Near(std::hypot(diag.x - center.x, diag.y - center.y), 18.f, 0.01f));
        CHECK(Near((diag.x - center.x) / 18.f, 0.6f, 0.01f) && Near((diag.y - center.y) / 18.f, 0.8f, 0.01f));
        Point2 const far = KeepOut(center, { 130.f, 200.f }, Tune::kStormKeepOutYd, 0.f);
        CHECK(Near(far.x, 130.f) && Near(far.y, 200.f));
        // A spot on his center goes out on the given bearing.
        Point2 const onTop = KeepOut(center, center, Tune::kStormKeepOutYd, 3.14159265f / 2.f);
        CHECK(Near(onTop.x, 100.f, 0.01f) && Near(onTop.y, 218.f, 0.01f));

        // Every point of the 3-8 yd ring is clear of a kept-out storm on any bearing.
        bool ringClear = true;
        for (int sb = 0; sb < 16; ++sb)
        {
            float const sa = 2.f * 3.14159265f * float(sb) / 16.f;
            std::vector<Point2> const storms{ KeepOut(center, center, Tune::kStormKeepOutYd, sa) };
            for (int b = 0; b < 72; ++b)
                for (float r : { Tune::kRingMinYd, 5.5f, Tune::kRingMaxYd })
                {
                    float const a = 2.f * 3.14159265f * float(b) / 72.f;
                    ringClear = ringClear
                        && ClearOfStorms(center.x + r * std::cos(a), center.y + r * std::sin(a), storms);
                }
        }
        CHECK(ringClear);
        // A storm left where it was (he moved, or the first wave) blocks the cells it covers, plus the margin.
        std::vector<Point2> const live{ { 106.f, 200.f } };
        CHECK(!ClearOfStorms(104.f, 200.f, live));
        CHECK(!ClearOfStorms(106.f + 8.9f, 200.f, live));
        CHECK(ClearOfStorms(106.f + 9.1f, 200.f, live));
        CHECK(ClearOfStorms(104.f, 200.f, std::vector<Point2>{}));

        // R-1 AZ N1: the Vacuum's reach is 50 yd from his center (not the ~68 yd edge-to-edge). RF-1 n6: on the
        // plane with the shapes' 6 yd height band, so a player 49 yd out and 10 yd up (shown outside the Donut) stays.
        CHECK(InVacuumReach(50.f, 0.f) && InVacuumReach(3.f, 0.f));
        CHECK(!InVacuumReach(50.1f, 0.f) && !InVacuumReach(68.f, 0.f));
        CHECK(InVacuumReach(49.f, 6.f) && InVacuumReach(49.f, -6.f));
        CHECK(!InVacuumReach(49.f, 10.f) && !InVacuumReach(49.f, -6.1f) && !InVacuumReach(3.f, 6.1f));
        // The 3D distance of 49 yd out and 10 yd up is about 50.01: in or out, it was never the shapes' answer.
        CHECK(Tune::kVacuumZBandYd == 6.f);

        // R-1 AZ m4, HANDOFF section 3.10: the discs and their scales (3.1 Nova, 2.1 safe center, 1.67 storm).
        CHECK(Tune::kDiscFireDisplay == 90874 && Tune::kDiscArcaneDisplay == 90871 && Tune::kDiscFrostDisplay == 90831);
        CHECK(Near(DiscScale(Tune::kNovaRadiusYd), 3.125f));
        CHECK(Near(DiscScale(Tune::kImplosionInnerYd), 2.083f, 0.001f));
        CHECK(Near(DiscScale(Tune::kStormRadiusYd), 1.667f, 0.001f));
    }

    void TestNumbers()
    {
        // Section 3.6, the spec's percents.
        CHECK(Tune::kAnswerPct == 50.f && Tune::kStormTickPct == 10.f && Tune::kBacklashPct == 30.f);
        CHECK(Tune::kChillFreezePct == 25.f && Tune::kBombBystanderPct == 40.f && Tune::kBombCarrierPct == 25.f);
        CHECK(Tune::kBlastTankPct == 40.f && Tune::kChargeBonusPct == 25.f && Tune::kAscendantPctPerVacuum == 5.f);
        CHECK(Tune::kStormManaPct == 4 && Tune::kBreathSlowPct == 40 && Tune::kBreathSlowMs == 6000);
        CHECK(Tune::kBrittleMs == 90000 && Tune::kChargeMs == 60000 && Tune::kReflectionMs == 10000);
        CHECK(Tune::kNovaRadiusYd == 15.f && Tune::kImplosionInnerYd == 10.f && Tune::kImplosionOuterYd == 50.f);
        CHECK(Tune::kBreathAngleDeg == 120.f && Tune::kBreathLengthYd == 30.f && Tune::kStormRadiusYd == 8.f);
        CHECK(Tune::kVacuumRadiusYd == 50.f && Tune::kRingMinYd == 3.f && Tune::kRingMaxYd == 8.f);
        CHECK(Tune::kBombRadiusYd == 10.f && Tune::kBombFuseMs == 6000 && Tune::kChillMs == 10000);
        // The 0.20 donut (section 7 #22 A).
        CHECK(Near(Tune::kImplosionInnerYd / Tune::kImplosionOuterYd, 0.20f));

        // AZ11: +5% per Vacuum, no cap; ruling 23: the answers pass 75% from the eleventh Vacuum (the tenth is 75%).
        CHECK(Near(AscendantFactor(0), 1.f) && Near(AscendantFactor(9), 1.45f));
        CHECK(Near(Scaled(Tune::kAnswerPct, 10), 75.f));
        CHECK(Scaled(Tune::kAnswerPct, 11) > 75.f);
        // A 540 s bot kill (section 3.6): 18 Vacuums (30 s, then every 30 s), +90%: the answers at 95%.
        std::uint32_t vacuums = 0;
        for (std::uint32_t t = Tune::kFirstVacuumMs; t <= 540000; t += Tune::kVacuumEveryMs)
            ++vacuums;
        CHECK(vacuums == 18);
        CHECK(Near(Scaled(Tune::kAnswerPct, vacuums), 95.f));
        // A 270 s spec kill: 9 Vacuums, +45%.
        CHECK((270000 - Tune::kFirstVacuumMs) / Tune::kVacuumEveryMs + 1 == 9);

        // AZ10 + section 7 #27 A: Arcane Charge and Ascendant Magic add up.
        CHECK(Tune::kBlastBonusesAdd);
        CHECK(Near(BlastPct(0, 0), 40.f));
        CHECK(Near(BlastPct(1, 0), 50.f));
        CHECK(Near(BlastPct(4, 0), 80.f));
        CHECK(Near(BlastPct(0, 4), 48.f));
        CHECK(Near(BlastPct(2, 4), 40.f * (1.f + 0.5f + 0.2f)));
        CHECK(BlastPct(2, 4) < 40.f * 1.5f * 1.2f);

        // AZ2 + AZ12: Brittle doubles the breath on the bearer; design batch 4 A caps the double at 75%.
        CHECK(Near(FrostBreathTankPct(false, 0), 50.f));
        CHECK(Near(FrostBreathTankPct(false, 2), 55.f));
        CHECK(Near(FrostBreathTankPct(true, 0), 75.f));
        CHECK(Near(FrostBreathTankPct(true, 2), 75.f));
        CHECK(Near(FrostBreathTankPct(true, 18), 75.f));
        CHECK(Near(BrittleExtraPct(0), 25.f));
        CHECK(Near(BrittleExtraPct(5), 12.5f));
        CHECK(Near(BrittleExtraPct(10), 0.f) && Near(BrittleExtraPct(18), 0.f));
        for (std::uint32_t v = 0; v <= 9; ++v)
            CHECK(Near(Scaled(Tune::kAnswerPct, v) + BrittleExtraPct(v), FrostBreathTankPct(true, v)));
        // The damage cap: 75% of maximum health in all, the cone's own hit counted.
        CHECK(Near(BrittleCapDamage(20000.f, 0.f), 15000.f));
        CHECK(Near(BrittleCapDamage(20000.f, 10000.f), 5000.f));
        CHECK(Near(BrittleCapDamage(20000.f, 16000.f), 0.f));
        // User 13 B (re-rules design batch 2): a Frost answer lands at the same point of its cycle and never twice
        // running, so the soonest repeat lands 60 s after the last; Brittle (on at that landing) is still up then, so
        // a tank who did not swap takes the capped double.
        std::uint32_t const frostLanding = CycleFrom(Tune::kFirstVacuumMs).resolveAt;
        std::uint32_t const repeatFrost = CycleFrom(Tune::kFirstVacuumMs + 2 * Tune::kVacuumEveryMs).resolveAt;
        CHECK(repeatFrost - frostLanding == 2 * Tune::kVacuumEveryMs);
        CHECK(frostLanding + Tune::kBrittleMs > repeatFrost);
        CHECK(Tune::kBrittleMs > 2 * Tune::kVacuumEveryMs);
        // Ruling 5: no single failure kills from full health at the start (hits top out at 75%): every hit's base.
        for (float pct : { Tune::kAnswerPct, Tune::kStormTickPct, Tune::kBacklashPct, Tune::kChillFreezePct,
            Tune::kBombBystanderPct, Tune::kBombCarrierPct, Tune::kBlastTankPct, FrostBreathTankPct(true, 0) })
            CHECK(pct <= 75.f);

        // AZ8: the slow grows each second, 10% to 40% by 10 s, never past it.
        CHECK(ChillSlowPct(0) == 10);
        CHECK(ChillSlowPct(999) == 10);
        CHECK(ChillSlowPct(1000) == 13);
        CHECK(ChillSlowPct(9000) == 37);
        CHECK(ChillSlowPct(10000) == 40);
        CHECK(ChillSlowPct(60000) == 40);
        for (std::uint32_t ms = 0; ms + 1000 <= 20000; ms += 1000)
            CHECK(ChillSlowPct(ms + 1000) >= ChillSlowPct(ms));
        // Ruling 20: a slowed player covers about 12.6 yd in 3 s (40%): the slow's top is the stock Chill's 40%.
        CHECK(Near(7.f * (1.f - float(Tune::kChillSlowMaxPct) / 100.f) * 3.f, 12.6f, 0.01f));
        CHECK(Tune::kChillSlowMaxPct == Tune::kBreathSlowPct);
    }

    void TestStolenMana()
    {
        // User 12 B: 4 per player, 40 / 80 / 120 / 160 (section 3.6 had 5 per player).
        CHECK(BacklashThreshold(10) == 40 && BacklashThreshold(20) == 80);
        CHECK(BacklashThreshold(30) == 120 && BacklashThreshold(40) == 160);
        // The threshold follows the clamped held count.
        CHECK(BacklashThreshold(DungeonKit::RaidCount::Clamp(5)) == 40);
        CHECK(BacklashThreshold(DungeonKit::RaidCount::Clamp(45)) == 160);

        StolenMana m;
        // Design batch 3 B: 1 per storm per 3 s.
        for (int s = 0; s < 3; ++s)
            m.Feed(1, 0);
        CHECK(m.Mana() == 1 && m.Parts() == 3);
        // 1 per player inside per second.
        m.Feed(0, 3);
        CHECK(m.Mana() == 4);
        m.Empty();
        CHECK(m.Mana() == 0 && m.Shown() == 0);

        // Two waves of two 20 s storms every 30 s keep 2.67 up at 20: the meter fills every 90 s of clean play.
        float const avgUp = 2.f * 2.f * 20.f / 30.f;
        CHECK(Near(CleanSecondsToBacklash(20, avgUp), 90.f, 0.1f));
        // At every size the clean pace is the same (storms 1 per 10, threshold 4 per player).
        for (std::uint32_t n : { 10u, 20u, 30u, 40u })
        {
            float const storms = avgUp * float(DungeonKit::RaidCount::Targets(n, Tune::kStormPerK)) / 2.f;
            CHECK(Near(CleanSecondsToBacklash(n, storms), 90.f, 0.1f));
        }

        // A clean 20 player fight as built (nobody inside), meter only: full at 132 s and 222 s (user 12 B; at 5 per
        // player it was 153 s and 267 s).
        auto liveAt = [](std::uint32_t t, std::uint32_t n)
        {
            std::uint32_t live = 0;
            for (std::uint32_t v = Tune::kFirstVacuumMs / 1000; v <= t; v += Tune::kVacuumEveryMs / 1000)
                for (std::uint32_t off : Tune::kStormAfterVacuumMs)
                {
                    std::uint32_t const on = v + (off + Tune::kStormMarkerMs) / 1000;
                    if (t >= on && t < on + Tune::kStormLifeMs / 1000)
                        live += DungeonKit::RaidCount::Targets(n, Tune::kStormPerK);
                }
            return live;
        };
        StolenMana clean;
        std::vector<std::uint32_t> fills;
        for (std::uint32_t t = 0; t < 270; ++t)
        {
            clean.Feed(liveAt(t, 20), 0);
            if (clean.Full(20))
            {
                fills.push_back(t);
                clean.Empty();
            }
        }
        CHECK(fills.size() == 2);
        CHECK(fills.size() == 2 && fills[0] == 132 && fills[1] == 222);

        // With the Backlash's own waits (the Vacuum's gathering, an Arcane window, Reflection clear of the next window:
        // design batch 5 A) and the meter emptying at the hit. `arcane` bit k: the answer of the Vacuum at 30 + 30k s
        // is Arcane (never twice running). Returns the bar starts before `killMs`.
        auto backlashStarts = [&liveAt](std::uint32_t arcane, std::uint32_t killMs, std::uint32_t n)
        {
            StolenMana meter;
            std::vector<std::uint32_t> starts;
            bool pending = false;
            std::uint32_t hitAt = 0;
            for (std::uint32_t ms = 0; ms < killMs; ms += 500)
            {
                if (ms % 1000 == 0)
                {
                    meter.Feed(liveAt(ms / 1000, n), 0);
                    if (!pending && !hitAt && meter.Full(n))
                        pending = true;
                }
                if (hitAt && ms >= hitAt)
                {
                    meter.Empty();
                    hitAt = 0;
                }
                if (!pending)
                    continue;
                std::uint32_t const k = ms < Tune::kFirstVacuumMs ? 0
                    : (ms - Tune::kFirstVacuumMs) / Tune::kVacuumEveryMs;
                std::uint32_t const vacuumAt = Tune::kFirstVacuumMs + k * Tune::kVacuumEveryMs;
                Cycle const c = CycleFrom(vacuumAt);
                bool const isArcane = ms >= Tune::kFirstVacuumMs && k < 32 && ((arcane >> k) & 1u) != 0;
                bool const gathering = ms >= vacuumAt && ms < c.resolveAt;
                bool const window = isArcane && ms >= c.resolveAt;
                std::uint32_t const next = ms < Tune::kFirstVacuumMs ? Tune::kFirstVacuumMs : c.nextVacuumAt;
                if (!gathering && BacklashFits(ms, next, window, !isArcane))
                {
                    pending = false;
                    starts.push_back(ms);
                    hitAt = ms + Tune::kBacklashBarMs;
                }
            }
            return starts;
        };
        // A Backlash counts in a kill when its hit lands by the kill.
        auto hitsBy = [](std::vector<std::uint32_t> const& starts, std::uint32_t killMs)
        {
            return std::uint32_t(std::count_if(starts.begin(), starts.end(),
                [killMs](std::uint32_t at) { return at + Tune::kBacklashBarMs <= killMs; }));
        };
        std::uint32_t constexpr kCleanKillMs = 270000;
        std::uint32_t constexpr kCycles = 9;                    // Vacuums at 30 .. 270 s
        std::uint32_t const arcaneAt120 = 1u << 3;
        std::uint32_t const arcaneAt240 = 1u << 7;
        // No Arcane cycle in the way: bars at 132 s and 225 s (hits 135 / 228 s), F-1c's estimate.
        std::vector<std::uint32_t> const easy = backlashStarts(0, 320000, 20);
        CHECK(easy.size() >= 2 && easy[0] == 132000 && easy[1] == 225000);
        // The 120 s cycle Arcane (the first fill falls in its window): 155.5 s and 248 s.
        std::vector<std::uint32_t> const late = backlashStarts(arcaneAt120, 320000, 20);
        CHECK(late.size() >= 2 && late[0] == 155500 && late[1] == 248000);
        // Both the 120 s and the 240 s cycles Arcane: the second waits out the 240 s window, 275.5 s.
        std::vector<std::uint32_t> const worst = backlashStarts(arcaneAt120 | arcaneAt240, 320000, 20);
        CHECK(worst.size() >= 2 && worst[0] == 155500 && worst[1] == 275500);
        // User 12 B over every answer sequence of a clean 270 s kill (3 x 2^8, equally likely: AnswerPicker draws
        // uniformly, never the same twice), at every size: one Backlash at least, two in every sequence but those with
        // the 120 s and 240 s cycles both Arcane (1 in 8), and two always by 282 s.
        for (std::uint32_t n : { 10u, 20u, 30u, 40u })
        {
            std::uint32_t sequences = 0;
            std::uint32_t two = 0;
            std::uint32_t firstLatest = 0;
            std::uint32_t total = 1;
            for (std::uint32_t i = 0; i < kCycles; ++i)
                total *= i == 0 ? 3 : 2;
            for (std::uint32_t code = 0; code < total; ++code)
            {
                // Decode: the first answer of 3, then each next one of the 2 others.
                std::uint32_t rest = code;
                std::uint32_t arcane = 0;
                std::uint32_t last = rest % 3;
                rest /= 3;
                for (std::uint32_t i = 0; i < kCycles; ++i)
                {
                    if (i > 0)
                    {
                        std::uint32_t const k = rest % 2;
                        rest /= 2;
                        last = k >= last ? k + 1 : k;
                    }
                    if (last == 2)
                        arcane |= 1u << i;
                }
                CHECK((arcane & (arcane >> 1)) == 0);
                std::vector<std::uint32_t> const starts = backlashStarts(arcane, 290000, n);
                ++sequences;
                CHECK(hitsBy(starts, kCleanKillMs) >= 1);
                CHECK(hitsBy(starts, 282000) >= 2);
                bool const both = (arcane & arcaneAt120) && (arcane & arcaneAt240);
                CHECK((hitsBy(starts, kCleanKillMs) >= 2) == !both);
                two += hitsBy(starts, kCleanKillMs) >= 2 ? 1 : 0;
                if (!starts.empty())
                    firstLatest = std::max(firstLatest, starts[0]);
            }
            CHECK(sequences == 768 && two == 672);              // 7 of 8 clean 270 s kills see two Backlashes
            // The SIM's acceptance (kill_report.py): every first bar starts by 155.5 s at any size, so a kill past
            // 160 s (plus its 5 s slack) owes one.
            CHECK(firstLatest == 155500);
            CHECK(firstLatest <= 160000);
        }
        // Standing in storms brings it sooner.
        StolenMana sloppy;
        std::uint32_t t = 0;
        while (!sloppy.Full(20) && t < 600)
        {
            sloppy.Feed(4, 2);
            ++t;
        }
        CHECK(t < 60);
        // The shown stacks cap at 255 (rule 23).
        StolenMana big;
        big.Fill(40);
        CHECK(big.Mana() == 160 && big.Full(40));
        for (int i = 0; i < 100; ++i)
            big.Feed(0, 1);
        CHECK(big.Mana() == 260 && big.Shown() == 255);
    }

    void TestPicks()
    {
        // Ruling 25: Living Bomb never the current tank, Chill takes the tanks.
        CHECK(!BombEligible({ true, false }));
        CHECK(BombEligible({ false, false }));
        CHECK(!BombEligible({ false, true }));
        CHECK(ChillEligible({ true, false }));
        CHECK(!ChillEligible({ true, true }));
        // Counts per player (section 3.6): 1 per 5 and 1 per 10 at 10 / 20 / 30 / 40.
        std::uint32_t const sizes[] = { 10, 20, 30, 40 };
        std::uint32_t const per5[] = { 2, 4, 6, 8 };
        std::uint32_t const per10[] = { 1, 2, 3, 4 };
        for (int i = 0; i < 4; ++i)
        {
            CHECK(DungeonKit::RaidCount::Targets(sizes[i], Tune::kChillPerK) == per5[i]);
            CHECK(DungeonKit::RaidCount::Targets(sizes[i], Tune::kBombPerK) == per10[i]);
            CHECK(DungeonKit::RaidCount::Targets(sizes[i], Tune::kStormPerK) == per10[i]);
        }
        // Section 3.6, space: 4 storms at 20 (804 sq yd), 8 at 40.
        CHECK(DungeonKit::RaidCount::Targets(20, Tune::kStormPerK) * 2 == 4);
        CHECK(DungeonKit::RaidCount::Targets(40, Tune::kStormPerK) * 2 == 8);
    }

    void TestWiring()
    {
        std::string const boss = ReadFile(SourceDir() / "boss_azuregos_rework.cpp");
        CHECK(!boss.empty());
        // The frame and the lockout pair.
        CHECK(Count(boss, "struct boss_azuregos_rework : public WorldBossKit::OpenWorldBossAI") == 1);
        CHECK(Count(boss, "spec.lockoutMark = SPELL_MARK_OF_FROST;") == 1);
        CHECK(Count(boss, "spec.lockoutEffect = SPELL_AURA_OF_FROST;") == 1);
        // The descriptor (SPEC "Bots"): the interrupt list, the dispel list, the taunt swap, the Reflection hold.
        CHECK(Count(boss, "d.interrupts.emplace_back(NPC_AZUREGOS, SPELL_ARCANE_BLAST") == 1);
        CHECK(Count(boss, "d.dispels.emplace_back(SPELL_CHILL") == 1);
        CHECK(Count(boss, "d.tauntSwaps.emplace_back(NPC_AZUREGOS, SPELL_BRITTLE, 1)") == 1);
        CHECK(Count(boss, "HoldEntry::Damage(NPC_AZUREGOS, SPELL_REFLECTION)") == 1);
        // Every live tag is registered, and each is static_asserted against the drill's table.
        for (char const* tag : { "TAG_FROST_BREATH", "TAG_FLAME_NOVA", "TAG_IMPLOSION", "TAG_MANASTORM",
            "TAG_LIVING_BOMB" })
        {
            CHECK(Count(boss, std::string(".Tag(") + tag + ")") == 1);
            CHECK(Count(boss, std::string("static_assert(") + tag + " == BossMechanics::Drill::") == 1);
        }
        // The kick lockout (section 7 #8 A): the bars and the Blast use the trigger flag; no kit CastBar (non-
        // triggered); the bars' and the Blast's results are checked (rule 14).
        CHECK(Count(boss, "TriggerCastFlags constexpr kBarCastFlags = TRIGGERED_IGNORE_GCD;") == 1);
        CHECK(Count(boss, "me->CastSpell(tank, SPELL_ARCANE_BLAST, kBarCastFlags)") == 1);
        CHECK(Count(boss, "me->CastSpell(me, spell, kBarCastFlags)") == 1);
        CHECK(Count(boss, "DungeonKit::CastBar(") == 0);
        CHECK(Count(boss, "void OnSpellFailed(SpellInfo const* spell) override") == 1);
        // Weakened only on Living Bomb's bystanders (rule 21).
        CHECK(Count(boss, ".Weakened()") == 1);
        // The tank exemption only on the Frontal; Living Bomb's pick is non-tank (rules 12, 16).
        CHECK(Count(boss, "BossMechanics::TankExempt::Yes") == 1);
        CHECK(Count(boss, "rule.nonTank = true;") == 1);
        // Rule 27: every direct hazard checks InFight.
        CHECK(Count(boss, "WorldBossKit::InFight(") >= 6);
        // The test knobs are test-only (rule 36).
        CHECK(Count(boss, "SetTestHealthPct(") == 0 && Count(boss, "SetTestCountFloor(") == 0);
        // Loot bits are never set (rule 1).
        CHECK(Count(boss, "SetLootMode") == 0 && Count(boss, "AddLootMode") == 0);
        // Spell scripts are registered (their spell_script_names rows are dbc-tools').
        CHECK(Count(boss, "RegisterSpellScript(spell_azuregos_percent_hit);") == 1);
        CHECK(Count(boss, "RegisterSpellScript(spell_azuregos_chill);") == 1);
        CHECK(Count(boss, "WorldBossTest::RegisterMechanics(kAzuregos.key, AzuregosMechCommands());") == 1);

        // The F-1c fixes are wired.
        // R-1 AZ m1: a Blast with neither hook frees the window from the update.
        CHECK(Count(boss, "me->FindCurrentSpellBySpellId(SPELL_ARCANE_BLAST)") == 1);
        CHECK(Count(boss, "blast->getState() == SPELL_STATE_FINISHED") == 1);
        CHECK(Count(boss, "BlastFailed(now);") == 1);
        // Design batch 5 A: the Backlash gate reads the window and the next answer.
        CHECK(Count(boss, "BacklashFits(now, _f.vacuumAt, _f.blastWindow, arcaneNext)") == 1);
        // Design batch 6 A: the landing avoids live storms; the late storms are kept out.
        CHECK(Count(boss, "ClearOfStorms(x, y, storms)") == 1);
        CHECK(Count(boss, "StormOutlivesLanding(_f.clock, _f.vacuumAt)") == 1);
        CHECK(Count(boss, "KeepOut(center, spot, Tune::kStormKeepOutYd") == 1);
        // R-1 AZ N1: the Vacuum's center reach.
        // RF-1 n6: on the plane, with the height band, never the 3D distance.
        CHECK(Count(boss, "InVacuumReach(me->GetExactDist2d(p), p->GetPositionZ() - cz)") == 1);
        CHECK(Count(boss, "InVacuumReach(me->GetExactDist(") == 0);
        // R-1 AZ m4: the three discs, display and scale in one call (rule 3).
        CHECK(Count(boss, "Disc(*me, Tune::kDiscFireDisplay, Tune::kNovaRadiusYd") == 1);
        CHECK(Count(boss, "Disc(*me, Tune::kDiscArcaneDisplay, Tune::kImplosionInnerYd") == 1);
        CHECK(Count(boss, "Disc(at, Tune::kDiscFrostDisplay, Tune::kStormRadiusYd") == 1);
        CHECK(Count(boss, "disc->SetDisplayId(display, DiscScale(radiusYd));") == 1);
        // Design batch 4 A: the percent-hit script caps a Brittle double.
        CHECK(Count(boss, "ai->CapHit(id, target, DungeonKit::RefFlatOn(") == 1);
        CHECK(Count(boss, "_f.breathCapped = brittle;") == 1);

        // The Logic header's tags match the drill's table (BM WorldBossesDrillTags.h) when BM_SRC is set.
        char const* bm = std::getenv("BM_SRC");
        std::filesystem::path const tags = bm ? std::filesystem::path(bm) / "WorldBossesDrillTags.h"
            : std::filesystem::path();
        if (!tags.empty() && std::filesystem::exists(tags))
        {
            std::string const text = ReadFile(tags);
            std::map<std::string, std::uint32_t> const want{ { "kWbTagFrostBreath", TAG_FROST_BREATH },
                { "kWbTagFlameNova", TAG_FLAME_NOVA }, { "kWbTagImplosion", TAG_IMPLOSION },
                { "kWbTagManastorm", TAG_MANASTORM }, { "kWbTagLivingBomb", TAG_LIVING_BOMB } };
            for (auto const& [name, value] : want)
            {
                std::smatch m;
                std::regex const re(name + R"(\s*=\s*(\d+);)");
                CHECK(std::regex_search(text, m, re));
                if (!m.empty())
                    CHECK(std::uint32_t(std::stoul(m[1].str())) == value);
            }
        }
    }
}

int main()
{
    TestSlice();
    TestAnswerPicker();
    TestCycle();
    TestStormsAndLanding();
    TestNumbers();
    TestStolenMana();
    TestPicks();
    TestWiring();
    return Report("world_bosses_azuregos_test");
}
