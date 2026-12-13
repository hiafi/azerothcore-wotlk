// Host tests for RazorfenDownsRework.h (WP-S0, the Razorfen Downs skeleton; handoff section 3.2): the slots in
// DungeonEncounter bit order, the ids and slices, the stock data namespace, the gong's one ring, the fires and the
// brazier, the rare, the end NPC and the hard mode rules, both save strings ("RFDR" and the stock "RFD <gong>
// <fires>"), every slot through a reload, the completed-mask seed, DONE stays DONE, the rooms, the health against the
// HealthModifier, every boss file's NoAssist call (rule 29), the instance's source and the loader lines.
#include "../src/RazorfenDowns/RazorfenDownsRework.h"
#include "check.h"
#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <string>

using namespace RazorfenDownsRework;

namespace
{
    std::uint32_t constexpr kNotStarted = DungeonKit::State::NotStarted;
    std::uint32_t constexpr kInProgress = DungeonKit::State::InProgress;
    std::uint32_t constexpr kFail = DungeonKit::State::Fail;
    std::uint32_t constexpr kDone = DungeonKit::State::Done;
    std::uint32_t constexpr kSpecial = DungeonKit::State::Special;

    std::filesystem::path SourceDir()
    {
        return std::filesystem::path(__FILE__).parent_path().parent_path() / "src" / "RazorfenDowns";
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
        CHECK(kMapRazorfenDowns == 129);
        CHECK(std::string(kInstanceScriptName) == "instance_razorfen_downs");
        CHECK(std::string(kTestCommand) == "dbtest rfd");
        CHECK(std::string(kLogDungeon) == "razorfen-downs-build");
        CHECK(kBossCount == 5);
        // DungeonEncounter bit order (FACTS-STOCK 9); the Idol takes the free bit 4.
        CHECK(SLOT_TUTENKASH == 0 && SLOT_MORDRESH == 1 && SLOT_GLUTTON == 2 && SLOT_AMNENNAR == 3);
        CHECK(SLOT_IDOL == 4);
        CHECK(kEncounterNormal[SLOT_TUTENKASH] == 434 && kEncounterNormal[SLOT_AMNENNAR] == 437);
        CHECK(kEncounterNormal[SLOT_IDOL] == 1179 && kEncounterIdol == 1179);
        CHECK(kEncounterHeroicLast - kEncounterHeroicFirst + 1 == kBossCount);
        CHECK(kLfgNormal == 20 && kLfgHeroic == 337 && kMapDifficultyHeroic == 1017);
        std::set<std::string> keys(kBossKeys.begin(), kBossKeys.end());
        CHECK(keys.size() == kBossCount);
        CHECK(keys.count(kRagglesnoutKey) == 0 && keys.count(kLongColdKey) == 0 && keys.count(kPhylacteryKey) == 0);
        // The route order visits every slot once, the Idol first and Amnennar last.
        std::set<std::uint32_t> route(kRouteOrder.begin(), kRouteOrder.end());
        CHECK(route.size() == kBossCount && kRouteOrder.front() == SLOT_IDOL && kRouteOrder.back() == SLOT_AMNENNAR);
        // Stock data ids keep their meaning (rule 113); the build's start at 100, the GM's at 190.
        CHECK(DATA_GONG == 148917 && DATA_FIRES == 152097 && GO_GONG == 148917 && GO_BELNISTRASZS_BRAZIER == 152097);
        CHECK(DATA_LONG_COLD_ARMED == 100 && DATA_RAGGLESNOUT_ROLL == 101 && DATA_RAGGLESNOUT_KILLED == 106);
        CHECK(DATA_GM_SLOT == 190 && DATA_GM_FIRES == 196);
        CHECK(IsIdolFire(151951) && IsIdolFire(151952) && IsIdolFire(151973));
        CHECK(!IsIdolFire(GO_BELNISTRASZS_BRAZIER) && !IsIdolFire(GO_GONG));
        CHECK(kGameObjectsReservation.Contains(GO_COLDBRINGERS_PHYLACTERY));
        CHECK(kCreaturesQuests.Contains(NPC_ENTRANCE_NPC) && kCreaturesQuests.Contains(NPC_END_NPC));
        CHECK(kCreaturesGlutton.Contains(NPC_CORPSE_FIRST) && kCreaturesGlutton.Contains(NPC_CORPSE_LAST));
        CHECK(NPC_CORPSE_LAST - NPC_CORPSE_FIRST + 1 == kGluttonCorpses.size());
        CHECK(kImmunityBoss == 1977 && kImmunityBossMask == 1234599078u);
        // Guid data: the spawned slot bosses at base + slot, the rest past them.
        CHECK(kGuidBossBase + kBossCount <= kGuidRagglesnout);
        CHECK(kGuidRagglesnout < kGuidBelnistrasz && kGuidBelnistrasz < kGuidTutenkash);
        // The S0 rev's spawns.
        CHECK(kBossSpawns[0].guid == 87187 && kBossSpawns[1].guid == 87242 && kBossSpawns[2].guid == 87209);
        for (BossSpawn const& spawn : kBossSpawns)
            CHECK(spawn.slot != SLOT_TUTENKASH && spawn.slot != SLOT_IDOL && spawn.slot < kBossCount);
        CHECK(kPhylacterySpawnGuid == GO_COLDBRINGERS_PHYLACTERY * 10);
        CHECK(kRagglesnoutSpawnGuid == 247108 && kBelnistraszSpawnGuid == 87171 && kMalcinSpawnGuid == 13987);
    }

