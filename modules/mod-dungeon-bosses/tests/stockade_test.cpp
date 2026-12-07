// Host tests for StockadeRework.h (WP-S0, the Stormwind Stockade skeleton; handoff section 3.2 item 12): slots and data
// ids, the id slices, the rescued mask (bit = trio x 3 + guard), its commit at a boss's DONE and every trio x live bits
// x reload pair, a restart mid-fight committing nothing, the trio rules (bound, reset, summon, loss), the Bazil gate x
// reload, the door roster, the hard mode's offer, flag, verdict, loot bit and kill slot x reload, Bruegal's saved roll,
// the "STK" save, the rooms against their points, the health table, every boss file's NoAssist call (section 3.5 rule
// 29), the instance's registration under the stock name and the hostage tricks' stubs.
#include "../src/Stockade/StockadeRework.h"
#include "check.h"
#include <cmath>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <utility>

using namespace StockadeRework;
namespace S = DungeonKit::State;

namespace
{
    std::string ReadFile(std::filesystem::path const& path)
    {
        std::ifstream in(path);
        std::stringstream text;
        text << in.rdbuf();
        return text.str();
    }

    std::filesystem::path SourceDir()
    {
        return std::filesystem::path(__FILE__).parent_path().parent_path() / "src" / "Stockade";
    }

    std::size_t Count(std::string const& text, std::string const& what)
    {
        std::size_t n = 0;
        for (std::size_t at = text.find(what); at != std::string::npos; at = text.find(what, at + what.size()))
            ++n;
        return n;
    }

    // ceil(base x HealthModifier) in float, as CreatureBaseStats::GenerateHealth does.
    std::uint32_t EngineHealth(std::uint32_t base, float modifier)
    {
        return std::uint32_t(std::ceil(float(base) * modifier));
    }

    bool In(Arena const& arena, Point3 const& p)
    {
        return arena.Contains(p.XY(), p.z);
    }

    float Dist(Point3 const& a, Point3 const& b)
    {
        return std::hypot(a.x - b.x, a.y - b.y);
    }

    StkSave Reloaded(StkSave const& s)
    {
        StkSave out;
        CHECK(ParseStkSave(FormatStkSave(s), out));
        return out;
    }

    std::array<std::uint32_t, 4> constexpr kStates{ { S::NotStarted, S::InProgress, S::Fail, S::Done } };

    void TestSlotsAndIds()
    {
        CHECK(kBossCount == 7);
        CHECK(kEncounterBossCount == 5);
        // slot = DungeonEncounter bit (536 0, 537 1, 538 2, 539 3, 540 4); Bruegal 5 none; 6 the hard mode kill
        CHECK(BOSS_TARGORR == 0 && BOSS_KAM == 1 && BOSS_HAMHOCK == 2 && BOSS_BAZIL == 3 && BOSS_DEXTREN == 4);
        CHECK(BOSS_BRUEGAL == 5 && BOSS_STORM_THE_ROOM == 6);
        CHECK(kEncounterNormal[BOSS_TARGORR] == 536 && kEncounterNormal[BOSS_KAM] == 537);
        CHECK(kEncounterNormal[BOSS_HAMHOCK] == 538 && kEncounterNormal[BOSS_BAZIL] == 539);
        CHECK(kEncounterNormal[BOSS_DEXTREN] == 540);
        // the heroic copies paired by (OrderIndex, Bit, ID): Targorr, Kam, Hamhock, Dextren, Bazil = 1135 to 1139
        CHECK(kEncounterHeroic[BOSS_TARGORR] == 1135 && kEncounterHeroic[BOSS_KAM] == 1136);
        CHECK(kEncounterHeroic[BOSS_HAMHOCK] == 1137 && kEncounterHeroic[BOSS_DEXTREN] == 1138);
        CHECK(kEncounterHeroic[BOSS_BAZIL] == 1139);
        CHECK(kLfgNormal == 12 && kLfgHeroic == 328);
        std::set<std::uint32_t> const ids{ DATA_RESCUED_MASK, DATA_RESCUED_COUNT, DATA_LOST_MASK,
            DATA_LIVE_TRIO_BASE, DATA_LIVE_TRIO_BASE + 1, DATA_LIVE_TRIO_BASE + 2, DATA_LIVE_TRIO_BASE + 3,
            DATA_HOSTAGE_LOST, DATA_BRUEGAL_ROLL, DATA_BAZIL_GATE, DATA_BAZIL_PRESENT, DATA_COMPANIONS_DEAD,
            DATA_HARD_MODE, DATA_HARD_MODE_ARM, DATA_HARD_MODE_VERDICT, DATA_HARD_MODE_KILLED,
            DATA_HARD_MODE_OFFERED, DATA_STAND_DOWN_OFFERED, DATA_GM_MASK, DATA_GM_KILL_HOSTAGE, DATA_GM_BRUEGAL,
            DATA_GM_BAZIL, DATA_GM_HARD_MODE, DATA_GM_RESET };
        CHECK(ids.size() == 24);
        // the guid key ranges never overlap
        CHECK(kGuidBossBase + BOSS_STORM_THE_ROOM < kGuidHostageBase);
        CHECK(kGuidHostageBase + kHostageCount <= kGuidRescuedBase);
        CHECK(kGuidRescuedBase + kHostageCount <= kGuidAnchorBase);
        CHECK(kGuidAnchorBase + kTrioCount <= kGuidInsurgent);
        CHECK(kGuidInsurgent < kGuidConvict && kGuidConvict < kGuidDialogueGuard);
        CHECK(std::string(kInstanceScriptName) == "instance_the_stockade");
        CHECK(std::string(kTestCommand) == "dbtest stockade" && std::string(kLogDungeon) == "stockade-build");
        CHECK(kMapStockade == 34);
    }

