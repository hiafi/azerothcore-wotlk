// Host tests for BlackfathomDeepsRework.h (WP-S0, the Blackfathom Deeps skeleton; handoff section 3.2): the slots in
// DungeonEncounter bit order, the ids and slices, the stock data namespace, the Fires of Aku'mai and the portal rule,
// the shrine, the altar and the hard mode rules, both save strings ("BFDR" and the stock "BFD" with six or seven
// numbers), every slot through a reload, the completed-mask seed, DONE stays DONE, the rooms, the health against the
// HealthModifier, every boss file's NoAssist call (rule 29), the instance's source and the loader lines.
#include "../src/BlackfathomDeeps/BlackfathomDeepsRework.h"
#include "check.h"
#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <string>

using namespace BlackfathomDeepsRework;

namespace
{
    std::uint32_t constexpr kNotStarted = DungeonKit::State::NotStarted;
    std::uint32_t constexpr kInProgress = DungeonKit::State::InProgress;
    std::uint32_t constexpr kFail = DungeonKit::State::Fail;
    std::uint32_t constexpr kDone = DungeonKit::State::Done;
    std::uint32_t constexpr kSpecial = DungeonKit::State::Special;

    std::filesystem::path SourceDir()
    {
        return std::filesystem::path(__FILE__).parent_path().parent_path() / "src" / "BlackfathomDeeps";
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
        CHECK(kMapBlackfathomDeeps == 48);
        CHECK(std::string(kInstanceScriptName) == "instance_blackfathom_deeps");
        CHECK(std::string(kTestCommand) == "dbtest bfd");
        CHECK(std::string(kLogDungeon) == "blackfathom-deeps-build");
        CHECK(kBossCount == 8);
        // DungeonEncounter bit order (FACTS-STOCK 4); Baron takes the free bit 4.
        CHECK(SLOT_GHAMOORA == 0 && SLOT_SAREVESS == 1 && SLOT_GELIHAST == 2 && SLOT_LORGUS == 3);
        CHECK(SLOT_BARON == 4 && SLOT_SERRAKIS == 5 && SLOT_KELRIS == 6 && SLOT_AKUMAI == 7);
        CHECK(kEncounterNormal[SLOT_GHAMOORA] == 219 && kEncounterNormal[SLOT_AKUMAI] == 226);
        CHECK(kEncounterNormal[SLOT_BARON] == 1170 && kEncounterBaron == 1170);
        CHECK(kEncounterHeroicLast - kEncounterHeroicFirst + 1 == kBossCount);
        std::set<std::string> keys;
        for (std::uint32_t slot = 0; slot < kBossCount; ++slot)
        {
            keys.insert(kBossKeys[slot]);
            CHECK(std::string(kBossFiles[slot]) == std::string(kBossScriptNames[slot]) + ".cpp");
            CHECK(kBossSpawns[slot].slot == slot);
            CHECK(kBossLevels[slot] == 23 || kBossLevels[slot] == 24);
        }
        CHECK(keys.size() == kBossCount);
        CHECK(keys.count(kVoidKey) == 0 && keys.count(kReliquaryKey) == 0);
        // The route order visits every slot once, Baron first and Aku'mai last.
        std::set<std::uint32_t> route(kRouteOrder.begin(), kRouteOrder.end());
        CHECK(route.size() == kBossCount && kRouteOrder.front() == SLOT_BARON && kRouteOrder.back() == SLOT_AKUMAI);
        // Stock data ids keep their meaning; the build's start at 100.
        CHECK(DATA_SHRINE == 0 && DATA_FIRE_1 == 1 && DATA_FIRE_4 == 4 && DATA_AKUMAI_EVENT == 5);
        CHECK(DATA_AKUMAI_DEAD == 6);
        CHECK(DATA_VOID_ARMED == 100 && DATA_RELIQUARY_USED == 101 && DATA_REQUIRED_DEATHS == 102);
        CHECK(FireEntryOf(DATA_FIRE_1) == GO_FIRE_OF_AKUMAI_1 && FireEntryOf(DATA_FIRE_4) == GO_FIRE_OF_AKUMAI_4);
        CHECK(FireEntryOf(DATA_SHRINE) == 0 && FireEntryOf(DATA_AKUMAI_EVENT) == 0);
        for (std::uint32_t data = DATA_FIRE_1; data <= DATA_FIRE_4; ++data)
            CHECK(FireDataOf(FireEntryOf(data)) == data);
        CHECK(FireDataOf(GO_PORTAL_OF_AKUMAI) == 0 && FireDataOf(GO_SHRINE_OF_GELIHAST) == 0);
        CHECK(GO_FIRE_OF_AKUMAI_1 == 21118 && GO_FIRE_OF_AKUMAI_4 == 21121 && GO_PORTAL_OF_AKUMAI == 21117);
        CHECK(GO_SHRINE_OF_GELIHAST == 103015 && GO_ALTAR_OF_THE_DEEPS == 103016 && GO_FATHOM_STONE == 177964);
        CHECK(kGameObjectsReservation.Contains(GO_TWILIGHT_RELIQUARY));
        // The death count's units: the wave copies and the stock Softshell and Servant, never the repointed stock two.
        CHECK(IsWaveEntry(NPC_WAVE_SNAPJAW) && IsWaveEntry(NPC_WAVE_CRUSTACEAN));
        CHECK(IsWaveEntry(NPC_MURKSHALLOW_SOFTSHELL) && IsWaveEntry(NPC_AKUMAI_SERVANT));
        CHECK(!IsWaveEntry(NPC_AKUMAI_SNAPJAW) && !IsWaveEntry(NPC_BARBED_CRUSTACEAN) && !IsWaveEntry(NPC_AKUMAI));
        CHECK(kCreaturesWaves.Contains(NPC_WAVE_SNAPJAW) && kCreaturesWaves.Contains(NPC_WAVE_CRUSTACEAN));
        CHECK(kCreaturesQuests.Contains(NPC_ENTRANCE_SHAMAN));
        CHECK(kImmunityBoss == 1977 && kImmunityBossMask == 1234599078u);
    }

