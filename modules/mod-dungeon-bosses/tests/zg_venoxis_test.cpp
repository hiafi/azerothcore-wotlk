// Host tests for VenoxisLogic.h (Zul'Gurub D2, High Priest Venoxis): the ids against ZulGurubRework.h, the counts at
// 10 / 20 / 30 / 40, the Nova's heal by share, the cloud nudge (section 7 #23 B), the clouds a Holy Fire burns, the
// phase, and rule 30's beat table (no cloud marker or Holy Fire window meets a Holy Nova bar in the first 10 minutes).
#include "../src/ZulGurub/VenoxisLogic.h"
#include "check.h"
#include <cmath>
#include <cstring>
#include <optional>
#include <vector>

using namespace ZulGurubRework;
using namespace ZgVenoxis;

namespace
{
    bool Near(float a, float b, float eps = 0.001f)
    {
        return std::fabs(a - b) <= eps;
    }

    // The Nova bars of a priest phase that never ends (nominal cadence).
    bool MeetsNova(std::uint32_t at, std::uint32_t length)
    {
        for (std::uint32_t nova = Tune::kNovaFirstMs; nova < 700000; nova += Tune::kNovaEveryMs)
        {
            std::uint32_t const from = nova - Tune::kNovaMarginMs;
            std::uint32_t const to = nova + Tune::kNovaCastMs + Tune::kNovaMarginMs;
            if (!(at + length < from || at > to))
                return true;
        }
        return false;
    }

    // The AI's cadence: nominal += every; the real start slipped off the next Nova.
    std::vector<std::uint32_t> Starts(std::uint32_t first, std::uint32_t every, std::uint32_t length,
        std::uint32_t until)
    {
        std::vector<std::uint32_t> out;
        for (std::uint32_t nominal = first; nominal < until; nominal += every)
            out.push_back(SlipOffNova(nominal, length, NextNovaAt(nominal)));
        return out;
    }
}

