// Host tests for MaraudonRework.h (WP-S0, the Maraudon skeleton; handoff section 3.2): the slots in DungeonEncounter
// bit order, the three Finder sections (each stands alone, rule 125), the ids and slices, the Corruption Spewer, the
// rare, the end summons, the hard mode rules (the Bound Spirit's arm check, the pull, the loot bit, the GM path and the
// amulet the kill takes), both save strings ("MAR" and the stock "MA <n>"), every slot through a reload, the
// completed-mask seed, DONE stays DONE, the rooms, the health against the HealthModifier, every boss file's NoAssist
// call (rule 29), the instance's source, the stock files it replaces and the loader lines.
#include "../src/Maraudon/MaraudonRework.h"
#include "check.h"
#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <vector>

using namespace MaraudonRework;

namespace
{
    std::uint32_t constexpr kNotStarted = DungeonKit::State::NotStarted;
    std::uint32_t constexpr kInProgress = DungeonKit::State::InProgress;
    std::uint32_t constexpr kFail = DungeonKit::State::Fail;
    std::uint32_t constexpr kDone = DungeonKit::State::Done;
    std::uint32_t constexpr kSpecial = DungeonKit::State::Special;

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

    std::size_t Count(std::string const& text, std::string const& what)
    {
        std::size_t n = 0;
        for (std::size_t at = text.find(what); at != std::string::npos; at = text.find(what, at + what.size()))
            ++n;
        return n;
    }

    void TestSlotsAndIds()
    {
        CHECK(kMapMaraudon == 349);
        CHECK(std::string(kInstanceScriptName) == "instance_maraudon");
        CHECK(std::string(kTestCommand) == "dbtest mara");
        CHECK(std::string(kLogDungeon) == "maraudon-build");
        CHECK(kBossCount == 8);
        // DungeonEncounter bit order (FACTS-STOCK 4.1): 422 to 429.
        CHECK(SLOT_NOXXION == 0 && SLOT_RAZORLASH == 1 && SLOT_VYLETONGUE == 2 && SLOT_CELEBRAS == 3);
        CHECK(SLOT_LANDSLIDE == 4 && SLOT_GIZLOCK == 5 && SLOT_ROTGRIP == 6 && SLOT_THERADRAS == 7);
        for (std::uint32_t slot = 0; slot < kBossCount; ++slot)
            CHECK(kEncounterNormal[slot] == 422 + slot);
        CHECK(kEncounterHeroicLast - kEncounterHeroicFirst + 1 == kBossCount);
        CHECK(kMapDifficultyHeroic == 1018 && kAccessRequirementHeroic == 140);
        std::set<std::string> keys(kBossKeys.begin(), kBossKeys.end());
        CHECK(keys.size() == kBossCount);
        CHECK(keys.count(kMeshlokKey) == 0 && keys.count(kHardModeKey) == 0 && keys.count(kBoundSpiritKey) == 0);
        // The build's data ids start at 100 (no stock data id has a consumer), the GM's at 190.
        CHECK(DATA_MESHLOK_ROLL == 100 && DATA_MESHLOK_KILLED == 101 && DATA_HARD_MODE_ARMED == 102);
        CHECK(DATA_HARD_MODE_PULL == 103 && DATA_HARD_MODE_OPEN == 104 && DATA_SPEWER_OPEN == 105);
        CHECK(DATA_HARD_MODE_ARM == 110);
        CHECK(DATA_GM_SLOT == 190 && DATA_GM_HARD_MODE == 191 && DATA_GM_RARE == 192 && DATA_GM_RESET == 193);
        // Guid data: the spawned slot bosses at base + slot, the rest past them.
        CHECK(kGuidBossBase + kBossCount <= kGuidMeshlok);
        std::set<std::uint32_t> const guids{ kGuidMeshlok, kGuidSpewer, kGuidCelebrasRedeemed, kGuidZaetarsSpirit,
            kGuidOrangeEndDryad, kGuidHardModeShower };
        CHECK(guids.size() == 6);
        // Creatures and items (FACTS-STOCK).
        CHECK(NPC_NOXXION == 13282 && NPC_RAZORLASH == 12258 && NPC_VYLETONGUE == 12236 && NPC_MESHLOK == 12237);
        CHECK(NPC_CELEBRAS == 12225 && NPC_ROTGRIP == 13596 && NPC_LANDSLIDE == 12203 && NPC_GIZLOCK == 13601);
        CHECK(NPC_THERADRAS == 12201 && NPC_CELEBRAS_REDEEMED == 13716 && NPC_ZAETARS_SPIRIT == 12238);
        CHECK(GO_CORRUPTION_SPEWER == 178570 && kGameObjectsReservation.Contains(GO_ZAETARS_REMAINS));
        CHECK(ITEM_AMULET_OF_UNION == 17758 && ITEM_AMULET_OF_SPIRITS == 17757);
        CHECK(kCreaturesQuests.Contains(NPC_ORANGE_END_DRYAD) && kCreaturesQuests.Contains(NPC_DRYAD_PRISTINE));
        CHECK(kCreaturesMother.Contains(NPC_ZAETAR_BOUND_SPIRIT) && NPC_ZAETAR_BOUND_SPIRIT == 302107);
        // Immunities (section 7 #5 A).
        CHECK(kImmunityStunBoss == 1972 && kImmunityNoxxion == -66 && kImmunityGizlock == -65);
        CHECK(kImmunityMeshlokStock == -231 && kImmunityTheradrasStock == -326);
        CHECK(kImmunityMeshlok == 1979 && kImmunityTheradras == 1980);
        // The S0 rev's spawns.
        CHECK(kBossSpawns[0].guid == 54445 && kBossSpawns[7].guid == 55342);
        std::set<std::uint32_t> slots;
        for (BossSpawn const& spawn : kBossSpawns)
            slots.insert(spawn.slot);
        CHECK(slots.size() == kBossCount && *slots.rbegin() == kBossCount - 1);
        CHECK(kMeshlokSpawnGuid == 203506 && kSpewerSpawnGuid == 32906);
        CHECK(kDiemetradonGuids.front() == 56539 && kDiemetradonGuids.back() == 56542);
    }

