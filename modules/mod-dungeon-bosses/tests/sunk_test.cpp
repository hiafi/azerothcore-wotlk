// Host tests for SunkenTempleRework.h (WP-S0, the Sunken Temple skeleton; handoff section 3.2): the slots in
// DungeonEncounter bit order, the two Finder sections, the ids and slices, the statue puzzle (the ring-once order, the
// Defender guard, bots, the sixth statue arming The Wardens Return on heroic), both hard modes' checks (the pull, the
// loot bit, the GM path), the Shade's gate and the Idol, both save strings ("STRR" and the stock "STR"), every slot
// through a reload, the completed-mask seed, DONE stays DONE, the rooms, the health against the HealthModifier, every
// boss file's NoAssist call (rule 29), the instance's source, the stock files it replaces and the loader lines.
#include "../src/SunkenTemple/SunkenTempleRework.h"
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

using namespace SunkenTempleRework;

namespace
{
    std::uint32_t constexpr kNotStarted = DungeonKit::State::NotStarted;
    std::uint32_t constexpr kInProgress = DungeonKit::State::InProgress;
    std::uint32_t constexpr kFail = DungeonKit::State::Fail;
    std::uint32_t constexpr kDone = DungeonKit::State::Done;
    std::uint32_t constexpr kSpecial = DungeonKit::State::Special;

    std::filesystem::path SourceDir()
    {
        return std::filesystem::path(__FILE__).parent_path().parent_path() / "src" / "SunkenTemple";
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
        CHECK(kMapSunkenTemple == 109);
        CHECK(std::string(kInstanceScriptName) == "instance_sunken_temple");
        CHECK(std::string(kTestCommand) == "dbtest sunk");
        CHECK(std::string(kLogDungeon) == "sunken-temple-build");
        CHECK(kBossCount == 17 && kEncounterSlotCount == 9 && kStatueCount == 6);
        // DungeonEncounter bit order (FACTS-STOCK 4): 485 to 493, 489 unused.
        CHECK(SLOT_ATALALARION == 0 && SLOT_DREAMSCYTHE == 1 && SLOT_WEAVER == 2 && SLOT_JAMMALAN == 3);
        CHECK(SLOT_UNUSED == 4 && SLOT_MORPHAZ == 5 && SLOT_HAZZAS == 6 && SLOT_AVATAR == 7 && SLOT_SHADE == 8);
        CHECK(SLOT_DEFENDER_FIRST == 9 && SLOT_DEFENDER_LAST == 14);
        CHECK(SLOT_HM_SHADE == 15 && SLOT_HM_ATALALARION == 16);
        for (std::uint32_t slot = 0; slot < kEncounterSlotCount; ++slot)
            CHECK(slot == SLOT_UNUSED ? kEncounterNormal[slot] == 0 : kEncounterNormal[slot] == 485 + slot);
        CHECK(kEncounterHeroicFirst == 1193 && kEncounterHeroicLast == 1200);
        // The walking order: Dreamscythe, Morphaz, Hazzas, Weaver, Jammal'an, the Avatar, the Shade, Atal'alarion.
        CHECK(kOrderIndex[SLOT_DREAMSCYTHE] < kOrderIndex[SLOT_MORPHAZ]);
        CHECK(kOrderIndex[SLOT_MORPHAZ] < kOrderIndex[SLOT_HAZZAS]);
        CHECK(kOrderIndex[SLOT_HAZZAS] < kOrderIndex[SLOT_WEAVER]);
        CHECK(kOrderIndex[SLOT_WEAVER] < kOrderIndex[SLOT_JAMMALAN]);
        CHECK(kOrderIndex[SLOT_JAMMALAN] < kOrderIndex[SLOT_AVATAR]);
        CHECK(kOrderIndex[SLOT_AVATAR] < kOrderIndex[SLOT_SHADE]);
        CHECK(kOrderIndex[SLOT_SHADE] < kOrderIndex[SLOT_ATALALARION]);
        // Data ids: the stock ones and the build's never collide; the statue relay covers 121 to 126.
        CHECK(DATA_STOCK_ATAL_ALARION == 0 && DATA_STOCK_JAMMAL_AN == 1 && DATA_STOCK_HAKKAR_EVENT == 2);
        CHECK(DATA_STOCK_STATUES == 10 && DATA_STOCK_DEFENDER_KILLED == 11 && DATA_STOCK_ERANIKUS_FIGHT == 12);
        CHECK(DATA_SHADE_HM_TOGGLE == 110 && DATA_STATUE_USE_BASE == 120);
        CHECK(DATA_STATUE_USE_BASE + kStatueCount < DATA_GM_SLOT);
        CHECK(kGuidBossBase + kBossCount <= kGuidOgom);
        CHECK(kGuidStatueBase + kStatueCount - 1 == 235);
        // Entries and keys.
        CHECK(DefenderSlot(NPC_GASHER) == 9 && DefenderSlot(NPC_ZULLOR) == 10 && DefenderSlot(NPC_ZOLO) == 11);
        CHECK(DefenderSlot(NPC_LORO) == 12 && DefenderSlot(NPC_HUKKU) == 13 && DefenderSlot(NPC_MIJAN) == 14);
        CHECK(DefenderSlot(NPC_SHADE_OF_ERANIKUS) == kBossCount);
        for (std::uint32_t statue = 1; statue <= kStatueCount; ++statue)
            CHECK(StatueOfEntry(GO_ATALAI_STATUE_FIRST + statue - 1) == statue);
        CHECK(StatueOfEntry(GO_ALTAR_OF_HAKKAR) == 0);
        CHECK(StatuePunishment(1) == 18949 || StatuePunishment(1) == 18948 || StatuePunishment(1) == 12354);
        CHECK(StatuePunishment(0) == 0);
        std::set<std::string> keys;
        for (char const* key : kSlotKeys)
            keys.insert(key);
        CHECK(keys.size() == kBossCount);
        CHECK(SPELL_JAMMALAN_CREDIT == 224500);
        CHECK(kSpellsInstance.Contains(SPELL_JAMMALAN_CREDIT));
    }