    void TestSlices()
    {
        // The spell slices tile the reservation.
        std::uint32_t next = kSpellsReservation.first;
        for (IdSlice const& slice : kSpellSlices)
        {
            CHECK(slice.first == next);
            next = slice.last + 1;
        }
        CHECK(next == kSpellsReservation.last + 1);
        // The creature slices tile 301970-302019.
        std::array<IdSlice, 10> const creatures{ { kCreaturesIdol, kCreaturesTutenkash, kCreaturesMordresh,
            kCreaturesGlutton, kCreaturesRagglesnout, kCreaturesAmnennar, kCreaturesLongCold, kCreaturesQuests,
            kCreaturesSpare, kCreaturesSpare } };
        next = kCreaturesReservation.first;
        for (std::size_t i = 0; i + 1 < creatures.size(); ++i)
        {
            CHECK(creatures[i].first == next);
            next = creatures[i].last + 1;
        }
        CHECK(next == kCreaturesReservation.last + 1);
        // The drill tag blocks tile 1050-1199.
        std::array<IdSlice, 9> const tags{ { kDrillTagsShared, kDrillTagsIdol, kDrillTagsTutenkash,
            kDrillTagsMordresh, kDrillTagsGlutton, kDrillTagsRagglesnout, kDrillTagsAmnennar, kDrillTagsLongCold,
            kDrillTagsSpare } };
        next = kDrillTagBlock.first;
        for (IdSlice const& t : tags)
        {
            CHECK(t.first == next);
            next = t.last + 1;
        }
        CHECK(next == kDrillTagBlock.last + 1);
        CHECK(kSpellVisualsReservation.first == 94140 && kDisplaysReservation.first == 90400);
    }

    void TestGong()
    {
        // The one ring (section 7 #15 A): 0 -> 1 at the ring (Tuten'kash's summon), 1 -> 3 at his DONE.
        CHECK(GongSelectable(kGongNotRung) && !GongSelectable(kGongRung) && !GongSelectable(kGongDone));
        CHECK(GongWrite(kGongNotRung, kGongRung, kNotStarted, false) == kGongRung);
        CHECK(!GongWrite(kGongRung, kGongRung, kNotStarted, true));
        CHECK(!GongWrite(kGongDone, kGongRung, kDone, false));
        CHECK(GongWrite(kGongRung, kGongDone, kDone, false) == kGongDone);
        CHECK(GongWrite(kGongNotRung, kGongDone, kDone, false) == kGongDone);
        CHECK(!GongWrite(kGongDone, kGongDone, kDone, false));
        // Reopening: refused while he lives, once his slot is DONE or the phase is DONE.
        CHECK(GongWrite(kGongRung, kGongNotRung, kNotStarted, false) == kGongNotRung);
        CHECK(!GongWrite(kGongRung, kGongNotRung, kNotStarted, true));
        CHECK(!GongWrite(kGongRung, kGongNotRung, kDone, false));
        CHECK(!GongWrite(kGongDone, kGongNotRung, kNotStarted, false));
        CHECK(!GongWrite(kGongNotRung, 2, kNotStarted, false));     // no other value
        // A reload: DONE stays, anything else rings again; slot 0 DONE makes it DONE.
        CHECK(LoadedGongPhase(kGongRung, kNotStarted) == kGongNotRung);
        CHECK(LoadedGongPhase(kGongDone, kNotStarted) == kGongDone);
        CHECK(LoadedGongPhase(kGongNotRung, kDone) == kGongDone);
    }

