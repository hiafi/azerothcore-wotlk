// Host tests for the Maraudon shared helpers (WP-S0; handoff section 3.11 P2, P10, P11): the floor filter's pure half
// (SlideInward: the wanted cell first, then inward 1 yd at a time to the 10 yd floor, the floor itself tried, nothing
// below it; WadeOk's 1.5 yd), the capped rooms (CappedBox: a circle clamped to the box, no duplicate corners), the
// section of a point (SectionOf), and the engine half's source rules (MaraudonShared.cpp: the probe tests the z band,
// the room, the wade depth and, when asked, the navmesh; NoAssist; the instance lookup by script name).
#include "../src/Maraudon/MaraudonRework.h"
#include "check.h"
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

using namespace MaraudonRework;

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

    bool Near(float a, float b, float eps = 0.01f)
    {
        return std::fabs(a - b) <= eps;
    }

    void TestSlideInward()
    {
        Vec2 const center{ 0.f, 0.f };
        // Floor everywhere within 25 yd of the centre (z 5): a pick at 20 stays.
        auto disc25 = [&](Vec2 p) -> std::optional<float>
        {
            return DungeonKit::Distance(center, p) <= 25.f ? std::optional<float>(5.f) : std::nullopt;
        };
        std::optional<FloorCell> cell = SlideInward(center, Vec2{ 20.f, 0.f }, disc25);
        CHECK(cell && Near(cell->p.x, 20.f) && Near(cell->z, 5.f));
        // A pick at 40 slides back along its line to the first floor cell (25, 1 yd steps from 40).
        cell = SlideInward(center, Vec2{ 0.f, 40.f }, disc25);
        CHECK(cell && Near(cell->p.x, 0.f) && Near(cell->p.y, 25.f));
        // No floor beyond 10 yd: the slide ends at exactly 10 (a fractional distance tries the floor itself).
        auto disc10 = [&](Vec2 p) -> std::optional<float>
        {
            return DungeonKit::Distance(center, p) <= 10.001f ? std::optional<float>(0.f) : std::nullopt;
        };
        cell = SlideInward(center, Vec2{ 30.5f, 0.f }, disc10);
        CHECK(cell && Near(cell->p.x, 10.f));
        // Floor only within 8 yd: nothing at or beyond the 10 yd floor, so the caller re-rolls.
        auto disc8 = [&](Vec2 p) -> std::optional<float>
        {
            return DungeonKit::Distance(center, p) <= 8.f ? std::optional<float>(0.f) : std::nullopt;
        };
        CHECK(!SlideInward(center, Vec2{ 30.f, 0.f }, disc8));
        // A wanted point inside the floor gets its own try only.
        CHECK(SlideInward(center, Vec2{ 5.f, 0.f }, disc8));
        CHECK(!SlideInward(center, Vec2{ 9.f, 0.f }, disc8));
        // A custom floor and step.
        cell = SlideInward(center, Vec2{ 30.f, 0.f }, disc8, 4.f, 2.f);
        CHECK(cell && Near(cell->p.x, 8.f));
        CHECK(!SlideInward(center, Vec2{ 30.f, 0.f }, disc8, 4.f, 0.f));
        CHECK(kSlideMinYd == 10.f && kSlideStepYd == 1.f && kWadeMaxYd == 1.5f);
        CHECK(WadeOk(0.f) && WadeOk(1.5f) && !WadeOk(1.51f));
    }

    void TestCappedBox()
    {
        // A cap inside the box is a 32-gon.
        ArenaRegion const inside = CappedBox(Vec2{ 0.f, 0.f }, 10.f, -50.f, 50.f, -50.f, 50.f, -5.f, 5.f);
        CHECK(inside.polygon.size() == 32);
        CHECK(inside.Contains(Vec2{ 9.f, 0.f }, 0.f) && !inside.Contains(Vec2{ 11.f, 0.f }, 0.f));
        CHECK(!inside.Contains(Vec2{ 0.f, 0.f }, 6.f));
        // A cap past the box is clamped to it: the corners stay in, nothing past the box, no duplicate points.
        ArenaRegion const clamped = CappedBox(Vec2{ 0.f, 0.f }, 30.f, -10.f, 10.f, -20.f, 20.f, -5.f, 5.f);
        CHECK(clamped.polygon.size() < 32 && clamped.polygon.size() >= 4);
        for (std::size_t i = 0; i < clamped.polygon.size(); ++i)
        {
            Vec2 const& p = clamped.polygon[i];
            Vec2 const& q = clamped.polygon[(i + 1) % clamped.polygon.size()];
            CHECK(p.x >= -10.f && p.x <= 10.f && p.y >= -20.f && p.y <= 20.f);
            CHECK(DungeonKit::Distance(p, q) > 0.05f);
        }
        CHECK(clamped.Contains(Vec2{ 9.f, 15.f }, 0.f) && !clamped.Contains(Vec2{ 11.f, 0.f }, 0.f));
        // The real capped rooms: Noxxion's west walls, Celebras's island, Rotgrip's lake.
        CHECK(NoxxionArena().Contains(kNoxxionSpawn.XY(), kNoxxionSpawn.z));
        CHECK(!NoxxionArena().Contains(Vec2{ kNoxxionSpawn.x, kNoxxionSpawn.y + 55.f }, kNoxxionSpawn.z));
        CHECK(CelebrasArena().Contains(kCelebrasSpawn.XY(), kCelebrasSpawn.z));
        CHECK(!CelebrasArena().Contains(kRitualSpot.XY(), kRitualSpot.z));      // 83 yd west of the island
        CHECK(RotgripArena().Contains(Vec2{ kRotgripSpot.x + 35.f, kRotgripSpot.y }, kRotgripSpot.z));
        CHECK(!RotgripArena().Contains(Vec2{ kRotgripSpot.x + 45.f, kRotgripSpot.y }, kRotgripSpot.z));
    }

    void TestSectionOf()
    {
        // The three Finder starts, the Scepter landing (Pristine) and a point between Orange's two bosses.
        CHECK(SectionOf(kScepterLanding.XY(), kScepterLanding.z) == SECTION_PRISTINE);
        CHECK(SectionOf(Vec2{ 1050.f, -100.f }, -62.f) == SECTION_ORANGE);
        CHECK(SectionOf(Vec2{ 700.f, 60.f }, -86.f) == SECTION_PURPLE);
        CHECK(SectionOf(Vec2{ 140.f, -340.f }, -170.f) == SECTION_PRISTINE);
    }

    void TestEngineSource()
    {
        std::string const h = ReadFile(SourceDir() / "MaraudonShared.h");
        std::string const cpp = ReadFile(SourceDir() / "MaraudonShared.cpp");
        CHECK(!h.empty() && !cpp.empty());
        for (char const* decl : { "struct FloorFilter", "FloorFilter FloorFilterFor(uint32 slot, float zRef);",
            "FloorFilter MeshlokFloorFilter(float zRef);",
            "float WadeDepth(WorldObject const* ref, float x, float y, float floorZ);",
            "std::optional<Position> FloorAt(WorldObject const* ref, FloorFilter const& filter, Vec2 p);",
            "std::optional<Position> SlideToFloor(WorldObject const* ref, FloorFilter const& filter, Vec2 center, "
            "Vec2 wanted);", "InstanceScript* MaraInstance(WorldObject const* o);", "void NoAssist(Creature* me);" })
            CHECK(Has(h, decl));
        // The probe: the z band, the room, the wade, the navmesh when asked; the slide is the pure SlideInward.
        CHECK(Has(cpp, "std::fabs(h - filter.zRef) > filter.zBand"));
        CHECK(Has(cpp, "!filter.room.Contains(p, h)"));
        CHECK(Has(cpp, "WadeDepth(ref, p.x, p.y, h) > filter.maxWadeYd"));
        CHECK(Has(cpp, "CanReachPositionAndGetValidCoords(ref, x, y, z)"));
        CHECK(Has(cpp, "SlideInward(center, wanted,"));
        CHECK(Has(cpp, "GetLiquidData(ref->GetPhaseMask(), x, y, floorZ,"));
        CHECK(Has(cpp, "me->SetAssistanceTimer(0);"));
        CHECK(Has(cpp, "InstanceHasScript(o, kInstanceScriptName)"));
        CHECK(Has(cpp, "rule.nonTank = false;"));       // rule 93: the tank is a random player
    }
}

int main()
{
    TestSlideInward();
    TestCappedBox();
    TestSectionOf();
    TestEngineSource();
    return Report("mara_shared_test");
}
