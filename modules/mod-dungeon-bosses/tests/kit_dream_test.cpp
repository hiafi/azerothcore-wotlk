// Host tests for the Wailing Caverns KT-WC kit (handoff sections 3.11 and 3.5 rules 77-79; F14-F17, F21, F30, F35;
// s10 #8 A, #9 A, #12 A, #30 a to c): the Shared Dream's pure rules (DungeonKitDreamLogic.h: every release path, the
// hold, the worlds' phase masks, the portal's places, window and bot order, the crossing plan, the carried unit), the
// promoted Static meter (DungeonKitStatic.h) against Gnomeregan's own copy sample for sample, and source checks on the
// engine glue (the sweeps' hooks, every end path's release, the shell cap, the spell ids on both sides). Built with
// KIT_DREAM_DRILL_PARITY and -I <mod-boss-mechanics>/src (tests/run.sh does both when BM's source is on hand), it also
// pins the drill's copy of the portal's bot order (MechanicDrill.h Drill::PortalBotOrder, G1-A) to the kit's.
#include "DungeonKitDreamLogic.h"
#include "DungeonKitStatic.h"
#include "ElectrocutionerLogic.h"
#include "check.h"
#ifdef KIT_DREAM_DRILL_PARITY
#include "MechanicDrill.h"
#endif
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <random>
#include <sstream>
#include <string>
#include <vector>

using namespace DungeonKit;

namespace
{
    std::string ReadFile(std::filesystem::path const& path)
    {
        std::ifstream in(path);
        std::stringstream ss;
        ss << in.rdbuf();
        return ss.str();
    }

    std::filesystem::path ModuleSrc()
    {
        return std::filesystem::path(__FILE__).parent_path().parent_path() / "src";
    }

    bool Has(std::string const& text, std::string const& what)
    {
        return text.find(what) != std::string::npos;
    }

    // The text of a function body: from `signature` to the first line that is exactly "    }" after it.
    std::string Body(std::string const& text, std::string const& signature)
    {
        std::size_t const at = text.find(signature);
        if (at == std::string::npos)
            return {};
        std::size_t const end = text.find("\n    }\n", at);
        return text.substr(at, end == std::string::npos ? std::string::npos : end - at);
    }

    PortalCandidate Bot(std::uint64_t guid, PortalRole role, float dist = 10.f)
    {
        PortalCandidate c;
        c.guid = guid;
        c.role = role;
        c.distYd = dist;
        return c;
    }

    PortalCandidate Human(std::uint64_t guid, PortalRole role, float dist = 10.f)
    {
        PortalCandidate c = Bot(guid, role, dist);
        c.bot = false;
        return c;
    }

    Crosser Cross(std::uint64_t guid, PortalRole role, bool dreaming, std::uint32_t stacks, std::uint32_t since,
        bool bot = true)
    {
        Crosser c;
        c.guid = guid;
        c.role = role;
        c.dreaming = dreaming;
        c.stacks = stacks;
        c.msSinceCross = since;
        c.bot = bot;
        return c;
    }

    bool Contains(std::vector<std::uint64_t> const& v, std::uint64_t g)
    {
        for (std::uint64_t const x : v)
            if (x == g)
                return true;
        return false;
    }

