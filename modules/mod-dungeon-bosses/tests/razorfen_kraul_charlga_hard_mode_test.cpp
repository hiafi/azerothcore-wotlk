// Host tests for CharlgaHardModeLogic.h (D8H, Our New Allies; WP-S0's stub test, D8H extended it): the slice, the
// slot, the stages and the hard mode health against Charlga's heroic (a hard mode matches or exceeds its heroic), the
// numbers over heroic, the tainted pool rule, the Risen's pool pick and kill order, Bloat, Rot and Festering Ground's
// cap, the vial's refusals against RazorfenKraulRework::VialArmAllowed, the tags against drill row 11, and source pins
// on charlga_hard_mode.cpp (NoAssist first in every add, the kit's latch, field and sets, the flag first in the vial,
// no loot bit in the package, the trigger vial told apart from the gear trinket of the same name).
#include "../src/RazorfenKraul/CharlgaHardModeLogic.h"
#include "check.h"
#include <cmath>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <string>

using namespace RazorfenKraulRework;

namespace
{
    namespace A = RazorfenKraulAllies;
    namespace C = RazorfenKraulCharlga;

    std::string ReadFile(std::filesystem::path const& path)
    {
        std::ifstream in(path);
        std::stringstream text;
        text << in.rdbuf();
        return text.str();
    }

    std::filesystem::path SourceDir()
    {
        return std::filesystem::path(__FILE__).parent_path().parent_path() / "src" / "RazorfenKraul";
    }

    std::size_t Count(std::string const& text, std::string const& what)
    {
        std::size_t n = 0;
        for (std::size_t at = text.find(what); at != std::string::npos; at = text.find(what, at + what.size()))
            ++n;
        return n;
    }

    bool Near(float a, float b)
    {
        return std::fabs(a - b) < 0.001f;
    }

    // The body of the first `struct <name>` (to the next top-level "};").
    std::string StructBody(std::string const& s, std::string const& name)
    {
        std::size_t const at = s.find("struct " + name);
        if (at == std::string::npos)
            return {};
        std::size_t const end = s.find("\n};", at);
        return s.substr(at, end == std::string::npos ? std::string::npos : end - at);
    }

    void TestSliceSlotHealth()
    {
        CHECK(kSpellsReservation.Contains(A::kSpellSlice.first));
        CHECK(kSpellsReservation.Contains(A::kSpellSlice.last));
        CHECK(A::kSpellSlice.first == kSpellsOurNewAllies.first);
        CHECK(A::kSpellSlice.last == kSpellsOurNewAllies.last);
        CHECK(A::kSpellsUsed <= A::kSpellSlice.Size());
        CHECK(A::SPELL_VIAL_USE == 220790 && A::SPELL_ROT == 220807);
        CHECK(A::kSlot == BOSS_OUR_NEW_ALLIES);
        CHECK(A::kStageFirst == 1 && A::kStageLast == 3 && A::kStageCrone == A::kStageLast);
        CHECK(Health::kOurNewAllies >= Health::kCharlga.heroic);
        CHECK(Health::kRisenCrone > 0);
        CHECK(Health::kRisenDeathsHead == 25000 && Health::kPlaguedAbomination == 150000);
        CHECK(A::NPC_RISEN == 301894 && A::NPC_ABOMINATION == 301895 && A::NPC_PATCH == 301897);
        // The trigger vial (a use item) is not the gear's hard mode trinket of the same name (gear HANDOFF risk 7).
        CHECK(A::ITEM_TRIGGER_VIAL == 70920);
        CHECK(A::DISPLAY_CRONE == 6120);
    }

    // s3.7 "Numbers over heroic" and the rule that a hard mode is at least its heroic on every value.
    void TestNumbers()
    {
        C::CharlgaNumbers const heroic = C::NumbersFor(true);
        C::CharlgaNumbers const hard = A::AlliesNumbers(heroic);
        CHECK(Near(hard.burnPct, std::max(heroic.burnPct, 3.f)));
        CHECK(Near(hard.boltPct, std::max(heroic.boltPct, 50.f)));
        CHECK(Near(hard.jumpPct, std::max(heroic.jumpPct, 50.f)));
        CHECK(Near(hard.purityPct, std::max(heroic.purityPct, 70.f)));
        CHECK(Near(hard.stirPct, std::max(heroic.stirPct, 60.f)));
        CHECK(hard.swollenCap == 0);
        // R-1-C m1: Festering Ground is D8's own stain tick (no zeroing at the rise): at least the stain's 20%
        CHECK(Near(hard.stainPct, std::max(heroic.stainPct, A::Tune::kFesterPct)) && hard.stainPct >= 20.f);
        CHECK(A::NumbersAtLeast(hard, heroic));
        CHECK(A::NumbersAtLeast(hard, C::NumbersFor(false)));
    }

