// Host tests for AtalalarionLogic.h and boss_atalalarion_rework.cpp (D7, Atal'alarion; the stub WP-S0 pre-wired,
// handoff section 3.2): the spell slice, the tag block and the creature slice, the entry and the key, the health, and
// the stub's source rules (NoAssist before UpdateVictim, the arena guard, the registration); D7's pure rules (the
// chain order, the seal judge, Fury and Unbound, the scaled hits, the throw, the tank's Spot, the cycle, the summary
// line, the Park's pieces round the bars) and the engine's wiring (the texts it says, the package hooks, the death
// path).
#include "../src/SunkenTemple/AtalalarionLogic.h"
#include "check.h"
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

using namespace Atalalarion;
namespace R = SunkenTempleRework;

namespace
{
    std::filesystem::path SourceDir()
    {
        return std::filesystem::path(__FILE__).parent_path().parent_path() / "src" / "SunkenTemple";
    }

    std::string ReadFile(std::filesystem::path const& path)
    {
        std::ifstream in(path);
        std::stringstream text;
        text << in.rdbuf();
        return text.str();
    }

    bool Has(std::string const& text, std::string const& what)
    {
        return text.find(what) != std::string::npos;
    }

    void TestSliceAndTags()
    {
        CHECK(kSpellSlice.first == 224240 && kSpellSlice.last == 224309);
        CHECK(R::kSpellsReservation.Contains(kSpellSlice.first) && R::kSpellsReservation.Contains(kSpellSlice.last));
        CHECK(kSpellsUsed <= kSpellSlice.Size());
        CHECK(kTagBlock.first == 1540 && kTagBlock.last == 1559);
        CHECK(R::kDrillTagBlock.Contains(kTagBlock.first) && R::kDrillTagBlock.Contains(kTagBlock.last));
        CHECK(kCreatureSlice.first == 302190 && kCreatureSlice.last == 302194);
        CHECK(R::kCreaturesReservation.Contains(kCreatureSlice.first)
            && R::kCreaturesReservation.Contains(kCreatureSlice.last));
        CHECK(Tune::kWarnFloorMs >= 1500);
    }

    void TestEntryAndKey()
    {
        CHECK(kSlot == R::SLOT_ATALALARION && kSlot == 0);
        CHECK(kEntry == 8580);
        CHECK(kGameObjectSlice.first == 301623 && kGameObjectSlice.last == 301628);
        CHECK(std::string(kKey) == R::kKeyAtalalarion);
    }

    void TestHealth()
    {
        CHECK(Tune::kHealth.normal == R::Health::kAtalalarion.normal);
        CHECK(Tune::kHealth.heroic > Tune::kHealth.normal);
    }

    bool Near(float a, float b, float eps = 0.01f)
    {
        return std::fabs(a - b) <= eps;
    }

    void TestIds()
    {
        CHECK(SPELL_CHAIN_BEAM == 224240 && SPELL_BLEED == 224252);
        CHECK(SPELL_CHAIN_BEAM + kSpellsUsed - 1 == SPELL_BLEED && kSpellsUsed == 13);
        CHECK(NPC_CHAIN_STALKER == 302190);
        CHECK(GO_SEAL == 301623 && std::uint32_t(GO_SEAL) == std::uint32_t(R::GO_SEAL_LIGHT_FIRST));
        CHECK(GO_STATUE_GLOW == R::GO_ATALAI_LIGHT_SMALL);
        // G1-TAGS-READY's numbers for the same mechanics; 1546-1549 live-only.
        CHECK(TAG_SEAL_PARK == 1540 && TAG_CHAIN_MISSED == 1541 && TAG_TREMOR == 1542 && TAG_SLAM == 1543);
        CHECK(TAG_TANK_SPOT == 1544 && TAG_BLOOD == 1545);
        CHECK(TAG_BAR_TREMOR == 1546 && TAG_BAR_SLAM == 1547 && TAG_BOUND == 1548 && TAG_SLAM_TANK == 1549);
        // The stock text groups stay where they are; D7's follow.
        CHECK(YELL_AT_BANISHMENT == 0 && YELL_AT_AGGRO == 1 && EMOTE_AT_SEAL == 2 && SAY_AT_DEATH == 8);
    }

