// Host tests for VyletongueLogic.h and boss_lord_vyletongue_rework.cpp (D3, Lord Vyletongue): the spell slice, the
// tag block and the creature slice, the entry and the key, the health against the HealthModifier, the stub's source
// rules (NoAssist before UpdateVictim, the arena guard, the registration), and D3's own rules: the spec's numbers, the
// timeline (no Vanish inside a Barrage bar), the Choking clock, heroic Ambush against the bots' claim window, the
// image cap, the Barrage shelter count, the Vanish triple, the rule 20 budget and the engine half's source pins.
#include "../src/Maraudon/VyletongueLogic.h"
#include "check.h"
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <vector>

using namespace Vyletongue;
namespace R = MaraudonRework;

namespace
{
    std::filesystem::path SourceDir()
    {
        return std::filesystem::path(__FILE__).parent_path().parent_path() / "src" / "Maraudon";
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

    std::size_t Count(std::string const& text, std::string const& what)
    {
        std::size_t n = 0;
        for (std::size_t at = text.find(what); at != std::string::npos; at = text.find(what, at + 1))
            ++n;
        return n;
    }

    bool Near(float a, float b)
    {
        return std::fabs(a - b) < 1e-3f;
    }

    void TestSliceAndTags()
    {
        CHECK(kSpellSlice.first == 222440 && kSpellSlice.last == 222509);
        CHECK(R::kSpellsReservation.Contains(kSpellSlice.first) && R::kSpellsReservation.Contains(kSpellSlice.last));
        CHECK(kSpellsUsed <= kSpellSlice.Size());
        CHECK(kTagBlock.first == 1240 && kTagBlock.last == 1259);
        CHECK(R::kDrillTagBlock.Contains(kTagBlock.first) && R::kDrillTagBlock.Contains(kTagBlock.last));
        CHECK(kCreatureSlice.first == 302046 && kCreatureSlice.last == 302053);
        CHECK(R::kCreaturesReservation.Contains(kCreatureSlice.first)
            && R::kCreaturesReservation.Contains(kCreatureSlice.last));
        CHECK(Tune::kWarnFloorMs >= 1500);
    }

    void TestIds()
    {
        // The spells run 222440-222453 without a gap (lord_vyletongue.py declares the same).
        std::uint32_t const spells[] = { SPELL_VY_BARRAGE_BAR, SPELL_VY_BARRAGE, SPELL_VY_MULTI_SHOT,
            SPELL_VY_IMAGE_SHOT, SPELL_VY_CHOKING, SPELL_VY_CHOKING_HIT, SPELL_VY_UNSEEN, SPELL_VY_POP_STUN,
            SPELL_VY_AMBUSH, SPELL_VY_BACKSTAB, SPELL_VY_SMOKE_BURST, SPELL_VY_SMOKE_CLOUD, SPELL_VY_VANISH,
            SPELL_VY_GLINT };
        CHECK(sizeof(spells) / sizeof(spells[0]) == kSpellsUsed);
        for (std::uint32_t i = 0; i < kSpellsUsed; ++i)
            CHECK(spells[i] == 222440 + i);
        CHECK(!kSpellSlice.Contains(SPELL_STOCK_SHOOT) && SPELL_STOCK_SHOOT == 16100);

        // G1's numbers (G1-TAGS-READY, drill row 3), then the WP's own live-only tags.
        CHECK(TAG_VY_SMOKE == 1240 && TAG_VY_BARRAGE_SOAK == 1241 && TAG_VY_POP == 1242 && TAG_VY_AMBUSH == 1243);
        CHECK(TAG_VY_BACKSTAB == 1244 && TAG_VY_IMAGE_LEFT == 1245 && TAG_VY_PULSE == 1246);
        CHECK(TAG_VY_IMAGE_CIRCLE == 1247 && TAG_VY_KEEP_OFF == 1248 && TAG_VY_BARRAGE_BAR == 1249);
        CHECK(TAG_VY_BARRAGE == 1250 && kTagBlock.Contains(TAG_VY_BARRAGE));

        CHECK(NPC_VY_IMAGE == 302046 && NPC_VY_CLOUD == 302047 && NPC_VY_STALKER == 302048);
        CHECK(YELL_VY_AGGRO == 0 && EMOTE_VY_BARRAGE == 1 && EMOTE_VY_VANISH == 2 && EMOTE_VY_AMBUSH == 3);
    }

    void TestEntryAndKey()
    {
        CHECK(kSlot == R::SLOT_VYLETONGUE && kSlot == 2);
        CHECK(std::string(kKey) == R::kBossKeys[kSlot]);
        CHECK(kEntry == 12236);
    }

    void TestHealth()
    {
        // Built health = ceil(basehp0 x HealthModifier): within 5 of the section 3.6 normal number.
        double const built = std::ceil(double(R::kBaseHealthWarrior44) * double(R::HealthModifier::kVyletongue) - 1e-6);
        CHECK(built >= double(R::Health::kVyletongue.normal));
        CHECK(built <= double(R::Health::kVyletongue.normal) + 5.0);
        CHECK(Tune::kHealth.normal == R::Health::kVyletongue.normal);
        CHECK(Tune::kHealth.heroic == R::Health::kVyletongue.heroic);
        CHECK(Tune::kHealth.heroic > Tune::kHealth.normal);
        CHECK(Tune::kHealth.normal == 156000 && Tune::kHealth.heroic == 375000);
    }

    // The spec's numbers (S:555-719; heroic "proposals" as built).
    void TestSpecNumbers()
    {
        CHECK(Near(Tune::kCloudRadiusYd, 6.f));
        CHECK(Tune::kBombCloudMs == 30000);
        CHECK(Tune::kImageCloudMs.normal == 20000 && Tune::kImageCloudMs.heroic == 30000);
        CHECK(Near(Tune::kChokingPct.normal, 2.f) && Near(Tune::kChokingPct.heroic, 5.f));
        CHECK(Tune::kChokingClearMs == 5000);
        CHECK(Tune::kVanishFirstMs == 10000 && Tune::kVanishEveryMs == 30000 && Tune::kVanishHiddenMs == 2000);
        CHECK(Near(Tune::kSpotApartYd, 12.f) && Tune::kImagesPerVanish == 2 && Tune::kImageCap.normal == 6);
        CHECK(Tune::kImageHealth.normal == 1500 && Tune::kImageHealth.heroic == 3000);
        CHECK(Tune::kImageShotEveryMs == 2000);
        CHECK(Near(Tune::kImageShotPct.normal, 2.f) && Near(Tune::kImageShotPct.heroic, 4.f));
        CHECK(Near(Tune::kPopRadiusYd, 5.f) && Tune::kPopStunMs == 2000);    // the limit (rule: 2 s loss of control)
        CHECK(Tune::kMultiShotEveryMs == 8000);
        CHECK(Near(Tune::kMultiShotPct.normal, 8.f) && Near(Tune::kMultiShotPct.heroic, 15.f));
        CHECK(Tune::kBarrageFirstMs == 20000 && Tune::kBarrageEveryMs == 30000 && Tune::kBarrageCastMs == 4000);
        CHECK(Near(Tune::kBarragePct.normal, 75.f) && Near(Tune::kBarragePct.heroic, 90.f));
        CHECK(Tune::kShootEveryMs == 2000);
        CHECK(Tune::kAmbushAfterMs == 2000 && Near(Tune::kAmbushPct, 80.f) && Near(Tune::kAmbushThrowYd, 10.f));
        CHECK(Tune::kBackstabEveryMs == 6000 && Near(Tune::kBackstabPct, 10.f) && Near(Tune::kBackstabRangeYd, 6.f));
        CHECK(Near(Tune::kKeepOffYd, 12.f));            // R-C8 B
        // Chain to 100% (spec Checks): Barrage with a Multi-Shot stays under 100% on normal.
        CHECK(Tune::kBarragePct.normal + Tune::kMultiShotPct.normal < 100.f);
        // The floor band keeps the cave (z -57.4..-45.0) and none of the slimes' level (10.7 yd below his z).
        CHECK(R::kVyletongueSpawn.z - Tune::kFloorZBandYd <= -57.4f);
        CHECK(R::kVyletongueSpawn.z + 3.f >= -45.0f);       // the probe starts above the cave's highest floor
        CHECK(Tune::kFloorZBandYd < 10.7f);
        CHECK(Tune::kSpotMinX >= 679.8f && Tune::kSpotMaxX <= 753.8f);
        CHECK(Tune::kSpotMinY >= -273.8f && Tune::kSpotMaxY <= -157.8f);
        // R-C9 B: the box is his alcove; his spawn is inside it.
        CHECK(Tune::kSpotMinX >= 726.f && Tune::kSpotMinY >= -244.f && Tune::kSpotMaxY <= -198.f);
        CHECK(R::kVyletongueSpawn.x > Tune::kSpotMinX && R::kVyletongueSpawn.x < Tune::kSpotMaxX);
        CHECK(R::kVyletongueSpawn.y > Tune::kSpotMinY && R::kVyletongueSpawn.y < Tune::kSpotMaxY);
    }

    // No Vanish ever falls inside a Barrage bar, and no Barrage starts while he is hidden (B12: the sequence).
    void TestTimeline()
    {
        CHECK(VanishAt(0) == 10000 && VanishAt(1) == 40000 && VanishAt(3) == 100000);
        CHECK(BarrageAt(0) == 20000 && BarrageAt(1) == 50000);
        for (std::uint32_t b = 0; b < 20; ++b)
        {
            std::uint64_t const start = BarrageAt(b);
            std::uint64_t const end = start + Tune::kBarrageCastMs;
            for (std::uint32_t v = 0; v < 40; ++v)
            {
                std::uint64_t const vanish = VanishAt(v);
                std::uint64_t const back = vanish + Tune::kVanishHiddenMs;
                CHECK(!(vanish >= start && vanish < end));
                CHECK(!(start >= vanish && start < back));
            }
        }
        // A cloud always exists for Barrage: the last bomb before each Barrage is still alive at its resolve.
        for (std::uint32_t b = 0; b < 20; ++b)
        {
            std::uint64_t const resolve = BarrageAt(b) + Tune::kBarrageCastMs;
            std::uint64_t lastBomb = 0;
            for (std::uint32_t v = 0; VanishAt(v) < BarrageAt(b); ++v)
                lastBomb = VanishAt(v);
            CHECK(lastBomb > 0);
            CHECK(lastBomb + CloudLifeMs(true, false) > resolve + Tune::kCloudAliveMarginMs);
        }
        CHECK(CloudLifeMs(true, true) == 30000);
        CHECK(CloudLifeMs(false, false) == 20000 && CloudLifeMs(false, true) == 30000);
    }

    // Choking: a stack each whole second inside; 3 s = 12%, 5 s = 30% (normal), heroic 2 s = 15%.
    void TestChoking()
    {
        StayClock clock;
        std::uint32_t stacks = 0;
        std::vector<std::uint32_t> at;
        for (std::uint32_t ms = 250; ms <= 5000; ms += Tune::kTickMs)
        {
            std::uint32_t const add = NewChokeSeconds(clock, ms);
            stacks += add;
            if (add)
                at.push_back(ms);
        }
        CHECK(stacks == 5);
        CHECK((at == std::vector<std::uint32_t>{ 1000, 2000, 3000, 4000, 5000 }));
        CHECK(Near(ChokingCostPct(3, false), 12.f) && Near(ChokingCostPct(5, false), 30.f));
        CHECK(Near(ChokingCostPct(2, true), 15.f));
        CHECK(Near(ChokingHitPct(3, false), 6.f) && Near(ChokingHitPct(2, true), 10.f));
        // A skipped tick still credits every second once.
        StayClock lag;
        CHECK(NewChokeSeconds(lag, 2250) == 2 && NewChokeSeconds(lag, 2500) == 0);
        // Leaving and coming back: a new stay (the field's msInside starts again).
        CHECK(NewChokeSeconds(lag, 250) == 0 && lag.credited == 0 && NewChokeSeconds(lag, 1000) == 1);
    }

    // Heroic Ambush: more than 2 s inside, once a stay; never on normal. The bots' get-in stays under it.
    void TestAmbush()
    {
        StayClock clock;
        CHECK(!AmbushDue(clock, 2000, true));
        CHECK(AmbushDue(clock, 2250, true));
        CHECK(!AmbushDue(clock, 2250, false));
        clock.ambushed = true;
        CHECK(!AmbushDue(clock, 5000, true));
        // BM-MA1 host model for (1500, 250): in at resolve - 1.7 s, out at + 0.4 s. The walk adds about 200 ms to the
        // lead and 150 ms to the stay; the poll credits up to one more 250 ms tick.
        std::uint32_t const insideHeroic = Tune::kBarrageLeadMs.heroic + 200 + Tune::kBarrageStayMs + 150
            + Tune::kTickMs;
        CHECK(insideHeroic <= Tune::kAmbushAfterMs);
        CHECK(Tune::kBarrageLeadMs.normal == 1500 && Tune::kBarrageStayMs == 100);
        CHECK(Tune::kBarrageLeadMs.heroic >= 1000);     // still time to cross a 5 yd soak edge before the resolve
    }

    // The image cap: normal no new image while 6 stand; heroic two each Vanish up to the ceiling (logged).
    void TestImageCap()
    {
        CHECK(ImagesToAdd(false, 0) == 2 && ImagesToAdd(false, 4) == 2 && ImagesToAdd(false, 5) == 1);
        CHECK(ImagesToAdd(false, 6) == 0 && ImagesToAdd(false, 9) == 0);
        CHECK(ImagesToAdd(true, 6) == 2 && ImagesToAdd(true, 18) == 2 && ImagesToAdd(true, 19) == 1);
        CHECK(ImagesToAdd(true, 20) == 0);
        CHECK(!CeilingBinds(false, 6) && !CeilingBinds(true, 18) && CeilingBinds(true, 19) && CeilingBinds(true, 25));
        // The ceiling never binds inside the 2 min heroic budget (16 images at most if none is popped).
        CHECK(Budget::kHeroicImages < Tune::kImageCap.heroic);
    }

    void TestBarrageShelters()
    {
        // R-C8 A: each player takes its own nearest cloud (CLEAR6: one cloud for the party sent melee 35-61 yd).
        using SP = ShelterPoint;
        std::vector<SP> const clouds{ { 733.f, -224.f, -47.f }, { 714.f, -200.f, -47.f }, { 700.f, -182.f, -47.f } };
        std::vector<SP> const players{ { 735.f, -226.f, -47.f }, { 701.f, -184.f, -47.f }, { 712.f, -203.f, -47.f } };
        CHECK(NearestShelters(players, clouds) == (std::vector<std::size_t>{ 0, 2, 1 }));
        // A cloud on another level ranks behind every cloud on the player's own (the cave's lower floor).
        std::vector<SP> const levels{ { 735.f, -226.f, -58.f }, { 700.f, -182.f, -47.f } };
        CHECK(NearestShelters({ { 735.f, -226.f, -47.f } }, levels) == std::vector<std::size_t>{ 1 });
        // Only clouds on another level: still the nearest of them.
        CHECK(NearestShelters({ { 735.f, -226.f, -47.f } }, { levels[0] }) == std::vector<std::size_t>{ 0 });
        CHECK(NearestShelters(players, {}).empty());
        CHECK(NearestShelters({}, clouds).empty());
    }

    // The Vanish triple: every valid triple keeps 12 yd pairwise; the pick is among them all (uniform); none valid:
    // the widest.
    void TestTriples()
    {
        std::vector<R::Vec2> const cells{ { 0.f, 0.f }, { 25.f, 0.f }, { 0.f, 25.f }, { 10.f, 10.f }, { 30.f, 30.f } };
        std::vector<Triple> const valid = ValidTriples(cells, 20.f);
        std::set<Triple> got(valid.begin(), valid.end());
        CHECK((got == std::set<Triple>{ { 0, 1, 2 }, { 0, 1, 4 }, { 0, 2, 4 }, { 1, 2, 4 } }));
        for (Triple const& t : valid)
            CHECK(MinPairYd(cells, t) >= 20.f);
        std::vector<R::Vec2> const tight{ { 0.f, 0.f }, { 10.f, 0.f }, { 0.f, 10.f }, { 2.f, 2.f } };
        CHECK(ValidTriples(tight, 20.f).empty());
        std::optional<Triple> const widest = WidestTriple(tight);
        CHECK(widest.has_value() && (*widest == Triple{ 0, 1, 2 }));
        CHECK(!WidestTriple({ { 0.f, 0.f }, { 30.f, 0.f } }).has_value());
        // The cave holds a triple: three corners of the floor box are 20+ yd apart.
        std::vector<R::Vec2> const box{ { Tune::kSpotMinX, Tune::kSpotMinY }, { Tune::kSpotMaxX, Tune::kSpotMinY },
            { Tune::kSpotMinX, Tune::kSpotMaxY } };
        CHECK(ValidTriples(box, Tune::kSpotApartYd).size() == 1);
    }

    // Rule 20: the heroic budget.
    void TestBudget()
    {
        CHECK(Budget::kHeroicImages == 8);
        CHECK(Budget::kHeroicImageHealth == 24000);  // R-C9 A: 4 Vanishes
        CHECK(Budget::kHeroicTotal == 399000);
        CHECK(Budget::kHeroicSeconds == 102);     // R-C7 A: images 3,000
        CHECK(VanishAt(Budget::kHeroicVanishesIn2Min - 1) < 120000);
        CHECK(VanishAt(Budget::kHeroicVanishesIn2Min) >= 120000);
    }

    void TestSource()
    {
        std::string const text = ReadFile(SourceDir() / "boss_lord_vyletongue_rework.cpp");
        CHECK(!text.empty());
        std::size_t const update = text.find("void UpdateAI(",
            text.find("struct boss_lord_vyletongue_rework : public"));
        std::size_t const noAssist = text.find("MaraudonRework::NoAssist(me);", update);
        std::size_t const victim = text.find("UpdateVictim()", update);
        CHECK(update != std::string::npos && noAssist != std::string::npos && victim != std::string::npos);
        CHECK(noAssist < victim);
        CHECK(Has(text, "RegisterDungeonReworkCreatureAI(boss_lord_vyletongue_rework, "
            "MaraudonRework::kInstanceScriptName)"));
        CHECK(Has(text, "MaraudonTest::RegisterBoss(kKey, TestCommands())"));
        CHECK(Has(text, "BossAI(creature, SLOT_VYLETONGUE), _arena(ArenaFor(SLOT_VYLETONGUE), LeashOptions(kKey))"));
        CHECK(Has(text, "options.bossStateId = SLOT_VYLETONGUE;"));
        CHECK(Has(text, "OnBossPull(me, kKey"));
        CHECK(Has(text, "void AddSC_boss_lord_vyletongue_rework()"));

        // The adds: registered, and NoAssist the first line of each UpdateAI (rule 29).
        for (char const* add : { "npc_vyle_image_rework", "npc_smoke_stalker_rework" })
        {
            CHECK(Count(text, std::string("RegisterDungeonReworkCreatureAI(") + add
                + ", MaraudonRework::kInstanceScriptName)") == 1);
            std::size_t const at = text.find(std::string("\nstruct ") + add + " : public ScriptedAI");
            CHECK(at != std::string::npos);
            std::size_t const body = text.find("void UpdateAI(", at);
            std::size_t const call = text.find("MaraudonRework::NoAssist(me);", body);
            std::size_t const close = text.find("\n};", at);
            CHECK(body != std::string::npos && call != std::string::npos && call < close);
        }

        // Kill order (F36): ranged list the images; melee and the tank ignore them; no interrupt, no dispel.
        CHECK(Has(text, "d.targets.emplace_back(NPC_VY_IMAGE, int8(3), BossMechanics::Who::Ranged);"));
        CHECK(Has(text, "IgnoreEntry(NPC_VY_IMAGE).For(BossMechanics::Who::Melee)"));
        CHECK(Has(text, "IgnoreEntry(NPC_VY_IMAGE).For(BossMechanics::Who::Tank)"));
        CHECK(!Has(text, "d.interrupts") && !Has(text, "d.dispels"));

        // Barrage: the kit's latch (rule 86), one shelter per cloud with BM-MA1's window and the lifts.
        CHECK(Has(text, "_bars.Start(me, nullptr, kBarrageBar)"));
        CHECK(Has(text, "_bars.Check(me)"));
        CHECK(Has(text, ".OneClaimPerBot().ClaimWindow(Ms(lead), Ms(Tune::kBarrageStayMs))"));
        CHECK(Has(text, ".MissedSoak(BossMechanics::MissedSoakMode::Never)"));
        CHECK(Count(text, "soak.LiftForClaimer(") == 2);
        CHECK(Has(text, "Tune::kBarrageLeadMs(_heroic)"));

        // No Weakened anywhere (spec: Choking, Barrage, Ambush and Backstab carry none; the pop's stun replaces it).
        CHECK(!Has(text, ".Weakened(") && !Has(text, "weakened = true"));
        CHECK(Count(text, "spec.weakened = false;") == 4);

        // Rule 47, RB-1: health and the one cleanup on reset, evade and death.
        CHECK(Count(text, "me->SetFullHealth();    // rule 47") == 2);
        CHECK(Count(text, "Cleanup();") >= 4);
        // Rule 87: the images in one SummonSet; the cloud zones in one PuddleField.
        CHECK(Has(text, "MaraudonShared::SummonSet _images;"));
        CHECK(Has(text, "DungeonKit::PuddleField _clouds{ Milliseconds(Tune::kTickMs) };"));
        // Rule 133: every random spot through the floor filter.
        CHECK(Has(text, "FloorFilterFor(SLOT_VYLETONGUE, kVyletongueSpawn.z)"));
        CHECK(Has(text, "ValidTriples(plane, Tune::kSpotApartYd)"));
        // RB-121: the heroic ceiling logged.
        CHECK(Has(text, "Log(\"image-ceiling\""));
        // R-1-A M1: only the images are zoned in; the cloud's look stays passive and rooted on its zone.
        CHECK(JoinsHisFight(NPC_VY_IMAGE) && !JoinsHisFight(NPC_VY_CLOUD) && !JoinsHisFight(NPC_VY_STALKER));
        CHECK(Has(text, "void JustSummoned(Creature* summon) override"));
        CHECK(Has(text, "if (summon && JoinsHisFight(summon->GetEntry()))\n            BossAI::JustSummoned(summon);"));
        CHECK(Count(text, "BossAI::JustSummoned(") == 1);
        CHECK(Has(text, "look->SetReactState(REACT_PASSIVE);"));
        CHECK(Has(text, "look->SetControlled(true, UNIT_STATE_ROOT);"));
        // The texts.
        for (char const* talk : { "Talk(YELL_VY_AGGRO);", "Talk(EMOTE_VY_BARRAGE);", "Talk(EMOTE_VY_VANISH);",
            "Talk(EMOTE_VY_AMBUSH);" })
            CHECK(Count(text, talk) == 1);
    }
}

int main()
{
    TestSliceAndTags();
    TestIds();
    TestEntryAndKey();
    TestHealth();
    TestSpecNumbers();
    TestTimeline();
    TestChoking();
    TestAmbush();
    TestImageCap();
    TestBarrageShelters();
    TestTriples();
    TestBudget();
    TestSource();
    return Report("mara_lord_vyletongue_test");
}