    void TestSlices()
    {
        // The spell slices tile the reservation, 60 each.
        std::uint32_t next = kSpellsReservation.first;
        for (IdSlice const& slice : kSpellSlices)
        {
            CHECK(slice.first == next);
            CHECK(slice.Size() == 60);
            next = slice.last + 1;
        }
        CHECK(next == kSpellsReservation.last + 1);
        // The creature slices tile 301920-301969.
        std::array<IdSlice, 12> const creatures{ { kCreaturesWaves, kCreaturesBaron, kCreaturesGhamoora,
            kCreaturesSarevess, kCreaturesGelihast, kCreaturesLorgus, kCreaturesKelris, kCreaturesSerrakis,
            kCreaturesAkumai, kCreaturesQuests, kCreaturesSpare } };
        next = kCreaturesReservation.first;
        for (std::size_t i = 0; i + 1 < creatures.size(); ++i)
        {
            CHECK(creatures[i].first == next);
            next = creatures[i].last + 1;
        }
        CHECK(next == kCreaturesReservation.last + 1);
        // The drill tag blocks tile 900-1049.
        std::array<IdSlice, 8> const tags{ { kDrillTagsBaron, kDrillTagsGhamoora, kDrillTagsSarevess,
            kDrillTagsGelihast, kDrillTagsLorgus, kDrillTagsKelris, kDrillTagsSerrakis, kDrillTagsAkumai } };
        next = kDrillTagBlock.first;
        for (IdSlice const& t : tags)
        {
            CHECK(t.first == next);
            next = t.last + 1;
        }
        CHECK(next == kDrillTagBlock.last + 1);
        // Baron's spawn guid is the spare id's block, not a reserved test probe range.
        CHECK(kBaronSpawnGuid == kCreaturesSpare.first * 10);
        CHECK(kReliquarySpawnGuid == GO_TWILIGHT_RELIQUARY * 10);
    }