    // ----------------------------------------------------------------------------------------------------------------
    void TestReleasePaths()
    {
        // Every release path of the poll (rule 77; s10 #30 b, c).
        DreamerSeen keep;
        keep.leftMs = 5000;
        CHECK(!DreamerStep(keep));
        DreamerSeen gone = keep;
        gone.found = false;
        CHECK(DreamerStep(gone) == DreamWake::Left);                // logout
        DreamerSeen moved = keep;
        moved.sameMap = false;
        CHECK(DreamerStep(moved) == DreamWake::Left);               // map change
        DreamerSeen dead = keep;
        dead.alive = false;
        dead.hasAura = false;                                       // the core drops it at death
        CHECK(DreamerStep(dead) == DreamWake::Died);                // a dreamer who dies wakes at once (30 b)
        DreamerSeen lost = keep;
        lost.hasAura = false;
        CHECK(DreamerStep(lost) == DreamWake::Lost);
        DreamerSeen timed = keep;
        timed.leftMs = 0;
        CHECK(DreamerStep(timed) == DreamWake::Timer);
        DreamerSeen forever = keep;
        forever.leftMs = kNoDreamLimit;
        CHECK(!DreamerStep(forever));                               // Cobrahn heroic: the fight
        // Order: gone beats dead beats lost beats the timer.
        DreamerSeen all;
        all.found = false;
        all.alive = false;
        all.hasAura = false;
        all.leftMs = 0;
        CHECK(DreamerStep(all) == DreamWake::Left);
        all.found = true;
        CHECK(DreamerStep(all) == DreamWake::Died);
        all.alive = true;
        CHECK(DreamerStep(all) == DreamWake::Lost);
        all.hasAura = true;
        CHECK(DreamerStep(all) == DreamWake::Timer);

        // The clock.
        CHECK(DreamLeftMs(1000, 1000, 0) == kNoDreamLimit);
        CHECK(DreamLeftMs(1000, 1000, 12000) == 12000);
        CHECK(DreamLeftMs(1000, 7000, 12000) == 6000);
        CHECK(DreamLeftMs(1000, 13000, 12000) == 0);
        CHECK(DreamLeftMs(1000, 99000, 12000) == 0);
        CHECK(DreamLeftMs(5000, 1000, 12000) == 12000);              // a clock behind the entry: full time

        // Clean wakes (the wake look): the job and the door only.
        CHECK(CleanWake(DreamWake::Job) && CleanWake(DreamWake::Door));
        for (DreamWake w : { DreamWake::Timer, DreamWake::Died, DreamWake::Left, DreamWake::Lost, DreamWake::Evade,
                 DreamWake::Reset, DreamWake::OwnerDied, DreamWake::FightEnd, DreamWake::WakeAll, DreamWake::Script })
            CHECK(!CleanWake(w));
        CHECK(kDreamWakeNames.size() == std::size_t(DreamWake::Script) + 1);
        CHECK(kDreamEnterNames.size() == std::size_t(DreamEnter::NotArmed) + 1);
        CHECK(std::string(DreamWakeName(DreamWake::OwnerDied)) == "owner-died");
        CHECK(std::string(DreamEnterName(DreamEnter::AlreadyDreaming)) == "already-dreaming");
    }

    void TestHold()
    {
        // s10 #9 A: no evade for "nobody to fight" while a living group member dreams.
        CHECK(HoldsEvade(EvadeKind::Other, 1, true));               // Creature::SelectVictim's evade
        CHECK(HoldsEvade(EvadeKind::NoHostiles, 5, true));          // everyone dreaming
        CHECK(!HoldsEvade(EvadeKind::Other, 0, true));              // nobody dreaming: a real wipe evades
        CHECK(!HoldsEvade(EvadeKind::NoHostiles, 0, true));
        CHECK(!HoldsEvade(EvadeKind::Other, 2, false));             // a dead owner holds nothing
        CHECK(!HoldsEvade(EvadeKind::Boundary, 3, true));           // a leash still evades (the release wakes them)
        CHECK(!HoldsEvade(EvadeKind::NoPath, 3, true));
        CHECK(!HoldsEvade(EvadeKind::SequenceBreak, 3, true));
        CHECK(kEvadeKindNames.size() == std::size_t(EvadeKind::Other) + 1);
    }

    void TestSides()
    {
        // Rule 78: awake 1, dream 2, both 3.
        CHECK(SidePhaseMask(DreamSide::Awake) == 1u);
        CHECK(SidePhaseMask(DreamSide::Dream) == 2u);
        CHECK(SidePhaseMask(DreamSide::Both) == 3u);
        CHECK(SidePhaseMask(DreamSide::Dream, 4u) == 4u);
        CHECK(SidePhaseMask(DreamSide::Both, 4u) == 5u);
        CHECK(kAwakePhase == 1u && kDreamPhase == 2u);
    }

