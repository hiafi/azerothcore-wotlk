// Host tests for AmnennarLogic.h and boss_amnennar_the_coldbringer_rework.cpp (D6, Amnennar the Coldbringer; the stub
// WP-S0 pre-wired, handoff section 3.2): the spell slice and the tag block, the entry and the key, the health against
// the HealthModifier, and the stub's source rules (NoAssist before UpdateVictim, the arena guard, the registration);
// D6's rules: the spell and tag tables, the numbers (normal, heroic, the hard mode's "at least heroic"), the stages and
// the health marks, the storm and bolt picks, the lance's flight, the shadow turn, the beats, and the fight's source
// rules (the bars on the kit's latch, the hold, the cleanup).
#include "../src/RazorfenDowns/AmnennarLogic.h"
#include "check.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

using namespace Amnennar;
namespace R = RazorfenDownsRework;

namespace
{
    std::filesystem::path SourceDir()
    {
        return std::filesystem::path(__FILE__).parent_path().parent_path() / "src" / "RazorfenDowns";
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
        CHECK(kSpellSlice.first == 221900 && kSpellSlice.last == 221979);
        CHECK(R::kSpellsReservation.Contains(kSpellSlice.first) && R::kSpellsReservation.Contains(kSpellSlice.last));
        CHECK(kSpellsUsed <= kSpellSlice.Size());
        CHECK(kTagBlock.first == 1150 && kTagBlock.last == 1169);
        CHECK(R::kDrillTagBlock.Contains(kTagBlock.first) && R::kDrillTagBlock.Contains(kTagBlock.last));
        CHECK(R::kDrillTagsAmnennar.first == kTagBlock.first && R::kDrillTagsAmnennar.last == kTagBlock.last);
        CHECK(Tune::kWarnFloorMs >= 1500);
    }

    void TestEntryAndKey()
    {
        CHECK(kSlot == R::SLOT_AMNENNAR && kSlot == 3);
        CHECK(std::string(kKey) == R::kBossKeys[kSlot]);
        CHECK(kEntry == 7358);
    }

    void TestHealth()
    {
        // Built health = ceil(basehp0 x HealthModifier): within 5 of the section 3.6 normal number.
        double const built = std::ceil(double(R::kBaseHealthPaladin37) * double(R::HealthModifier::kAmnennar) - 1e-6);
        CHECK(built >= double(R::Health::kAmnennar.normal));
        CHECK(built <= double(R::Health::kAmnennar.normal) + 5.0);
        CHECK(Tune::kHealth.normal == R::Health::kAmnennar.normal);
        CHECK(Tune::kHealth.heroic == R::Health::kAmnennar.heroic);
    }

    void TestSource()
    {
        std::string const text = ReadFile(SourceDir() / "boss_amnennar_the_coldbringer_rework.cpp");
        CHECK(!text.empty());
        std::size_t const update = text.find("void UpdateAI(",
            text.find("struct boss_amnennar_the_coldbringer_rework : public"));
        std::size_t const noAssist = text.find("RazorfenDownsRework::NoAssist(me);", update);
        std::size_t const victim = text.find("UpdateVictim()", update);
        CHECK(update != std::string::npos && noAssist != std::string::npos && victim != std::string::npos);
        CHECK(noAssist < victim);
        CHECK(Has(text, "RegisterDungeonReworkCreatureAI(boss_amnennar_the_coldbringer_rework, "
            "RazorfenDownsRework::kInstanceScriptName)"));
        CHECK(Has(text, "RazorfenDownsTest::RegisterBoss(kKey, TestCommands())"));
        CHECK(Has(text, "_arena(ArenaFor(SLOT_AMNENNAR), LeashOptions(kKey))"));
        CHECK(Has(text, "OnBossPull(me, kKey"));
        CHECK(Has(text, "void AddSC_boss_amnennar_the_coldbringer_rework()"));
        // The hard mode hooks (AmnennarFight.h): the pull reads the instance's decision; the registry lives here.
        CHECK(Has(text, "_hardMode = instance && instance->GetData(DATA_LONG_COLD_PULL) != 0;"));
        CHECK(Has(text, "_package = AmnennarRework::CreateAmnennarHardMode(*this);"));
        CHECK(Has(text, "DungeonKit::ArenaGuard* Guard() override { return &_arena; }"));
        CHECK(Has(text, "AmnennarFight* FindAmnennarFight(Map* map)"));
        CHECK(Has(text, "map->GetId() != kMapRazorfenDowns"));
    }

