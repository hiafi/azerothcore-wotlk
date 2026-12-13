// Host tests for GhamooraLogic.h and boss_ghamoora_rework.cpp (D2, Ghamoo-ra; the stub WP-S0 pre-wired, handoff
// section 3.2): the spell slice and the tag block, the slot, the key and the script, the normal health against the
// HealthModifier, and the stub's source rules (NoAssist before UpdateVictim, the arena guard, the registration).
// D2's own: the spell offsets, the tags against G1's numbers (literal here; against BM MechanicDrill.h's kBfdTagGh*
// table too when BM_SRC is set), the Spout's hit with Drenched, the direction, the orb beats, the geyser count, the
// throw's landings on the island, the jet sweeping an orb, the tuning floors and the engine wiring's pins.
#include "../src/BlackfathomDeeps/GhamooraLogic.h"
#include "check.h"
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <regex>
#include <set>
#include <sstream>
#include <string>
#include <vector>

using namespace Ghamoora;
namespace R = BlackfathomDeepsRework;

namespace
{
    std::filesystem::path SourceDir()
    {
        return std::filesystem::path(__FILE__).parent_path().parent_path() / "src" / "BlackfathomDeeps";
    }

    std::string ReadFile(std::filesystem::path const& path)
    {
        std::ifstream in(path);
        std::stringstream text;
        text << in.rdbuf();
        return text.str();
    }

    void TestSliceAndTags()
    {
        CHECK(kSpellSlice.first == 221060 && kSpellSlice.last == 221119);
        CHECK(kSpellSlice.Size() == 60);
        CHECK(R::kSpellsReservation.Contains(kSpellSlice.first) && R::kSpellsReservation.Contains(kSpellSlice.last));
        CHECK(kSpellsUsed <= kSpellSlice.Size());
        CHECK(kTagBlock.first == 920 && kTagBlock.last == 939);
        CHECK(R::kDrillTagBlock.Contains(kTagBlock.first) && R::kDrillTagBlock.Contains(kTagBlock.last));
        CHECK(R::kDrillTagsGhamoora.Contains(kTagBlock.first) && R::kDrillTagsGhamoora.Contains(kTagBlock.last));
        CHECK(Tune::kWarnFloorMs >= 1500);
    }

    void TestSlotKeyScript()
    {
        CHECK(kSlot == R::SLOT_GHAMOORA && kSlot == 0);
        CHECK(kEntry == 4887);
        CHECK(std::string(kKey) == R::kBossKeys[kSlot]);
        CHECK(std::string(R::kBossScriptNames[kSlot]) == "boss_ghamoora_rework");
        CHECK(std::string(R::kBossFiles[kSlot]) == "boss_ghamoora_rework.cpp");
    }

    void TestHealth()
    {
        // Built health = ceil(basehp0 x HealthModifier): within 5 of the section 3.6 normal number.
        double const built = std::ceil(double(R::kBaseHealthWarrior23) * double(R::HealthModifier::kGhamoora) - 1e-6);
        CHECK(built >= double(R::Health::kGhamoora.normal));
        CHECK(built <= double(R::Health::kGhamoora.normal) + 5.0);
    }

    void TestSource()
    {
        std::string const text = ReadFile(SourceDir() / "boss_ghamoora_rework.cpp");
        CHECK(!text.empty());
        std::size_t const update = text.find("void UpdateAI(");
        std::size_t const noAssist = text.find("BlackfathomDeepsRework::NoAssist(me);", update);
        std::size_t const victim = text.find("UpdateVictim()", update);
        CHECK(update != std::string::npos && noAssist != std::string::npos && victim != std::string::npos);
        CHECK(noAssist < victim);
        CHECK(text.find("RegisterDungeonReworkCreatureAI(boss_ghamoora_rework, "
            "BlackfathomDeepsRework::kInstanceScriptName)")
            != std::string::npos);
        CHECK(text.find("BlackfathomDeepsTest::RegisterBoss(kKey") != std::string::npos);
        CHECK(text.find("_arena(ArenaFor(SLOT_GHAMOORA), LeashOptions(kKey))") != std::string::npos);
        CHECK(text.find("OnBossPull(me, kKey") != std::string::npos);
        CHECK(text.find("void AddSC_boss_ghamoora_rework()") != std::string::npos);
    }