    void TestSections()
    {
        CHECK(kSectionCount == 2);
        CHECK(kSectionLfgNormal[0] == 341 && kSectionLfgNormal[1] == 28);
        CHECK(kSectionLfgHeroic[0] == 343 && kSectionLfgHeroic[1] == 342);
        CHECK(kSectionEnd[0] == SLOT_WEAVER && kSectionEnd[1] == SLOT_SHADE);
        for (std::uint32_t slot : kRouteRing)
            CHECK(SectionOfSlot(slot) == 0);
        for (std::uint32_t slot : kRouteMain)
            CHECK(SectionOfSlot(slot) == 1);
        CHECK(SectionOfSlot(SLOT_ATALALARION) == 1);
        for (std::uint32_t slot = SLOT_DEFENDER_FIRST; slot <= SLOT_DEFENDER_LAST; ++slot)
            CHECK(SectionOfSlot(slot) == 1);
        BossStates states{};
        CHECK(!SectionDone(states, 0) && !SectionDone(states, 1));
        states[SLOT_WEAVER] = kDone;
        CHECK(SectionDone(states, 0) && !SectionDone(states, 1));   // rule 143: each stands alone
        states[SLOT_SHADE] = kDone;
        CHECK(SectionDone(states, 1));
    }

    void TestSlices()
    {
        std::vector<IdSlice> const spells{ kSpellsDreamscythe, kSpellsWeaver, kSpellsPair, kSpellsJammalan,
            kSpellsAvatar, kSpellsShade, kSpellsShadeHardMode, kSpellsAtalalarion, kSpellsDefenders,
            kSpellsAtalHardMode, kSpellsShared, kSpellsInstance, kSpellsSpare };
        std::vector<IdSlice> const creatures{ kCreaturesS0, kCreaturesDreamscythe, kCreaturesWeaver, kCreaturesPair,
            kCreaturesJammalan, kCreaturesAvatar, kCreaturesShade, kCreaturesShadeHardMode, kCreaturesAtalalarion,
            kCreaturesAtalHardMode, kCreaturesDefenders, kCreaturesQuests, kCreaturesHeroicClones, kCreaturesSpare };
        std::vector<IdSlice> const tags{ kDrillTagsShared, kDrillTagsDreamscythe, kDrillTagsWeaver, kDrillTagsPair,
            kDrillTagsJammalan, kDrillTagsAvatar, kDrillTagsShade, kDrillTagsShadeHardMode, kDrillTagsAtalalarion,
            kDrillTagsAtalHardMode, kDrillTagsDefenders, kDrillTagsSpare };
        auto const tiles = [](std::vector<IdSlice> const& slices, IdSlice const& whole)
        {
            std::uint32_t next = whole.first;
            for (IdSlice const& s : slices)
            {
                if (s.first != next || s.last < s.first)
                    return false;
                next = s.last + 1;
            }
            return next == whole.last + 1;
        };
        CHECK(tiles(spells, kSpellsReservation));
        CHECK(tiles(creatures, kCreaturesReservation));
        CHECK(tiles(tags, kDrillTagBlock));
        CHECK(kGameObjectsAvatar.Contains(GO_AVATAR_FOCUS));
        CHECK(kGameObjectsAtalalarion.first == GO_SEAL_LIGHT_FIRST
            && kGameObjectsAtalalarion.last == GO_SEAL_LIGHT_LAST);
        CHECK(kGameObjectsShadeHardMode.Contains(GO_FONT_TWIN));
        CHECK(kGameObjectsReservation.first == 301620 && kGameObjectsReservation.last == 301649);
        // R-1 ruling 3 C: the lair's map-109 copies of the entries shared with map 0
        CHECK(kCreaturesHeroicClones.Contains(NPC_MUMMIFIED_ATALAI_CLONE)
            && kCreaturesHeroicClones.Contains(NPC_ATALAI_PRIEST_CLONE));
        CHECK(NPC_MUMMIFIED_ATALAI_CLONE == 302225 && NPC_ATALAI_PRIEST_CLONE == 302226);
    }

