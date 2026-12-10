// Host tests for DungeonKitFieldsLogic.h (Razorfen Kraul KT-RFK H1, rule 85): the patch network behind PuddleField's
// Neighbors, Chain, Touching and Grow (PuddleSet::Resize included); ShapeTouchesDisk against brute force and, in the
// parity job (KIT_FIELDS_BM_PARITY with BM_SRC), against MechanicGeometry.h's Contains; and the engine wiring's pins.
#include "DungeonKitFieldsLogic.h"
#include "check.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#ifdef KIT_FIELDS_BM_PARITY
#include "MechanicGeometry.h"       // tests/run.sh's parity job: -DKIT_FIELDS_BM_PARITY -I "$BM_SRC"
#endif

using namespace DungeonKit;

namespace
{
    using Ids = std::vector<std::uint32_t>;

    bool Same(Ids a, Ids b)
    {
        return a == b;
    }

    bool HasId(Ids const& ids, std::uint32_t id)
    {
        return std::find(ids.begin(), ids.end(), id) != ids.end();
    }

    std::string ReadFile(std::filesystem::path const& path)
    {
        std::ifstream in(path);
        std::stringstream ss;
        ss << in.rdbuf();
        return ss.str();
    }

    std::filesystem::path KitDir()
    {
        return std::filesystem::path(__FILE__).parent_path().parent_path() / "src" / "Kit";
    }

    bool Has(std::string const& text, char const* needle)
    {
        return text.find(needle) != std::string::npos;
    }