    void TestSlices()
    {
        // the slices tile the reservation in order (s3.3)
        std::uint32_t next = kSpellsReservation.first;
        for (IdSlice const& s : kSpellSlices)
        {
            CHECK(s.first == next);
            CHECK(s.last >= s.first);
            next = s.last + 1;
        }
        CHECK(next == kSpellsReservation.last + 1);
        CHECK(kSpellsReservation.Size() == 500);
        CHECK(kSpellsShared.first == 216540 && kSpellsShared.last == 216579);
        CHECK(kSpellsTargorr.first == 216580 && kSpellsBruegal.first == 216640 && kSpellsDextren.first == 216690);
        CHECK(kSpellsKam.first == 216750 && kSpellsHamhock.first == 216810 && kSpellsBazil.first == 216870);
        CHECK(kSpellsStormTheRoom.first == 216930 && kSpellsSpare.first == 217010 && kSpellsSpare.last == 217039);
        // the gear's slice (216500-216539) is below ours
        CHECK(kSpellsReservation.first == 216540);
        for (std::uint32_t id : { kSpellWeakenedCopy, SPELL_SHACKLED, SPELL_BROKEN_CHAINS, SPELL_CHAINED })
            CHECK(kSpellsShared.Contains(id));
        // every build creature inside the reservation; the gear's Whistle guard outside it
        for (std::uint32_t entry : { NPC_CAPTURED_GUARD, NPC_RISEN_INMATE, NPC_RISEN_STOCKADE_GUARD, NPC_POWDER_SPARK,
            NPC_POWDER_KEG, NPC_DEAD_INMATE, NPC_STOCKADE_RIOTER, NPC_RESCUED_GUARD, NPC_DIALOGUE_GUARD, NPC_HEADSMAN,
            NPC_BOTTLE_MAN, NPC_SAPPER, NPC_BRUTE, NPC_RAISED_RIOTER, NPC_MARZON_COPY, NPC_MARLOWE, NPC_CHAIN_ANCHOR,
            NPC_CLOUD_STALKER, NPC_FIRE_STALKER, NPC_ROOM_SMOKE_STALKER, NPC_LANTERN_STALKER })
            CHECK(kCreaturesReservation.Contains(entry));
        CHECK(!kCreaturesReservation.Contains(NPC_WHISTLE_GUARD_GEAR));
        CHECK(kGameObjectsReservation.first == 301470 && kGameObjectsReservation.last == 301489);
    }

    void TestMask()
    {
        CHECK(kHostageCount == 12 && kMaskAll == 0xFFFu && kHardModeThreshold == 9);
        CHECK(TRIO_TARGORR == 0 && TRIO_DEXTREN == 1 && TRIO_KAM == 2 && TRIO_HAMHOCK == 3);
        std::set<std::uint32_t> bits;
        for (std::uint32_t trio = 0; trio < kTrioCount; ++trio)
            for (std::uint32_t guard = 0; guard < kGuardsPerTrio; ++guard)
            {
                std::uint32_t const bit = HostageBit(trio, guard);
                bits.insert(bit);
                CHECK(TrioOfBit(bit) == trio && GuardOfBit(bit) == guard);
                CHECK((TrioMask(trio) & (1u << bit)) != 0);
            }
        CHECK(bits.size() == 12 && *bits.rbegin() == 11);
        CHECK((TrioMask(0) | TrioMask(1) | TrioMask(2) | TrioMask(3)) == kMaskAll);
        CHECK(TrioMask(4) == 0);
        // the trio of a slot: Targorr 0, Dextren 1, Kam 2, Hamhock 3; Bruegal, Bazil and the hard mode none
        CHECK(TrioOfSlot(BOSS_TARGORR) == TRIO_TARGORR && TrioOfSlot(BOSS_DEXTREN) == TRIO_DEXTREN);
        CHECK(TrioOfSlot(BOSS_KAM) == TRIO_KAM && TrioOfSlot(BOSS_HAMHOCK) == TRIO_HAMHOCK);
        CHECK(!TrioOfSlot(BOSS_BRUEGAL) && !TrioOfSlot(BOSS_BAZIL) && !TrioOfSlot(BOSS_STORM_THE_ROOM));
        for (std::uint32_t trio = 0; trio < kTrioCount; ++trio)
            CHECK(TrioOfSlot(kTrioSlot[trio]) == trio);
        CHECK(RescuedCount(0) == 0 && RescuedCount(kMaskAll) == 12 && RescuedCount(0xF000u | 0x7u) == 3);

        // The commit (ruling 11): each trio x each live 3-bit value x any prior mask: that trio's bits become the live
        // bits, no other trio's bit moves, and the result survives a save and reload.
        for (std::uint32_t prior : { 0u, kMaskAll, 0x5A5u, 0x249u })
            for (std::uint32_t trio = 0; trio < kTrioCount; ++trio)
                for (std::uint32_t live = 0; live < 8; ++live)
                {
                    std::uint32_t const mask = CommitTrio(prior, trio, live);
                    CHECK(TrioBits(mask, trio) == live);
                    CHECK((mask & ~TrioMask(trio)) == (prior & ~TrioMask(trio)));
                    StkSave s;
                    s.states[kTrioSlot[trio]] = S::Done;
                    s.rescuedMask = mask;
                    CHECK(Reloaded(s).rescuedMask == mask);
                }
        // stray high bits never survive
        CHECK(CommitTrio(0xF000u, 0, 0x7u) == 0x7u);

        // a boss's report counts while his trio is in the room, never once he is DONE
        for (std::uint32_t state : kStates)
            CHECK(HostageLossAccepted(4, state) == (state != S::Done));
        CHECK(!HostageLossAccepted(12, S::InProgress));
    }