    void TestFiresBrazierRareEndNpc()
    {
        CHECK(FiresValue(kDone) == kDone && FiresValue(kInProgress) == kNotStarted && FiresValue(7) == kNotStarted);
        CHECK(BrazierDue(kDone, false, true));
        CHECK(!BrazierDue(kDone, true, true) && !BrazierDue(kDone, false, false) && !BrazierDue(kInProgress, false,
            true));
        CHECK(kRarePresentPct == 30 && kRareDespawnDelayMs == 1000);
        CHECK(RareHidden(DungeonKit::Roll::Absent) && !RareHidden(DungeonKit::Roll::Present));
        CHECK(!RareHidden(DungeonKit::Roll::Unrolled));
        CHECK(RareDespawnNow(DungeonKit::Roll::Absent, true, false));
        CHECK(!RareDespawnNow(DungeonKit::Roll::Absent, true, true) && !RareDespawnNow(DungeonKit::Roll::Absent,
            false, false));
        CHECK(!RareDespawnNow(DungeonKit::Roll::Present, true, false));
        CHECK(EndNpcDue(kDone, false, true) && !EndNpcDue(kDone, true, true) && !EndNpcDue(kDone, false, false));
        CHECK(!EndNpcDue(kInProgress, false, true) && !EndNpcDue(kNotStarted, false, true));
    }

    void TestLongCold()
    {
        // The Phylactery: heroic, Amnennar neither fighting nor DONE.
        CHECK(PhylacteryOpen(true, kNotStarted) && PhylacteryOpen(true, kFail));
        CHECK(!PhylacteryOpen(false, kNotStarted) && !PhylacteryOpen(true, kInProgress) && !PhylacteryOpen(true,
            kDone));
        // A use arms, a second use undoes; a repeat of the same value is refused.
        CHECK(LongColdArmAllowed(true, kNotStarted, 0, 1) && LongColdArmAllowed(true, kNotStarted, 1, 0));
        CHECK(!LongColdArmAllowed(true, kNotStarted, 1, 1) && !LongColdArmAllowed(true, kNotStarted, 0, 0));
        CHECK(!LongColdArmAllowed(true, kInProgress, 0, 1) && !LongColdArmAllowed(false, kNotStarted, 0, 1));
        // The pull and the loot bit (set at the pull, never in JustDied).
        CHECK(LongColdPull(true, 1) && !LongColdPull(false, 1) && !LongColdPull(true, 0));
        CHECK(LongColdLootLit(true, kInProgress) && !LongColdLootLit(true, kNotStarted));
        CHECK(!LongColdLootLit(false, kInProgress));
        // The GM path: heroic only to arm; never while he fights or once he is DONE.
        CHECK(GmLongColdAllowed(true, kNotStarted, 1) && GmLongColdAllowed(false, kNotStarted, 0));
        CHECK(!GmLongColdAllowed(false, kNotStarted, 1) && !GmLongColdAllowed(true, kInProgress, 0));
        CHECK(!GmLongColdAllowed(true, kDone, 1));
        CHECK(Health::kLongCold >= Health::kAmnennar.heroic);
    }