    void TestPortal()
    {
        // Places and the window.
        CHECK(PlacesLeft(1, 0) == 1 && PlacesLeft(1, 1) == 0 && PlacesLeft(2, 1) == 1 && PlacesLeft(2, 5) == 0);
        CHECK(PlacesLeft(kNoPlaceLimit, 0) > 1000u && PlacesLeft(kNoPlaceLimit, 99) > 1000u);
        CHECK(!PortalBotsMayTake(2999, 3000) && PortalBotsMayTake(3000, 3000) && PortalBotsMayTake(9000, 3000));
        CHECK(!PortalExpired(9999, 10000) && PortalExpired(10000, 10000));
        CHECK(!PortalExpired(600000, 0));                           // 0: until the script closes it

        PortalRules const rules;
        // Ranged first, then melee; never the tank; humans never named.
        std::vector<PortalCandidate> g{ Bot(1, PortalRole::Tank, 1.f), Bot(2, PortalRole::Healer),
            Bot(3, PortalRole::Melee, 2.f), Bot(4, PortalRole::Ranged, 30.f), Human(5, PortalRole::Ranged, 1.f) };
        std::vector<std::uint64_t> o = PortalBotOrder(g, rules, 1);
        CHECK(o.size() == 1 && o[0] == 4);
        o = PortalBotOrder(g, rules, 5);
        CHECK(o.size() == 2 && o[0] == 4 && o[1] == 3);             // the only healer and the tank stay
        CHECK(!Contains(o, 1) && !Contains(o, 2) && !Contains(o, 5));

        // Two healers: one may go, never both (the second would leave none awake).
        std::vector<PortalCandidate> two{ Bot(1, PortalRole::Healer, 5.f), Bot(2, PortalRole::Healer, 6.f),
            Bot(3, PortalRole::Tank) };
        o = PortalBotOrder(two, rules, 5);
        CHECK(o.size() == 1 && o[0] == 1);
        // A human healer awake counts: both bot healers may not go, one may.
        std::vector<PortalCandidate> three{ Bot(1, PortalRole::Healer, 5.f), Bot(2, PortalRole::Healer, 6.f),
            Human(3, PortalRole::Healer) };
        o = PortalBotOrder(three, rules, 5);
        CHECK(o.size() == 2);
        // A healer already dreaming: the other is the only awake one and stays.
        std::vector<PortalCandidate> dreamt{ Bot(1, PortalRole::Healer), Bot(2, PortalRole::Healer) };
        dreamt[0].dreaming = true;
        CHECK(PortalBotOrder(dreamt, rules, 5).empty());
        CHECK(AwakeHealers(dreamt) == 1);

        // The owner's victim is never named, whatever the role provider said; the dead and the dreaming neither.
        std::vector<PortalCandidate> v{ Bot(1, PortalRole::Ranged), Bot(2, PortalRole::Ranged), Bot(3,
            PortalRole::Ranged) };
        v[0].victim = true;
        v[1].alive = false;
        v[2].dreaming = true;
        CHECK(PortalBotOrder(v, rules, 5).empty());

        // Nearest first within a role, then the lowest guid (deterministic).
        std::vector<PortalCandidate> near{ Bot(9, PortalRole::Ranged, 20.f), Bot(7, PortalRole::Ranged, 5.f),
            Bot(8, PortalRole::Ranged, 5.f) };
        o = PortalBotOrder(near, rules, 3);
        CHECK(o.size() == 3 && o[0] == 7 && o[1] == 8 && o[2] == 9);
        // Count 0 names nobody (no place left).
        CHECK(PortalBotOrder(near, rules, 0).empty());

        // The rules can be relaxed (the tank may go when a script says so).
        PortalRules open;
        open.excludeTank = false;
        open.excludeVictim = false;
        open.excludeOnlyHealer = false;
        o = PortalBotOrder(g, open, 5);
        CHECK(o.size() == 4 && o.back() == 1);                      // the tank last by rank
    }

