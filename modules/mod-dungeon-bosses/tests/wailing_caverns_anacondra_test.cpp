// Host tests for AnacondraLogic.h (Wailing Caverns D1, Lady Anacondra 3671): the slice, the helpers and the tags; the
// numbers against the Build spec and the rulings (s7 #22 A Overgrowth, #28 A the kick, #29 A the bolt); Sow's
// alternation; the patch radius, the dream's width and the cap; the rim rule; the seeds and the sprouts (per place, on
// a wake); the bar order; the portal spot rule; a simulated heroic garden at 110 s (s7 #22 A: about half her 3,044 sq
// yd cavern); the echo for D9H; and the source wiring the other lords copy (the dream's end paths, NoAssist, the
// kneel).
#include "../src/WailingCaverns/AnacondraLogic.h"
#include "check.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <vector>

using namespace WailingCavernsAnacondra;
using DungeonKit::DreamWake;

namespace
{
    bool Near(float a, float b, float eps = 0.01f)
    {
        return std::fabs(a - b) <= eps;
    }

    std::string ReadFile(std::filesystem::path const& path)
    {
        std::ifstream in(path);
        std::stringstream ss;
        ss << in.rdbuf();
        return ss.str();
    }

    std::filesystem::path SourceDir()
    {
        return std::filesystem::path(__FILE__).parent_path().parent_path() / "src" / "WailingCaverns";
    }

    bool Has(std::string const& text, char const* needle)
    {
        return text.find(needle) != std::string::npos;
    }

    void TestSlice()
    {
        CHECK(kSpellSlice.first == 219470 && kSpellSlice.last == 219519);
        CHECK(SPELL_SOW == 219470 && SPELL_VOLLEY_LOOK == 219482);
        CHECK(SPELL_SOW + kSpellCount - 1 == SPELL_VOLLEY_LOOK);
        for (std::uint32_t id = SPELL_SOW; id <= SPELL_VOLLEY_LOOK; ++id)
            CHECK(kSpellSlice.Contains(id));
        CHECK(WailingCavernsRework::kSpellsAnacondra.first == kSpellSlice.first);
        CHECK(kCreatureSlice.Contains(NPC_DREAM_SEED) && kCreatureSlice.Contains(NPC_BRAMBLE_PATCH));
        CHECK(NPC_DREAM_SEED != NPC_BRAMBLE_PATCH);
        CHECK(kGameObjectSlice.Contains(GO_DREAM_SEED));
        CHECK(WailingCavernsRework::kCreaturesReservation.Contains(NPC_DREAM_SEED));
        CHECK(WailingCavernsRework::kGameObjectsReservation.Contains(GO_DREAM_SEED));
        CHECK(!WailingCavernsRework::kGameObjectsShared.Contains(GO_DREAM_SEED));
        // the kit's spells never collide with hers
        CHECK(!kSpellSlice.Contains(WailingCavernsRework::kSpellsKit.first));
        // the tags: drill row 2's block 650-659, one name each
        std::set<std::uint32_t> tags;
        std::set<std::string> names;
        for (DrillTag const& d : kDrillTags)
        {
            CHECK(d.tag >= 650 && d.tag <= 659 && d.name != nullptr);
            tags.insert(d.tag);
            names.insert(d.name);
        }
        CHECK(tags.size() == kDrillTags.size() && names.size() == kDrillTags.size());
        // the texts: group 0 the stock aggro yell, 1-4 the rev's
        CHECK(SAY_AGGRO == 0 && EMOTE_SLUMBER == 1 && SAY_SLUMBER == 2 && EMOTE_SPROUT == 3 && SAY_DEATH == 4);
        // the stock kneel (creature_template_addon 3671)
        CHECK(SPELL_NATURE_CHANNELING == 13236 && kStandStateKneel == 8 && kStandStateStand == 0);
        CHECK(kDisplayNatureDisc == 90850);
    }

