// Host tests for NoxxionLogic.h and boss_noxxion_rework.cpp (D1, Noxxion; the stub WP-S0 pre-wired,
// handoff section 3.2): the spell slice, the tag block and the creature slice, the entry and the key, the health
// against the HealthModifier, and the stub's source rules (NoAssist before UpdateVictim, the arena guard, the
// registration). D1's rules: the Shed meter, the landing distances, Rupture's bearings and credit, the lob delay,
// Engorged, the Volley's percents, the puddle's end, heroic at least normal, the rule 20 row, the tags (G1) and the
// engine's source rules (the kit pieces it must use, the Spawn's script).
#include "../src/Maraudon/NoxxionLogic.h"
#include "check.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

using namespace Noxxion;
namespace R = MaraudonRework;

namespace
{
    std::filesystem::path SourceDir()
    {
        return std::filesystem::path(__FILE__).parent_path().parent_path() / "src" / "Maraudon";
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
        CHECK(kSpellSlice.first == 222300 && kSpellSlice.last == 222369);
        CHECK(R::kSpellsReservation.Contains(kSpellSlice.first) && R::kSpellsReservation.Contains(kSpellSlice.last));
        CHECK(kSpellsUsed <= kSpellSlice.Size());
        CHECK(kTagBlock.first == 1200 && kTagBlock.last == 1219);
        CHECK(R::kDrillTagBlock.Contains(kTagBlock.first) && R::kDrillTagBlock.Contains(kTagBlock.last));
        CHECK(kCreatureSlice.first == 302030 && kCreatureSlice.last == 302037);
        CHECK(R::kCreaturesReservation.Contains(kCreatureSlice.first)
            && R::kCreaturesReservation.Contains(kCreatureSlice.last));
        CHECK(Tune::kWarnFloorMs >= 1500);
    }

    void TestEntryAndKey()
    {
        CHECK(kSlot == R::SLOT_NOXXION && kSlot == 0);
        CHECK(std::string(kKey) == R::kBossKeys[kSlot]);
        CHECK(kEntry == 13282);
    }

    void TestHealth()
    {
        // Built health = ceil(basehp0 x HealthModifier): within 5 of the section 3.6 normal number.
        double const built = std::ceil(double(R::kBaseHealthWarrior46) * double(R::HealthModifier::kNoxxion) - 1e-6);
        CHECK(built >= double(R::Health::kNoxxion.normal));
        CHECK(built <= double(R::Health::kNoxxion.normal) + 5.0);
        CHECK(Tune::kHealth.normal == R::Health::kNoxxion.normal);
        CHECK(Tune::kHealth.heroic == R::Health::kNoxxion.heroic);
        CHECK(Tune::kHealth.heroic > Tune::kHealth.normal);
    }

    void TestSource()
    {
        std::string const text = ReadFile(SourceDir() / "boss_noxxion_rework.cpp");
        CHECK(!text.empty());
        std::size_t const update = text.find("void UpdateAI(",
            text.find("struct boss_noxxion_rework : public"));
        std::size_t const noAssist = text.find("MaraudonRework::NoAssist(me);", update);
        std::size_t const victim = text.find("UpdateVictim()", update);
        CHECK(update != std::string::npos && noAssist != std::string::npos && victim != std::string::npos);
        CHECK(noAssist < victim);
        CHECK(Has(text, "RegisterDungeonReworkCreatureAI(boss_noxxion_rework, "
            "MaraudonRework::kInstanceScriptName)"));
        CHECK(Has(text, "MaraudonTest::RegisterBoss(kKey, TestCommands())"));
        CHECK(Has(text, "BossAI(creature, SLOT_NOXXION), _arena(ArenaFor(SLOT_NOXXION), LeashOptions(kKey))"));
        CHECK(Has(text, "options.bossStateId = SLOT_NOXXION;"));
        CHECK(Has(text, "OnBossPull(me, kKey"));
        CHECK(Has(text, "void AddSC_boss_noxxion_rework()"));
    }
    bool Near(double a, double b, double eps = 1e-3)
    {
        return std::fabs(a - b) <= eps;
    }