    void TestTune()
    {
        CHECK(Tune::kTremorCastMs >= Tune::kWarnFloorMs && Tune::kSlamCastMs >= Tune::kWarnFloorMs);
        CHECK(Tune::kCircleLeadMs.normal >= Tune::kWarnFloorMs && Tune::kCircleLeadMs.heroic >= Tune::kWarnFloorMs);
        CHECK(Tune::kGlowLeadMs.heroic == 20000 && Tune::kCircleLeadMs.heroic == 5000);
        CHECK(Tune::kTremorAtMs + Tune::kTremorCastMs <= Tune::kSlamAtMs);
        CHECK(Tune::kSlamAtMs + Tune::kSlamCastMs <= Tune::kBleedAtMs);
        CHECK(Tune::kBleedAtMs < Tune::kCycleMs);
        CHECK(Tune::kBoundMs == 6000 && Tune::kBoundStunMs < Tune::kBoundMs);
        CHECK(Tune::kBleedMs % Tune::kBleedTickMs == 0);
        // Rule 153: heroic matches or beats normal on every value.
        CHECK(Tune::kRoarPct.heroic >= Tune::kRoarPct.normal && Tune::kLashPct.heroic >= Tune::kLashPct.normal);
        CHECK(Tune::kTremorPct.heroic >= Tune::kTremorPct.normal && Tune::kSlamPct.heroic >= Tune::kSlamPct.normal);
        CHECK(Tune::kBleedTickPct.heroic >= Tune::kBleedTickPct.normal);
        CHECK(Tune::kBleedTargets.heroic >= Tune::kBleedTargets.normal);
    }

    void TestCycleAndChains()
    {
        CHECK(CycleMs(0) == 0 && CycleMs(19999) == 19999 && CycleMs(20000) == 0 && CycleMs(46000) == 6000);
        CHECK(ChainAtMs(0) == 20000 && ChainAtMs(5) == 120000);
        CHECK(AutoChainLimit(false) == 0 && AutoChainLimit(true) == 6);
        // Normal: round the ring (kStatueOrder 2, 5, 3, 1, 4, 6) from the seal nearest him, never that one first.
        CHECK(NearestSeal(R::kAtalalarionSpawn.XY()) == 1);
        std::uint32_t const ring[] = { 4, 6, 2, 5, 3, 1, 4 };
        for (std::uint32_t k = 0; k < 7; ++k)
            CHECK(ChainStatue(k, false, 1) == ring[k]);
        CHECK(ChainStatue(0, false, 6) == 2);
        CHECK(ChainStatue(0, false, 99) == 5);                     // a bad start reads as the ring's first
        // Heroic: the number order, each once, then none.
        for (std::uint32_t k = 0; k < 6; ++k)
            CHECK(ChainStatue(k, true, 1) == k + 1);
        CHECK(ChainStatue(6, true, 1) == 0);
        for (std::uint32_t s = 1; s <= kStatueCount; ++s)
            CHECK(NearestSeal(SealOf(s)) == s);
        CHECK(StatueBit(1) == 1u && StatueBit(6) == 32u && StatueBit(0) == 0u && StatueBit(7) == 0u);
    }

    // CLEAR1 F-SEAL: the seal's Park is held for each bar and armed again at its end, every piece under BM's Park
    // hold cap (BossMechanics.Bots.Park.HoldCapMs, 8000 by default); the engine wires the hold and the re-arm.
    void TestParkSegments()
    {
        CHECK(Tune::kBmParkHoldCapMs == 8000);
        // Normal: the glow comes with the Slam's bar (12 s): one piece, from the bar's end to the chain.
        ParkTimeline const n = ParkSegments(false);
        CHECK(n.count == 1);
        CHECK(n.segments[0].fromMs == 14000 && n.segments[0].toMs == 20000);
        CHECK(LongestParkSegmentMs(false) == 6000);
        // Heroic: the glow at the cycle's start: 0-6, 9-12 and 14-20 s.
        ParkTimeline const h = ParkSegments(true);
        CHECK(h.count == 3);
        CHECK(h.segments[0].fromMs == 0 && h.segments[0].toMs == 6000);
        CHECK(h.segments[1].fromMs == 9000 && h.segments[1].toMs == 12000);
        CHECK(h.segments[2].fromMs == 14000 && h.segments[2].toMs == 20000);
        CHECK(LongestParkSegmentMs(true) == 6000);
        // No piece overlaps a bar.
        for (bool heroic : { false, true })
        {
            ParkTimeline const t = ParkSegments(heroic);
            for (std::uint32_t i = 0; i < t.count; ++i)
            {
                ParkSegment const& seg = t.segments[i];
                CHECK(seg.fromMs < seg.toMs && seg.toMs <= Tune::kCycleMs);
                CHECK(seg.toMs <= Tune::kTremorAtMs || seg.fromMs >= Tune::kTremorAtMs + Tune::kTremorCastMs);
                CHECK(seg.toMs <= Tune::kSlamAtMs || seg.fromMs >= Tune::kSlamAtMs + Tune::kSlamCastMs);
                CHECK(seg.toMs - seg.fromMs <= Tune::kBmParkHoldCapMs);
            }
        }

        std::string const src = ReadFile(SourceDir() / "boss_atalalarion_rework.cpp");
        CHECK(Has(src, "HoldParks(\"tremor\")") && Has(src, "HoldParks(\"slam\")"));
        CHECK(Has(src, "ReleaseParks(r.tag == TAG_BAR_SLAM ? \"slam\" : \"tremor\")"));
        CHECK(Has(src, "void ArmPark(uint32 statue)"));
    }