int main()
{
    // ---- ids ----
    CHECK(kSlot == DATA_VENOXIS);
    CHECK(kEntry == 14507u);
    CHECK(std::strcmp(kKey, kBossKeys[kSlot]) == 0);
    CHECK(kWave == kSlotWave[kSlot]);
    CHECK(kSpellSlice.first == 215500u && kSpellSlice.last == 215569u);
    CHECK(kCreatureRange.first == 301410u && kCreatureRange.last == 301419u);
    CHECK(!kCreaturesFramework.Contains(kCreatureRange.first));
    CHECK(SPELL_VENOM == kSpellSlice.first);
    CHECK(SPELL_VENOM_BITE == kSpellSlice.first + kSpellCount - 1);
    CHECK(kSpellSlice.Contains(SPELL_VENOM_BITE));
    // D2H keeps its own slice; D2's never reaches it.
    CHECK(kSpellSlice.first + kSpellCount - 1 < kSpellsVenoxisHardMode.first);
    CHECK(NPC_COBRA == 301410u && NPC_SERPENT == 301411u && NPC_GROUND == 301412u);
    CHECK(kCreatureRange.Contains(NPC_GROUND));
    // D2H takes the top of the range (301415-301419).
    CHECK(kCreatureRange.first + kCreatureCount - 1 < 301415u);
    // Texts after the stock max (groups 1 and 2), D2H's after kLastText.
    CHECK(TEXT_PULL == 3 && kLastText == 8);
    // Tags inside the Venoxis block of ZulGurubDrillTags.h (230-249), distinct.
    std::uint32_t const tags[] = { TAG_HOLY_NOVA, TAG_POISON_CLOUD, TAG_HOLY_FIRE, TAG_CAUSTIC_FIRE, TAG_CONSECRATED,
        TAG_HOLY_NOVA_OUT, TAG_TANK_SPOT, TAG_COBRA_PEN };
    for (std::size_t i = 0; i < std::size(tags); ++i)
    {
        CHECK(tags[i] >= kFirstTag && tags[i] <= kLastTag);
        for (std::size_t j = i + 1; j < std::size(tags); ++j)
            CHECK(tags[i] != tags[j]);
    }
    CHECK(TAG_HOLY_NOVA == kFirstTag + 3 - 1 && TAG_POISON_CLOUD == kFirstTag + 4 - 1);
    CHECK(TAG_HOLY_FIRE == kFirstTag + 5 - 1 && TAG_CAUSTIC_FIRE == kFirstTag + 8 - 1);

    // ---- numbers (Build spec) ----
    CHECK(Tune::kHealthPerPlayer == 291000u && Tune::kHeroicHealthPerPlayer == 300000u);
    CHECK(Tune::kHealthPerPlayer * 20u == 5820000u);
    CHECK(Tune::kCobraHealth == 60000u && Tune::kSerpentHealth == 15000u);
    CHECK(Tune::kEnrageMs == 390000u);
    CHECK(Near(Tune::kSnakePct, 30.f));
    CHECK(Tune::kVenomDispelStacks == 2u);

    // ---- counts at 10 / 20 / 30 / 40 (rule 11) ----
    std::uint32_t const sizes[] = { 10, 20, 30, 40 };
    std::uint32_t const cobras[] = { 2, 4, 6, 8 };
    std::uint32_t const spits[] = { 4, 8, 12, 16 };
    std::uint32_t const causticHeroic[] = { 1, 2, 3, 4 };
    for (std::size_t i = 0; i < 4; ++i)
    {
        CHECK(CobraCount(sizes[i]) == cobras[i]);
        CHECK(SerpentCount(sizes[i]) == cobras[i]);
        CHECK(SpitTargets(sizes[i]) == spits[i]);
        CHECK(CausticTargets(sizes[i], true) == causticHeroic[i]);
        CHECK(CausticTargets(sizes[i], false) == 1u);
        CHECK(CobraCount(sizes[i]) <= kCobraSpotCount);
    }
    CHECK(PerK(0, 5) == 1u);
    CHECK(PerK(12, 5) == 2u && PerK(13, 5) == 3u);

    // ---- Venom per hit ----
    CHECK(SpitVenom(Phase::Priest) == 3u);
    CHECK(SpitVenom(Phase::Snake) == 1u);

    // ---- VX3 the heal by share: everyone in is 5% (H 15%), a quarter of the raid 1.25% (H 3.75%) ----
    CHECK(Near(NovaHealPct(false, 20, 20), 5.f));
    CHECK(Near(NovaHealPct(false, 5, 20), 1.25f));
    CHECK(Near(NovaHealPct(true, 5, 20), 3.75f));
    CHECK(Near(NovaHealPct(true, 40, 40), 15.f));
    CHECK(Near(NovaHealPct(false, 10, 40), NovaHealPct(false, 5, 20)));     // the same at every size
    CHECK(Near(NovaHealPct(false, 25, 20), 5.f));                           // capped at everyone
    CHECK(NovaHealPct(false, 0, 20) == 0.f);
    CHECK(NovaHealPct(false, 5, 0) == 0.f);
    CHECK(HealPoints(5820000, 1.25f) == 72750u);
    CHECK(HealPoints(100, 0.f) == 0u);
    CHECK(HealPoints(4294967295u, 100.f) == 4294967295u);
    CHECK(Near(NovaPct(false), 25.f) && Near(NovaPct(true), 40.f));
    CHECK(RenewTick(5820000) == 34920u);                                    // 3% over 5 ticks

    // ---- VX6 the phase ----
    CHECK(PhaseAt(100.f, Phase::Priest) == Phase::Priest);
    CHECK(PhaseAt(30.1f, Phase::Priest) == Phase::Priest);
    CHECK(PhaseAt(30.f, Phase::Priest) == Phase::Snake);
    CHECK(PhaseAt(80.f, Phase::Snake) == Phase::Snake);                     // never goes back (a heal)

    // ---- cadences by difficulty ----
    CHECK(CloudEveryMs(false) == 15000u && CloudEveryMs(true) == 10000u);
    CHECK(PoisonNovaEveryMs(false) == 15000u && PoisonNovaEveryMs(true) == 10000u);

    // ---- VX4 the nudge (section 7 #23 B) ----
    auto anyFloor = [](float, float) { return true; };
    std::vector<CloudCircle> none;
    Spot const clear = NudgeCloud(Spot{ 0.f, 0.f }, 6.f, none, anyFloor);
    CHECK(Near(clear.x, 0.f) && Near(clear.y, 0.f));                        // nothing down: it stays
    std::vector<CloudCircle> one{ { 0.f, 0.f, 6.f } };
    Spot const moved = NudgeCloud(Spot{ 0.f, 0.f }, 6.f, one, anyFloor);
    float const d = std::hypot(moved.x, moved.y);
    CHECK(d <= Tune::kCloudNudgeMaxYd + 0.01f);                             // at most 6 yd
    CHECK(OverlapDepth(moved.x, moved.y, 6.f, one) < OverlapDepth(0.f, 0.f, 6.f, one));
    // Touching from 6 yd away: the nearest clear spot on a ring is 6 more yards out (12 apart).
    std::vector<CloudCircle> side{ { 6.f, 0.f, 6.f } };
    Spot const pushed = NudgeCloud(Spot{ 0.f, 0.f }, 6.f, side, anyFloor);
    CHECK(OverlapDepth(pushed.x, pushed.y, 6.f, side) <= 0.f);
    CHECK(std::hypot(pushed.x, pushed.y) <= 6.01f);
    // The floor keeps it: with no floor anywhere but the spot itself, it stays on the spot.
    auto noFloor = [](float, float) { return false; };
    Spot const kept = NudgeCloud(Spot{ 0.f, 0.f }, 6.f, one, noFloor);
    CHECK(Near(kept.x, 0.f) && Near(kept.y, 0.f));
    // Laid on random players' spots, each nudged: the overlap the clouds pay is far below the raw spots' (9 spots 4 yd
    // apart in a 30 by 30 yd box), and no cloud moves more than 6 yd.
    std::vector<CloudCircle> laid;
    std::vector<CloudCircle> raw;
    float nudgedOverlap = 0.f;
    float rawOverlap = 0.f;
    auto box = [](float x, float y) { return x >= -6.f && x <= 24.f && y >= -6.f && y <= 24.f; };
    for (int i = 0; i < 9; ++i)
    {
        Spot const s{ float(i % 3) * 4.f, float(i / 3) * 4.f };
        Spot const n = NudgeCloud(s, 6.f, laid, box);
        CHECK(std::hypot(n.x - s.x, n.y - s.y) <= Tune::kCloudNudgeMaxYd + 0.01f);
        CHECK(box(n.x, n.y));
        nudgedOverlap += OverlapDepth(n.x, n.y, 6.f, laid);
        rawOverlap += OverlapDepth(s.x, s.y, 6.f, raw);
        laid.push_back({ n.x, n.y, 6.f });
        raw.push_back({ s.x, s.y, 6.f });
    }
    CHECK(nudgedOverlap < rawOverlap / 2.f);

    // ---- VX5 the clouds a fire touches (8 + 6 yd) ----
    std::vector<CloudCircle> clouds{ { 0.f, 0.f, 6.f }, { 13.9f, 0.f, 6.f }, { 14.1f, 0.f, 6.f }, { 0.f, -20.f, 6.f } };
    std::vector<std::size_t> const burned = CloudsTouched(0.f, 0.f, 8.f, clouds);
    CHECK(burned.size() == 2 && burned[0] == 0 && burned[1] == 1);
    CHECK(CloudsTouched(100.f, 100.f, 8.f, clouds).empty());
    // A fire between two clouds placed side by side takes both (SPEC "two or three to a fire").
    std::vector<CloudCircle> pair{ { -6.f, 0.f, 6.f }, { 6.f, 0.f, 6.f } };
    CHECK(CloudsTouched(0.f, 0.f, 8.f, pair).size() == 2);

    // ---- rule 30: the beats meet the Nova's bar? ----
    CHECK(NextNovaAt(0) == Tune::kNovaFirstMs);
    CHECK(NextNovaAt(Tune::kNovaFirstMs + Tune::kNovaCastMs + Tune::kNovaMarginMs) == Tune::kNovaFirstMs);
    CHECK(NextNovaAt(Tune::kNovaFirstMs + Tune::kNovaCastMs + Tune::kNovaMarginMs + 1)
        == Tune::kNovaFirstMs + Tune::kNovaEveryMs);
    CHECK(SlipOffNova(10000, 2000, std::nullopt) == 10000u);
    CHECK(SlipOffNova(10000, 2000, 25000u) == 10000u);
    CHECK(SlipOffNova(23000, 2000, 25000u) == 25000u + Tune::kNovaCastMs + Tune::kNovaMarginMs + 1);
    CHECK(SlipOffNova(29001, 2000, 25000u) == 29001u);
    // Every cloud marker (2 s; 15 s normal, 10 s heroic) and every Holy Fire window (6.5 s, 20 s) clears every Nova bar
    // for ten minutes of a priest phase that never ends.
    for (bool heroic : { false, true })
        for (std::uint32_t at : Starts(Tune::kCloudFirstMs, CloudEveryMs(heroic), Tune::kCloudMarkerMs, 600000))
            CHECK(!MeetsNova(at, Tune::kCloudMarkerMs));
    std::uint32_t slipped = 0;
    for (std::uint32_t at : Starts(Tune::kFireFirstMs, Tune::kFireEveryMs, FireWindowMs(), 600000))
    {
        CHECK(!MeetsNova(at, FireWindowMs()));
        slipped += (at - Tune::kFireFirstMs) % Tune::kFireEveryMs != 0 ? 1 : 0;
    }
    CHECK(slipped > 0);                                                     // the table needs the slip (report)
    CHECK(FireWindowMs() == 6500u);

    // ---- the room ----
    CHECK(kShelfZMin < kShelfFloorZ && kShelfFloorZ < kShelfZMax);
    float const penDist = std::hypot(kCobraPen.x - kBestDisc.x, kCobraPen.y - kBestDisc.y);
    CHECK(penDist > Tune::kNovaRadiusYd + kPenRadiusYd);                    // the pen is out of the Nova
    CHECK(penDist + kPenRadiusYd < kShelfRadiusYd);
    for (auto const& s : kCobraSpots)
        CHECK(std::hypot(s.x - kBestDisc.x, s.y - kBestDisc.y) < kShelfRadiusYd);

    // BR-VJ ruling 1: the nobody-inside leash counts the room below the shelf out to its entrance. The 7 survivors
    // of run tr-20261206-122154-2 (evaded at 1.1% with "nobody-inside") stood below the shelf: inside now.
    {
        DungeonKit::Arena const shelf = DungeonKit::Arena(DungeonKit::ArenaRegion::Circle(
            DungeonKit::Vec2{ kBestDisc.x, kBestDisc.y }, kShelfRadiusYd, kShelfZMin, kShelfZMax));
        DungeonKit::Arena const room = LeashRoomArena();
        struct P
        {
            float x, y, z;
        };
        P const below[] = {
            { -12017.6f, -1685.5f, 34.8f },     // Demdurgus (the tank)
            { -12002.7f, -1695.0f, 32.3f },     // Silrynn
            { -12016.1f, -1686.3f, 33.5f },     // Klitko
            { -12015.6f, -1685.8f, 32.3f },     // Ilianne
            { -12010.2f, -1690.5f, 32.3f },     // Meriela
            { -12001.8f, -1709.0f, 32.3f },     // Meriela's earlier safe spot
            { -12013.7f, -1689.2f, 34.2f },     // the tank's fallback before the collapse
            { -11986.5f, -1636.6f, 34.7f },     // a healer's safe spot on the ridge, by the entrance
            { -11983.8f, -1650.1f, 34.0f },
            { -11988.5f, -1672.5f, 32.4f },     // the route across the approach floor
            { -11976.5f, -1659.5f, 33.3f },
            { -11966.5f, -1643.5f, 36.5f },     // the route's last step inside the entrance
        };
        for (P const& p : below)
        {
            CHECK(!shelf.Contains(DungeonKit::Vec2{ p.x, p.y }, p.z));    // off the shelf: the old evade
            CHECK(room.Contains(DungeonKit::Vec2{ p.x, p.y }, p.z));
        }
        // The shelf itself still counts.
        CHECK(room.Contains(DungeonKit::Vec2{ kBestDisc.x, kBestDisc.y }, kShelfFloorZ));
        CHECK(room.Contains(DungeonKit::Vec2{ -12022.5f, -1702.5f }, 39.75f));
        // Out of the room: the route's crest at the entrance and the path beyond it, the basin west of the ridge,
        // the hill west of the floor's wall, the high ground south of the shelf, and under the floor.
        P const outside[] = {
            { -11956.5f, -1632.5f, 38.9f },     // the route's crest (the entrance)
            { -11949.5f, -1615.5f, 40.2f },
            { -11948.5f, -1604.5f, 37.7f },     // the route out, inside the band's z
            { -11946.5f, -1593.5f, 37.6f },
            { -11980.0f, -1610.0f, 30.5f },     // the basin west of the ridge
            { -12010.0f, -1640.0f, 36.5f },     // the hill west of the floor's wall
            { -12055.0f, -1680.0f, 44.5f },     // south of the shelf, above it
            { -12017.6f, -1685.5f, 25.0f },     // under the room's floor band
        };
        for (P const& p : outside)
            CHECK(!room.Contains(DungeonKit::Vec2{ p.x, p.y }, p.z));
        // The polygon's band tops out under the shelf's floor.
        CHECK(kRoomZMax < kShelfFloorZ && kRoomZMin < kShelfZMin);
    }

    // R-PRI-A m4: grown holy ground scales its look to its radius; the 6 and 8 yd rungs stay at scale 1.
    CHECK(ConsecratedLookScale(6.f) == 1.f && ConsecratedLookScale(8.f) == 1.f);
    CHECK(ConsecratedLookScale(16.f) == 2.f && ConsecratedLookScale(20.f) == 2.5f);
    CHECK(Tune::kConsecratedLook8AtYd < Tune::kConsecratedLook8Yd);

    return Report("zg_venoxis_test");
}