    void TestTrioRules()
    {
        for (std::uint32_t state : kStates)
            CHECK(TrioBoundInRoom(state) == (state != S::Done));
        // the reset: IN_PROGRESS -> NOT_STARTED or FAIL only (a pull, a kill, a reload's settle never reset)
        for (std::uint32_t from : kStates)
            for (std::uint32_t to : kStates)
                CHECK(TrioResetsOn(from, to) == (from == S::InProgress && (to == S::NotStarted || to == S::Fail)));
        // the watch's summon: out of a fight, not DONE, missing, not lost, grid loaded
        for (std::uint32_t state : kStates)
            for (int present = 0; present < 2; ++present)
                for (int lost = 0; lost < 2; ++lost)
                    for (int grid = 0; grid < 2; ++grid)
                    {
                        bool const want = state != S::Done && state != S::InProgress && !present && !lost && grid;
                        CHECK(HostageSummonDue(state, present, lost, grid) == want);
                    }
        CHECK(kTrioReleaseMs >= 5000);
    }

    // A restart mid-fight (RB-2, s3.2 item 2): an IN_PROGRESS slot reloads NOT_STARTED and nothing was committed, so
    // the trio is re-summoned whole and the mask stands.
    void TestRestartMidFight()
    {
        for (std::uint32_t trio = 0; trio < kTrioCount; ++trio)
        {
            StkSave s;
            s.rescuedMask = 0x0F0u;
            s.states[kTrioSlot[trio]] = S::InProgress;
            StkSave const r = Reloaded(s);
            CHECK(r.states[kTrioSlot[trio]] == S::NotStarted);
            CHECK(r.rescuedMask == 0x0F0u);
            CHECK(HostageSummonDue(r.states[kTrioSlot[trio]], false, false, true));
        }
    }

    void TestBazilGate()
    {
        // the party stands from Hamhock's DONE until Bazil is DONE, through every reload
        for (std::uint32_t hamhock : kStates)
            for (std::uint32_t bazil : kStates)
            {
                StkSave s;
                s.states[BOSS_HAMHOCK] = hamhock;
                s.states[BOSS_BAZIL] = bazil;
                s.companionsDead = kCompanionConvict;
                StkSave const r = Reloaded(s);
                std::uint32_t const h = r.states[BOSS_HAMHOCK];
                std::uint32_t const b = r.states[BOSS_BAZIL];
                CHECK(h == (hamhock == S::Done ? S::Done : S::NotStarted));
                CHECK(BazilPartyStands(h, b) == (h == S::Done && b != S::Done));
                // a restart summons him again (his IN_PROGRESS reloads NOT_STARTED)
                CHECK(BazilSummonDue(h, b, false, true) == (h == S::Done && b != S::Done));
                // companions' deaths are saved only once the gate opened
                CHECK(r.companionsDead == (h == S::Done ? kCompanionConvict : 0u));
                CHECK(DialogueGuardStands(true, h, b) == BazilPartyStands(h, b));
                CHECK(!DialogueGuardStands(false, h, b));
            }
        // live: never a second Bazil while one fights, nor with the grid unloaded or him present
        CHECK(!BazilSummonDue(S::Done, S::InProgress, false, true));
        CHECK(!BazilSummonDue(S::Done, S::NotStarted, true, true));
        CHECK(!BazilSummonDue(S::Done, S::NotStarted, false, false));
        // R-1-FW N-1: a GM clear keeps tracking a Bazil in combat (he is not despawned), so his evade (slot 3 back to
        // NOT_STARTED, present) never summons a second one; an idle or dead one is forgotten
        CHECK(BazilKeptOnClear(true, true));
        CHECK(!BazilKeptOnClear(true, false) && !BazilKeptOnClear(false, true) && !BazilKeptOnClear(false, false));
        CHECK(!BazilSummonDue(S::Done, S::NotStarted, BazilKeptOnClear(true, true), true));
        // a killed companion is never summoned again; the other is
        CHECK(!CompanionSummonDue(S::Done, S::NotStarted, kCompanionInsurgent, kCompanionInsurgent, false, true));
        CHECK(CompanionSummonDue(S::Done, S::NotStarted, kCompanionInsurgent, kCompanionConvict, false, true));
        CHECK(!CompanionSummonDue(S::NotStarted, S::NotStarted, 0, kCompanionConvict, false, true));
    }

