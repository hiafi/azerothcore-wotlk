// Host tests for CharlgaLogic.h (Razorfen Kraul D8, Charlga Razorflank): the slice, the slot and the health (S0's stub
// checks), the Build spec's numbers, the pools per wave, the Swollen cap and multipliers, the stack price on Chain Bolt
// and Purity, the Chain Bolt jumps, the burn, Renew's ticks, the pool ring and its floor (the platform, the ramp and
// the lower layers refused), the heroic ladder, the tags against drill rows 9 and 10, and source pins on
// boss_charlga_razorflank_rework.cpp (the kit's latch, PuddleField, DwellSoaks and Walker, no local latch, NoAssist
// first, the one kickable cast, the purge and the slow window, the human-only Soak, the fall and rise, every exit
// cleaning up) and on CharlgaFight.h (the hooks D8H builds on).
#include "../src/RazorfenKraul/CharlgaLogic.h"
#include "check.h"
#include <cmath>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <string>

using namespace RazorfenKraulRework;
using namespace RazorfenKraulCharlga;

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
        return std::filesystem::path(__FILE__).parent_path().parent_path() / "src" / "RazorfenKraul";
    }

    std::string Script()
    {
        return ReadFile(SourceDir() / "boss_charlga_razorflank_rework.cpp");
    }

    std::size_t Count(std::string const& text, std::string const& what)
    {
        std::size_t n = 0;
        for (std::size_t at = text.find(what); at != std::string::npos; at = text.find(what, at + what.size()))
            ++n;
        return n;
    }

    bool Near(float a, float b)
    {
        return std::fabs(a - b) < 0.001f;
    }

    void TestSliceSlotHealth()
    {
        CHECK(kSpellsReservation.Contains(kSpellSlice.first));
        CHECK(kSpellsReservation.Contains(kSpellSlice.last));
        CHECK(kSpellSlice.first == kSpellsCharlga.first);
        CHECK(kSpellSlice.last == kSpellsCharlga.last);
        CHECK(kSpellsUsed <= kSpellSlice.Size());
        CHECK(SPELL_CHAIN_BOLT == 220730 && SPELL_SPLASH_LOOK == 220745);
        CHECK(kSlot == BOSS_CHARLGA);
        CHECK(NPC_POOL == 301891 && NPC_STAIN == 301892);
        double const built = std::ceil(double(kBaseHealthPaladin27) * double(HealthModifier::kCharlga));
        CHECK(std::fabs(built - double(Health::kCharlga.normal)) <= 5.0);
        CHECK(Health::kCharlga.heroic > Health::kCharlga.normal);
    }

    // The Build spec's table (S:1149-1171) and the s3.5 digest.
    void TestSpecNumbers()
    {
        CHECK(Tune::kPoolFirstMs == 10000 && Tune::kPoolEveryMs == 15000 && Tune::kPoolRiseMs == 3000);
        CHECK(Near(Tune::kPoolRadiusYd, 3.f) && Near(Tune::kPoolMinYd, 20.f) && Near(Tune::kPoolMaxYd, 35.f));
        CHECK(Tune::kPoolDwellMs == 3000 && Near(Tune::kWalkSpeed, 5.f) && Tune::kDrinkCastMs == 2000);
        CHECK(Tune::kSwollenCap.normal == 5 && Tune::kSwollenCap.heroic == 0);
        CHECK(Near(Tune::kRenewPct.normal, 5.f) && Near(Tune::kRenewPct.heroic, 8.f) && Tune::kRenewMs == 10000);
        CHECK(Near(Tune::kBurnPct.normal, 1.5f) && Near(Tune::kBurnPct.heroic, 2.5f) && Tune::kBurnEveryMs == 3000);
        CHECK(Near(Tune::kBoltPct.normal, 20.f) && Near(Tune::kBoltPct.heroic, 40.f));
        CHECK(Near(Tune::kJumpPct.normal, 20.f) && Near(Tune::kJumpPct.heroic, 40.f) && Near(Tune::kJumpYd, 8.f));
        CHECK(Tune::kBoltCastMs == 2500);
        CHECK(Tune::kPurityFirstMs == 20000 && Tune::kPurityEveryMs == 25000 && Tune::kPurityCastMs == 3000);
        CHECK(Near(Tune::kPurityYd, 6.f) && Near(Tune::kPurityPct.normal, 30.f) && Near(Tune::kPurityPct.heroic, 60.f));
        CHECK(Near(Tune::kPurityDrinkerPct.normal, 5.f) && Near(Tune::kPurityDrinkerPct.heroic, 8.f));
        CHECK(Near(Tune::kStainRadiusYd, 3.f) && Near(Tune::kStainPct.heroic, 20.f));
        CHECK(Near(Tune::kStainPct.normal, 0.f));
        CHECK(Tune::kStirFirstMs == 15000 && Tune::kStirEveryMs == 20000 && Tune::kStirCastMs == 2000);
        CHECK(Near(Tune::kStirYd, 5.f) && Near(Tune::kStirPct.heroic, 50.f));
        CHECK(Tune::kKickPriority.normal == 2 && Tune::kKickPriority.heroic == 3);
        // the warning floor (rule 16)
        CHECK(Tune::kBoltCastMs >= kWarnFloorMs && Tune::kPurityCastMs >= kWarnFloorMs);
        CHECK(Tune::kStirCastMs >= kWarnFloorMs && Tune::kDrinkCastMs >= kWarnFloorMs);
    }

    void TestPoolsAndSwollen()
    {
        CHECK(PoolsPerWave(100.f) == 1 && PoolsPerWave(50.1f) == 1);
        CHECK(PoolsPerWave(50.f) == 2 && PoolsPerWave(1.f) == 2);
        // normal caps at 5, heroic does not; a negative step never goes below 0 (D8H's tainted pool)
        CHECK(SwollenAfterCap(NumbersFor(false).swollenCap, 4, 1) == 5);
        CHECK(SwollenAfterCap(NumbersFor(false).swollenCap, 5, 1) == 5);
        CHECK(SwollenAfterCap(NumbersFor(true).swollenCap, 11, 1) == 12);
        CHECK(SwollenAfterCap(NumbersFor(true).swollenCap, 0, -1) == 0);
        CHECK(SwollenAfterCap(NumbersFor(true).swollenCap, 3, -1) == 2);
        CHECK(Near(SwollenMult(0), 1.f) && Near(SwollenMult(5), 1.5f));
        CHECK(Near(StackHitMult(0), 1.f) && Near(StackHitMult(2), 1.5f));
        CHECK(BoltJumps(0) == 2 && BoltJumps(1) == 2 && BoltJumps(2) == 3 && BoltJumps(5) == 4 && BoltJumps(11) == 7);
        // the beat (RB-17): never sooner than half a period from now
        CHECK(NextDue(10000, 15000, 10000) == 25000);
        CHECK(NextDue(10000, 15000, 40000) == 47500);
    }

    void TestHits()
    {
        CharlgaNumbers const n = NumbersFor(false);
        CharlgaNumbers const h = NumbersFor(true);
        CHECK(Near(BoltPct(n, 0, 0), 20.f) && Near(BoltPct(h, 0, 0), 40.f));
        CHECK(Near(BoltPct(n, 5, 2), 20.f * 1.5f * 1.5f));
        CHECK(Near(JumpPct(n, 0, 1), 25.f) && Near(JumpPct(h, 2, 0), 48.f));
        CHECK(Near(PurityPct(n, 0), 30.f) && Near(PurityPct(h, 0), 60.f));
        CHECK(Near(PurityStackExtraPct(n, 0, 0), 0.f) && Near(PurityStackExtraPct(n, 0, 2), 15.f));
        CHECK(Near(PurityDrinkerPct(n, 0, 1), 5.f) && Near(PurityDrinkerPct(h, 0, 3), 24.f));
        CHECK(Near(BurnPct(n, 2), 3.f) && Near(BurnPct(h, 4), 10.f));
        CHECK(RenewTicks() == 5);
        // normal: 5% of 76,004 over 5 ticks; heroic: 8% of 500,000
        CHECK(RenewTickAmount(Health::kCharlga.normal, n.renewPct) == 760);
        CHECK(RenewTickAmount(Health::kCharlga.heroic, h.renewPct) == 8000);
        CHECK(Near(n.stainPct, 0.f) && Near(h.stainPct, 20.f) && Near(h.stirPct, 50.f));
        CHECK(HeroicAtLeastNormal());
        CHECK(NormalWorstFromOneFailure() < 100.f);
    }

    // Rules 82, 88: the hall floor only; never her platform, the ramp or a layer under the hall.
    void TestPoolFloor()
    {
        CHECK(PoolFloorOk(2202.8f, 1896.8f, 70.f));                                 // the hall's best disc
        CHECK(PoolFloorOk(kCharlgaRampFoot.x, kCharlgaRampFoot.y, kCharlgaRampFoot.z));
        CHECK(!PoolFloorOk(kCharlgaSpot.x, kCharlgaSpot.y, kCharlgaSpot.z));         // the platform
        CHECK(!PoolFloorOk(2190.5f, 1887.5f, 72.5f));                               // on the ramp
        CHECK(!PoolFloorOk(2193.5f, 1878.5f, 74.6f));
        CHECK(!PoolFloorOk(2202.8f, 1896.8f, 60.9f));                               // the layers under it
        CHECK(!PoolFloorOk(2202.8f, 1896.8f, 45.8f));
        CHECK(!PoolFloorOk(2160.f, 1896.8f, 70.f));                                 // off the hall
        // the ring: 4 radii x 16 bearings, every candidate 20 to 35 yd out
        Vec2 const c{ 2195.f, 1895.f };
        std::vector<Vec2> const ring = PoolRing(c, 0.3f);
        CHECK(ring.size() == 4 * Tune::kPoolBearings);
        bool inBand = true;
        for (Vec2 const& p : ring)
        {
            float const d = DungeonKit::Distance(c, p);
            inBand = inBand && d >= Tune::kPoolMinYd - 0.01f && d <= Tune::kPoolMaxYd + 0.01f;
        }
        CHECK(inBand);
        // from the hall's middle some candidates are on the floor (the picker has room)
        std::uint32_t onFloor = 0;
        for (Vec2 const& p : PoolRing({ 2196.f, 1900.f }, 0.f))
            onFloor += PoolFloorOk(p.x, p.y, 70.f) ? 1 : 0;
        CHECK(onFloor >= 8);
    }

    // Drill rows 9 and 10 (G1, BM MechanicDrill.h kRfkTagCh*): the same numbers for the same mechanics (rule 29).
    void TestTags()
    {
        CHECK(TAG_POOL == 830 && TAG_PURITY == 831 && TAG_BOLT_KICK == 832 && TAG_HUMAN_POOL == 833);
        CHECK(TAG_STAIN == 840 && TAG_STIR == 842 && TAG_PURITY_H == 843);
        std::set<std::uint32_t> seen;
        for (DrillTag const& t : kCharlgaDrillTags)
        {
            CHECK(t.tag >= 830 && t.tag <= 849);
            CHECK(seen.insert(t.tag).second);
        }
        for (std::uint32_t own : { std::uint32_t(TAG_BOLT_SPREAD), std::uint32_t(TAG_BOLT_JUMP),
            std::uint32_t(TAG_PARK), std::uint32_t(TAG_STAIN_FLARE) })
        {
            CHECK(own >= 830 && own <= 849);
            CHECK(seen.count(own) == 0);
        }
        CHECK(kDrillTagBlock.Contains(TAG_POOL) && kDrillTagBlock.Contains(TAG_PURITY_H));
    }

    void TestSourcePins()
    {
        std::string const s = Script();
        CHECK(!s.empty());
        // the kit's pieces, no local latch (rule 86, W23)
        CHECK(Count(s, "DungeonKit::BarLatch") >= 1 && Count(s, "DungeonKit::PuddleField") >= 1);
        CHECK(Count(s, "DungeonKit::DwellSoaks") >= 1 && Count(s, "RazorfenKraulKit::Walker") >= 1);
        CHECK(Count(s, "RazorfenKraulKit::CleanSpot") >= 1 && Count(s, "RazorfenKraulKit::SummonSet") >= 1);
        CHECK(Count(s, "bar-lost") == 0 && Count(s, "bar-locked") == 0);
        CHECK(Count(s, "IsSchoolLocked(") == 0 && Count(s, "BarLost(") == 0);
        // NoAssist before the victim update
        std::size_t const update = s.find("void UpdateAI(");
        CHECK(update != std::string::npos);
        CHECK(s.find("RazorfenKraulRework::NoAssist(me);", update) < s.find("UpdateVictim()", update));
        // the descriptor: one interrupt (Chain Bolt), the Renew purge, slows only while she walks (Thirst)
        CHECK(Count(s, "d.interrupts.emplace_back(") == 1);
        CHECK(Count(s, "d.purges.emplace_back(") == 1 && Count(s, ".WhileAura(SPELL_THIRST)") == 1);
        // the bots' pool pick (fewest stacks), the human-only tainted pool (F59), healers within tank reach
        CHECK(Count(s, "fewest.auraSpell = SPELL_BOAR_GODS_BLOOD;") == 1 && Count(s, ".HealerWithinTankReach()") == 1);
        CHECK(Count(s, "KeepOutIneligible()") == 1 && Count(s, "IsBotPlayer(") >= 1);
        // Purity on the drinkers (the drill's self=205009:1 shape: SelfTrigger)
        CHECK(Count(s, ".SelfTrigger(SPELL_BOAR_GODS_BLOOD, 1)") == 1);
        // the heroic flare sets stains off through the kit's Touching
        CHECK(Count(s, "_stainField.Touching(") == 1);
        // R-1-C m1, rule 85: the one field holds the stains and D8H's patches; the stains grow in it; the CleanSpot
        // reads every live puddle at its radius and Clean() rebuilds it; the tick takes a stain over a patch
        CHECK(Count(s, "_stainField.Grow(me, s.puddle, deltaYd, capYd)") == 1);
        CHECK(Count(s, "uint32 AddFloorPatch(Position const& at, FloorPatch const& patch) override") == 1);
        CHECK(Count(s, "_floorPatches[added.id] = patch;") == 1 && Count(s, "_floorPatches.clear();") == 1);
        CHECK(Count(s, "for (DungeonKit::Puddle const& p : _stainField.All())") == 2);    // the tick and the filter
        CHECK(Count(s, "_clean.AddCircle(s.at, s.radius)") == 0);
        {
            std::size_t const clean = s.find("RazorfenKraulKit::CleanSpot& Clean() override");
            CHECK(clean != std::string::npos && s.find("RefreshHazards();", clean) < s.find("return _clean;", clean));
        }
        // R-1-C m3: a Risen's tainted drink leaves no stain (S:1097-1100)
        CHECK(Count(s, "AfterDrink(pool, \"add\", !pool.tainted);") == 1);
        CHECK(Count(s, "if (_heroic && leaveStain)") == 1);
        // the hard mode: the package, its health, the guard, the rise
        CHECK(Count(s, "CreateCharlgaHardMode(*this)") == 1 && Count(s, "Health::kOurNewAllies") == 1);
        CHECK(Count(s, "_guard.Intercept(") == 1 && Count(s, "_guard.Disarm()") >= 2);
        CHECK(Count(s, "me->SelectLevel()") == 1 && Count(s, "me->DeMorph()") == 1);
        // every exit cleans up (RB-1)
        CHECK(Count(s, "Cleanup(\"reset\"") == 1 && Count(s, "Cleanup(\"evade\"") == 1);
        CHECK(Count(s, "Cleanup(\"death\"") == 1 && Count(s, "Cleanup(\"pull\"") == 1);
        CHECK(Count(s, "_bars.Reset(") >= 1 && Count(s, "_stainField.Clear(") >= 1 && Count(s, "_soaks.Clear(") >= 1);
        CHECK(Count(s, "_walker.Stop(me)") >= 1 && Count(s, "_stalkers.DespawnAll(") >= 1);
        // the fight is the hooks' object
        CHECK(Count(s, "public BossAI, public CharlgaFight") == 1);
        CHECK(Count(s, "CharlgaFight* FindCharlgaFight(Map* map)") == 1);

        // CharlgaFight.h: every hook and fight call D8H builds on (STAGE-D8-REPORT's hooks section)
        std::string const h = ReadFile(SourceDir() / "CharlgaFight.h");
        for (char const* name : { "OnEngage(", "OnUpdate(", "HealthThresholds(", "OnHealthPct(", "OnStage(",
            "CastAllowed(", "PoolsPerWave(", "PoolTainted(", "PoolSpot(", "OnPoolAdded(", "OnPoolCleared(",
            "OnStainAdded(", "BossSeeks(", "OnDrink(", "OnChainBolt(", "OnFall(", "OnEnd(", "DescribeExtra(",
            "Numbers()", "AddPool(", "AddStain(", "ClearPool(", "Drink(", "PickPoolSpot(", "Rise(", "AddSwollen(",
            "AddBlood(", "BloodStacks(", "Summon(", "Track(", "AddFloorPatch(", "GrowStains(" })
            CHECK(Count(h, name) >= 1);
    }
}

int main()
{
    TestSliceSlotHealth();
    TestSpecNumbers();
    TestPoolsAndSwollen();
    TestHits();
    TestPoolFloor();
    TestTags();
    TestSourcePins();
    return Report("razorfen_kraul_charlga_test");
}