    // A disk sampled on a fine polar grid: does any sample fall in the shape (by the point rule, radius 0)?
    bool BruteTouches(PatchShape const& shape, PatchPose const& pose, Vec2 c, float z, float r)
    {
        if (ShapeTouchesDisk(shape, pose, c, z, 0.f))
            return true;
        for (int ring = 1; ring <= 20; ++ring)
        {
            float const rr = r * float(ring) / 20.f;
            int const steps = 12 + ring * 6;
            for (int k = 0; k < steps; ++k)
            {
                float const a = 2.f * kPi * float(k) / float(steps);
                if (ShapeTouchesDisk(shape, pose, { c.x + std::cos(a) * rr, c.y + std::sin(a) * rr }, z, 0.f))
                    return true;
            }
        }
        return false;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // ShapeTouchesDisk
    // ----------------------------------------------------------------------------------------------------------------

    void TestCircleAndDonut()
    {
        PatchPose const at{ 0.f, 0.f, 10.f, 0.f };
        PatchShape const flare = PatchShape::Circle(6.f);
        CHECK(ShapeTouchesDisk(flare, at, { 8.9f, 0.f }, 10.f, 3.f));       // 6 + 3 > 8.9
        CHECK(ShapeTouchesDisk(flare, at, { 9.f, 0.f }, 10.f, 3.f));        // edges touch
        CHECK(!ShapeTouchesDisk(flare, at, { 9.1f, 0.f }, 10.f, 3.f));
        CHECK(!ShapeTouchesDisk(flare, at, { 1.f, 0.f }, 17.f, 3.f));       // another floor (zTolerance 6)
        CHECK(ShapeTouchesDisk(flare, at, { 1.f, 0.f }, 15.f, 3.f));

        PatchShape const ring = PatchShape::Donut(5.f, 10.f);
        CHECK(!ShapeTouchesDisk(ring, at, { 0.f, 0.f }, 10.f, 4.f));        // wholly in the hole
        CHECK(!ShapeTouchesDisk(ring, at, { 1.f, 0.f }, 10.f, 4.f));        // 1 + 4 = 5: the inner edge is exclusive
        CHECK(ShapeTouchesDisk(ring, at, { 1.5f, 0.f }, 10.f, 4.f));
        CHECK(ShapeTouchesDisk(ring, at, { 13.f, 0.f }, 10.f, 3.f));
        CHECK(!ShapeTouchesDisk(ring, at, { 13.5f, 0.f }, 10.f, 3.f));
    }

    void TestCone()
    {
        // Roogug's Belch: a 60 degree cone, 20 yd, aimed along +x.
        PatchPose const boss{ 0.f, 0.f, 0.f, 0.f };
        PatchShape const belch = PatchShape::Cone(60.f, 20.f);
        CHECK(ShapeTouchesDisk(belch, boss, { 10.f, 0.f }, 0.f, 5.f));      // dead ahead
        CHECK(ShapeTouchesDisk(belch, boss, { 24.f, 0.f }, 0.f, 5.f));      // past the tip, the rim reaches back
        CHECK(!ShapeTouchesDisk(belch, boss, { 25.5f, 0.f }, 0.f, 5.f));
        CHECK(ShapeTouchesDisk(belch, boss, { -3.f, 0.f }, 0.f, 5.f));      // behind, but the apex is in the slick
        CHECK(!ShapeTouchesDisk(belch, boss, { -6.f, 0.f }, 0.f, 5.f));
        // Beside the 30 degree edge: the slick's center is outside the opening, its rim crosses the edge.
        float const edge = 30.f * kPi / 180.f;
        Vec2 const onEdge{ std::cos(edge) * 12.f, std::sin(edge) * 12.f };
        Vec2 const out{ -std::sin(edge), std::cos(edge) };                  // the outward normal of that edge
        CHECK(ShapeTouchesDisk(belch, boss, { onEdge.x + out.x * 4.9f, onEdge.y + out.y * 4.9f }, 0.f, 5.f));
        CHECK(!ShapeTouchesDisk(belch, boss, { onEdge.x + out.x * 5.2f, onEdge.y + out.y * 5.2f }, 0.f, 5.f));
        // The facing follows the pose and the shape's offset (a rear cone).
        PatchShape rear = PatchShape::Cone(60.f, 20.f);
        rear.facingOffsetDeg = 180.f;
        CHECK(!ShapeTouchesDisk(rear, boss, { 10.f, 0.f }, 0.f, 2.f));
        CHECK(ShapeTouchesDisk(rear, boss, { -10.f, 0.f }, 0.f, 2.f));
        PatchPose const north{ 0.f, 0.f, 0.f, kPi / 2.f };
        CHECK(ShapeTouchesDisk(belch, north, { 0.f, 10.f }, 0.f, 1.f));
        CHECK(!ShapeTouchesDisk(belch, north, { 10.f, 0.f }, 0.f, 1.f));
        // Reflex and full cones.
        CHECK(ShapeTouchesDisk(PatchShape::Cone(270.f, 10.f), boss, { 0.f, -5.f }, 0.f, 0.5f));
        CHECK(!ShapeTouchesDisk(PatchShape::Cone(270.f, 10.f), boss, { -5.f, 0.f }, 0.f, 0.5f));   // the open wedge
        CHECK(ShapeTouchesDisk(PatchShape::Cone(360.f, 10.f), boss, { -12.f, 0.f }, 0.f, 3.f));
    }

    void TestLine()
    {
        PatchPose const from{ 0.f, 0.f, 0.f, 0.f };
        PatchShape lane = PatchShape::Line(30.f, 4.f);
        CHECK(ShapeTouchesDisk(lane, from, { 15.f, 6.f }, 0.f, 4.f));       // 6 - 2 = 4: the rim touches
        CHECK(!ShapeTouchesDisk(lane, from, { 15.f, 6.5f }, 0.f, 4.f));
        CHECK(ShapeTouchesDisk(lane, from, { 33.f, 0.f }, 0.f, 3.f));
        CHECK(!ShapeTouchesDisk(lane, from, { 33.5f, 0.f }, 0.f, 3.f));
        CHECK(ShapeTouchesDisk(lane, from, { -2.f, 0.f }, 0.f, 3.f));       // behind the source
        lane.excludeStart = 5.f;
        CHECK(!ShapeTouchesDisk(lane, from, { 1.f, 0.f }, 0.f, 3.f));       // the safe start
        CHECK(ShapeTouchesDisk(lane, from, { 2.5f, 0.f }, 0.f, 3.f));
    }

    // Every shape against the sampled disk: the exact rule never says no where a sample says yes, and says yes only
    // within a sample step of a yes.
    void TestAgainstBruteForce()
    {
        std::vector<PatchShape> shapes{ PatchShape::Circle(6.f), PatchShape::Donut(4.f, 9.f),
            PatchShape::Cone(60.f, 20.f), PatchShape::Cone(120.f, 12.f), PatchShape::Cone(250.f, 10.f),
            PatchShape::Line(25.f, 5.f) };
        shapes.back().excludeStart = 3.f;
        PatchPose const pose{ 1.f, -2.f, 0.f, 0.7f };
        int disagree = 0;
        int total = 0;
        for (PatchShape const& shape : shapes)
            for (float x = -27.f; x <= 27.f; x += 1.87f)
                for (float y = -27.f; y <= 27.f; y += 1.69f)
                {
                    float const r = 2.5f;
                    bool const exact = ShapeTouchesDisk(shape, pose, { x, y }, 0.f, r);
                    bool const brute = BruteTouches(shape, pose, { x, y }, 0.f, r);
                    ++total;
                    if (exact == brute)
                        continue;
                    // A miss of the samples right at the rim: the disk grown by a sample step must agree.
                    if (exact && !brute && BruteTouches(shape, pose, { x, y }, 0.f, r + 0.1f))
                        continue;
                    ++disagree;
                }
        CHECK(total > 3000);
        CHECK(disagree == 0);
    }

#ifdef KIT_FIELDS_BM_PARITY
    // Radius 0 is the registry's own point test (MechanicGeometry.h Contains), shape for shape.
    void TestBossMechanicsParity()
    {
        namespace BM = BossMechanics;
        std::vector<std::pair<BM::Shape, PatchShape>> shapes{
            { BM::Shape::Circle(6.f), PatchShape::Circle(6.f) },
            { BM::Shape::Donut(4.f, 9.f), PatchShape::Donut(4.f, 9.f) },
            { BM::Shape::Cone(60.f, 20.f), PatchShape::Cone(60.f, 20.f) },
            { BM::Shape::Cone(200.f, 11.f), PatchShape::Cone(200.f, 11.f) },
            { BM::Shape::Line(25.f, 5.f), PatchShape::Line(25.f, 5.f) },
        };
        shapes[2].first.facingOffsetDeg = shapes[2].second.facingOffsetDeg = 180.f;
        shapes[4].first.excludeStart = shapes[4].second.excludeStart = 4.f;
        BM::Geo::Pose const bp{ 3.f, 1.f, 5.f, -1.1f };
        PatchPose const pp{ 3.f, 1.f, 5.f, -1.1f };
        int disagree = 0;
        int total = 0;
        for (auto const& [bm, kit] : shapes)
        {
            CHECK(int(bm.type) == int(kit.type));
            for (float x = -25.f; x <= 25.f; x += 0.73f)
                for (float y = -25.f; y <= 25.f; y += 0.81f)
                    for (float z : { 5.f, 10.9f, 11.2f })
                    {
                        ++total;
                        if (BM::Geo::Contains(bm, bp, { x, y, z }) != ShapeTouchesDisk(kit, pp, { x, y }, z, 0.f))
                            ++disagree;
                    }
        }
        CHECK(total > 10000);
        CHECK(disagree == 0);
    }
#endif

    // ----------------------------------------------------------------------------------------------------------------
    // The network on a PuddleSet
    // ----------------------------------------------------------------------------------------------------------------

    // Roogug's heroic slicks: 5 yd slicks, touch = centers within 10 yd.
    void TestNeighborsAndChain()
    {
        PuddleSet set;
        std::uint32_t const a = set.Add(0, { 0.f, 0.f }, 0.f, 5.f, 1000, 0, false).id;
        std::uint32_t const b = set.Add(0, { 9.f, 0.f }, 0.f, 5.f, 1000, 0, false).id;
        std::uint32_t const c = set.Add(0, { 18.f, 0.f }, 0.f, 5.f, 1000, 0, false).id;
        std::uint32_t const d = set.Add(0, { 40.f, 0.f }, 0.f, 5.f, 1000, 0, false).id;
        std::uint32_t const upper = set.Add(0, { 5.f, 0.f }, 20.f, 5.f, 1000, 0, false).id;   // another floor
        std::uint32_t const brief = set.Add(0, { 0.f, 9.f }, 0.f, 5.f, 0, 3000, false).id;    // gone at 3 s

        CHECK(Same(PuddleNeighbors(set, 2000, a, 10.f), Ids{ b, brief }));
        CHECK(Same(PuddleNeighbors(set, 2000, b, 10.f), Ids{ a, c }));
        CHECK(PuddleNeighbors(set, 2000, d, 10.f).empty());
        CHECK(Same(PuddleNeighbors(set, 2000, b, 9.f), Ids{ a, c }));        // exactly 9: edges count
        CHECK(PuddleNeighbors(set, 2000, b, 8.9f).empty());
        CHECK(Same(PuddleNeighbors(set, 2000, upper, 10.f), Ids{}));
        CHECK(Same(PuddleNeighbors(set, 5000, a, 10.f), Ids{ b }));          // the brief one expired
        CHECK(PuddleNeighbors(set, 2000, 999, 10.f).empty());

        // The chain: breadth first, the start first; a lone slick is a chain of one.
        CHECK(Same(PuddleChain(set, 2000, c, 10.f), Ids{ c, b, a, brief }));
        CHECK(Same(PuddleChain(set, 5000, c, 10.f), Ids{ c, b, a }));
        CHECK(Same(PuddleChain(set, 2000, d, 10.f), Ids{ d }));
        CHECK(PuddleChain(set, 5000, brief, 10.f).empty());
        CHECK(PuddleChain(set, 2000, 999, 10.f).empty());

        // Arming: they count by default, not with armedOnly.
        std::uint32_t const fresh = set.Add(2000, { 27.f, 0.f }, 0.f, 5.f, 1000, 0, false).id;
        CHECK(HasId(PuddleChain(set, 2500, a, 10.f), fresh));
        CHECK(!HasId(PuddleChain(set, 2500, a, 10.f, true), fresh));
        CHECK(HasId(PuddleChain(set, 3000, a, 10.f, true), fresh));
        // 16 slicks in a 4 x 4 grid at 10 yd spacing are one chain.
        PuddleSet grid;
        for (int i = 0; i < 16; ++i)
            grid.Add(0, { float(i % 4) * 10.f, float(i / 4) * 10.f }, 0.f, 5.f, 0, 0, false);
        CHECK(PuddleChain(grid, 0, 1, 10.f).size() == 16);
        CHECK(PuddleChain(grid, 0, 1, 9.9f).size() == 1);
    }

    // Charlga's heroic: a Purity flare (6 yd at the drinker) sets off the stains (3 yd) it touches.
    void TestTouching()
    {
        PuddleSet stains;
        std::uint32_t const near = stains.Add(0, { 8.f, 0.f }, 0.f, 3.f, 0, 0, false).id;
        std::uint32_t const far = stains.Add(0, { 9.5f, 0.f }, 0.f, 3.f, 0, 0, false).id;
        std::uint32_t const behind = stains.Add(0, { -8.f, 0.f }, 0.f, 3.f, 0, 0, false).id;
        PatchPose const drinker{ 0.f, 0.f, 0.f, 0.f };
        CHECK(Same(PuddlesTouching(stains, 0, PatchShape::Circle(6.f), drinker), Ids{ near, behind }));
        CHECK(Same(PuddlesTouching(stains, 0, PatchShape::Circle(6.5f), drinker), Ids{ near, far, behind }));
        CHECK(Same(PuddlesTouching(stains, 0, PatchShape::Cone(60.f, 20.f), drinker), Ids{ near, far }));
        CHECK(PuddlesTouching(stains, 0, PatchShape::Circle(6.f), { 0.f, 0.f, 9.f, 0.f }).empty());   // another floor
        std::uint32_t const arming = stains.Add(0, { 0.f, 5.f }, 0.f, 3.f, 1000, 0, false).id;
        CHECK(HasId(PuddlesTouching(stains, 500, PatchShape::Circle(6.f), drinker), arming));
        CHECK(!HasId(PuddlesTouching(stains, 500, PatchShape::Circle(6.f), drinker, true), arming));
        stains.Remove(near);
        CHECK(!HasId(PuddlesTouching(stains, 2000, PatchShape::Circle(6.f), drinker), near));
    }

    // Festering Ground: stains +1 yd per 10 s; Resize feeds Contains, the merge rule and the network.
    void TestGrow()
    {
        CHECK(PuddleGrownRadius(3.f, 1.f) == 4.f);
        CHECK(PuddleGrownRadius(3.f, 1.f, 3.5f) == 3.5f);
        CHECK(PuddleGrownRadius(5.f, 1.f, 4.f) == 5.f);     // already past the cap: stays
        CHECK(PuddleGrownRadius(3.f, -1.f, 2.f) == 2.f);    // a shrink ignores the cap
        CHECK(!PuddleGrownRadius(1.f, -1.f).has_value());
        CHECK(!PuddleGrownRadius(1.f, -2.f).has_value());

        PuddleSet set;
        std::uint32_t const s = set.Add(0, { 0.f, 0.f }, 0.f, 3.f, 0, 0, true).id;
        CHECK(!set.Contains(0, { 3.5f, 0.f }, 0.f));
        CHECK(set.Resize(s, 4.f));
        CHECK(set.Find(s)->radius == 4.f);
        CHECK(set.Contains(0, { 3.5f, 0.f }, 0.f));
        PuddleSet::AddResult const merged = set.Add(0, { 3.8f, 0.f }, 0.f, 3.f, 0, 0, true);
        CHECK(merged.merged && merged.id == s);              // the merge rule reads the grown radius
        CHECK(!set.Resize(s, 0.f));
        CHECK(!set.Resize(999, 4.f));
        CHECK(set.Find(s)->radius == 4.f);
        // Growth reaches a flare: a 4.5 yd flare 8.5 yd away misses a 3 yd stain and touches it grown to 4 yd.
        std::uint32_t const t = set.Add(0, { 8.5f, 0.f }, 0.f, 3.f, 0, 0, false).id;
        PatchPose const flare{ 0.f, 0.f, 0.f, 0.f };
        CHECK(!HasId(PuddlesTouching(set, 0, PatchShape::Circle(4.5f), flare), t));
        set.Resize(t, 4.f);
        CHECK(HasId(PuddlesTouching(set, 0, PatchShape::Circle(4.5f), flare), t));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The engine wiring (DungeonKitFields.h / .cpp): the API rows, Grow's zone hand-over, the look kept per zone
    // ----------------------------------------------------------------------------------------------------------------

    void TestSource()
    {
        std::string const h = ReadFile(KitDir() / "DungeonKitFields.h");
        std::string const cpp = ReadFile(KitDir() / "DungeonKitFields.cpp");
        CHECK(!h.empty() && !cpp.empty());
        CHECK(Has(h, "#include \"DungeonKitFieldsLogic.h\""));
        CHECK(Has(h, "std::vector<uint32> Neighbors(uint32 id, float yd, bool armedOnly = false) const"));
        CHECK(Has(h, "std::vector<uint32> Chain(uint32 id, float yd, bool armedOnly = false) const"));
        CHECK(Has(h, "std::vector<uint32> Touching(BossMechanics::Shape const& shape, Position const& pose,"));
        CHECK(Has(h, "std::optional<float> Grow(Creature* owner, uint32 id, float deltaYd, float capYd = 0.f);"));
        CHECK(Has(h, "uint32 GrowAll(Creature* owner, float deltaYd, float capYd = 0.f);"));
        CHECK(Has(h, "return PuddleNeighbors(_set, _clockMs, id, yd, armedOnly);"));
        CHECK(Has(h, "return PuddleChain(_set, _clockMs, id, yd, armedOnly);"));
        CHECK(Has(h, "return PuddlesTouching(_set, _clockMs, shape, pose, armedOnly);"));

        // Grow: the set first, then the new zone registered (and committed) before the old one is canceled.
        std::size_t const grow = cpp.find("std::optional<float> PuddleField::Grow(");
        std::size_t const growAll = cpp.find("uint32 PuddleField::GrowAll(");
        CHECK(grow != std::string::npos && growAll != std::string::npos && grow < growAll);
        std::string const body = cpp.substr(grow, growAll - grow);
        std::size_t const resize = body.find("_set.Resize(id, *next);");
        std::size_t const zone = body.find("Mechanic::Zone(owner, BossMechanics::Shapes::Circle(at, *next), warn)");
        std::size_t const cancel = body.find("Mechanic::Cancel(owner, it->second);");
        CHECK(resize != std::string::npos && zone != std::string::npos && cancel != std::string::npos);
        CHECK(resize < zone && zone < cancel);
        CHECK(Has(body, "if (armed || !look.fillTimer)"));
        CHECK(Has(body, "ref.Color(*look.color);") && Has(body, "ref.Tag(look.tag);"));
        // GrowAll walks a copy of the ids (Grow re-registers zones; never iterate the set it changes).
        std::string const all = cpp.substr(growAll, 700);
        CHECK(Has(all, "std::vector<uint32> ids;"));
        CHECK(all.find("ids.push_back(p.id);") < all.find("Grow(owner, id, deltaYd, capYd)"));
        // Add keeps the look; CancelZone and Clear drop it.
        CHECK(Has(cpp, "_looks[added.id] = ZoneLook{ spec.color, spec.fillTimer, spec.tag };"));
        CHECK(Has(cpp, "_looks.erase(id);") && Has(cpp, "_looks.clear();"));
    }
}

int main()
{
    TestCircleAndDonut();
    TestCone();
    TestLine();
    TestAgainstBruteForce();
#ifdef KIT_FIELDS_BM_PARITY
    TestBossMechanicsParity();
#endif
    TestNeighborsAndChain();
    TestTouching();
    TestGrow();
    TestSource();
    return Report("kit_fields_test");
}
