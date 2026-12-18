// Host tests for the shared kit's chaser speed ramp (Maraudon KT-MAR, F21: Noxxion's Spawns, 2.5 yd/s and 15%
// faster per second alive, no cap): SpeedRamp in DungeonKitChaseLogic.h (compound and linear, the design cap, the
// server ceiling, the stepped distance the engine covers, the arrival time from 20 yd), and pins on the Chaser's
// engine half (off by default, the setter, the step on time alive).
#include "DungeonKitChaseLogic.h"
#include "check.h"
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <optional>
#include <sstream>
#include <string>

using namespace DungeonKit;

namespace
{
    bool Near(float a, float b, float eps = 0.01f)
    {
        return std::fabs(a - b) <= eps;
    }

    std::filesystem::path KitDir()
    {
        return std::filesystem::path(__FILE__).parent_path().parent_path() / "src" / "Kit";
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

    void TestOff()
    {
        SpeedRamp off;
        CHECK(!off.Active());
        CHECK(Near(off.SpeedAt(5.f, 0), 5.f) && Near(off.SpeedAt(5.f, 60000), 5.f));
        CHECK(Near(off.SteppedDistance(5.f, 2000), 10.f, 0.001f));
        CHECK(off.MsToCover(5.f, 10.f) == std::optional<std::uint32_t>(2000));
        CHECK(off.SpeedAt(0.f, 5000) == 0.f);   // speed 0 (own run speed): no ramp
        CHECK(!off.MsToCover(0.f, 10.f));
    }

    void TestCompound()
    {
        SpeedRamp r;
        r.pctPerSec = 15.f;
        CHECK(r.Active() && r.compound);
        CHECK(Near(r.SpeedAt(2.5f, 0), 2.5f));
        CHECK(Near(r.SpeedAt(2.5f, 1000), 2.875f));
        CHECK(Near(r.SpeedAt(2.5f, 2000), 3.30625f));
        CHECK(Near(r.SpeedAt(2.5f, 5000), 2.5f * std::pow(1.15f, 5.f)));
        // doubles in about 5 s (FF flag 13)
        CHECK(r.SpeedAt(2.5f, 4900) < 5.f && r.SpeedAt(2.5f, 5000) > 5.f);
        // HANDOFF D1: from 20 yd they arrive in about 5.4 s [derived]; the stepped engine (250 ms) lags a little
        std::optional<std::uint32_t> const arrive = r.MsToCover(2.5f, 20.f);
        CHECK(arrive && *arrive >= 5200 && *arrive <= 5700);
        CHECK(r.SteppedDistance(2.5f, *arrive) >= 19.9f);
        // finer steps arrive no later
        SpeedRamp fine = r;
        fine.stepMs = 50;
        CHECK(*fine.MsToCover(2.5f, 20.f) <= *arrive);
        CHECK(fine.StepMs() == 50);
        fine.stepMs = 1;
        CHECK(fine.StepMs() == 50);             // at least 50 ms
    }

    void TestLinearAndCaps()
    {
        SpeedRamp r;
        r.pctPerSec = 15.f;
        r.compound = false;
        CHECK(Near(r.SpeedAt(2.5f, 2000), 3.25f));
        CHECK(Near(r.SpeedAt(2.5f, 10000), 6.25f));
        r.maxSpeed = 5.f;                       // a design cap (none on Noxxion)
        CHECK(Near(r.SpeedAt(2.5f, 10000), 5.f) && Near(r.SpeedAt(2.5f, 1000), 2.875f));
        SpeedRamp uncapped;
        uncapped.pctPerSec = 15.f;
        CHECK(Near(uncapped.SpeedAt(2.5f, 600000), SpeedRamp::kRampSpeedCeiling));   // the server safety bound
        CHECK(uncapped.SpeedAt(2.5f, 20000) < SpeedRamp::kRampSpeedCeiling);         // 20 s: still under it
    }

    void TestEngineSource()
    {
        std::string const h = ReadFile(KitDir() / "DungeonKitChase.h");
        std::string const cpp = ReadFile(KitDir() / "DungeonKitChase.cpp");
        CHECK(!h.empty() && !cpp.empty());
        CHECK(Has(h, "SpeedRamp ramp;"));
        CHECK(Has(h, "void SetSpeed(Creature* chaser, float speed);"));
        // the ramp is the spec's last field (designated initializers of older users stay valid)
        std::size_t const spec = h.find("struct ChaserSpec");
        std::size_t const specEnd = h.find("\n    };", spec);
        CHECK(spec != std::string::npos && h.find("SpeedRamp ramp;", spec) < specEnd
            && h.find("onEnd;", spec) < h.find("SpeedRamp ramp;", spec));
        // stepped on time alive, only with a ramp and an own speed
        CHECK(Has(cpp, "if (_spec.ramp.Active() && _rampBase > 0.f)"));
        CHECK(Has(cpp, "_spec.speed = _spec.ramp.SpeedAt(_rampBase, _aliveMs);"));
        // the speed is restored at the end as before (ownSpeed)
        CHECK(Has(cpp, "chaser->UpdateSpeed(MOVE_RUN, false);"));
    }
}

int main()
{
    TestOff();
    TestCompound();
    TestLinearAndCaps();
    TestEngineSource();
    return Report("kit_chase_ramp_test");
}
