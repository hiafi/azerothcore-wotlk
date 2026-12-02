// Host tests for GrimlokLogic.h (Uldaman D7, Grimlok (4854) and his basilisk (301244)): the slice, the tags, the field
// pick (never the same twice in a row; heroic: helpful only at his feet), the field disc (RB-36), the Jade Spines
// clock, the arcs between every pair of living totems (heroic, ruling 36) over a simulated pull, the Chain Bolt jumps,
// the bar order and the beat clocks (rule 11) on a simulated pull, the throw's lob delay, the warning floors.
#include "../src/Uldaman/GrimlokLogic.h"
#include "check.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <set>
#include <vector>

using namespace UldamanGrimlok;

namespace
{
    bool Near(float a, float b, float eps = 0.01f)
    {
        return std::fabs(a - b) <= eps;
    }

    void TestSlice()
    {
        CHECK(kSpellSlice.first == 214990 && kSpellSlice.last == 215029);
        CHECK(SPELL_PLANT_STONESKIN == 214990);
        CHECK(SPELL_MAGMA_LOOK_SMALL == 214990 + kSpellCount - 1);
        CHECK(kSpellCount <= kSpellSlice.Size());
        CHECK(kSpellSlice.Contains(SPELL_BLOODLUST) && kSpellSlice.Contains(SPELL_ARC_LOOK));
        // the creatures: the header's four totems and the basilisk, the look stalker inside the build's block
        CHECK(kTotemEntries[IndexOf(TotemField::Stoneskin)] == 301240);
        CHECK(kTotemEntries[IndexOf(TotemField::Magma)] == 301243);
        CHECK(UldamanRework::NPC_GRIMLOKS_BASILISK == 301244);
        CHECK(NPC_TOTEM_FIELD_LOOK >= 301205 && NPC_TOTEM_FIELD_LOOK <= 301299);
        CHECK(NPC_TOTEM_FIELD_LOOK != UldamanRework::NPC_GRIMLOKS_BASILISK);
        CHECK(kBasiliskSpawnId == 27529);
        for (std::size_t i = 0; i < kFieldCount; ++i)
        {
            TotemField const f = static_cast<TotemField>(i);
            CHECK(FieldOfEntry(kTotemEntries[i]) == f);
            CHECK(kSpellSlice.Contains(kPlantSpells[i]));
            CHECK((kFieldAuras[i] != 0) == IsHelpful(f));
            CHECK(kFieldEmotes[i] == EMOTE_STONESKIN + i);
        }
        CHECK(!FieldOfEntry(UldamanRework::NPC_GRIMLOKS_BASILISK));
        // the tags sit in the drill's Grimlok block 90-99, one name each
        std::set<std::uint32_t> tags;
        std::set<std::string> names;
        for (DrillTag const& d : kDrillTags)
        {
            CHECK(d.tag >= 90 && d.tag <= 99 && d.drillName != nullptr);
            tags.insert(d.tag);
            names.insert(d.drillName);
        }
        CHECK(tags.size() == kDrillTags.size() && names.size() == kDrillTags.size());
        // texts: lines 0 and 1 are the stock ones, the rest SP's 2-9
        CHECK(SAY_AGGRO == 0 && SAY_KILL == 1 && EMOTE_STONESKIN == 2 && EMOTE_MAGMA == 5 && SAY_SPIKES == 6);
        CHECK(SAY_BLOODLUST == 7 && EMOTE_MAGMA_THROW == 8 && SAY_DEATH == 9);
    }