    void TestSaveRoundTrip()
    {
        RfdSave out;
        out.states = { kDone, kDone, kNotStarted, kNotStarted, kDone };
        out.gong = kGongDone;
        out.fires = kDone;
        out.rareRoll = DungeonKit::Roll::Present;
        out.rareKilled = 1;
        out.longColdArmed = 1;
        out.phylacteryUsed = 1;
        std::string const text = FormatRfdSave(out);
        CHECK(text.rfind("R F D R ", 0) == 0);
        RfdSave in;
        CHECK(ParseRfdSave(text, in, true));
        CHECK(!in.legacy);
        CHECK(in.states == out.states);
        CHECK(in.gong == kGongDone && in.fires == kDone && in.rareRoll == DungeonKit::Roll::Present);
        CHECK(in.rareKilled == 1 && in.longColdArmed == 1 && in.phylacteryUsed == 1);
        // On normal the flag never loads; once Amnennar is DONE neither.
        CHECK(ParseRfdSave(text, in, false) && in.longColdArmed == 0);
        RfdSave dead = out;
        dead.states[SLOT_AMNENNAR] = kDone;
        CHECK(ParseRfdSave(FormatRfdSave(dead), in, true) && in.longColdArmed == 0);
        // A rung gong reloads as 0 (the summons are gone); slot 0 DONE makes it DONE.
        RfdSave rung;
        rung.gong = kGongRung;
        CHECK(ParseRfdSave(FormatRfdSave(rung), in, true) && in.gong == kGongNotRung);
        rung.states[SLOT_TUTENKASH] = kDone;
        CHECK(ParseRfdSave(FormatRfdSave(rung), in, true) && in.gong == kGongDone);
        // The Idol's DONE makes the fires DONE; a stray roll value reads unrolled.
        RfdSave idol;
        idol.states[SLOT_IDOL] = kDone;
        idol.rareRoll = 9;
        CHECK(ParseRfdSave(FormatRfdSave(idol), in, true) && in.fires == kDone);
        CHECK(in.rareRoll == DungeonKit::Roll::Unrolled);
        // A short tail (an older build of this script) reads what is there.
        CHECK(ParseRfdSave("R F D R 3 0 0 0 0", in, true) && in.states[SLOT_TUTENKASH] == kDone);
        CHECK(in.gong == kGongDone && in.longColdArmed == 0);
    }

    void TestEverySlotReload()
    {
        // Every slot in every state: DONE stays DONE, NOT_STARTED stays, the rest load as NOT_STARTED.
        for (std::uint32_t slot = 0; slot < kBossCount; ++slot)
            for (std::uint32_t state : { kNotStarted, kInProgress, kFail, kDone, kSpecial })
            {
                RfdSave s;
                s.states[slot] = state;
                RfdSave in;
                CHECK(ParseRfdSave(FormatRfdSave(s), in, true));
                CHECK(in.states[slot] == (state == kDone ? kDone : kNotStarted));
                for (std::uint32_t other = 0; other < kBossCount; ++other)
                    if (other != slot)
                        CHECK(in.states[other] == kNotStarted);
                CHECK((in.gong == kGongDone) == (slot == SLOT_TUTENKASH && state == kDone));
                CHECK((in.fires == kDone) == (slot == SLOT_IDOL && state == kDone));
            }
    }