    std::size_t Count(std::string const& text, std::string const& what)
    {
        std::size_t n = 0;
        for (std::size_t at = text.find(what); at != std::string::npos; at = text.find(what, at + what.size()))
            ++n;
        return n;
    }

    bool Near(float a, float b, float eps = 1e-3f)
    {
        return std::fabs(a - b) <= eps;
    }

    void TestSpells()
    {
        CHECK(SPELL_SPOUT_WINDUP == 221060);
        CHECK(SPELL_SPOUT_LOOK == 221061);
        CHECK(SPELL_SPOUT_HIT == 221062);
        CHECK(SPELL_DRENCHED == 221063);
        CHECK(SPELL_SHELL_LOOK == 221064);
        CHECK(SPELL_SHELL_SPIN_HIT == 221065);
        CHECK(SPELL_SPRAY == 221066);
        CHECK(SPELL_ORB_BUBBLE == 221067);
        CHECK(SPELL_ORB_SPLASH == 221068);
        CHECK(SPELL_ORB_BURST_HIT == 221069);
        CHECK(SPELL_GEYSER_HIT == 221070);
        CHECK(SPELL_GEYSER_LOOK == 221071);
        CHECK(SPELL_ORB_PATCH_LOOK == 221072);
        CHECK(kSpellsUsed == 13);
        CHECK(NPC_JET_STALKER == 301926 && NPC_WATER_ORB == 301927 && NPC_GEYSER_STALKER == 301928);
        CHECK(R::kCreaturesGhamoora.Contains(NPC_JET_STALKER) && R::kCreaturesGhamoora.Contains(NPC_GEYSER_STALKER));
    }

    // G1's numbers (BM MechanicDrill.h kBfdTagGh*, rows 2 and 3): the same number for the same mechanic (rule 29).
    void TestTags()
    {
        CHECK(TAG_SPOUT == 920 && TAG_SPOUT_FLOOR == 921 && TAG_SHELL == 922 && TAG_GEYSER == 923);
        CHECK(TAG_ORB_CARRIER == 924 && TAG_ORB == 925);
        CHECK(TAG_SPOUT_H == 927 && TAG_SPOUT_FLOOR_H == 928 && TAG_ORB_CARRIER_JET == 929 && TAG_ORB_JET == 930);
        std::set<std::uint32_t> seen;
        for (DrillTag const& t : kDrillTags)
        {
            CHECK(kTagBlock.Contains(t.tag));
            CHECK(seen.insert(t.tag).second);
        }
        CHECK(seen.size() == kDrillTags.size());
        // The drill-only rows: the live heroic Spout posts 920 and 921.
        for (DrillTag const& t : kDrillTags)
            CHECK(t.live == (t.tag != TAG_SPOUT_H && t.tag != TAG_SPOUT_FLOOR_H));

        char const* bm = std::getenv("BM_SRC");
        std::filesystem::path const drill = bm ? std::filesystem::path(bm) / "MechanicDrill.h"
            : std::filesystem::path();
        if (!drill.empty() && std::filesystem::exists(drill))
        {
            std::string const text = ReadFile(drill);
            for (DrillTag const& t : kDrillTags)
            {
                std::smatch m;
                std::regex const re(std::string(t.drillName) + R"(\s*=\s*(\d+);)");
                CHECK(std::regex_search(text, m, re));
                if (!m.empty())
                    CHECK(std::uint32_t(std::stoul(m[1].str())) == t.tag);
            }
        }
    }