    void TestTune()
    {
        // SP Build spec 2067 and the heroic section
        CHECK(Tune::kPlantFirstMs == 6000 && Tune::kPlantEveryMs(false) == 20000 && Tune::kPlantEveryMs(true) == 18000);
        CHECK(Tune::kPlantCastMs == 1500 && Near(Tune::kFieldYd, 8.f) && Near(Tune::kThrownMagmaYd, 6.f));
        CHECK(Tune::kHeroicTotemLifeMs == 36000);
        CHECK(Tune::kTotemHealthNormal == 2000 && Tune::kTotemHealthHeroic == 10000);
        CHECK(Near(Tune::kStoneskinTakenPct, -50.f) && Near(Tune::kWindfuryHastePct, 30.f));
        CHECK(Near(Tune::kHealingPctPerSec, 1.f) && Tune::kHealingTickMs == 1000);
        CHECK(Near(Tune::kMagmaPct(false), 8.f) && Near(Tune::kMagmaPct(true), 12.f));
        CHECK(Tune::kSpineEveryMs == 3000 && Tune::kSpineMax(false) == 5 && Tune::kSpineMax(true) == 8);
        CHECK(Near(Tune::kSpineDamagePct, 10.f));
        CHECK(Tune::kChainFirstMs == 4000 && Tune::kChainEveryMs(false) == 8000 && Tune::kChainEveryMs(true) == 6000);
        CHECK(Tune::kChainCastMs == 2500 && Near(Tune::kChainJumpYd, 10.f) && Tune::kChainJumps == 2);
        CHECK(Near(Tune::kChainPct(false), 15.f) && Near(Tune::kChainPct(true), 25.f));
        CHECK(Tune::kSpikesFirstMs == 8000 && Tune::kSpikesEveryMs(false) == 12000);
        CHECK(Tune::kSpikesEveryMs(true) == 9000 && Tune::kSpikesCastMs == 2000);
        CHECK(Tune::kSpikesCount(false) == 2 && Tune::kSpikesCount(true) == 3 && Near(Tune::kSpikesYd, 5.f));
        CHECK(Near(Tune::kSpikesPct(false), 30.f) && Near(Tune::kSpikesPct(true), 45.f));
        CHECK(Near(Tune::kBloodlustAtPct, 40.f) && Tune::kBloodlustMs == 30000 && Near(Tune::kBloodlustHastePct, 30.f));
        CHECK(Tune::kMagmaFlightMs == 2000 && Near(Tune::kMagmaLandingPct, 45.f));
        CHECK(Near(Tune::kArcWidthYd, 2.f) && Near(Tune::kArcPct, 15.f) && Tune::kArcTickMs == 1000);
        // the warning floor (rule 24) on every bar, the throw and every lasting zone's first tick
        for (std::uint32_t ms : { Tune::kPlantCastMs, Tune::kChainCastMs, Tune::kSpikesCastMs, Tune::kMagmaFlightMs,
            Tune::kFieldWarnMs, Tune::kArcWarnMs })
            CHECK(ms >= UldamanRework::kWarningFloorMs);
        // V: the earth disc at disc_scale(8)
        CHECK(Near(Tune::kFieldDiscScale, 8.f / 4.8f, 0.001f));
        // rule 44: the ceiling is a safety net above the heroic timeline's natural count
        CHECK(Tune::kTotemCeiling >= 8);
    }

    void TestPick()
    {
        // Normal: every field reachable, never the same twice in a row.
        std::set<std::size_t> seen;
        std::optional<TotemField> last;
        for (std::uint32_t roll = 0; roll < 4000; ++roll)
        {
            TotemField const f = PickField(false, last, roll * 2654435761u >> 7);
            CHECK(!last || *last != f);
            seen.insert(IndexOf(f));
            last = f;
        }
        CHECK(seen.size() == kFieldCount);
        // Heroic: the totem at his feet is a helpful one (Magma is thrown), never the same twice in a row.
        seen.clear();
        last.reset();
        for (std::uint32_t roll = 0; roll < 4000; ++roll)
        {
            TotemField const f = PickField(true, last, roll * 2246822519u >> 5);
            CHECK(IsHelpful(f));
            CHECK(!last || *last != f);
            seen.insert(IndexOf(f));
            last = f;
        }
        CHECK(seen.size() == 3);
        // every roll from every last field lands somewhere legal (no empty pool)
        for (std::size_t l = 0; l < kFieldCount; ++l)
            for (std::uint32_t roll = 0; roll < 12; ++roll)
            {
                CHECK(PickField(false, static_cast<TotemField>(l), roll) != static_cast<TotemField>(l));
                CHECK(IsHelpful(PickField(true, static_cast<TotemField>(l), roll)));
            }
        CHECK(TotemsPerPlant(false) == 1 && TotemsPerPlant(true) == 2);
        CHECK(Near(FieldRadius(false), 8.f) && Near(FieldRadius(true), 6.f));
        CHECK(!FeedsSpines(TotemField::Magma) && FeedsSpines(TotemField::Windfury));
    }