    void TestSeal()
    {
        for (std::uint32_t s = 1; s <= kStatueCount; ++s)
        {
            Vec2 const seal = SealOf(s);
            CHECK(InSeal(seal, s));
            CHECK(InSeal(DungeonKit::Advance(seal, 1.f, 6.9f), s));
            CHECK(!InSeal(DungeonKit::Advance(seal, 1.f, 7.2f), s));
        }
        CHECK(!InSeal(SealOf(1), 0) && !InSeal(SealOf(1), 7));
    }

    void TestFuryAndUnbound()
    {
        CHECK(FuryPct(60000, false) == 0.f);
        CHECK(Near(FuryPct(999, true), 0.f) && Near(FuryPct(1000, true), 2.f) && Near(FuryPct(57999, true), 114.f));
        CHECK(Near(FuryPct(600000, true), Tune::kFuryCeilingPct));
        CHECK(!FuryAtCeiling(499000, true) && FuryAtCeiling(500000, true) && !FuryAtCeiling(900000, false));
        CHECK(UnboundAfterMiss(0, false) == 1 && UnboundAfterMiss(4, false) == 5 && UnboundAfterMiss(5, false) == 5);
        CHECK(UnboundAfterMiss(5, true) == 6 && UnboundAfterMiss(40, true) == 41);
        CHECK(Near(UnboundBonusPct(3, false), 30.f) && Near(UnboundBonusPct(9, false), 50.f));
        CHECK(Near(UnboundBonusPct(9, true), 90.f));
        CHECK(ShownStacks(114) == 114 && ShownStacks(1000) == 255);
    }

    void TestScaledHits()
    {
        // Normal: the Tremor, the Slam and the lash never grow; his melee, the roar and the bleed grow by Unbound.
        CHECK(Near(ScaledAvoidablePct(50.f, false, 0.f, 5), 50.f));
        CHECK(Near(ScaledUnboundPct(10.f, false, 0.f, 2), 12.f));
        CHECK(Near(ScaledUnboundPct(10.f, false, 500.f, 2), 12.f));    // no Fury on normal
        // Heroic: Fury, then Unbound (they multiply).
        CHECK(Near(ScaledAvoidablePct(75.f, true, 0.f, 0), 75.f));
        CHECK(Near(ScaledAvoidablePct(75.f, true, 100.f, 0), 150.f));
        CHECK(Near(ScaledAvoidablePct(50.f, true, 100.f, 2), 120.f));
        CHECK(Near(ScaledUnboundPct(15.f, true, 0.f, 1), 16.5f));
        CHECK(Near(MeleeFactor(false, 0.f, 0), 1.f) && Near(MeleeFactor(false, 0.f, 5), 1.5f));
        CHECK(Near(MeleeFactor(false, 0.f, 7), 1.5f));                  // normal's cap
        CHECK(Near(MeleeFactor(true, 114.f, 0), 2.14f));
    }