    void TestTune()
    {
        // AN1 Sow: N from 5 s every 10 s, H from 10 s every 20 s; 2 s; 20% / 50%
        CHECK(Tune::kSowFirstMs(false) == 5000 && Tune::kSowEveryMs(false) == 10000);
        CHECK(Tune::kSowFirstMs(true) == 10000 && Tune::kSowEveryMs(true) == 20000);
        CHECK(Tune::kSowWarnMs == 2000 && Near(Tune::kSowRadiusYd, 5.f));
        CHECK(Near(Tune::kSowPct(false), 20.f) && Near(Tune::kSowPct(true), 50.f));
        // AN2: 5% / 20% per second, 50% slow, cap 12 on normal, Overgrowth 1 yd per 15 s (s7 #22 A), 2 yd per heal
        CHECK(Near(Tune::kPatchPct(false), 5.f) && Near(Tune::kPatchPct(true), 20.f));
        CHECK(Tune::kPatchTickMs == 1000 && Tune::kPatchSlowPct == 50 && Tune::kPatchCapNormal == 12);
        CHECK(Tune::kOvergrowthStepMs == 15000 && Near(Tune::kOvergrowthStepYd, 1.f));
        CHECK(Near(Tune::kMissedHealGrowYd, 2.f) && Near(Tune::kDreamWiderYd, 5.f));
        // AN3 / AN4 / AN5 / AN6
        CHECK(Near(Tune::kVolleyPct(false), 5.f) && Near(Tune::kVolleyPct(true), 8.f));
        CHECK(Near(Tune::kThornsPct(false), 3.f) && Near(Tune::kThornsPct(true), 6.f));
        CHECK(Near(Tune::kBoltPct(false), 8.f) && Near(Tune::kBoltPct(true), 16.f));
        CHECK(Tune::kBoltCastMs == 3000 && Tune::kHealCastMs == 2500 && Tune::kSlumberCastMs == 2500);
        CHECK(Tune::kHealFirstMs == 12000 && Tune::kHealEveryMs == 20000);
        CHECK(Near(Tune::kHealPct(false), 5.f) && Near(Tune::kHealPct(true), 10.f));
        // AN7: seeds 3 / 6 per place (1 / 2 near her), sprout 2 / 1.5 s, 5 yd, 20% / 50%
        CHECK(Tune::kSeedsPerPlace(false) == 3 && Tune::kSeedsPerPlace(true) == 6);
        CHECK(Tune::kSeedsNearHer(false) == 1 && Tune::kSeedsNearHer(true) == 2);
        CHECK(Near(Tune::kSeedNearHerMaxYd, 8.f));
        CHECK(Tune::kSproutWarnMs(false) == 2000 && Tune::kSproutWarnMs(true) == 1500);
        CHECK(Near(Tune::kSproutPct(false), 20.f) && Near(Tune::kSproutPct(true), 50.f));
        // rule 81: the teaching tier's floor (also static_asserts in the header)
        CHECK(Tune::kSowWarnMs >= WailingCavernsRework::kWarningFloorMs);
        CHECK(Tune::kSproutWarnMs(false) >= WailingCavernsRework::kWarningFloorMs);
        // the plan the portal reads (WailingCavernsRework.h kDreamPlans: S:587)
        WailingCavernsRework::DreamPlan const& plan =
            WailingCavernsRework::kDreamPlans[WailingCavernsRework::LORD_ANACONDRA];
        CHECK(plan.places(false) == 1 && plan.places(true) == 2);
        CHECK(plan.dreamLimitMs(false) == 12000 && plan.dreamLimitMs(true) == 10000);
        CHECK(plan.firstMs(false) == 20000 && plan.firstMs(true) == 15000 && plan.everyMs == 30000);
        CHECK(plan.openMs == 10000);
        CHECK(plan.firstMs(true) > Tune::kSlumberCastMs);
    }

    void TestSow()
    {
        CHECK(SowTargetFor(false, 0) == SowAt::Player);
        CHECK(SowTargetFor(false, 1) == SowAt::Boss);
        CHECK(SowTargetFor(false, 2) == SowAt::Player);
        CHECK(SowTargetFor(false, 7) == SowAt::Boss);
        for (std::uint32_t i = 0; i < 10; ++i)
            CHECK(SowTargetFor(true, i) == SowAt::Boss);
    }