    void TestSpout()
    {
        // S: 45% / 70%, +50% a Drenched stack; normal holds one stack (67.5% at most), heroic no cap (70, 105, 140).
        CHECK(Near(SpoutPct(false, 0), 45.f));
        CHECK(Near(SpoutPct(false, 1), 67.5f));
        CHECK(Near(SpoutPct(false, 5), 67.5f));
        CHECK(Near(SpoutPct(true, 0), 70.f));
        CHECK(Near(SpoutPct(true, 1), 105.f));
        CHECK(Near(SpoutPct(true, 2), 140.f));
        CHECK(Tune::kDrenchedMs == 60000 && Tune::kDrenchedMs > Tune::kSpoutEveryMs);   // it reaches the next Spout
        // Alternating, counter-clockwise first (G1 row 2: dir=1 then dir=-1).
        CHECK(SpoutDirection(0) == 1 && SpoutDirection(1) == -1 && SpoutDirection(2) == 1);
        // One full turn in the jet's 16 s.
        CHECK(Near(Tune::kJetDegPerSec * float(Tune::kJetMs) / 1000.f, 360.f));
        CHECK(Tune::kSpoutFirstMs == 15000 && Tune::kSpoutEveryMs == 40000 && Tune::kWindupMs == 3000);
        CHECK(SpoutLengthMs() == 19000);
        CHECK(Tune::kJetLengthYd == 45.f && Tune::kJetWidthYd == 4.f);
        CHECK(Tune::kLookAheadMs >= 1500 && Tune::kLookAheadStepMs <= Tune::kLookAheadMs);     // rule 103
        CHECK(Tune::kWindupMs >= Tune::kWarnFloorMs);                                          // rule 7
        CHECK(Tune::kBandInnerYd == 5.f && Tune::kBandOuterYd == 17.8f);
        // BFD CLEAR2 (2026-12-13) bug 2: normal's bots orbit within 11 yd; heroic keeps the full band (F28's drop).
        CHECK(Tune::kOrbitOuterYd == 11.f);
        CHECK(Tune::kBandInnerYd < Tune::kOrbitOuterYd && Tune::kOrbitOuterYd < Tune::kBandOuterYd);
        CHECK(OrbitOuterYd(false) == Tune::kOrbitOuterYd && OrbitOuterYd(true) == Tune::kBandOuterYd);
        {
            // At the orbit's edge one 500 ms look-ahead step moves the end line less than the 2.75 yd a bot waits
            // outside it (half width 2 + margin 0.75), and the jet's edge runs well under a bot's 7 yd/s.
            float const radPerS = Tune::kJetDegPerSec * DungeonKit::kPi / 180.f;
            float const stepYd = Tune::kOrbitOuterYd * radPerS * float(Tune::kLookAheadStepMs) / 1000.f;
            CHECK(stepYd < Tune::kJetWidthYd * 0.5f + 0.75f);
            CHECK(Tune::kOrbitOuterYd * radPerS <= 4.5f);
            // The full band's edge fails both: why the bots no longer orbit there.
            float const fullStepYd = Tune::kBandOuterYd * radPerS * float(Tune::kLookAheadStepMs) / 1000.f;
            CHECK(fullStepYd > Tune::kJetWidthYd * 0.5f + 0.75f);
        }
        CHECK(Tune::kShellRadiusYd <= Tune::kBandInnerYd);          // the shell never reaches into the band
        CHECK(Near(Tune::kShellPct(false), 10.f) && Near(Tune::kShellPct(true), 25.f));
        CHECK(Near(Tune::kSprayPct(false), 3.f) && Near(Tune::kSprayPct(true), 5.f));
        CHECK(Tune::kSprayEveryMs == 2000);
        CHECK(NextDue(15000, 40000, 15000) == 55000);
        CHECK(NextDue(15000, 40000, 60000) == 80000);   // a late beat never doubles up
    }