    void TestStockSave()
    {
        RfdSave in;
        // The stock "RFD <gong> <fires>": the two values, every boss slot fresh.
        CHECK(ParseRfdSave("RFD 3 3", in, true));
        CHECK(in.legacy && in.gong == kGongDone && in.fires == kDone);
        for (std::uint32_t const st : in.states)
            CHECK(st == kNotStarted);
        CHECK(in.rareRoll == DungeonKit::Roll::Unrolled && in.longColdArmed == 0);
        // A stock rung gong (1) reads 0; the header written with spaces reads the same (stream >> char).
        CHECK(ParseRfdSave("R F D 1 0", in, true) && in.legacy && in.gong == kGongNotRung && in.fires == kNotStarted);
        CHECK(ParseRfdSave("R F D 0 3", in, false) && in.legacy && in.fires == kDone);
        // Too few numbers, an unknown header, empty: a fresh instance.
        CHECK(!ParseRfdSave("RFD 3", in, true));
        CHECK(!ParseRfdSave("BFDR 3 3 3 3 3", in, true));
        CHECK(!ParseRfdSave("", in, true));
        CHECK(!ParseRfdSave("R F D R", in, true));      // our header, no field
        // A legacy load seeds DONE slots from the lockout's mask (the instance does it at Settle).
        BossStates states{};
        CHECK(SeedFromCompletedMask(states, (1u << SLOT_GLUTTON) | (1u << SLOT_AMNENNAR))
            == ((1u << SLOT_GLUTTON) | (1u << SLOT_AMNENNAR)));
        CHECK(states[SLOT_GLUTTON] == kDone && states[SLOT_AMNENNAR] == kDone && states[SLOT_IDOL] == kNotStarted);
        CHECK(SeedFromCompletedMask(states, 1u << SLOT_GLUTTON) == 0);
        CHECK(SeedFromCompletedMask(states, 1u << 7) == 0);     // a bit past the slots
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
        CHECK(in(ArenaFor(SLOT_IDOL), kChannelPoint) && in(ArenaFor(SLOT_IDOL), kBrazierSpot));
        CHECK(in(ArenaFor(SLOT_IDOL), kIdolOven));
        // The wave exits are the room's doorways (section 7 #22 A): at its rim, 15 to 40 yd from the channel point.
        for (Point3 const& exit : kIdolExits)
        {
            float const yd = std::hypot(exit.x - kChannelPoint.x, exit.y - kChannelPoint.y);
            CHECK(yd >= 15.f && yd <= 40.f);
        }
        CHECK(in(ArenaFor(SLOT_TUTENKASH), kWebFightSpot));
        CHECK(in(ArenaFor(SLOT_MORDRESH), kMordreshSpawn) && in(ArenaFor(SLOT_MORDRESH), kMordreshFoot));
        CHECK(in(ArenaFor(SLOT_MORDRESH), kMalcinSpot));
        CHECK(in(ArenaFor(SLOT_GLUTTON), kGluttonSpawn));
        for (Point3 const& corpse : kGluttonCorpses)
            CHECK(in(ArenaFor(SLOT_GLUTTON), corpse));
        CHECK(in(ArenaFor(SLOT_AMNENNAR), kAmnennarSpawn) && in(ArenaFor(SLOT_AMNENNAR), kAmnennarExit));
        CHECK(in(ArenaFor(SLOT_AMNENNAR), kEndNpcSpot));
        CHECK(!in(ArenaFor(SLOT_AMNENNAR), kLanding1) && !in(ArenaFor(SLOT_AMNENNAR), kLanding2));
        CHECK(in(RagglesnoutArena(), kRagglesnoutSpawn) && in(RagglesnoutArena(), kRagglesnoutLeash));
        CHECK(!in(ArenaFor(SLOT_IDOL), kZoneIn) && !in(ArenaFor(SLOT_TUTENKASH), kGong));
        CHECK(ArenaFor(kBossCount).regions.empty());
        // No two rooms overlap at the spots above.
        std::array<Point3, kBossCount> const spots{ { kWebFightSpot, kMordreshFoot, kGluttonSpawn, kAmnennarSpawn,
            kChannelPoint } };
        for (std::uint32_t a = 0; a < kBossCount; ++a)
        {
            CHECK(in(ArenaFor(a), spots[a]));
            CHECK(!in(RagglesnoutArena(), spots[a]));
            for (std::uint32_t b = 0; b < kBossCount; ++b)
                if (a != b)
                    CHECK(!in(ArenaFor(a), spots[b]));
        }
        CHECK(FloorBoundsStrict(SLOT_IDOL) && FloorBoundsStrict(SLOT_AMNENNAR) && !FloorBoundsStrict(SLOT_GLUTTON));
    }