    void TestStagesAndPools()
    {
        CHECK(A::StageFor(100.f, false) == A::kStageFirst);
        CHECK(A::StageFor(50.1f, false) == A::kStageFirst);
        CHECK(A::StageFor(50.f, false) == A::kStageAllies);
        CHECK(A::StageFor(1.f, false) == A::kStageAllies);
        CHECK(A::StageFor(100.f, true) == A::kStageCrone);
        // one pool in three tainted, stages 1 and 2; none in stage 3 (no pools at all)
        CHECK(!A::PoolTaintedAt(1, 1) && !A::PoolTaintedAt(1, 2) && A::PoolTaintedAt(1, 3));
        CHECK(A::PoolTaintedAt(2, 6) && !A::PoolTaintedAt(2, 7));
        CHECK(!A::PoolTaintedAt(3, 3) && !A::PoolTaintedAt(1, 0));
        CHECK(A::PoolsAt(1) && A::PoolsAt(2) && !A::PoolsAt(3));
    }

    void TestRisen()
    {
        using V = A::PoolView;
        // tainted first, then the nearest
        std::vector<V> pools{ { 1, { 5.f, 0.f }, false, false }, { 2, { 20.f, 0.f }, true, false },
            { 3, { 10.f, 0.f }, true, false } };
        CHECK(A::PickRisenPool(pools, { 0.f, 0.f }) == 3);
        pools[2].claimed = true;
        CHECK(A::PickRisenPool(pools, { 0.f, 0.f }) == 2);
        pools[1].claimed = true;
        CHECK(A::PickRisenPool(pools, { 0.f, 0.f }) == 1);       // an unclaimed pure one before a claimed tainted
        pools[0].claimed = true;
        CHECK(A::PickRisenPool(pools, { 0.f, 0.f }) == 3);       // all claimed: the nearest tainted
        CHECK(A::PickRisenPool({}, { 0.f, 0.f }) == 0);
        // the kill order: nearest its tainted pool, the other tainted-bound, then the rest
        std::vector<A::RisenView> risen{ { 1, true, true, 9.f }, { 2, true, true, 4.f }, { 3, true, false, 1.f },
            { 4, false, false, 0.f } };
        std::vector<std::int8_t> const ranks = A::RisenRanks(risen);
        CHECK(ranks.size() == 4);
        CHECK(ranks[1] == A::kRankRisenNearestTainted && ranks[0] == A::kRankRisenTainted);
        CHECK(ranks[2] == A::kRankRisenPure && ranks[3] == A::kRankRisenPure);
        CHECK(A::kRankAbominationTank > A::kRankAbomination);
        // the spawn ring: every point 14 to 20 yd from the pool
        std::size_t points = 0;
        for (Vec2 const& p : A::RisenRing({ 100.f, 100.f }, 0.3f))
        {
            float const d = std::hypot(p.x - 100.f, p.y - 100.f);
            CHECK(d >= A::Tune::kRisenSpawnMinYd - 0.01f && d <= A::Tune::kRisenSpawnMaxYd + 0.01f);
            ++points;
        }
        CHECK(points >= A::Tune::kRisenSpawnBearings);
        CHECK(A::Tune::kRisenDrinkMs >= kWarnFloorMs && A::Tune::kCleaveCastMs >= kWarnFloorMs);
    }

    void TestCrone()
    {
        CHECK(Near(A::BloatPct(0), 0.f) && Near(A::BloatPct(5), 15.f));
        CHECK(Near(A::RotTakenMult(0), 1.f) && Near(A::RotTakenMult(3), 1.3f));
        // Festering Ground: +1 yd every 10 s, capped at 8 yd (RB-60); a stain already past the cap keeps its size
        CHECK(Near(A::FesterRadius(3.f, 0), 3.f) && Near(A::FesterRadius(3.f, 2), 5.f));
        CHECK(Near(A::FesterRadius(3.f, 50), A::Tune::kFesterCapYd));
        CHECK(Near(A::FesterRadius(9.f, 3), 9.f));
        CHECK(A::Tune::kFesterCapYd == 8.f && A::Tune::kFesterEveryMs == 10000);
        CHECK(A::Tune::kFallMs < C::Tune::kFallSafetyMs);
    }

