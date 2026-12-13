// Host tests for GluttonLogic.h and boss_glutton_rework.cpp (D4, Glutton): the spell slice and the tag block (G1's
// numbers in BM MechanicDrill.h when its source is on hand), the entry and the key, the health against the
// HealthModifier, the kinds and what each gives, the bots' ranking, the corpse layout (heroic twins beside their pair),
// the random kind order and the repeats, the eaten menu in turn with its second helpings, the bots' park pick, Bile's
// dissolve reach, the cadences and the numbers, the rule 20 timeline, and the source rules of the boss file.
#include "../src/RazorfenDowns/GluttonLogic.h"
#include "check.h"
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <regex>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

using namespace Glutton;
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

    bool Near(float a, float b, float eps = 1e-3f)
    {
        return std::fabs(a - b) <= eps;
    }

    // BM's MechanicDrill.h: BM_SRC, else the module beside this one (modules/mod-boss-mechanics/src).
    std::filesystem::path DrillHeader()
    {
        if (char const* bm = std::getenv("BM_SRC"))
            return std::filesystem::path(bm) / "MechanicDrill.h";
        return std::filesystem::path(__FILE__).parent_path().parent_path().parent_path() / "mod-boss-mechanics"
            / "src" / "MechanicDrill.h";
    }

    void TestSliceAndTags()
    {
        CHECK(kSpellSlice.first == 221820 && kSpellSlice.last == 221879);
        CHECK(R::kSpellsReservation.Contains(kSpellSlice.first) && R::kSpellsReservation.Contains(kSpellSlice.last));
        CHECK(kSpellsUsed <= kSpellSlice.Size());
        CHECK(SPELL_DISEASE_CLOUD_LOOK == 221820 && SPELL_BILE_MARK == 221838 && kSpellsUsed == 19);
        CHECK(kTagBlock.first == 1120 && kTagBlock.last == 1139);
        CHECK(R::kDrillTagBlock.Contains(kTagBlock.first) && R::kDrillTagBlock.Contains(kTagBlock.last));
        CHECK(R::kDrillTagsGlutton.first == kTagBlock.first && R::kDrillTagsGlutton.last == kTagBlock.last);
        CHECK(Tune::kWarnFloorMs >= 1500);

        std::set<std::uint32_t> seen;
        for (DrillTag const& t : kDrillTags)
        {
            CHECK(kTagBlock.Contains(t.tag));
            CHECK(seen.insert(t.tag).second);
        }
        // The drill-only rows: a live corpse is a creature (1120), the live Bile has no judged drop (1123).
        for (DrillTag const& t : kDrillTags)
            CHECK(t.live == (t.tag != TAG_CORPSE && t.tag != TAG_BILE_JUDGE));

        std::filesystem::path const drill = DrillHeader();
        if (std::filesystem::exists(drill))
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
        else
            std::printf("razorfen_downs_glutton_test: no MechanicDrill.h at %s (tag parity skipped)\n",
                drill.string().c_str());
    }

    void TestEntryAndKey()
    {
        CHECK(kSlot == R::SLOT_GLUTTON && kSlot == 2);
        CHECK(std::string(kKey) == R::kBossKeys[kSlot]);
        CHECK(kEntry == 8567);
        CHECK(NPC_CORPSE_QUILGUARD == 301982 && NPC_CORPSE_BOAR == 301986 && NPC_GLUTTON_BILE_STALKER == 301987);
        CHECK(R::kCreaturesGlutton.Contains(NPC_CORPSE_QUILGUARD)
            && R::kCreaturesGlutton.Contains(NPC_GLUTTON_BILE_STALKER));
    }

    void TestHealth()
    {
        // Built health = ceil(basehp0 x HealthModifier): within 5 of the section 3.6 normal number.
        double const built = std::ceil(double(R::kBaseHealthWarrior37) * double(R::HealthModifier::kGlutton) - 1e-6);
        CHECK(built >= double(R::Health::kGlutton.normal));
        CHECK(built <= double(R::Health::kGlutton.normal) + 5.0);
        CHECK(Tune::kHealth.normal == R::Health::kGlutton.normal && Tune::kHealth.heroic == R::Health::kGlutton.heroic);
    }

    void TestKinds()
    {
        // S: Quilguard Gore, Frostweaver Frost Breath, Tomb Fiend Venom Spit, Ghoul Ravenous, Boar Thick Hide.
        CHECK(GainOf(CorpseKind::Quilguard) == Gain::Gore);
        CHECK(GainOf(CorpseKind::Frostweaver) == Gain::FrostBreath);
        CHECK(GainOf(CorpseKind::TombFiend) == Gain::VenomSpit);
        CHECK(GainOf(CorpseKind::Ghoul) == Gain::Ravenous);
        CHECK(GainOf(CorpseKind::Boar) == Gain::ThickHide);
        CHECK(IsActive(Gain::Gore) && IsActive(Gain::FrostBreath) && IsActive(Gain::VenomSpit));
        CHECK(!IsActive(Gain::Ravenous) && !IsActive(Gain::ThickHide));
        std::set<std::uint8_t> texts;
        for (std::uint8_t k = 0; k < kKindCount; ++k)
        {
            CorpseKind const kind = CorpseKind(k);
            CHECK(KindOfEntry(CorpseEntry(kind)) == kind);
            CHECK(MealText(kind) >= TEXT_EAT_QUILGUARD && MealText(kind) <= TEXT_EAT_BOAR);
            texts.insert(MealText(kind));
        }
        CHECK(texts.size() == kKindCount);
        CHECK(!KindOfEntry(NPC_GLUTTON_BILE_STALKER) && !KindOfEntry(kEntry));
        // S Bots: Quilguard, Tomb Fiend, Frostweaver first; Ghoul and Boar to be spoiled.
        CHECK(BotRank(CorpseKind::Quilguard) < BotRank(CorpseKind::TombFiend));
        CHECK(BotRank(CorpseKind::TombFiend) < BotRank(CorpseKind::Frostweaver));
        CHECK(BotRank(CorpseKind::Frostweaver) < BotRank(CorpseKind::Ghoul));
        CHECK(BotRank(CorpseKind::Ghoul) < BotRank(CorpseKind::Boar));
        for (std::uint8_t k = 0; k < kKindCount; ++k)
            CHECK(ToSpoil(CorpseKind(k)) == !IsActive(GainOf(CorpseKind(k))));
    }

    void TestKindOrderAndRepeats()
    {
        // Every one of the 120 permutations is reached by exactly one cell of the draw grid (uniform).
        std::set<std::array<std::uint8_t, kKindCount>> perms;
        for (int a = 0; a < 5; ++a)
            for (int b = 0; b < 4; ++b)
                for (int c = 0; c < 3; ++c)
                    for (int d = 0; d < 2; ++d)
                    {
                        std::array<float, kKindCount - 1> const u{ { (a + 0.5f) / 5.f, (b + 0.5f) / 4.f,
                            (c + 0.5f) / 3.f, (d + 0.5f) / 2.f } };
                        std::array<std::uint8_t, kKindCount> const order = KindOrder(u);
                        std::set<std::uint8_t> const kinds(order.begin(), order.end());
                        CHECK(kinds.size() == kKindCount && *kinds.rbegin() == kKindCount - 1);
                        perms.insert(order);
                    }
        CHECK(perms.size() == 120);
        // Edge draws stay in range.
        std::array<std::uint8_t, kKindCount> const edge = KindOrder({ { 1.f, 1.f, 1.f, 1.f } });
        CHECK(std::set<std::uint8_t>(edge.begin(), edge.end()).size() == kKindCount);

        // The two repeats: always two different kinds; the grid reaches each of the ten pairs twice.
        std::vector<int> pairs(25, 0);
        for (int a = 0; a < 5; ++a)
            for (int b = 0; b < 4; ++b)
            {
                std::array<std::uint8_t, 2> const r = Repeats((a + 0.5f) / 5.f, (b + 0.5f) / 4.f);
                CHECK(r[0] != r[1] && r[0] < kKindCount && r[1] < kKindCount);
                ++pairs[std::min(r[0], r[1]) * 5 + std::max(r[0], r[1])];
            }
        int reached = 0;
        for (int i = 0; i < 25; ++i)
            if (pairs[i])
            {
                ++reached;
                CHECK(pairs[i] == 2);
            }
        CHECK(reached == 10);
        std::array<std::uint8_t, 2> const top = Repeats(1.f, 1.f);
        CHECK(top[0] != top[1]);
    }

    void TestLayout()
    {
        std::array<std::uint8_t, kKindCount> const order{ { 3, 0, 4, 1, 2 } };
        std::array<std::uint8_t, 2> const repeats{ { 4, 2 } };
        std::vector<CorpseCell> const normal = Layout(false, order, repeats);
        CHECK(normal.size() == 5);
        for (std::size_t i = 0; i < normal.size(); ++i)
        {
            CHECK(std::uint8_t(normal[i].kind) == order[i]);
            CHECK(!normal[i].twin);
            CHECK(Near(normal[i].at.x, R::kGluttonCorpses[i].x) && Near(normal[i].at.y, R::kGluttonCorpses[i].y));
        }
        // Heroic: seven, the two repeats lying kTwinOffsetYd beside the cell of their kind (s7 #24 B).
        std::vector<CorpseCell> const heroic = Layout(true, order, repeats);
        CHECK(heroic.size() == 7);
        auto in = [](Point3 const& p) { return R::ArenaFor(R::SLOT_GLUTTON).Contains(p.XY(), p.z); };
        for (std::size_t i = 0; i < 5; ++i)
            CHECK(!heroic[i].twin && in(heroic[i].at));
        for (std::size_t i = 5; i < 7; ++i)
        {
            CorpseCell const& t = heroic[i];
            CHECK(t.twin);
            CHECK(std::uint8_t(t.kind) == repeats[i - 5]);
            CHECK(in(t.at));
            bool beside = false;
            for (std::size_t j = 0; j < 5; ++j)
                if (heroic[j].kind == t.kind)
                    beside = Near(DungeonKit::Distance(heroic[j].at.XY(), t.at.XY()), Tune::kTwinOffsetYd, 0.01f);
            CHECK(beside);
        }
        // The twins of every cell stay in the hall's box (the floor itself is NAVMESH 5.5's; unverified in game).
        for (Point3 const& cell : R::kGluttonCorpses)
            CHECK(in(TwinSpot(cell)));
        // About 12 yd apart along the hall (S), the tip's last cell closer (NAVMESH 5.5).
        for (std::size_t i = 1; i < R::kGluttonCorpses.size(); ++i)
        {
            float const yd = DungeonKit::Distance(R::kGluttonCorpses[i - 1].XY(), R::kGluttonCorpses[i].XY());
            CHECK(yd >= 5.f && yd <= 13.f);
        }
    }

    void TestMenu()
    {
        Menu m;
        CHECK(m.Empty() && !m.Peek());
        CHECK(m.Eat(CorpseKind::Ghoul) == 1);           // a passive: no turn
        CHECK(m.Empty() && m.Helpings(Gain::Ravenous) == 1);
        CHECK(m.Eat(CorpseKind::Quilguard) == 1);
        CHECK(m.Eat(CorpseKind::TombFiend) == 1);
        CHECK(m.Actives() == 2);
        CHECK(m.Peek() == Gain::Gore);
        m.Advance();
        CHECK(m.Peek() == Gain::VenomSpit);
        m.Advance();
        CHECK(m.Peek() == Gain::Gore);                  // in turn, in the order eaten
        CHECK(m.Eat(CorpseKind::Quilguard) == 2);       // a second helping: no new turn
        CHECK(m.Actives() == 2 && m.Helpings(Gain::Gore) == 2);
        CHECK(m.Eat(CorpseKind::Frostweaver) == 1);
        CHECK(m.Actives() == 3);
        m.Advance();
        m.Advance();
        CHECK(m.Peek() == Gain::FrostBreath);
        m.Reset();
        CHECK(m.Empty() && m.Helpings(Gain::Gore) == 0 && !m.Peek());
        // The helpings' effects (S heroic: two Gores, two Venom Spit volleys, a wider Frost Breath).
        CHECK(GoreCount(1) == 1 && GoreCount(2) == 2 && GoreCount(0) == 1);
        CHECK(SpitVolleys(1) == 1 && SpitVolleys(2) == 2);
        CHECK(Near(BreathDeg(1), 60.f) && Near(BreathDeg(2), 90.f));
        CHECK(Tune::kSpitPerVolley * SpitVolleys(2) == 4);     // the digest: 2, heroic 4 with a second helping
    }

    void TestBestCorpse()
    {
        using RazorfenDownsKit::FoodView;
        Vec2 const from{ 0.f, 0.f };
        std::vector<FoodView> foods{
            { 1, { 2.f, 0.f }, 0.f, BotRank(CorpseKind::Boar), true },
            { 2, { 20.f, 0.f }, 0.f, BotRank(CorpseKind::Frostweaver), true },
            { 3, { 10.f, 0.f }, 0.f, BotRank(CorpseKind::Quilguard), false },
            { 4, { 30.f, 0.f }, 0.f, BotRank(CorpseKind::TombFiend), true },
        };
        // The park: rank first (Tomb Fiend over Frostweaver; the gone Quilguard is skipped), whatever the distance.
        CHECK(BestCorpse(foods, from) == std::size_t(3));
        // The meal: the nearest, whatever the rank (rule 117).
        CHECK(RazorfenDownsKit::PickFood(foods, from) == std::size_t(0));
        // Same rank: the nearer, then the lower guid within the tie.
        std::vector<FoodView> same{
            { 9, { 10.f, 0.f }, 0.f, 1, true },
            { 8, { 5.f, 0.f }, 0.f, 1, true },
            { 7, { 5.05f, 0.f }, 0.f, 1, true },
        };
        CHECK(BestCorpse(same, from) == std::size_t(2));
        std::vector<FoodView> none{ { 1, { 1.f, 0.f }, 0.f, 0, false } };
        CHECK(!BestCorpse(none, from));
    }

    void TestBile()
    {
        CHECK(Dissolves({ 0.f, 0.f }, { 4.5f, 0.f }));
        CHECK(!Dissolves({ 0.f, 0.f }, { 4.6f, 0.f }));
        CHECK(Near(Tune::kBileRadiusYd, 4.f) && Tune::kBileCarryMs == 2000);
        CHECK(Tune::kBileCarryMs >= Tune::kWarnFloorMs);
        CHECK(Tune::kBileFirstMs == 10000 && Tune::kBileEveryMs(false) == 15000 && Tune::kBileEveryMs(true) == 12000);
        CHECK(Near(Tune::kBilePct(false), 30.f) && Near(Tune::kBilePct(true), 50.f));
        CHECK(Near(Tune::kPoolPct, 2.f) && Tune::kPoolTickMs == 1000);
        // The pools last the fight and stay few (S: six pools are 300 of the hall's 1,350 sq yd).
        CHECK(Tune::kPoolLifeMs >= kSimCapMs && Tune::kPoolCap >= 6);
        // The bots' carrier stands on a corpse to spoil (inside the dissolve reach) and lands clear of a keeper.
        CHECK(Dissolves({ 0.f, 0.f }, { Tune::kBilePreferYd, 0.f }));
        CHECK(!Dissolves({ 0.f, 0.f }, { Tune::kBileAvoidYd + 0.05f, 0.f }));
    }

    void TestCadence()
    {
        CHECK(Tune::kFeedFirstMs == 22000 && Tune::kFeedWarnMs == 3000 && Tune::kMealMs == 4000);
        CHECK(FeedEveryMs(false, false) == 25000 && FeedEveryMs(true, false) == 18000);
        CHECK(FeedEveryMs(false, true) == 12000 && FeedEveryMs(true, true) == 9000);
        CHECK(VeryHungry(20.f) && VeryHungry(5.f) && !VeryHungry(20.5f));
        CHECK(NextDue(22000, 25000, 22000) == 47000);
        CHECK(NextDue(22000, 25000, 60000) == 72500);     // a late beat does not double up
        CHECK(Tune::kAbilityEveryMs(false) == 8000 && Tune::kAbilityEveryMs(true) == 6000);
        CHECK(Near(Tune::kAbilityPct(false), 30.f) && Near(Tune::kAbilityPct(true), 50.f));
        CHECK(Tune::kAbilityWarnMs == 2000 && Tune::kAbilityWarnMs >= Tune::kWarnFloorMs);
        CHECK(Tune::kFeedWarnMs >= Tune::kWarnFloorMs);
        CHECK(Near(Tune::kMealHealPct, 5.f) && Near(Tune::kBiteHealPct, 5.f));
        CHECK(Near(BitePct(false), 40.f) && Near(BitePct(true), 80.f));
        CHECK(Tune::kFattenedPct == 10 && Tune::kFattenedMaxStacks == 255);     // ruling 20: no cap
        CHECK(Near(FattenedScale(0), 1.f) && Near(FattenedScale(5), 1.2f));
        CHECK(Near(FattenedScale(8), Tune::kFattenedScaleMax) && Near(FattenedScale(200), Tune::kFattenedScaleMax));
        CHECK(Tune::kRavenousPct == 30 && Tune::kThickHidePct == 15);
        CHECK(Near(Tune::kCloudYd, 5.f) && Tune::kCloudTickMs == 3000 && Near(Tune::kCloudPct, 1.f));
        CHECK(Near(Tune::kGoreWidthYd, 4.f) && Near(Tune::kBreathYd, 15.f) && Near(Tune::kSpitRadiusYd, 5.f));
        CHECK(Tune::kBreathCastMs >= Tune::kWarnFloorMs);
        CHECK(Tune::kParkLeadMs == 0);          // rule 117: the park from the emote (designer question 2)
        CHECK(!Tune::kCorpsesDieOnSpawn);       // s7 #32 A: stand state DEAD first, the fallback ready
    }

    void TestTimeline()
    {
        // Rule 20 (HANDOFF s3.6): 600 a DPS bot, group 2,220, about 1,776 effective; heroic 240,000 (CLEAR1 R1 A x1.5,
        // user 2026-12-13; was 160,000, before that 205,000) and seven corpses.
        Timeline const h = Simulate(true, double(Tune::kHealth.heroic), 1776.0, 7);
        std::printf("razorfen_downs_glutton_test: heroic %u at 1776: kill %u ms, feeds %u, meals %u, bites %u, "
            "VERY hungry at %u ms\n", Tune::kHealth.heroic, h.killMs, h.feeds, h.meals, h.bites, h.veryHungryMs);
        CHECK(h.killMs > 0);
        CHECK(h.meals <= 7 && h.feeds == h.meals + h.bites);
        // At the old basis 240,000 takes 250 s and ten bites (160,000 was 122 s, none). CLEAR1 R1 A raised it because
        // bots measured about 4,000 effective (tr-20261213-202326-2: 160,000 in about 40 s), so the heroic is pinned
        // at the measured throughput: done before any bite.
        CHECK(h.killMs >= 245000 && h.killMs <= 255000 && h.meals == 7 && h.bites == 10);
        Timeline const m = Simulate(true, double(Tune::kHealth.heroic), 4000.0, 7);
        std::printf("razorfen_downs_glutton_test: heroic %u at 4000: kill %u ms, feeds %u, meals %u, bites %u\n",
            Tune::kHealth.heroic, m.killMs, m.feeds, m.meals, m.bites);
        CHECK(m.killMs > 0 && m.meals <= 7 && m.bites == 0);
        Timeline const n = Simulate(false, double(Tune::kHealth.normal), 831.0, 5);
        std::printf("razorfen_downs_glutton_test: normal %u at 831: kill %u ms, feeds %u, meals %u, bites %u, "
            "VERY hungry at %u ms\n", Tune::kHealth.normal, n.killMs, n.feeds, n.meals, n.bites, n.veryHungryMs);
        CHECK(n.killMs >= 225000 && n.killMs <= 240000 && n.meals == 5);
        // The spec's normal (62,000 at its 944 x 0.88): about 85 s, three meals.
        Timeline const s = Simulate(false, 62000.0, 944.0 * 0.88, 5);
        std::printf("razorfen_downs_glutton_test: spec normal 62000 at 831: kill %u ms, meals %u\n", s.killMs,
            s.meals);
        CHECK(s.killMs >= 80000 && s.killMs <= 95000 && s.meals == 3);
        // The first feed lands at the emote + 3 s (25 s).
        CHECK(Simulate(false, 1000.0, 1.0, 5).killMs == 0);
        Timeline const first = Simulate(false, 26000.0, 1000.0, 5);
        CHECK(first.feeds == 1 && first.meals == 1 && first.killMs > 25000);
    }

    void TestSource()
    {
        std::string const text = ReadFile(SourceDir() / "boss_glutton_rework.cpp");
        CHECK(!text.empty());
        std::size_t const update = text.find("void UpdateAI(", text.find("struct boss_glutton_rework : public"));
        std::size_t const noAssist = text.find("RazorfenDownsRework::NoAssist(me);", update);
        std::size_t const victim = text.find("UpdateVictim()", update);
        CHECK(update != std::string::npos && noAssist != std::string::npos && victim != std::string::npos);
        CHECK(noAssist < victim);
        CHECK(Has(text, "RegisterDungeonReworkCreatureAI(boss_glutton_rework, "
            "RazorfenDownsRework::kInstanceScriptName)"));
        CHECK(Has(text, "RazorfenDownsTest::RegisterBoss(kKey, TestCommands())"));
        CHECK(Has(text, "_arena(ArenaFor(SLOT_GLUTTON), LeashOptions(kKey))"));
        CHECK(Has(text, "OnBossPull(me, kKey"));
        CHECK(Has(text, "void AddSC_boss_glutton_rework()"));

        // The corpses (s7 #32 A): stand state DEAD, the fallback ready; scenery, never zoned in (rules 116, 117).
        CHECK(Has(text, "SetStandState(UNIT_STAND_STATE_DEAD)"));
        CHECK(Has(text, "SetCorpseDelay(Tune::kCorpseKeepSec)") && Has(text, "KillSelf(false)"));
        CHECK(Has(text, "void JustSummoned(Creature* /*summon*/) override\n    {\n    }"));
        // Rule 116's one field is _leftovers plus _corpses, both emptied on reset; no unread cover field (R-1-B N2).
        CHECK(Has(text, "_leftovers.DespawnAll(me)") && Has(text, "_corpses.clear()"));
        CHECK(!Has(text, "CleanSpot") && !Has(text, "_clean."));
        // Feeding through S0's kit (P6, P7, P8).
        CHECK(Has(text, "RazorfenDownsKit::PickFood(views"));
        CHECK(Has(text, "RazorfenDownsKit::PickFood(views, from)")
            && Has(text, "Vec2 const from = MealPickFrom(DungeonKit::PlaneOf(me), park, victim);"));
        CHECK(Has(text, "std::optional<Vec2> const park = _parkAt;\n        CancelPark();"));
        CHECK(Has(text, "_feast.Begin(me, food"));
        CHECK(Has(text, "ref.Park(me).NoTelegraph().Eligible(tankOnly).Within(Bounds()).Tag(TAG_PARK)"));
        CHECK(Has(text, "RazorfenDownsKit::PreHeal(me, SPELL_ON_THE_MENU, Tune::kPreHealPct)"));
        CHECK(Has(text, "RazorfenDownsKit::ClearPreHeal(me, SPELL_ON_THE_MENU)"));
        // Bile (s7 #11 A): the carried circle, then a persistent pool the bots may cross.
        CHECK(Has(text, "RazorfenDownsKit::CarriedDrop(me, target, spec)"));
        CHECK(Has(text, "Spell(SPELL_BILE_POOL_HIT).Crossable()"));
        // Frost Breath spares his target; every random pick includes the tank (s7 #34 A).
        CHECK(Has(text, "BossMechanics::TankExempt::Yes"));
        CHECK(Has(text, "RandomPlayer(me)") && Has(text, "RandomPlayerRule()"));
        // Rule 86: the bar latch at every call site.
        CHECK(Has(text, "_bars.Check(me)") && Has(text, "_bars.OnSpellCast(me, spell)"));
        CHECK(Has(text, "_bars.OnSpellFailed(me, spell)") && Has(text, "_bars.Cancel(me)"));
        // Gore is the kit's lane charge, stopped on every exit.
        CHECK(Has(text, "_charge.MovementInform(type, id)") && Has(text, "_charge.Stop(me)"));
        // A landing from an older pull is dropped.
        CHECK(Has(text, "ai->_generation == gen"));
    }
    // R-1-B M2: the park circle on any cell (or heroic twin) lies nearer that cell than every other cell or twin that
    // can hold a different kind (a cell and its own twin share the kind), so PickMeal (the nearest corpse) eats the
    // corpse the bots parked on. Sampled on the circle's rim and center.
    void TestParkCircles()
    {
        std::vector<std::pair<std::size_t, Point3>> spots;
        for (std::size_t i = 0; i < R::kGluttonCorpses.size(); ++i)
        {
            spots.push_back({ i, R::kGluttonCorpses[i] });
            spots.push_back({ i, TwinSpot(R::kGluttonCorpses[i]) });
        }
        for (auto const& [owner, at] : spots)
            for (int step = 0; step <= 36; ++step)
            {
                float const a = float(step) * DungeonKit::kPi / 18.f;
                float const r = step == 36 ? 0.f : Tune::kParkRadiusYd;
                Vec2 const p{ at.x + r * std::cos(a), at.y + r * std::sin(a) };
                float const own = DungeonKit::Distance(p, at.XY());
                for (auto const& [other, there] : spots)
                    if (other != owner)
                        CHECK(own < DungeonKit::Distance(p, there.XY()));
            }
        CHECK(Tune::kParkRadiusYd >= 2.f && Tune::kParkRadiusYd <= 2.5f);
    }

    // RF-1 m3: the pick measures from the parked tank, not from him. Heroic layout (every cell and twin a food, each
    // the park in turn), the tank anywhere in the circle, Glutton 3-5 yd off the tank in any direction: the pick is
    // always the parked cell (or its same-kind twin). Measured from him it is not, for some offset (the bug).
    void TestMealPickFromPark()
    {
        using RazorfenDownsKit::FoodView;
        std::array<std::uint8_t, kKindCount> const order{ { 3, 0, 4, 1, 2 } };
        std::array<std::uint8_t, 2> const repeats{ { 4, 2 } };
        std::vector<CorpseCell> const cells = Layout(true, order, repeats);
        std::vector<FoodView> foods;
        for (std::size_t i = 0; i < cells.size(); ++i)
            foods.push_back({ i + 1, cells[i].at.XY(), cells[i].at.z, BotRank(cells[i].kind), true });
        bool bossPickWrong = false;
        for (std::size_t parked = 0; parked < cells.size(); ++parked)
        {
            Vec2 const park = cells[parked].at.XY();
            for (int ts = 0; ts <= 8; ++ts)
            {
                float const ta = float(ts) * DungeonKit::kPi / 4.f;
                float const tr = ts == 8 ? 0.f : Tune::kParkRadiusYd - 0.01f;      // the rim, inside
                Vec2 const tank{ park.x + tr * std::cos(ta), park.y + tr * std::sin(ta) };
                for (float off : { 3.f, 4.f, 5.f })
                    for (int bs = 0; bs < 16; ++bs)
                    {
                        float const ba = float(bs) * DungeonKit::kPi / 8.f;
                        Vec2 const boss{ tank.x + off * std::cos(ba), tank.y + off * std::sin(ba) };
                        std::optional<std::size_t> const pick =
                            RazorfenDownsKit::PickFood(foods, MealPickFrom(boss, park, tank));
                        CHECK(pick && cells[*pick].kind == cells[parked].kind);
                        std::optional<std::size_t> const old = RazorfenDownsKit::PickFood(foods, boss);
                        if (old && cells[*old].kind != cells[parked].kind)
                            bossPickWrong = true;
                    }
            }
        }
        CHECK(bossPickWrong);
        // No park, or his victim outside the circle: from him (rule 117).
        Vec2 const boss{ 1.f, 2.f };
        Vec2 const park = cells[0].at.XY();
        Vec2 const off{ park.x + Tune::kParkRadiusYd + 0.2f, park.y };
        CHECK(Near(MealPickFrom(boss, std::nullopt, park).x, boss.x));
        CHECK(Near(MealPickFrom(boss, park, std::nullopt).y, boss.y));
        CHECK(Near(MealPickFrom(boss, park, off).x, boss.x));
        CHECK(Near(MealPickFrom(boss, park, park).x, park.x) && Near(MealPickFrom(boss, park, park).y, park.y));
    }
}

int main()
{
    TestSliceAndTags();
    TestEntryAndKey();
    TestHealth();
    TestKinds();
    TestKindOrderAndRepeats();
    TestLayout();
    TestMenu();
    TestBestCorpse();
    TestBile();
    TestCadence();
    TestTimeline();
    TestSource();
    TestParkCircles();
    TestMealPickFromPark();
    return Report("razorfen_downs_glutton_test");
}