    void TestHealth()
    {
        struct Row
        {
            std::uint32_t base;
            float modifier;
            std::uint32_t target;
        };
        std::array<Row, 6> const rows{ {
            { kBaseHealthWarrior37, HealthModifier::kTutenkash, Health::kTutenkash.normal },
            { kBaseHealthMage37, HealthModifier::kMordresh, Health::kMordresh.normal },
            { kBaseHealthWarrior37, HealthModifier::kGlutton, Health::kGlutton.normal },
            { kBaseHealthPaladin37, HealthModifier::kAmnennar, Health::kAmnennar.normal },
            { kBaseHealthWarrior37, HealthModifier::kPlaguemaw, Health::kPlaguemaw.normal },
            { kBaseHealthMage37, HealthModifier::kRagglesnout, Health::kRagglesnout.normal },
        } };
        for (Row const& r : rows)
        {
            double const built = std::ceil(double(r.base) * double(r.modifier) - 1e-6);
            CHECK(built >= double(r.target) && built <= double(r.target) + 5.0);
        }
        // Section 3.6: heroic over normal; the hard mode over heroic.
        CHECK(Health::kTutenkash.heroic > Health::kTutenkash.normal && Health::kAmnennar.heroic == 205000);
        CHECK(Health::kLongCold == 400000);
        CHECK(kReferenceHeroic.nonTank == 4120 && kReferenceHeroic.tank == 4110);
        CHECK(kBotDpsBasis == 600 && kBossLevel == 37 && kWarnFloorMs >= 1500);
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
                std::size_t const call = body.find("RazorfenDownsRework::NoAssist(me);", update);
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
        all += ReadFile(dir / "go_coldbringers_phylactery.cpp");
        for (ScriptBinding const& b : kScriptBindings)
        {
            CHECK(Count(all, std::string("\nstruct ") + b.scriptName + " : public ") == 1);
            CHECK(Count(all, std::string("RegisterDungeonReworkCreatureAI(") + b.scriptName
                + ", RazorfenDownsRework::kInstanceScriptName)") == 1);
        }
        CHECK(Count(all, std::string("RegisterDungeonReworkGameObjectAI(") + kPhylacteryScriptName
            + ", RazorfenDownsRework::kInstanceScriptName)") == 1);
    }

