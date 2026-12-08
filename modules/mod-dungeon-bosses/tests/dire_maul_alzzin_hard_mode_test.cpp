// Host tests for Dire Maul D4H, The Nightmare Grove (AlzzinHardModeLogic.h): the numbers against the Build spec's HM
// column (AZ11-AZ19), the ids inside the D4H slices and the tags inside G1-E's row, the meter's thresholds (Fel Seep,
// the Gift, the turn), the Gift's end (cleansed or the jump to 100), the Dream's ward, Turned and the release at 50,
// the Meteor's split, the Blades' line, the Lash's pick, the Bonds' anchor, the bots' Shard rule, a minute of meter
// math (rule 18: the Dream keeps up with 2 tendrils, not with 4); plus source checks on alzzin_hard_mode.cpp (the
// factory and the `.dbtest` key, ReleaseAll in OnEnd, no cooldown API, no loot or credit writes, queue-only
// callbacks) and that boss_alzzin_rework.cpp is D4's alone.
#include "AlzzinHardModeLogic.h"
#include "AlzzinLogic.h"
#include "DireMaulRework.h"
#include "check.h"
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <vector>

using namespace DireMaulGrove;
using DungeonKit::Vec2;

namespace
{
    std::string ReadFile(std::filesystem::path const& path)
    {
        std::ifstream in(path);
        std::stringstream ss;
        ss << in.rdbuf();
        return ss.str();
    }

    std::filesystem::path DireMaulSrc()
    {
        return std::filesystem::path(__FILE__).parent_path().parent_path() / "src" / "DireMaul";
    }

    bool Near(float a, float b, float eps = 0.01f)
    {
        return std::fabs(a - b) <= eps;
    }

    bool Has(std::string const& text, std::string const& needle)
    {
        return text.find(needle) != std::string::npos;
    }

    // ---- the numbers (Build spec HM column) ------------------------------------------------------------------------

    void TestNumbers()
    {
        CHECK(Tune::kSeepAt == 33 && Tune::kGiftAt == 66 && Tune::kTurnAt == 100 && Tune::kReleaseTo == 50);
        CHECK(Tune::kPulsePerTendril == 2 && Tune::kStandPerSec == 5 && Tune::kAvoidableHit == 25);
        CHECK(Tune::kShardGain == 15 && Tune::kMeteorCorruption == 45 && Tune::kBondsPerSec == 3);
        CHECK(Tune::kLashGain == 5 && Tune::kHeirDrainPerSec == 1);
        CHECK(Tune::kSeepEveryMs == 5000 && Near(Tune::kSeepRadiusYd, 3.f) && Tune::kSeepLifeMs == 20000);
        CHECK(Near(Tune::kSeepPct, 30.f) && Tune::kSeepWarnMs >= DireMaulRework::kWarningFloorMs);
        CHECK(Tune::kGiftMs == 20000 && Near(Tune::kGiftPct, 50.f));
        CHECK(Tune::kDreamFirstMs == 30000 && Tune::kDreamEveryMs == 30000 && Tune::kDreamLifeMs == 10000);
        CHECK(Tune::kDreamWardMs == 10000 && Near(Tune::kDreamRadiusYd, 6.f) && Tune::kDreamSeats == 3);
        CHECK(Near(Tune::kDreamMaxFromBossYd, 30.f));
        CHECK(Tune::kBladesFirstMs == 15000 && Tune::kBladesEveryMs == 25000 && Tune::kBladesMarkMs == 3000);
        CHECK(Near(Tune::kBladesPastYd, 10.f) && Near(Tune::kBladesWidthYd, 3.f) && Near(Tune::kBladesPct, 90.f));
        CHECK(Tune::kBondsEveryMs == 30000 && Near(Tune::kBondsRangeYd, 5.f) && Near(Tune::kBondsPct, 10.f));
        CHECK(Tune::kMeteorEveryMs == 40000 && Tune::kMeteorWarnMs == 4000 && Near(Tune::kMeteorRadiusYd, 8.f));
        CHECK(Near(Tune::kMeteorPct, 200.f) && Near(Tune::kMeteorUnsoakedPct, 100.f) && Tune::kMeteorBotSoakers == 3);
        CHECK(Near(Tune::kHeirPct, 30.f) && Tune::kLashEveryMs == 3000 && Near(Tune::kLashPct, 30.f));
        CHECK(Tune::kShardBotCap == 50);
        // D4's hard mode numbers the package stands on.
        CHECK(Near(DireMaulAlzzin::Tune::kBreachPct(DireMaulAlzzin::Tier::HardMode), 65.f));
        CHECK(Tune::kHeirPct < DireMaulAlzzin::Tune::kBreachPct(DireMaulAlzzin::Tier::HardMode));
        CHECK(Tune::kTurnedKillPriority == 6);
        // Every warning at or above the floor (rule 24; also static_asserts).
        for (uint32_t ms : { Tune::kSeepWarnMs, Tune::kBladesMarkMs, Tune::kBladesLockMs, Tune::kBondsGraceMs,
                 Tune::kMeteorWarnMs })
            CHECK(ms >= DireMaulRework::kWarningFloorMs);
    }