    void TestSections()
    {
        CHECK(kSectionCount == 3);
        CHECK(kSectionLfgNormal[SECTION_ORANGE] == 26 && kSectionLfgNormal[SECTION_PURPLE] == 272);
        CHECK(kSectionLfgNormal[SECTION_PRISTINE] == 273);
        CHECK(kSectionLfgHeroic[0] == 338 && kSectionLfgHeroic[2] == 340);
        // Ruling 1: Razorlash, Celebras and Theradras end the sections.
        CHECK(kSectionEnd[SECTION_ORANGE] == SLOT_RAZORLASH && kSectionEnd[SECTION_PURPLE] == SLOT_CELEBRAS);
        CHECK(kSectionEnd[SECTION_PRISTINE] == SLOT_THERADRAS);
        // The routes visit every slot once, each inside its own section; Rotgrip first of Pristine (ruling 3).
        std::set<std::uint32_t> seen;
        for (std::uint32_t s : kRouteOrange)
            CHECK(SectionOfSlot(s) == SECTION_ORANGE && seen.insert(s).second);
        for (std::uint32_t s : kRoutePurple)
            CHECK(SectionOfSlot(s) == SECTION_PURPLE && seen.insert(s).second);
        for (std::uint32_t s : kRoutePristine)
            CHECK(SectionOfSlot(s) == SECTION_PRISTINE && seen.insert(s).second);
        CHECK(seen.size() == kBossCount);
        CHECK(kRoutePristine.front() == SLOT_ROTGRIP && kRoutePristine.back() == SLOT_THERADRAS);
        CHECK(kRouteOrange.back() == SLOT_RAZORLASH && kRoutePurple.back() == SLOT_CELEBRAS);
        for (std::uint32_t section = 0; section < kSectionCount; ++section)
            CHECK(SectionOfSlot(kSectionEnd[section]) == section);
        // Each boss's fight point reads its own section; every anchor reads its own (no two disagree on a point).
        for (std::uint32_t slot = 0; slot < kBossCount; ++slot)
            CHECK(SectionOf(BossSpot(slot).XY(), BossSpot(slot).z) == SectionOfSlot(slot));
        for (SectionAnchor const& a : kSectionAnchors)
            CHECK(SectionOf(a.at.XY(), a.at.z) == a.section);
        CHECK(SectionOf(kStartOrange.XY(), kStartOrange.z) == SECTION_ORANGE);
        CHECK(SectionOf(kStartPurple.XY(), kStartPurple.z) == SECTION_PURPLE);
        CHECK(SectionOf(kStartPristine.XY(), kStartPristine.z) == SECTION_PRISTINE);
        // Rule 125: a section's done reads only its own end slot.
        for (std::uint32_t section = 0; section < kSectionCount; ++section)
        {
            BossStates states{};
            for (std::uint32_t slot = 0; slot < kBossCount; ++slot)
                if (SectionOfSlot(slot) != section)
                    states[slot] = kDone;
            CHECK(!SectionDone(states, section));
            states[kSectionEnd[section]] = kDone;
            CHECK(SectionDone(states, section));
        }
        BossStates none{};
        CHECK(!SectionDone(none, kSectionCount));
    }