    void TestInstanceSource()
    {
        std::string const text = ReadFile(SourceDir() / "instance_razorfen_downs_rework.cpp");
        CHECK(!text.empty());
        CHECK(Count(text, "InstanceMapScript(kInstanceScriptName, MAP_RAZORFEN_DOWNS)") == 1);
        CHECK(Count(text, "SetBossNumber(kBossCount)") == 1);
        CHECK(Count(text, "SetHeaders(kSaveHeader)") == 1);
        CHECK(Count(text, "RegisterBossSpawn(spawn.guid, spawn.slot)") == 1);
        CHECK(Count(text, "BossStateChangeAllowed(before, uint32(state), _gmSlotWrite)") == 1);
        CHECK(Count(text, "ParseRfdSave(in, save, Heroic())") == 1);
        CHECK(Count(text, "SeedFromCompletedMask(states, GetCompletedEncounterMask())") == 1);
        // The summons are never ObjectData (cpp-scripts.md): Tuten'kash and Plaguemaw by guid.
        CHECK(Count(text, "{ NPC_TUTENKASH,") == 0 && Count(text, "{ NPC_PLAGUEMAW,") == 0);
        CHECK(Count(text, "_tutenkash = creature->GetGUID();") == 1);
        CHECK(Count(text, "SetGong(kGongRung, \"summon\");") == 1);
        CHECK(Count(text, "SetGong(kGongDone, \"tutenkash\");") == 1);
        // The fires (stock rule) and the brazier with no despawn.
        CHECK(Count(text, "if (_fires == DONE)\n                        go->Delete();") == 1);
        CHECK(Count(text, "kBrazierRotation[3], 0);") == 1);
        CHECK(Count(text, "BrazierDue(Slot(SLOT_IDOL), present, GridLoadedAt(kBrazierSpot))") == 1);
        // The rare, the end NPC and the hard mode.
        CHECK(Count(text, "DungeonKit::RollOnce(this, DATA_RAGGLESNOUT_ROLL, kRarePresentPct)") == 1);
        CHECK(Count(text, "EndNpcDue(Slot(SLOT_AMNENNAR), present, GridLoadedAt(kEndNpcSpot))") == 1);
        CHECK(Count(text, "npc->AI()->DoAction(kActionEndNpcArrive);") == 1);
        CHECK(Count(text, "_longColdPull = LongColdPull(Heroic(), _longColdArmed);") == 1);
        CHECK(Count(text, "DungeonKit::SetHardModeLoot(") == 1);
        CHECK(Count(text, "JustDied(") == 0);
        // R-1-FW M1: the killed flag comes only from D5's JustDied (SetData); a forced despawn runs OnUnitDeath too,
        // so the instance has no OnUnitDeath setter. A GM respawn clears it (user #43 A), as GmReset does.
        CHECK(Count(text, "OnUnitDeath(") == 0);
        CHECK(Count(text, "_rareKilled = 1;") == 1);
        CHECK(Count(text, "if (roll == DungeonKit::Roll::Present)\n                _rareKilled = 0;") == 1);
        CHECK(Count(text, "_rareKilled = 0;") == 3);    // GmRare(Present), GmReset, the member
        std::string const ragglesnout = ReadFile(SourceDir() / "boss_ragglesnout_rework.cpp");
        CHECK(Count(ragglesnout, "SetData(DATA_RAGGLESNOUT_KILLED, 1)") == 1);
        CHECK(Count(text, "AddSC_instance_razorfen_downs()") == 0);    // the stock one is never registered here
        // The stock files stay as they are (section 7 #2): its name is the one this script takes over.
        std::filesystem::path const stock = SourceDir().parent_path().parent_path().parent_path().parent_path()
            / "src" / "server" / "scripts" / "Kalimdor" / "RazorfenDowns" / "instance_razorfen_downs.cpp";
        std::string const stockText = ReadFile(stock);
        CHECK(Count(stockText, "InstanceMapScript(\"instance_razorfen_downs\", MAP_RAZORFEN_DOWNS)") == 1);
        CHECK(Count(stockText, "SetHeaders(DataHeader);") == 1);
        CHECK(Count(stockText, "SetBossNumber(") == 0);     // the stock save has no boss states
        std::string const stockHeader = ReadFile(stock.parent_path() / "razorfen_downs.h");
        CHECK(Count(stockHeader, "#define DataHeader \"RFD\"") == 1);
        CHECK(std::string(kStockSaveHeader) == "RFD");
        CHECK(Count(ReadFile(stock.parent_path() / "razorfen_downs.cpp"), "\"npc_belnistrasz\"") >= 1);

        std::string const loader = ReadFile(SourceDir().parent_path() / "dungeon_bosses_loader.cpp");
        for (char const* call : { "    AddSC_instance_razorfen_downs_rework();",
            "    AddSC_dungeon_bosses_rfd_commandscript();", "    AddSC_boss_the_idol_rework();",
            "    AddSC_boss_tutenkash_rework();", "    AddSC_boss_mordresh_fire_eye_rework();",
            "    AddSC_boss_glutton_rework();", "    AddSC_boss_ragglesnout_rework();",
            "    AddSC_boss_amnennar_the_coldbringer_rework();", "    AddSC_amnennar_hard_mode_rework();",
            "    AddSC_go_coldbringers_phylactery_rework();" })
            CHECK(Count(loader, call) == 1);
        std::string const command = ReadFile(SourceDir() / "RazorfenDownsTestCommand.cpp");
        CHECK(Count(command, "shell.mapId = kMapRazorfenDowns;") == 1);
        for (char const* key : { "\"spawn\"", "\"gong\"", "\"fires\"", "\"rare\"", "\"hardmode\"", "\"go\"",
            "\"where\"", "\"slot\"", "\"reset\"" })
            CHECK(Count(command, std::string("RazorfenDownsTest::RegisterBoss(") + key) == 1);
        std::string const kit = ReadFile(SourceDir() / "RazorfenDownsKit.h");
        CHECK(Count(kit, "#include \"RazorfenDownsClimb.h\"") == 1);
    }
}

int main()
{
    TestSlotsAndIds();
    TestSlices();
    TestGong();
    TestFiresBrazierRareEndNpc();
    TestLongCold();
    TestSaveRoundTrip();
    TestEverySlotReload();
    TestStockSave();
    TestDoneStaysDone();
    TestRooms();
    TestHealth();
    TestNoAssistInEveryBossFile();
    TestInstanceSource();
    return Report("razorfen_downs_test");
}