    void TestRoster()
    {
        for (std::uint32_t hamhock : kStates)
            for (std::uint32_t bazil : kStates)
            {
                CHECK(DoorRosterStands(hamhock) == (hamhock == S::Done));
                CHECK(DoorRosterRefreshAllowed(hamhock, bazil)
                    == (hamhock == S::Done && bazil != S::InProgress && bazil != S::Done));
                CHECK(DoorRosterMask(0x5A5u, hamhock) == (hamhock == S::Done ? 0x5A5u : 0u));
            }
        // R-1-BZ n1: only an armed pull's wipe rebuilds the whole roster
        CHECK(DoorRosterRebuiltOnWipe(true) && !DoorRosterRebuiltOnWipe(false));
        // a trio committed after Hamhock joins the roster: the roster mask is the committed mask
        std::uint32_t mask = CommitTrio(0, TRIO_HAMHOCK, 0x7u);
        CHECK(DoorRosterMask(mask, S::Done) == TrioMask(TRIO_HAMHOCK));
        mask = CommitTrio(mask, TRIO_TARGORR, 0x5u);
        CHECK(DoorRosterMask(mask, S::Done) == (TrioMask(TRIO_HAMHOCK) | 0x5u));
        // one rioter of each wave stopped per three guards (SP BT1): 12 stop 4, 2 stop none
        CHECK(RioterStopCount(12) == 4 && RioterStopCount(9) == 3 && RioterStopCount(2) == 0);
    }

    void TestHardMode()
    {
        // the offer: heroic, 9 or more rescued, Hamhock DONE, Bazil neither fighting nor DONE, not armed
        for (std::uint32_t count = 0; count <= 12; ++count)
        {
            std::uint32_t const mask = (1u << count) - 1u;
            for (std::uint32_t bazil : kStates)
                for (std::uint32_t flag = 0; flag < 2; ++flag)
                    for (int heroic = 0; heroic < 2; ++heroic)
                    {
                        bool const want = heroic && count >= 9 && bazil != S::InProgress && bazil != S::Done && !flag;
                        CHECK(HardModeOffered(heroic, mask, S::Done, bazil, flag) == want);
                        CHECK(!HardModeOffered(heroic, mask, S::NotStarted, bazil, flag));
                        CHECK(StandDownOffered(flag, bazil) == (flag && bazil != S::InProgress && bazil != S::Done));
                    }
        }
        // the verdict: armed only on heroic with the flag and the armed verdict (RB-24)
        CHECK(HardModeArmed(true, 1, kVerdictArmed));
        CHECK(!HardModeArmed(true, 1, kVerdictPlain) && !HardModeArmed(true, 0, kVerdictArmed));
        CHECK(!HardModeArmed(false, 1, kVerdictArmed) && !HardModeArmed(true, 1, kVerdictNone));
        // the loot bit: armed and not dead yet
        CHECK(HardModeLootLit(true, S::InProgress) && !HardModeLootLit(true, S::Done) && !HardModeLootLit(false, 1));
        // the GM path: heroic only to arm; never while he fights or once he is DONE; clear any time before that
        CHECK(GmHardModeAllowed(true, S::NotStarted, 1) && !GmHardModeAllowed(false, S::NotStarted, 1));
        CHECK(GmHardModeAllowed(false, S::NotStarted, 0) && !GmHardModeAllowed(true, S::InProgress, 0));
        CHECK(!GmHardModeAllowed(true, S::Done, 1));

        // flag x slot 3 x slot 6 through a reload: the flag holds; slot 6 only with Bazil DONE and the flag
        for (std::uint32_t flag : { 0u, 1u, 7u })
            for (std::uint32_t bazil : kStates)
                for (std::uint32_t kill : kStates)
                {
                    StkSave s;
                    s.states[BOSS_HAMHOCK] = S::Done;
                    s.states[BOSS_BAZIL] = bazil;
                    s.states[BOSS_STORM_THE_ROOM] = kill;
                    s.hardMode = flag;
                    StkSave const r = Reloaded(s);
                    CHECK(r.hardMode == (flag ? 1u : 0u));
                    bool const killKept = kill == S::Done && bazil == S::Done && flag;
                    CHECK(r.states[BOSS_STORM_THE_ROOM] == (killKept ? S::Done : S::NotStarted));
                }
    }