    void TestSlices()
    {
        std::uint32_t next = kSpellsReservation.first;
        for (IdSlice const& slice : kSpellSlices)
        {
            CHECK(slice.first == next);
            next = slice.last + 1;
        }
        CHECK(next == kSpellsReservation.last + 1);
        next = kCreaturesReservation.first;
        for (IdSlice const& slice : kCreatureSlices)
        {
            CHECK(slice.first == next);
            next = slice.last + 1;
        }
        CHECK(next == kCreaturesReservation.last + 1);
        next = kDrillTagBlock.first;
        for (IdSlice const& t : kDrillTagBlocks)
        {
            CHECK(t.first == next && t.Size() == 20);
            next = t.last + 1;
        }
        CHECK(next == kDrillTagBlock.last + 1);
        CHECK(kSpellVisualsReservation.first == 94170 && kDisplaysReservation.first == 90420);
        CHECK(kGameObjectsReservation.first == 301600 && kGameObjectsReservation.last == 301619);
    }

    void TestSpewerRareEndSummons()
    {
        CHECK(SpewerOpen(kDone) && !SpewerOpen(kNotStarted) && !SpewerOpen(kInProgress));
        CHECK(kMeshlokPresentPct == 15 && kRareDespawnDelayMs == 1000);
        CHECK(MeshlokHidden(DungeonKit::Roll::Absent) && !MeshlokHidden(DungeonKit::Roll::Present));
        CHECK(!MeshlokHidden(DungeonKit::Roll::Unrolled));
        CHECK(MeshlokDespawnNow(DungeonKit::Roll::Absent, true, false));
        CHECK(!MeshlokDespawnNow(DungeonKit::Roll::Absent, true, true));
        CHECK(!MeshlokDespawnNow(DungeonKit::Roll::Absent, false, false));
        CHECK(!MeshlokDespawnNow(DungeonKit::Roll::Present, true, false));
        CHECK(EndSummonDue(kDone, false, true));
        CHECK(!EndSummonDue(kDone, true, true) && !EndSummonDue(kDone, false, false));
        CHECK(!EndSummonDue(kInProgress, false, true) && !EndSummonDue(kNotStarted, false, true));
        // Q's Orange end dryad: normal only (rule 142).
        CHECK(OrangeEndDryadDue(kDone, false, false, true) && !OrangeEndDryadDue(kDone, true, false, true));
        CHECK(!OrangeEndDryadDue(kNotStarted, false, false, true));
    }