    void TestSpellsAndTags()
    {
        // The table is contiguous from the slice's first id (dbc-tools declares the same ids, pinned by
        // lib/test_razorfen_downs_amnennar.py).
        CHECK(SPELL_FROSTBOLT == 221900 && SPELL_GRAVE_ROT == 221926);
        CHECK(SPELL_FROZEN == 221914 && SPELL_ICE_LANCE_HIT == 221916 && SPELL_STORM_CHILL == 221920);
        CHECK(kSpellsUsed == 27 && SPELL_GRAVE_ROT - SPELL_FROSTBOLT + 1 == kSpellsUsed);
        // G1's numbers (STAGE-G1-REPORT, mechanics_sweep.py razorfen-downs-shapes cycle 6).
        CHECK(TAG_NOVA == 1150 && TAG_NOVA_HEROIC == 1151 && TAG_BLIZZARD == 1152 && TAG_DECAY == 1153);
        CHECK(TAG_FROSTBOLT == 1154 && TAG_SHADOW_BOLT == 1155);
        CHECK(TAG_BLIZZARD_FLEE == 1159 && TAG_BLIZZARD_FLEE <= kTagBlock.last);
        CHECK(NPC_STORM == 301989 && NPC_DECAY == 301991 && NPC_SPECTRE == 8585);
        CHECK(kDisplayFrostSpectre == 146 && kDisplayShadowSpectre == 10701);
        CHECK(kTextGroupHardModeFirst > YELL_FIRST_DECAY && kTextGroupHardModeLast == 19);
    }

    void TestNumbers()
    {
        AmnennarNumbers const n = NumbersFor(false);
        AmnennarNumbers const h = NumbersFor(true);
        CHECK(n.spectresAt55 == 2 && n.spectresAt30 == 2 && n.trickleEveryMs == 0);
        CHECK(h.spectresAt55 == 3 && h.spectresAt30 == 3 && h.trickleEveryMs == 20000);
        CHECK(n.novaYd == 8.f && h.novaYd == 10.f && n.novaPct == 30.f && h.novaPct == 50.f);
        CHECK(n.lancePct == 30.f && h.lancePct == 50.f);
        CHECK(n.stormPct == 8.f && h.stormPct == 12.f && !n.stormsLinger && h.stormsLinger);
        CHECK(n.decayPct == 10.f && h.decayPct == 15.f);
        CHECK(n.decayLifeMs == 20000 && h.decayLifeMs == 20000);       // ruling 24: heroic fades too
        CHECK(!n.volley && h.volley && !n.shadowSpectres && h.shadowSpectres);
        CHECK(Tune::kStormRadiusYd == 6.f);                             // section 7 #26 A
        // Heroic carries everything at least as far as normal; the hard mode's check (section 3.7).
        CHECK(NumbersAtLeast(h, n));
        CHECK(NumbersAtLeast(h, h));
        CHECK(!NumbersAtLeast(n, h));
        AmnennarNumbers forever = h;
        forever.decayLifeMs = 0;                                        // ruling 27: The Long Cold, never fades
        CHECK(NumbersAtLeast(forever, h));
        CHECK(!NumbersAtLeast(h, forever));
        AmnennarNumbers slower = h;
        slower.trickleEveryMs = 30000;
        CHECK(!NumbersAtLeast(slower, h));
        AmnennarNumbers weaker = h;
        weaker.stormPct = 10.f;
        CHECK(!NumbersAtLeast(weaker, h));
        CHECK(LifeAtLeast(0, 20000) && LifeAtLeast(25000, 20000) && !LifeAtLeast(15000, 20000));
        CHECK(!LifeAtLeast(20000, 0) && LifeAtLeast(0, 0));
        // Rule 7: every warning at least the floor.
        CHECK(Tune::kNovaGlowMs >= Tune::kWarnFloorMs && Tune::kBlizzardWarnMs >= Tune::kWarnFloorMs);
        CHECK(Tune::kDecayWarnMs >= Tune::kWarnFloorMs && Tune::kShadowBoltCastMs >= Tune::kWarnFloorMs);
        CHECK(Tune::kFrostboltCastMs >= Tune::kWarnFloorMs && Tune::kVolleyCastMs >= Tune::kWarnFloorMs);
        // The storm walks at half a player's run; the spectres at a walk.
        CHECK(Tune::kStormSpeed == 3.5f && Tune::kSpectreSpeed < Tune::kStormSpeed);
    }