    void TestThrowAndSpot()
    {
        Vec2 const c = R::kPitCenter.XY();
        CHECK(Near(PitThrowYd(c, 0.f, Tune::kSlamThrowYd), Tune::kSlamThrowYd));
        Vec2 const at40 = DungeonKit::Advance(c, 0.f, 40.f);
        CHECK(Near(PitThrowYd(at40, 0.f, 20.f), 6.f, 0.05f));           // cut at the 46 yd circle
        CHECK(Near(PitThrowYd(at40, float(M_PI), 20.f), 20.f));          // inward: the full throw
        CHECK(PitThrowYd(DungeonKit::Advance(c, 0.f, 45.f), 0.f, 20.f) == 0.f);   // 1 yd left: no throw
        CHECK(PitThrowYd(DungeonKit::Advance(c, 0.f, 50.f), 0.f, 20.f) == 0.f);   // already outside
        CHECK(Near(WallCutYd(20.f, 30.f), 20.f) && Near(WallCutYd(20.f, 10.f), 9.f) && WallCutYd(20.f, 2.5f) == 0.f);
        for (std::uint32_t s = 1; s <= kStatueCount; ++s)
        {
            Vec2 const boss = R::kAtalalarionSpawn.XY();
            Vec2 const spot = TankSpot(boss, s);
            CHECK(Near(DungeonKit::Distance(boss, spot), Tune::kTankSpotYd, 0.05f));
            CHECK(DungeonKit::Distance(spot, SealOf(s)) < DungeonKit::Distance(boss, SealOf(s))
                || DungeonKit::Distance(boss, SealOf(s)) < Tune::kTankSpotYd);
            Vec2 const onSeal = TankSpot(SealOf(s), s);
            CHECK(Near(DungeonKit::Distance(SealOf(s), onSeal), Tune::kTankSpotYd, 0.05f));
        }
    }

    void TestSummary()
    {
        Counters c;
        c.chains = 6;
        c.bound = 4;
        c.missed = 2;
        c.maxFuryPct = 114;
        std::string const line = SummaryLine(c);
        CHECK(Has(line, "chains=6 bound=4 missed=2"));
        CHECK(Has(line, "max_fury=114"));
        for (char const* key : { "seals=", "roars=", "lashes=", "max_unbound=", "tremors=", "slams=", "thrown=",
                 "throw_blocked=", "bled=", "bars_lost=", "bars_skipped=" })
            CHECK(Has(line, key));
    }

    void TestWiring()
    {
        std::string const text = ReadFile(SourceDir() / "boss_atalalarion_rework.cpp");
        for (char const* group : { "YELL_AT_BANISHMENT", "YELL_AT_AGGRO", "EMOTE_AT_SEAL", "YELL_AT_BOUND",
                 "YELL_AT_MISSED",
                 "EMOTE_AT_TREMOR", "YELL_AT_BLOOD", "YELL_AT_LAST_CHAIN", "SAY_AT_DEATH" })
            CHECK(Has(text, std::string("Talk(") + group));
        // The death path: BossAI::JustDied writes the slot DONE (the instance summons the Idol where he fell).
        std::size_t const died = text.find("void JustDied(Unit* killer) override");
        CHECK(died != std::string::npos && text.find("BossAI::JustDied(killer);", died) != std::string::npos);
        CHECK(Has(text, "_package = AtalalarionRework::CreateWardensReturn(*this);"));
        CHECK(Has(text, "instance->GetData(DATA_ATAL_HM_PULL) != 0"));
        CHECK(Has(text, "SunkenTempleTest::HandleAtalHardMode"));
        CHECK(Has(text, "SetControlled(true, UNIT_STATE_ROOT)"));       // the bind holds him (immunity row 1982)
        CHECK(Has(text, "Mechanic::Describe("));
        // The Tremor's circle floats on the water (the registry's own marker lies on the floor under it).
        CHECK(Has(text, "me->StopMoving();\n        DrawTremorLook();"));
        CHECK(Has(text, "SurfaceZ(DungeonKit::PlaneOf(me), me->GetPositionZ()) + Tune::kTremorLookLiftYd"));
        CHECK(Has(text, "draw(AT_FLAT_RING, Tune::kTremorRadiusYd)"));
        CHECK(Has(text, "ClearTremorLook();\n        _summons.DespawnAll(me);"));
        CHECK(TremorFillYd(0) == 0.f && Near(TremorFillYd(1500), 10.f, 0.01f));
        CHECK(TremorFillYd(3000) == Tune::kTremorRadiusYd && TremorFillYd(9000) == Tune::kTremorRadiusYd);
        std::string const fight = ReadFile(SourceDir() / "AtalalarionFight.h");
        for (char const* hook : { "virtual void OnChain(", "virtual void OnSpellCast(", "virtual void OnSpellFailed(",
                 "virtual void OnDamageTaken(", "virtual void OnSummonDied(", "virtual bool Busy(" })
            CHECK(Has(fight, hook));
        for (char const* call : { "virtual ChainResult DropChain(", "virtual bool LightSeal(", "virtual float FuryPct(",
                 "virtual float ScaleHit(", "virtual void SetAutoChains(" })
            CHECK(Has(fight, call));
        std::string const instance = ReadFile(SourceDir() / "instance_sunken_temple_rework.cpp");
        CHECK(Has(instance, "RefreshIdol(\"kill\")"));
        // The banishment yell (F-1 QUEUE D7H): watched before UpdateVictim, so it fires out of combat.
        {
            std::size_t const update = text.find("void UpdateAI(",
                text.find("struct boss_atalalarion_rework : public"));
            std::size_t const watch = text.find("WatchArming();", update);
            std::size_t const victim = text.find("UpdateVictim()", update);
            CHECK(watch != std::string::npos && victim != std::string::npos && watch < victim);
            CHECK(Has(text, "instance->GetData(DATA_ATAL_HM_ARMED) != 0"));
        }
        // R-1 GC n1: JustSummoned never hands a package unit to BossAI's zone call.
        {
            std::size_t const js = text.find("void JustSummoned(Creature* summon) override");
            std::size_t const end = text.find("void SummonedCreatureDespawn(", js);
            CHECK(js != std::string::npos && end != std::string::npos);
            std::string const body = text.substr(js, end - js);
            CHECK(!Has(body, "BossAI::JustSummoned"));
            CHECK(Has(body, "ZoneOnSummon(me->IsEngaged(), _summonZone)"));
        }
    }