    void TestOrbs()
    {
        // S timeline (normal): orbs 4 and 10 s, wind-up 15, jet 18-34, orbs 38, 44, 50, wind-up 55.
        CHECK(Tune::kOrbFirstMs == 4000 && Tune::kOrbEveryMs == 6000 && Tune::kOrbWarnMs == 4000);
        CHECK(OrbFits(false, 4000, 15000) && OrbFits(false, 10000, 15000));
        CHECK(!OrbFits(false, 16000, 15000) && !OrbFits(false, 12000, 15000));
        CHECK(NextOrbAfterJet(15000 + SpoutLengthMs()) == 38000);
        CHECK(OrbFits(false, 38000, 55000) && OrbFits(false, 44000, 55000) && OrbFits(false, 50000, 55000));
        CHECK(!OrbFits(false, 56000, 55000));
        CHECK(OrbFits(true, 16000, 15000) && OrbFits(true, 54000, 55000));     // heroic: always
        CHECK(Near(Tune::kOrbTouchPct(false), 20.f) && Near(Tune::kOrbTouchPct(true), 40.f));
        CHECK(Near(Tune::kOrbSplashPct(false), 5.f) && Near(Tune::kOrbSplashPct(true), 8.f));
        CHECK(Tune::kOrbRadiusYd == 3.f && Tune::kOrbOutYd == 18.f);
        // The carrier's drop room reaches past 18 yd and stays on the island; the heroic jet drop is the band's edge.
        CHECK(Tune::kOrbDropRoomYd > Tune::kOrbOutYd && Tune::kOrbDropRoomYd + Tune::kOrbRadiusYd <= Tune::kIslandYd);
        CHECK(Tune::kOrbArmMs >= 1000 && Tune::kOrbArmMs < Tune::kOrbEveryMs);

        // The jet sweeps an orb whose 3 yd circle touches the 45 by 4 line.
        Vec2 const c = R::kGhamooraSpoutCenter.XY();
        float const b = 0.7f;
        auto at = [&c](float bearing, float along, float across)
        {
            return Vec2{ c.x + along * std::cos(bearing) - across * std::sin(bearing),
                c.y + along * std::sin(bearing) + across * std::cos(bearing) };
        };
        CHECK(OrbSwept(c, b, at(b, 20.f, 0.f)));
        CHECK(OrbSwept(c, b, at(b, 20.f, 4.9f)));       // 2 + 3 yd across
        CHECK(!OrbSwept(c, b, at(b, 20.f, 5.2f)));
        CHECK(OrbSwept(c, b, at(b, 47.9f, 0.f)));
        CHECK(!OrbSwept(c, b, at(b, 48.2f, 0.f)));
        CHECK(!OrbSwept(c, b, at(b + DungeonKit::kPi, 10.f, 0.f)));     // behind him
        // A full turn sweeps every orb on the island.
        for (float r = 5.f; r <= 25.f; r += 2.5f)
            for (int deg = 0; deg < 360; deg += 30)
            {
                Vec2 const orb = at(float(deg) * DungeonKit::kPi / 180.f, r, 0.f);
                bool swept = false;
                for (int step = 0; step < 360 && !swept; ++step)
                    swept = OrbSwept(c, float(step) * DungeonKit::kPi / 180.f, orb);
                CHECK(swept);
            }
    }

    void TestGeysers()
    {
        CHECK(GeyserCount(0) == 2 && GeyserCount(1) == 3 && GeyserCount(2) == 4 && GeyserCount(5) == 7);   // no cap
        CHECK(Tune::kGeyserRadiusYd == 4.f && Tune::kGeyserWarnMs == 2000 && Tune::kGeyserBatchMs == 500);
        CHECK(Tune::kGeyserWarnMs >= Tune::kWarnFloorMs);
        CHECK(Near(Tune::kGeyserPct, 40.f));
        // The knock up: about 1.5 s in the air (2 vz / g), under the fall-damage height.
        float const air = 2.f * Tune::kGeyserKnockUpZ / 19.2911f;
        CHECK(air > 1.4f && air < 1.6f);
        CHECK(Tune::kGeyserKnockUpZ * Tune::kGeyserKnockUpZ / (2.f * 19.2911f) < 14.f);
        Vec2 const c = R::kGhamooraSpoutCenter.XY();
        for (float u : { 0.f, 0.25f, 0.5f, 0.99f, 1.f })
            for (float v : { 0.f, 0.3f, 0.7f, 1.f })
                CHECK(DungeonKit::Distance(c, GeyserSpot(c, u, v)) <= Tune::kGeyserRangeYd + 1e-3f);
        CHECK(Near(DungeonKit::Distance(c, GeyserSpot(c, 1.f, 0.f)), Tune::kGeyserRangeYd));
    }