    void TestCrossing()
    {
        CrossingRules const rules;      // two DPS dream, 4 stacks, healer 15 s, stay 3 s, the tank bounces
        CHECK(rules.dpsInDream == 2 && rules.crossAtStacks == 4 && rules.healerPeriodMs == 15000);

        // The tank: back from the dream at once; awake at 4 stacks it bounces.
        CHECK(Contains(PlanCrossings({ Cross(1, PortalRole::Tank, true, 0, 0) }, rules), 1));
        CHECK(Contains(PlanCrossings({ Cross(1, PortalRole::Tank, false, 4, 0) }, rules), 1));
        CHECK(!Contains(PlanCrossings({ Cross(1, PortalRole::Tank, false, 3, 60000) }, rules), 1));
        CrossingRules still = rules;
        still.tankBounces = false;
        CHECK(!Contains(PlanCrossings({ Cross(1, PortalRole::Tank, false, 9, 60000) }, still), 1));

        // The healer: every 15 s, either way; earlier only at the stacks once settled.
        CHECK(!Contains(PlanCrossings({ Cross(2, PortalRole::Healer, false, 2, 14999) }, rules), 2));
        CHECK(Contains(PlanCrossings({ Cross(2, PortalRole::Healer, false, 2, 15000) }, rules), 2));
        CHECK(Contains(PlanCrossings({ Cross(2, PortalRole::Healer, true, 2, 15000) }, rules), 2));
        CHECK(Contains(PlanCrossings({ Cross(2, PortalRole::Healer, false, 4, 3000) }, rules), 2));

        // The DPS split: an empty dream takes the two awake DPS with the most stacks.
        std::vector<Crosser> g{ Cross(1, PortalRole::Tank, false, 1, 60000), Cross(2, PortalRole::Healer, false, 1,
            5000), Cross(3, PortalRole::Ranged, false, 1, 60000), Cross(4, PortalRole::Melee, false, 3, 60000),
            Cross(5, PortalRole::Ranged, false, 2, 60000) };
        std::vector<std::uint64_t> p = PlanCrossings(g, rules);
        CHECK(p.size() == 2 && Contains(p, 4) && Contains(p, 5) && !Contains(p, 3) && !Contains(p, 1));

        // A dream DPS at 4 stacks crosses out and an awake one replaces it.
        std::vector<Crosser> h{ Cross(3, PortalRole::Ranged, true, 4, 20000), Cross(4, PortalRole::Melee, true, 1,
            5000), Cross(5, PortalRole::Ranged, false, 3, 20000) };
        p = PlanCrossings(h, rules);
        CHECK(Contains(p, 3) && Contains(p, 5) && !Contains(p, 4) && p.size() == 2);

        // Not settled (crossed under 3 s ago): never sent, even to fill the dream.
        std::vector<Crosser> fresh{ Cross(3, PortalRole::Ranged, false, 4, 1000), Cross(4, PortalRole::Ranged, false,
            1, 2999) };
        CHECK(PlanCrossings(fresh, rules).empty());

        // Too many dreaming: the one with the most stacks comes out; humans count but are never planned.
        std::vector<Crosser> crowd{ Cross(3, PortalRole::Ranged, true, 1, 5000), Cross(4, PortalRole::Ranged, true, 2,
            5000), Cross(5, PortalRole::Ranged, true, 0, 5000, false) };
        p = PlanCrossings(crowd, rules);
        CHECK(p.size() == 1 && p[0] == 4);
        // A human DPS in the dream fills a seat.
        std::vector<Crosser> mixed{ Cross(5, PortalRole::Ranged, true, 0, 5000, false), Cross(3, PortalRole::Ranged,
            false, 1, 5000), Cross(4, PortalRole::Melee, false, 2, 5000) };
        p = PlanCrossings(mixed, rules);
        CHECK(p.size() == 1 && p[0] == 4);
        // The dead are never planned nor counted.
        std::vector<Crosser> dead{ Cross(3, PortalRole::Ranged, false, 9, 60000), Cross(1, PortalRole::Tank, true, 0,
            0) };
        dead[0].alive = false;
        dead[1].alive = false;
        CHECK(PlanCrossings(dead, rules).empty());
    }

    void TestCarried()
    {
        // Rule 79, s10 #30 a: heroic only, never once killed or lost, never at 0.
        CHECK(ShouldSpawnCarried(true, 30000, false, false));
        CHECK(!ShouldSpawnCarried(false, 30000, false, false));
        CHECK(!ShouldSpawnCarried(true, 30000, true, false));
        CHECK(!ShouldSpawnCarried(true, 30000, false, true));
        CHECK(!ShouldSpawnCarried(true, 0, false, false));
        CHECK(CarriedSpawnHealth(12000, 30000) == 12000);
        CHECK(CarriedSpawnHealth(40000, 30000) == 30000);
        // No regeneration, no evade refill: the lower stands.
        CHECK(CarriedClamp(30000, 12000) == 12000);
        CHECK(CarriedClamp(9000, 12000) == 9000);
        CHECK(kCarriedEndNames.size() == std::size_t(CarriedEnd::Stood) + 1);
    }