    // The arming yell fires once, on the flag's rise while he waits; the first look and a fight never speak it.
    // R-1 GC n1: a package summon asked to stay out of combat stays out.
    void TestArmingAndSummons()
    {
        CHECK(!BanishmentYellDue(std::nullopt, true, true));       // spawn or reload with the flag set: quiet
        CHECK(BanishmentYellDue(false, true, true));
        CHECK(!BanishmentYellDue(true, true, true));                // already armed
        CHECK(!BanishmentYellDue(false, true, false));              // in combat (the arming refuses that anyway)
        CHECK(!BanishmentYellDue(false, false, true));
        CHECK(ZoneOnSummon(true, true) && !ZoneOnSummon(true, false) && !ZoneOnSummon(false, true));
    }

    void TestSource()
    {
        std::string const text = ReadFile(SourceDir() / "boss_atalalarion_rework.cpp");
        CHECK(!text.empty());
        {
            std::size_t const update = text.find("void UpdateAI(",
                text.find("struct boss_atalalarion_rework : public"));
            std::size_t const noAssist = text.find("SunkenTempleRework::NoAssist(me);", update);
            std::size_t const victim = text.find("UpdateVictim()", update);
            CHECK(update != std::string::npos && noAssist != std::string::npos && victim != std::string::npos);
            CHECK(noAssist < victim);
            CHECK(Has(text, "RegisterDungeonReworkCreatureAI(boss_atalalarion_rework, "
                "SunkenTempleRework::kInstanceScriptName)"));
            CHECK(Has(text, "BossAI(creature, SLOT_ATALALARION)"));
        }
        CHECK(Has(text, "SunkenTempleTest::RegisterBoss(kKey, TestCommands())"));
        CHECK(Has(text, "OnBossPull(me, kKey"));
        CHECK(Has(text, "void AddSC_boss_atalalarion_rework()"));
    }
}

int main()
{
    TestSliceAndTags();
    TestEntryAndKey();
    TestHealth();
    TestSource();
    TestIds();
    TestTune();
    TestCycleAndChains();
    TestSeal();
    TestParkSegments();
    TestFuryAndUnbound();
    TestScaledHits();
    TestThrowAndSpot();
    TestSummary();
    TestWiring();
    TestArmingAndSummons();
    return Report("sunk_atalalarion_test");
}