    void TestBruegal()
    {
        CHECK(kBruegalPresentPct == 30);
        // the roll survives a reload; a broken value reads Unrolled
        for (std::uint32_t roll : { DungeonKit::Roll::Unrolled, DungeonKit::Roll::Present, DungeonKit::Roll::Absent })
        {
            StkSave s;
            s.bruegalRoll = roll;
            CHECK(Reloaded(s).bruegalRoll == roll);
        }
        StkSave broken;
        broken.bruegalRoll = 9;
        CHECK(Reloaded(broken).bruegalRoll == DungeonKit::Roll::Unrolled);
        // hidden only when absent and not DONE (DONE: the veto keeps him dead)
        for (std::uint32_t state : kStates)
        {
            CHECK(BruegalHidden(DungeonKit::Roll::Absent, state) == (state != S::Done));
            CHECK(!BruegalHidden(DungeonKit::Roll::Present, state));
            CHECK(!BruegalHidden(DungeonKit::Roll::Unrolled, state));
        }
        // the spawn guid the instance respawns and vetoes
        CHECK(kBruegalSpawnGuid == 79090);
        std::set<std::uint32_t> slots;
        for (BossSpawn const& spawn : kBossSpawns)
            slots.insert(spawn.slot);
        CHECK(slots.size() == 5 && !slots.count(BOSS_BAZIL) && !slots.count(BOSS_STORM_THE_ROOM));
    }

    void TestSave()
    {
        StkSave s;
        s.states = { { S::Done, S::NotStarted, S::Done, S::NotStarted, S::Done, S::Done, S::NotStarted } };
        s.rescuedMask = 0xABCu;
        s.hardMode = 1;
        s.bruegalRoll = DungeonKit::Roll::Absent;
        s.companionsDead = kCompanionsAll;
        std::string const text = FormatStkSave(s);
        CHECK(text.rfind("S T K ", 0) == 0);
        StkSave const r = Reloaded(s);
        CHECK(r.states == s.states && r.rescuedMask == 0xABCu && r.hardMode == 1);
        CHECK(r.bruegalRoll == DungeonKit::Roll::Absent && r.companionsDead == kCompanionsAll);
        // a short tail (an older save) leaves the extras at 0; a foreign header is refused
        StkSave shortTail;
        CHECK(ParseStkSave("S T K 3 0 3 0 0 0 0", shortTail));
        CHECK(shortTail.states[BOSS_TARGORR] == S::Done && shortTail.rescuedMask == 0 && shortTail.hardMode == 0);
        StkSave foreign;
        CHECK(!ParseStkSave("U L D 3 3 3", foreign));
        CHECK(!ParseStkSave("", foreign));
        // a stray mask bit above 12 is dropped
        StkSave high;
        high.rescuedMask = 0x1FFFu;
        CHECK(Reloaded(high).rescuedMask == kMaskAll);
    }

