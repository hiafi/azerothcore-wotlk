// Host tests for MutanusLogic.h (Wailing Caverns D9, Mutanus the Devourer 3654 with the reworked Naralex awakening):
// the slice, the helpers and the tags (drill row 9's block); the numbers against the Build spec (S:1751-1776) and the
// rulings (s7 #9 A, #10 A, #12 A, #13 A, #18 A, #27 A); the thorns of a dream (Nothing Wasted, the ring, the stake),
// the spill ring against the chamber (rule 82, s7 #18 A), eating and Fed (the normal cap), the keep-away pick (at most
// a dozen), the bars' order, the hard mode's thresholds (once, highest first, re-armed), the Disciple's look and menu
// by the state (rule 34: never option 1 to a bot); and the source wiring of both files (KT-WC's bundle and D1 / D3's
// lord wiring list, the scene, the hard mode's hooks, sections apart).
#include "../src/WailingCaverns/MutanusLogic.h"
#include "check.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <random>
#include <set>
#include <sstream>
#include <string>
#include <vector>

using namespace WailingCavernsMutanus;
using DungeonKit::Vec2;
namespace R = WailingCavernsRework;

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

    // The body of a member function (from its signature to the next "\n    }\n" at member indent).
    std::string Body(std::string const& text, char const* signature)
    {
        std::size_t const at = text.find(signature);
        if (at == std::string::npos)
            return {};
        std::size_t const end = text.find("\n    }\n", at);
        return text.substr(at, end == std::string::npos ? std::string::npos : end - at);
    }

    Vec2 Bed()
    {
        return R::kNaralexBed.XY();
    }

    void TestSlice()
    {
        CHECK(kSpellSlice.first == 219830 && kSpellSlice.last == 219889);
        CHECK(kCreatureSlice.first == 301810 && kCreatureSlice.last == 301824);
        CHECK(kGameObjectSlice.first == 301554 && kGameObjectSlice.last == 301556);
        std::vector<std::uint32_t> const spells = { SPELL_NARALEX_NIGHTMARE, SPELL_DREAM_SELF, SPELL_PULL_THORN,
            SPELL_THORN_PULLED, SPELL_THORN_PULL_LOOK, SPELL_UNRAVELING, SPELL_DREAM_LUNGE, SPELL_FED,
            SPELL_FED_HARD_MODE, SPELL_DEVOUR, SPELL_DEVOUR_PULL, SPELL_NIGHTMARE_PORTAL, SPELL_THUNDERCRACK,
            SPELL_THUNDERCRACK_HIT, SPELL_TERRIFY, SPELL_TERRIFY_HIT, SPELL_TERRIFY_FEAR };
        CHECK(spells.size() == kSpellCount);
        std::set<std::uint32_t> unique(spells.begin(), spells.end());
        CHECK(unique.size() == spells.size());
        for (std::uint32_t id : spells)
            CHECK(id >= kSpellSlice.first && id <= kSpellSlice.last);
        // contiguous from the slice's start (the DT file declares them in the same order)
        CHECK(*unique.begin() == 219830 && *unique.rbegin() == 219830 + kSpellCount - 1);
        for (std::uint32_t id : { std::uint32_t(NPC_DREAM_MUTANUS), std::uint32_t(NPC_DREAM_NARALEX),
            std::uint32_t(NPC_NIGHTMARE_THORN), std::uint32_t(NPC_NIGHTMARE_PORTAL) })
            CHECK(id >= kCreatureSlice.first && id <= kCreatureSlice.last);
        CHECK(GO_DREAM_THORN >= kGameObjectSlice.first && GO_DREAM_THORN <= kGameObjectSlice.last);
        // never inside D9H's slices (section 3.3)
        CHECK(kSpellSlice.last < R::kSpellsWakeAll.first);
        CHECK(kCreatureSlice.last < 301825);
        // the stock entries reused
        CHECK(R::NPC_MUTANUS == 3654 && R::NPC_NIGHTMARE_ECTOPLASM == 5763 && R::NPC_DISCIPLE == 3678
            && R::NPC_NARALEX == 3679);
        // the shared spells used: the Disciple's channel and Owl Form (S0), the red portal GO (S0)
        CHECK(R::SPELL_DISCIPLE_AWAKENING == 219403 && R::SPELL_DISCIPLE_OWL_FORM == 219402);
        CHECK(R::GO_NIGHTMARE_PORTAL == 301541);
    }

    void TestTags()
    {
        std::set<std::uint32_t> seen;
        for (DrillTag const& t : kDrillTags)
        {
            CHECK(t.tag >= 720 && t.tag <= 729);           // drill row 9's block (section 3.9)
            CHECK(seen.insert(t.tag).second);
        }
        CHECK(TAG_KEEP_AWAY == 720 && TAG_KEEP_AWAY_DRILL == 721 && TAG_PORTAL == 722 && TAG_THORN == 723
            && TAG_THUNDERCRACK == 724 && TAG_TERRIFY == 725 && TAG_LUNGE == 726 && TAG_DEVOUR == 727);
        // rule 29: only 721 is the drill's alone
        for (DrillTag const& t : kDrillTags)
            CHECK(t.live == (t.tag != TAG_KEEP_AWAY_DRILL));
    }

    void TestTune()
    {
        // health (s3.6): normal 38,000 is S0's binding; heroic 500,000 H's; the hard mode 800,000 here
        CHECK(Tune::kHardModeHealth == 800000 && R::Health::kMutanus.normal == 38000
            && R::Health::kMutanus.heroic == 500000);
        CHECK(Tune::kEctoplasmHealth(Tier::Normal) == 600 && Tune::kEctoplasmHealth(Tier::Heroic) == 12000
            && Tune::kEctoplasmHealth(Tier::HardMode) == 15000);
        CHECK(Tune::kThornHealth(Tier::Heroic) == 5000 && Tune::kThornHealth(Tier::HardMode) == 6000);
        // the Build spec's rows
        CHECK(Tune::kNightmareCastMs == 2000);
        CHECK(Tune::kThornsBase(Tier::Normal) == 3 && Tune::kThornsBase(Tier::Heroic) == 6
            && Tune::kThornsBase(Tier::HardMode) == 6);
        CHECK(Tune::kThornUseMs == 1000 && Tune::kUnravelPct == 10 && Tune::kUnravelMs == 15000);
        CHECK(Tune::kLungeWindupMs == 2000 && Near(Tune::kLungeAngleDeg, 60.f) && Near(Tune::kLungeLengthYd, 12.f));
        CHECK(Tune::kLungeEveryMs(Tier::Normal) == 5000 && Tune::kLungeEveryMs(Tier::Heroic) == 4000);
        CHECK(Near(Tune::kLungePct(Tier::Normal), 20.f) && Near(Tune::kLungePct(Tier::Heroic), 50.f)
            && Near(Tune::kLungePct(Tier::HardMode), 60.f));
        CHECK(Tune::kEatHealPct == 5 && Tune::kFedPct(Tier::Normal) == 10 && Tune::kFedPct(Tier::HardMode) == 15);
        CHECK(Tune::kFedCap(Tier::Normal) == 5 && Tune::kFedCap(Tier::Heroic) == 255);
        CHECK(Tune::kDevourCastMs == 2500 && Tune::kDevourEveryMs == 20000 && Near(Tune::kDevourReachYd, 20.f));
        CHECK(Tune::kCrackWindupMs == 2000 && Tune::kCrackFirstMs == 10000);
        CHECK(Tune::kCrackEveryMs(Tier::Normal) == 18000 && Tune::kCrackEveryMs(Tier::Heroic) == 15000);
        CHECK(Near(Tune::kCrackRadiusYd(Tier::Normal), 10.f) && Near(Tune::kCrackRadiusYd(Tier::Heroic), 12.f));
        CHECK(Near(Tune::kCrackPct(Tier::Normal), 30.f) && Near(Tune::kCrackPct(Tier::Heroic), 60.f)
            && Near(Tune::kCrackPct(Tier::HardMode), 75.f));
        CHECK(Tune::kTerrifyCastMs == 2000 && Tune::kTerrifyFirstMs == 20000 && Tune::kFearMs == 2000);
        CHECK(Tune::kTerrifyEveryMs(Tier::Normal) == 25000 && Tune::kTerrifyEveryMs(Tier::Heroic) == 20000);
        CHECK(Near(Tune::kTerrifyPct(Tier::Normal), 0.f) && Near(Tune::kTerrifyPct(Tier::Heroic), 30.f)
            && Near(Tune::kTerrifyPct(Tier::HardMode), 40.f));
        // the plan's portal (S0's table): 1 / 2 places, 10 s, a dream up to 12 s, first 15 s, every 30 s
        CHECK(R::kMutanusDreamPlan.places(false) == 1 && R::kMutanusDreamPlan.places(true) == 2);
        CHECK(R::kMutanusDreamPlan.openMs == 10000 && R::kMutanusDreamPlan.dreamLimitMs(false) == 12000);
        CHECK(R::kMutanusDreamPlan.firstMs(false) == 15000 && R::kMutanusDreamPlan.everyMs == 30000);
        CHECK(FirstNightmareBarMs(15000) == 13000 && FirstNightmareBarMs(1000) == 0);
        // tiers
        CHECK(TierOf(false, false) == Tier::Normal && TierOf(true, false) == Tier::Heroic);
        CHECK(TierOf(true, true) == Tier::HardMode && TierOf(false, true) == Tier::Normal);   // heroic only
        // the scene: the 10 s channel; Naralex's lines at 367900's pace
        CHECK(Tune::kRitualMs == 10000 && Tune::kNaralexPulledMs == 7000 && Tune::kNaralexFarewellMs == 14000);
    }

    void TestThorns()
    {
        // normal never grows (Nothing Wasted is heroic)
        CHECK(ThornsThisDream(Tier::Normal, 0).count == 3 && ThornsThisDream(Tier::Normal, 9).count == 3);
        CHECK(ThornsThisDream(Tier::Heroic, 0).count == 6 && ThornsThisDream(Tier::Heroic, 3).count == 9);
        CHECK(ThornsThisDream(Tier::HardMode, 2).count == 8);
        ThornCount const big = ThornsThisDream(Tier::Heroic, 1000);
        CHECK(big.count == Tune::kThornsCeiling && big.ceiling);
        CHECK(!ThornsThisDream(Tier::Heroic, Tune::kThornsCeiling - 6).ceiling);
        // the ring: neighbors at least the spacing apart, never under 4 yd, every thorn inside the chamber
        R::Arena const room = R::NaralexChamberArena();
        for (std::uint32_t n = 1; n <= Tune::kThornsCeiling; ++n)
        {
            float const r = ThornRingRadius(n);
            CHECK(r >= Tune::kThornRingMinYd);
            for (float start : { 0.f, 1.3f, 4.9f })
            {
                std::vector<Vec2> spots;
                for (std::uint32_t i = 0; i < n; ++i)
                    spots.push_back(ThornSpot(Bed(), i, n, start));
                for (std::uint32_t i = 0; i < n; ++i)
                {
                    CHECK(Near(DungeonKit::Distance(spots[i], Bed()), r, 0.02f));
                    CHECK(room.Contains(spots[i], R::kMutanusStop.z));
                    for (std::uint32_t j = i + 1; j < n; ++j)
                        CHECK(DungeonKit::Distance(spots[i], spots[j]) >= Tune::kThornSpacingYd - 0.01f);
                }
            }
        }
        // the stake and the wake
        CHECK(EctoplasmsForLeft(3, 0) == 3 && EctoplasmsForLeft(3, 2) == 1 && EctoplasmsForLeft(3, 3) == 0);
        CHECK(EctoplasmsForLeft(6, 9) == 0);
        CHECK(DreamDoneByThorns(3, 3) && !DreamDoneByThorns(3, 2) && !DreamDoneByThorns(0, 0));
        // the lunge reaches the whole ring at the ceiling? no: the ring may outgrow it (logged ceiling); at the base
        // counts the cone's 12 yd covers every thorn
        CHECK(ThornRingRadius(6) < Tune::kLungeLengthYd && ThornRingRadius(3) < Tune::kLungeLengthYd);
    }

    void TestSpill()
    {
        R::Arena const room = R::NaralexChamberArena();
        std::mt19937 rng(43);
        std::uniform_real_distribution<float> u01(0.f, 1.f);
        double sumR2 = 0.0;
        int const n = 4000;
        int inside = 0;
        for (int i = 0; i < n; ++i)
        {
            Vec2 const c = SpillCandidate(Bed(), u01(rng), u01(rng));
            float const d = DungeonKit::Distance(c, Bed());
            CHECK(d >= Tune::kSpillMinYd - 0.01f && d <= Tune::kSpillMaxYd + 0.01f);
            sumR2 += double(d) * d;
            if (room.Contains(c, R::kMutanusStop.z))
                ++inside;
        }
        // uniform over the ring's area: the mean of r^2 is the middle of r0^2 and r1^2
        double const want = (Tune::kSpillMinYd * Tune::kSpillMinYd + Tune::kSpillMaxYd * Tune::kSpillMaxYd) / 2.0;
        CHECK(std::fabs(sumR2 / n - want) < want * 0.03);
        // NM: ground within 20 yd of the bed is near whole (s7 #18 A): nearly every candidate is in the chamber
        CHECK(inside > n * 9 / 10);
        // the ring's corners
        CHECK(Near(DungeonKit::Distance(SpillCandidate(Bed(), 0.f, 0.f), Bed()), Tune::kSpillMinYd));
        CHECK(Near(DungeonKit::Distance(SpillCandidate(Bed(), 1.f, 0.5f), Bed()), Tune::kSpillMaxYd));
        // the crawl: from the ring's inner edge to his stop takes several seconds at half a walk (rule 18)
        float const crawlYd = Tune::kSpillMinYd - DungeonKit::Distance(R::kMutanusStop.XY(), Bed()) - Tune::kEatReachYd;
        CHECK(crawlYd / Tune::kCrawlSpeedYdS >= 3.5f);
        // the stop, the ritual spot and the portal are beside the bed, in the chamber (NM misfit 2)
        CHECK(room.Contains(R::kMutanusStop.XY(), R::kMutanusStop.z));
        CHECK(room.Contains(R::kRitualSpot.XY(), R::kRitualSpot.z));
        CHECK(room.Contains(R::kMutanusDreamPlan.portal.XY(), R::kMutanusDreamPlan.portal.z));
        CHECK(DungeonKit::Distance(R::kMutanusDreamPlan.portal.XY(), Bed()) < 8.f);
        CHECK(DungeonKit::Distance(R::kMutanusStop.XY(), Bed()) < 4.f);
    }

    void TestEat()
    {
        // normal: Fed to 5, then capped (the heal still lands); the next dream keeps 3 thorns
        std::uint32_t fed = 0;
        std::uint32_t eaten = 0;
        for (int i = 0; i < 7; ++i)
        {
            EatResult const r = Eat(Tier::Normal, fed, eaten);
            CHECK(r.capped == (i >= 5));
            CHECK(r.nextThorns == 3);
            fed = r.fedStacks;
            eaten = r.eaten;
        }
        CHECK(fed == 5 && eaten == 7);
        // heroic: no cap; every eaten thing is one more thorn in every later dream
        fed = 0;
        eaten = 0;
        for (int i = 0; i < 12; ++i)
        {
            EatResult const r = Eat(Tier::Heroic, fed, eaten);
            CHECK(!r.capped && r.nextThorns == 6 + r.eaten);
            fed = r.fedStacks;
            eaten = r.eaten;
        }
        CHECK(fed == 12);
        // the technical ceiling of the client's counter (rule 48)
        CHECK(Eat(Tier::Heroic, 255, 300).capped && Eat(Tier::Heroic, 255, 300).fedStacks == 255);
    }

    void TestKeepAway()
    {
        std::vector<float> dist;
        for (int i = 0; i < 20; ++i)
            dist.push_back(float((i * 7) % 20));
        std::vector<std::size_t> const pick = KeepAwayPick(dist);
        CHECK(pick.size() == Tune::kKeepAwayLive);
        for (std::size_t i = 1; i < pick.size(); ++i)
            CHECK(dist[pick[i - 1]] <= dist[pick[i]]);
        float worstPicked = 0.f;
        for (std::size_t i : pick)
            worstPicked = std::max(worstPicked, dist[i]);
        std::set<std::size_t> picked(pick.begin(), pick.end());
        for (std::size_t i = 0; i < dist.size(); ++i)
            if (!picked.count(i))
                CHECK(dist[i] >= worstPicked);
        CHECK(KeepAwayPick({ 3.f, 1.f }).size() == 2 && KeepAwayPick({ 3.f, 1.f }).front() == 1);
        CHECK(KeepAwayPick({}).empty());
    }

    void TestBars()
    {
        CHECK(NextBar(true, true, true, true) == Bar::Nightmare);
        CHECK(NextBar(false, true, true, true) == Bar::Devour);
        CHECK(NextBar(false, false, true, true) == Bar::Crack);
        CHECK(NextBar(false, false, false, true) == Bar::Terrify);
        CHECK(NextBar(false, false, false, false) == Bar::None);
        CHECK(std::string(BarName(Bar::Crack)) == "thundercrack");
    }

    void TestThresholds()
    {
        std::vector<Threshold> t{ { 20.f, false }, { 80.f, false }, { 60.f, false }, { 40.f, false } };
        auto noRearm = [](float) { return false; };
        CHECK(StepThresholds(t, 100.f, noRearm).empty());
        std::vector<float> f = StepThresholds(t, 55.f, noRearm);
        CHECK(f.size() == 2 && f[0] == 80.f && f[1] == 60.f);     // highest first
        CHECK(StepThresholds(t, 50.f, noRearm).empty());           // once
        f = StepThresholds(t, 19.f, noRearm);
        CHECK(f.size() == 2 && f[0] == 40.f && f[1] == 20.f);
        // the swallow's heal to 40%: 20 re-armed (D9H asks), 40 and above not
        auto rearm20 = [](float pct) { return pct == 20.f; };
        CHECK(StepThresholds(t, 40.f, rearm20).empty());
        f = StepThresholds(t, 20.f, rearm20);
        CHECK(f.size() == 1 && f[0] == 20.f);
        CHECK(StepThresholds(t, 10.f, rearm20).empty());
    }

    void TestScene()
    {
        using namespace WailingCavernsRework;
        // Idle and Flying: the instance's; Ritual and Fight: no gossip, unattackable; Waiting and Done: back
        CHECK(!DiscipleLookFor(AWAKE_IDLE).touch && !DiscipleLookFor(AWAKE_FLYING).touch);
        CHECK(DiscipleLookFor(AWAKE_RITUAL).touch && !DiscipleLookFor(AWAKE_RITUAL).gossip
            && !DiscipleLookFor(AWAKE_RITUAL).attackable);
        CHECK(!DiscipleLookFor(AWAKE_FIGHT).gossip && !DiscipleLookFor(AWAKE_FIGHT).attackable);
        CHECK(DiscipleLookFor(AWAKE_WAITING).gossip && DiscipleLookFor(AWAKE_WAITING).attackable);
        CHECK(DiscipleLookFor(AWAKE_DONE).gossip);
        // rule 34: a bot never sees option 1; option 0 follows the instance (off while the flag is armed)
        CHECK(!WakeOptionsFor(true, true, true).all && WakeOptionsFor(true, true, true).plain);
        CHECK(WakeOptionsFor(true, true, false).all && WakeOptionsFor(true, true, false).plain);
        CHECK(!WakeOptionsFor(false, true, false).plain && WakeOptionsFor(false, true, false).all);
        CHECK(!WakeOptionsFor(false, false, true).plain && !WakeOptionsFor(false, false, true).all);
        // the instance's half (S0): the writes D9 makes are allowed, the menu by the state
        CHECK(AwakeningSetAllowed(AWAKE_WAITING, AWAKE_RITUAL) && AwakeningSetAllowed(AWAKE_RITUAL, AWAKE_FIGHT));
        CHECK(AwakeningSetAllowed(AWAKE_RITUAL, AWAKE_WAITING) && AwakeningSetAllowed(AWAKE_FIGHT, AWAKE_WAITING));
        CHECK(!AwakeningSetAllowed(AWAKE_IDLE, AWAKE_RITUAL) && !AwakeningSetAllowed(AWAKE_FIGHT, AWAKE_DONE));
        CHECK(DiscipleMenu(AWAKE_WAITING) == kGossipMenuWaiting && DiscipleMenu(AWAKE_DONE) == kGossipMenuDone);
        // the scene's actions are distinct
        std::set<std::int32_t> actions{ ACTION_EMERGE, ACTION_NARALEX_WAKES, ACTION_DEVOURED, ACTION_TEST_RITUAL };
        CHECK(actions.size() == 4);
    }

    void TestFightSource()
    {
        std::string const text = ReadFile(SourceDir() / "boss_mutanus_the_devourer_rework.cpp");
        CHECK(!text.empty());
        // rule 29 and the hold (s10 #9 A, rule 77): NoAssist first; the hold before anything in EnterEvadeMode
        std::string const update = Body(text, "void UpdateAI(uint32 diff) override\n    {\n        "
            "WailingCavernsRework::NoAssist(me);");
        CHECK(!update.empty() && update.find("NoAssist(me);") < update.find("UpdateVictim()"));
        CHECK(Has(update, "if (!fighting && !_dream.Holding(me))"));
        std::string const evade = Body(text, "void EnterEvadeMode(EvadeReason why) override");
        CHECK(evade.find("_dream.HoldsEvade(me, why)") < evade.find("_dream.Evaded(me)"));
        CHECK(evade.find("_ending = true;") < evade.find("_dream.Evaded(me)"));
        CHECK(Has(evade, "SetAwakeningState(me, AWAKE_WAITING, \"wipe\")") && Has(evade, "DespawnOrUnsummon"));
        // D1's pitfalls: every bundle end path guarded by Armed(); _dream.Reset before _Reset
        std::string const reset = Body(text, "void Reset() override");
        CHECK(reset.find("if (_dream.Armed())") < reset.find("_dream.Reset(me);"));
        CHECK(reset.find("_dream.Reset(me);") < reset.find("_Reset();"));
        std::string const died = Body(text, "void JustDied(Unit* killer) override");
        CHECK(died.find("EndHardMode(true);") < died.find("_dream.OwnerDied(me);"));
        CHECK(died.find("_dream.OwnerDied(me);") < died.find("BossAI::JustDied(killer);"));
        CHECK(Has(died, "ACTION_NARALEX_WAKES"));
        // the pull: the verdict at every pull, the hard mode's health, the callbacks before Arm
        std::string const pull = Body(text, "void JustEngagedWith(Unit* who) override");
        CHECK(Has(pull, "SendMutanusVerdict(me, _hardMode);") && Has(pull, "CreateMutanusHardMode(*this)"));
        CHECK(Has(pull, "me->SetMaxHealth(Tune::kHardModeHealth);"));
        CHECK(pull.find("spec.dream.onEnter") < pull.find("_dream.Arm(me, std::move(spec));"));
        CHECK(pull.find("spec.dream.onWake") < pull.find("_dream.Arm(me, std::move(spec));"));
        CHECK(Has(pull, "LordDreamFight(me, kLordCount)"));
        CHECK(pull.find("OnBossPull(me, kKey, _hardMode);") > pull.find("SetMaxHealth"));
        // rule 78: the lunge in the dream; the waking hits awake (both while swallowed); the keep-away tank-only
        CHECK(Has(text, "ApplyDreamSide(ref, DungeonKit::DreamSide::Dream);"));
        CHECK(Has(text, "return _swallowed ? DungeonKit::DreamSide::Both : DungeonKit::DreamSide::Awake;"));
        CHECK(Has(text, "tank.roles = BossMechanics::Role::Tank;")
            && Has(text, "ApplyDreamSide(ref, DungeonKit::DreamSide::Awake, tank);"));
        CHECK(Has(text, ".Damage(0.f).TankDamage(0.f).NoTelegraph()"));
        // the thorns: dream jobs, completions queued, never handled inside onDone
        CHECK(Has(text, "_thornJobs.Open(me, go, DreamJob(std::move(spec)))"));
        CHECK(Has(text, "_thornDone.emplace_back("));
        CHECK(update.find("_thornJobs.Update(me, diff);") < update.find("FlushThornDone();"));
        // the kill order and the bots' descriptor (s7 #10 A, #12 A)
        CHECK(Has(text, "Condition::NearUnit(NPC_MUTANUS, Tune::kKeepAwayYd)"));
        CHECK(Has(text, "_dream.Describe(d);"));
        CHECK(Has(text, "d.dispels.emplace_back(uint32(SPELL_TERRIFY_FEAR)"));
        // R-1-N M1: a bar that ended with neither hook is dropped before the gate (as Skum's CheckBoltBar)
        CHECK(update.find("CheckBar();") < update.find("_bar.bar != Bar::None)\n            return;"));
        std::string const check = Body(text, "void CheckBar()");
        CHECK(Has(check, "me->FindCurrentSpellBySpellId(_bar.spell)") && Has(check, "RetryBar();"));
        // R-1-MU B1: a despawn re-enters DropFromPile, so ClearPile swaps the pile out before it despawns anything
        std::string const clear = Body(text, "void ClearPile(char const* why)");
        CHECK(!clear.empty() && clear.find("pile.swap(_pile);") < clear.find("DespawnOrUnsummon"));
        CHECK(Has(clear, ": pile)") && !Has(clear, ": _pile)"));
        // the ectoplasm corpses keep their loot: never on the summon list
        CHECK(Has(text, "if (summon->GetEntry() == NPC_NIGHTMARE_ECTOPLASM)\n            return;"));
        // the hard mode's hooks defined here (MutanusFight.h)
        for (char const* fn : { "void RegisterMutanusHardMode(", "std::unique_ptr<MutanusHardMode> "
            "CreateMutanusHardMode(", "bool MutanusHardModeRegistered()", "MutanusFight* FindMutanusFight(" })
            CHECK(Has(text, fn));
        CHECK(Has(text, "me->SetPhaseMask(kPhaseBoth, true);     // s7 #9 A"));
        CHECK(Has(text, "return hm->RearmAbove(pct);"));
        // registration
        CHECK(Has(text, "RegisterDungeonReworkCreatureAI(boss_mutanus_the_devourer_rework"));
        CHECK(Has(text, "RegisterDungeonReworkCreatureAI(npc_wc_nightmare_ectoplasm"));
        CHECK(Has(text, "RegisterDungeonReworkCreatureAI(npc_wc_nightmare_thorn"));
        CHECK(Has(text, "WailingCavernsTest::RegisterBoss(\"mutanus\""));
        CHECK(Has(text, "void AddSC_boss_mutanus_the_devourer_rework()"));
        // every add's UpdateAI runs NoAssist (rule 29)
        CHECK(Count(text, "WailingCavernsRework::NoAssist(me);") >= 3);
        // never a WRONG look (s3.10)
        CHECK(!Has(text, "12437") && !Has(text, "15199") && !Has(text, "10713"));
    }

    void TestSceneSource()
    {
        std::string const text = ReadFile(SourceDir() / "npc_naralex_awakening_rework.cpp");
        CHECK(!text.empty());
        CHECK(Has(text, "RegisterDungeonReworkCreatureAI(npc_disciple_of_naralex_rework"));
        CHECK(Has(text, "RegisterDungeonReworkCreatureAI(npc_naralex_rework"));
        CHECK(Has(text, "void AddSC_npc_naralex_awakening_rework()"));
        // the struct names are the ScriptNames S0 binds
        CHECK(Has(text, std::string("struct ").append(R::kDiscipleScriptName).c_str()));
        CHECK(Has(text, std::string("struct ").append(R::kNaralexScriptName).c_str()));
        // rule 34: option 1 never to a bot; the arm through the instance
        CHECK(Has(text, "WakeOptionsFor(PlainWakeOfferedNow(me), HardModeOfferedNow(me),"));
        CHECK(Has(text, "IsBotPlayer(player) || !HardModeOfferedNow(me) || !ArmHardModeAt(player, me)"));
        // the states D9 writes, and only those
        CHECK(Has(text, "SetAwakeningState(me, AWAKE_RITUAL, how)") && Has(text, "SetAwakeningState(me, AWAKE_FIGHT"));
        CHECK(!Has(text, "AWAKE_DONE,") && !Has(text, "AWAKE_FLYING,"));
        // the instance says the stock group 0 (four lords); the Disciple never despawns
        CHECK(!Has(text, "Talk(SAY_DISCIPLE_FOUR_LORDS)") && !Has(text, "Talk(0)"));
        std::string const disciple = text.substr(text.find("struct npc_disciple_of_naralex_rework"),
            text.find("struct npc_naralex_rework") - text.find("struct npc_disciple_of_naralex_rework"));
        CHECK(!Has(disciple, "DespawnOrUnsummon") && !Has(disciple, "GetMotionMaster()"));
        // Mutanus at his stop, sent at the chamber
        CHECK(Has(text, "SummonCreature(NPC_MUTANUS, StopOnFloor(me->GetMap()), TEMPSUMMON_MANUAL_DESPAWN)"));
        CHECK(Has(text, "DoAction(ACTION_EMERGE)"));
        CHECK(Has(text, "me->CastSpell(me, SPELL_DISCIPLE_AWAKENING, true);"));
    }

    // Rule 76: Mutanus's files read only his slot and the instance's awakening, Fragment and hard mode fields.
    void TestSectionsApart()
    {
        for (char const* file : { "boss_mutanus_the_devourer_rework.cpp", "npc_naralex_awakening_rework.cpp" })
        {
            std::string const text = ReadFile(SourceDir() / file);
            for (char const* other : { "BOSS_ANACONDRA", "BOSS_COBRAHN", "BOSS_KRESH", "BOSS_PYTHAS", "BOSS_SKUM",
                "BOSS_SERPENTIS", "BOSS_VERDAN", "BOSS_FAERIE_DRAGON", "kLordSlot", "GetBossState(" })
                CHECK(!Has(text, other));
        }
    }
}

int main()
{
    TestSlice();
    TestTags();
    TestTune();
    TestThorns();
    TestSpill();
    TestEat();
    TestKeepAway();
    TestBars();
    TestThresholds();
    TestScene();
    TestFightSource();
    TestSceneSource();
    TestSectionsApart();
    return Report("wailing_caverns_mutanus_test");
}