    void TestPatches()
    {
        CHECK(Near(PatchRadius(false, 0, 0.f), 5.f));
        CHECK(Near(PatchRadius(false, 120000, 0.f), 5.f));         // normal never grows
        CHECK(Near(PatchRadius(true, 0, 0.f), 5.f));
        CHECK(Near(PatchRadius(true, 14999, 0.f), 5.f));
        CHECK(Near(PatchRadius(true, 15000, 0.f), 6.f));
        CHECK(Near(PatchRadius(true, 110000, 0.f), 12.f));         // 7 full steps
        CHECK(Near(PatchRadius(true, 30000, 4.f), 11.f));          // two missed heals
        CHECK(Near(PatchRadius(true, 10000000, 0.f), Tune::kPatchCeilingYd));
        CHECK(Near(DreamRadius(true, 5.f), 10.f) && Near(DreamRadius(false, 5.f), 5.f));
        CHECK(PatchesToWither(0, false) == 0 && PatchesToWither(11, false) == 0);
        CHECK(PatchesToWither(12, false) == 1 && PatchesToWither(13, false) == 2);
        CHECK(PatchesToWither(40, true) == 0);
        CHECK(PatchesToWither(Tune::kPatchSafetyHeroic, true) == 1);
        std::vector<PatchCircle> const patches{ { { 0.f, 0.f }, -87.f, 5.f }, { { 20.f, 0.f }, -87.f, 6.f } };
        CHECK(InAnyPatch({ 3.f, 3.f }, -87.f, patches));
        CHECK(InAnyPatch({ 25.f, 0.f }, -86.f, patches));
        CHECK(!InAnyPatch({ 10.f, 0.f }, -87.f, patches));
        CHECK(!InAnyPatch({ 0.f, 0.f }, -95.f, patches));          // another level
        CHECK(Near(DiscScale(4.8f), 1.f) && Near(DiscScale(9.6f), 2.f));
    }

    void TestRim()
    {
        // a point far from the rim stays
        Vec2 const far{ 6.f, 294.f };
        CHECK(!NearRim(far));
        Vec2 const kept = ClampOffRim(far);
        CHECK(Near(kept.x, far.x) && Near(kept.y, far.y));
        // a point on the rim moves to 3 yd, toward her cavern
        Vec2 const onRim{ -27.f, 306.5f };
        CHECK(NearRim(onRim));
        Vec2 const moved = ClampOffRim(onRim);
        CHECK(Near(DungeonKit::SegmentDistance(Tune::kRimFrom, Tune::kRimTo, moved), Tune::kRimMarginYd, 0.05f));
        CHECK(DungeonKit::Distance(moved, Tune::kCavernCenter) < DungeonKit::Distance(onRim, Tune::kCavernCenter));
        // a point just past the rim (the drop side) comes back to the cavern side
        Vec2 const past{ -28.f, 305.f };
        Vec2 const back = ClampOffRim(past);
        CHECK(Near(DungeonKit::SegmentDistance(Tune::kRimFrom, Tune::kRimTo, back), Tune::kRimMarginYd, 0.05f));
        CHECK(DungeonKit::Distance(back, Tune::kCavernCenter) < DungeonKit::Distance(past, Tune::kCavernCenter));
        // her spawn and the plan's portal spot are well inside
        CHECK(!NearRim({ WailingCavernsRework::kAnacondraSpawn.x, WailingCavernsRework::kAnacondraSpawn.y }));
        CHECK(!NearRim({ 15.3f, 282.2f }));
    }

    void TestNumbers()
    {
        CHECK(Near(BoltPct(false, false), 8.f) && Near(BoltPct(false, true), 12.f));
        CHECK(Near(BoltPct(true, false), 16.f) && Near(BoltPct(true, true), 32.f));
        CHECK(ThornsAmount(false) == 39);       // 3% of 1,300
        CHECK(ThornsAmount(true) == 247);       // 6% of 4,120
        CHECK(HealAmount(false, 28003) == 1400);
        CHECK(HealAmount(true, 420000) == 42000);
        CHECK(HealAmount(false, 0) == 0);
    }

    void TestBars()
    {
        CHECK(NextBar(true, true, true) == Bar::Slumber);
        CHECK(NextBar(false, true, true) == Bar::Heal);
        CHECK(NextBar(false, false, true) == Bar::Bolt);
        CHECK(NextBar(false, false, false) == Bar::None);
        CHECK(std::string(BarName(Bar::Heal)) == "heal" && std::string(BarName(Bar::None)) == "none");
        // F-1c (R-1-N M1): a bar with no cast running is lost (it failed on completion); a running cast or none is not
        CHECK(BarLost(Bar::Bolt, false) && BarLost(Bar::Slumber, false) && BarLost(Bar::Heal, false));
        CHECK(!BarLost(Bar::Bolt, true) && !BarLost(Bar::None, false) && !BarLost(Bar::None, true));
    }

