// Host tests for VenoxisHardModeLogic.h (Zul'Gurub D2H, Serenity): the slots, key, slice, creature and texts against
// ZulGurubRework.h and D2's VenoxisLogic.h; hard mode at least heroic; the pool growth and its cap (rule 26); the
// Acid Splash ramp (Poison Nova's floor, Wrath's ceiling); the Molt's 40%; rule 30's Serenity beat table (no Blessing
// window meets an Acid Splash bar in the first 15 minutes after the Molt).
#include "../src/ZulGurub/VenoxisHardModeLogic.h"
#include "../src/ZulGurub/VenoxisLogic.h"
#include "check.h"
#include <cmath>
#include <cstring>

using namespace ZulGurubRework;
using namespace ZgVenoxisHardMode;
namespace HM = ZgVenoxisHardMode;

namespace
{
    bool Near(float a, float b, float eps = 0.001f)
    {
        return std::fabs(a - b) <= eps;
    }
}

int main()
{
    // ---- slots, key, ids ----
    CHECK(kBossSlot == DATA_VENOXIS);
    CHECK(kKillSlot == HardModeKillSlot(DATA_VENOXIS));
    CHECK(IsHardModeKillSlot(kKillSlot));
    CHECK(HardModeBoss(kKillSlot) == DATA_VENOXIS);
    CHECK(std::strcmp(kKey, kHardModeKeys[kKillSlot - kHardModeSlotBase]) == 0);
    CHECK(kSpellSlice.first == 215570u && kSpellSlice.last == 215599u);
    CHECK(SPELL_MOLT == kSpellSlice.first);
    CHECK(SPELL_BLESSING_NOVA == kSpellSlice.first + kSpellCount - 1);
    CHECK(SPELL_BLESSING_NOVA <= kSpellSlice.last);
    CHECK(ZgVenoxis::kSpellSlice.last < kSpellSlice.first);         // D2's slice sits below
    CHECK(NPC_SPIRIT == 301415u);
    CHECK(NPC_SPIRIT >= kCreatureRange.first && NPC_SPIRIT <= kCreatureRange.last);
    CHECK(std::uint32_t(NPC_SPIRIT) > std::uint32_t(ZgVenoxis::NPC_GROUND));   // D2 takes the bottom of the range
    CHECK(kFirstText == ZgVenoxis::kLastText + 1);
    CHECK(kLastText == TEXT_BLESSING);
    // Tags in D2's block, not D2's own.
    for (std::uint32_t tag : { TAG_ACID_SPLASH, TAG_BLESSING, TAG_BLESSING_OUT })
    {
        CHECK(tag >= ZgVenoxis::kFirstTag && tag <= ZgVenoxis::kLastTag);
        for (std::uint32_t d2 : { ZgVenoxis::TAG_HOLY_NOVA, ZgVenoxis::TAG_POISON_CLOUD, ZgVenoxis::TAG_HOLY_FIRE,
            ZgVenoxis::TAG_CAUSTIC_FIRE, ZgVenoxis::TAG_CONSECRATED, ZgVenoxis::TAG_HOLY_NOVA_OUT,
            ZgVenoxis::TAG_TANK_SPOT, ZgVenoxis::TAG_COBRA_PEN })
            CHECK(tag != d2);
    }

    // ---- hard mode at least heroic ----
    CHECK(Tune::kHealthPerPlayer == 357000u);
    CHECK(Tune::kHealthPerPlayer >= ZgVenoxis::Tune::kHeroicHealthPerPlayer);
    CHECK(Tune::kHealthPerPlayer * 20u == 7140000u);
    CHECK(Tune::kBlessingPct >= ZgVenoxis::Tune::kHeroicNovaPct);
    CHECK(Tune::kBlessingRadiusYd >= ZgVenoxis::Tune::kNovaRadiusYd);
    CHECK(Tune::kCloudBaseRadiusYd == ZgVenoxis::Tune::kCloudRadiusYd);
    CHECK(Tune::kEnrageMs == 510000u);                                 // ruling 60: 8:30 (heroic 6:30)

    // ---- growth: 1 yd every 10 s, capped at 20 yd (rule 26) ----
    CHECK(Near(GrownRadius(6.f, 0), 6.f));
    CHECK(Near(GrownRadius(6.f, 9999), 6.f));
    CHECK(Near(GrownRadius(6.f, 10000), 7.f));
    CHECK(Near(GrownRadius(6.f, 60000), 12.f));                        // "a cloud left for a minute is 12 yd"
    CHECK(Near(GrownRadius(6.f, 139999), 19.f));
    CHECK(Near(GrownRadius(6.f, 140000), 20.f));
    CHECK(Near(GrownRadius(6.f, 3600000), Tune::kPoolMaxRadiusYd));    // the cap holds an hour later
    CHECK(Near(GrownRadius(25.f, 50000), 25.f));                       // wider than the cap: unchanged
    CHECK(MsToCap(6.f) == 140000u);
    CHECK(MsToCap(20.f) == 0u);
    // Monotonic and never above the cap.
    float last = 0.f;
    bool monotonic = true;
    for (std::uint32_t ms = 0; ms <= 600000; ms += 500)
    {
        float const r = GrownRadius(6.f, ms);
        if (r < last || r > Tune::kPoolMaxRadiusYd)
            monotonic = false;
        last = r;
    }
    CHECK(monotonic);
    CHECK(Near(DiscScale(kDiscQuadRadiusYd), 1.f));
    CHECK(Near(DiscScale(12.f), 2.5f));

    // ---- Acid Splash: Poison Nova 2 s sooner each, floor 2 s; Wrath +25% a stack, ceiling 20 ----
    std::uint32_t const heroicNova = ZgVenoxis::PoisonNovaEveryMs(true);
    CHECK(heroicNova == 10000u);
    CHECK(PoisonNovaEveryAfter(heroicNova, 0) == 10000u);
    CHECK(PoisonNovaEveryAfter(heroicNova, 1) == 8000u);
    CHECK(PoisonNovaEveryAfter(heroicNova, 3) == 4000u);
    CHECK(PoisonNovaEveryAfter(heroicNova, 4) == Tune::kPoisonNovaFloorMs);
    CHECK(PoisonNovaEveryAfter(heroicNova, 5) == Tune::kPoisonNovaFloorMs);
    CHECK(PoisonNovaEveryAfter(heroicNova, 4000000000u) == Tune::kPoisonNovaFloorMs);
    CHECK(PoisonNovaEveryAfter(1500, 3) == 1500u);                     // a base under the floor stays
    CHECK(WrathStacks(0) == 0u && WrathStacks(3) == 3u && WrathStacks(500) == Tune::kWrathMaxStacks);
    CHECK(Near(WrathPct(3), 75.f));
    // The ceilings lie past the hard enrage: the Molt never comes before the pull, so the 20th Splash (and the floor
    // at the 4th, 160 s) are judged against the whole 8:30.
    CHECK(SplashResolveAt(Tune::kWrathMaxStacks - 1) > Tune::kEnrageMs);

    // ---- the Molt: 40% of his full health, rounded down ----
    CHECK(ReturnHealth(7140000) == 2856000u);
    CHECK(ReturnHealth(1) == 0u);
    CHECK(ReturnHealth(4294967295u) == 1717986918u);

    // ---- rule 30: the Serenity beats ----
    CHECK(SplashResolveAt(0) == 40000u && SplashResolveAt(1) == 80000u);
    CHECK(BlessingLandAt(0) == 10000u && BlessingLandAt(1) == 30000u && BlessingLandAt(2) == 50000u);
    CHECK(BlessingLandAt(0) >= Tune::kBlessingMarkMs);                 // the first mark comes after the Molt's end
    CHECK(SplashResolveAt(0) >= Tune::kSplashCastMs);
    CHECK(MinBeatGapMs(900000) >= 5000u);                              // never closer than 5 s in 15 minutes
    // About 2 minutes of Serenity at 20 (the spec): three Splashes, six Blessings.
    std::uint32_t splashes = 0;
    std::uint32_t blessings = 0;
    for (std::uint32_t k = 0; SplashResolveAt(k) <= 120000; ++k)
        ++splashes;
    for (std::uint32_t k = 0; BlessingLandAt(k) <= 120000; ++k)
        ++blessings;
    CHECK(splashes == 3u);
    CHECK(blessings == 6u);

    // ---- the tank spot off the growing clouds (ORCH F item; D2's SetTankSpot hook) ----
    {
        namespace VX = ZgVenoxis;
        auto floor = [](float, float) { return true; };
        std::vector<HM::Disc> clouds;
        // No cloud near: the best disc stays clear.
        CHECK(!HM::CloudWithin(clouds, VX::kBestDisc.x, VX::kBestDisc.y, HM::Tune::kTankSpotMoveAtYd));
        // A 12 yd cloud grown over the best disc: the move fires, and the new spot clears every cloud by 9 yd,
        // inside the shelf (less its 6 yd edge), as near the old spot as the grid allows.
        clouds.push_back(HM::Disc{ VX::kBestDisc.x + 4.f, VX::kBestDisc.y, 12.f });
        clouds.push_back(HM::Disc{ VX::kBestDisc.x - 20.f, VX::kBestDisc.y + 5.f, 8.f });
        CHECK(HM::CloudWithin(clouds, VX::kBestDisc.x, VX::kBestDisc.y, HM::Tune::kTankSpotMoveAtYd));
        std::optional<HM::Disc> const spot = HM::ClearTankSpot(clouds, VX::kBestDisc.x, VX::kBestDisc.y,
            VX::kBestDisc.x, VX::kBestDisc.y, VX::kShelfRadiusYd, floor);
        CHECK(spot.has_value());
        if (spot)
        {
            CHECK(!HM::CloudWithin(clouds, spot->x, spot->y, HM::Tune::kTankSpotClearYd));
            float const fromCentre = std::hypot(spot->x - VX::kBestDisc.x, spot->y - VX::kBestDisc.y);
            CHECK(fromCentre <= VX::kShelfRadiusYd - HM::Tune::kTankSpotEdgeYd);
            CHECK(fromCentre <= 4.f + 12.f + HM::Tune::kTankSpotClearYd + HM::Tune::kTankSpotGridYd);
        }
        // Off the floor everywhere, or the shelf covered: nullopt (the spot stays).
        CHECK(!HM::ClearTankSpot(clouds, 0.f, 0.f, VX::kBestDisc.x, VX::kBestDisc.y, VX::kShelfRadiusYd,
            [](float, float) { return false; }));
        std::vector<HM::Disc> covered{ HM::Disc{ VX::kBestDisc.x, VX::kBestDisc.y, 40.f } };
        CHECK(!HM::ClearTankSpot(covered, 0.f, 0.f, VX::kBestDisc.x, VX::kBestDisc.y, VX::kShelfRadiusYd, floor));
        // The move margin is the park's own radius; the new spot keeps more (growth headroom).
        CHECK(HM::Tune::kTankSpotMoveAtYd == VX::kTankSpotRadiusYd);
        CHECK(HM::Tune::kTankSpotClearYd > HM::Tune::kTankSpotMoveAtYd);
    }

    return Report("zg_venoxis_hard_mode_test");
}