    void TestRoomsAndPoints()
    {
        // every boss stands in his arena (Bazil in the walk-out arena, his chamber; his leash is the hall)
        CHECK(In(ArenaFor(BOSS_TARGORR), kTargorrSpawn));
        CHECK(In(ArenaFor(BOSS_KAM), kKamSpawn));
        CHECK(In(ArenaFor(BOSS_HAMHOCK), kHamhockSpawn));
        CHECK(In(ArenaFor(BOSS_DEXTREN), kDextrenSpawn));
        CHECK(In(ArenaFor(BOSS_BRUEGAL), kBruegalSpawn));
        CHECK(In(BazilPullArena(), kBazilSpawn) && !In(BazilArena(), kBazilSpawn));
        CHECK(In(BazilPullArena(), kInsurgentSpot) && In(BazilPullArena(), kConvictSpot));
        CHECK(In(BazilPullArena(), kBazilDoor));
        // s10 #20: his leash is Hamhock's hall
        CHECK(In(BazilArena(), kRioterEntry) && In(BazilArena(), kDialogueGuardSpot));
        CHECK(In(BazilArena(), { kHamhockHallCenter.x, kHamhockHallCenter.y, -35.19f, 0.f }));
        CHECK(!In(BazilArena(), kBazilDoor) && !In(BazilArena(), kHallway));
        // no room holds another boss
        CHECK(!In(TargorrArena(), kBruegalSpawn) && !In(KamArena(), kHamhockSpawn));
        CHECK(!In(HamhockArena(), kKamSpawn) && !In(DextrenArena(), kBruegalSpawn));
        // every hostage kneels in his trio's room, on no prop, within 2 yd of his trio's first or as specified
        for (std::uint32_t bit = 0; bit < kHostageCount; ++bit)
        {
            Point3 const& at = kHostageSpots[bit];
            CHECK(In(TrioRoom(TrioOfBit(bit)), at));
            CHECK(!InsideProp(at.XY()));
        }
        // Targorr's three as the designer pasted them, executed y 5.155 first; the block is guard 1's spot
        CHECK(kHostageSpots[HostageBit(TRIO_TARGORR, 0)].y > kHostageSpots[HostageBit(TRIO_TARGORR, 1)].y);
        CHECK(kHostageSpots[HostageBit(TRIO_TARGORR, 1)].y > kHostageSpots[HostageBit(TRIO_TARGORR, 2)].y);
        CHECK(Dist(kTargorrBlock, kHostageSpots[HostageBit(TRIO_TARGORR, 1)]) < 0.01f);
        // Dextren's three within 2 yd of the corner (gap 6)
        Point3 const corner{ 159.777f, 133.108f, -33.94f, 0.f };
        for (std::uint32_t guard = 0; guard < kGuardsPerTrio; ++guard)
            CHECK(Dist(corner, kHostageSpots[HostageBit(TRIO_DEXTREN, guard)]) <= 2.f);
        // Kam's three 1.5 yd room-side of their kegs
        for (std::uint32_t guard = 0; guard < kGuardsPerTrio; ++guard)
        {
            float const d = Dist(kKamKegs[guard], kHostageSpots[HostageBit(TRIO_KAM, guard)]);
            CHECK(d > 1.45f && d < 1.55f);
            CHECK(In(KamArena(), kKamKegs[guard]));
        }
        // Hamhock's pile 8 yd behind him (gap 9)
        for (std::uint32_t guard = 0; guard < kGuardsPerTrio; ++guard)
        {
            float const d = Dist(kHamhockSpawn, kHostageSpots[HostageBit(TRIO_HAMHOCK, guard)]);
            CHECK(d > 7.5f && d < 8.5f);
        }
        // anchors in their rooms; Kam's trio has none (D4's kegs)
        for (std::uint32_t trio = 0; trio < kTrioCount; ++trio)
            CHECK(kTrioAnchors[trio].present == (trio != TRIO_KAM));
        for (std::uint32_t trio = 0; trio < kTrioCount; ++trio)
            if (kTrioAnchors[trio].present)
                CHECK(In(TrioRoom(trio), kTrioAnchors[trio].at));
        // the door roster: twelve spots in the hall, 4 to 8.5 yd out from the door, at least 1.5 yd apart
        for (std::size_t i = 0; i < kRosterSpots.size(); ++i)
        {
            CHECK(In(BazilArena(), kRosterSpots[i]));
            float const d = Dist(kBazilDoor, kRosterSpots[i]);
            CHECK(d >= 4.f && d <= 8.5f);
            for (std::size_t j = i + 1; j < kRosterSpots.size(); ++j)
                CHECK(Dist(kRosterSpots[i], kRosterSpots[j]) >= 1.5f);
        }
        // the moved Inmate (s7 #17 A): 8 yd up the corridor, out of reach of the landing and the quest NPC
        CHECK(Dist(kMovedInmateSpot, kFinderStart) > 30.f);
        CHECK(Dist(kMovedInmateSpot, kMarloweSpot) > 25.f);
        CHECK(kDeletedSpawns.size() == 5);
        // the props are inside the rooms they belong to
        CHECK(DextrenArena().Contains(kProps[0].center, -33.9f) && KamArena().Contains(kProps[2].center, -34.9f));
    }

    void TestHealth()
    {
        CHECK(EngineHealth(kBaseHealthWarrior24, HealthModifier::kTargorr) == Health::kTargorr.normal);
        CHECK(EngineHealth(kBaseHealthWarrior25, HealthModifier::kBruegal) == Health::kBruegal.normal);
        CHECK(EngineHealth(kBaseHealthWarrior25, HealthModifier::kDextren) == Health::kDextren.normal);
        CHECK(EngineHealth(kBaseHealthWarrior25, HealthModifier::kKam) == Health::kKam.normal);
        CHECK(EngineHealth(kBaseHealthPaladin25, HealthModifier::kHamhock) == Health::kHamhock.normal);
        CHECK(EngineHealth(kBaseHealthWarrior25, HealthModifier::kBazil) == Health::kBazil.normal);
        // within 0.1% of the spec x2.0 (s3.6, s7 #2 A)
        auto near = [](std::uint32_t got, std::uint32_t want)
        {
            return std::fabs(double(got) - want) <= want / 1000.0;
        };
        CHECK(near(Health::kTargorr.normal, 37000) && near(Health::kBruegal.normal, 26800));
        CHECK(near(Health::kDextren.normal, 36000) && near(Health::kKam.normal, 40000));
        CHECK(near(Health::kHamhock.normal, 44000) && near(Health::kBazil.normal, 42000));
        // heroic and the hard mode at the spec's numbers (ruling 42 folded in)
        CHECK(Health::kTargorr.heroic == 375000 && Health::kBruegal.heroic == 350000);
        CHECK(Health::kDextren.heroic == 250000 && Health::kKam.heroic == 325000);
        CHECK(Health::kHamhock.heroic == 312500 && Health::kBazil.heroic == 250000);
        CHECK(Health::kStormTheRoom == 375000 && Health::kStormTheRoom > Health::kBazil.heroic);
        CHECK(Health::kStockadeRioter.normal == 600 && Health::kStockadeRioter.heroic == 7500);
        CHECK(Health::kRisenInmate.normal == 900 && Health::kRisenInmate.heroic == 11875);
        CHECK(Health::kMarzon == 112500 && Health::kLieutenant == 15000 && Health::kRaisedRioter == 3750);
        CHECK(kReferenceNormal24.nonTank == 1497 && kReferenceNormal25.tank == 1551);
        CHECK(kReferenceHeroic.nonTank == 4120);
        CHECK(kHardModeGuardDps == 190 && kFreedGuardDps.normal == 45 && kFreedGuardDps.heroic == 625);
        CHECK(kWarningFloorMs == 1500);
    }