    void TestSeeds()
    {
        CHECK(SeedLayoutFor(false).nearHer == 1 && SeedLayoutFor(false).nearPlayers == 2);
        CHECK(SeedLayoutFor(true).nearHer == 2 && SeedLayoutFor(true).nearPlayers == 4);
        CHECK(SeedLayoutFor(false).Total() == 3 && SeedLayoutFor(true).Total() == 6);
        // a place nobody took sprouts its whole set
        CHECK(UntakenSprouts(false, 1, 0) == 3 && UntakenSprouts(false, 1, 1) == 0);
        CHECK(UntakenSprouts(true, 2, 0) == 12 && UntakenSprouts(true, 2, 1) == 6 && UntakenSprouts(true, 2, 2) == 0);
        CHECK(UntakenSprouts(true, 2, 3) == 0);
        // a wake: the job and the fight's end never sprout; the timer, a death, a logout, a lost aura do
        CHECK(!SproutsOnWake(DreamWake::Job) && !SproutsOnWake(DreamWake::Door));
        CHECK(SproutsOnWake(DreamWake::Timer) && SproutsOnWake(DreamWake::Died));
        CHECK(SproutsOnWake(DreamWake::Left) && SproutsOnWake(DreamWake::Lost) && SproutsOnWake(DreamWake::Script));
        CHECK(!SproutsOnWake(DreamWake::Evade) && !SproutsOnWake(DreamWake::Reset));
        CHECK(!SproutsOnWake(DreamWake::OwnerDied) && !SproutsOnWake(DreamWake::FightEnd));
        CHECK(!SproutsOnWake(DreamWake::WakeAll));
        // rule 18: the heroic seed route (6 seeds on 40 yd in the 10 s dream) at a bot's run speed
        // R1-Q2 B: heroic near-her seeds avoid only the awake radius (the dream-only rim is allowed); the rest, and
        // every normal seed, avoid the dream's radius
        CHECK(Near(SeedAvoidRadius(true, true, 4.f), 4.f));
        CHECK(Near(SeedAvoidRadius(true, false, 4.f), DreamRadius(true, 4.f)) && DreamRadius(true, 4.f) > 4.f);
        CHECK(Near(SeedAvoidRadius(false, true, 4.f), 4.f) && Near(SeedAvoidRadius(false, false, 4.f), 4.f));
        // CP-11: a sprout keeps its dream patch (heroic 5 + 5 yd) plus a stomp circle off every live seed
        CHECK(Near(SproutKeepOffSeedYd(true), Tune::kSproutRadiusYd + Tune::kDreamWiderYd + Tune::kSeedStompYd));
        CHECK(Near(SproutKeepOffSeedYd(false), Tune::kSproutRadiusYd + Tune::kSeedStompYd));
        CHECK(SeedRouteSeconds(kHeroicSeedRouteYd) < 6.f);
        CHECK(SeedRouteSeconds(kHeroicSeedRouteYd) < float(WailingCavernsRework::kDreamPlans[0].dreamLimitMs(true))
            / 1000.f);
    }

    void TestPortalSpot()
    {
        Vec2 const spawn{ WailingCavernsRework::kAnacondraSpawn.x, WailingCavernsRework::kAnacondraSpawn.y };
        Vec2 const plan{ 15.3f, 282.2f };
        // at her spawn the plan's spot is 15 yd away (bearing 270): it fits
        CHECK(Near(DungeonKit::Distance(spawn, plan), 14.98f, 0.1f));
        CHECK(PlanSpotFits(DungeonKit::Distance(spawn, plan)));
        CHECK(!PlanSpotFits(5.f) && !PlanSpotFits(25.f) && PlanSpotFits(10.f) && PlanSpotFits(20.f));
        // walked: the ring is 36 points at 15 yd, nearest to the plan's spot first
        Vec2 const walked{ 30.f, 270.f };
        std::vector<Vec2> const ring = PortalRing(walked, plan);
        CHECK(ring.size() == Tune::kPortalBearings);
        for (Vec2 const& p : ring)
            CHECK(Near(DungeonKit::Distance(p, walked), 15.f, 0.01f));
        for (std::size_t i = 1; i < ring.size(); ++i)
            CHECK(DungeonKit::Distance(ring[i - 1], plan) <= DungeonKit::Distance(ring[i], plan) + 1e-4f);
        CHECK(DungeonKit::Distance(ring.front(), plan) < DungeonKit::Distance(walked, plan));
        // the plan's spot is inside her room
        CHECK(WailingCavernsRework::AnacondraArena().Contains(plan, -86.7f));
    }