    void TestHardMode()
    {
        // The arm check, in its order.
        CHECK(HardModeArmCheck(true, kNotStarted, false, false, true) == ArmCheck::Ok);
        CHECK(HardModeArmCheck(true, kFail, false, false, true) == ArmCheck::Ok);
        CHECK(HardModeArmCheck(false, kNotStarted, false, false, true) == ArmCheck::NotHeroic);
        CHECK(HardModeArmCheck(true, kNotStarted, false, true, true) == ArmCheck::Bot);
        CHECK(HardModeArmCheck(true, kDone, false, false, true) == ArmCheck::Done);
        CHECK(HardModeArmCheck(true, kInProgress, false, false, true) == ArmCheck::Fighting);
        CHECK(HardModeArmCheck(true, kNotStarted, true, false, true) == ArmCheck::AlreadyArmed);
        CHECK(HardModeArmCheck(true, kNotStarted, false, false, false) == ArmCheck::NoAmulet);
        CHECK(HardModeArmCheck(false, kNotStarted, false, true, false) == ArmCheck::NotHeroic);
        CHECK(std::string(ArmCheckName(ArmCheck::NoAmulet)) == "no-amulet");
        // The Bound Spirit's line shows while open.
        CHECK(HardModeOpen(true, kNotStarted, false) && HardModeOpen(true, kFail, false));
        CHECK(!HardModeOpen(false, kNotStarted, false) && !HardModeOpen(true, kNotStarted, true));
        CHECK(!HardModeOpen(true, kInProgress, false) && !HardModeOpen(true, kDone, false));
        // The pull and the loot bit (set at the pull, never in JustDied).
        CHECK(HardModePull(true, true) && !HardModePull(false, true) && !HardModePull(true, false));
        CHECK(HardModeLootLit(true, kInProgress) && !HardModeLootLit(true, kNotStarted));
        CHECK(!HardModeLootLit(false, kInProgress) && !HardModeLootLit(true, kDone));
        // The GM path: heroic only to arm; never while she fights or once she is DONE.
        CHECK(GmHardModeAllowed(true, kNotStarted, 1) && GmHardModeAllowed(false, kNotStarted, 0));
        CHECK(!GmHardModeAllowed(false, kNotStarted, 1) && !GmHardModeAllowed(true, kInProgress, 0));
        CHECK(!GmHardModeAllowed(true, kDone, 1) && !GmHardModeAllowed(true, kDone, 0));
        // The amulet the kill takes: the shower's first, else the first holder, else none.
        std::vector<AmuletHolder> players{ { 1, false, true }, { 2, true, true }, { 3, false, false } };
        CHECK(PickAmuletHolder(players) == std::size_t(1));
        players[1].hasAmulet = false;       // the shower gave it away
        CHECK(PickAmuletHolder(players) == std::size_t(0));
        players[0].hasAmulet = false;
        CHECK(!PickAmuletHolder(players));
        std::vector<AmuletHolder> absent{ { 5, false, false }, { 6, false, true } };   // the shower left
        CHECK(PickAmuletHolder(absent) == std::size_t(1));
        CHECK(!PickAmuletHolder({}));
        CHECK(Health::kMother >= Health::kTheradras.heroic);
    }

    void TestSaveRoundTrip()
    {
        MaraSave out;
        out.states = { kDone, kDone, kNotStarted, kDone, kNotStarted, kNotStarted, kDone, kNotStarted };
        out.meshlokRoll = DungeonKit::Roll::Present;
        out.meshlokKilled = 1;
        out.hardModeArmed = 1;
        out.hardModeShower = 4242;
        std::string const text = FormatMaraSave(out);
        CHECK(text.rfind("M A R ", 0) == 0);
        CHECK(text == "M A R 3 3 0 3 0 0 3 0 1 1 1 4242");
        MaraSave in;
        CHECK(ParseMaraSave(text, in, true));
        CHECK(!in.legacy && in.states == out.states);
        CHECK(in.meshlokRoll == DungeonKit::Roll::Present && in.meshlokKilled == 1);
        CHECK(in.hardModeArmed == 1 && in.hardModeShower == 4242);
        // On normal the flag never loads (nor its shower); once Theradras is DONE neither.
        CHECK(ParseMaraSave(text, in, false) && in.hardModeArmed == 0 && in.hardModeShower == 0);
        MaraSave dead = out;
        dead.states[SLOT_THERADRAS] = kDone;
        CHECK(ParseMaraSave(FormatMaraSave(dead), in, true) && in.hardModeArmed == 0 && in.hardModeShower == 0);
        // A stray roll reads unrolled; a stray kill value reads 1.
        MaraSave odd;
        odd.meshlokRoll = 9;
        odd.meshlokKilled = 7;
        CHECK(ParseMaraSave(FormatMaraSave(odd), in, true));
        CHECK(in.meshlokRoll == DungeonKit::Roll::Unrolled && in.meshlokKilled == 1);
        // A short tail (an older build of this script) reads what is there.
        CHECK(ParseMaraSave("M A R 3 0 0 0", in, true) && in.states[SLOT_NOXXION] == kDone);
        CHECK(in.states[SLOT_THERADRAS] == kNotStarted && in.meshlokRoll == DungeonKit::Roll::Unrolled);
    }

    void TestEverySlotReload()
    {
        // Every slot in every state: DONE stays DONE, NOT_STARTED stays, the rest load as NOT_STARTED.
        for (std::uint32_t slot = 0; slot < kBossCount; ++slot)
            for (std::uint32_t state : { kNotStarted, kInProgress, kFail, kDone, kSpecial })
            {
                MaraSave s;
                s.states[slot] = state;
                s.hardModeArmed = 1;
                MaraSave in;
                CHECK(ParseMaraSave(FormatMaraSave(s), in, true));
                CHECK(in.states[slot] == (state == kDone ? kDone : kNotStarted));
                for (std::uint32_t other = 0; other < kBossCount; ++other)
                    if (other != slot)
                        CHECK(in.states[other] == kNotStarted);
                CHECK(in.hardModeArmed == ((slot == SLOT_THERADRAS && state == kDone) ? 0u : 1u));
            }
    }