    void TestFiresAndPortal()
    {
        std::array<std::uint32_t, kFireCount> fires{};
        CHECK(!AllFiresLit(fires));
        CHECK(!PortalOpenDue(fires, 0, kNotStarted));
        fires = { kDone, kDone, kDone, kNotStarted };
        CHECK(!AllFiresLit(fires) && !PortalOpenDue(fires, 0, kNotStarted));
        fires[3] = kDone;
        CHECK(AllFiresLit(fires));
        CHECK(!PortalOpenDue(fires, 4, kNotStarted));       // the last wave is up
        CHECK(PortalOpenDue(fires, 0, kNotStarted));        // every wave dead (or gone after a reload)
        CHECK(!PortalOpenDue(fires, 0, kDone));             // once
        CHECK(PortalOpen(kDone) && !PortalOpen(kNotStarted));
        // The stock data: DONE once; any other value ignored.
        CHECK(StockDataWrite(kNotStarted, kDone) && !StockDataWrite(kDone, kDone));
        CHECK(!StockDataWrite(kNotStarted, kInProgress) && !StockDataWrite(kNotStarted, 1));
        CHECK(StockDataValue(kDone) == kDone && StockDataValue(kInProgress) == kNotStarted);
        CHECK(StockDataValue(7) == kNotStarted);
    }

    void TestShrineAltarAndVoid()
    {
        CHECK(ShrineUsable(kDone, kNotStarted) && ShrineUsable(kNotStarted, kDone));
        CHECK(!ShrineUsable(kNotStarted, kInProgress));
        CHECK(AltarUsable(kDone, kNotStarted) && AltarUsable(kNotStarted, kDone) && !AltarUsable(0, kInProgress));
        CHECK(ReliquaryOpen(true, kDone, kNotStarted) && !ReliquaryOpen(true, kDone, kDone));
        CHECK(!ReliquaryOpen(true, kDone, kInProgress) && !ReliquaryOpen(false, kDone, kNotStarted));
        CHECK(!ReliquaryOpen(true, kInProgress, kNotStarted));
        CHECK(VoidArmAllowed(true, kDone, kNotStarted, 0, 1) && VoidArmAllowed(true, kDone, kNotStarted, 1, 0));
        CHECK(!VoidArmAllowed(true, kDone, kNotStarted, 1, 5));     // any non-zero is "arm": no change
        CHECK(VoidPull(true, 1) && !VoidPull(false, 1));
        CHECK(VoidLootLit(true, kInProgress) && !VoidLootLit(true, kDone));
        CHECK(GmVoidAllowed(true, kNotStarted, 1) && !GmVoidAllowed(false, kNotStarted, 1));
        CHECK(GmVoidAllowed(false, kFail, 0));
    }

    BfdSave SampleSave()
    {
        BfdSave s;
        s.states = { kDone, kDone, kDone, kNotStarted, kDone, kNotStarted, kDone, kNotStarted };
        s.shrine = kDone;
        s.fires = { kDone, kDone, kDone, kDone };
        s.akumaiEvent = kDone;
        s.akumaiDead = kNotStarted;
        s.voidArmed = 1;
        s.reliquaryUsed = 1;
        return s;
    }

    void TestSaveRoundTrip()
    {
        BfdSave const s = SampleSave();
        std::string const text = FormatBfdSave(s);
        CHECK(text == "B F D R 3 3 3 0 3 0 3 0 3 3 3 3 3 3 0 1 1");
        BfdSave in;
        CHECK(ParseBfdSave(text, in, true));
        CHECK(!in.legacy);
        CHECK(in.states == s.states);
        CHECK(in.shrine == kDone && in.fires == s.fires && in.akumaiEvent == kDone && in.akumaiDead == kNotStarted);
        CHECK(in.voidArmed == 1 && in.reliquaryUsed == 1);
        // The flag never survives on normal, or once Aku'mai is DONE (and her DONE marks her dead).
        CHECK(ParseBfdSave(text, in, false) && in.voidArmed == 0);
        BfdSave dead = s;
        dead.states[SLOT_AKUMAI] = kDone;
        CHECK(ParseBfdSave(FormatBfdSave(dead), in, true));
        CHECK(in.voidArmed == 0 && in.akumaiDead == kDone && in.reliquaryUsed == 1);
        // The event never loads without all four fires.
        BfdSave half = s;
        half.fires[2] = kNotStarted;
        CHECK(ParseBfdSave(FormatBfdSave(half), in, true) && in.akumaiEvent == kNotStarted);
        // A short tail (an older build of this script) reads what is there.
        CHECK(ParseBfdSave("B F D R 3 0 0 0 0 0 0 0", in, true) && in.states[SLOT_GHAMOORA] == kDone);
        CHECK(in.fires[0] == kNotStarted && in.voidArmed == 0);
    }