    // s7 #22 A: with every seed stomped, her own patches alone at 110 s (one Sow every 20 s from 10 s: 10, 30, 50, 70,
    // 90 and 110 s) cover about half her 3,044 sq yd cavern before overlap (42%); 1 yd per 10 s would be about 70%.
    void TestHeroicGarden()
    {
        float area = 0.f;
        float areaFast = 0.f;
        std::uint32_t patches = 0;
        for (std::uint32_t at = Tune::kSowFirstMs(true); at <= 110000; at += Tune::kSowEveryMs(true))
        {
            std::uint32_t const age = 110000 - at;
            float const r = PatchRadius(true, age, 0.f);
            float const rFast = Tune::kPatchStartYd + float(age / 10000);
            area += DungeonKit::kTwoPi / 2.f * r * r;
            areaFast += DungeonKit::kTwoPi / 2.f * rFast * rFast;
            ++patches;
        }
        CHECK(patches == 6);
        float constexpr cavern = 3044.f;
        CHECK(area / cavern > 0.35f && area / cavern < 0.6f);      // about half (s7 #22 A)
        CHECK(areaFast / cavern > 0.6f);                           // B, as written: about 70% before overlap
    }

    void TestEcho()
    {
        CHECK(kGardenEcho.count == 3 && Near(kGardenEcho.radiusYd, 5.f) && kGardenEcho.warnMs == 2000);
        CHECK(Near(kGardenEcho.pct, 50.f) && kGardenEcho.weakened && kGardenEcho.spellId == SPELL_SPROUT);
        CHECK(kGardenEcho.tag == TAG_SPROUT);
    }