    void TestField()
    {
        Vec2 const c{ UldamanRework::kGrimlokSpawn.x, UldamanRework::kGrimlokSpawn.y };
        float const z = UldamanRework::kGrimlokSpawn.z;
        CHECK(InField(c, z, 8.f, DungeonKit::Advance(c, 1.f, 7.9f), z));
        CHECK(!InField(c, z, 8.f, DungeonKit::Advance(c, 1.f, 8.1f), z));
        CHECK(InField(c, z, 8.f, c, z + 5.9f));
        CHECK(!InField(c, z, 8.f, c, z + 6.1f));
        // a field at his feet holds his basilisk (3.5 yd away, NAVMESH 7): the tank drags both out
        Vec2 const pet{ UldamanRework::kGrimloksBasiliskSpawn.x, UldamanRework::kGrimloksBasiliskSpawn.y };
        CHECK(InField(c, z, Tune::kFieldYd, pet, UldamanRework::kGrimloksBasiliskSpawn.z));
        CHECK(UldamanRework::kGrimlokRoom.Contains(c.x, c.y, z));
        CHECK(UldamanRework::kGrimlokRoom.Contains(pet.x, pet.y, UldamanRework::kGrimloksBasiliskSpawn.z));
        // the drag runs along the warren toward the mouth (61, 398), inside his room box
        CHECK(UldamanRework::kGrimlokRoom.Contains(61.f, 398.f, -41.f));
    }

    void TestSpines()
    {
        std::uint32_t acc = 0;
        CHECK(AccrueSpines(acc, 2900, true, 0, 5) == 0);
        CHECK(AccrueSpines(acc, 100, true, 0, 5) == 1 && acc == 0);
        CHECK(AccrueSpines(acc, 1000, false, 1, 5) == 0 && acc == 0);  // outside: nothing accrues
        CHECK(AccrueSpines(acc, 9000, true, 1, 5) == 3 && acc == 0);
        CHECK(AccrueSpines(acc, 9000, true, 4, 5) == 1);                  // capped
        acc = 0;
        CHECK(AccrueSpines(acc, 3000, true, 5, 5) == 0 && acc == 0);     // at the cap the clock stops
        // The summed clock carries across fields: two 1.5 s stays are one spine.
        acc = 0;
        std::uint32_t spines = 0;
        for (int i = 0; i < 3; ++i)
            spines += AccrueSpines(acc, 500, true, spines, 5);
        for (int i = 0; i < 4; ++i)
            spines += AccrueSpines(acc, 500, false, spines, 5);
        for (int i = 0; i < 3; ++i)
            spines += AccrueSpines(acc, 500, true, spines, 5);
        CHECK(spines == 1);
        // SP: "about 1 stack per field if the tank moves at once": a 2.5 s stay in each of eight fields (two of
        // them Magma, which feeds nothing) ends between 3 and 5 stacks on normal.
        acc = 0;
        spines = 0;
        for (int plant = 0; plant < 8; ++plant)
        {
            bool const feeds = plant % 4 != 3;
            for (std::uint32_t t = 0; t < 2500; t += Tune::kFieldPollMs)
                spines += AccrueSpines(acc, Tune::kFieldPollMs, feeds, spines, Tune::kSpineMax(false));
        }
        CHECK(spines >= 3 && spines <= 5);
    }

