// Host tests for UldamanRework.h (WP-S0, the Uldaman skeleton): slots and data ids, the id slices, the door rules and
// every door x slot x reload pair, Ironaya's release before and after a reload, the stock data ids 1 and 2 (the #8024
// guard), the Stone Keepers' trial frame, the Keepers' chest and the End NPC with their reload pairs, the hard mode's
// latch, commit, verdict and loot bit, the Finder sections, the "ULD" save with the stock "U D" reader, the floors, the
// rooms against their points, the health table, every boss file's NoAssist call (section 3.5 rule 29) and the
// instance's registration under the stock name.
#include "../src/Uldaman/UldamanRework.h"
#include "check.h"
#include <cmath>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <string>

using namespace UldamanRework;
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
        return std::filesystem::path(__FILE__).parent_path().parent_path() / "src" / "Uldaman";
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

    UldSave Reloaded(UldSave const& s)
    {
        UldSave out;
        CHECK(ParseUldSave(FormatUldSave(s), out));
        return out;
    }

    void TestSlotsAndIds()
    {
        CHECK(kBossCount == 10);
        CHECK(kEncounterBossCount == 9);
        // slot = DungeonEncounter bit (547 0, 548 1, 549 2, 1114 3, 551 4, 552 5, 553 6, 554 7, 1115 8); slot 9 none
        CHECK(BOSS_REVELOSH == 0 && BOSS_LOST_DWARVES == 1 && BOSS_IRONAYA == 2 && BOSS_OBSIDIAN_SENTINEL == 3);
        CHECK(BOSS_ANCIENT_STONE_KEEPER == 4 && BOSS_GALGANN == 5 && BOSS_GRIMLOK == 6 && BOSS_ARCHAEDAS == 7);
        CHECK(BOSS_STONE_KEEPERS == 8 && BOSS_MAKERS_LIGHTS == 9);
        CHECK(kEncounterNormal[BOSS_OBSIDIAN_SENTINEL] == 1114 && kEncounterNormal[BOSS_STONE_KEEPERS] == 1115);
        CHECK(kEncounterNormal[BOSS_ARCHAEDAS] == 554 && kEncounterNormal[BOSS_IRONAYA] == 549);
        CHECK(kEncounterHeroic[BOSS_ARCHAEDAS] == 1124 && kEncounterHeroic[BOSS_STONE_KEEPERS] == 1123);
        std::set<std::uint32_t> const heroic(kEncounterHeroic.begin(), kEncounterHeroic.end());
        CHECK(heroic.size() == 9 && *heroic.begin() == 1116 && *heroic.rbegin() == 1124);
        CHECK(kSlotSection[BOSS_IRONAYA] == 1 && kSlotSection[BOSS_GRIMLOK] == 2 && kSlotSection[BOSS_ARCHAEDAS] == 3);
        CHECK(kSlotSection[BOSS_MAKERS_LIGHTS] == 0);
        // the stock data ids keep their numbers (rule 41); every data id distinct
        CHECK(DATA_IRONAYA_DOORS == 0 && DATA_STONE_KEEPERS == 1 && DATA_ARCHAEDAS == 2);
        std::set<std::uint32_t> const ids{ DATA_IRONAYA_DOORS, DATA_STONE_KEEPERS, DATA_ARCHAEDAS, DATA_SECTION,
            DATA_SEAL_OPEN, DATA_HARD_MODE, DATA_HARD_MODE_VERDICT, DATA_HARD_MODE_KILLED, DATA_CONDUIT_LATCH,
            DATA_TRIAL_STATE, DATA_KEEPERS_CHEST, DATA_END_NPC, DATA_GM_HARD_MODE, DATA_GM_CHEST, DATA_GM_END_NPC,
            DATA_GM_SECTION, DATA_GM_RELEASE, DATA_GM_TRIAL };
        CHECK(ids.size() == 18);
        std::set<std::uint32_t> const guids{ kGuidBossBase, kGuidBossBase + BOSS_MAKERS_LIGHTS, kGuidEric, kGuidOlaf,
            kGuidKeeperBase, kGuidKeeperBase + 3, kGuidKeystone, kGuidSeal, kGuidEchomokDoor, kGuidTempleDoorEast,
            kGuidTempleDoorWest, kGuidTempleDoorLower, kGuidVault, kGuidAltarKeepers, kGuidAltarArchaedas,
            kGuidTrialController, kGuidEndNpc, kGuidKeepersChest };
        CHECK(guids.size() == 18);
        CHECK(kGuidBossBase + kBossCount <= kGuidEric && kGuidKeeperBase + kKeeperCount <= kGuidKeystone);
        // the Keepers by spawn (RB-3), the stock chain a permutation of them
        CHECK(KeeperIndexOf(27554) == std::optional<std::uint32_t>(0));
        CHECK(KeeperIndexOf(28368) == std::optional<std::uint32_t>(3));
        CHECK(!KeeperIndexOf(4857));
        std::set<std::uint32_t> const chain(kKeeperChainOrder.begin(), kKeeperChainOrder.end());
        std::set<std::uint32_t> const spawns(kKeeperSpawns.begin(), kKeeperSpawns.end());
        CHECK(chain == spawns && kKeeperChainOrder[0] == 27554);
        CHECK(kIronayaHeldUnitFlags == 33554434);
    }

    void TestSlices()
    {
        // the slices tile the reservation, in order, with no gap or overlap
        std::uint32_t next = kSpellsReservation.first;
        for (IdSlice const& s : kSpellSlices)
        {
            CHECK(s.first == next && s.last >= s.first);
            next = s.last + 1;
        }
        CHECK(next == kSpellsReservation.last + 1);
        CHECK(kSpellsShared.Contains(kSpellWeakenedCopy));
        CHECK(kSpellsStoneKeepers.Contains(SPELL_KEEPERS_CREDIT));
        CHECK(kSpellsIronaya.Size() == 50);
        for (std::uint32_t id : { std::uint32_t(NPC_GROUNDED_SHAFT), std::uint32_t(NPC_WILD_SPARK),
            std::uint32_t(NPC_KEEPERS_CONDUIT), std::uint32_t(NPC_RUNE_STALKER), std::uint32_t(NPC_REFORGING_SHARD),
            std::uint32_t(NPC_WIND_STALKER), std::uint32_t(NPC_BLASTING_CHARGE), std::uint32_t(NPC_FUSE_HEAD),
            std::uint32_t(NPC_STONESKIN_TOTEM), std::uint32_t(NPC_MAGMA_TOTEM), std::uint32_t(NPC_GRIMLOKS_BASILISK),
            std::uint32_t(NPC_TRIAL_CONTROLLER), std::uint32_t(NPC_LANE_STALKER), std::uint32_t(NPC_WALL_STALKER),
            std::uint32_t(NPC_EXPLORER) })
            CHECK(kCreaturesReservation.Contains(id));
        CHECK(!kCreaturesReservation.Contains(NPC_WAKING_EARTHEN_GEAR));    // the gear's 301200-301204
        CHECK(kGameObjectsReservation.Contains(GO_KEEPERS_CHEST) && kGameObjectsReservation.Contains(
            GO_KEEPERS_CHEST_HEROIC));
    }

    // Section 3.2 item 3: every managed door against the slots, and the same after a reload (RB-23).
    void TestDoors()
    {
        std::uint32_t const states[] = { S::NotStarted, S::InProgress, S::Fail, S::Done };
        for (std::uint32_t keepers : states)
            for (std::uint32_t archaedas : states)
            {
                DoorInputs in;
                in.keepersSlot = keepers;
                in.archaedasSlot = archaedas;
                CHECK(DoorShouldBeOpen(GO_ECHOMOK_DOOR, in) == std::optional<bool>(true));
                CHECK(DoorShouldBeOpen(GO_TEMPLE_DOOR_WEST, in) == std::optional<bool>(true));
                CHECK(*DoorShouldBeOpen(GO_TEMPLE_DOOR_EAST, in) == (keepers == S::Done));
                CHECK(*DoorShouldBeOpen(GO_TEMPLE_DOOR_LOWER, in) == (archaedas != S::InProgress));
                CHECK(*DoorShouldBeOpen(GO_ANCIENT_VAULT, in) == (archaedas == S::Done));
                CHECK(!DoorShouldBeOpen(GO_ALTAR_KEEPERS, in) && !DoorShouldBeOpen(GO_BAELOGS_CHEST, in));

                // reload: the saved slots give the same doors (an IN_PROGRESS fight loads as NOT_STARTED: open)
                UldSave s;
                s.states[BOSS_STONE_KEEPERS] = keepers;
                s.states[BOSS_ARCHAEDAS] = archaedas;
                UldSave const r = Reloaded(s);
                DoorInputs after;
                after.keepersSlot = r.states[BOSS_STONE_KEEPERS];
                after.archaedasSlot = r.states[BOSS_ARCHAEDAS];
                CHECK(*DoorShouldBeOpen(GO_TEMPLE_DOOR_EAST, after) == (keepers == S::Done));
                CHECK(*DoorShouldBeOpen(GO_TEMPLE_DOOR_LOWER, after));
                CHECK(*DoorShouldBeOpen(GO_ANCIENT_VAULT, after) == (archaedas == S::Done));
            }
        // the Keystone shut keeps its stock click (the staff, the gossip); no other door does
        CHECK(ShutDoorKeepsStockClick(GO_KEYSTONE) && !ShutDoorKeepsStockClick(GO_SEAL_OF_KHAZMUL));
        CHECK(!ShutDoorKeepsStockClick(GO_TEMPLE_DOOR_LOWER));
    }

    // Section 3.2 item 3, s7 #13 B, #14 A, FACTS-STOCK flag 2: the Seal and Ironaya follow the Keystone's timer live,
    // and a reload restores both.
    void TestIronayaRelease()
    {
        DoorInputs in;
        CHECK(!*DoorShouldBeOpen(GO_KEYSTONE, in) && !*DoorShouldBeOpen(GO_SEAL_OF_KHAZMUL, in));
        // the click: the Keystone used, the Seal still shut for 27 s (the watch never opens it early)
        in.ironayaDoors = S::Done;
        CHECK(*DoorShouldBeOpen(GO_KEYSTONE, in) && !*DoorShouldBeOpen(GO_SEAL_OF_KHAZMUL, in));
        CHECK(!SealLatchSeen(S::Done, false) && !IronayaShouldBeFree(false, S::NotStarted));
        // the timer opened it: the latch, then the rule keeps it open; she is freed
        CHECK(SealLatchSeen(S::Done, true));
        CHECK(!SealLatchSeen(S::NotStarted, true));     // a GM's open without the Keystone is shut again
        // a rule applied after the timer's open and before the watch learns the latch first: the Seal stays open
        {
            DoorInputs between;
            between.ironayaDoors = S::Done;
            between.sealOpen = SealLatchBeforeRule(false, between.ironayaDoors, true);
            CHECK(*DoorShouldBeOpen(GO_SEAL_OF_KHAZMUL, between));
            CHECK(SealLatchBeforeRule(true, S::Done, false) && !SealLatchBeforeRule(false, S::Done, false));
            CHECK(!SealLatchBeforeRule(false, S::NotStarted, true));
        }
        in.sealOpen = true;
        CHECK(*DoorShouldBeOpen(GO_SEAL_OF_KHAZMUL, in));
        CHECK(IronayaShouldBeFree(true, S::NotStarted) && IronayaShouldBeFree(true, S::InProgress));
        CHECK(!IronayaShouldBeFree(true, S::Done));
        // reload with the Keystone used (her timer cut short or not): latched at create, so she is attackable
        for (std::uint32_t ironaya : { S::NotStarted, S::InProgress, S::Done })
        {
            UldSave s;
            s.ironayaDoors = S::Done;
            s.states[BOSS_IRONAYA] = ironaya;
            UldSave const r = Reloaded(s);
            CHECK(r.ironayaDoors == S::Done && SealLatchAtCreate(r.ironayaDoors));
            CHECK(IronayaShouldBeFree(SealLatchAtCreate(r.ironayaDoors), r.states[BOSS_IRONAYA])
                == (ironaya != S::Done));
        }
        // a fresh run keeps her held; a dead Ironaya counts the Keystone as used
        UldSave fresh;
        CHECK(!SealLatchAtCreate(Reloaded(fresh).ironayaDoors));
        UldSave dead;
        dead.states[BOSS_IRONAYA] = S::Done;
        CHECK(Reloaded(dead).ironayaDoors == S::Done);
    }

    // Rule 41: the stock id 2 drives slot 7 and answers from it, so the altar's #8024 guard holds.
    void TestArchaedasStockData()
    {
        CHECK(ArchaedasSlotFromStockData(0) == std::optional<std::uint32_t>(S::NotStarted));
        CHECK(ArchaedasSlotFromStockData(1) == std::optional<std::uint32_t>(S::InProgress));
        CHECK(ArchaedasSlotFromStockData(3) == std::optional<std::uint32_t>(S::Done));
        CHECK(!ArchaedasSlotFromStockData(2) && !ArchaedasSlotFromStockData(4) && !ArchaedasSlotFromStockData(9));
        CHECK(ArchaedasStockData(S::InProgress) == 1 && ArchaedasStockData(S::Done) == 3);
        CHECK(ArchaedasStockData(S::Fail) == 0 && ArchaedasStockData(S::NotStarted) == 0);
        CHECK(kArchaedasIdleResetMs >= 10000);
    }

    // Section 3.2 item 4, s7 #17 A: the trial frame; a reload resets a running trial (RB-23).
    void TestTrial()
    {
        CHECK(TrialStateOf(S::NotStarted, false) == TRIAL_DORMANT);
        CHECK(TrialStateOf(S::NotStarted, true) == TRIAL_RUNNING);
        CHECK(TrialStateOf(S::Done, true) == TRIAL_DONE && TrialStateOf(S::Done, false) == TRIAL_DONE);
        CHECK(TrialSetAllowed(TRIAL_DORMANT, TRIAL_RUNNING));
        CHECK(TrialSetAllowed(TRIAL_RUNNING, TRIAL_DORMANT) && TrialSetAllowed(TRIAL_RUNNING, TRIAL_DONE));
        CHECK(!TrialSetAllowed(TRIAL_DORMANT, TRIAL_DONE));     // only a running trial ends
        CHECK(!TrialSetAllowed(TRIAL_DONE, TRIAL_DORMANT) && !TrialSetAllowed(TRIAL_DONE, TRIAL_RUNNING));
        CHECK(!TrialSetAllowed(TRIAL_RUNNING, TRIAL_RUNNING) && !TrialSetAllowed(TRIAL_DORMANT, 7));
        CHECK(KeeperRespawnDue(true, S::NotStarted) && KeeperRespawnDue(true, S::InProgress));
        CHECK(!KeeperRespawnDue(true, S::Done) && !KeeperRespawnDue(false, S::NotStarted));
        // the instance's backstop (D8's request): only a dormant trial with no Keeper alive
        CHECK(KeeperRingRestoreDue(TRIAL_DORMANT, 0, kKeeperCount, true));
        CHECK(!KeeperRingRestoreDue(TRIAL_DORMANT, 1, kKeeperCount, true));
        CHECK(!KeeperRingRestoreDue(TRIAL_RUNNING, 0, kKeeperCount, true));
        CHECK(!KeeperRingRestoreDue(TRIAL_DONE, 0, kKeeperCount, true));
        // R-2-FW m-1: Keepers the instance has not seen, or an unloaded hall, are never "none alive"
        for (std::uint32_t seen = 0; seen < kKeeperCount; ++seen)
            CHECK(!KeeperRingRestoreDue(TRIAL_DORMANT, 0, seen, true));
        CHECK(!KeeperRingRestoreDue(TRIAL_DORMANT, 0, kKeeperCount, false));
        CHECK(kKeeperRingRestoreMs > 5000);   // slower than the dormant Keeper's own 5 s call-back
        // nothing of a running trial is saved: after a reload it is dormant (the Keepers respawn, no controller)
        for (std::uint32_t keepers : { S::NotStarted, S::InProgress, S::Done })
        {
            UldSave s;
            s.states[BOSS_STONE_KEEPERS] = keepers;
            UldSave const r = Reloaded(s);
            CHECK(TrialStateOf(r.states[BOSS_STONE_KEEPERS], false) == (keepers == S::Done ? TRIAL_DONE
                : TRIAL_DORMANT));
        }
    }

    // s7 #29 A and section 3.2 item 5: the chest and the End NPC, each state x reload pair.
    void TestChestAndEndNpc()
    {
        CHECK(ChestPlaceDue(S::Done, KEEPERS_CHEST_PLACED, false, true));
        CHECK(!ChestPlaceDue(S::Done, KEEPERS_CHEST_PLACED, true, true));
        CHECK(!ChestPlaceDue(S::Done, KEEPERS_CHEST_PLACED, false, false));
        CHECK(!ChestPlaceDue(S::Done, KEEPERS_CHEST_LOOTED, false, true));
        CHECK(!ChestPlaceDue(S::NotStarted, KEEPERS_CHEST_NONE, false, true));
        CHECK(ChestEmptied(true, false, false) && ChestEmptied(true, true, false));
        CHECK(!ChestEmptied(false, false, false) && !ChestEmptied(true, true, true));
        CHECK(ChestEntry(false) == GO_KEEPERS_CHEST && ChestEntry(true) == GO_KEEPERS_CHEST_HEROIC);
        std::uint32_t const chests[] = { KEEPERS_CHEST_NONE, KEEPERS_CHEST_PLACED, KEEPERS_CHEST_LOOTED, 9 };
        for (std::uint32_t keepers : { S::NotStarted, S::Done })
            for (std::uint32_t chest : chests)
            {
                UldSave s;
                s.states[BOSS_STONE_KEEPERS] = keepers;
                s.keepersChest = chest;
                UldSave const r = Reloaded(s);
                if (keepers != S::Done)
                    CHECK(r.keepersChest == KEEPERS_CHEST_NONE);
                else
                    CHECK(r.keepersChest == (chest == KEEPERS_CHEST_LOOTED ? std::uint32_t(KEEPERS_CHEST_LOOTED)
                        : std::uint32_t(KEEPERS_CHEST_PLACED)));
            }
        // the End NPC: normal only, once Archaedas is DONE; a reload keeps the DONE, so it stands again
        CHECK(EndNpcStands(false, S::Done) && !EndNpcStands(true, S::Done) && !EndNpcStands(false, S::InProgress));
        UldSave s;
        s.states[BOSS_ARCHAEDAS] = S::Done;
        CHECK(EndNpcStands(false, Reloaded(s).states[BOSS_ARCHAEDAS]));
    }

    // Section 3.2 item 6, section 3.7, s7 #14 A, RB-24.
    void TestHardMode()
    {
        // the latch: heroic, her fight running, the flag not committed yet
        CHECK(ConduitLatchAllowed(true, S::InProgress, 0));
        CHECK(!ConduitLatchAllowed(false, S::InProgress, 0) && !ConduitLatchAllowed(true, S::NotStarted, 0));
        CHECK(!ConduitLatchAllowed(true, S::Done, 0) && !ConduitLatchAllowed(true, S::InProgress, 1));
        // the commit at her death (heroic only)
        CHECK(HardModeCommits(true, 1) && !HardModeCommits(true, 0) && !HardModeCommits(false, 1));
        // the verdict arms it; the loot bit lights at the verdict, never after the kill
        CHECK(HardModeArmed(true, 1, kVerdictArmed));
        CHECK(!HardModeArmed(true, 1, kVerdictPlain) && !HardModeArmed(true, 0, kVerdictArmed));
        CHECK(!HardModeArmed(false, 1, kVerdictArmed) && !HardModeArmed(true, 1, kVerdictNone));
        CHECK(HardModeLootLit(true, S::InProgress) && !HardModeLootLit(true, S::Done));
        CHECK(!HardModeLootLit(false, S::InProgress));
        CHECK(GmHardModeAllowed(true, S::NotStarted, 1) && !GmHardModeAllowed(false, S::NotStarted, 1));
        CHECK(GmHardModeAllowed(false, S::NotStarted, 0) && !GmHardModeAllowed(true, S::InProgress, 1));
        CHECK(!GmHardModeAllowed(true, S::Done, 0));
        // the flag holds through a wipe and a reload (s7 #14 A); slot 9 only with slot 7 DONE and the flag
        for (std::uint32_t flag : { 0u, 1u, 7u })
            for (std::uint32_t archaedas : { S::NotStarted, S::InProgress, S::Done })
                for (std::uint32_t kill : { S::NotStarted, S::Done })
                {
                    UldSave s;
                    s.hardMode = flag;
                    s.states[BOSS_ARCHAEDAS] = archaedas;
                    s.states[BOSS_MAKERS_LIGHTS] = kill;
                    UldSave const r = Reloaded(s);
                    CHECK(r.hardMode == (flag ? 1u : 0u));
                    bool const killKept = kill == S::Done && archaedas == S::Done && flag;
                    CHECK((r.states[BOSS_MAKERS_LIGHTS] == S::Done) == killKept);
                }
    }

    void TestSections()
    {
        CHECK(kSections.size() == 3);
        CHECK(SectionOfLfgDungeon(22) == 1 && SectionOfLfgDungeon(325) == 1);
        CHECK(SectionOfLfgDungeon(323) == 2 && SectionOfLfgDungeon(326) == 2);
        CHECK(SectionOfLfgDungeon(324) == 3 && SectionOfLfgDungeon(327) == 3);
        CHECK(SectionOfLfgDungeon(0) == 0 && SectionOfLfgDungeon(14) == 0);
        CHECK(SectionByNumber(1)->endSlot == BOSS_IRONAYA && SectionByNumber(2)->endSlot == BOSS_GRIMLOK);
        CHECK(SectionByNumber(3)->endSlot == BOSS_ARCHAEDAS && !SectionByNumber(4));
        for (FinderSection const& s : kSections)
            CHECK(kSlotSection[s.endSlot] == s.number);
    }

    void TestSave()
    {
        UldSave s;
        s.states = { { S::Done, S::Done, S::Done, S::NotStarted, S::Done, S::NotStarted, S::NotStarted,
            S::Done, S::Done, S::Done } };
        s.ironayaDoors = S::Done;
        s.hardMode = 1;
        s.section = 3;
        s.keepersChest = KEEPERS_CHEST_LOOTED;
        std::string const text = FormatUldSave(s);
        CHECK(text == "U L D 3 3 3 0 3 0 0 3 3 3 3 1 3 2");
        UldSave r;
        CHECK(ParseUldSave(text, r));
        CHECK(r.states == s.states && r.ironayaDoors == S::Done && r.hardMode == 1 && r.section == 3);
        CHECK(r.keepersChest == KEEPERS_CHEST_LOOTED);
        // a fight in progress loads as NOT_STARTED; a section out of range drops to 0
        UldSave f;
        f.states[BOSS_GRIMLOK] = S::InProgress;
        f.section = 9;
        UldSave const fr = Reloaded(f);
        CHECK(fr.states[BOSS_GRIMLOK] == S::NotStarted && fr.section == 0);
        // an older, shorter save of ours: the missing extras read 0
        UldSave shortSave;
        CHECK(ParseUldSave("U L D 3 0 0 0 0 0 0 0 0 0", shortSave));
        CHECK(shortSave.states[BOSS_REVELOSH] == S::Done && shortSave.hardMode == 0 && shortSave.section == 0);
        // the stock "U D a b c": the meanings kept, plus the completed-encounter mask
        UldSave stock;
        CHECK(ParseUldSave("U D 3 3 0", stock, 0b11));
        CHECK(stock.ironayaDoors == S::Done && stock.states[BOSS_STONE_KEEPERS] == S::Done);
        CHECK(stock.states[BOSS_ARCHAEDAS] == S::NotStarted && stock.states[BOSS_REVELOSH] == S::Done);
        CHECK(stock.states[BOSS_LOST_DWARVES] == S::Done && stock.states[BOSS_IRONAYA] == S::NotStarted);
        CHECK(stock.keepersChest == KEEPERS_CHEST_PLACED);      // the Keepers DONE: their chest is placed again
        UldSave stockArchaedas;
        CHECK(ParseUldSave("U D 0 0 3", stockArchaedas));
        CHECK(stockArchaedas.states[BOSS_ARCHAEDAS] == S::Done && stockArchaedas.ironayaDoors == S::NotStarted);
        UldSave junk;
        CHECK(!ParseUldSave("G N R 1 2 3", junk) && !ParseUldSave("U D 3", junk) && !ParseUldSave("", junk));
    }

    // Section 3.2 item 10, rule 39: the two floors of section 3, and every point in its own room.
    void TestFloorsAndRooms()
    {
        CHECK(SameFloor(-26.45f, -30.f) && SameFloor(-51.7f, -44.f) && !SameFloor(kKeepersFloorZ, kArchaedasFloorZ));
        CHECK(!SameFloor(kAltarKeepersSpot.z, kAltarArchaedasSpot.z));
        Arena const hall = KeepersHallArena();
        Arena const chamber = ArchaedasChamberArena();
        // the altars stand above each other: each in its own room only
        CHECK(In(hall, kAltarKeepersSpot) && !In(chamber, kAltarKeepersSpot));
        CHECK(In(chamber, kAltarArchaedasSpot) && !In(hall, kAltarArchaedasSpot));
        for (Point3 const& p : kKeeperSpots)
            CHECK(In(hall, p) && !In(chamber, p) && SameFloor(p.z, kKeepersFloorZ));
        for (Point3 const& p : kWarderPosts)
            CHECK(In(chamber, p) && !In(hall, p));
        CHECK(In(chamber, kArchaedasSpawn) && In(chamber, kEndNpcSpot) && In(hall, kKeepersChestSpot));
        CHECK(In(hall, kSection3Start) == false);       // the West Temple Door is 60 yd out (its own start)
        // the boss spawns in their rooms, and in no other boss's room
        std::array<std::pair<Point3, std::uint32_t>, 10> const spawns{ {
            { kReveloshSpawn, BOSS_REVELOSH }, { kBaelogSpawn, BOSS_LOST_DWARVES }, { kEricSpawn, BOSS_LOST_DWARVES },
            { kOlafSpawn, BOSS_LOST_DWARVES }, { kIronayaSpawn, BOSS_IRONAYA },
            { kSentinelSpawn, BOSS_OBSIDIAN_SENTINEL }, { kStoneKeeperSpawn, BOSS_ANCIENT_STONE_KEEPER },
            { kGalgannSpawn, BOSS_GALGANN }, { kGrimlokSpawn, BOSS_GRIMLOK }, { kArchaedasSpawn, BOSS_ARCHAEDAS },
        } };
        for (auto const& [p, slot] : spawns)
            for (std::uint32_t other = 0; other < kBossCount; ++other)
            {
                bool const same = other == slot || (slot == BOSS_ARCHAEDAS && other == BOSS_MAKERS_LIGHTS);
                CHECK(In(ArenaFor(other), p) == same);
            }
        CHECK(In(GrimlokArena(), kGrimloksBasiliskSpawn));
        // Ironaya's chamber holds her pillars, its middle and the Seal; the Keystone hall is outside it (s7 #13 B)
        for (Point3 const& p : kIronayaPillars)
            CHECK(In(IronayaArena(), p));
        CHECK(In(IronayaArena(), kIronayaChamberMiddle) && In(IronayaArena(), kSealSpot));
        CHECK(!In(IronayaArena(), kKeystoneHallSpot) && !In(IronayaArena(), kKeystoneSpot));
        // the Keystone hall's north end (NAVMESH 3a: the hall runs to y 296.8) stays out of her leash and bot bounds
        CHECK(!In(IronayaArena(), Point3{ -234.6f, 280.f, -47.6f, 0.f }));
        CHECK(!In(IronayaArena(), Point3{ -234.6f, 290.f, -47.6f, 0.f }));
        // the Finder starts stand outside every boss room; the section 2 landing is behind the Echomok Door
        for (FinderSection const& s : kSections)
            for (std::uint32_t slot = 0; slot < kBossCount; ++slot)
                CHECK(!In(ArenaFor(slot), s.start));
        CHECK(std::hypot(kSection2Start.x - kEchomokDoorSpot.x, kSection2Start.y - kEchomokDoorSpot.y) < 35.f);
        // the checkpoints: the starts are the Finder starts; the descent row stands past the east door
        CHECK(kCheckpointSection2.x == kSection2Start.x && kCheckpointSection3.y == kSection3Start.y);
        CHECK(std::hypot(kCheckpointDescent.x - kAltarKeepersSpot.x, kCheckpointDescent.y - kAltarKeepersSpot.y)
            > kKeepersHallRadius + kCheckpointDescentReachYd);
        CHECK(!In(hall, kCheckpointDescent));
        CHECK(In(GalgannArena(), kCheckpointGalgann) && !In(IronayaArena(), kCheckpointIronaya));
    }

    void TestHealth()
    {
        CHECK(EngineHealth(kBaseHealthCaster39, HealthModifier::kRevelosh) == Health::kRevelosh.normal);
        CHECK(EngineHealth(kBaseHealthWarrior39, HealthModifier::kLostDwarves) == Health::kLostDwarvesPool.normal);
        CHECK(EngineHealth(kBaseHealthWarrior39, HealthModifier::kIronaya) == Health::kIronaya.normal);
        CHECK(EngineHealth(kBaseHealthWarrior40, HealthModifier::kObsidianSentinel)
            == Health::kObsidianSentinel.normal);
        CHECK(EngineHealth(kBaseHealthWarrior40, HealthModifier::kAncientStoneKeeper)
            == Health::kAncientStoneKeeper.normal);
        CHECK(EngineHealth(kBaseHealthCaster40, HealthModifier::kGalgann) == Health::kGalgann.normal);
        CHECK(EngineHealth(kBaseHealthCaster40, HealthModifier::kGrimlok) == Health::kGrimlok.normal);
        CHECK(EngineHealth(kBaseHealthWarrior37, HealthModifier::kGrimloksBasilisk)
            == Health::kGrimloksBasilisk.normal);
        CHECK(EngineHealth(kBaseHealthWarrior40, HealthModifier::kStoneKeeper) == Health::kStoneKeeper.normal);
        CHECK(EngineHealth(kBaseHealthWarrior40, HealthModifier::kArchaedas) == Health::kArchaedas.normal);
        // s7 #1 A: normal within 0.05% of the spec x1.5 (the HealthModifier rounding), heroic the spec x4/3 rounded
        auto near = [](std::uint32_t built, std::uint32_t spec) {
            return std::abs(double(built) - double(spec) * 1.5) <= double(spec) * 1.5 * 0.0005;
        };
        CHECK(near(Health::kRevelosh.normal, 70000) && near(Health::kIronaya.normal, 55000));
        CHECK(near(Health::kGrimlok.normal, 75000) && near(Health::kArchaedas.normal, 90000));
        CHECK(near(Health::kStoneKeeper.normal, 20000) && near(Health::kGrimloksBasilisk.normal, 30000));
        CHECK(Health::kIronaya.heroic == 400000 && Health::kArchaedas.heroic == 550000);
        CHECK(Health::kMakersLights == 1066667 && Health::kMakersLights > Health::kArchaedas.heroic);
        CHECK(Health::kShieldOfTheMakers.normal == 10500 && Health::kShieldOfTheMakers.heroic == 46667);
        CHECK(Health::kKeepersConduit == 20000);
        CHECK(kReferenceNormal39.nonTank == 2230 && kReferenceNormal40.tank == 2307);
        CHECK(kReferenceHeroic.nonTank == 4120);
        CHECK(kWarningFloorMs == 1500);
    }

    // Section 3.5 rule 29 (LESSONS L1): every `struct boss_` of a boss file calls UldamanRework::NoAssist(me) in its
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
                std::size_t const call = body.find("UldamanRework::NoAssist(me);", update);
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

    // The instance: registered under the stock name (section 7 #2 A), the save header, the slots, the verdict gate
    // (RB-24), slot 9 inside slot 7's DONE, the commit inside slot 2's DONE, the explicit saves (RB-2), the doors never
    // reset through ResetDoorOrButton (LESSONS A.2 #13), the summons' template guards (GN R-1-FW m1).
    void TestInstanceSource()
    {
        std::string const text = ReadFile(SourceDir() / "instance_uldaman_rework.cpp");
        CHECK(!text.empty());
        CHECK(Count(text, "InstanceMapScript(kInstanceScriptName, MAP_ULDAMAN)") == 1);
        CHECK(Count(text, "SetHeaders(kSaveHeader);") == 1);
        CHECK(Count(text, "SetBossNumber(kBossCount);") == 1);
        CHECK(Count(text, "ResetDoorOrButton") == 1);       // the comment that forbids it, nothing else
        CHECK(Count(text, "ForceBossState(BOSS_MAKERS_LIGHTS, DONE);") == 1);
        CHECK(Count(text, "HardModeArmed(Heroic(), _hardMode, _verdict)") >= 2);
        CHECK(Count(text, "HardModeCommits(Heroic(), _conduitLatch)") == 1);
        CHECK(Count(text, "SaveToDB();") >= 8);
        CHECK(Count(text, "void JustDied") == 0);
        CHECK(Count(text, "sObjectMgr->GetCreatureTemplate(NPC_EXPLORER)") == 1);
        CHECK(Count(text, "sObjectMgr->GetCreatureTemplate(NPC_TRIAL_CONTROLLER)") == 1);
        CHECK(Count(text, "sObjectMgr->GetGameObjectTemplate(entry)") == 1);
        CHECK(Count(text, "DungeonKit::CreditEncounterBySpell(instance, SPELL_KEEPERS_CREDIT") == 1);
        CHECK(Count(text, "ArchaedasSlotFromStockData(data)") == 1);
        CHECK(Count(text, "ArchaedasStockData(Slot(BOSS_ARCHAEDAS))") == 1);
        CHECK(Count(text, "creature->Respawn();") == 1);
        // the stock name is not registered twice, and the stock instance file is not mirrored
        CHECK(Count(text, "AddSC_instance_uldaman()") == 0);
    }
}

int main()
{
    TestSlotsAndIds();
    TestSlices();
    TestDoors();
    TestIronayaRelease();
    TestArchaedasStockData();
    TestTrial();
    TestChestAndEndNpc();
    TestHardMode();
    TestSections();
    TestSave();
    TestFloorsAndRooms();
    TestHealth();
    TestNoAssistInEveryBossFile();
    TestInstanceSource();
    return Report("uldaman_test");
}