    void TestStockSave()
    {
        MaraSave in;
        // The stock "MA <Noxxion's data>": DONE stays, every other slot fresh.
        CHECK(ParseMaraSave("M A 3", in, true));
        CHECK(in.legacy && in.states[SLOT_NOXXION] == kDone);
        for (std::uint32_t slot = 1; slot < kBossCount; ++slot)
            CHECK(in.states[slot] == kNotStarted);
        CHECK(in.meshlokRoll == DungeonKit::Roll::Unrolled && in.hardModeArmed == 0);
        CHECK(ParseMaraSave("MA 3", in, false) && in.legacy && in.states[SLOT_NOXXION] == kDone);
        CHECK(ParseMaraSave("M A 1", in, true) && in.legacy && in.states[SLOT_NOXXION] == kNotStarted);
        CHECK(ParseMaraSave("M A 0", in, true) && in.legacy && in.states[SLOT_NOXXION] == kNotStarted);
        // Too few numbers, an unknown header, empty: a fresh instance.
        CHECK(!ParseMaraSave("M A", in, true));
        CHECK(!ParseMaraSave("RFDR 3 3 3 3 3", in, true));
        CHECK(!ParseMaraSave("", in, true));
        CHECK(!ParseMaraSave("M A R", in, true));      // our header, no field
        // A fresh or legacy load seeds DONE slots from the lockout's mask (the instance does it at Settle).
        BossStates states{};
        CHECK(SeedFromCompletedMask(states, (1u << SLOT_CELEBRAS) | (1u << SLOT_THERADRAS))
            == ((1u << SLOT_CELEBRAS) | (1u << SLOT_THERADRAS)));
        CHECK(states[SLOT_CELEBRAS] == kDone && states[SLOT_THERADRAS] == kDone && states[SLOT_ROTGRIP] == kNotStarted);
        CHECK(SeedFromCompletedMask(states, 1u << SLOT_CELEBRAS) == 0);
        CHECK(SeedFromCompletedMask(states, 1u << 8) == 0);     // a bit past the slots
    }

    void TestDoneStaysDone()
    {
        CHECK(!BossStateChangeAllowed(kDone, kNotStarted, false));
        CHECK(!BossStateChangeAllowed(kDone, kInProgress, false));
        CHECK(BossStateChangeAllowed(kDone, kDone, false));
        CHECK(BossStateChangeAllowed(kDone, kNotStarted, true));
        CHECK(BossStateChangeAllowed(kInProgress, kNotStarted, false));
        CHECK(SettledSlotState(DungeonKit::State::ToBeDecided) == kNotStarted && SettledSlotState(kDone) == kDone);
    }