    void TestStagesAndMarks()
    {
        CHECK(StageFor(100.f) == Stage::Frost && StageFor(70.1f) == Stage::Frost);
        CHECK(StageFor(70.f) == Stage::FrostShadow && StageFor(55.1f) == Stage::FrostShadow);
        CHECK(StageFor(55.f) == Stage::Spectres && StageFor(30.1f) == Stage::Spectres);
        CHECK(StageFor(30.f) == Stage::MoreSpectres && StageFor(0.f) == Stage::MoreSpectres);
        CHECK(std::string(StageName(Stage::MoreSpectres)) == "more-spectres");
        CHECK(MarksDue(80.f, 0).empty());
        std::vector<HealthMark> const all = MarksDue(20.f, 0);      // a burst past every mark: all three, in order
        CHECK(all.size() == 3 && all[0] == MARK_70 && all[1] == MARK_55 && all[2] == MARK_30);
        std::vector<HealthMark> const rest = MarksDue(50.f, MARK_70);
        CHECK(rest.size() == 1 && rest[0] == MARK_55);
        CHECK(MarksDue(10.f, MARK_70 | MARK_55 | MARK_30).empty());
        AmnennarNumbers const h = NumbersFor(true);
        CHECK(SpectresAt(MARK_55, h) == 3 && SpectresAt(MARK_30, h) == 3 && SpectresAt(MARK_70, h) == 0);
    }

    void TestPicks()
    {
        std::vector<PlayerView> v(5);
        for (std::size_t i = 0; i < v.size(); ++i)
        {
            v[i].guid = i + 1;
            v[i].distYd = 10.f;
        }
        v[0].victim = true;         // the tank: never the storm's mark
        v[1].held = true;           // Frozen
        v[2].marked = true;         // already carries a storm
        v[3].distYd = 60.f;         // out of the room
        std::vector<std::size_t> const storm = StormCandidates(v, Tune::kCastRangeYd);
        CHECK(storm.size() == 1 && storm[0] == 4);
        v[4].alive = false;
        CHECK(StormCandidates(v, Tune::kCastRangeYd).empty());
        // Shadow Bolt: anyone alive in range, the tank included (rule 93).
        std::vector<std::size_t> const bolt = BoltCandidates(v, Tune::kCastRangeYd);
        CHECK(bolt.size() == 3 && bolt[0] == 0 && bolt[1] == 1 && bolt[2] == 2);
        // R-1-C M-1: a player on The Long Cold's climb is never a storm's mark nor a bolt's or the Volley's target.
        v[4].alive = true;
        CHECK(StormCandidates(v, Tune::kCastRangeYd).size() == 1);
        v[4].climbing = true;
        CHECK(StormCandidates(v, Tune::kCastRangeYd).empty());
        v[1].climbing = true;
        std::vector<std::size_t> const summitOnly = BoltCandidates(v, Tune::kCastRangeYd);
        CHECK(summitOnly.size() == 2 && summitOnly[0] == 0 && summitOnly[1] == 2);
    }