    void TestStaticParity()
    {
        // F30: the promoted copy gives Gnomeregan's numbers sample for sample (defaults and a no-drain variant).
        std::mt19937 rng(43);
        std::uniform_real_distribution<float> step(-3.f, 3.f);
        std::uniform_int_distribution<int> still(0, 3);
        GnomerElectro::StaticCharge theirs;
        StaticMeter::Charge ours;
        Vec2 at{ 0.f, 0.f };
        int discharges = 0;
        bool same = true;
        for (int i = 0; i < 4000; ++i)
        {
            if (still(rng))
                at = Vec2{ at.x + step(rng), at.y + step(rng) };
            if (i % 997 == 500)
                at = Vec2{ at.x + 40.f, at.y };                    // a teleport: adds nothing
            bool const a = theirs.Step(at, 250);
            bool const b = ours.Step(at, 250);
            discharges += a ? 1 : 0;
            same = same && a == b && theirs.Shown() == ours.Shown() && theirs.Value() == ours.Value();
        }
        CHECK(same);
        CHECK(discharges > 0);
        CHECK(StaticMeter::Tune::kPerYd == GnomerElectro::Tune::kStaticPerYd);
        CHECK(StaticMeter::Tune::kDrainPerSec == GnomerElectro::Tune::kStaticDrainPerSec);
        CHECK(StaticMeter::Tune::kDischargeAt == GnomerElectro::Tune::kStaticDischargeAt);
        CHECK(StaticMeter::Tune::kStillYd == GnomerElectro::Tune::kStaticStillYd);
        CHECK(StaticMeter::Tune::kMaxStepYd == GnomerElectro::Tune::kStaticMaxStepYd);
        CHECK(StaticMeter::Tune::kSampleMs == GnomerElectro::Tune::kStaticSampleMs);
        CHECK(StaticMeter::Tune::kBotStandAbove == GnomerElectro::Tune::kStaticBotStandAbove);

        // Skum's numbers: +1 per yd, 2 per s standing; 10 yd then 5 s still drains to 0.
        StaticMeter::Charge skum;
        skum.Step({ 0.f, 0.f }, 250);
        skum.Step({ 5.f, 0.f }, 250);
        skum.Step({ 10.f, 0.f }, 250);                              // two 5 yd samples (8 yd+ is a teleport)
        CHECK(skum.Shown() == 10);
        StaticMeter::Charge jump;
        jump.Step({ 0.f, 0.f }, 250);
        jump.Step({ 10.f, 0.f }, 250);
        CHECK(jump.Shown() == 0);                                   // a 10 yd sample: a teleport, adds nothing
        for (int i = 0; i < 20; ++i)
            skum.Step({ 10.f, 0.f }, 250);
        CHECK(skum.Shown() == 0);
        // Heroic: no drain standing; 20 yd discharges and resets.
        StaticMeter::Rules const heroic = StaticMeter::NoDrainRules();
        StaticMeter::Charge h;
        h.Step({ 0.f, 0.f }, 250, heroic);
        h.Step({ 7.f, 0.f }, 250, heroic);
        for (int i = 0; i < 40; ++i)
            h.Step({ 7.f, 0.f }, 250, heroic);
        CHECK(h.Shown() == 7);
        CHECK(!h.Step({ 14.f, 0.f }, 250, heroic));
        CHECK(h.Step({ 20.f, 0.f }, 250, heroic));
        CHECK(h.Shown() == 0);
        // A stalagmite: 5 per s, 60 held.
        StaticMeter::Charge d;
        d.Set(13.f);
        float const take = StaticMeter::DrainSpotTake(60.f, d.Value(), 5.f, 250);
        CHECK(take > 1.24f && take < 1.26f);
        CHECK(d.Drain(take) == take && d.Value() > 11.7f && d.Value() < 11.8f);
        CHECK(StaticMeter::DrainSpotTake(0.5f, 13.f, 5.f, 250) == 0.5f);        // the spot runs dry
        CHECK(StaticMeter::DrainSpotTake(60.f, 0.2f, 5.f, 250) == 0.2f);        // the meter runs dry
        CHECK(d.Drain(100.f) > 11.7f && d.Value() == 0.f);
    }