    void TestArcs()
    {
        CHECK(ArcCount(0) == 0 && ArcCount(1) == 0 && ArcCount(2) == 1 && ArcCount(3) == 3 && ArcCount(4) == 6);
        CHECK(ArcCount(16) == 120);

        // The heroic timeline: plants every 18 s from 6 s (a bar may hold one up to 2.5 s); a helpful totem at the
        // bar's end, a Magma totem 2 s later; each stands 36 s. Every arc added when a totem stands links it to
        // every other living one, so the arcs are always every pair. Ruling 26 (R-2-S2B m1): never more than four
        // totems and six arcs; a held plant's pair overlapped the next pair's (five and six totems) before the cap.
        for (std::uint32_t hold : { 0u, 2500u })
        {
            struct Standing
            {
                std::uint32_t born;
                std::uint32_t ends;
            };
            std::vector<Standing> totems;
            std::uint32_t arcs = 0;
            std::uint32_t maxTotems = 0;
            std::uint32_t maxArcs = 0;
            std::uint32_t due = Tune::kPlantFirstMs;
            std::vector<std::uint32_t> births;
            int plant = 0;
            for (std::uint32_t now = 0; now <= 300000; now += 100)
            {
                if (now >= due)
                {
                    // every third plant held: plant k late and plant k + 2 on time (R-2-S2B m1)
                    std::uint32_t const start = now + ((plant % 3 == 1) ? hold : 0u);
                    births.push_back(start + Tune::kPlantCastMs);
                    births.push_back(start + Tune::kPlantCastMs + Tune::kMagmaFlightMs);
                    due = NextDue(due, Tune::kPlantEveryMs(true), now);
                    ++plant;
                }
                // expiries first, then the newborn (the same order as the script's update)
                for (auto it = totems.begin(); it != totems.end();)
                {
                    if (now >= it->ends)
                    {
                        arcs -= std::uint32_t(totems.size() - 1);
                        it = totems.erase(it);
                    }
                    else
                        ++it;
                }
                for (auto it = births.begin(); it != births.end();)
                {
                    if (now >= *it)
                    {
                        // the cap first: the oldest go (the script's AddTotem)
                        for (std::uint32_t over = TotemsOverCap(totems.size(), true); over; --over)
                        {
                            arcs -= std::uint32_t(totems.size() - 1);
                            totems.erase(totems.begin());
                        }
                        arcs += std::uint32_t(totems.size());
                        totems.push_back({ now, now + Tune::kHeroicTotemLifeMs });
                        it = births.erase(it);
                    }
                    else
                        ++it;
                }
                CHECK(arcs == ArcCount(std::uint32_t(totems.size())));
                maxTotems = std::max(maxTotems, std::uint32_t(totems.size()));
                maxArcs = std::max(maxArcs, arcs);
            }
            CHECK(maxTotems == Tune::kHeroicTotemCap);
            CHECK(TotemsOverCap(3, true) == 0 && TotemsOverCap(4, true) == 1 && TotemsOverCap(5, true) == 2);
            CHECK(TotemsOverCap(1, false) == 0 && TotemsOverCap(Tune::kTotemCeiling, false) == 1);
            CHECK(maxArcs == 6 && maxArcs == ArcCount(Tune::kHeroicTotemCap));
            CHECK(maxTotems < Tune::kTotemCeiling);
        }
    }

    void TestChain()
    {
        // a line 8 yd apart: the target and two jumps, then no more (two jumps at most)
        std::vector<Vec2> line{ { 0.f, 0.f }, { 8.f, 0.f }, { 16.f, 0.f }, { 24.f, 0.f } };
        std::vector<std::size_t> order = ChainOrder(line, 0);
        CHECK(order.size() == 3 && order[0] == 0 && order[1] == 1 && order[2] == 2);
        // nobody within 10 yd: the target only
        std::vector<Vec2> apart{ { 0.f, 0.f }, { 10.5f, 0.f }, { 0.f, -11.f } };
        order = ChainOrder(apart, 0);
        CHECK(order.size() == 1 && order[0] == 0);
        // the nearest first, measured from the last one struck, never twice
        std::vector<Vec2> cluster{ { 0.f, 0.f }, { 9.f, 0.f }, { 3.f, 0.f }, { 5.f, 0.f } };
        order = ChainOrder(cluster, 0);
        CHECK(order.size() == 3 && order[1] == 2 && order[2] == 3);
        std::set<std::size_t> unique(order.begin(), order.end());
        CHECK(unique.size() == order.size());
        // from another first target
        order = ChainOrder(cluster, 1);
        CHECK(order.size() == 3 && order[0] == 1 && order[1] == 3 && order[2] == 2);
        // an out-of-range first index strikes nobody
        CHECK(ChainOrder(cluster, 9).empty());
        // a whole group of five on top of each other: three strikes
        std::vector<Vec2> stack(5, Vec2{ 1.f, 1.f });
        CHECK(ChainOrder(stack, 2).size() == 3);
    }