    // ---- ids and tags ----------------------------------------------------------------------------------------------

    void TestIds()
    {
        std::set<uint32_t> spells;
        for (uint32_t id : { uint32_t(SPELL_CORRUPTION), uint32_t(SPELL_FEL_SEEP), uint32_t(SPELL_FEL_SEEP_LOOK),
                 uint32_t(SPELL_SATYRS_GIFT), uint32_t(SPELL_IRONBARKS_DREAM), uint32_t(SPELL_THORN_BLADES),
                 uint32_t(SPELL_THORN_MARK), uint32_t(SPELL_BONDS), uint32_t(SPELL_BONDS_DAMAGE),
                 uint32_t(SPELL_FEL_METEOR), uint32_t(SPELL_METEOR_LOOK), uint32_t(SPELL_LASH) })
        {
            CHECK(DireMaulRework::kSpellsNightmareGrove.Contains(id));
            spells.insert(id);
        }
        CHECK(spells.size() == kSpellsUsed);
        CHECK(*spells.begin() == DireMaulRework::kSpellsNightmareGrove.first);
        CHECK(*spells.rbegin() == DireMaulRework::kSpellsNightmareGrove.first + kSpellsUsed - 1);

        std::set<uint32_t> npcs;
        for (uint32_t id : { uint32_t(NPC_DREAM_BLOOM), uint32_t(NPC_IRONBARK_VOICE), uint32_t(NPC_FEL_SEEP),
                 uint32_t(NPC_FEL_METEOR) })
        {
            CHECK(DireMaulAlzzin::kCreaturesNightmareGrove.Contains(id));
            npcs.insert(id);
        }
        CHECK(npcs.size() == 4);

        // G1-E's drill row (500-505) and D4H's free pair (508, 509); D4 holds 498, 499, 506, 507.
        CHECK(TAG_DREAM == 500 && TAG_METEOR == 501 && TAG_BLADES_HOLD == 502 && TAG_BLADES == 503);
        CHECK(TAG_BONDS == 504 && TAG_TURNED == 505 && TAG_FEL_SEEP == 508);
        for (uint32_t d4 : { uint32_t(DireMaulAlzzin::TAG_TENDRIL), uint32_t(DireMaulAlzzin::TAG_RUN_VINE),
                 uint32_t(DireMaulAlzzin::TAG_WITHER) })
            for (uint32_t mine : { uint32_t(TAG_DREAM), uint32_t(TAG_METEOR), uint32_t(TAG_BLADES_HOLD),
                     uint32_t(TAG_BLADES), uint32_t(TAG_BONDS), uint32_t(TAG_TURNED), uint32_t(TAG_FEL_SEEP) })
                CHECK(d4 != mine);
        CHECK(DireMaulAlzzin::kSayTurned == 7);
    }

    // ---- AZ11-AZ14 the meter ---------------------------------------------------------------------------------------