    // Section 3.5 rule 29 (LESSONS L1): every `struct boss_` of a boss file calls StockadeRework::NoAssist(me) in its
    // UpdateAI before UpdateVictim(); every boss_*.cpp of the folder is listed in kBossFiles.
    void TestNoAssistInEveryBossFile()
    {
        std::filesystem::path const dir = SourceDir();
        CHECK(std::filesystem::is_directory(dir));
        std::set<std::string> listed;
        for (char const* file : kBossFiles)
        {
            listed.insert(file);
            std::string const text = ReadFile(dir / file);
            CHECK(!text.empty());
            std::size_t const bosses = Count(text, "\nstruct boss_");
            CHECK(bosses >= 1);
            std::size_t checked = 0;
            for (std::size_t at = text.find("\nstruct boss_"); at != std::string::npos;
                at = text.find("\nstruct boss_", at + 1))
            {
                std::size_t const next = text.find("\nstruct ", at + 1);
                std::string const body = text.substr(at, next == std::string::npos ? std::string::npos : next - at);
                std::size_t const update = body.find("void UpdateAI(");
                CHECK(update != std::string::npos);
                if (update == std::string::npos)
                    continue;
                std::size_t const victim = body.find("UpdateVictim()", update);
                CHECK(victim != std::string::npos);
                std::size_t const call = body.find("StockadeRework::NoAssist(me);", update);
                CHECK(call != std::string::npos && call < victim);
                ++checked;
            }
            CHECK(checked == bosses);
        }
        for (auto const& entry : std::filesystem::directory_iterator(dir))
        {
            std::string const name = entry.path().filename().string();
            if (name.rfind("boss_", 0) == 0 && entry.path().extension() == ".cpp")
                CHECK(listed.count(name) == 1);
        }
    }

    // The instance: registered under the stock name (s7 #3 A), the save header, the slots, the respawn veto, the commit
    // inside the trio's DONE only, slot 6 inside Bazil's DONE, the verdict gate (RB-24), the explicit saves (RB-2), the
    // summons' template guard, no JustDied hook (rule 1), the stock instance not registered twice.
    void TestInstanceSource()
    {
        std::string const text = ReadFile(SourceDir() / "instance_the_stockade_rework.cpp");
        CHECK(!text.empty());
        CHECK(Count(text, "InstanceMapScript(kInstanceScriptName, MAP_STORMWIND_STOCKADE)") == 1);
        CHECK(Count(text, "SetHeaders(kSaveHeader);") == 1);
        CHECK(Count(text, "SetBossNumber(kBossCount);") == 1);
        CHECK(Count(text, "RegisterBossSpawn(spawn.guid, spawn.slot);") == 1);
        CHECK(Count(text, "_mask = CommitTrio(_mask, trio, live);") == 1);
        CHECK(Count(text, "ForceBossState(BOSS_STORM_THE_ROOM, DONE);") == 1);
        CHECK(Count(text, "HardModeArmed(Heroic(), _hardMode, _verdict)") >= 3);
        CHECK(Count(text, "SaveToDB();") >= 8);
        CHECK(Count(text, "void JustDied") == 0);
        CHECK(Count(text, "sObjectMgr->GetCreatureTemplate(entry)") == 1);
        CHECK(Count(text, "DungeonKit::RollOnce(this, DATA_BRUEGAL_ROLL, kBruegalPresentPct)") == 1);
        CHECK(Count(text, "AddSC_instance_the_stockade()") == 0);
        CHECK(Count(text, "LoadObjectData(creatureData, nullptr);") == 1);
        // Bazil is summoned: never in ObjectData (rule 3)
        CHECK(Count(text, "{ NPC_BAZIL,") == 0);
    }

    // The hostage tricks: one stub file per trick, each defining its factory (HostageTricks.h); the boss WPs own them.
    // CLEAR1 DIAG cause 1: the party stood in the corridor outside Hamhock's hall on non-strict bounds and the tank
    // fought alone. Hamhock's, Bazil's (the same hall) and Kam's floor bounds are Strict (a bot outside walks in);
    // the DIAG's corridor spots are outside the hall, its tank's spot inside.
    void TestStrictFloors()
    {
        CHECK(FloorBoundsStrict(BOSS_HAMHOCK) && FloorBoundsStrict(BOSS_BAZIL) && FloorBoundsStrict(BOSS_KAM));
        CHECK(FloorBoundsStrict(BOSS_STORM_THE_ROOM));
        CHECK(!FloorBoundsStrict(BOSS_TARGORR) && !FloorBoundsStrict(BOSS_BRUEGAL) && !FloorBoundsStrict(BOSS_DEXTREN));
        for (Vec2 const p : { Vec2{ 113.6f, -89.9f }, Vec2{ 119.1f, -82.7f }, Vec2{ 118.1f, -83.6f },
            Vec2{ 116.9f, -78.0f }, Vec2{ 105.6f, -63.9f } })
            CHECK(!HamhockArena().Contains(p, -33.9f) && !BazilArena().Contains(p, -33.9f));
        CHECK(HamhockArena().Contains(Vec2{ 110.8f, -96.2f }, -33.9f));     // the tank at the engage
        CHECK(!KamArena().Contains(Vec2{ 100.2f, -62.6f }, -34.9f));       // the Fallback onto the Convicts
        std::string const kit = ReadFile(SourceDir() / "StockadeKit.cpp");
        CHECK(Count(kit, "if (FloorBoundsStrict(slot))") == 1 && Count(kit, "bounds.Strict().InsideFirst();") == 1);
        for (char const* slot : { "BOSS_TARGORR", "BOSS_BRUEGAL", "BOSS_DEXTREN", "BOSS_KAM", "BOSS_HAMHOCK",
            "BOSS_BAZIL" })
            CHECK(Count(kit, std::string("return FloorBoundsOf(") + slot + ");") == 1);
    }