    std::uint32_t constexpr kFightMs = 180000;

    void TestBars()
    {
        CHECK(NextBar(true, true, true) == Bar::Plant);
        CHECK(NextBar(false, true, true) == Bar::Spikes);
        CHECK(NextBar(false, false, true) == Bar::Chain);
        CHECK(NextBar(false, false, false) == Bar::None);
        CHECK(CastMsOf(Bar::Plant) == Tune::kPlantCastMs && CastMsOf(Bar::Chain) == Tune::kChainCastMs);
        CHECK(CastMsOf(Bar::Spikes) == Tune::kSpikesCastMs && CastMsOf(Bar::None) == 0);

        // A simulated pull (rule 11): one bar at a time, every beat fires near its cadence, none starves.
        for (bool heroic : { false, true })
        {
            std::uint32_t plantAt = Tune::kPlantFirstMs;
            std::uint32_t spikesAt = Tune::kSpikesFirstMs;
            std::uint32_t chainAt = Tune::kChainFirstMs;
            std::uint32_t barEnds = 0;
            std::optional<std::uint32_t> plantEnded;
            std::uint32_t barsInDrag = 0;
            std::vector<std::uint32_t> plants;
            std::vector<std::uint32_t> spikes;
            std::vector<std::uint32_t> chains;
            for (std::uint32_t now = 0; now <= kFightMs; now += 100)
            {
                if (now < barEnds)
                    continue;
                if (InDragWindow(now, plantEnded))
                    continue;   // decision 3 B: the drag window after a plant (no new bar)
                Bar const bar = NextBar(now >= plantAt, now >= spikesAt, now >= chainAt);
                if (bar == Bar::None)
                    continue;
                if (plantEnded && now < *plantEnded + Tune::kPlantDragMs)
                    ++barsInDrag;
                barEnds = now + CastMsOf(bar);
                if (bar == Bar::Plant)
                {
                    plantEnded = now + CastMsOf(bar);
                    plants.push_back(now);
                    plantAt = NextDue(plantAt, Tune::kPlantEveryMs(heroic), now);
                }
                else if (bar == Bar::Spikes)
                {
                    spikes.push_back(now);
                    spikesAt = NextDue(spikesAt, Tune::kSpikesEveryMs(heroic), now);
                }
                else
                {
                    chains.push_back(now);
                    chainAt = NextDue(chainAt, Tune::kChainEveryMs(heroic), now);
                }
            }
            CHECK(!plants.empty() && plants.front() >= Tune::kPlantFirstMs
                && plants.front() <= Tune::kPlantFirstMs + Tune::kChainCastMs);
            CHECK(!chains.empty() && chains.front() == Tune::kChainFirstMs);
            CHECK(!spikes.empty() && spikes.front() >= Tune::kSpikesFirstMs
                && spikes.front() <= Tune::kSpikesFirstMs + Tune::kChainCastMs);
            auto enough = [](std::vector<std::uint32_t> const& beats, std::uint32_t first, std::uint32_t every)
            {
                std::uint32_t const want = (kFightMs - first) / every + 1;
                return beats.size() + 1 >= want && beats.size() <= want + 1;
            };
            CHECK(enough(plants, Tune::kPlantFirstMs, Tune::kPlantEveryMs(heroic)));
            CHECK(enough(spikes, Tune::kSpikesFirstMs, Tune::kSpikesEveryMs(heroic)));
            CHECK(enough(chains, Tune::kChainFirstMs, Tune::kChainEveryMs(heroic)));
            CHECK(barsInDrag == 0);
            // no gap between two beats of one kind is ever longer than its cadence plus the other two bars back to
            // back (the worst hold), the drag window and one bar of its own
            auto gapsOk = [](std::vector<std::uint32_t> const& beats, std::uint32_t every)
            {
                std::uint32_t const worst = Tune::kPlantCastMs + Tune::kSpikesCastMs + Tune::kChainCastMs
                    + Tune::kPlantDragMs + 100;
                for (std::size_t i = 1; i < beats.size(); ++i)
                    if (beats[i] - beats[i - 1] > every + worst)
                        return false;
                return true;
            };
            CHECK(gapsOk(plants, Tune::kPlantEveryMs(heroic)));
            CHECK(gapsOk(spikes, Tune::kSpikesEveryMs(heroic)));
            CHECK(gapsOk(chains, Tune::kChainEveryMs(heroic)));
        }
    }

