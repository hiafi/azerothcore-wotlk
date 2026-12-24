// Host tests for SulfuronLogic.h (D7, Sulfuron Harbinger): the ids, the clocks over ten minutes, the spear order, the
// percents, whom a pulled spear flies at, the spears lodged in flamewakers, the bots' spots, and the numbers the
// report quotes (standing spears, registry budget, the damage each wall needs). Prints the report's rows.
#include "../src/MoltenCore/BrandsLogic.h"
#include "../src/MoltenCore/SulfuronLogic.h"
#include "DungeonKitRaidCount.h"
#include "check.h"
#include <cmath>
#include <cstdio>
#include <string>

using namespace McSulfuron;

namespace
{
    bool Near(float a, float b)
    {
        return std::fabs(a - b) < 0.01f;
    }

    void TestSlotAndIds()
    {
        CHECK(kSlot == SLOT_SULFURON);
        CHECK(kBossEntries[kSlot] == NPC_SULFURON_HARBINGER);
        CHECK(SlotOfKey(kBossKeys[kSlot]) == kSlot);
        CHECK(kSpellFirst == kSpellsSulfuron.first && kSpellLast <= kSpellsSulfuron.last);
        CHECK(SPELL_SPEAR_HIT == kSpellFirst && SPELL_VOICE_BOUND == kSpellLast);
        for (std::uint32_t npc : { NPC_STANDARD_FIRE, NPC_STANDARD_SHADOW, NPC_STANDARD_FORCE, NPC_FORCE_GROUND })
            CHECK(npc >= kCreaturesSulfuron.first && npc <= kCreaturesSulfuron.last);
        for (std::uint32_t tag : { TAG_SPEAR, TAG_BURN, TAG_PULL, TAG_SHOUT, TAG_HAND, TAG_IMPALE, TAG_HIS_SPOT,
            TAG_PACK_SPOT })
            CHECK(tag >= kDrillTagsSulfuron.first && tag <= kDrillTagsSulfuron.last);
        CHECK(kHealthPerPlayer[kSlot].normal == 180000 && kHealthPerPlayer[kSlot].heroic == 310000);
        CHECK(Tune::kPriestHealthHeroic >= Tune::kPriestHealth);
    }

    void TestClocks()
    {
        CHECK(After(0, 8000, 10000) == 8000);
        CHECK(After(8000, 8000, 10000) == 18000);
        CHECK(After(17999, 8000, 10000) == 18000);
        CHECK(SpearAfter(0) == 5000);
        CHECK(SpearAfter(5000) == 20000);
        CHECK(SpearAfter(335000) == 350000);
        CHECK(SpearAfter(350000) == 360000);        // the wall, not 6:05
        CHECK(SpearAfter(360000) == 365000);
        CHECK(SpearAfter(365100) == 370000);
        // The file's minute: spears :05 :20 :35 :50, Hand :12 :42, Shout /10 from :08, Pain :10 :25 :40 :55. No two
        // beats on one second before the wall.
        std::vector<std::uint32_t> beats;
        for (std::uint32_t t = 0; (t = SpearAfter(t)) < Tune::kWallMs;)
            beats.push_back(t);
        CHECK(beats.size() == 24);                  // at 20 players: 24 spears before 6:00
        for (std::uint32_t t = 0; (t = After(t, Tune::kHandFirstMs, Tune::kHandEveryMs)) < Tune::kWallMs;)
            beats.push_back(t);
        for (std::uint32_t t = 0; (t = After(t, Tune::kShoutFirstMs, Tune::kShoutEveryMs)) < Tune::kWallMs;)
            beats.push_back(t);
        for (std::uint32_t t = 0; (t = After(t, Tune::kPainFirstMs, Tune::kPainEveryMs)) < Tune::kWallMs;)
            beats.push_back(t);
        std::sort(beats.begin(), beats.end());
        CHECK(std::adjacent_find(beats.begin(), beats.end()) == beats.end());
        // The brands wait out the Hand, and nothing else.
        for (std::uint32_t t = 0; (t = After(t, Tune::kHandFirstMs, Tune::kHandEveryMs)) < Tune::kWallMs;)
        {
            CHECK(MoltenCoreKit::InWindows(MoltenCoreKit::kBusySulfuron, t));
            CHECK(MoltenCoreKit::InWindows(MoltenCoreKit::kBusySulfuron, t + Tune::kHandCastMs - 1));
            CHECK(!MoltenCoreKit::InWindows(MoltenCoreKit::kBusySulfuron, t + Tune::kHandCastMs));
        }
        // The Shout's bar is over before the next Hand begins.
        CHECK(Tune::kShoutFirstMs + Tune::kShoutCastMs <= Tune::kHandFirstMs);
    }