    void TestShedMeter()
    {
        uint32_t const maxHealth = 176000;                      // a fixed health: a Shed per 8,800 taken
        CHECK(ShedMeter::Step(maxHealth) == 8800);
        ShedMeter m;
        CHECK(m.Add(8799, maxHealth) == 0);
        CHECK(m.Add(1, maxHealth) == 1);
        CHECK(m.Carried() == 0);
        CHECK(m.Add(8800 * 3 + 100, maxHealth) == 3);           // a burst owes several
        CHECK(m.Carried() == 100);
        CHECK(m.Total() == 4);
        // Healed health taken again sheds again (counted damage, not a health line).
        ShedMeter heal;
        uint32_t owed = 0;
        for (int i = 0; i < 40; ++i)
            owed += heal.Add(8800 / 2, maxHealth);
        CHECK(owed == 20);
        heal.Reset();
        CHECK(heal.Total() == 0 && heal.Carried() == 0);
        CHECK(ShedMeter::Step(0) == 0);
        CHECK(m.Add(100, 0) == 0);
    }

    void TestShedPlaces()
    {
        CHECK(Near(ShedDistance(5.f), 18.f) && Near(ShedDistance(20.f), 20.f) && Near(ShedDistance(40.f), 22.f));
        CHECK(Near(RandomShedDistance(0.f), 18.f) && Near(RandomShedDistance(1.f), 22.f));
        CHECK(Near(RandomShedDistance(-1.f), 18.f) && Near(RandomShedDistance(0.5f), 20.f));
        CHECK(!ShedAimable(15.f) && ShedAimable(15.1f) && !ShedAimable(3.f));
        CHECK(Tune::kLandRadiusYd == 5.f && Tune::kLandWarnMs >= Tune::kWarnFloorMs);
        CHECK(Tune::kRuptureWarnMs >= Tune::kWarnFloorMs);
    }

    void TestRupture()
    {
        for (float rot : { 0.f, 1.3f, 6.2f, -0.7f })
        {
            auto const b = RuptureBearings(rot);
            CHECK(b.size() == 5);
            for (float o : b)
                CHECK(o >= 0.f && o < DungeonKit::kTwoPi + 1e-4f);
            std::array<float, 5> sorted = b;
            std::sort(sorted.begin(), sorted.end());
            for (size_t i = 1; i < sorted.size(); ++i)
                CHECK(Near(sorted[i] - sorted[i - 1], DungeonKit::kTwoPi / 5.f, 1e-3));
        }
        CHECK(RuptureDue(50.f, false) && RuptureDue(12.f, false));
        CHECK(!RuptureDue(50.1f, false) && !RuptureDue(40.f, true));
        CHECK(Tune::kRuptureYd == 20.f && Tune::kRuptureCount == 5);
    }

    void TestCounts()
    {
        CHECK(CleanSheds() == 19);
        CHECK(CleanSpawns() == 23);                             // the spec's count
        CHECK(Near(CleanKillSec(true, 3930.f), (225000.0 + 23.0 * 4500.0) / 3930.0, 0.01));
        CHECK(CleanKillSec(true, 3930.f) > 60.f && CleanKillSec(true, 3930.f) < 120.f);
    }

    void TestLob()
    {
        CHECK(LobLaunchDelayMs(20.f, 2000) == 0);              // 2 s of flight: at once
        CHECK(LobLaunchDelayMs(10.f, 2000) == 1000);
        CHECK(LobLaunchDelayMs(0.f, 3000) == 3000);
        CHECK(LobLaunchDelayMs(30.f, 2000) == 0);
        CHECK(LobLaunchDelayMs(10.f, 2000, 0.f) == 0);
    }

    void TestEngorged()
    {
        CHECK(Near(EngorgedFactor(0), 1.0) && Near(EngorgedFactor(5), 1.5));
        CHECK(Near(EngorgedScale(0), 1.0) && Near(EngorgedScale(5), 1.25) && Near(EngorgedScale(40), 1.25));
        CHECK(Tune::kEngorgedCap.normal == 5 && Tune::kEngorgedCap.heroic == 0);
        CHECK(Tune::kEngorgedCeiling == 255);
        // R-C6 A: heroic heals less a Reabsorb than normal (it reabsorbs far more: re-formed Spawns, no cap).
        CHECK(Near(Tune::kReabsorbHealPct.normal, 4.f) && Near(Tune::kReabsorbHealPct.heroic, 2.5f));
    }