    // The wiring D3, D4 and D7 copy: the dream's end paths through the bundle, guarded by Armed (a spawn's Reset must
    // never sweep another fight's dreamers), the hold first in EnterEvadeMode, the dream-side beats while holding,
    // NoAssist before UpdateVictim, the kneel, Describe for the Fragment.
    void TestSource()
    {
        std::string const text = ReadFile(SourceDir() / "boss_lady_anacondra_rework.cpp");
        CHECK(!text.empty());
        CHECK(Has(text, "WailingCavernsRework::NoAssist(me);"));
        CHECK(text.find("WailingCavernsRework::NoAssist(me);") < text.find("bool const fighting = UpdateVictim();"));
        CHECK(Has(text, "LordDreamFight(me, LORD_ANACONDRA)"));
        CHECK(Has(text, "_dream.Arm(me, std::move(spec));"));
        CHECK(text.find("spec.dream.onWake") < text.find("_dream.Arm(me, std::move(spec));"));
        CHECK(text.find("spec.portal.onClosed") < text.find("_dream.Arm(me, std::move(spec));"));
        CHECK(Has(text, "if (_dream.HoldsEvade(me, why))"));
        CHECK(text.find("if (_dream.HoldsEvade(me, why))") < text.find("BossAI::EnterEvadeMode(why);"));
        CHECK(Has(text, "_dream.Evaded(me);") && Has(text, "_dream.Reset(me);") && Has(text, "_dream.OwnerDied(me);"));
        CHECK(text.find("_dream.Reset(me);") < text.find("_Reset();"));
        CHECK(text.find("_dream.OwnerDied(me);") < text.find("BossAI::JustDied(killer);"));
        CHECK(Has(text, "_dream.OnSummonDied(me, summon);"));
        CHECK(Has(text, "_dream.Describe(d);"));
        CHECK(Has(text, "if (!fighting && !_dream.Holding(me))"));
        CHECK(Has(text, "_dream.OpenPortal(me, at)"));
        CHECK(Has(text, "Kneel(false);") && Has(text, "Kneel(true);"));
        CHECK(Has(text, "ApplyDreamSide(ref, DungeonKit::DreamSide::Awake);"));
        CHECK(Has(text, "ref.PhaseMask(kPhaseDream)"));
        CHECK(Has(text, "WailingCavernsTest::RegisterBoss(\"anacondra\""));
        CHECK(Has(text, "void AddSC_boss_lady_anacondra_rework()"));
        // F-1c (R-1-N M1): the lost-bar check runs every tick before the bar gate and the melee
        std::size_t const update = text.find("void UpdateAI(uint32 diff) override");
        std::size_t const gate = text.find("if (me->HasUnitState(UNIT_STATE_CASTING) || _bar.bar != Bar::None)",
            update);
        std::size_t const check = text.find("CheckBar();", update);
        CHECK(update != std::string::npos && gate != std::string::npos && check != std::string::npos);
        CHECK(check < gate && gate < text.find("DoMeleeAttackIfReady();", update));
        CHECK(Has(text, "BarLost(_bar.bar, me->FindCurrentSpellBySpellId(_bar.spell) != nullptr)"));
        // U5 B: the volley hits both worlds (her dreamers too), through the both-world phase mask
        std::size_t const volley = text.find("void Volley(char const* why)");
        CHECK(volley != std::string::npos);
        CHECK(text.find("FightPlayers()", volley) < text.find("HitBothWorlds(", volley));
        CHECK(text.find("AwakePlayers()", volley) > text.find("MechanicHandle HitBothWorlds(", volley));
        // KT-ST F49: the both-world hit is the kit's, through the re-export (kit_dream_worlds_test pins its shape)
        CHECK(Has(text, "return WailingCavernsRework::HitBothWorlds(me, targets, pct, spellId, school, tag);"));
        // R1-Q2 B: the near-her seeds are picked as near-her (the awake radius on heroic)
        CHECK(Has(text, "taken, \"seed-her\",\n                true, keepOff));"));
        CHECK(Has(text, "SeedAvoidRadius(_heroic, nearHer, p.radius)"));
        // CLEAR1-DIAG-ANACONDRA: the portal opts in to MustMeet (CP-8); the seed Soak does not (R-C2 A, CLEAR2:
        // dreamers died walking through dream patches); an empty portal's sprouts keep off the live seeds (CP-11)
        CHECK(Has(text, "ref.PhaseMask(kPhaseDream);\n"));
        CHECK(!Has(text, "ref.PhaseMask(kPhaseDream).MustMeet();"));
        // R-C4 A (CLEAR3): only a seed within kSeedMustMeetYd of its dreamer is MustMeet
        CHECK(Has(text, "bool const mustMeet = dreamer->GetExactDist2d(at) <= Tune::kSeedMustMeetYd;"));
        CHECK(Has(text, "            if (mustMeet)\n                ref.MustMeet();"));
        CHECK(Near(Tune::kSeedMustMeetYd, 8.f));
        // CLEAR4: a dreamer's seeds are placed nearest first (the claim group serves the lowest id first)
        std::size_t const entered = text.find("void OnDreamerEntered(Player* dreamer)");
        CHECK(entered != std::string::npos);
        CHECK(text.find("std::stable_sort(spots.begin(), spots.end()", entered) < text.find("PlaceSeed(dreamer, at)",
            entered));
        // R-C4 B (CLEAR3): sprouts landing together share one volley
        CHECK(Tune::kSproutVolleyShareMs == 1000);
        CHECK(Has(text, "if (l.sprout && _now < _sproutVolleyUntil)"));
        CHECK(Has(text, "_sproutVolleyUntil = _now + Tune::kSproutVolleyShareMs;"));
        CHECK(Has(text, "spec.portal.mustMeet = true;"));
        CHECK(Has(text, "SeedSpots(SeedLayoutFor(_heroic), nullptr, live)"));
        CHECK(Has(text, "rules.avoid.push_back({ seed, SproutKeepOffSeedYd(_heroic) });"));
        std::string const pythas = ReadFile(SourceDir() / "boss_lord_pythas_rework.cpp");
        // R-C11 A (CLEAR6) reversed C1 A: Pythas's portal is MustMeet too (wailing_caverns_pythas_test pins it)
        CHECK(!pythas.empty() && Has(pythas, "spec.portal.mustMeet = Tune::kPortalMustMeet;"));
        std::string const kit = ReadFile(SourceDir().parent_path() / "Kit" / "DungeonKitDream.cpp");
        CHECK(Has(kit, "if (spec.mustMeet)\n            job.configure = [](BossMechanics::MechanicRef& ref) "
            "{ ref.MustMeet(); };"));
        // never a WRONG look (s3.10): Thorns 467's SV 201 is not named, nor the seed pod's SV 10713
        CHECK(!Has(text, " 201;") && !Has(text, "10713"));
    }
}

int main()
{
    TestSlice();
    TestTune();
    TestSow();
    TestPatches();
    TestRim();
    TestNumbers();
    TestBars();
    TestSeeds();
    TestPortalSpot();
    TestHeroicGarden();
    TestEcho();
    TestSource();
    return Report("wailing_caverns_anacondra_test");
}