    void TestOrder()
    {
        for (std::uint32_t n = 0; n < 8; ++n)
            CHECK(KindOf(n, false) == Kind::Fire);
        CHECK(KindOf(0, true) == Kind::Fire && KindOf(1, true) == Kind::Shadow);
        CHECK(KindOf(2, true) == Kind::Fire && KindOf(3, true) == Kind::Force);
        CHECK(KindOf(4, true) == Kind::Fire && KindOf(5, true) == Kind::Shadow);
        CHECK(StandardOf(Kind::Fire) == NPC_STANDARD_FIRE && StandardOf(Kind::Shadow) == NPC_STANDARD_SHADOW);
        CHECK(StandardOf(Kind::Force) == NPC_STANDARD_FORCE);
        CHECK(std::string(NameOf(Kind::Force)) == "force");
    }

    void TestPercents()
    {
        CHECK(Near(Inspired(40.f, false), 40.f));
        CHECK(Near(Inspired(40.f, true), 50.f));
        CHECK(Near(ShoutPct(0, false), 5.f));
        CHECK(Near(ShoutPct(12, false), 29.f));     // the design's own figure for a floor nobody cleans
        CHECK(Near(ShoutPct(4, true), 6.5f));
        CHECK(Near(ShoutPerStandard(true, 10), 2.f) && Near(ShoutPerStandard(true, 20), 2.f));
        CHECK(Near(ShoutPerStandard(true, 40), 1.f) && Near(ShoutPerStandard(false, 40), 2.f));
        CHECK(Near(ShoutPct(19, false, ShoutPerStandard(true, 40)), 24.f));
        CHECK(Near(ImpalePct(false), 60.f) && Near(ImpalePct(true), 120.f));
        CHECK(Near(PierceLossPct(false), 10.f) && Near(PierceLossPct(true), 5.f));
        // One tank cannot take two thrusts in a row; two tanks trading never carry the last one into the next.
        CHECK(Tune::kImpaleEveryMs < Tune::kImpaledMs && 2 * Tune::kImpaleEveryMs > Tune::kImpaledMs);
        CHECK(Tune::kImpaleCastMs >= 3000);         // 60%: section 7 #20 A
        // The burn's ring gives the 2 yd past the spear's circle time to clear.
        CHECK(Tune::kStandardYd > Tune::kSpearYd && Tune::kBurnWarnMs >= 1000);
    }

    std::vector<Body> Pack()
    {
        // Three priests in kill order, then him.
        std::vector<Body> pack(4);
        for (std::size_t i = 0; i < pack.size(); ++i)
            pack[i].id = i + 1;
        pack[0].yd = 20.f;
        pack[1].yd = 8.f;
        pack[2].yd = 12.f;
        pack[3].yd = 3.f;
        pack[3].him = true;
        return pack;
    }

    void TestPicks()
    {
        std::vector<Body> pack = Pack();
        // A player's own target wins, whatever the kind; with none, the nearest priest, never him while one lives.
        CHECK(PickFor(pack, Kind::Fire, 3, false) == 3);
        CHECK(PickFor(pack, Kind::Shadow, 4, false) == 4);
        CHECK(PickFor(pack, Kind::Fire, 0, false) == 2);
        CHECK(PickFor(pack, Kind::Fire, 99, false) == 2);           // a target that is none of them
        // A bot: Fire at the kill target, whatever it has selected.
        CHECK(PickFor(pack, Kind::Fire, 4, true) == 1);
        // Shadow: whoever is mending, else one of the others, the kill target last, then him.
        CHECK(PickFor(pack, Kind::Shadow, 0, true) == 2);
        pack[2].mending = true;
        CHECK(PickFor(pack, Kind::Shadow, 0, true) == 3);
        pack[1].shadowed = pack[2].shadowed = true;
        CHECK(PickFor(pack, Kind::Shadow, 0, true) == 1);
        pack[0].shadowed = true;
        CHECK(PickFor(pack, Kind::Shadow, 0, true) == 4);
        pack[3].shadowed = true;
        CHECK(PickFor(pack, Kind::Shadow, 0, true) == 1);           // adds nothing anywhere: the kill target
        // Force: whoever a tank left in a standard, else one without.
        CHECK(PickFor(pack, Kind::Force, 0, true) == 1);
        pack[3].nearStandard = true;
        CHECK(PickFor(pack, Kind::Force, 0, true) == 4);
        pack[3].forced = true;
        CHECK(PickFor(pack, Kind::Force, 0, true) == 1);
        // Him alone; nobody.
        std::vector<Body> const him{ pack[3] };
        CHECK(PickFor(him, Kind::Fire, 0, false) == 4 && PickFor(him, Kind::Fire, 0, true) == 4);
        CHECK(PickFor({}, Kind::Fire, 0, true) == 0 && PickFor({}, Kind::Force, 5, false) == 0);
    }

    void TestLodge()
    {
        Lodge lodge;
        CHECK(lodge.SoonestMs() == 0 && lodge.Update(1000).empty());
        lodge.Add(1, Kind::Fire);
        CHECK(lodge.Update(4000).empty());
        lodge.Add(1, Kind::Fire);
        lodge.Add(1, Kind::Shadow);
        lodge.Add(2, Kind::Force);
        CHECK(lodge.Count(1, Kind::Fire) == 2 && lodge.Count(1, Kind::Shadow) == 1 && lodge.Count(2, Kind::Fire) == 0);
        CHECK(lodge.SoonestMs() == 6000);
        std::vector<Lodge::Spear> out = lodge.Update(6000);
        CHECK(out.size() == 1 && out[0].target == 1 && out[0].kind == Kind::Fire);
        CHECK(lodge.Count(1, Kind::Fire) == 1 && lodge.Size() == 3);
        lodge.Loosen(1);                            // it died: its spears fall now, the other's stays
        out = lodge.Update(1);
        CHECK(out.size() == 2 && lodge.Size() == 1 && lodge.Count(2, Kind::Force) == 1);
        lodge.Clear();
        CHECK(lodge.Size() == 0);
    }