    void TestThrow()
    {
        Vec2 const c = R::kGhamooraSpoutCenter.XY();
        // 15 yd out, clipped to 24 (s7 #22 A), 15 degrees behind the jet.
        Vec2 const from{ c.x + 10.f, c.y };
        Vec2 const ccw = ThrowIdeal(c, from, 1);
        CHECK(Near(DungeonKit::Distance(c, ccw), 24.f));
        CHECK(Near(DungeonKit::BearingTo(c, ccw), DungeonKit::kTwoPi - 15.f * DungeonKit::kPi / 180.f, 1e-3f));
        Vec2 const cw = ThrowIdeal(c, from, -1);
        CHECK(Near(DungeonKit::BearingTo(c, cw), 15.f * DungeonKit::kPi / 180.f, 1e-3f));
        Vec2 const close{ c.x + 5.f, c.y };
        CHECK(Near(DungeonKit::Distance(c, ThrowIdeal(c, close, 1)), 20.f));

        // The dry spots: 72, on the island, past the band (the jet's floor), z on the island's floor.
        CHECK(kThrowDrySpots.size() == 72);
        for (Point3 const& p : kThrowDrySpots)
        {
            float const r = DungeonKit::Distance(c, p.XY());
            CHECK(r >= 19.9f && r <= 24.1f);
            CHECK(p.z >= Tune::kIslandZMin && p.z <= Tune::kIslandZMax);
        }
        // Every throw from the band lands within kThrowSnapYd of its ideal, past the band and inside the island.
        for (float r = 0.f; r <= 20.f; r += 1.f)
            for (int deg = 0; deg < 360; deg += 7)
                for (int dir : { 1, -1 })
                {
                    float const a = float(deg) * DungeonKit::kPi / 180.f;
                    Vec2 const p{ c.x + r * std::cos(a), c.y + r * std::sin(a) };
                    std::optional<Point3> const land = ThrowLanding(c, p, dir);
                    CHECK(land.has_value());
                    if (!land)
                        continue;
                    CHECK(DungeonKit::Distance(land->XY(), ThrowIdeal(c, p, dir)) <= Tune::kThrowSnapYd);
                    float const lr = DungeonKit::Distance(c, land->XY());
                    CHECK(lr > Tune::kBandOuterYd && lr <= Tune::kThrowMaxRadiusYd + 0.1f);
                }
    }