    // The vial's refusals: None exactly when VialArmAllowed holds (and the target is Charlga).
    void TestVial()
    {
        using namespace DungeonKit;
        std::uint32_t const states[] = { State::NotStarted, State::InProgress, State::Fail, State::Done,
            State::Special };
        std::uint32_t combos = 0;
        for (int isCharlga = 0; isCharlga < 2; ++isCharlga)
            for (int heroic = 0; heroic < 2; ++heroic)
                for (std::uint32_t flag = 0; flag < 2; ++flag)
                    for (std::uint32_t cs : states)
                        for (std::uint32_t as : states)
                            for (int bits = 0; bits < 16; ++bits)
                            {
                                bool const alive = bits & 1;
                                bool const inCombat = bits & 2;
                                bool const bot = bits & 4;
                                bool const userCombat = bits & 8;
                                A::VialRefusal const why = A::VialRefusalFor(isCharlga, heroic, flag, cs, as, alive,
                                    inCombat, bot, userCombat);
                                bool const allowed = isCharlga
                                    && VialArmAllowed(heroic, flag, cs, as, alive, inCombat, bot, userCombat);
                                CHECK((why == A::VialRefusal::None) == allowed);
                                ++combos;
                            }
        CHECK(combos == 2u * 2u * 2u * 5u * 5u * 16u);
        // every refusal has a line
        for (A::VialRefusal why : { A::VialRefusal::NotCharlga, A::VialRefusal::Bot, A::VialRefusal::NotHeroic,
            A::VialRefusal::Armed, A::VialRefusal::AlliesDone, A::VialRefusal::CharlgaBusy,
            A::VialRefusal::CharlgaDead, A::VialRefusal::CharlgaInCombat, A::VialRefusal::UserInCombat })
            CHECK(std::string(A::VialRefusalText(why)).size() > 0);
        // bots never trigger a hard mode, whatever else holds
        CHECK(A::VialRefusalFor(true, true, 0, State::NotStarted, State::NotStarted, true, false, true, false)
            == A::VialRefusal::Bot);
    }

    // Drill row 11 (G1, BM MechanicDrill.h kRfkTagHm*): the same numbers for the same mechanics (rule 29).
    void TestTags()
    {
        CHECK(A::TAG_HM_ABOM == 850 && A::TAG_HM_CLOUD == 851 && A::TAG_HM_WALKER == 852);
        CHECK(std::uint32_t(A::TAG_FESTER) == std::uint32_t(C::TAG_STAIN));
        std::set<std::uint32_t> seen;
        for (C::DrillTag const& t : A::kAlliesDrillTags)
        {
            CHECK(kDrillTagBlock.Contains(t.tag));
            CHECK(t.tag >= 850 && t.tag <= 859);
            CHECK(seen.insert(t.tag).second);
        }
        CHECK(!A::kAlliesDrillTags[0].live && A::kAlliesDrillTags[1].live && A::kAlliesDrillTags[2].live);
        for (C::DrillTag const& t : C::kCharlgaDrillTags)
            CHECK(seen.count(t.tag) == 0);
        for (std::uint32_t own : { std::uint32_t(A::TAG_PLAGUE_PATCH), std::uint32_t(A::TAG_ABOM_CLEAVE),
            std::uint32_t(A::TAG_BLOAT) })
        {
            CHECK(own >= 830 && own <= 849);
            CHECK(seen.count(own) == 0);
        }
        // the drill's cloud numbers (row 11: circle 8 persist tick=1000 pct=5 tankpct=5) and walker speed (crawl 2)
        CHECK(A::Tune::kCloudYd == 8.f && A::Tune::kCloudTickMs == 1000 && A::Tune::kCloudPct == 5.f);
        CHECK(A::Tune::kRisenSpeed == 2.f);
    }