    void TestMeterThresholds()
    {
        Meters m;
        uint64_t const p = 42;
        GainResult r = m.Gain(p, 30, 1000);
        CHECK(!r.refused && r.after == 30 && !r.seep && !r.gift && !r.turn);
        CHECK(!m.SeepDue(p, 100000));

        r = m.Gain(p, 3, 2000);                         // 33: Fel Seep starts in 5 s
        CHECK(r.seep && r.after == 33 && !r.gift);
        CHECK(!m.SeepDue(p, 6999));
        CHECK(m.SeepDue(p, 7000));
        CHECK(!m.SeepDue(p, 7001));
        CHECK(m.SeepDue(p, 12000));                     // every 5 s

        r = m.Gain(p, 10, 12500);                       // 43: no second "seep on"
        CHECK(!r.seep);

        r = m.Gain(p, 23, 13000);                       // 66: the Gift
        CHECK(r.gift && !r.turn && m.GiftActive(p));
        r = m.Gain(p, 10, 14000);                       // 76: no second Gift while one runs
        CHECK(!r.gift);

        r = m.Gain(p, 50, 15000);                       // capped at 100: the turn
        CHECK(r.after == 100 && r.turn);
        m.SetTurned(p);
        CHECK(m.Turned(p) && !m.GiftActive(p));
        r = m.Gain(p, 5, 16000);
        CHECK(r.refused && !r.warded && m.Value(p) == 100);
        CHECK(!m.SeepDue(p, 100000));                   // a Turned player drops no Fel Seep

        m.Release(p, 20000);                            // back at 50: Fel Seep again in 5 s, no Gift
        CHECK(!m.Turned(p) && m.Value(p) == 50 && !m.GiftActive(p));
        CHECK(!m.SeepDue(p, 24999) && m.SeepDue(p, 25000));
    }

    void TestGiftEnd()
    {
        // Uncleansed: the jump to 100 at the Gift's end.
        Meters m;
        uint64_t const p = 1;
        m.Gain(p, 70, 0);
        CHECK(m.GiftActive(p));
        CHECK(m.TickGift(p, Tune::kGiftMs - 1) == GiftEnd::None);
        CHECK(m.TickGift(p, Tune::kGiftMs) == GiftEnd::Jump);
        CHECK(m.Value(p) == 100 && !m.GiftActive(p));

        // Cleansed by a Dream seat while it ran: no cost, the meter stays where the seat left it plus gains.
        Meters c;
        c.Gain(p, 70, 0);
        c.Cleanse(p, 5000);
        CHECK(c.Value(p) == 0 && c.Warded(p, 5000) && c.GiftActive(p));   // the buff is kept
        CHECK(c.Gain(p, 10, 6000).refused);             // warded 10 s
        CHECK(!c.Gain(p, 10, 15000).refused);           // the ward is over
        CHECK(c.TickGift(p, Tune::kGiftMs) == GiftEnd::Cleansed);
        CHECK(c.Value(p) == 10 && !c.GiftActive(p));

        // Cleansed, then back over 66 before the end: a new Gift starts at the end.
        Meters n;
        n.Gain(p, 70, 0);
        n.Cleanse(p, 1000);
        n.Gain(p, 70, 12000);
        CHECK(n.GiftActive(p));                         // the old one still runs (no second start)
        CHECK(n.TickGift(p, Tune::kGiftMs) == GiftEnd::Cleansed);
        CHECK(n.GiftActive(p) && n.Value(p) == 70);     // a new Gift from the end
        CHECK(n.TickGift(p, 2 * Tune::kGiftMs) == GiftEnd::Jump);
    }

    void TestDreamWard()
    {
        Meters m;
        uint64_t const p = 7;
        m.Gain(p, 40, 0);
        CHECK(m.SeepDue(p, 5000));
        m.Cleanse(p, 6000);
        CHECK(m.Value(p) == 0 && !m.SeepDue(p, 20000));
        GainResult const r = m.Gain(p, 25, 15999);
        CHECK(r.refused && r.warded);
        CHECK(!m.Gain(p, 25, 16000).refused);
        CHECK(m.Value(p) == 25);
        // `.dbtest corruption`: Set goes down as well as up, with the crossings.
        GainResult const s = m.Set(p, 90, 17000);
        CHECK(s.seep && s.gift && !s.turn);
        CHECK(m.Set(p, 10, 18000).after == 10 && !m.SeepDue(p, 30000));
        CHECK(m.Set(p, 250, 19000).turn && m.Value(p) == 100);
    }

    // ---- AZ3, AZ15-AZ19 rules --------------------------------------------------------------------------------------