    // Rule 20 at the pinned basis (LS N8) and The Long Cold's caps (user ruling STAGE-D6H Q1 D).
    void TestHeroicPeaksAndCaps()
    {
        CHECK(kHeroicEffectiveDps == 1776);
        // Heroic 310,000 (CLEAR1 R1 A x1.5; was 205,000: 70% at 34.6 s, the kill at 115.4 s): 70% at 52.4 s, the kill
        // at 174.5 s at the basis. Bots measured about 4,000 effective (CLEAR1), so real kills are far shorter.
        CHECK(HeroicMsAt(205000, 30.f) == 34628);
        CHECK(HeroicMsAt(310000, 30.f) == 52364 && HeroicKillMs() == 174549);
        CHECK(HeroicStormsAt(9999) == 0 && HeroicStormsAt(10000) == 1 && HeroicStormsAt(30000) == 2);
        CHECK(HeroicDriftingStormsAt(23999) == 0 && HeroicDriftingStormsAt(24000) == 1);
        // At the kill: 9 storms made (10 ... 170 s), 8 past their chase; heroic's cap of 4 drifting (section 10
        // #49 B) ends the oldest: 4 drifting, 5 live.
        CHECK(HeroicDriftingStormsUncappedAt(HeroicKillMs()) == 8);
        CHECK(HeroicPeakLiveStorms() == 5 && HeroicPeakDriftingStorms() == 4);
        // Death and Decay: 37.6 s, then every 25 s, 22 s each (warning + life): never two at once.
        CHECK(HeroicPeakLiveDecays() == 1);
        CHECK(HeroicPeakLiveDecays(HeroicKillMs(), 0) == 5);           // never fading: one more every beat
        CHECK(HeroicPeakLiveDecays(HeroicKillMs(), 30000) == 2);
        // A cap of 0 is none; a cap holds at least the heroic's peak.
        CHECK(CapAtLeast(0, 9) && CapAtLeast(5, 5) && !CapAtLeast(4, 5));
        AmnennarNumbers h = NumbersFor(true);
        CHECK(h.maxLiveDecays == 0 && h.maxDriftingStorms == 4 && CapsAtLeastHeroic(h));
        CHECK(NumbersFor(false).maxDriftingStorms == 0);
        h.maxDriftingStorms = 3;
        CHECK(!CapsAtLeastHeroic(h));
        h.maxDriftingStorms = 4;
        h.maxLiveDecays = 1;
        CHECK(CapsAtLeastHeroic(h));
        // Section 10 #45 B: Frostbolt every 6 s (normal and heroic).
        CHECK(Tune::kFrostboltEveryMs == 6000);
        // The overflow a cap ends (the oldest first).
        CHECK(CapOverflow(4, 3) == 1 && CapOverflow(3, 3) == 0 && CapOverflow(9, 0) == 0 && CapOverflow(7, 5) == 2);
        // The summit's height band (F-1 QUEUE: about 2.5 yd; the ramp runs 2-6 yd below the summit).
        CHECK(Tune::kSummitZToleranceYd == 2.5f);
    }

    void TestLance()
    {
        CHECK(LanceFlightMs(0.f) == 0);
        CHECK(LanceFlightMs(19.f) == 500);
        CHECK(LanceFlightMs(38.f) == 1000);
        CHECK(LanceFlightMs(200.f) == Tune::kLanceLatestMs);
        // Judged inside the 3 s root at the farthest throw (ruling 23).
        CHECK(Tune::kLanceDelayMs + LanceFlightMs(500.f) < Tune::kFrozenMs);
    }

    void TestShadowTurnAndBeats()
    {
        std::vector<DecayView> d{ { Vec2{ 0.f, 0.f }, true }, { Vec2{ 30.f, 0.f }, false } };
        CHECK(InsideLiveDecay(Vec2{ 5.f, 0.f }, d, Tune::kDecayRadiusYd));
        CHECK(!InsideLiveDecay(Vec2{ 9.f, 0.f }, d, Tune::kDecayRadiusYd));
        CHECK(!InsideLiveDecay(Vec2{ 30.f, 0.f }, d, Tune::kDecayRadiusYd));      // not live yet
        CHECK(NextBeat(10000, 10000, 20000) == 30000);
        CHECK(NextBeat(10000, 75000, 20000) == 90000);                  // a long stall skips the missed beats
        CHECK(NextBeat(10000, 75000, 0) == 10000);
        CHECK(DecayStalkerLifeMs(20000) == 22000 && DecayStalkerLifeMs(0) == 0);
    }

