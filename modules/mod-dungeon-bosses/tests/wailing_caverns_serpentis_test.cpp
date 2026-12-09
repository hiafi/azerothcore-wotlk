// Host tests for SerpentisLogic.h (Wailing Caverns D7, Lord Serpentis 3673 and the Stable): the slice, the pets, the
// twins and the tags; the numbers against the Build spec and the rulings (s7 #28 A the kick, #29 A the bolt, #30 (e) A
// the pets); the calls at 100 / 70 / 40%; Kill Command's hit with Kingsblood; King's Guard; the feral stake; the heal's
// target; the bots' kill order and soothe plan (drill row 7); the leash polygon (30 yd clipped to his half, rule 80's
// west rim, Verdan's 30 yd never touched: s7 #23 A); the portal spot; the rule 18 numbers; the echo for D9H; and the
// source wiring (D1's dream end paths and pitfalls, NoAssist, the pets' AI).
#include "../src/WailingCaverns/SerpentisLogic.h"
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

using namespace WailingCavernsSerpentis;
using DungeonKit::DreamWake;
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

    PetState Up(std::uint32_t order, std::uint32_t kb = 0, float hp = 100.f, bool asleep = false)
    {
        PetState s;
        s.out = true;
        s.up = true;
        s.asleep = asleep;
        s.kingsblood = kb;
        s.healthPct = hp;
        s.callOrder = order;
        return s;
    }

    PetState Lying(std::uint32_t order, std::uint32_t kb = 0)
    {
        PetState s = Up(order, kb, 0.f);
        s.up = false;
        return s;
    }

    void TestSlice()
    {
        CHECK(kSpellSlice.first == 219730 && kSpellSlice.last == 219789);
        CHECK(SPELL_KILL_COMMAND == 219730 && SPELL_DREAM_SELF == 219746);
        for (std::uint32_t id = SPELL_KILL_COMMAND; id <= SPELL_DREAM_SELF; ++id)
            CHECK(kSpellSlice.Contains(id));
        CHECK(WailingCavernsRework::kSpellsSerpentis.first == kSpellSlice.first);
        CHECK(!kSpellSlice.Contains(WailingCavernsRework::kSpellsKit.first));
        CHECK(kCreatureSlice.first == 301790 && kCreatureSlice.last == 301804);
        std::set<std::uint32_t> entries;
        for (PetInfo const& p : kPets)
        {
            CHECK(kCreatureSlice.Contains(p.entry) && kCreatureSlice.Contains(p.twinEntry));
            CHECK(WailingCavernsRework::kCreaturesReservation.Contains(p.entry));
            CHECK(p.entry != kGearRipclaw && p.twinEntry != kGearRipclaw);     // the gear's look-only Ripclaw
            CHECK(kSpellSlice.Contains(p.hitSpell) && kSpellSlice.Contains(p.lookSpell));
            entries.insert(p.entry);
            entries.insert(p.twinEntry);
            CHECK(PetOfEntry(p.entry) == p.kind && PetOfTwin(p.twinEntry) == p.kind);
            CHECK(!PetOfEntry(p.twinEntry) && !PetOfTwin(p.entry));
            CHECK(&PetInfoOf(p.kind) == &kPets[std::size_t(p.kind)]);
        }
        CHECK(entries.size() == 6);
        CHECK(!PetOfEntry(kGearRipclaw) && !PetOfEntry(WailingCavernsRework::NPC_SERPENTIS));
        CHECK(NPC_ZEPHYRA == 301790 && NPC_RIPCLAW == 301791 && NPC_OLD_COIL == 301792);
        CHECK(NPC_ZEPHYRA_DREAM == 301793 && NPC_RIPCLAW_DREAM == 301794 && NPC_OLD_COIL_DREAM == 301795);
        // the tags: drill row 7's block 700-709, one name each
        std::set<std::uint32_t> tags;
        std::set<std::string> names;
        for (DrillTag const& d : kDrillTags)
        {
            CHECK(d.tag >= 700 && d.tag <= 709 && d.name != nullptr);
            tags.insert(d.tag);
            names.insert(d.name);
        }
        CHECK(tags.size() == kDrillTags.size() && names.size() == kDrillTags.size());
        // the texts: 0 the instance's, 1 the stock aggro (and the raise), 2-7 the rev's
        CHECK(SAY_ON_COBRAHN == WailingCavernsRework::kSaySerpentisOnCobrahn);
        CHECK(SAY_AGGRO == 1 && EMOTE_KILL_COMMAND == 2 && SAY_CALL_RIPCLAW == 3 && SAY_CALL_OLD_COIL == 4);
        CHECK(EMOTE_SLUMBER == 5 && EMOTE_FERAL == 6 && SAY_DEATH == 7 && EMOTE_PET_SOOTHED == 0);
    }

    void TestTune()
    {
        // the Build spec rows
        CHECK(Tune::kKillCommandFirstMs == 8000);
        CHECK(Tune::kKillCommandEveryMs.normal == 12000 && Tune::kKillCommandEveryMs.heroic == 10000);
        CHECK(Tune::kKillCommandWarnMs == 2000);
        CHECK(Near(Tune::kKillCommandPct.normal, 20.f) && Near(Tune::kKillCommandPct.heroic, 50.f));
        CHECK(Near(Tune::kConeDeg, 60.f) && Near(Tune::kConeYd, 20.f) && Near(Tune::kPounceYd, 6.f));
        CHECK(Near(Tune::kLaneWidthYd, 6.f) && Near(Tune::kLaneYd, 25.f));
        CHECK(Tune::kSleepMs == 20000 && Near(Tune::kSleepDamageTakenPct, 50.f));
        CHECK(Tune::kHealCastMs == 2500 && Tune::kHealFirstMs == 12000 && Tune::kHealEveryMs == 20000);
        CHECK(Near(Tune::kHealPct.normal, 10.f) && Near(Tune::kHealPct.heroic, 25.f));
        CHECK(Tune::kBoltCastMs == 3000);
        CHECK(Near(Tune::kBoltPct.normal, 8.f) && Near(Tune::kBoltPct.heroic, 16.f));    // s7 #29 A; heroic x2
        CHECK(Tune::kSlumberCastMs == 2500);
        CHECK(Tune::kRaiseDelayMs == 20000 && Near(Tune::kKingsbloodPct, 20.f));
        CHECK(Near(Tune::kKingsGuardPctPerPet, 25.f));
        CHECK(Near(Tune::kLeashYd, 30.f));
        // the pets at the pull, 70% and 40% (ruling 47)
        CHECK(Near(PetInfoOf(PetKind::Zephyra).callPct, 100.f) && Near(PetInfoOf(PetKind::Ripclaw).callPct, 70.f));
        CHECK(Near(PetInfoOf(PetKind::OldCoil).callPct, 40.f));
        CHECK(PetInfoOf(PetKind::Zephyra).shape == PetShape::Cone);
        CHECK(PetInfoOf(PetKind::Ripclaw).shape == PetShape::Circle);
        CHECK(PetInfoOf(PetKind::OldCoil).shape == PetShape::Lane);
        // the dream plan (WailingCavernsRework.h, S:1393): 1 / 2 places, first 20 s, every 30 s, 12 s dream
        WailingCavernsRework::DreamPlan const& plan =
            WailingCavernsRework::kDreamPlans[WailingCavernsRework::LORD_SERPENTIS];
        CHECK(plan.places.normal == 1 && plan.places.heroic == 2);
        CHECK(plan.firstMs.normal == 20000 && plan.everyMs == 30000 && plan.dreamLimitMs.normal == 12000);
        CHECK(plan.firstMs.normal > Tune::kSlumberCastMs);
        // health (s3.6): 20,000 normal (x2.0), the pets 2,000 each; heroic 220,000 and 40,000 (gap 10)
        CHECK(WailingCavernsRework::Health::kSerpentis.normal == 20000);
        CHECK(WailingCavernsRework::Health::kSerpentis.heroic == 220000);
        CHECK(WailingCavernsRework::Health::kSerpentisPet.normal == 2000);
        CHECK(WailingCavernsRework::Health::kSerpentisPet.heroic == 40000);
    }

    void TestCalls()
    {
        CHECK(PetsToCall(100.f, 0) == 0b001);
        CHECK(PetsToCall(100.f, 0b001) == 0);
        CHECK(PetsToCall(70.5f, 0b001) == 0);
        CHECK(PetsToCall(70.f, 0b001) == 0b010);
        CHECK(PetsToCall(55.f, 0b011) == 0);
        CHECK(PetsToCall(40.f, 0b011) == 0b100);
        CHECK(PetsToCall(39.f, 0b001) == 0b110);     // a burst past both: both come
        CHECK(PetsToCall(10.f, 0b111) == 0);         // each called once (a heal back above 70% calls nobody again)
        CHECK(PetsToCall(80.f, 0b111) == 0);
    }

    void TestKillCommand()
    {
        CHECK(Near(KillCommandPct(false, 0), 20.f));
        CHECK(Near(KillCommandPct(false, 3), 20.f));            // no Kingsblood on normal
        CHECK(Near(KillCommandPct(true, 0), 50.f));
        CHECK(Near(KillCommandPct(true, 1), 60.f));
        CHECK(Near(KillCommandPct(true, 3), 80.f));             // "three kills ... passes 80%"
        // two pets on one player normal: 40%, the ladder's 2 s cap (rule 81)
        CHECK(Near(2.f * KillCommandPct(false, 0), 40.f));
        // named
        CHECK(NamedCount(false, false, 5) == 1 && NamedCount(true, false, 5) == 1);
        CHECK(NamedCount(false, true, 5) == 2 && NamedCount(false, true, 1) == 1);
        CHECK(NamedCount(true, true, 5) == 5 && NamedCount(true, true, 3) == 3);
        CHECK(NamedCount(false, false, 0) == 0 && NamedCount(true, true, 0) == 0);
    }

    void TestGuard()
    {
        CHECK(KingsGuardStacks(false, 3) == 0);
        CHECK(KingsGuardStacks(true, 0) == 0 && KingsGuardStacks(true, 2) == 2 && KingsGuardStacks(true, 3) == 3);
        CHECK(KingsGuardStacks(true, 7) == 3);
        CHECK(Near(KingsGuardTakenFactor(0), 1.f) && Near(KingsGuardTakenFactor(1), 0.75f));
        CHECK(Near(KingsGuardTakenFactor(3), 0.25f));          // "a quarter of normal damage"
        PetStates p{};
        p[0] = Up(1);
        p[1] = Up(2, 0, 100.f, true);   // asleep: guards nothing
        p[2] = Lying(3);                // lying still: guards nothing
        CHECK(AwakeCount(p) == 1);
        CHECK(!Awake(p[1]) && !Awake(p[2]) && Awake(p[0]));
    }

    void TestFeral()
    {
        CHECK(FeralAfter(false, 0, 0) == 0);
        CHECK(FeralAfter(false, 0, 1) == 2);
        CHECK(FeralAfter(false, 1, 1) == 2);       // normal: the next 2, never more (capped)
        CHECK(FeralAfter(false, 0, 2) == 2);
        CHECK(FeralAfter(true, 0, 1) == 2);
        CHECK(FeralAfter(true, 0, 2) == 4);        // heroic: two empty places, the next 4
        CHECK(FeralAfter(true, 3, 1) == 5);
        CHECK(FeralAfter(true, 19, 5) == Tune::kFeralCeiling);
        CHECK(StakeOnWake(DreamWake::Timer) && StakeOnWake(DreamWake::Died) && StakeOnWake(DreamWake::Left));
        CHECK(StakeOnWake(DreamWake::Lost) && StakeOnWake(DreamWake::Script));
        CHECK(!StakeOnWake(DreamWake::Job) && !StakeOnWake(DreamWake::Evade) && !StakeOnWake(DreamWake::Reset));
        CHECK(!StakeOnWake(DreamWake::OwnerDied) && !StakeOnWake(DreamWake::FightEnd));
        CHECK(!StakeOnWake(DreamWake::WakeAll) && !StakeOnWake(DreamWake::Door));
    }

    void TestHeal()
    {
        PetStates p{};
        CHECK(!HealTarget(p));                      // no pet out: himself
        p[0] = Up(1, 0, 80.f);
        p[1] = Up(2, 0, 40.f, true);                // asleep pets are healed too
        p[2] = Lying(3);                            // a body is not
        CHECK(HealTarget(p) == std::size_t(1));
        p[1].healthPct = 80.f;
        CHECK(HealTarget(p) == std::size_t(1));     // ties to the newest
        p[0].up = false;
        p[1].up = false;
        CHECK(!HealTarget(p));
        CHECK(HealAmount(false, 2000) == 200 && HealAmount(true, 40000) == 10000);
        CHECK(HealAmount(false, 20000) == 2000 && HealAmount(true, 220000) == 55000);
    }

    void TestKillOrder()
    {
        PetStates p{};
        CHECK(!KillPick(false, p) && !KillPick(true, p));
        // normal: the newest pet standing, then him
        p[0] = Up(1);
        CHECK(KillPick(false, p) == std::size_t(0));
        p[1] = Up(2);
        CHECK(KillPick(false, p) == std::size_t(1));
        p[2] = Up(3, 0, 100.f, true);
        CHECK(KillPick(false, p) == std::size_t(2));
        p[2].up = false;
        CHECK(KillPick(false, p) == std::size_t(1));
        // heroic: only with two or more awake, the least Kingsblood first
        PetStates h{};
        h[0] = Up(1, 2);
        CHECK(!KillPick(true, h));
        h[1] = Up(2, 1);
        CHECK(KillPick(true, h) == std::size_t(1));
        h[2] = Up(3, 0, 100.f, true);               // asleep: not awake, not a pick
        CHECK(KillPick(true, h) == std::size_t(1));
        h[1].asleep = true;
        CHECK(!KillPick(true, h));                  // one awake: him
        h[1].asleep = false;
        h[1].kingsblood = 2;
        h[0].healthPct = 50.f;
        CHECK(KillPick(true, h) == std::size_t(0)); // ties on Kingsblood: the lowest health
        h[0].healthPct = 100.f;
        CHECK(KillPick(true, h) == std::size_t(1)); // then the newest
    }

    void TestSoothePlan()
    {
        PetStates p{};
        CHECK(SootheOrder(true, p).empty());
        CHECK(!SootherPet({}, 0));
        p[0] = Up(1, 0);
        p[1] = Up(2, 3);
        p[2] = Up(3, 1);
        std::vector<std::size_t> order = SootheOrder(true, p);
        CHECK(order == (std::vector<std::size_t>{ 1, 2, 0 }));     // the most Kingsblood first
        CHECK(SootherPet(order, 0) == std::size_t(1) && SootherPet(order, 1) == std::size_t(2));
        CHECK(SootherPet(order, 3) == std::size_t(1));             // more bots than pets: round again
        p[1].asleep = true;
        order = SootheOrder(true, p);
        CHECK(order.front() == std::size_t(1));                     // heroic: Kingsblood ranks first
        order = SootheOrder(false, p);
        CHECK(order == (std::vector<std::size_t>{ 2, 0, 1 }));     // normal: awake first, the newest first
        p[2] = Lying(3, 1);
        order = SootheOrder(false, p);
        CHECK(order == (std::vector<std::size_t>{ 0, 1 }));        // a body has no job
        // two dreamers on heroic, three pets: the two with the most Kingsblood
        PetStates h{};
        h[0] = Up(1, 2);
        h[1] = Up(2, 0);
        h[2] = Up(3, 1);
        order = SootheOrder(true, h);
        CHECK(SootherPet(order, 0) == std::size_t(0) && SootherPet(order, 1) == std::size_t(2));
    }

    void TestLeash()
    {
        std::vector<Vec2> const poly = LeashPolygon();
        CHECK(poly.size() == Tune::kLeashBearings);
        DungeonKit::Arena const half = WailingCavernsRework::SerpentisArena();
        DungeonKit::Arena const leash = LeashArena();
        Vec2 const spawn = SpawnXY();
        float const z = WailingCavernsRework::kSerpentisSpawn.z;
        CHECK(leash.Contains(spawn, z) && half.Contains(spawn, z));
        Vec2 const verdan{ WailingCavernsRework::kVerdanSpawn.x, WailingCavernsRework::kVerdanSpawn.y };
        WailingCavernsRework::Box3 const island = WailingCavernsRework::kIslandBox;
        float area = 0.f;
        for (std::size_t i = 0; i < poly.size(); ++i)
        {
            Vec2 const a = poly[i];
            Vec2 const b = poly[(i + 1) % poly.size()];
            area += a.x * b.y - b.x * a.y;
            CHECK(DungeonKit::Distance(a, spawn) <= Tune::kLeashYd + 0.01f);
            // inside his half (a hair toward the spawn: the vertex sits 0.5 yd short of the edge)
            Vec2 const in{ a.x + (spawn.x - a.x) * 0.01f, a.y + (spawn.y - a.y) * 0.01f };
            CHECK(half.Contains(in, z));
            CHECK(RimDistance(a) >= Tune::kRimMarginYd + 10.f);     // rule 80: the west rim is far off
            CHECK(island.Contains(a.x, a.y, z));
            CHECK(DungeonKit::Distance(a, verdan) > 30.f);         // s7 #23 A: never Verdan's 30 yd
        }
        area = std::fabs(area) / 2.f;
        // NM: the 30 yd circle holds 1,896 sq yd of floor (67%); the half clips it
        CHECK(area > 1500.f && area < 2828.f);
        // the spawn ray east toward Verdan stops at the half's edge, not at 30 yd
        CHECK(DungeonKit::Distance(spawn, verdan) > 60.f);
        CHECK(Near(DungeonKit::Distance(spawn, verdan), 68.6f, 0.5f));
        // InLeash / LandingOk
        CHECK(InLeash(spawn, z) && LandingOk(spawn, z));
        CHECK(!InLeash({ spawn.x - 31.f, spawn.y }, z));
        CHECK(!InLeash(spawn, z + 40.f));                         // the z band: not the floors below
        CHECK(!InLeash(verdan, WailingCavernsRework::kVerdanSpawn.z));
        CHECK(!LandingOk({ -160.f, 2.f }, z));                     // the west rim
        CHECK(RimDistance({ -160.f, 2.f }) < 0.01f);
        CHECK(Near(RimDistance(spawn), DungeonKit::SegmentDistance(Tune::kRimFrom, Tune::kRimTo, spawn)));
        CHECK(RimDistance(spawn) > 35.f);                          // NM: 47 yd away (the segment's nearest point)
    }

    void TestPortalSpot()
    {
        WailingCavernsRework::DreamPlan const& plan =
            WailingCavernsRework::kDreamPlans[WailingCavernsRework::LORD_SERPENTIS];
        Vec2 const spot{ plan.portal.x, plan.portal.y };
        Vec2 const spawn = SpawnXY();
        float const d = DungeonKit::Distance(spawn, spot);
        CHECK(Near(d, 15.f, 0.5f));                     // bearing 100, 15 yd (NM)
        CHECK(PlanSpotFits(d));
        CHECK(!PlanSpotFits(9.f) && !PlanSpotFits(21.f) && PlanSpotFits(10.f) && PlanSpotFits(20.f));
        CHECK(InLeash(spot, plan.portal.z));
        // the Fragment ring (15 yd from the arrival) has floor all round (NM: 36 of 36)
        std::vector<Vec2> const ring = PortalRing({ -120.f, -20.f }, spot);
        CHECK(ring.size() == Tune::kPortalBearings);
        for (std::size_t i = 1; i < ring.size(); ++i)
            CHECK(DungeonKit::Distance(ring[i - 1], spot) <= DungeonKit::Distance(ring[i], spot) + 0.001f);
        for (Vec2 const& c : ring)
            CHECK(Near(DungeonKit::Distance(c, { -120.f, -20.f }), 15.f, 0.01f));
    }

    void TestBars()
    {
        CHECK(NextBar(true, true, true) == Bar::Slumber);
        CHECK(NextBar(false, true, true) == Bar::Heal);
        CHECK(NextBar(false, false, true) == Bar::Bolt);
        CHECK(NextBar(false, false, false) == Bar::None);
        CHECK(std::string(BarName(Bar::Heal)) == "heal" && std::string(BarName(Bar::None)) == "none");
    }

    void TestRule18()
    {
        // normal: each pet 2,000 at 222 group DPS: 9 s, 6 s asleep; three pets plus him 26,000 built (x2.0 on him)
        CHECK(Near(PetKillSeconds(2000.f, kGroupDpsNormal, false), 9.0f, 0.1f));
        CHECK(Near(PetKillSeconds(2000.f, kGroupDpsNormal, true), 6.0f, 0.1f));
        // heroic: a 40,000 pet against 4,625: about 8.6 s; asleep 5.8 s; the raise brings it back in 20 s
        CHECK(Near(PetKillSeconds(40000.f, kGroupDpsHeroic, false), 8.65f, 0.1f));
        CHECK(PetKillSeconds(40000.f, kGroupDpsHeroic, true) < 6.f);
        CHECK(PetKillSeconds(40000.f, kGroupDpsHeroic, false) < float(Tune::kRaiseDelayMs) / 1000.f);
        // the soothe fits the dream: a 2 s cast inside the 12 s limit, a 15 yd walk at 7 yd/s
        CHECK(Tune::kSootheCastMs + 15000 / 7 < 12000);
    }

    void TestEcho()
    {
        CHECK(kKillCommandEcho.order[0] == PetShape::Cone && kKillCommandEcho.order[1] == PetShape::Circle);
        CHECK(kKillCommandEcho.order[2] == PetShape::Lane);
        CHECK(Near(kKillCommandEcho.pct, 50.f) && kKillCommandEcho.weakened && kKillCommandEcho.warnMs == 2000);
        CHECK(Near(kKillCommandEcho.coneDeg, 60.f) && Near(kKillCommandEcho.coneYd, 20.f));
        CHECK(Near(kKillCommandEcho.circleYd, 6.f) && Near(kKillCommandEcho.laneWidthYd, 6.f));
        CHECK(Near(kKillCommandEcho.laneYd, 25.f));
        CHECK(kKillCommandEcho.spellIds[0] == SPELL_LIGHTNING_BREATH && kKillCommandEcho.spellIds[2] == SPELL_LUNGE);
        CHECK(kKillCommandEcho.tags[1] == TAG_POUNCE);
    }

    void TestSource()
    {
        std::string const text = ReadFile(SourceDir() / "boss_lord_serpentis_rework.cpp");
        CHECK(!text.empty());
        CHECK(Has(text, "WailingCavernsRework::NoAssist(me);"));
        std::size_t const update = text.find("void UpdateAI(uint32 diff) override\n    {\n        WailingCavernsRework"
            "::NoAssist(me);");
        CHECK(update != std::string::npos);
        CHECK(update < text.find("bool const fighting = UpdateVictim();"));
        CHECK(Has(text, "LordDreamFight(me, LORD_SERPENTIS)"));
        CHECK(Has(text, "_dream.Arm(me, std::move(spec));"));
        CHECK(text.find("spec.dream.onWake") < text.find("_dream.Arm(me, std::move(spec));"));
        CHECK(text.find("spec.portal.onClosed") < text.find("_dream.Arm(me, std::move(spec));"));
        CHECK(text.find("spec.dream.onEnter") < text.find("_dream.Arm(me, std::move(spec));"));
        CHECK(Has(text, "if (_dream.HoldsEvade(me, why))"));
        CHECK(text.find("if (_dream.HoldsEvade(me, why))") < text.find("BossAI::EnterEvadeMode(why);"));
        // D1's pitfalls: every bundle end path guarded by Armed(), the _ending flag before it
        CHECK(Has(text, "if (_dream.Armed())\n            _dream.Reset(me);"));
        CHECK(Has(text, "if (_dream.Armed())\n            _dream.Evaded(me);"));
        CHECK(Has(text, "if (_dream.Armed())\n            _dream.OwnerDied(me);"));
        CHECK(text.find("_ending = true;") < text.find("_dream.Reset(me);"));
        CHECK(text.find("_dream.Reset(me);") < text.find("_Reset();"));
        CHECK(text.find("_dream.OwnerDied(me);") < text.find("BossAI::JustDied(killer);"));
        CHECK(text.find("PetsDieWithHim();") < text.find("BossAI::JustDied(killer);"));
        CHECK(Has(text, "_dream.OnSummonDied(me, summon);"));
        CHECK(Has(text, "_dream.Describe(d);"));
        CHECK(Has(text, "if (!fighting && !_dream.Holding(me))"));
        CHECK(Has(text, "_dream.OpenPortal(me, at)"));
        // the soothes are queued out of the click job's Update and handled after it
        CHECK(text.find("_soothe.Update(me, diff);") < text.find("FlushSoothes();\n        UpdatePets"));
        CHECK(Has(text, "_soothes.push_back("));
        CHECK(Has(text, "SootheJob("));
        CHECK(Has(text, "_dream.World().Wake(me, taker, DungeonKit::DreamWake::Job);"));
        // the stakes skip the fight's end
        CHECK(Has(text, "_engaged && !_ending && StakeOnWake(why)"));
        CHECK(Has(text, "if (!_engaged || _ending || !untaken"));
        // rule 78: awake on normal, both worlds on heroic
        CHECK(Has(text, "ApplyDreamSide(ref, _heroic ? DungeonKit::DreamSide::Both : DungeonKit::DreamSide::Awake);"));
        // the pets: one AI, registered; NoAssist; the held body on heroic
        CHECK(Has(text, "struct npc_wc_serpentis_pet : public ScriptedAI"));
        CHECK(Has(text, "RegisterDungeonReworkCreatureAI(npc_wc_serpentis_pet"));
        CHECK(Has(text, "RegisterDungeonReworkCreatureAI(boss_lord_serpentis_rework"));
        CHECK(Has(text, "_body.Intercept(me, damage);"));
        CHECK(Has(text, "WailingCavernsTest::RegisterBoss(\"serpentis\""));
        CHECK(Has(text, "void AddSC_boss_lord_serpentis_rework()"));
        // the kill order by guid (F39)
        CHECK(Has(text, "TargetEntry::ForUnit(raw, 1)"));
        // rule 76: no other section's or boss's state (his own slot only; Verdan reads his, never the reverse)
        CHECK(!Has(text, "BOSS_VERDAN") && !Has(text, "BOSS_PYTHAS") && !Has(text, "BOSS_SKUM"));
        CHECK(!Has(text, "SlotState("));
        // the gear's look-only Ripclaw is never summoned here
        CHECK(!Has(text, "301360"));
        // never a WRONG look (s3.10): Pounce's SV 3942, Hibernate's SV 4999
        CHECK(!Has(text, "3942") && !Has(text, "4999"));
        // R-1-S M1 / R-1-N M1: a bar that ended with neither hook is cleared every tick before the bar gate
        std::size_t const tick = text.find("void UpdateAI(uint32 diff) override");
        std::size_t const lost = text.find("CheckBar();", tick);
        CHECK(lost != std::string::npos);
        CHECK(lost < text.find("if (me->HasUnitState(UNIT_STATE_CASTING) || _bar.bar != Bar::None)\n"
            "            return;\n        switch (NextBar(", tick));
        CHECK(Has(text, "if (_bar.bar == Bar::None || me->FindCurrentSpellBySpellId(_bar.spell))"));
        CHECK(Has(text, "\"bar-lost\""));
        // R-1-S n1: a kick's school lockout is waited out in StartBar, one line a lockout
        CHECK(text.find("if (SchoolLocked(bar, spell))") < text.find("SpellCastResult const r = bp0"));
    }
}

int main()
{
    TestSlice();
    TestTune();
    TestCalls();
    TestKillCommand();
    TestGuard();
    TestFeral();
    TestHeal();
    TestKillOrder();
    TestSoothePlan();
    TestLeash();
    TestPortalSpot();
    TestBars();
    TestRule18();
    TestEcho();
    TestSource();
    return Report("wailing_caverns_serpentis_test");
}