    void TestPuzzle()
    {
        CHECK((kStatueOrder == std::array<std::uint32_t, kStatueCount>{ { 2, 5, 3, 1, 4, 6 } }));
        CHECK(NextStatue(0) == 2 && NextStatue(5) == 6 && NextStatue(6) == 0);
        CHECK(!StatueLit(2, 0) && StatueLit(2, 1) && !StatueLit(5, 1));
        std::uint32_t const all = 0x3F;
        // Guarded: the Defender of statue 2 lives.
        CHECK(UseStatue(2, all & ~0x2u, 0, false, false, ArmCheck::Ok) == StatueUse::Guarded);
        CHECK(!StatueSelectable(2, all & ~0x2u, 0));
        // Bots never light a statue.
        CHECK(UseStatue(2, all, 0, true, false, ArmCheck::Ok) == StatueUse::Bot);
        // The order, a wrong statue, a lit one.
        std::uint32_t step = 0;
        for (std::uint32_t i = 0; i < kStatueCount; ++i)
        {
            std::uint32_t const want = kStatueOrder[i];
            for (std::uint32_t other = 1; other <= kStatueCount; ++other)
                if (other != want && !StatueLit(other, step))
                    CHECK(UseStatue(other, all, step, false, false, ArmCheck::Ok) == StatueUse::Wrong);
            StatueUse const use = UseStatue(want, all, step, false, false, ArmCheck::Ok);
            CHECK(use == StatueUse::Right);
            step = StepAfter(use, step);
            CHECK(step == i + 1);
            CHECK(UseStatue(want, all, step, false, false, ArmCheck::Ok) == StatueUse::AlreadyLit
                || step == kStatueCount);
            CHECK(!StatueSelectable(want, all, step));
        }
        CHECK(UseStatue(6, all, kStatueCount, false, true, ArmCheck::Ok) == StatueUse::Done);
        // The sixth on heroic arms (Ok), waits (in combat, fighting, a bot), or lights plain (DONE, armed).
        CHECK(UseStatue(6, all, 5, false, true, ArmCheck::Ok) == StatueUse::RightArms);
        CHECK(UseStatue(6, all, 5, false, true, ArmCheck::InCombat) == StatueUse::Busy);
        CHECK(UseStatue(6, all, 5, false, true, ArmCheck::Fighting) == StatueUse::Busy);
        CHECK(UseStatue(6, all, 5, false, true, ArmCheck::Done) == StatueUse::Right);
        CHECK(UseStatue(6, all, 5, false, true, ArmCheck::AlreadyArmed) == StatueUse::Right);
        CHECK(UseStatue(6, all, 5, false, false, ArmCheck::NotHeroic) == StatueUse::Right);
        CHECK(StepAfter(StatueUse::RightArms, 5) == 6 && StepAfter(StatueUse::Busy, 5) == 5);
        CHECK(StepAfter(StatueUse::Wrong, 3) == 3);
        // SanitizeStep: never past a living Defender in puzzle order.
        CHECK(SanitizeStep(6, all) == 6 && SanitizeStep(9, all) == 6);
        CHECK(SanitizeStep(6, all & ~0x2u) == 0);      // statue 2 is the first in the order
        CHECK(SanitizeStep(6, all & ~0x20u) == 5);     // statue 6 is the last
        CHECK(SanitizeStep(3, 0x2u | 0x10u | 0x4u) == 3);
    }