    void TestRooms()
    {
        auto in = [](Arena const& a, Point3 const& p) { return a.Contains(p.XY(), p.z); };
        for (std::uint32_t a = 0; a < kBossCount; ++a)
        {
            CHECK(!ArenaFor(a).regions.empty());
            CHECK(in(ArenaFor(a), BossSpot(a)));
            CHECK(!in(MeshlokArena(), BossSpot(a)));
            for (std::uint32_t b = 0; b < kBossCount; ++b)
                if (a != b)
                    CHECK(!in(ArenaFor(a), BossSpot(b)));
        }
        CHECK(ArenaFor(kBossCount).regions.empty());
        CHECK(in(MeshlokArena(), kMeshlokSpot));
        CHECK(in(ArenaFor(SLOT_NOXXION), kNoxxionSpawn) && in(ArenaFor(SLOT_NOXXION), kSpewerSpot));
        CHECK(in(ArenaFor(SLOT_CELEBRAS), kCelebrasRedeemedSummon) && in(ArenaFor(SLOT_CELEBRAS), kCelebrasIsland));
        CHECK(in(ArenaFor(SLOT_THERADRAS), kRemains) && in(ArenaFor(SLOT_THERADRAS), kZaetarsSpiritSummon));
        CHECK(in(ArenaFor(SLOT_THERADRAS), kBoundSpiritSpot));
        // Rule 139: the trunk split stays outside Rotgrip's room; the vacated stock points sit outside the new rooms.
        CHECK(!in(ArenaFor(SLOT_ROTGRIP), kTrunkSplit));
        CHECK(!in(ArenaFor(SLOT_ROTGRIP), kRotgripStock) && !in(ArenaFor(SLOT_GIZLOCK), kGizlockStock));
        // The capped rooms keep to their caps.
        Arena const gizlock = ArenaFor(SLOT_GIZLOCK);      // named: a range-for over a temporary's member dangles
        for (Vec2 const& p : gizlock.regions.front().polygon)
            CHECK(DungeonKit::Distance(p, kGizlockSpot.XY()) <= kGizlockCapYd + 0.01f);
        Arena const meshlok = MeshlokArena();
        for (Vec2 const& p : meshlok.regions.front().polygon)
            CHECK(DungeonKit::Distance(p, kMeshlokSpot.XY()) <= kMeshlokCapYd + 0.01f);
        CHECK(FloorBoundsStrict(SLOT_GIZLOCK) && FloorBoundsStrict(SLOT_THERADRAS) && !FloorBoundsStrict(SLOT_ROTGRIP));
        // Magra's ghost off patrol 889890's segment (6 yd), the designer's point on it.
        auto offLine = [](Point3 const& p)
        {
            Vec2 const a = kGuardianPatrolA.XY();
            Vec2 const b = kGuardianPatrolB.XY();
            float const dx = b.x - a.x;
            float const dy = b.y - a.y;
            return std::fabs(dx * (p.y - a.y) - dy * (p.x - a.x)) / std::hypot(dx, dy);
        };
        CHECK(offLine(kMagraGhostDesigner) < 1.f && offLine(kMagraGhostSpot) >= 5.f);
        CHECK(DungeonKit::Distance(kMagraGhostSpot.XY(), kMagraGhostDesigner.XY()) <= 8.2f);
    }

    void TestHealth()
    {
        struct Row
        {
            std::uint32_t base;
            float modifier;
            NH<std::uint32_t> target;
        };
        std::array<Row, 9> const rows{ {
            { kBaseHealthWarrior46, HealthModifier::kNoxxion, Health::kNoxxion },
            { kBaseHealthWarrior46, HealthModifier::kRazorlash, Health::kRazorlash },
            { kBaseHealthWarrior44, HealthModifier::kVyletongue, Health::kVyletongue },
            { kBaseHealthWarrior46, HealthModifier::kMeshlok, Health::kMeshlok },
            { kBaseHealthPaladin46, HealthModifier::kCelebras, Health::kCelebras },
            { kBaseHealthWarrior48, HealthModifier::kRotgrip, Health::kRotgrip },
            { kBaseHealthWarrior48, HealthModifier::kLandslide, Health::kLandslide },
            { kBaseHealthWarrior48, HealthModifier::kGizlock, Health::kGizlock },
            { kBaseHealthWarrior48, HealthModifier::kTheradras, Health::kTheradras },
        } };
        for (Row const& r : rows)
        {
            double const built = std::ceil(double(r.base) * double(r.modifier) - 1e-6);
            CHECK(built >= double(r.target.normal) && built <= double(r.target.normal) + 5.0);
            CHECK(r.target.heroic > r.target.normal);
        }
        CHECK(Health::kCelebras.heroic == 630000 && Health::kGhostKhanHeroic == 25000);
        CHECK(kHeroicDpsPerDps == 1250 && kHeroicGroupDps == 4625 && kHeroicEffectiveDps == 3930);
        CHECK(kWarnFloorMs >= 1500);
    }