    void TestVolley()
    {
        CHECK(Near(VolleyPct(false, 0), 12.0) && Near(VolleyPct(true, 0), 20.0));
        CHECK(Near(VolleyPct(false, 5), 18.0));
        CHECK(VolleyPoisonTicks() == 5);
        CHECK(Near(VolleyPoisonTickPct(false, 0), 2.0) && Near(VolleyPoisonTickPct(true, 0), 4.0));
        CHECK(Near(VolleyPoisonTickPct(false, 0) * VolleyPoisonTicks(), Tune::kVolleyPoisonPct.normal));
        CHECK(Tune::kVolleyYd == 45.f && Tune::kVolleyEveryMs == 13000);
        CHECK(Tune::kUppercutEveryMs == 13000);
    }

    void TestPuddle()
    {
        CHECK(PuddleStep(0, false) == PuddleEnd::Stays && PuddleStep(19999, false) == PuddleEnd::Stays);
        CHECK(PuddleStep(20000, false) == PuddleEnd::Dries);
        CHECK(PuddleStep(20000, true) == PuddleEnd::Stays && PuddleStep(30000, true) == PuddleEnd::Reforms);
        CHECK(!PuddleOverCeiling(59) && PuddleOverCeiling(60));
        // R-1-A m1: a missed meal sends a living, tracked Spawn crawling again; anything else is dropped.
        CHECK(AfterMissedMeal(true, true, true) == MissedMeal::Recrawl);
        CHECK(AfterMissedMeal(false, true, true) == MissedMeal::Drop);
        CHECK(AfterMissedMeal(true, false, true) == MissedMeal::Drop);
        CHECK(AfterMissedMeal(true, true, false) == MissedMeal::Drop);
        CHECK(Tune::kPuddleRadiusYd == 4.f);
    }

    // Heroic at least normal on every value that has both (the heroic-to-11 and hard-mode rules).
    void TestHeroicFloor()
    {
        CHECK(Tune::kSpawnHealth.heroic >= Tune::kSpawnHealth.normal);
        CHECK(Tune::kLandPct.heroic >= Tune::kLandPct.normal);
        CHECK(Tune::kPuddlePct.heroic >= Tune::kPuddlePct.normal);
        CHECK(Tune::kPuddleLifeMs.heroic >= Tune::kPuddleLifeMs.normal);
        CHECK(Tune::kVolleyPct.heroic >= Tune::kVolleyPct.normal);
        CHECK(Tune::kVolleyPoisonPct.heroic >= Tune::kVolleyPoisonPct.normal);
    }

    // G1-TAGS-READY: 1200 Shed, 1201 Rupture, 1202 Puddle, 1203 and 1204 the Reabsorbs, 1205 the Volley.
    void TestTags()
    {
        CHECK(TAG_SHED == 1200 && TAG_RUPTURE == 1201 && TAG_PUDDLE == 1202);
        CHECK(TAG_REABSORB == 1203 && TAG_REFORM_REABSORB == 1204 && TAG_VOLLEY == 1205);
        CHECK(TAG_TANK_PARK == 1206 && kTagBlock.Contains(TAG_TANK_PARK));
        CHECK(kTagBlock.Contains(TAG_SHED) && kTagBlock.Contains(TAG_VOLLEY));
        CHECK(kCreatureSlice.Contains(NPC_SLIME_PUDDLE));
        CHECK(kSpellSlice.Contains(SPELL_SHED_LOB) && kSpellSlice.Contains(SPELL_TOXIC_VOLLEY));
        CHECK(SPELL_TOXIC_VOLLEY == kSpellSlice.first + kSpellsUsed - 1);
        CHECK(kSpawnEntry == 13456);
    }

    // CLEAR2 fix 4: the bot tank's Park circle is wholly outside the Corruption Spewer's box (the hollow shell that hid
    // him from the healer and ranged), inside his arena's 50 yd cap, and the spots the tank stood in during the CLEAR2
    // run read as inside the box.
    void TestTankPark()
    {
        CHECK(TankParkClearOfSpewer());
        CHECK(SpewerBoxDistance(Tune::kTankPark) >= Tune::kTankParkRadiusYd + Tune::kTankParkSpewerClearYd);
        CHECK(Tune::kTankParkRadiusYd >= 5.f && Tune::kTankParkRadiusYd <= 6.f);
        CHECK(DungeonKit::Distance(Tune::kTankPark, R::kNoxxionSpawn.XY()) + Tune::kTankParkRadiusYd
            < R::kNoxxionCapYd);
        CHECK(Tune::kTankParkRenewMs < Tune::kTankParkMs);
        using DungeonKit::Vec2;
        for (Vec2 const inside : { Vec2{ 1144.0f, -190.1f }, Vec2{ 1142.3f, -189.8f }, Vec2{ 1139.3f, -181.6f },
            Vec2{ 1152.4f, -184.0f } })
        {
            CHECK(SpewerBoxDistance(inside) == 0.f);
            CHECK(!TankParkClearOfSpewer(inside));
        }
        // Near the DIAG's suggestion (1122, -207), off its water poly and farther from the shell.
        CHECK(SpewerBoxDistance(Tune::kTankPark) > SpewerBoxDistance({ 1122.f, -207.f }));
        CHECK(DungeonKit::Distance(Tune::kTankPark, { 1122.f, -207.f }) < 8.f);
    }