    void TestHardModes()
    {
        // The Wardens Return (the sixth statue).
        CHECK(AtalHardModeArmCheck(true, kNotStarted, false, false, false) == ArmCheck::Ok);
        CHECK(AtalHardModeArmCheck(false, kNotStarted, false, false, false) == ArmCheck::NotHeroic);
        CHECK(AtalHardModeArmCheck(true, kNotStarted, false, true, false) == ArmCheck::Bot);
        CHECK(AtalHardModeArmCheck(true, kNotStarted, false, false, true) == ArmCheck::InCombat);
        CHECK(AtalHardModeArmCheck(true, kInProgress, false, false, false) == ArmCheck::Fighting);
        CHECK(AtalHardModeArmCheck(true, kDone, false, false, false) == ArmCheck::Done);
        CHECK(AtalHardModeArmCheck(true, kNotStarted, true, false, false) == ArmCheck::AlreadyArmed);
        CHECK(GmAtalHardModeAllowed(true, kNotStarted, 1) && !GmAtalHardModeAllowed(false, kNotStarted, 1));
        CHECK(!GmAtalHardModeAllowed(true, kInProgress, 1) && !GmAtalHardModeAllowed(true, kDone, 1));
        // Wake the Dreamer (the font).
        CHECK(ShadeHardModeCheck(true, kNotStarted, false, false) == ArmCheck::Ok);
        CHECK(ShadeHardModeCheck(false, kNotStarted, false, false) == ArmCheck::NotHeroic);
        CHECK(ShadeHardModeCheck(true, kNotStarted, true, false) == ArmCheck::Bot);
        CHECK(ShadeHardModeCheck(true, kNotStarted, false, true) == ArmCheck::InCombat);
        CHECK(ShadeHardModeCheck(true, kInProgress, false, false) == ArmCheck::Fighting);
        CHECK(ShadeHardModeCheck(true, kDone, false, false) == ArmCheck::Done);
        CHECK(ShadeHardModeOpen(true, kNotStarted) && !ShadeHardModeOpen(false, kNotStarted));
        CHECK(!ShadeHardModeOpen(true, kDone) && !ShadeHardModeOpen(true, kInProgress));
        CHECK(GmShadeHardModeAllowed(true, kNotStarted, 1) && !GmShadeHardModeAllowed(false, kNotStarted, 1));
        // The pull and the loot bit (rule 1).
        CHECK(HardModePull(true, true) && !HardModePull(false, true) && !HardModePull(true, false));
        CHECK(HardModeLootLit(true, kInProgress) && !HardModeLootLit(false, kInProgress));
        // The gate, the Idol, the stock answers.
        CHECK(!ShadeSelectable(kNotStarted) && !ShadeSelectable(kInProgress) && ShadeSelectable(kDone));
        CHECK(IdolDue(kDone, false, true) && !IdolDue(kDone, true, true) && !IdolDue(kDone, false, false));
        CHECK(!IdolDue(kNotStarted, false, true));
        CHECK(StockEncounterValue(kDone) == kDone && StockEncounterValue(kInProgress) != kDone);
    }

    void TestSaveRoundTrip()
    {
        SunkSave s;
        for (std::uint32_t i = 0; i < kBossCount; ++i)
            s.states[i] = i == SLOT_UNUSED ? kNotStarted : ((i % 2) ? kDone : kNotStarted);
        for (std::uint32_t i = SLOT_DEFENDER_FIRST; i <= SLOT_DEFENDER_LAST; ++i)
            s.states[i] = kDone;
        s.states[SLOT_SHADE] = kNotStarted;
        s.states[SLOT_ATALALARION] = kNotStarted;
        s.statueStep = 4;
        s.shadeHmArmed = 1;
        s.shadeHmArmer = 77;
        s.atalHmArmed = 1;
        s.atalHmArmer = 88;
        std::string const text = FormatSunkSave(s);
        CHECK(text.rfind("S T R R ", 0) == 0);
        SunkSave back;
        CHECK(ParseSunkSave(text, back, true));
        CHECK(!back.legacy);
        CHECK(back.states == s.states);
        CHECK(back.statueStep == 4 && back.shadeHmArmed == 1 && back.shadeHmArmer == 77);
        CHECK(back.atalHmArmed == 1 && back.atalHmArmer == 88);
        // On normal the flags never load.
        CHECK(ParseSunkSave(text, back, false));
        CHECK(back.shadeHmArmed == 0 && back.shadeHmArmer == 0 && back.atalHmArmed == 0 && back.atalHmArmer == 0);
        // A killed boss ends his flag; a step past a living Defender is cut.
        s.states[SLOT_SHADE] = kDone;
        s.states[SLOT_DEFENDER_FIRST + 4] = kNotStarted;   // statue 5, the second in the order
        CHECK(ParseSunkSave(FormatSunkSave(s), back, true));
        CHECK(back.shadeHmArmed == 0 && back.atalHmArmed == 1 && back.statueStep == 1);
        CHECK(!ParseSunkSave("", back, true));
        CHECK(!ParseSunkSave("X Y Z 1 2 3", back, true));
    }

    void TestEverySlotReload()
    {
        for (std::uint32_t slot = 0; slot < kBossCount; ++slot)
            for (std::uint32_t state : { kNotStarted, kDone })
            {
                SunkSave s;
                s.states[slot] = state;
                SunkSave back;
                CHECK(ParseSunkSave(FormatSunkSave(s), back, true));
                CHECK(back.states[slot] == (slot == SLOT_UNUSED ? kNotStarted : state));
            }
        // IN_PROGRESS, FAIL and SPECIAL load as NOT_STARTED (DungeonKit::SanitizeLoadedState).
        for (std::uint32_t state : { kInProgress, kFail, kSpecial })
        {
            SunkSave s;
            s.states[SLOT_SHADE] = state;
            SunkSave back;
            CHECK(ParseSunkSave(FormatSunkSave(s), back, true));
            CHECK(back.states[SLOT_SHADE] == kNotStarted);
        }
    }