    void TestRules()
    {
        CHECK(ShardAllowed(false, 99));                 // humans may cross 66 on purpose
        CHECK(ShardAllowed(true, 50));
        CHECK(!ShardAllowed(true, 51));

        CHECK(DreamsRun(kPhaseVine) && DreamsRun(kPhaseBreach) && !DreamsRun(kPhaseHeir));
        CHECK(!PhaseTwoOn(kPhaseVine) && PhaseTwoOn(kPhaseBreach) && PhaseTwoOn(kPhaseHeir));

        // Meteor: 200% and 45 Corruption shared; nobody: 100% to everyone, none.
        MeteorShare s = MeteorSplit(3);
        CHECK(Near(s.pct, 200.f / 3.f) && s.corruption == 15 && !s.unsoaked);
        s = MeteorSplit(5);
        CHECK(Near(s.pct, 40.f) && s.corruption == 9);
        s = MeteorSplit(2);
        CHECK(Near(s.pct, 100.f) && s.corruption == 23);
        s = MeteorSplit(1);
        CHECK(Near(s.pct, 200.f) && s.corruption == 45);
        s = MeteorSplit(0);
        CHECK(s.unsoaked && Near(s.pct, 100.f) && s.corruption == 0);

        // Blades: through both, 10 yd past each end.
        Segment line = BladeLine({ 0.f, 0.f }, { 10.f, 0.f }, 10.f, 1.f);
        CHECK(Near(line.from.x, -10.f) && Near(line.from.y, 0.f) && Near(line.to.x, 20.f) && Near(line.to.y, 0.f));
        // A pair closer than 1 yd (or one player): through `a` on the fallback bearing.
        line = BladeLine({ 5.f, 5.f }, { 5.2f, 5.f }, 10.f, DungeonKit::kPi / 2.f);
        CHECK(Near(line.from.x, 5.f) && Near(line.from.y, -5.f) && Near(line.to.x, 5.f) && Near(line.to.y, 15.f));

        // Lash: the nearest to the tip.
        std::vector<Vec2> const players{ { 0.f, 0.f }, { 10.f, 0.f }, { 4.f, 4.f } };
        CHECK(NearestIndex({ 9.f, 1.f }, players).value() == 1);
        CHECK(NearestIndex({ 3.f, 3.f }, players).value() == 2);
        CHECK(!NearestIndex({ 0.f, 0.f }, {}).has_value());

        // Bonds: the tank anchors.
        CHECK(BondsAnchor(true, false) == 0 && BondsAnchor(false, true) == 1 && BondsAnchor(false, false) == 0);
    }

    // ---- rule 18: a minute of meter math ---------------------------------------------------------------------------

    // One player's meter over `seconds` with `tendrils` standing, a Dream seat every `dreamEvery` s (0: none), and
    // `extraPerMin` from mistakes and Shards spread evenly. Returns the peak and whether the player was turned.
    struct Sim
    {
        uint32_t peak = 0;
        bool gift = false;
        bool turned = false;
    };

    Sim Simulate(uint32_t tendrils, uint32_t seconds, uint32_t dreamEvery, uint32_t extraPerMin, bool heir = false)
    {
        Meters m;
        uint64_t const p = 9;
        Sim out;
        m.Set(p, 0, 0);
        for (uint32_t s = 1; s <= seconds && !out.turned; ++s)
        {
            uint64_t const now = uint64_t(s) * 1000;
            if (s % 5 == 0)
                m.Gain(p, Tune::kPulsePerTendril * tendrils, now);
            if (heir)
                m.Gain(p, Tune::kHeirDrainPerSec, now);
            if (extraPerMin && s % 10 == 0)
                m.Gain(p, extraPerMin / 6, now);
            out.gift = out.gift || m.GiftActive(p);
            if (m.TickGift(p, now) == GiftEnd::Jump)
                out.turned = true;
            if (m.Value(p) >= Tune::kTurnAt)
                out.turned = true;
            if (dreamEvery && s % dreamEvery == 0)
                m.Cleanse(p, now);
            out.peak = std::max(out.peak, m.Value(p));
        }
        return out;
    }