    void TestEverySlotReload()
    {
        // Every slot in every state: DONE stays DONE, NOT_STARTED stays, the rest load as NOT_STARTED.
        for (std::uint32_t slot = 0; slot < kBossCount; ++slot)
            for (std::uint32_t state : { kNotStarted, kInProgress, kFail, kDone, kSpecial })
            {
                BfdSave s;
                s.states[slot] = state;
                BfdSave in;
                CHECK(ParseBfdSave(FormatBfdSave(s), in, true));
                CHECK(in.states[slot] == (state == kDone ? kDone : kNotStarted));
                for (std::uint32_t other = 0; other < kBossCount; ++other)
                    if (other != slot)
                        CHECK(in.states[other] == kNotStarted);
                // Gelihast's DONE makes the shrine usable; Aku'mai's marks her dead.
                CHECK((in.shrine == kDone) == (slot == SLOT_GELIHAST && state == kDone));
                CHECK((in.akumaiDead == kDone) == (slot == SLOT_AKUMAI && state == kDone));
            }
    }

    void TestStockSave()
    {
        BfdSave in;
        // The one live save (FS flag 4): all zero.
        CHECK(ParseBfdSave("BFD 0 0 0 0 0 0", in, false));
        CHECK(in.legacy);
        for (std::uint32_t const st : in.states)
            CHECK(st == kNotStarted);
        CHECK(in.shrine == kNotStarted && in.akumaiEvent == kNotStarted && in.voidArmed == 0);
        // Six numbers: the shrine, the four fires, the event; the boss slots fresh.
        CHECK(ParseBfdSave("BFD 3 3 3 0 3 0", in, true));
        CHECK(in.legacy && in.shrine == kDone);
        CHECK(in.fires[0] == kDone && in.fires[1] == kDone && in.fires[2] == kNotStarted && in.fires[3] == kDone);
        CHECK(in.akumaiEvent == kNotStarted);
        for (std::uint32_t const st : in.states)
            CHECK(st == kNotStarted);
        // Seven numbers (an older stock build wrote data 6 too), the event kept with all four fires.
        CHECK(ParseBfdSave("BFD 0 3 3 3 3 3 3", in, true));
        CHECK(in.legacy && in.akumaiEvent == kDone && in.akumaiDead == kDone && in.shrine == kNotStarted);
        // The header written with spaces reads the same (stream >> char).
        CHECK(ParseBfdSave("B F D 0 3 3 3 3 3", in, true) && in.legacy && in.akumaiEvent == kDone);
        // Too few numbers, an unknown header, empty: a fresh instance.
        CHECK(!ParseBfdSave("BFD 3 3 3", in, true));
        CHECK(!ParseBfdSave("RFKR 3 3 3 3 3 3", in, true));
        CHECK(!ParseBfdSave("", in, true));
        CHECK(!ParseBfdSave("B F D R", in, true));      // our header, no field
        // A legacy load seeds DONE slots from the lockout's mask (the instance does it at Settle).
        BossStates states{};
        CHECK(SeedFromCompletedMask(states, (1u << SLOT_GELIHAST) | (1u << SLOT_AKUMAI))
            == ((1u << SLOT_GELIHAST) | (1u << SLOT_AKUMAI)));
        CHECK(states[SLOT_GELIHAST] == kDone && states[SLOT_AKUMAI] == kDone && states[SLOT_BARON] == kNotStarted);
        CHECK(SeedFromCompletedMask(states, 1u << SLOT_GELIHAST) == 0);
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
        // Every boss stands in its own room; the spots the S0 rev places too.
        for (std::uint32_t slot = 0; slot < kBossCount; ++slot)
        {
            Point3 const& p = kBossSpots[slot];
            CHECK(ArenaFor(slot).Contains(p.XY(), p.z));
        }
        CHECK(ArenaFor(SLOT_SERRAKIS).Contains(kSerrakisCentroid.XY(), kSerrakisCentroid.z));
        CHECK(!ArenaFor(SLOT_SERRAKIS).Contains(kKelrisSpot.XY(), kKelrisSpot.z));         // the hall above
        CHECK(ArenaFor(SLOT_SAREVESS).Contains(kSarevessStockSpot.XY(), kSarevessStockSpot.z));
        CHECK(ArenaFor(SLOT_KELRIS).Contains(kTwilightReliquary.XY(), kTwilightReliquary.z));
        for (Point3 const& fire : kFires)
            CHECK(ArenaFor(SLOT_KELRIS).Contains(fire.XY(), fire.z));
        for (Point3 const& wave : kWaveSpots)
            CHECK(ArenaFor(SLOT_KELRIS).Contains(wave.XY(), wave.z));
        for (Point3 const& pool : kAkumaiPools)
            CHECK(ArenaFor(SLOT_AKUMAI).Contains(pool.XY(), pool.z));
        CHECK(ArenaFor(SLOT_AKUMAI).Contains(kAkumaiTankSpot.XY(), kAkumaiTankSpot.z));
        CHECK(ArenaFor(SLOT_AKUMAI).Contains(kAltarOfTheDeeps.XY(), kAltarOfTheDeeps.z));
        CHECK(ArenaFor(SLOT_GELIHAST).Contains(kShrineOfGelihast.XY(), kShrineOfGelihast.z));
        CHECK(ArenaFor(SLOT_GHAMOORA).Contains(kGhamooraSpoutCenter.XY(), kGhamooraSpoutCenter.z));
        // Baron's rocks and the pool floor are his room; the shore far away is not.
        CHECK(ArenaFor(SLOT_BARON).Contains(Vec2{ -337.73f, 42.63f }, kBaronRockTopZ));
        CHECK(ArenaFor(SLOT_BARON).Contains(Vec2{ -328.73f, 43.61f }, kFirstPoolFloorZ));
        CHECK(!ArenaFor(SLOT_BARON).Contains(kZoneIn.XY(), kZoneIn.z));
        // No two rooms hold the same boss spot.
        for (std::uint32_t a = 0; a < kBossCount; ++a)
            for (std::uint32_t b = 0; b < kBossCount; ++b)
                if (a != b)
                    CHECK(!ArenaFor(a).Contains(kBossSpots[b].XY(), kBossSpots[b].z));
        CHECK(FloorBoundsStrict(SLOT_BARON) && !FloorBoundsStrict(SLOT_AKUMAI));
    }