    // CLEAR1 DIAG Q3: an absent roll left him up in every instance (BossAI::_Reset cancels the despawn queued at his
    // create). His Reset queues it again after _Reset; the instance's watch backs it up.
    void TestBruegalAbsentHolds()
    {
        namespace R = DungeonKit::Roll;
        for (std::uint32_t state : { S::NotStarted, S::InProgress, S::Fail, S::Done, S::Special })
        {
            CHECK(BruegalDespawnNow(R::Absent, state, true, false) == (state != S::Done));
            CHECK(!BruegalDespawnNow(R::Absent, state, true, true));    // never mid-fight (a GM flip)
            CHECK(!BruegalDespawnNow(R::Absent, state, false, false));  // already gone
            CHECK(!BruegalDespawnNow(R::Present, state, true, false));
            CHECK(!BruegalDespawnNow(R::Unrolled, state, true, false));
        }
        std::string const boss = ReadFile(SourceDir() / "boss_bruegal_ironknuckle_rework.cpp");
        std::size_t const reset = boss.find("void Reset() override");
        std::size_t const base = boss.find("_Reset();", reset);
        std::size_t const hold = boss.find("HoldAbsentRoll();", reset);
        std::size_t const end = boss.find("void HoldAbsentRoll()", reset);
        CHECK(reset != std::string::npos && base < hold && hold < end);
        CHECK(Count(boss, "BruegalDespawnNow(stockade->GetData(DATA_BRUEGAL_ROLL), SlotState(stockade, BOSS_BRUEGAL)")
            == 1);
        CHECK(Count(boss, "me->DespawnOrUnsummon(Milliseconds(kBruegalDespawnDelayMs));") == 1);
        std::string const inst = ReadFile(SourceDir() / "instance_the_stockade_rework.cpp");
        std::size_t const watch = inst.find("void Watch()");
        CHECK(watch != std::string::npos && inst.find("HoldBruegalAbsent();", watch) < inst.find("RefreshTrio", watch));
        CHECK(Count(inst, "BruegalDespawnNow(_bruegalRoll, Slot(BOSS_BRUEGAL), bruegal->IsAlive(), "
            "bruegal->IsInCombat())") == 1);
    }

    // CLEAR1 DIAG fix 3: every Hamhock line carries his health and the fight clock, as Bruegal's do.
    void TestHamhockLogLine()
    {
        std::string const text = ReadFile(SourceDir() / "boss_hamhock_rework.cpp");
        CHECK(Count(text, "void LogHh(char const* mechanic, std::string const& detail = {}) const") == 1);
        CHECK(Count(text, "\"{}{}hp={:.1f} t={:.1f}\"") == 1);
        CHECK(Count(text, "DungeonKit::LogMechanic(") == 1);  // every line goes through LogHh
    }

    void TestHostageTrickStubs()
    {
        std::filesystem::path const dir = SourceDir();
        std::string const header = ReadFile(dir / "HostageTricks.h");
        CHECK(!header.empty());
        std::array<std::pair<char const*, char const*>, 4> const tricks{ {
            { "HostageTrickExecution.cpp", "MakeExecution(" }, { "HostageTrickGnaw.cpp", "MakeGnaw(" },
            { "HostageTrickKegSpark.cpp", "MakeKegSpark(" }, { "HostageTrickToss.cpp", "MakeGuardToss(" },
        } };
        for (auto const& [file, factory] : tricks)
        {
            std::string const text = ReadFile(dir / file);
            CHECK(!text.empty());
            CHECK(Count(text, factory) == 1);
            CHECK(Count(header, factory) == 1);
        }
    }
}

int main()
{
    TestSlotsAndIds();
    TestSlices();
    TestMask();
    TestTrioRules();
    TestRestartMidFight();
    TestBazilGate();
    TestRoster();
    TestHardMode();
    TestBruegal();
    TestSave();
    TestRoomsAndPoints();
    TestHealth();
    TestNoAssistInEveryBossFile();
    TestInstanceSource();
    TestHostageTrickStubs();
    TestStrictFloors();
    TestBruegalAbsentHolds();
    TestHamhockLogLine();
    return Report("stockade_test");
}