    void TestSpots()
    {
        Arena const room = ArenaFor(kSlot);
        // Both spots with their circle in the room, and the pack out of the Hand wherever each circle is held.
        auto const inside = [&room](Point3 const& p, float yd)
        {
            for (int i = 0; i < 24; ++i)
            {
                float const a = 6.2831853f * float(i) / 24.f;
                if (!room.Contains({ p.x + std::cos(a) * yd, p.y + std::sin(a) * yd }, p.z))
                    return false;
            }
            return true;
        };
        CHECK(inside(kHisSpot, Tune::kStandardYd));
        CHECK(inside(kPackSpot, Tune::kStandardYd));
        float const apart = std::hypot(kHisSpot.x - kPackSpot.x, kHisSpot.y - kPackSpot.y);
        CHECK(apart - Tune::kHisSpotYd - Tune::kPackSpotYd > Tune::kHandYd);
        CHECK(apart < 36.5f);                       // one healer reaches both tanks

        // A standard on a spot moves it clear; the pack stays out of the Hand and in a healer's reach.
        Vec2 const his = kHisSpot.XY();
        Vec2 const pack = kPackSpot.XY();
        auto const gap = [](Vec2 a, Vec2 b) { return std::hypot(a.x - b.x, a.y - b.y); };
        CHECK(gap(*PickSpot(room, his, kHisSpot.z, {}), his) < 0.01f);
        CHECK(gap(*PickSpot(room, pack, kPackSpot.z, {}, his), pack) < 0.01f);
        std::vector<Vec2> standards{ his, pack };
        std::optional<Vec2> const h = PickSpot(room, his, kHisSpot.z, standards);
        CHECK(h.has_value());
        std::optional<Vec2> const p = h ? PickSpot(room, pack, kPackSpot.z, standards, *h) : h;
        CHECK(p.has_value());
        if (h && p)
        {
            for (Vec2 const& s : standards)
                CHECK(gap(*h, s) >= Tune::kStandardYd && gap(*p, s) >= Tune::kStandardYd);
            CHECK(gap(*h, *p) >= kApartMinYd && gap(*h, *p) <= kApartMaxYd);
        }
        // Nobody pulls: standards on a 12 yd grid fill the floor, and there is no spot left.
        standards.clear();
        for (float x = 560.f; x <= 650.f; x += 12.f)
            for (float y = -1210.f; y <= -1130.f; y += 12.f)
                standards.push_back({ x, y });
        CHECK(!PickSpot(room, his, kHisSpot.z, standards));
    }

    void TestBudget()
    {
        // Heroic keeps every spear: how many are in play, and what the registry holds then.
        for (std::uint32_t players : { 10u, 20u, 40u })
        {
            std::uint32_t const volley = DungeonKit::RaidCount::Targets(players, Tune::kSpearPerPlayers);
            std::uint32_t const priestsDown = volley * 9;       // 2:15
            std::uint32_t const kill = volley * 19;             // 4:45
            std::uint32_t const peak = PeakMechanics(volley, Tune::kSpearsCeiling, 19);
            std::printf("  players %u: volley %u, heroic spears at 2:15 %u, at 4:45 %u, registry peak %u of 256\n",
                players, volley, priestsDown, kill, peak);
            CHECK(kill < Tune::kSpearsCeiling);
            CHECK(peak < 256);
        }
        CHECK(Tune::kPiercedCeiling > 38 / 2 + 1);              // more than every Fire spear at 40 in one body
        // Health per player, all five: what a 7:20 kill and the design's kill need a second at 20 and 40.
        for (bool heroic : { false, true })
        {
            double const perPlayer = heroic ? 310000. + 4 * 75000. : 180000. + 4 * 65000.;
            for (double players : { 20., 40. })
            {
                double const total = perPlayer * players;
                double const design = heroic ? 285. : 270.;
                std::printf("  %s %2.0f players: %.1fM, design kill %.0f s = %.1fk/s, at 28k x%.0f: %.0f s, 20.5k: "
                    "%.0f s, 12.5k: %.0f s\n", heroic ? "heroic" : "normal", players, total / 1e6, design,
                    total / design / 1000., players / 20., total / (28000. * players / 20.),
                    total / (20500. * players / 20.), total / (12500. * players / 20.));
            }
        }
    }
}

int main()
{
    TestSlotAndIds();
    TestClocks();
    TestOrder();
    TestPercents();
    TestPicks();
    TestLodge();
    TestSpots();
    TestBudget();
    return Report("mcore_sulfuron_test");
}