    void TestStockSave()
    {
        // "S T R e0 e1 e2 phase killed": Atal'alarion, Jammal'an, the Hakkar event, the statue phase, the Defenders.
        SunkSave back;
        CHECK(ParseSunkSave("S T R 3 3 3 6 6", back, true));
        CHECK(back.legacy);
        CHECK(back.states[SLOT_ATALALARION] == kDone && back.states[SLOT_JAMMALAN] == kDone);
        CHECK(back.states[SLOT_AVATAR] == kDone);
        for (std::uint32_t slot = SLOT_DEFENDER_FIRST; slot <= SLOT_DEFENDER_LAST; ++slot)
            CHECK(back.states[slot] == kDone);
        CHECK(back.statueStep == kStatueCount);
        CHECK(ParseSunkSave("S T R 0 1 0 3 2", back, true));
        CHECK(back.legacy && back.states[SLOT_ATALALARION] == kNotStarted && back.states[SLOT_JAMMALAN] == kNotStarted);
        CHECK(back.statueStep == 0 && back.states[SLOT_DEFENDER_FIRST] == kNotStarted);
        CHECK(!ParseSunkSave("S T R 3 3", back, true));    // short of its five numbers: a fresh instance
        CHECK(std::string(kStockSaveHeader) == "STR" && std::string(kSaveHeader) == "STRR" && kStockSaveFields == 5);
    }

    void TestSeedAndDoneStaysDone()
    {
        BossStates states{};
        std::uint32_t const seeded = SeedFromCompletedMask(states, 0x1FF);
        CHECK(seeded == (0x1FFu & ~(1u << SLOT_UNUSED)));
        CHECK(states[SLOT_UNUSED] == kNotStarted && states[SLOT_SHADE] == kDone);
        CHECK(states[SLOT_DEFENDER_FIRST] == kNotStarted);  // no bit: the Defenders are never seeded
        CHECK(SeedFromCompletedMask(states, 0x1FF) == 0);
        CHECK(!BossStateChangeAllowed(kDone, kNotStarted, false));
        CHECK(!BossStateChangeAllowed(kDone, kInProgress, false));
        CHECK(BossStateChangeAllowed(kDone, kNotStarted, true));
        CHECK(BossStateChangeAllowed(kNotStarted, kInProgress, false));
        CHECK(BossStateChangeAllowed(kInProgress, kDone, false));
        CHECK(SettledSlotState(DungeonKit::State::ToBeDecided) == kNotStarted);
        CHECK(SettledSlotState(kDone) == kDone);
        CHECK(DefendersDeadMask(states) == 0);
        states[SLOT_DEFENDER_FIRST + 2] = kDone;
        CHECK(DefendersDeadMask(states) == 0x4u && CountBits(0x3Fu) == 6);
    }

    void TestRooms()
    {
        for (std::uint32_t slot = 0; slot < kBossCount; ++slot)
        {
            if (slot == SLOT_UNUSED)
                continue;
            Point3 const at = BossSpot(slot);
            CHECK(ArenaFor(slot).Contains(at.XY(), at.z));
        }
        CHECK(DreamscytheArena().Contains(kMistLine.XY(), kMistLine.z));
        CHECK(DreamscytheArena().Contains(kRunwayBend.XY(), kRunwayBend.z));
        CHECK(DreamscytheArena().Contains(kStairBTop.XY(), kStairBTop.z));     // a cast-out player stays in the fight
        CHECK(PairArena().Contains(kPairSpot.XY(), kPairSpot.z));
        CHECK(ShadeArena().Contains(kEssenceFont.XY(), kEssenceFont.z));
        CHECK(AvatarArena().Contains(kAvatarFocus.XY(), kAvatarFocus.z));
        CHECK(PitArena().Contains(kIdolStock.XY(), kIdolStock.z));
        CHECK(PitArena().Contains(kAtalalarionSpawn.XY(), kAtalalarionSpawn.z));
        for (std::uint32_t statue = 1; statue <= kStatueCount; ++statue)
        {
            Point3 const& spot = kDefenderSpots[statue - 1];
            CHECK(LedgeArena(statue).Contains(spot.XY(), spot.z));
            CHECK(!PitArena().Contains(spot.XY(), spot.z));
        }
        // The ring rooms never reach the lower levels.
        CHECK(!DreamscytheArena().Contains(kJammalanSpawn.XY(), kJammalanSpawn.z));
        CHECK(!WeaverArena().Contains(kAvatarFocus.XY(), kAvatarFocus.z));
    }