    void TestSourcePins()
    {
        std::string const s = ReadFile(SourceDir() / "charlga_hard_mode.cpp");
        CHECK(!s.empty());
        // rule 29, LESSONS L1: every add calls NoAssist first in UpdateAI
        std::string const noAssist = "RazorfenKraulRework::NoAssist(me);";
        for (char const* name : { "npc_rfk_risen_deaths_head", "npc_rfk_plagued_abomination" })
        {
            std::string const body = StructBody(s, name);
            std::size_t const update = body.find("void UpdateAI(uint32 diff) override");
            CHECK(update != std::string::npos);
            if (update == std::string::npos)
                continue;
            std::size_t const brace = body.find('{', update);
            std::size_t const first = body.find_first_not_of(" \n", brace + 1);
            CHECK(body.compare(first, noAssist.size(), noAssist) == 0);
        }
        // the kit's pieces: the latch (no local latch), the sets, the Walker; rule 85 (R-1-C m1): no field of the
        // package's own: the patches go into D8's one field and Festering Ground grows D8's stains, so D8's park,
        // Purity's splash and the one CleanSpot see them; the stains' tick is never zeroed
        CHECK(Count(s, "DungeonKit::BarLatch _bars") == 2);
        CHECK(Count(s, "PuddleField _") == 0 && Count(s, "_field.") == 0);
        CHECK(Count(s, "RazorfenKraulKit::SummonSet _") >= 2);
        CHECK(Count(s, "RazorfenKraulKit::Walker _walker") == 1);
        CHECK(Count(s, "fight.GrowStains(Tune::kFesterGrowYd, Tune::kFesterCapYd)") == 1);
        CHECK(Count(s, "fight.AddFloorPatch(at, patch)") == 1);
        CHECK(Count(s, "stainPct = 0") == 0 && Count(s, "RefreshClean") == 0);
        CHECK(Count(s, "PoolSpot(CharlgaFight& fight") == 0);   // D8's PickPoolSpot sees every hazard itself
        // the flag first in the vial (rule 98), then her drink and the line
        std::size_t const arm = s.find("instance->SetData(DATA_HARD_MODE_ARM, 1);");
        std::size_t const drink = s.find("charlga->CastSpell(charlga, SPELL_VIAL_DRINK_LOOK, true);");
        std::size_t const talk = s.find("Talk(RazorfenKraulCharlga::TEXT_ALLIES)");
        CHECK(arm != std::string::npos && drink != std::string::npos && talk != std::string::npos);
        CHECK(arm < drink && drink < talk);
        CHECK(Count(s, "IsBotPlayer(user)") == 1);
        // the loot bit is the instance's at the pull (s3.2 item 3): the package never touches it
        CHECK(Count(s, "SetHardModeLoot") == 0 && Count(s, "LootBit") == 0);
        CHECK(Count(s, "SetData(DATA_HARD_MODE_PULL") == 0);
        CHECK(Count(s, "void JustDied") == 2);                  // the two adds only (no package death hook)
        // every hook the package needs is D8's (no edit to D8's file)
        CHECK(Count(s, "RegisterCharlgaHardMode(") == 1);
        CHECK(Count(s, "fight.Rise(Health::kRisenCrone, DISPLAY_CRONE)") == 1);
        // the three AIs and the vial's script are registered (bound by charlga_hard_mode.py)
        CHECK(Count(s, "RegisterDungeonReworkCreatureAI(npc_rfk_risen_deaths_head,") == 1);
        CHECK(Count(s, "RegisterDungeonReworkCreatureAI(npc_rfk_plagued_abomination,") == 1);
        CHECK(Count(s, "RegisterDungeonReworkCreatureAI(npc_rfk_plague_patch,") == 1);
        CHECK(Count(s, "RegisterSpellScript(spell_rfk_vial_of_tainted_blood)") == 1);
        // the trigger vial is named as the trigger, never as the gear trinket
        CHECK(Count(s, "trigger Vial of Tainted Blood") >= 1);
        // D8's file names the hard mode only through its hooks
        std::string const d8 = ReadFile(SourceDir() / "boss_charlga_razorflank_rework.cpp");
        CHECK(!d8.empty());
        CHECK(Count(d8, "class OurNewAllies") == 0 && Count(d8, "npc_rfk_risen_deaths_head") == 0);
    }
}

int main()
{
    TestSliceSlotHealth();
    TestNumbers();
    TestStagesAndPools();
    TestRisen();
    TestCrone();
    TestVial();
    TestTags();
    TestSourcePins();
    return Report("razorfen_kraul_charlga_hard_mode_test");
}