    void TestEngineSource()
    {
        std::string const text = ReadFile(SourceDir() / "boss_noxxion_rework.cpp");
        std::size_t const spawn = text.find("struct npc_noxxion_spawn : public ScriptedAI");
        CHECK(spawn != std::string::npos);
        std::size_t const update = text.find("void UpdateAI(", spawn);
        std::size_t const noAssist = text.find("MaraudonRework::NoAssist(me);", update);
        CHECK(update != std::string::npos && noAssist != std::string::npos);
        CHECK(noAssist < text.find("_chase.Update", update));
        CHECK(Has(text, "RegisterDungeonReworkCreatureAI(npc_noxxion_spawn, MaraudonRework::kInstanceScriptName)"));
        // The kit pieces (handoff 3.11): never a copy.
        CHECK(Has(text, "DungeonKit::Feast _feast;") && Has(text, "DungeonKit::FeastHow::FoodPulled"));
        CHECK(Has(text, "DungeonKit::KillOrderBook _order;") && Has(text, "KillOrderScore::NearOwner"));
        CHECK(Has(text, "DungeonKit::PuddleField _puddles;") && Has(text, "DungeonKit::Chaser _chase;"));
        CHECK(Has(text, "spec.ramp.compound = true;"));
        CHECK(Has(text, "SlideToFloor(me, filter, center, wanted)"));
        CHECK(Has(text, "FloorAtBearing(me, filter, center, bearing, Tune::kRuptureYd)"));
        CHECK(Has(text, "d.dispels.emplace_back(uint32(SPELL_TOXIC_VOLLEY)"));
        // R-1-A m1: the missed meal re-crawls (the never-begun one too, a guard Begin cannot reach today, RF-1 n2); a
        // Spawn killed as the meal ends the meal.
        CHECK(Has(text, "ai->Recrawl(food, \"missed\");") && Has(text, "Recrawl(guid, \"not-begun\");"));
        CHECK(Has(text, "AfterMissedMeal(_engaged && me->IsAlive(), alive, tracked)"));
        std::size_t const died = text.find("void OnSpawnDied(Creature* spawn)");
        CHECK(died != std::string::npos);
        CHECK(text.find("if (_feast.Active() && _feast.Food() == guid)", died) < text.find("++_killed;", died));
        // CLEAR2 fix 4: the tank Park is posted at the pull, renewed on its timer, tank-only and cancelled in Cleanup.
        CHECK(Has(text, "ref.Park(me).NoTelegraph().Eligible(tankOnly).Within(_bounds).Tag(TAG_TANK_PARK);"));
        CHECK(Has(text, "FloorAt(me, Filter(), Tune::kTankPark)"));
        std::size_t const engage = text.find("void JustEngagedWith(Unit* who) override");
        CHECK(engage != std::string::npos && text.find("ParkTank();", engage) < text.find("OnBossPull(me, kKey);",
            engage));
        CHECK(Has(text, "if (_now >= _parkRenewAt)"));
        std::size_t const cleanup = text.find("void Cleanup(char const* why)");
        CHECK(cleanup != std::string::npos && text.find("Mechanic::Cancel(me, _park);", cleanup) != std::string::npos);
        CHECK(!Has(text, "\t"));
    }
}

int main()
{
    TestSliceAndTags();
    TestEntryAndKey();
    TestHealth();
    TestSource();
    TestShedMeter();
    TestShedPlaces();
    TestRupture();
    TestCounts();
    TestLob();
    TestEngorged();
    TestVolley();
    TestPuddle();
    TestHeroicFloor();
    TestTags();
    TestTankPark();
    TestEngineSource();
    return Report("mara_noxxion_test");
}
