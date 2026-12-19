// Host tests for CobrahnLogic.h (Wailing Caverns D3, Lord Cobrahn 3669 and the Dream Serpent): the slice, the helpers
// and the tags; the numbers against the Build spec and the rulings (s7 #20 A the portal spot, #28 A the kick, #29 A the
// bolt, #30 (d)); the strike's timing (the shimmer lands with the rear), the heroic period (One Soul, no dreamer, the
// technical floor), the damage, the stagger, the merge, the heal's body, Twin Death's window, the terrors' pace, One
// Soul's stacks; the lanes and the tank's spot against his room; the echo for D9H; and the source wiring (D1's lord
// wiring and its three pitfalls, the two bodies, the heroic doors).
#include "../src/WailingCaverns/CobrahnLogic.h"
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

using namespace WailingCavernsCobrahn;
using DungeonKit::Vec2;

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

    std::size_t Count(std::string const& text, char const* needle)
    {
        std::size_t n = 0;
        for (std::size_t at = text.find(needle); at != std::string::npos; at = text.find(needle, at + 1))
            ++n;
        return n;
    }

    Vec2 Spawn()
    {
        return { WailingCavernsRework::kCobrahnSpawn.x, WailingCavernsRework::kCobrahnSpawn.y };
    }

    void TestSlice()
    {
        CHECK(kSpellSlice.first == 219560 && kSpellSlice.last == 219619);
        CHECK(SPELL_SERPENT_STRIKE == 219560 && SPELL_DREAM_SERPENT_LOOK == 219578);
        CHECK(SPELL_SERPENT_STRIKE + kSpellCount - 1 == SPELL_DREAM_SERPENT_LOOK);
        for (std::uint32_t id = SPELL_SERPENT_STRIKE; id <= SPELL_DREAM_SERPENT_LOOK; ++id)
            CHECK(kSpellSlice.Contains(id));
        CHECK(WailingCavernsRework::kSpellsCobrahn.first == kSpellSlice.first);
        CHECK(!kSpellSlice.Contains(WailingCavernsRework::kSpellsKit.first));
        CHECK(kCreatureSlice.first == 301770 && kCreatureSlice.last == 301774);
        CHECK(kCreatureSlice.Contains(NPC_DREAM_SERPENT) && kCreatureSlice.Contains(NPC_WAKING_LIGHT));
        CHECK(NPC_DREAM_SERPENT != NPC_WAKING_LIGHT);
        CHECK(WailingCavernsRework::kCreaturesReservation.Contains(NPC_DREAM_SERPENT));
        CHECK(!WailingCavernsRework::kCreaturesShared.Contains(NPC_DREAM_SERPENT));
        CHECK(kGameObjectSlice.first == 301547 && kGameObjectSlice.Contains(GO_WAKING_LIGHT));
        CHECK(WailingCavernsRework::kGameObjectsReservation.Contains(GO_WAKING_LIGHT));
        CHECK(!WailingCavernsRework::kGameObjectsShared.Contains(GO_WAKING_LIGHT));
        // the tags: drill row 4's block 670-679, one name each
        std::set<std::uint32_t> tags;
        std::set<std::string> names;
        for (DrillTag const& d : kDrillTags)
        {
            CHECK(d.tag >= 670 && d.tag <= 679 && d.name != nullptr);
            tags.insert(d.tag);
            names.insert(d.name);
        }
        CHECK(tags.size() == kDrillTags.size() && names.size() == kDrillTags.size());
        // the texts: group 0 the stock aggro yell, 1-6 the rev's
        CHECK(SAY_AGGRO == 0 && EMOTE_SLUMBER == 1 && EMOTE_SHIMMER == 2 && EMOTE_STAGGER == 3 && SAY_MERGE == 4
            && EMOTE_TWIN_RISE == 5 && SAY_DEATH == 6);
        CHECK(kDisplaySerpent == 4435 && kEmoteRear == 474);
        CHECK(std::string(kSerpentScriptName) == "npc_wc_dream_serpent");
    }

    void TestTune()
    {
        // CB2 / CB3 (S:749-755, 869-870)
        CHECK(Tune::kStrikeEveryMs == 10000 && Tune::kStrikeFirstMs == 10000);
        CHECK(Tune::kRearMs == 3000 && Tune::kShimmerMs == 1500);
        CHECK(Near(Tune::kLaneWidthYd, 8.f));
        CHECK(Near(Tune::kStrikePct.normal, 30.f) && Near(Tune::kStrikePct.heroic, 60.f));
        CHECK(Tune::kStaggerDamage.normal == 100 && Tune::kStaggerDamage.heroic == 3750);     // U2 B amended
        CHECK(Tune::kRecoilMs == 6000 && Tune::kRecoilPct == 25);
        CHECK(Tune::kNoDreamerSpeedup == 2);
        // CB5 (S:760-763)
        CHECK(Near(Tune::kMergePct, 30.f) && Near(Tune::kMergedStrikePct, 40.f) && Tune::kMergedWarnMs == 2000);
        CHECK(Tune::kVenomBiteHundredths == 100 && Tune::kVenomBiteMs == 10000 && Tune::kVenomBiteCap == 5);
        // CB6 / CB7 (S:875-876, s7 #29 A)
        CHECK(Tune::kHealCastMs == 2500 && Tune::kHealFirstMs == 12000 && Tune::kHealEveryMs == 20000);
        CHECK(Near(Tune::kHealPct.normal, 5.f) && Near(Tune::kHealPct.heroic, 10.f));
        CHECK(Tune::kBoltCastMs == 3000 && Near(Tune::kBoltPct.normal, 8.f) && Near(Tune::kBoltPct.heroic, 16.f));
        // heroic (S:799-815)
        CHECK(Tune::kTwinWindowMs == 10000 && Near(Tune::kTwinRisePct, 30.f));
        CHECK(Near(Tune::kSoulGapStepPct, 5.f) && Near(Tune::kSoulStepMul, 0.10f));
        CHECK(Tune::kTerrorEveryMs == 5000 && Tune::kTerrorHundredths == 100);
        CHECK(Near(Tune::kShudderPct, 5.f));
        CHECK(Tune::kVenomStrikeHundredths == 500 && Tune::kVenomStrikeMs == 10000);
        CHECK(Tune::kCrossAtStacks == DungeonKit::CrossingRules{}.crossAtStacks);
        // the dream plan (S0's table, s7 #20 A): the portal north of him, 1 place / no limit, 20 s / the fight
        WailingCavernsRework::DreamPlan const& plan = WailingCavernsRework::kDreamPlans[WailingCavernsRework::
            LORD_COBRAHN];
        CHECK(plan.lord == WailingCavernsRework::LORD_COBRAHN);
        CHECK(Near(plan.portal.x, -136.1f) && Near(plan.portal.y, 414.4f) && Near(plan.portal.z, -71.9f));
        CHECK(plan.places.normal == 1 && plan.places.heroic == 0);
        CHECK(plan.dreamLimitMs.normal == 20000 && plan.dreamLimitMs.heroic == 0);
        CHECK(plan.firstMs.normal == 15000 && plan.firstMs.heroic == 0 && plan.everyMs == 30000);
        // the portal is 15 yd north of his spawn
        float const fromSpawn = DungeonKit::Distance(Spawn(), { plan.portal.x, plan.portal.y });
        CHECK(fromSpawn > 14.5f && fromSpawn < 15.5f);
        // health (s3.6): the shared normal pool and each heroic body
        CHECK(WailingCavernsRework::Health::kCobrahn.normal == 32000);
        CHECK(WailingCavernsRework::Health::kCobrahn.heroic == 200000);
    }

    void TestStrikeTiming()
    {
        CHECK(ShimmerDelayMs() == 1500);
        CHECK(ShimmerDelayMs() + Tune::kShimmerMs == Tune::kRearMs);   // one strike: both lanes land together
        CHECK(FirstRearMs() == 7000);
        // normal: 10 s whatever the soul or the dream
        CHECK(StrikePeriodFor(false, 0, false).ms == 10000 && !StrikePeriodFor(false, 0, false).floored);
        CHECK(StrikePeriodFor(false, 9, true).ms == 10000);
        // heroic
        CHECK(StrikePeriodFor(true, 0, true).ms == 10000);
        CHECK(StrikePeriodFor(true, 0, false).ms == 5000);              // nobody dreaming: twice as often
        CHECK(StrikePeriodFor(true, 5, true).ms == 6667);               // 10% faster a stack
        CHECK(StrikePeriodFor(true, 2, false).ms == 4167);
        StrikePeriod const floored = StrikePeriodFor(true, 6, false);   // 10 / 1.6 / 2 = 3.1 s
        CHECK(floored.ms == Tune::kStrikeFloorMs && floored.floored);
        CHECK(!StrikePeriodFor(true, 4, false).floored);                // 3.57 s
        CHECK(StrikePeriodFor(true, 20, false).ms == Tune::kStrikeFloorMs);
    }

    void TestNumbers()
    {
        CHECK(Near(StrikePct(false, false, 0), 30.f));
        CHECK(Near(StrikePct(false, false, 7), 30.f));                  // no One Soul on normal
        CHECK(Near(StrikePct(false, true, 0), 40.f));
        CHECK(Near(StrikePct(true, false, 0), 60.f));
        CHECK(Near(StrikePct(true, false, 2), 72.f));
        CHECK(Near(BoltPct(false, 3), 8.f) && Near(BoltPct(true, 0), 16.f) && Near(BoltPct(true, 1), 17.6f));
        CHECK(!Staggered(99, false) && Staggered(100, false));
        CHECK(!Staggered(3749, true) && Staggered(3750, true));
        CHECK(MergeDue(false, false, 30.f) && MergeDue(false, false, 12.f));
        CHECK(!MergeDue(false, false, 30.5f) && !MergeDue(false, true, 20.f) && !MergeDue(true, false, 10.f));
        CHECK(HealAmount(false, 32004) == 1600 && HealAmount(true, 200000) == 20000);
        // the stagger: one normal DPS at about 33 (U2: 100 in 3 s, under the spec's 60), two heroic dreamers at 1,250
        CHECK(Near(StaggerDps(false), 100.f / 3.f) && Near(StaggerDps(true), 1250.f));
    }

    void TestOneSoul()
    {
        CHECK(OneSoulStacks(50.f, 50.f) == 0);
        CHECK(OneSoulStacks(50.f, 45.1f) == 0);
        CHECK(OneSoulStacks(50.f, 45.f) == 1);
        CHECK(OneSoulStacks(45.f, 50.f) == 1);
        CHECK(OneSoulStacks(60.f, 40.f) == 4);
        CHECK(OneSoulStacks(100.f, 0.f) == 20 && OneSoulStacks(100.f, 0.f) == Tune::kSoulCeiling);
        CHECK(Near(SoulMultiplier(0), 1.f) && Near(SoulMultiplier(2), 1.2f));
        // S:826: a 10% gap is 20% more damage
        CHECK(Near(SoulMultiplier(OneSoulStacks(55.f, 45.f)), 1.2f));
    }

    void TestBars()
    {
        CHECK(NextBar(true, true, true) == Bar::Slumber);
        CHECK(NextBar(false, true, true) == Bar::Heal);
        CHECK(NextBar(false, false, true) == Bar::Bolt);
        CHECK(NextBar(false, false, false) == Bar::None);
        CHECK(std::string(BarName(Bar::Heal)) == "heal");
        // F-1c (R-1-N M1): a bar with no cast running is lost (it failed on completion); a running cast or none is not
        CHECK(BarLost(Bar::Bolt, false) && BarLost(Bar::Slumber, false) && BarLost(Bar::Heal, false));
        CHECK(!BarLost(Bar::Bolt, true) && !BarLost(Bar::None, false) && !BarLost(Bar::None, true));
        // F-1c (R-1-N N1): a failed heal is a kick only while he stands (heroic: his fall interrupts it)
        CHECK(HealFailCountsAsKick(Bar::Heal, false) && !HealFailCountsAsKick(Bar::Heal, true));
        CHECK(!HealFailCountsAsKick(Bar::Bolt, false) && !HealFailCountsAsKick(Bar::Slumber, false));
        // CB6: normal always him; heroic the standing body with less health
        CHECK(HealTarget(false, 40.f, true, 10.f, true) == Body::Cobrahn);
        CHECK(HealTarget(true, 40.f, true, 10.f, true) == Body::Serpent);
        CHECK(HealTarget(true, 10.f, true, 40.f, true) == Body::Cobrahn);
        CHECK(HealTarget(true, 30.f, true, 30.f, true) == Body::Cobrahn);
        CHECK(HealTarget(true, 40.f, true, 0.f, false) == Body::Cobrahn);   // the held serpent is never healed
        CHECK(HealTarget(true, 0.f, false, 40.f, true) == Body::Serpent);
        CHECK(HealTarget(true, 0.f, false, 0.f, false) == Body::None);
    }

    void TestTwinDeath()
    {
        CHECK(OnLethal(false) == LethalCall::Hold);
        CHECK(OnLethal(true) == LethalCall::BothDie);
        TwinDeathClock clock;
        CHECK(!clock.Open() && clock.Fallen() == Body::None);
        CHECK(!clock.Update(20000));                // nothing lies: no rise
        CHECK(clock.Fell(Body::Serpent));
        CHECK(!clock.Fell(Body::Cobrahn));          // the second is BothDie, not a window
        CHECK(clock.Fallen() == Body::Serpent && clock.LeftMs() == 10000);
        CHECK(!clock.Update(9999));
        CHECK(clock.LeftMs() == 1);
        CHECK(clock.Update(1));                     // the window ran out: the serpent rises
        CHECK(!clock.Update(5000));                 // once
        clock.Close();
        CHECK(!clock.Open() && clock.Fell(Body::Cobrahn) && clock.Fallen() == Body::Cobrahn);
        clock.Close();
        CHECK(!clock.Fell(Body::None));
    }

    void TestTerrors()
    {
        std::uint32_t clock = 0;
        CHECK(TerrorTicks(clock, 4999) == 0 && clock == 4999);
        CHECK(TerrorTicks(clock, 1) == 1 && clock == 0);
        CHECK(TerrorTicks(clock, 12000) == 2 && clock == 2000);
        // 20 s in one world is 4 stacks; the spec's pace (S:822): about 30% taken at 20 s, about 75% at 30 s
        std::uint32_t c = 0;
        std::uint32_t stacks = 0;
        for (std::uint32_t t = 0; t < 20000; t += Tune::kPollMs)
            stacks += TerrorTicks(c, Tune::kPollMs);
        CHECK(stacks == 4 && stacks == Tune::kCrossAtStacks);
        CHECK(TerrorTakenPct(20) > 25.f && TerrorTakenPct(20) < 40.f);
        CHECK(TerrorTakenPct(30) > 65.f && TerrorTakenPct(30) < 90.f);
        CHECK(Near(TerrorTakenPct(4), 0.f));
    }

    // The lanes from the serpent's spot (his spawn) to the wall of his room (NM: lanes south 10-14 yd, north 44).
    void TestLanes()
    {
        DungeonKit::Arena const room = WailingCavernsRework::CobrahnArena();
        float const z = WailingCavernsRework::kCobrahnSpawn.z;
        CHECK(room.Contains(Spawn(), z));
        Vec2 const s = Spawn();
        DungeonKit::LinePath const north = StrikeLane(s, z, { s.x + 10.f, s.y }, 0.f, room);
        CHECK(north.clipped && north.length > 30.f && north.length < 50.f);
        CHECK(Near(north.facing, 0.f, 0.01f));
        DungeonKit::LinePath const south = StrikeLane(s, z, { s.x - 3.f, s.y }, 0.f, room);
        CHECK(south.clipped && south.length < 20.f && south.length >= Tune::kLaneMinYd);
        // a target on the serpent's spot keeps the fallback facing and the minimum length
        DungeonKit::LinePath const onTop = StrikeLane(s, z, s, 1.5f, room);
        CHECK(Near(onTop.facing, 1.5f) && onTop.length >= Tune::kLaneMinYd);
        // the lane always reaches past its target (it goes through the player)
        Vec2 const ranged{ s.x + 20.f, s.y + 5.f };
        DungeonKit::LinePath const through = StrikeLane(s, z, ranged, 0.f, room);
        CHECK(through.length > DungeonKit::Distance(s, ranged));
        // the portal spot is in the room and not on the south lanes' side
        WailingCavernsRework::DreamPlan const& plan = WailingCavernsRework::kDreamPlans[WailingCavernsRework::
            LORD_COBRAHN];
        CHECK(room.Contains({ plan.portal.x, plan.portal.y }, plan.portal.z));
        // the tank's spot: 8 yd east and west, both in the room, neither on the portal
        for (Vec2 const& c : ParkCandidates(s))
        {
            CHECK(Near(DungeonKit::Distance(s, c), Tune::kParkOffsetYd, 0.05f));
            CHECK(room.Contains(c, z));
            CHECK(DungeonKit::Distance(c, { plan.portal.x, plan.portal.y }) > 15.f);
        }
        std::array<Vec2, 2> const park = ParkCandidates(s);
        CHECK(park[0].y > s.y && park[1].y < s.y);     // +y is west: west first, then east
        CHECK(Near(park[0].x, s.x, 0.05f) && Near(park[1].x, s.x, 0.05f));
    }

    void TestEcho()
    {
        CHECK(Near(kSerpentEcho.widthYd, 8.f) && kSerpentEcho.warnMs == 2000 && Near(kSerpentEcho.pct, 60.f));
        CHECK(kSerpentEcho.weakened && kSerpentEcho.everyMs == 10000);
        CHECK(kSerpentEcho.spellId == SPELL_SERPENT_STRIKE && kSerpentEcho.tag == TAG_STRIKE_MERGED);
    }

    // The wiring: D1's lord wiring and its three pitfalls (every bundle end path guarded by Armed, the _ending flag
    // before each, no DwellSoaks mutated from its own callback: this fight has none), the two bodies, the doors.
    void TestSource()
    {
        std::string const text = ReadFile(SourceDir() / "boss_lord_cobrahn_rework.cpp");
        CHECK(!text.empty());
        CHECK(Has(text, "WailingCavernsRework::NoAssist(me);"));
        CHECK(Count(text, "WailingCavernsRework::NoAssist(me);") == 2);     // the boss and the serpent
        std::size_t const update = text.find("void UpdateAI(uint32 diff) override");
        CHECK(update != std::string::npos);
        CHECK(text.find("WailingCavernsRework::NoAssist(me);", update) < text.find("UpdateVictim();", update));
        // F-1c (R-1-N M1): the lost-bar check runs before the bar gate and the melee; N1: the kick needs him standing
        std::size_t const gate = text.find("if (me->HasUnitState(UNIT_STATE_CASTING) || _bar.bar != Bar::None)");
        CHECK(gate != std::string::npos && Count(text, "CheckBar();") == 1);
        CHECK(text.find("CheckBar();") < gate && gate < text.find("DoMeleeAttackIfReady();", gate));
        CHECK(text.find("CheckBar();") > text.find("bool const fighting = !fallen && UpdateVictim();"));
        CHECK(Has(text, "BarLost(_bar.bar, me->FindCurrentSpellBySpellId(_bar.spell) != nullptr)"));
        CHECK(Has(text, "if (HealFailCountsAsKick(_bar.bar, _myBody.Fallen()))"));
        CHECK(Has(text, "LordDreamFight(me, LORD_COBRAHN)"));
        CHECK(Has(text, "_dream.Arm(me, std::move(spec));"));
        CHECK(text.find("spec.dream.onWake") < text.find("_dream.Arm(me, std::move(spec));"));
        CHECK(text.find("spec.dream.onEnter") < text.find("_dream.Arm(me, std::move(spec));"));
        CHECK(text.find("spec.portal.onClosed") < text.find("_dream.Arm(me, std::move(spec));"));
        CHECK(Has(text, "if (_dream.HoldsEvade(me, why))"));
        CHECK(text.find("if (_dream.HoldsEvade(me, why))") < text.find("BossAI::EnterEvadeMode(why);"));
        CHECK(text.find("_dream.Reset(me);") < text.find("_Reset();"));
        CHECK(text.find("_dream.OwnerDied(me);") < text.find("BossAI::JustDied(killer);"));
        // pitfall 1: every bundle end path guarded by Armed; pitfall 2: _ending set before it
        CHECK(Count(text, "if (_dream.Armed())") == 3);
        for (char const* call : { "_dream.Reset(me);", "_dream.Evaded(me);", "_dream.OwnerDied(me);" })
        {
            std::size_t const at = text.find(call);
            CHECK(at != std::string::npos);
            std::size_t const ending = text.rfind("_ending = true;", at);
            std::size_t const guard = text.rfind("if (_dream.Armed())", at);
            CHECK(ending != std::string::npos && guard != std::string::npos && ending < guard && at - ending < 200);
        }
        CHECK(Has(text, "_dream.OnSummonDied(me, summon);"));
        CHECK(Has(text, "_dream.Describe(d);"));
        CHECK(Has(text, "if (!fighting && !fallen && !_dream.Holding(me))"));
        CHECK(Has(text, "_dream.OpenPortal(me, _portalSpot)"));
        // heroic: the open door and the whole-fight Fragment (KT-WC's "How a lord uses it")
        CHECK(Has(text, "CobrahnCrossing()") && Has(text, "_crossing.Open(me, _dream.World(), portal, light"));
        CHECK(Has(text, "_crossing.Update(me, _dream.World(), diff);") && Has(text, "_crossing.Clear(me);"));
        CHECK(Has(text, "_dream.SpawnCarried(me, _portalSpot, true)"));
        CHECK(Has(text, "spec.stacksOf") && Has(text, "spec.onCross"));
        // rule 78: every lane by its world; the Shudder in both
        CHECK(Has(text, "DungeonKit::DreamSide::Dream, _heroic);"));
        CHECK(Has(text, "DungeonKit::DreamSide::Awake, _heroic);"));
        // KT-ST F49: the both-world hit is the kit's, through the re-export (kit_dream_worlds_test pins its shape)
        CHECK(Has(text, "return WailingCavernsRework::HitBothWorlds(me, targets, pct, spellId, school, tag);"));
        CHECK(Has(text, "ApplyDreamSide(ref, side);"));
        // the bodies: the pool on normal, the held bodies and the kill-together pair on heroic
        CHECK(Has(text, "_pool.Engage(me);") && Has(text, "_pool.DamageTaken(serpent, attacker, damage, type);"));
        CHECK(Has(text, "_serpentBody.Intercept(serpent, damage);") && Has(text, "_myBody.Intercept(me, damage);"));
        CHECK(Has(text, "Mechanic::AddKillTogether(d, together);"));
        CHECK(Has(text, "_finishPending = true;"));         // rule 41: his finish queued out of SummonedCreatureDies
        CHECK(Has(text, "RegisterDungeonReworkCreatureAI(npc_wc_dream_serpent"));
        CHECK(Has(text, "WailingCavernsTest::RegisterBoss(\"cobrahn\""));
        CHECK(Has(text, "void AddSC_boss_lord_cobrahn_rework()"));
        // never a WRONG look (s3.10): SV 15199 as a ground shimmer, Fitful Dream's sleep pose
        CHECK(!Has(text, "15199") && !Has(text, "12437"));
    }
}

int main()
{
    TestSlice();
    TestTune();
    TestStrikeTiming();
    TestNumbers();
    TestOneSoul();
    TestBars();
    TestTwinDeath();
    TestTerrors();
    TestLanes();
    TestEcho();
    TestSource();
    return Report("wailing_caverns_cobrahn_test");
}