    void TestMeterMath()
    {
        // Two tendrils (48 a minute from the Pulse) plus 18 a minute of extras (a Shard, a tendril step): under 66
        // with a seat every 50 s (one Dream in two missed would be 60 s; every one taken, 30 s).
        Sim s = Simulate(2, 300, 50, 18);
        CHECK(s.peak < Tune::kGiftAt && !s.turned);
        // Four tendrils and the same extras: the Gift comes before a 50 s seat (cut the tendrils).
        s = Simulate(4, 300, 50, 18);
        CHECK(s.gift);
        // Four tendrils with every Dream taken (30 s): under the Gift.
        s = Simulate(4, 300, 30, 18);
        CHECK(!s.gift && !s.turned);
        // No Dream at all (phase 3) from 30: the drain and two tendrils reach the Gift, then the turn.
        Meters m;
        uint64_t const p = 3;
        m.Set(p, 30, 0);
        uint32_t giftAt = 0;
        uint32_t turnAt = 0;
        for (uint32_t s2 = 1; s2 <= 120 && !turnAt; ++s2)
        {
            uint64_t const now = uint64_t(s2) * 1000;
            GainResult r = m.Gain(p, Tune::kHeirDrainPerSec, now);
            if (s2 % 5 == 0)
                r = m.Gain(p, Tune::kPulsePerTendril * 2, now);
            if (r.gift && !giftAt)
                giftAt = s2;
            if (m.TickGift(p, now) == GiftEnd::Jump || m.Value(p) >= Tune::kTurnAt)
                turnAt = s2;
        }
        CHECK(giftAt >= 15 && giftAt <= 30);            // about 20 s
        CHECK(turnAt > giftAt && turnAt <= giftAt + Tune::kGiftMs / 1000);   // 100, or the Gift's end
    }

    // ---- source checks ---------------------------------------------------------------------------------------------

    void TestSource()
    {
        std::string const cpp = ReadFile(DireMaulSrc() / "alzzin_hard_mode.cpp");
        CHECK(!cpp.empty());
        CHECK(Has(cpp, "void AddSC_alzzin_hard_mode()"));
        CHECK(Has(cpp, "DireMaulAlzzin::RegisterAlzzinHardMode("));
        CHECK(Has(cpp, "fight.Heroic()") && Has(cpp, "fight.HardMode()"));
        CHECK(Has(cpp, "DireMaulTest::RegisterBoss(\"grove\""));
        CHECK(!Has(cpp, "RegisterBoss(\"alzzin\""));    // D4's key
        CHECK(Has(cpp, "_turned.ReleaseAll("));
        CHECK(Has(cpp, "DoRemoveAurasDueToSpellOnPlayers"));
        CHECK(Has(cpp, "TurnedTemplate(\"alzzin\""));
        CHECK(Has(cpp, "fight.BeginHeir()"));
        CHECK(Has(cpp, "SeverTendrilsOnLine("));
        CHECK(Has(cpp, "_turned.Describe(d, Tune::kTurnedKillPriority"));
        // Registry callbacks only queue (rule 11): the OnHit lambdas push to the weak queue.
        CHECK(Has(cpp, "std::weak_ptr<GainQueue>"));
        // Units through the fight's Summon (D4 despawns them), never a raw SummonCreature.
        CHECK(!Has(cpp, "SummonCreature("));
        CHECK(!Has(cpp, "SummonGameObject("));
        // The cooldown API (the upstream SpellHistory change).
        for (char const* api : { "HasSpellCooldown", "AddSpellCooldown", "RemoveSpellCooldown", "ModifySpellCooldown",
                 "GetSpellCooldownDelay", "_AddCreatureSpellCooldown", "RemoveAllSpellCooldown",
                 "ProhibitSpellSchool", "GetSpellCooldownMap" })
            CHECK(!Has(cpp, api));
        // Loot and the kill slot are the instance's (section 3.7): the package never writes them.
        for (char const* write : { "SetData(", "SetBossState(", "DATA_HARD_MODE", "LootMode", "loot", "KilledMonster",
                 "RewardPlayerAndGroupAtEvent" })
            CHECK(!Has(cpp, write));
        // Wings apart: no West or North state.
        for (char const* other : { "SECTION_WEST", "SECTION_NORTH", "Immolthar", "Gordok" })
            CHECK(!Has(cpp, other));

        // D4's file is not the package's: it names no D4H id or tag.
        std::string const d4 = ReadFile(DireMaulSrc() / "boss_alzzin_rework.cpp");
        CHECK(!d4.empty());
        CHECK(!Has(d4, "AlzzinHardModeLogic.h"));
        CHECK(!Has(d4, "217500"));
    }
}

int main()
{
    TestNumbers();
    TestIds();
    TestMeterThresholds();
    TestGiftEnd();
    TestDreamWard();
    TestRules();
    TestMeterMath();
    TestSource();
    return Report("dire_maul_alzzin_hard_mode_test");
}
