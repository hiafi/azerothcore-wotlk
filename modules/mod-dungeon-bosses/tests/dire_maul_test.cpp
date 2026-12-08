// Host tests for DireMaulRework.h (WP-S0, the Dire Maul skeleton): slots, data ids and the id slices; the sections
// by position against every spawn, start, pod, throne and chest spot; the stock words and their floors; the West gate;
// the favors and yields in random orders with a save round trip after each; the hard mode arm checks, pull snapshot
// and loot bit; the pod pick (spacing, determinism over many seeds, the saved pick's checks); the chests; the "DMR"
// save with the stock "D M L" reader; wings apart (every reader stays in its wing); the rooms against the spawns;
// every listed boss file's NoAssist call (section 3.5 rule 29) and the instance's source.
#include "../src/DireMaul/DireMaulRework.h"
#include "check.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <random>
#include <set>
#include <sstream>
#include <string>

using namespace DireMaulRework;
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
        return std::filesystem::path(__FILE__).parent_path().parent_path() / "src" / "DireMaul";
    }

    std::size_t Count(std::string const& text, std::string const& what)
    {
        std::size_t n = 0;
        for (std::size_t at = text.find(what); at != std::string::npos; at = text.find(what, at + what.size()))
            ++n;
        return n;
    }

    DmSave Reloaded(DmSave const& s, bool heroic)
    {
        DmSave out;
        CHECK(ParseDmSave(FormatDmSave(s), out, heroic));
        return out;
    }

    // A yield chest's index (C++20 deprecates arithmetic across two enumerations).
    constexpr std::uint32_t YieldChest(std::uint32_t favor)
    {
        return std::uint32_t(CHEST_YIELD_FIRST) + favor;
    }

    bool SameSave(DmSave const& a, DmSave const& b)
    {
        return a.states == b.states && a.eastWord == b.eastWord && a.westWord == b.westWord
            && a.northWord == b.northWord && a.section == b.section && a.favorMask == b.favorMask
            && a.yieldedMask == b.yieldedMask && a.hardMode == b.hardMode && a.pods == b.pods
            && a.podUsed == b.podUsed && a.chestsPlaced == b.chestsPlaced && a.chestsLooted == b.chestsLooted;
    }

    void TestSlotsAndIds()
    {
        CHECK(kBossCount == 18 && kEncounterBossCount == 15 && kDataIsalien >= kBossCount);
        CHECK(kMapDireMaul == 429);
        CHECK(std::string(kInstanceScriptName) == "instance_dire_maul");
        std::set<std::uint32_t> encounters(kEncounterNormal.begin(), kEncounterNormal.end());
        CHECK(encounters.size() == kEncounterBossCount && !encounters.count(kChoRushEncounter));
        std::set<std::uint32_t> bits(kSlotDbcBit.begin(), kSlotDbcBit.end());
        CHECK(bits.size() == kEncounterBossCount && !bits.count(kChoRushDbcBit));
        for (std::uint32_t bit : bits)
            CHECK(bit < 16);
        for (std::uint32_t slot = 0; slot < kEncounterBossCount; ++slot)
        {
            CHECK(SlotOfBossEntry(kSlotBossEntry[slot]) == slot);
            CHECK(SectionOfEntry(kSlotBossEntry[slot]) == kSlotSection[slot]);
        }
        // the hard mode kill slots are never a creature's own; each answers its end boss's entry
        for (FinderSection const& s : kSections)
        {
            CHECK(kSlotBossEntry[s.killSlot] == kSlotBossEntry[s.endSlot]);
            CHECK(SectionOf(s.killSlot) == s.number && SectionOf(s.endSlot) == s.number);
            CHECK(EndSlotOf(s.number) == s.endSlot && KillSlotOf(s.number) == s.killSlot);
        }
        CHECK(SectionOf(kBossCount) == SECTION_NONE && EndSlotOf(0) == kBossCount && KillSlotOf(4) == kBossCount);
        CHECK(SectionOfEntry(NPC_PIMGIB) == SECTION_EAST && SectionOfEntry(NPC_FERRA) == SECTION_WEST);
        CHECK(SectionOfEntry(NPC_CHORUSH) == SECTION_NORTH && SectionOfEntry(12345) == SECTION_NONE);
        CHECK(!SlotOfBossEntry(NPC_CHORUSH) && !SlotOfBossEntry(NPC_PIMGIB));
        // the stock data ids keep their numbers
        CHECK(DATA_EAST_WING == 0 && DATA_WEST_WING == 1 && DATA_PYLONS == 2 && DATA_NORTH_WING == 3
            && DATA_NORTH_BOSSES == 4);
        CHECK(PullArmedData(SECTION_EAST) == DATA_HARD_MODE_PULL_EAST && PullArmedData(0) == 0);
        CHECK(HardModeFlagData(SECTION_NORTH) == DATA_HARD_MODE_NORTH && HardModeFlagData(4) == 0);
        // the boss files: fifteen, distinct
        std::set<std::string> files(kBossFiles.begin(), kBossFiles.end());
        CHECK(files.size() == kBossFiles.size());
        for (std::string const& f : files)
            CHECK(f.rfind("boss_", 0) == 0 && f.size() > 11 && f.substr(f.size() - 11) == "_rework.cpp");
    }

    void TestSlices()
    {
        CHECK(kSpellSlices.front().first == kSpellsReservation.first);
        CHECK(kSpellSlices.back().last == kSpellsReservation.last);
        for (std::size_t i = 0; i < kSpellSlices.size(); ++i)
        {
            CHECK(kSpellSlices[i].first <= kSpellSlices[i].last);
            if (i)
                CHECK(kSpellSlices[i].first == kSpellSlices[i - 1].last + 1);
        }
        for (std::uint32_t id : { kSpellWeakenedCopy, SPELL_MOLDARS_MOXIE, SPELL_KREEGS_ROUND, SPELL_FENGUS_FEROCITY,
            SPELL_SLIPKIKS_SAVVY, SPELL_KROMCRUSHS_ORDERS, SPELL_FEL_RIPE_GLOW, SPELL_FEL_RIPE_BURST })
            CHECK(kSpellsShared.Contains(id));
        CHECK(kSpellsShared.first == 217160 && kSpellsShared.last == 217219);
        CHECK(kCreaturesReservation.Contains(kCreaturesShared.first)
            && kCreaturesReservation.Contains(kCreaturesShared.last));
        CHECK(kCreaturesShared.Contains(NPC_FEL_RIPE_GLOW));
        for (std::uint32_t go : { GO_YIELD_CHEST_MOLDAR, GO_YIELD_CHEST_KROMCRUSH, GO_HARD_MODE_CHEST_EAST,
            GO_HARD_MODE_CHEST_NORTH, GO_FEL_RIPE_POD, GO_FEL_RIPE_POD_USED, GO_ARCANE_LIMITER, GO_SLIPKIK_TRAP_FIRST })
            CHECK(kGameObjectsReservation.Contains(go));
        std::set<std::uint32_t> gos(kChestEntries.begin(), kChestEntries.end());
        gos.insert({ GO_FEL_RIPE_POD, GO_FEL_RIPE_POD_USED, GO_ARCANE_LIMITER });
        CHECK(gos.size() == kChestCount + 3);
        CHECK(kPodGossipMenu == 5300031 && kLimiterGossipMenu == 5300032 && kKromcrushGossipMenu == 5300033);
        std::set<std::uint32_t> texts{ kTextPodRipe, kTextPodNormal, kTextPodSet, kTextPodClosed, kTextLimiterReady,
            kTextLimiterNormal, kTextLimiterPrince, kTextLimiterSet, kTextLimiterClosed, kTextKromcrushReady,
            kTextKromcrushMissing, kTextKromcrushSet };
        CHECK(texts.size() == 12 && *texts.begin() == 900100 && *texts.rbegin() == 900111);
    }

    void TestSectionsByPosition()
    {
        for (std::uint32_t slot = 0; slot < kEncounterBossCount; ++slot)
            CHECK(SectionAt(kBossSpawnPoints[slot].x, kBossSpawnPoints[slot].y) == kSlotSection[slot]);
        CHECK(SectionAt(kChoRushSpawn.x, kChoRushSpawn.y) == SECTION_NORTH);
        for (FinderSection const& s : kSections)
            CHECK(SectionAt(s.start.x, s.start.y) == s.number);
        for (PodSpot const& p : kPodSpots)
            CHECK(SectionAt(p.x, p.y) == SECTION_EAST);
        for (Point3 const& t : kThroneSpots)
            CHECK(SectionAt(t.x, t.y) == SECTION_NORTH);
        CHECK(SectionAt(kLimiterSpot.x, kLimiterSpot.y) == SECTION_WEST);
        for (std::uint32_t c = 0; c < kChestCount; ++c)
        {
            Point3 const p = ChestReloadSpot(c);
            CHECK(SectionAt(p.x, p.y) == kChestSection[c]);
        }
        CHECK(SectionOfLfgDungeon(34) == SECTION_EAST && SectionOfLfgDungeon(329) == SECTION_EAST);
        CHECK(SectionOfLfgDungeon(36) == SECTION_WEST && SectionOfLfgDungeon(330) == SECTION_WEST);
        CHECK(SectionOfLfgDungeon(38) == SECTION_NORTH && SectionOfLfgDungeon(331) == SECTION_NORTH);
        CHECK(SectionOfLfgDungeon(0) == 0 && SectionOfLfgDungeon(37) == 0);
        // the hard mode chest spots stand in their end boss's room
        CHECK(kRooms[BOSS_ALZZIN].Contains(kHardModeChestEastSpot.x, kHardModeChestEastSpot.y,
            kHardModeChestEastSpot.z));
        CHECK(kRooms[BOSS_IMMOLTHAR].Contains(kHardModeChestWestSpot.x, kHardModeChestWestSpot.y,
            kHardModeChestWestSpot.z));
        CHECK(kRooms[BOSS_GORDOK].Contains(kHardModeChestNorthSpot.x, kHardModeChestNorthSpot.y,
            kHardModeChestNorthSpot.z));
        CHECK(kRooms[BOSS_GORDOK].Contains(kTributeChestSpot.x, kTributeChestSpot.y, kTributeChestSpot.z));
        CHECK(kRooms[BOSS_PRINCE].Contains(kLimiterSpot.x, kLimiterSpot.y, kLimiterSpot.z));
    }

    void TestRooms()
    {
        for (std::uint32_t slot = 0; slot < kEncounterBossCount; ++slot)
        {
            Point3 const& p = kBossSpawnPoints[slot];
            CHECK(kRooms[slot].Contains(p.x, p.y, p.z));
            CHECK(ArenaFor(slot).Contains(p.XY(), p.z));
        }
        for (FinderSection const& s : kSections)
        {
            Point3 const& p = kBossSpawnPoints[s.endSlot];
            CHECK(ArenaFor(s.killSlot).Contains(p.XY(), p.z));
        }
        CHECK(ArenaFor(kBossCount).regions.empty());
    }

    void TestWords()
    {
        CHECK(RaiseWord(0, 1, kEastAlzzinDead) == 1 && RaiseWord(3, 2, kEastAlzzinDead) == 3);
        CHECK(RaiseWord(2, 9, kEastAlzzinDead) == 2);
        CHECK(RaiseWord(2, 1, kWestImmoltharDead) == 2);    // Immol'thar's stock death row never lowers it
        CHECK(EastWordFloor(0, S::NotStarted, S::NotStarted) == 0);
        CHECK(EastWordFloor(0, S::Done, S::NotStarted) == kEastZevrimDead);
        CHECK(EastWordFloor(3, S::Done, S::NotStarted) == 3);
        CHECK(EastWordFloor(0, S::NotStarted, S::Done) == kEastAlzzinDead);
        CHECK(WestWordFloor(0, S::Done, S::NotStarted) == kWestPrinceDead);
        CHECK(WestWordFloor(0, S::Done, S::Done) == kWestImmoltharDead);
        CHECK(WestWordFloor(2, S::NotStarted, S::NotStarted) == 0);
        CHECK(WestWordFloor(1, S::NotStarted, S::NotStarted) == 1);
        CHECK(NorthWordFloor(2, S::NotStarted) == 2 && NorthWordFloor(3, S::NotStarted) == 2);
        CHECK(NorthWordFloor(0, S::Done) == kNorthKingDead);
    }

    void TestWestGate()
    {
        for (std::uint32_t state = 0; state < S::ToBeDecided; ++state)
        {
            CHECK(WestGateOpen(state) == (state == S::Done));
            CHECK(ImmoltharHeld(state) == (state != S::Done));
            // the Prince's Chest unlocks at his DONE, whatever the West word (a reload after Immol'thar reads 3)
            CHECK(PrincesChestOpen(state) == (state == S::Done));
            // Knot's quests wait for Slip'kik's DONE (a yield or a kill)
            CHECK(KnotQuestsOpen(state) == (state == S::Done));
        }
        CHECK(WestWordFloor(0, S::Done, S::Done) == kWestImmoltharDead && PrincesChestOpen(S::Done));
        CHECK(SectionOfEntry(NPC_KNOT) == SECTION_NORTH && kSlotSection[BOSS_SLIPKIK] == SECTION_NORTH);
        // the Limiter waits for the Prince
        ArmInputs in;
        in.heroic = true;
        CHECK(HardModeArmCheck(SECTION_WEST, in) == ARM_PRINCE_ALIVE);
        in.princeSlot = S::Done;
        CHECK(HardModeArmCheck(SECTION_WEST, in) == ARM_OK);
    }

    // A North run: yields and kills in random order, a save round trip after each step.
    void TestFavorsRandomOrder()
    {
        std::mt19937 rng(20261207u);
        for (int run = 0; run < 200; ++run)
        {
            DmSave s;
            std::array<std::uint32_t, kFavorCount> order{ { 0, 1, 2, 3, 4 } };
            std::shuffle(order.begin(), order.end(), rng);
            std::uint32_t yields = 0;
            for (std::uint32_t favor : order)
            {
                std::uint32_t const slot = SlotOfFavor(favor);
                CHECK(FavorOfSlot(slot) == favor && IsHenchmanSlot(slot));
                CHECK(YieldCheck(slot, s.states[slot], true) == YIELD_OK);
                CHECK(YieldCheck(slot, s.states[slot], false) == YIELD_NO_BODY);
                if (rng() % 3)
                {
                    s.favorMask |= FavorBit(favor);
                    s.yieldedMask |= FavorBit(favor);
                    s.chestsPlaced |= ChestBit(YieldChest(favor));
                    ++yields;
                }
                s.states[slot] = S::Done;     // a yield or a kill
                CHECK(YieldCheck(slot, s.states[slot], true) == YIELD_ALREADY_DONE);
                DmSave const r = Reloaded(s, run % 2 == 0);
                CHECK(SameSave(s, r));
                bool const yielded = (s.yieldedMask & FavorBit(favor)) != 0;
                CHECK(HenchmanYielded(r.states[slot], r.yieldedMask, favor) == yielded);
            }
            CHECK(FavorCount(s.favorMask) == yields);
            for (std::uint32_t f = 0; f < kFavorCount; ++f)
            {
                bool const held = (s.favorMask & FavorBit(f)) != 0;
                CHECK(FavorBuffDue(s.favorMask, f, S::NotStarted, SECTION_NORTH) == held);
                CHECK(FavorBuffDue(s.favorMask, f, S::Fail, SECTION_NORTH) == held);
                CHECK(!FavorBuffDue(s.favorMask, f, S::Done, SECTION_NORTH));
                CHECK(FavorBuffDue(s.favorMask, f, S::InProgress, SECTION_NORTH) == held);
                // R11 A: North only; a player outside North never gets it and loses it
                for (std::uint32_t section : { std::uint32_t(SECTION_NONE), std::uint32_t(SECTION_EAST),
                    std::uint32_t(SECTION_WEST) })
                {
                    CHECK(!FavorBuffDue(s.favorMask, f, S::NotStarted, section));
                    CHECK(FavorBuffOff(s.favorMask, f, section));
                }
                CHECK(FavorBuffOff(s.favorMask, f, SECTION_NORTH) == !held);
                CHECK(!FavorBuffOff(s.favorMask | FavorBit(f), f, SECTION_NORTH));   // the King's death never takes it
            }
            ArmInputs in;
            in.heroic = true;
            in.favorMask = s.favorMask;
            CHECK((HardModeArmCheck(SECTION_NORTH, in) == ARM_OK) == (yields == kFavorCount));
        }
        CHECK(YieldCheck(BOSS_GORDOK, S::NotStarted, true) == YIELD_NOT_HENCHMAN);
        CHECK(YieldCheck(BOSS_PRINCE, S::NotStarted, true) == YIELD_NOT_HENCHMAN);
        CHECK(!FavorOfSlot(BOSS_GORDOK) && FavorBit(5) == 0 && FavorCount(kFavorMaskAll) == kFavorCount);
        // a yielded bit without its slot DONE does not survive a load
        DmSave bad;
        bad.yieldedMask = FavorBit(FAVOR_KREEG);
        bad.favorMask = FavorBit(FAVOR_KREEG);
        DmSave const r = Reloaded(bad, true);
        CHECK(r.yieldedMask == 0 && r.favorMask == FavorBit(FAVOR_KREEG));
        CHECK(kFavorBuffs[FAVOR_MOLDAR] == SPELL_MOLDARS_MOXIE);
        CHECK(kFavorBuffs[FAVOR_KROMCRUSH] == SPELL_KROMCRUSHS_ORDERS);
        CHECK(kYieldChests[FAVOR_SLIPKIK] == kChestEntries[YieldChest(FAVOR_SLIPKIK)]);
        // On heroic a yield chest is placed as its heroic twin (L: 301520-301524, the Heroic tier list); the hard mode
        // chests and the tribute keep their one entry.
        CHECK(GO_YIELD_CHEST_HEROIC_FIRST == 301520);
        for (std::uint32_t c = 0; c < kChestCount; ++c)
        {
            CHECK(ChestEntry(c, false) == kChestEntries[c]);
            CHECK(ChestEntry(c, true) == (c < CHEST_HARD_MODE_EAST ? 301520 + c : kChestEntries[c]));
            CHECK(kGameObjectsReservation.Contains(ChestEntry(c, true)) || c == CHEST_TRIBUTE);
        }
        CHECK(ChestEntry(kChestCount, true) == 0);
    }

    void TestArmChecks()
    {
        for (std::uint32_t section = SECTION_EAST; section <= SECTION_NORTH; ++section)
        {
            ArmInputs in;
            in.heroic = true;
            in.princeSlot = S::Done;
            in.favorMask = kFavorMaskAll;
            CHECK(HardModeArmCheck(section, in) == ARM_OK);
            ArmInputs b = in;
            b.bot = true;
            CHECK(HardModeArmCheck(section, b) == ARM_BOT);
            ArmInputs n = in;
            n.heroic = false;
            CHECK(HardModeArmCheck(section, n) == ARM_NOT_HEROIC);
            ArmInputs f = in;
            f.flag = 1;
            CHECK(HardModeArmCheck(section, f) == ARM_ALREADY_SET);
            ArmInputs d = in;
            d.endSlot = S::Done;
            CHECK(HardModeArmCheck(section, d) == ARM_BOSS_DONE);
            ArmInputs p = in;
            p.endSlot = S::InProgress;
            CHECK(HardModeArmCheck(section, p) == ARM_BOSS_FIGHTING);
            ArmInputs c = in;
            c.inCombat = true;
            CHECK(HardModeArmCheck(section, c) == ARM_IN_COMBAT);
            // a wipe (FAIL) does not stand the flag down and does not block the arm
            ArmInputs w = in;
            w.endSlot = S::Fail;
            CHECK(HardModeArmCheck(section, w) == ARM_OK);
            // wings apart: the other sections' inputs are ignored
            ArmInputs o = in;
            if (section != SECTION_WEST)
                o.princeSlot = S::NotStarted;
            if (section != SECTION_NORTH)
                o.favorMask = 0;
            CHECK(HardModeArmCheck(section, o) == ARM_OK);
        }
        ArmInputs four;
        four.heroic = true;
        four.favorMask = kFavorMaskAll & ~FavorBit(FAVOR_FENGUS);
        CHECK(HardModeArmCheck(SECTION_NORTH, four) == ARM_FAVORS_MISSING);
        CHECK(kArmVerdictNames.size() == ARM_IN_COMBAT + 1);
        // the pull snapshot and the loot bit
        CHECK(PullArmed(true, 1) && !PullArmed(false, 1) && !PullArmed(true, 0));
        CHECK(HardModeLootLit(true, S::InProgress) && !HardModeLootLit(true, S::Done) && !HardModeLootLit(false, 0));
        CHECK(GmHardModeAllowed(true, S::NotStarted, 1) && !GmHardModeAllowed(false, S::NotStarted, 1));
        CHECK(GmHardModeAllowed(false, S::NotStarted, 0) && !GmHardModeAllowed(true, S::InProgress, 0));
        CHECK(!GmHardModeAllowed(true, S::Done, 1));
    }

    void TestPods()
    {
        std::set<std::uint32_t> guids;
        for (PodSpot const& p : kPodSpots)
        {
            CHECK(guids.insert(p.guid).second);
            if (p.guid2)
                CHECK(guids.insert(p.guid2).second);
        }
        CHECK(guids.size() == 55);
        CHECK(!guids.count(73453) && !guids.count(73454));
        // the pick: always five, pairwise at least 60 yd apart, the same for the same seed
        std::uint32_t failures = 0;
        std::set<std::uint32_t> used;
        for (std::uint32_t seed = 1; seed <= 3000; ++seed)
        {
            std::mt19937 a(seed);
            std::mt19937 b(seed);
            auto randA = [&a](std::uint32_t n) { return std::uint32_t(a() % n); };
            auto randB = [&b](std::uint32_t n) { return std::uint32_t(b() % n); };
            std::optional<PodPick> const pa = PickPods(randA);
            std::optional<PodPick> const pb = PickPods(randB);
            if (!pa || !pb)
            {
                ++failures;
                continue;
            }
            CHECK(*pa == *pb);
            CHECK(PodPickValid(*pa));
            for (std::uint32_t i : *pa)
                used.insert(i);
        }
        CHECK(failures == 0);
        CHECK(used.size() > kPodSpots.size() / 2);     // the pick spreads over the wing
        // the saved pick's checks
        PodPick const none{ { kPodNone, kPodNone, kPodNone, kPodNone, kPodNone } };
        CHECK(!PodPickValid(none));
        std::mt19937 g(7);
        PodPick good = *PickPods([&g](std::uint32_t n) { return std::uint32_t(g() % n); });
        PodPick dup = good;
        dup[1] = dup[0];
        CHECK(!PodPickValid(dup));
        PodPick range = good;
        range[4] = std::uint32_t(kPodSpots.size());
        CHECK(!PodPickValid(range));
        // two spots closer than 60 yd
        bool foundClose = false;
        for (std::uint32_t i = 0; i < kPodSpots.size() && !foundClose; ++i)
            for (std::uint32_t j = 0; j < i && !foundClose; ++j)
                if (PodDistance(i, j) < kPodSpacingYd)
                {
                    PodPick close = good;
                    close[0] = i;
                    close[1] = j;
                    CHECK(!PodPickValid(close));
                    foundClose = true;
                }
        CHECK(foundClose);
        // a stock row (and its second row) maps to its ripe pod
        for (std::uint32_t i = 0; i < kPodCount; ++i)
            CHECK(PickedPodOfGuid(good, kPodSpots[good[i]].guid) == i);
        for (std::uint32_t s = 0; s < kPodSpots.size(); ++s)
            if (kPodSpots[s].guid2)
            {
                PodPick withTwo = good;
                bool clash = false;
                for (std::uint32_t i = 1; i < kPodCount; ++i)
                    clash = clash || PodDistance(s, good[i]) < kPodSpacingYd;
                withTwo[0] = s;
                if (!clash)
                    CHECK(PickedPodOfGuid(withTwo, kPodSpots[s].guid2) == 0u);
            }
        CHECK(!PickedPodOfGuid(good, 0) && !PickedPodOfGuid(good, 999999));
        CHECK(RipePodsStand(true, S::NotStarted) && RipePodsStand(true, S::Fail) && !RipePodsStand(true, S::Done));
        CHECK(!RipePodsStand(false, S::NotStarted));
        // a pick saves and loads unchanged; a broken one loads as is (the instance picks again and logs)
        DmSave s;
        s.pods = good;
        s.podUsed = 3;
        CHECK(Reloaded(s, true).pods == good && Reloaded(s, true).podUsed == 3);
        s.podUsed = 9;
        CHECK(Reloaded(s, true).podUsed == 0);
    }

    void TestChests()
    {
        ChestInputs in;
        for (std::uint32_t c = 0; c < kChestCount; ++c)
            CHECK(!ChestEarned(c, in));
        in.yieldedMask = FavorBit(FAVOR_FENGUS);
        CHECK(ChestEarned(YieldChest(FAVOR_FENGUS), in) && !ChestEarned(YieldChest(FAVOR_KREEG), in));
        in.killSlots[SECTION_WEST - 1] = S::Done;
        CHECK(ChestEarned(CHEST_HARD_MODE_WEST, in) && !ChestEarned(CHEST_HARD_MODE_EAST, in));
        CHECK(!ChestEarned(CHEST_TRIBUTE, in));
        in.killSlots[SECTION_NORTH - 1] = S::Done;
        CHECK(ChestEarned(CHEST_TRIBUTE, in) && ChestEarned(CHEST_HARD_MODE_NORTH, in));
        CHECK(HardModeChestOf(SECTION_EAST) == CHEST_HARD_MODE_EAST);
        CHECK(HardModeChestOf(SECTION_NORTH) == CHEST_HARD_MODE_NORTH);
        CHECK(ChestPlaceDue(true, false, false, true));
        CHECK(!ChestPlaceDue(false, false, false, true) && !ChestPlaceDue(true, true, false, true));
        CHECK(!ChestPlaceDue(true, false, true, true) && !ChestPlaceDue(true, false, false, false));
        CHECK(ChestEmptied(true, false, false) && ChestEmptied(true, true, false));
        CHECK(!ChestEmptied(true, true, true) && !ChestEmptied(false, false, false));
        CHECK(ChestBit(kChestCount) == 0 && kChestMaskAll == 0x1FF);
        // placed only once earned, looted only once placed (a save)
        DmSave s;
        s.chestsPlaced = kChestMaskAll;
        s.chestsLooted = kChestMaskAll;
        DmSave r = Reloaded(s, true);
        CHECK(r.chestsPlaced == 0 && r.chestsLooted == 0);
        s.states[BOSS_KREEG] = S::Done;
        s.yieldedMask = FavorBit(FAVOR_KREEG);
        s.chestsPlaced = ChestBit(YieldChest(FAVOR_KREEG)) | ChestBit(CHEST_TRIBUTE);
        s.chestsLooted = ChestBit(YieldChest(FAVOR_KREEG)) | ChestBit(CHEST_HARD_MODE_EAST);
        r = Reloaded(s, true);
        CHECK(r.chestsPlaced == ChestBit(YieldChest(FAVOR_KREEG)));
        CHECK(r.chestsLooted == ChestBit(YieldChest(FAVOR_KREEG)));
    }

    void TestSave()
    {
        DmSave s;
        for (std::uint32_t i = 0; i < kBossCount; ++i)
            s.states[i] = S::NotStarted;
        s.states[BOSS_ZEVRIM] = S::Done;
        s.states[BOSS_ALZZIN] = S::Done;
        s.states[BOSS_NIGHTMARE_GROVE] = S::Done;
        s.states[BOSS_PRINCE] = S::Done;
        s.states[BOSS_MOLDAR] = S::Done;
        s.eastWord = kEastAlzzinDead;
        s.westWord = kWestPrinceDead;
        s.northWord = kNorthInnerDoor;
        s.section = SECTION_NORTH;
        s.favorMask = FavorBit(FAVOR_MOLDAR);
        s.yieldedMask = FavorBit(FAVOR_MOLDAR);
        s.hardMode = { { 1, 1, 0 } };
        std::mt19937 g(11);
        s.pods = *PickPods([&g](std::uint32_t n) { return std::uint32_t(g() % n); });
        s.podUsed = 2;
        s.chestsPlaced = ChestBit(CHEST_YIELD_FIRST) | ChestBit(CHEST_HARD_MODE_EAST);
        s.chestsLooted = ChestBit(CHEST_HARD_MODE_EAST);
        std::string const text = FormatDmSave(s);
        CHECK(text.rfind("D M R ", 0) == 0);
        DmSave r = Reloaded(s, true);
        CHECK(SameSave(s, r) && !r.legacy);
        // on normal the flags and the kill slots go
        DmSave n = Reloaded(s, false);
        CHECK(n.hardMode == (std::array<std::uint32_t, kSectionCount>{}));
        CHECK(n.states[BOSS_NIGHTMARE_GROVE] == S::NotStarted);
        // a kill slot without its flag, or without its end boss, goes
        DmSave k = s;
        k.hardMode[0] = 0;
        CHECK(Reloaded(k, true).states[BOSS_NIGHTMARE_GROVE] == S::NotStarted);
        k = s;
        k.states[BOSS_ALZZIN] = S::NotStarted;
        k.eastWord = 0;
        CHECK(Reloaded(k, true).states[BOSS_NIGHTMARE_GROVE] == S::NotStarted);
        // the words follow the slots
        DmSave w = s;
        w.eastWord = 0;
        w.westWord = 0;
        w.northWord = 3;
        r = Reloaded(w, true);
        CHECK(r.eastWord == kEastAlzzinDead && r.westWord == kWestPrinceDead && r.northWord == kNorthInnerDoor);
        // an older, shorter save loads the missing extras as 0
        DmSave shortSave;
        CHECK(ParseDmSave("D M R 3 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0", shortSave, true));
        CHECK(shortSave.states[0] == S::Done && shortSave.eastWord == kEastZevrimDead && shortSave.favorMask == 0);
        // the stock "D M L e w p n b": the East and North words kept, the completed-encounter mask applied
        DmSave stock;
        std::uint32_t const mask = (1u << kSlotDbcBit[BOSS_ZEVRIM]) | (1u << kSlotDbcBit[BOSS_KREEG]);
        CHECK(ParseDmSave("D M L 2 2 31 2 3", stock, true, mask));
        CHECK(stock.legacy && stock.states[BOSS_ZEVRIM] == S::Done && stock.states[BOSS_KREEG] == S::Done);
        CHECK(stock.states[BOSS_HYDROSPAWN] == S::NotStarted && stock.eastWord == 2 && stock.northWord == 2);
        CHECK(stock.westWord == 0 && stock.favorMask == 0 && stock.yieldedMask == 0);
        CHECK(stock.pods[0] == kPodNone && stock.hardMode == (std::array<std::uint32_t, kSectionCount>{}));
        DmSave stockBad;
        CHECK(ParseDmSave("D M L 9 0 0 7 0", stockBad, true) && stockBad.eastWord == 0 && stockBad.northWord == 0);
        DmSave junk;
        CHECK(!ParseDmSave("U L D 1 2 3", junk, true) && !ParseDmSave("D M L 1 2", junk, true)
            && !ParseDmSave("", junk, true));
        // the stock mask: every encounter slot by its bit
        BossStates all{};
        ApplyEncounterMask(0xFFFF, all);
        for (std::uint32_t i = 0; i < kBossCount; ++i)
            CHECK(all[i] == (i < kEncounterBossCount ? S::Done : S::NotStarted));
        // DONE stays DONE (the GM excepted)
        CHECK(!BossStateChangeAllowed(S::Done, S::NotStarted, false));
        CHECK(!BossStateChangeAllowed(S::Done, S::InProgress, false));
        CHECK(BossStateChangeAllowed(S::Done, S::Done, false) && BossStateChangeAllowed(S::Done, S::NotStarted, true));
        CHECK(BossStateChangeAllowed(S::Fail, S::InProgress, false));
        CHECK(SettledSlotState(S::ToBeDecided) == S::NotStarted && SettledSlotState(S::Done) == S::Done);
    }

    void TestWingsApart()
    {
        for (Reader const& r : kInstanceReaders)
            CHECK(ReaderStaysInItsWing(r));
        Reader leak{ "leak", SECTION_EAST, { { DATA_FAVOR_MASK, kNoRead, kNoRead, kNoRead, kNoRead, kNoRead, kNoRead,
            kNoRead } } };
        CHECK(!ReaderStaysInItsWing(leak));
        Reader leakSlot{ "leak-slot", SECTION_WEST, { { kSlotRef + BOSS_GORDOK, kNoRead, kNoRead, kNoRead, kNoRead,
            kNoRead, kNoRead, kNoRead } } };
        CHECK(!ReaderStaysInItsWing(leakSlot));
        for (std::uint32_t id : { 0u, 1u, 2u, 3u, 4u, 100u, 101u, 102u, 103u, 110u, 111u, 112u, 113u, 114u, 115u,
            120u, 121u, 122u, 123u, 124u, 125u, 130u })
            CHECK(OwnerOfData(id).has_value());
        CHECK(OwnerOfData(DATA_FAVOR_MASK) == SECTION_NORTH && OwnerOfData(DATA_POD_FIRST + 4) == SECTION_EAST);
        CHECK(OwnerOfData(DATA_WEST_GATE) == SECTION_WEST && OwnerOfData(DATA_SECTION) == SECTION_NONE);
        CHECK(!OwnerOfData(999));
        // the respawn hold: every boss and half held by its own slot; Cho'Rush never
        std::set<std::uint32_t> held;
        for (BossSpawn const& b : kBossSpawns)
        {
            if (b.guid == kChoRushSpawnGuid)
                CHECK(b.slot == kBossCount);
            else
                CHECK(b.slot < kEncounterBossCount && held.insert(b.guid).second);
        }
        for (std::uint32_t slot = 0; slot < kEncounterBossCount; ++slot)
        {
            bool found = false;
            for (BossSpawn const& b : kBossSpawns)
                found = found || b.slot == slot;
            CHECK(found);
        }
    }

    void TestNoAssistInEveryBossFile()
    {
        std::filesystem::path const dir = SourceDir();
        CHECK(std::filesystem::is_directory(dir));
        std::set<std::string> listed;
        for (char const* file : kBossFiles)
        {
            listed.insert(file);
            if (!std::filesystem::exists(dir / file))
                continue;   // a boss WP still in flight
            std::string const text = ReadFile(dir / file);
            std::size_t bosses = Count(text, "\nstruct boss_");
            std::size_t checked = 0;
            for (std::size_t at = text.find("\nstruct boss_"); at != std::string::npos;
                at = text.find("\nstruct boss_", at + 1))
            {
                std::size_t const eol = text.find('\n', at + 1);
                if (eol != std::string::npos && text[eol - 1] == ';')
                {
                    --bosses;   // a forward declaration (Kromcrush's squads name their boss)
                    continue;
                }
                std::size_t const next = text.find("\nstruct ", at + 1);
                std::string const body = text.substr(at, next == std::string::npos ? std::string::npos : next - at);
                std::size_t const update = body.find("void UpdateAI(");
                CHECK(update != std::string::npos);
                if (update == std::string::npos)
                    continue;
                std::size_t const victim = body.find("UpdateVictim()", update);
                std::size_t const call = body.find("DireMaulRework::NoAssist(me);", update);
                CHECK(call != std::string::npos && (victim == std::string::npos || call < victim));
                ++checked;
            }
            CHECK(bosses >= 1);
            CHECK(checked == bosses);
        }
        for (auto const& entry : std::filesystem::directory_iterator(dir))
        {
            std::string const name = entry.path().filename().string();
            if (name.rfind("boss_", 0) == 0 && entry.path().extension() == ".cpp")
                CHECK(listed.count(name) == 1);
        }
    }

    void TestInstanceSource()
    {
        std::string const text = ReadFile(SourceDir() / "instance_dire_maul_rework.cpp");
        CHECK(!text.empty());
        CHECK(Count(text, "InstanceMapScript(kInstanceScriptName, MAP_DIRE_MAUL)") == 1);
        CHECK(Count(text, "SetBossNumber(kBossCount)") == 1);
        CHECK(Count(text, "SetHeaders(kSaveHeader)") == 1);
        CHECK(Count(text, "RegisterBossSpawn(spawn.guid, spawn.slot)") == 1);
        CHECK(Count(text, "BossStateChangeAllowed(before, uint32(state), _gmSlotWrite)") == 1);
        CHECK(Count(text, "ParseDmSave(in, save, Heroic(), GetCompletedEncounterMask())") == 1);
        CHECK(Count(text, "UpdateEncounterState(ENCOUNTER_CREDIT_KILL_CREATURE, NPC_CHORUSH, source)") == 1);
        CHECK(Count(text, "ForceBossState(KillSlotOf(section), DONE)") == 1);
        CHECK(Count(text, "PickPods(") == 1);
        CHECK(Count(text, "JustDied(") == 0);    // the instance never rides a boss's death hook
        CHECK(Count(text, "AddSC_instance_dire_maul()") == 0);
        // R-1-FW m-1: a heroic yield binds the lock, inside CommitYield
        std::size_t const commit = text.find("void CommitYield(");
        std::size_t const bind = text.find("map->PermBindAllPlayers();");
        CHECK(commit != std::string::npos && bind != std::string::npos && bind > commit
            && bind < text.find("void WatchThrone(", commit));
        CHECK(Count(text, "PermBindAllPlayers") == 1 && Count(text, "instance->IsRaidOrHeroicDungeon()") == 1);
        // R11 A: the favor buffs by the player's section
        CHECK(Count(text, "SectionAt(player->GetPositionX(), player->GetPositionY())") == 1);
        CHECK(Count(text, "FavorBuffDue(_favorMask, favor, king, section)") == 1);
        CHECK(Count(text, "FavorBuffOff(_favorMask, favor, section)") == 1);
        // INT 8: the Prince's Chest on create, at the Prince's slot change and in the watch
        CHECK(Count(text, "ApplyPrincesChest(") == 4);
        CHECK(Count(text, "case GO_PRINCES_CHEST:") == 1);
        // R-1-N M4: Knot on create, at Slip'kik's slot change and in the watch
        CHECK(Count(text, "ApplyKnotQuests(") == 4);
        CHECK(Count(text, "case NPC_KNOT:") == 1 && Count(text, "case BOSS_SLIPKIK:") == 1);
        std::string const loader = ReadFile(SourceDir().parent_path() / "dungeon_bosses_loader.cpp");
        for (char const* call : { "    AddSC_dire_maul_kit();", "    AddSC_instance_dire_maul_rework();",
            "    AddSC_dungeon_bosses_diremaul_commandscript();" })
            CHECK(Count(loader, call) == 1);
        std::string const kit = ReadFile(SourceDir() / "DireMaulKit.cpp");
        CHECK(Count(kit, "RegisterDungeonReworkGameObjectAI(go_dm_fel_ripe_pod") == 1);
        CHECK(Count(kit, "RegisterDungeonReworkGameObjectAI(go_dm_arcane_limiter") == 1);
        CHECK(Count(kit, "IsBotPlayer(player)") >= 3);
        // R-1-N Minor 7: the yielded Kromcrush's opt-in menu leaves out the stock suit option
        CHECK(Count(kit, "PrepareGossipMenu(") == 0 && Count(kit, "PrepareQuestMenu(kromcrush->GetGUID())") == 1);
    }
}

int main()
{
    TestSlotsAndIds();
    TestSlices();
    TestSectionsByPosition();
    TestRooms();
    TestWords();
    TestWestGate();
    TestFavorsRandomOrder();
    TestArmChecks();
    TestPods();
    TestChests();
    TestSave();
    TestWingsApart();
    TestNoAssistInEveryBossFile();
    TestInstanceSource();
    return Report("dire_maul_test");
}