    void TestNoAssistInEveryBossFile()
    {
        std::filesystem::path const dir = SourceDir();
        CHECK(std::filesystem::is_directory(dir));
        std::set<std::string> listed;
        for (char const* file : kBossFiles)
        {
            listed.insert(file);
            CHECK(std::filesystem::exists(dir / file));
            if (!std::filesystem::exists(dir / file))
                continue;
            std::string const text = ReadFile(dir / file);
            std::size_t bosses = Count(text, "\nstruct boss_");
            std::size_t checked = 0;
            for (std::size_t at = text.find("\nstruct boss_"); at != std::string::npos;
                at = text.find("\nstruct boss_", at + 1))
            {
                std::size_t const eol = text.find('\n', at + 1);
                if (eol != std::string::npos && text[eol - 1] == ';')
                {
                    --bosses;   // a forward declaration
                    continue;
                }
                std::size_t const next = text.find("\nstruct ", at + 1);
                std::string const body = text.substr(at, next == std::string::npos ? std::string::npos : next - at);
                std::size_t const update = body.find("void UpdateAI(");
                CHECK(update != std::string::npos);
                if (update == std::string::npos)
                    continue;
                std::size_t const victim = body.find("UpdateVictim()", update);
                std::size_t const call = body.find("MaraudonRework::NoAssist(me);", update);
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
        // Every bound ScriptName has its struct and registration in one of the files.
        std::string all;
        for (char const* file : kBossFiles)
            all += ReadFile(dir / file);
        all += ReadFile(dir / kHardModeFile);
        for (ScriptBinding const& b : kScriptBindings)
        {
            CHECK(Count(all, std::string("\nstruct ") + b.scriptName + " : public ") == 1);
            CHECK(Count(all, std::string("RegisterDungeonReworkCreatureAI(") + b.scriptName
                + ", MaraudonRework::kInstanceScriptName)") == 1);
        }
        std::string const bound = ReadFile(dir / "npc_zaetar_bound_spirit.cpp");
        CHECK(Count(bound, std::string("RegisterDungeonReworkCreatureAI(") + kBoundSpiritScriptName
            + ", MaraudonRework::kInstanceScriptName)") == 1);
    }

    void TestInstanceSource()
    {
        std::string const text = ReadFile(SourceDir() / "instance_maraudon_rework.cpp");
        CHECK(!text.empty());
        CHECK(Count(text, "InstanceMapScript(kInstanceScriptName, MAP_MARAUDON)") == 1);
        CHECK(Count(text, "SetBossNumber(kBossCount)") == 1);
        CHECK(Count(text, "SetHeaders(kSaveHeader)") == 1);
        CHECK(Count(text, "RegisterBossSpawn(spawn.guid, spawn.slot)") == 1);
        CHECK(Count(text, "BossStateChangeAllowed(before, uint32(state), _gmSlotWrite)") == 1);
        CHECK(Count(text, "ParseMaraSave(in, save, Heroic())") == 1);
        CHECK(Count(text, "SeedFromCompletedMask(states, GetCompletedEncounterMask())") == 1);
        // The summons are never ObjectData (cpp-scripts.md).
        CHECK(Count(text, "{ NPC_CELEBRAS_REDEEMED,") == 0 && Count(text, "{ NPC_ZAETARS_SPIRIT,") == 0);
        CHECK(Count(text, "{ NPC_ORANGE_END_DRYAD,") == 0);
        // The Spewer (stock rule), the rare, the end summons.
        CHECK(Count(text, "{ GO_CORRUPTION_SPEWER, kGuidSpewer }") == 1);
        CHECK(Count(text, "if (!SpewerOpen(Slot(SLOT_NOXXION)))") == 1);
        CHECK(Count(text, "RefreshSpewer(nullptr, \"kill\");") == 1);
        CHECK(Count(text, "DungeonKit::RollOnce(this, DATA_MESHLOK_ROLL, kMeshlokPresentPct)") == 1);
        // R-1-FW M1: the killed flag comes only from D4's JustDied (SetData); a forced despawn runs OnUnitDeath too,
        // so the instance's OnUnitDeath has no Meshlok case. A GM respawn clears it (RFD user #43 A), as GmReset does.
        {
            std::size_t const death = text.find("void OnUnitDeath(");
            std::size_t const deathEnd = text.find("void OnGameObjectCreate(", death);
            CHECK(death != std::string::npos && deathEnd != std::string::npos);
            std::string const body = text.substr(death, deathEnd - death);
            CHECK(Count(body, "case NPC_MESHLOK:") == 0 && Count(body, "_meshlokKilled") == 0);
            CHECK(Count(body, "case NPC_RAZORLASH:") == 1);
        }
        CHECK(Count(text, "_meshlokKilled = 1;") == 1);
        CHECK(Count(text, "if (roll == DungeonKit::Roll::Present)\n                _meshlokKilled = 0;") == 1);
        CHECK(Count(text, "_meshlokKilled = 0;") == 3);     // GmRare(Present), GmReset, the member
        CHECK(Count(ReadFile(SourceDir() / "boss_meshlok_rework.cpp"), "SetData(DATA_MESHLOK_KILLED, 1)") == 1);
        CHECK(Count(text, "SummonUnit(NPC_CELEBRAS_REDEEMED,") == 1);
        CHECK(Count(text, "SummonUnit(NPC_ZAETARS_SPIRIT,") == 1);
        CHECK(Count(text, "OrangeEndDryadDue(Slot(SLOT_RAZORLASH), Heroic(),") == 1);
        CHECK(Count(text, "npc->AI()->DoAction(kActionEndNpcArrive);") == 1);
        // The hard mode: the instance re-checks every arming, decides the pull, lights the loot bit, takes the amulet
        // on the next Update.
        CHECK(Count(text, "HardModeArmCheck(Heroic(), Slot(SLOT_THERADRAS), _hardModeArmed != 0, bot,") == 1);
        CHECK(Count(text, "_hardModePull = HardModePull(Heroic(), _hardModeArmed != 0);") == 1);
        CHECK(Count(text, "DungeonKit::SetHardModeLoot(") == 1);
        CHECK(Count(text, "events.ScheduleEvent(EVENT_TAKE_AMULET, 0ms);") == 1);
        CHECK(Count(text, "PickAmuletHolder(holders)") == 1);
        CHECK(Count(text, "DestroyItemCount(ITEM_AMULET_OF_UNION, 1, true)") == 1);
        CHECK(Count(text, "JustDied(") == 0);
        CHECK(Count(text, "AddSC_instance_maraudon()") == 0);    // the stock one is never registered here
        // The stock files stay as they are (section 7 #1 A): its name is the one this script takes over.
        std::filesystem::path const stock = SourceDir().parent_path().parent_path().parent_path().parent_path()
            / "src" / "server" / "scripts" / "Kalimdor" / "Maraudon" / "instance_maraudon.cpp";
        std::string const stockText = ReadFile(stock);
        CHECK(Count(stockText, "InstanceMapScript(\"instance_maraudon\", MAP_MARAUDON)") == 1);
        CHECK(Count(stockText, "SetHeaders(DataHeader);") == 1);
        CHECK(Count(stockText, "SetBossNumber(") == 0);     // the stock save has no boss states
        CHECK(Count(stockText, "data << _encounters[0];") == 1);
        std::string const stockHeader = ReadFile(stock.parent_path() / "maraudon.h");
        CHECK(Count(stockHeader, "#define DataHeader \"MA\"") == 1);
        CHECK(Count(stockHeader, "GO_CORRUPTION_SPEWER        = 178570") == 1);
        CHECK(std::string(kStockSaveHeader) == "MA" && std::string(kSaveHeader) == "MAR");

        std::string const loader = ReadFile(SourceDir().parent_path() / "dungeon_bosses_loader.cpp");
        for (char const* call : { "    AddSC_instance_maraudon_rework();",
            "    AddSC_dungeon_bosses_mara_commandscript();", "    AddSC_boss_noxxion_rework();",
            "    AddSC_boss_razorlash_rework();", "    AddSC_boss_lord_vyletongue_rework();",
            "    AddSC_boss_meshlok_rework();", "    AddSC_boss_celebras_the_cursed_rework();",
            "    AddSC_boss_rotgrip_rework();", "    AddSC_boss_landslide_rework();",
            "    AddSC_boss_tinkerer_gizlock_rework();", "    AddSC_boss_princess_theradras_rework();",
            "    AddSC_theradras_hard_mode_rework();", "    AddSC_npc_zaetar_bound_spirit_rework();" })
            CHECK(Count(loader, call) == 1);
        std::string const command = ReadFile(SourceDir() / "MaraudonTestCommand.cpp");
        CHECK(Count(command, "shell.mapId = kMapMaraudon;") == 1);
        for (char const* key : { "\"status\"", "\"rare\"", "\"hardmode\"", "\"boss\"", "\"go\"", "\"where\"",
            "\"slot\"", "\"spewer\"", "\"reset\"" })
            CHECK(Count(command, std::string("MaraudonTest::RegisterBoss(") + key) == 1);
    }
}

int main()
{
    TestSlotsAndIds();
    TestSections();
    TestSlices();
    TestSpewerRareEndSummons();
    TestHardMode();
    TestSaveRoundTrip();
    TestEverySlotReload();
    TestStockSave();
    TestDoneStaysDone();
    TestRooms();
    TestHealth();
    TestNoAssistInEveryBossFile();
    TestInstanceSource();
    return Report("mara_test");
}