    void TestFightSource()
    {
        std::string const text = ReadFile(SourceDir() / "boss_amnennar_the_coldbringer_rework.cpp");
        // Rule 86: every bar on the kit's latch, checked before the gate.
        CHECK(Has(text, "DungeonKit::BarLatch _bars"));
        CHECK(Has(text, "if (auto r = _bars.Check(me))"));
        CHECK(Has(text, "_bars.OnSpellCast(me, spell)") && Has(text, "_bars.OnSpellFailed(me, spell)"));
        for (char const* bar : { "victim, kFrostboltBar)", "target, kShadowBoltBar)", "nullptr, kVolleyBar)" })
            CHECK(Has(text, std::string("_bars.Start(me, ") + bar));
        // The spectres and storms ride the kit's Roamers; the spectre's own script is registered and passive.
        CHECK(Has(text, "DungeonKit::Roamers _spectres;") && Has(text, "DungeonKit::Roamers _storms;"));
        CHECK(Has(text, "RegisterDungeonReworkCreatureAI(npc_rfd_frost_spectre_rework, "
            "RazorfenDownsRework::kInstanceScriptName)"));
        CHECK(Has(text, "me->SetReactState(REACT_PASSIVE);"));
        // Spectres and stalkers are never zoned into the fight (BossAI::JustSummoned would zone them).
        CHECK(Has(text, "void JustSummoned(Creature* summon) override\n    {\n        summons.Summon(summon);\n    }"));
        // Bot shapes stay on the summit's floor (rule 14).
        CHECK(Has(text, ".Within(FloorBounds(SLOT_AMNENNAR))"));
        // The hold freezes the cast clock, not the fight's.
        std::size_t const update = text.find("void UpdateAI(",
            text.find("struct boss_amnennar_the_coldbringer_rework"));
        std::size_t const held = text.find("if (!_held)", update);
        std::size_t const fight = text.find("_fightMs += diff;", update);
        std::size_t const cast = text.find("_now += diff;", update);
        CHECK(update != std::string::npos && fight < held && held < cast);
        // Every exit lifts the hold, cancels the bars and the circles and despawns the roamers.
        std::size_t const cleanup = text.find("void Cleanup(bool won = false)");
        CHECK(cleanup != std::string::npos);
        std::string const body = text.substr(cleanup, text.find("DungeonKit::ArenaGuard _arena;", cleanup) - cleanup);
        for (char const* what : { "_package->OnEnd(*this, won);", "_held = false;", "_bars.Cancel(me);",
                 "_spectres.DespawnAll(me);", "_storms.DespawnAll(me);", "_summons.DespawnAll(me);",
                 "_arena.Reset();" })
            CHECK(Has(body, what));
        // The package hook order: OnEnd before the hold is lifted (AmnennarFight.h).
        CHECK(body.find("_package->OnEnd") < body.find("_held = false;"));
        // R-1-C M-1: his summit kit leaves The Long Cold's climbers alone (picks, the Volley, Frostbolt, Wrath, Death
        // and Decay), and every summit shape keeps the summit's height band and excludes the climb's aura.
        CHECK(Has(text, "v.climbing = OnClimb(p);"));
        CHECK(Has(text, "for (std::size_t i : BoltCandidates(views, Tune::kCastRangeYd))"));
        CHECK(!Has(text, "if (me->GetDistance(p) <= Tune::kCastRangeYd)"));
        CHECK(Has(text, "if (!victim || OnClimb(victim))"));
        CHECK(Has(text, "if (victim && _now >= _frostboltAt && OnClimb(victim))"));
        CHECK(Has(text, "me->IsWithinDist(victim, kWrathReachYd) && !OnClimb(victim)"));
        CHECK(Has(text, "ref.ZTolerance(Tune::kSummitZToleranceYd);"));
        CHECK(Has(text, ".ZTolerance(Tune::kSummitZToleranceYd).Tag(tag);"));
        CHECK(Has(text, "who.excludeAuras.push_back(aura);"));
        std::size_t summitShapes = 0;
        for (std::size_t at = text.find("SummitShape(ref);"); at != std::string::npos;
             at = text.find("SummitShape(ref);", at + 1))
            ++summitShapes;
        CHECK(summitShapes == 2);       // the Blizzard storm and Death and Decay (the novas set theirs in SpectreNova)
        // The Long Cold's caps: the oldest Death and Decay and the oldest drifting storm end.
        CHECK(Has(text, "CapOverflow(_decays.size() + 1, _numbers.maxLiveDecays)"));
        CHECK(Has(text, "CapOverflow(drifting.size(), _numbers.maxDriftingStorms)"));
        CHECK(Has(text, "        CapDriftingStorms();\n    }"));
        // No stray stock AI: the boss never calls the stock spells.
        for (char const* stock : { "12642", "15530", "13009", "15531" })
            CHECK(!Has(text, stock));
    }
}

int main()
{
    TestSliceAndTags();
    TestEntryAndKey();
    TestHealth();
    TestSource();
    TestSpellsAndTags();
    TestNumbers();
    TestStagesAndMarks();
    TestPicks();
    TestHeroicPeaksAndCaps();
    TestLance();
    TestShadowTurnAndBeats();
    TestFightSource();
    return Report("razorfen_downs_amnennar_test");
}