    // HANDOFF s10 decision 3 B: about 2 s with no new bar after each plant ends.
    void TestDragWindow()
    {
        CHECK(Tune::kPlantDragMs == 2000);
        CHECK(!InDragWindow(5000, std::nullopt));
        CHECK(InDragWindow(7500, 7500u) && InDragWindow(9499, 7500u));
        CHECK(!InDragWindow(9500, 7500u) && !InDragWindow(7000, 0u));
        // the window is shorter than every beat's cadence (no beat can be starved by it)
        for (bool heroic : { false, true })
            CHECK(Tune::kPlantDragMs < Tune::kChainEveryMs(heroic));
    }

    // R-2-S2B m5: a bare target (a tab or a click) never lifts the bots' ignore on a helpful totem.
    void TestHumanCall()
    {
        CHECK(!HumanCallCounts(0, 2000, 0, false));
        CHECK(!HumanCallCounts(0, 2000, 500, false));                       // a tab-target, one poll
        CHECK(!HumanCallCounts(0, 2000, Tune::kHumanCallTargetMs - 1, false));
        CHECK(HumanCallCounts(0, 2000, Tune::kHumanCallTargetMs, false));   // 3 s unbroken
        CHECK(HumanCallCounts(0, 2000, 0, true));                           // the skull
        CHECK(!HumanCallCounts(199, 2000, 0, false) && HumanCallCounts(200, 2000, 0, false));    // 10% human damage
        CHECK(HumanCallCounts(1000, 10000, 0, false) && !HumanCallCounts(999, 10000, 0, false));
        CHECK(!HumanCallCounts(5, 0, 0, false));
        CHECK(Tune::kHumanCallPollMs <= Tune::kHumanCallTargetMs / 2);
    }

    void TestMisc()
    {
        CHECK(LobDelayMs(30.f) == 0);
        CHECK(LobDelayMs(15.f) == 1000);
        CHECK(LobDelayMs(0.f) == Tune::kMagmaFlightMs);
        CHECK(PctOf(112498, 1.f) == 1125 && PctOf(10, 1.f) == 1 && PctOf(0, 1.f) == 1);
        CHECK(BloodlustDue(40.f, false) && BloodlustDue(12.f, false));
        CHECK(!BloodlustDue(40.1f, false) && !BloodlustDue(10.f, true));
        CHECK(SpikesCount(false, 5) == 2 && SpikesCount(true, 5) == 3 && SpikesCount(true, 2) == 2);
        CHECK(SpikesCount(false, 0) == 0);
        CHECK(NextDue(20000, 20000, 20000) == 40000);
        CHECK(NextDue(20000, 20000, 45000) == 55000);   // a long hold: half a period from now, never a burst
    }
}

int main()
{
    TestSlice();
    TestTune();
    TestPick();
    TestField();
    TestSpines();
    TestArcs();
    TestChain();
    TestBars();
    TestDragWindow();
    TestHumanCall();
    TestMisc();
    return Report("uldaman_grimlok_test");
}