    void TestHealth()
    {
        struct Row
        {
            std::uint32_t base;
            float modifier;
            std::uint32_t target;
        };
        std::array<Row, kBossCount> const rows{ {
            { kBaseHealthWarrior23, HealthModifier::kGhamoora, Health::kGhamoora.normal },
            { kBaseHealthPaladin23, HealthModifier::kSarevess, Health::kSarevess.normal },
            { kBaseHealthWarrior24, HealthModifier::kGelihast, Health::kGelihast.normal },
            { kBaseHealthPaladin24, HealthModifier::kLorgus, Health::kLorgus.normal },
            { kBaseHealthPaladin23, HealthModifier::kBaron, Health::kBaron.normal },
            { kBaseHealthWarrior24, HealthModifier::kSerrakis, Health::kSerrakis.normal },
            { kBaseHealthPaladin24, HealthModifier::kKelris, Health::kKelris.normal },
            { kBaseHealthWarrior24, HealthModifier::kAkumai, Health::kAkumai.normal },
        } };
        for (Row const& r : rows)
        {
            double const built = std::ceil(double(r.base) * double(r.modifier) - 1e-6);
            CHECK(built >= double(r.target) && built <= double(r.target) + 5.0);
        }
        // Section 3.6: normal x2.0 of the spec, heroic as ruled; the hard mode over heroic.
        CHECK(Health::kBaron.normal == 36000 && Health::kBaron.heroic == 205000);
        CHECK(Health::kAkumai.normal == 44000 && Health::kAkumai.heroic == 180000);
        CHECK(Health::kTheVoid >= Health::kAkumai.heroic);
        CHECK(kReferenceHeroic.nonTank == 4120 && kReferenceHeroic.tank == 4110);
        CHECK(kBotDpsBasis == 600);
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
                std::size_t const call = body.find("BlackfathomDeepsRework::NoAssist(me);", update);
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
        std::string const text = ReadFile(SourceDir() / "instance_blackfathom_deeps_rework.cpp");
        CHECK(!text.empty());
        CHECK(Count(text, "InstanceMapScript(kInstanceScriptName, MAP_BLACKFATHOM_DEEPS)") == 1);
        CHECK(Count(text, "SetBossNumber(kBossCount)") == 1);
        CHECK(Count(text, "SetHeaders(kSaveHeader)") == 1);
        CHECK(Count(text, "RegisterBossSpawn(spawn.guid, spawn.slot)") == 1);
        CHECK(Count(text, "BossStateChangeAllowed(before, uint32(state), _gmSlotWrite)") == 1);
        CHECK(Count(text, "ParseBfdSave(in, save, Heroic())") == 1);
        CHECK(Count(text, "SeedFromCompletedMask(states, GetCompletedEncounterMask())") == 1);
        // The stock death count: summoned wave units only, a death or a vanished unit takes one off.
        CHECK(Count(text, "creature->IsSummon() && IsWaveEntry(creature->GetEntry())") == 1);
        CHECK(Count(text, "_waveUnits.erase(unit->GetGUID())") == 1);
        CHECK(Count(text, "PortalOpenDue(_fires, _waveUnits.size(), _akumaiEvent)") == 1);
        CHECK(Count(text, "CheckPortal(\"load\");") == 1);
        CHECK(Count(text, "_voidPull = VoidPull(Heroic(), _voidArmed);") == 1);
        CHECK(Count(text, "DungeonKit::SetHardModeLoot(") == 1);
        CHECK(Count(text, "JustDied(") == 0);
        CHECK(Count(text, "AddSC_instance_blackfathom_deeps()") == 0);    // the stock one is never registered here
        // The stock file stays as it is (section 7 #2): its name is the one this script takes over.
        std::filesystem::path const stock = SourceDir().parent_path().parent_path().parent_path().parent_path()
            / "src" / "server" / "scripts" / "Kalimdor" / "BlackfathomDeeps" / "instance_blackfathom_deeps.cpp";
        std::string const stockText = ReadFile(stock);
        CHECK(Count(stockText, "InstanceMapScript(\"instance_blackfathom_deeps\", MAP_BLACKFATHOM_DEEPS)") == 1);
        CHECK(Count(stockText, "#define DataHeader") == 0);     // the header lives in blackfathom_deeps.h
        std::string const stockHeader = ReadFile(stock.parent_path() / "blackfathom_deeps.h");
        CHECK(Count(stockHeader, "#define DataHeader \"BFD\"") == 1);
        CHECK(std::string(kStockSaveHeader) == "BFD");

        std::string const loader = ReadFile(SourceDir().parent_path() / "dungeon_bosses_loader.cpp");
        for (char const* call : { "    AddSC_instance_blackfathom_deeps_rework();",
            "    AddSC_dungeon_bosses_bfd_commandscript();", "    AddSC_boss_baron_aquanis_rework();",
            "    AddSC_boss_ghamoora_rework();", "    AddSC_boss_lady_sarevess_rework();",
            "    AddSC_boss_gelihast_rework();", "    AddSC_boss_lorgus_jett_rework();",
            "    AddSC_boss_kelris_rework();",
            "    AddSC_boss_old_serrakis_rework();", "    AddSC_boss_akumai_rework();",
            "    AddSC_akumai_hard_mode_rework();", "    AddSC_go_twilight_reliquary_rework();" })
            CHECK(Count(loader, call) == 1);
        std::string const shared = ReadFile(SourceDir() / "BlackfathomDeepsShared.cpp");
        CHECK(Count(shared, "rule.nonTank = false;") == 1);
        CHECK(Count(shared, "DungeonKit::CleanSpot(ArenaFor(slot), margin)") == 1);
        std::string const command = ReadFile(SourceDir() / "BlackfathomDeepsTestCommand.cpp");
        CHECK(Count(command, "shell.mapId = kMapBlackfathomDeeps;") == 1);
    }
}

int main()
{
    TestSlotsAndIds();
    TestSlices();
    TestFiresAndPortal();
    TestShrineAltarAndVoid();
    TestSaveRoundTrip();
    TestEverySlotReload();
    TestStockSave();
    TestDoneStaysDone();
    TestRooms();
    TestHealth();
    TestNoAssistInEveryBossFile();
    TestInstanceSource();
    return Report("blackfathom_deeps_test");
}