    // R-1 GA-m11: ArenaFor(SLOT_JAMMALAN) is the lair less the kept packs' pocket (three boxes), and FloorPolygon reads
    // nothing from a room of several parts.
    void TestLairArena()
    {
        Arena const lair = ArenaFor(SLOT_JAMMALAN);
        CHECK(lair.regions.size() == 3);
        CHECK(SoleFloorPolygon(lair).empty());
        CHECK(SoleFloorPolygon(ShadeArena()).size() == 4);
        CHECK(SoleFloorPolygon(Arena()).empty());
        CHECK(lair.Contains(kJammalanSpawn.XY(), kJammalanSpawn.z) && lair.Contains(kOgomSpawn.XY(), kOgomSpawn.z));
        // The kept packs P030, P032 and P038 (navmesh creatures.tsv, z -90.83) and 2 yd round each stay out.
        std::array<Vec2, 9> const packs{ {
            { -448.423f, -91.5326f }, { -448.944f, -93.9112f }, { -457.172f, -90.0466f }, { -457.244f, -97.7436f },
            { -450.099f, -74.562f }, { -449.994f, -79.4681f },
            { -442.985f, -53.7109f }, { -449.691f, -55.0559f }, { -447.073f, -52.2468f },
        } };
        for (Vec2 const& p : packs)
        {
            CHECK(!lair.Contains(p, -90.83f));
            CHECK(p.x < kLairPocketX1 - 2.f && p.x > kLairPocketX0 + 2.f && p.y > kLairPocketY0 + 2.f);
        }
        // The east corridor and the south part are floor; the cut is inside the old box (rule 147 holds).
        CHECK(lair.Contains({ -480.f, -110.f }, -90.83f) && lair.Contains({ -490.f, -60.f }, -90.83f));
        CHECK(lair.Contains({ -450.f, -115.f }, -90.83f));
        Arena const box(Box(-520.f, -417.f, -128.f, -43.f, kLairZMin, kLairZMax));
        for (float x = -519.5f; x < -417.f; x += 1.5f)
            for (float y = -127.5f; y < -43.f; y += 1.5f)
                if (lair.Contains({ x, y }, -90.83f))
                    CHECK(box.Contains({ x, y }, -90.83f));
    }

    // GM-1 (HANDOFF section 10): the font is clickable on heroic exactly while the hard mode can be armed.
    void TestFontInteract()
    {
        CHECK(FontInteractOpen(true, kNotStarted));
        CHECK(!FontInteractOpen(true, kInProgress));        // closed during his fight (DATA_SHADE_HM_OPEN's rule)
        CHECK(FontInteractOpen(true, DungeonKit::State::ToBeDecided));
        CHECK(!FontInteractOpen(true, kDone));
        CHECK(!FontInteractOpen(false, kNotStarted) && !FontInteractOpen(false, kDone));
        // the font is clickable exactly when the option can show (F-1d's gossip reads DATA_SHADE_HM_OPEN)
        for (std::uint32_t s : { kNotStarted, kInProgress, kDone, std::uint32_t(DungeonKit::State::ToBeDecided) })
            for (bool heroic : { false, true })
                CHECK(FontInteractOpen(heroic, s) == ShadeHardModeOpen(heroic, s));
    }

    void TestHealth()
    {
        auto const built = [](std::uint32_t base, float mod)
        {
            return std::ceil(double(base) * double(mod) - 1e-6);
        };
        auto const near = [](double built, std::uint32_t want)
        {
            return built >= double(want) && built <= double(want) + 5.0;
        };
        CHECK(near(built(kBaseHealthWarrior50, HealthModifier::kDreamscythe), Health::kDreamscythe.normal));
        CHECK(near(built(kBaseHealthWarrior50, HealthModifier::kWeaver), Health::kWeaver.normal));
        CHECK(near(built(kBaseHealthWarrior50, HealthModifier::kMorphaz), Health::kPairPool.normal));
        CHECK(near(built(kBaseHealthWarrior50, HealthModifier::kHazzas), Health::kPairPool.normal));
        CHECK(near(built(kBaseHealthPaladin50, HealthModifier::kJammalan), Health::kJammalanOgomEach.normal));
        CHECK(near(built(kBaseHealthPaladin49, HealthModifier::kOgom), Health::kJammalanOgomEach.normal));
        CHECK(near(built(kBaseHealthWarrior50, HealthModifier::kAvatar), Health::kAvatar.normal));
        CHECK(near(built(kBaseHealthWarrior50, HealthModifier::kShade), Health::kShade.normal));
        CHECK(near(built(kBaseHealthWarrior49, HealthModifier::kAtalalarion), Health::kAtalalarion.normal));
        CHECK(near(built(kBaseHealthWarrior49, HealthModifier::kDefenderWarrior), Health::kStatueDefender.normal));
        CHECK(near(built(kBaseHealthPaladin49, HealthModifier::kDefenderPaladin), Health::kStatueDefender.normal));
        CHECK(near(built(kBaseHealthMage49, HealthModifier::kDefenderMage), Health::kStatueDefender.normal));
        // Hard modes at least their heroic (memory rule: hard mode >= heroic on every value).
        CHECK(Health::kShadeHardMode >= Health::kShade.heroic);
        CHECK(Health::kAtalHardMode >= Health::kAtalalarion.heroic);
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
                std::size_t const call = body.find("SunkenTempleRework::NoAssist(me);", update);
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
        for (char const* file : kHardModeFiles)
            CHECK(std::filesystem::exists(dir / file));
        // Every bound ScriptName has one struct and one registration (one AI for the six Defenders).
        std::string all;
        for (char const* file : kBossFiles)
            all += ReadFile(dir / file);
        std::set<std::string> names;
        for (ScriptBinding const& b : kScriptBindings)
            names.insert(b.scriptName);
        for (std::string const& name : names)
        {
            CHECK(Count(all, "\nstruct " + name + " : public ") == 1);
            CHECK(Count(all, "RegisterDungeonReworkCreatureAI(" + name + ", SunkenTempleRework::kInstanceScriptName)")
                == 1);
        }
        CHECK(names.size() == 10);
        std::string const font = ReadFile(dir / "go_essence_font_wake.cpp");
        CHECK(Count(font, std::string("RegisterDungeonReworkGameObjectAI(") + kEssenceFontScriptName
            + ", SunkenTempleRework::kInstanceScriptName)") == 1);
    }