    void TestWiring()
    {
        std::string const text = ReadFile(SourceDir() / "boss_ghamoora_rework.cpp");
        // The Lurker's stand-still (credited) and the way back.
        CHECK(Count(text, "me->SetReactState(REACT_PASSIVE);") == 1);
        CHECK(Count(text, "me->SetTarget();") == 1);
        CHECK(Count(text, "me->resetAttackTimer();") == 1);
        CHECK(Count(text, "boss_lurker_below.cpp") >= 1);
        CHECK(Count(text, "me->SetControlled(true, UNIT_STATE_ROOT);") == 1);
        CHECK(Count(text, "me->SetControlled(false, UNIT_STATE_ROOT);") == 2);     // the jet's end and Cleanup
        // s7 #24 A and F25: the jet and its floor Lethal inside the strict band, each with its tag.
        // BFD CLEAR2 (2026-12-13) bug 1: the jet ExactFacing (no +-15 deg fan in the bot view).
        CHECK(Count(text, "ref.Lethal().ExactFacing().Within(band).Tag(TAG_SPOUT); };") == 1);
        CHECK(Count(text, "ExactFacing()") == 1);                   // the light only, not its look-ahead
        CHECK(Count(text, "ref.Lethal().Within(band).Tag(TAG_SPOUT_FLOOR); };") == 1);
        // BFD CLEAR2 (2026-12-13) bug 2: the bots' band (normal 11 yd) and the heroic carrier's 17.8 yd drop band.
        CHECK(Count(text, ".Strict();") == 2);
        CHECK(Count(text, "OrbitOuterYd(heroic)") == 1);
        CHECK(Count(text, "Band(_heroic)") == 3);                  // the Shell, the jet and its floor, the geysers
        CHECK(Count(text, "Edge().Within(DropBand())") == 1);
        CHECK(Count(text, "Band()") == Count(text, "DropBand()"));  // no orbit band left without its mode
        CHECK(Count(text, "spec.latch = Ms(Tune::kJetMs);") == 1);
        CHECK(Count(text, "spec.drawLookAhead = true;") == 1);
        // Rule 86: the bar through the latch, checked every tick.
        CHECK(Count(text, "_bars.Check(me)") == 1);
        CHECK(Count(text, "_bars.Start(me, me, kWindupBar)") == 1);
        CHECK(Count(text, "CastSpell(me, SPELL_SPOUT_WINDUP") == 0);
        // Drenched read before the hit, added after, and removed from every player at the cleanup.
        std::size_t const read = text.find("DungeonKit::Stacks(who, SPELL_DRENCHED)");
        CHECK(read != std::string::npos && read < text.find("DungeonKit::AddStacks(who, SPELL_DRENCHED"));
        CHECK(Count(text, "player->RemoveAurasDueToSpell(SPELL_DRENCHED);") == 1);
        // The throw lands on a dry spot (s7 #22 A).
        CHECK(Count(text, "ThrowLanding(Center(), DungeonKit::PlaneOf(who), _direction)") == 1);
        // The orb landing is dropped for an older pull (the Doan precedent) and a fizzled resolve.
        CHECK(Count(text, "if (ai->_generation == gen)") == 1);
        CHECK(Count(text, "if (result.fizzled)") == 1);
        // Cleanup on every exit.
        CHECK(Count(text, "Cleanup(\"reset\")") == 1 && Count(text, "Cleanup(\"pull\")") == 1);
        CHECK(Count(text, "Cleanup(\"evade\")") == 1 && Count(text, "Cleanup(\"death\")") == 1);
        // Scenery summons are never zoned in.
        CHECK(Count(text, "void JustSummoned(Creature* /*summon*/) override") == 1);
        // No stray damage number: the two registry shapes carry Tune percents (the rest go through HitSpec).
        CHECK(Count(text, "Damage(") == 4);
        CHECK(Count(text, "ref.Damage(Tune::kGeyserPct).TankDamage(Tune::kGeyserPct)") == 1);
        CHECK(Count(text, ".Damage(shell).TankDamage(shell)") == 1);
    }

    // F-1c (R-1-A n-3): the tracked registry handles are pruned in the fight, not only by Cleanup.
    void TestTrackedPrune()
    {
        std::vector<Tracked<int>> live;
        for (std::uint32_t at = 0; at <= 60000; at += 500)
        {
            PruneTracked(live, at);
            live.push_back({ int(at), at });
        }
        // A 60 s pull registers 121 handles; only those of the last kTrackKeepMs stay listed.
        CHECK(live.size() == Tune::kTrackKeepMs / 500);
        for (Tracked<int> const& t : live)
            CHECK(60000 - t.at < Tune::kTrackKeepMs);
        // A fresh one, and one exactly at the keep, the edges.
        std::vector<Tracked<int>> edge{ { 1, 0 }, { 2, 5000 } };
        PruneTracked(edge, Tune::kTrackKeepMs - 1);
        CHECK(edge.size() == 2);
        PruneTracked(edge, Tune::kTrackKeepMs);
        CHECK(edge.size() == 1 && edge[0].handle == 2);
        CHECK(Tune::kTrackKeepMs > Tune::kOrbWarnMs && Tune::kTrackKeepMs > Tune::kGeyserWarnMs);

        std::string const text = ReadFile(SourceDir() / "boss_ghamoora_rework.cpp");
        std::size_t const track = text.find("void Track(MechanicHandle handle)");
        CHECK(track != std::string::npos);
        CHECK(text.find("PruneTracked(_live, _now);", track) != std::string::npos);
        CHECK(text.find("std::vector<Tracked<MechanicHandle>> _live;") != std::string::npos);
    }
}

int main()
{
    TestSliceAndTags();
    TestSlotKeyScript();
    TestHealth();
    TestSource();
    TestSpells();
    TestTags();
    TestSpout();
    TestOrbs();
    TestGeysers();
    TestThrow();
    TestWiring();
    TestTrackedPrune();
    return Report("blackfathom_deeps_ghamoora_test");
}