    void TestSources()
    {
        std::filesystem::path const src = ModuleSrc();
        std::string const kit = ReadFile(src / "Kit" / "DungeonKitDream.cpp");
        // The sweeps: login, logout (before the save), map change, death, each stripping every dream aura.
        CHECK(Has(kit, "PLAYERHOOK_ON_LOGIN") && Has(kit, "PLAYERHOOK_ON_BEFORE_LOGOUT")
            && Has(kit, "PLAYERHOOK_ON_MAP_CHANGED") && Has(kit, "PLAYERHOOK_ON_PLAYER_JUST_DIED"));
        CHECK(Has(kit, "OnPlayerLogin(Player* player) override { StripDream(player, \"login\"); }"));
        CHECK(Has(kit, "OnPlayerBeforeLogout(Player* player) override { StripDream(player, \"logout\"); }"));
        CHECK(Has(kit, "OnPlayerMapChanged(Player* player) override { StripDream(player, \"map-change\"); }"));
        CHECK(Has(kit, "OnPlayerJustDied(Player* player) override { StripDream(player, \"died\"); }"));
        CHECK(Has(kit, "new dungeon_kit_dream_playerscript();"));
        CHECK(Has(kit, "new GenericCreatureScript<npc_dungeon_kit_carried_unit>(kCarriedUnitScript);"));
        // ReleaseAll wakes everyone and sweeps the map.
        std::string const release = Body(kit, "void DreamWorld::ReleaseAll(");
        CHECK(Has(release, "WakeAll(owner, why);") && Has(release, "StripDream(player, \"release-sweep\")"));
        // Every end path of the bundle releases the world; the owner's death loses the carried unit, the others
        // stand it down (reported) first.
        std::string const close = Body(kit, "void DreamFight::Close(");
        CHECK(Has(close, "_portal.Clear(owner);") && Has(close, "_carried.Lose(owner);")
            && Has(close, "_carried.Stand(owner);") && Has(close, "_world.ReleaseAll(owner, why);"));
        CHECK(Has(Body(kit, "void DreamFight::Evaded("), "Close(owner, DreamWake::Evade, false);"));
        CHECK(Has(Body(kit, "void DreamFight::Reset("), "Close(owner, DreamWake::Reset, false);"));
        CHECK(Has(Body(kit, "void DreamFight::OwnerDied("), "Close(owner, DreamWake::OwnerDied, true);"));
        CHECK(Has(Body(kit, "void DreamFight::FightEnd("), "Close(owner, why, false);"));
        // The hold stands still (no swing at, no chase of an unseen victim).
        std::string const hold = Body(kit, "bool DreamWorld::HoldsEvade(");
        CHECK(Has(hold, "DungeonKit::HoldsEvade(EvadeKind(uint8(why)), living, owner->IsAlive())")
            && Has(hold, "owner->AttackStop();"));
        // Only the kit puts a player in the dream (rule 77): Enter is the one cast of the Dreaming aura.
        CHECK(Has(Body(kit, "DreamEnter DreamWorld::Enter("), "player->CastSpell(player, _spec.aura, true);"));
        // The portal's bots come from the kit's order, humans first.
        std::string const portal = Body(kit, "void DreamPortal::Update(");
        CHECK(Has(portal, "PortalBotsMayTake(_msOpen, Ms(_spec.humansFirst))") && Has(portal, "Shut(owner, \"time\""));
        CHECK(Has(Body(kit, "std::vector<ObjectGuid> DreamPortal::BotOrder("), "PortalBotOrder(all, _spec.rules"));

        // ObjectJobs' KT-WC fields are optional: a job without botCarriers keeps the botsOnly path (Dire Maul).
        std::string const jobs = ReadFile(src / "Kit" / "DungeonKitObjectJobs.cpp");
        CHECK(Has(jobs, "else if (job.spec.botsOnly)"));
        CHECK(Has(jobs, "if (job.spec.anchorPhaseMask)"));

        // The shell cap (Wailing Caverns is shell 15).
        std::string const shell = ReadFile(src / "Kit" / "DungeonTestCommand.cpp");
        CHECK(Has(shell, "kMaxShells = 24;"));

        // The spell ids on both sides (FangLordDream.h and the DT kit file), inside kSpellsKit.
        std::string const fang = ReadFile(src / "WailingCaverns" / "FangLordDream.h");
        std::string const dt = ReadFile(src.parent_path().parent_path().parent_path() / "apps" / "dbc-tools" / "source"
            / "npcs" / "wailing_caverns" / "kit.py");
        struct Id { char const* cpp; char const* py; std::uint32_t id; };
        Id const ids[] = { { "SPELL_DREAMING ", "SPELL_DREAMING = ", 219440 },
            { "SPELL_DREAM_OVERLAY_GREEN ", "SPELL_DREAM_OVERLAY_GREEN = ", 219441 },
            { "SPELL_DREAM_OVERLAY_SOFT ", "SPELL_DREAM_OVERLAY_SOFT = ", 219442 },
            { "SPELL_DREAM_OVERLAY_DARK ", "SPELL_DREAM_OVERLAY_DARK = ", 219443 },
            { "SPELL_DREAM_WAKE ", "SPELL_DREAM_WAKE = ", 219444 },
            { "SPELL_ENTER_THE_DREAM ", "SPELL_ENTER_THE_DREAM = ", 219445 },
            { "SPELL_SOOTHE_THE_BEAST ", "SPELL_SOOTHE_THE_BEAST = ", 219446 },
            { "SPELL_STEP_INTO_THE_LIGHT ", "SPELL_STEP_INTO_THE_LIGHT = ", 219447 } };
        for (Id const& id : ids)
        {
            std::string const n = std::to_string(id.id);
            std::size_t const at = fang.find(id.cpp);
            CHECK(at != std::string::npos && fang.find("= " + n, at) < fang.find('\n', at));
            CHECK(Has(dt, std::string(id.py) + n));
            CHECK(id.id >= 219440 && id.id <= 219469);
        }
    }
#ifdef KIT_DREAM_DRILL_PARITY
    // G1-A: the drill's copy of the portal's bot order names the same bots, in the same order, as the kit's under the
    // default rules, over generated groups (roles, bots and humans, the dead, dreamers, the victim, distance ties).
    void TestDrillPortalParity()
    {
        namespace Drill = BossMechanics::Drill;
        std::mt19937 rng(77);
        std::uniform_int_distribution<int> size(0, 6);
        std::uniform_int_distribution<int> role(0, 3);
        std::uniform_int_distribution<int> coin(0, 5);
        std::uniform_int_distribution<int> dist(0, 4);
        std::uniform_int_distribution<int> count(0, 6);
        PortalRules const rules;
        bool same = true;
        int named = 0;
        for (int i = 0; i < 20000; ++i)
        {
            std::vector<PortalCandidate> ours;
            std::vector<Drill::PortalCandidate> theirs;
            int const n = size(rng);
            for (int k = 0; k < n; ++k)
            {
                PortalCandidate c;
                c.guid = std::uint64_t(100 - k * 7 + (i % 3));
                c.role = PortalRole(role(rng));
                c.bot = coin(rng) != 0;
                c.alive = coin(rng) != 0;
                c.dreaming = coin(rng) == 0;
                c.victim = coin(rng) == 0;
                c.distYd = 5.f * float(dist(rng));
                ours.push_back(c);
                Drill::PortalCandidate d;
                d.guid = c.guid;
                d.role = Drill::PortalRole(std::uint8_t(c.role));
                d.bot = c.bot;
                d.alive = c.alive;
                d.dreaming = c.dreaming;
                d.victim = c.victim;
                d.distYd = c.distYd;
                theirs.push_back(d);
            }
            std::uint32_t const places = std::uint32_t(count(rng));
            std::vector<std::uint64_t> const a = PortalBotOrder(ours, rules, places);
            same = same && a == Drill::PortalBotOrder(theirs, places);
            same = same && AwakeHealers(ours) == Drill::AwakeHealers(theirs);
            named += int(a.size());
        }
        CHECK(same);
        CHECK(named > 1000);
        // The role enums line up value for value (the copy converts by value).
        CHECK(std::uint8_t(Drill::PortalRole::Ranged) == std::uint8_t(PortalRole::Ranged));
        CHECK(std::uint8_t(Drill::PortalRole::Melee) == std::uint8_t(PortalRole::Melee));
        CHECK(std::uint8_t(Drill::PortalRole::Healer) == std::uint8_t(PortalRole::Healer));
        CHECK(std::uint8_t(Drill::PortalRole::Tank) == std::uint8_t(PortalRole::Tank));
    }
#endif
}

int main()
{
    TestReleasePaths();
    TestHold();
    TestSides();
    TestPortal();
    TestCrossing();
    TestCarried();
    TestStaticParity();
    TestSources();
#ifdef KIT_DREAM_DRILL_PARITY
    TestDrillPortalParity();
    return Report("kit_dream_test (drill parity)");
#else
    return Report("kit_dream_test");
#endif
}