    void TestInstanceSource()
    {
        std::string const text = ReadFile(SourceDir() / "instance_sunken_temple_rework.cpp");
        CHECK(!text.empty());
        CHECK(Count(text, "InstanceMapScript(kInstanceScriptName, MAP_SUNKEN_TEMPLE)") == 1);
        CHECK(Count(text, "SetBossNumber(kBossCount)") == 1);
        CHECK(Count(text, "SetHeaders(kSaveHeader)") == 1);
        CHECK(Count(text, "RegisterBossSpawn(spawn.guid, spawn.slot)") == 1);
        CHECK(Count(text, "BossStateChangeAllowed(before, uint32(state), _gmSlotWrite)") == 1);
        CHECK(Count(text, "ParseSunkSave(in, save, Heroic())") == 1);
        CHECK(Count(text, "SeedFromCompletedMask(states, GetCompletedEncounterMask())") == 1);
        CHECK(Count(text, "SanitizeStep(_statueStep, DefendersMask())") == 1);
        // The Avatar is summoned: never ObjectData (cpp-scripts.md).
        CHECK(Count(text, "{ NPC_AVATAR_OF_HAKKAR,") == 0);
        // Encounter 488's credit at slot 3 DONE (rule 149) and the Shade's gate (rule 144).
        CHECK(Count(text, "DungeonKit::CreditEncounterBySpell(instance, SPELL_JAMMALAN_CREDIT, source, kLogDungeon,")
            == 1);
        CHECK(Count(text, "bool const selectable = ShadeSelectable(Slot(SLOT_JAMMALAN));") == 1);
        // The statues: the relay, the rules, the punishment, the arming.
        CHECK(Count(text, "instance->SetGuidData(DATA_STATUE_USE_BASE + statue, player->GetGUID());") == 1);
        CHECK(Count(text, "UseStatue(statue, DefendersMask(), _statueStep, bot, Heroic(), arm)") == 1);
        CHECK(Count(text, "go->CastSpell(player, StatuePunishment(statue));") == 1);
        CHECK(Count(text, "RegisterDungeonReworkGameObjectAI(go_sunk_atalai_statue, kInstanceScriptName);") == 1);
        CHECK(Count(text, "if (reportUse || !player)") == 1);
        // The hard modes: the instance re-checks the font, decides the pulls, lights the loot bit, writes the kills.
        CHECK(Count(text, "ShadeHardModeCheck(Heroic(), Slot(SLOT_SHADE), bot, player && player->IsInCombat())") == 1);
        CHECK(Count(text, "_shadeHmPull = HardModePull(Heroic(), _shadeHmArmed != 0);") == 1);
        CHECK(Count(text, "_atalHmPull = HardModePull(Heroic(), _atalHmArmed != 0);") == 1);
        CHECK(Count(text, "SetBossState(SLOT_HM_SHADE, DONE);") == 1);
        CHECK(Count(text, "SetBossState(SLOT_HM_ATALALARION, DONE);") == 1);
        CHECK(Count(text, "DungeonKit::SetHardModeLoot(") == 1);
        // The Idol where he fell (rule 161).
        CHECK(Count(text, "IdolDue(Slot(SLOT_ATALALARION), IdolPresent(),") == 1);
        CHECK(Count(text, "SummonGameObject(GO_IDOL_OF_HAKKAR,") == 1);
        // The flags the stock gate set (FS flag 11).
        CHECK(Count(text, "case NPC_ATALAI_DEATHWALKER:") == 1 && Count(text, "case NPC_ATALAI_HIGH_PRIEST:") == 1);
        // R-1 FW M1: the lair's Atal'ai Priest (stock entry and its map-109 copy) is cleared too, in the same case
        {
            std::size_t const c = text.find("case NPC_ATALAI_DEATHWALKER:");
            std::size_t const clear = text.find("ClearImmuneToPc(creature);", c);
            CHECK(text.find("case NPC_ATALAI_PRIEST:", c) < clear);
            CHECK(text.find("case NPC_ATALAI_PRIEST_CLONE:", c) < clear);
        }
        // GM-1: the font's click on heroic while the Shade is not DONE, at every rebuild point
        for (char const* call : { "RefreshFont(go, \"create\");", "RefreshFont(nullptr, \"settle\");",
            "RefreshFont(nullptr, \"watch\");", "RefreshFont(nullptr, \"shade-state\");",
            "RefreshFont(nullptr, \"gm-reset\");" })
            CHECK(Count(text, call) == 1);
        CHECK(Count(text, "bool const open = FontInteractOpen(Heroic(), Slot(SLOT_SHADE));") == 1);
        CHECK(Count(text, "font->RemoveGameObjectFlag(GO_FLAG_INTERACT_COND);") == 1);
        CHECK(Count(text, "font->SetGameObjectFlag(GO_FLAG_INTERACT_COND);") == 1);
        // R-1 FW nit 2: one log line for the arming statue use
        CHECK(Count(text, "if (use != StatueUse::RightArms)") == 1);
        // The inert stock spell scripts, under their stock names, with internal linkage.
        CHECK(Count(text, "RegisterSpellScript(spell_temple_of_atal_hakkar_hex_of_jammal_an_aura);") == 1);
        CHECK(Count(text, "RegisterSpellScript(spell_temple_of_atal_hakkar_awaken_the_soulflayer);") == 1);
        CHECK(Count(text, "PreventHitDefaultEffect(effIndex);") == 1);
        CHECK(Count(text, "AddSC_instance_sunken_temple()") == 0);    // the stock one is never registered here
        // The stock files stay as they are (section 3.1): their names are the ones this script takes over.
        std::filesystem::path const stock = SourceDir().parent_path().parent_path().parent_path().parent_path()
            / "src" / "server" / "scripts" / "EasternKingdoms" / "SunkenTemple" / "instance_sunken_temple.cpp";
        std::string const stockText = ReadFile(stock);
        CHECK(Count(stockText, "InstanceMapScript(\"instance_sunken_temple\", MAP_SUNKEN_TEMPLE)") == 1);
        CHECK(Count(stockText, "SetHeaders(DataHeader);") == 1);
        CHECK(Count(stockText, "SetBossNumber(") == 0);     // the stock save has no boss states
        CHECK(Count(stockText, "RegisterSpellScript(spell_temple_of_atal_hakkar_hex_of_jammal_an_aura);") == 1);
        CHECK(Count(stockText, "RegisterSpellScript(spell_temple_of_atal_hakkar_awaken_the_soulflayer);") == 1);
        CHECK(Count(stockText, "data >> _defendersKilled;") == 1);
        std::string const stockHeader = ReadFile(stock.parent_path() / "sunken_temple.h");
        CHECK(Count(stockHeader, "#define DataHeader \"STR\"") == 1);

        std::string const loader = ReadFile(SourceDir().parent_path() / "dungeon_bosses_loader.cpp");
        for (char const* call : { "    AddSC_instance_sunken_temple_rework();",
            "    AddSC_dungeon_bosses_sunk_commandscript();", "    AddSC_boss_dreamscythe_rework();",
            "    AddSC_boss_weaver_rework();", "    AddSC_boss_morphaz_hazzas_rework();",
            "    AddSC_boss_jammalan_ogom_rework();", "    AddSC_boss_avatar_of_hakkar_rework();",
            "    AddSC_boss_shade_of_eranikus_rework();", "    AddSC_shade_of_eranikus_hard_mode_rework();",
            "    AddSC_go_essence_font_wake_rework();", "    AddSC_boss_atalalarion_rework();",
            "    AddSC_atalalarion_hard_mode_rework();", "    AddSC_defenders_sunken_temple_rework();" })
            CHECK(Count(loader, call) == 1);
        std::string const command = ReadFile(SourceDir() / "SunkenTempleTestCommand.cpp");
        CHECK(Count(command, "shell.mapId = kMapSunkenTemple;") == 1);
        for (char const* key : { "\"status\"", "\"statues\"", "\"boss\"", "\"go\"", "\"where\"", "\"slot\"",
            "\"reset\"" })
            CHECK(Count(command, std::string("SunkenTempleTest::RegisterBoss(") + key) == 1);
    }
}

int main()
{
    TestSlotsAndIds();
    TestSections();
    TestSlices();
    TestPuzzle();
    TestHardModes();
    TestSaveRoundTrip();
    TestEverySlotReload();
    TestStockSave();
    TestSeedAndDoneStaysDone();
    TestRooms();
    TestLairArena();
    TestFontInteract();
    TestHealth();
    TestNoAssistInEveryBossFile();
    TestInstanceSource();
    return Report("sunk_test");
}
