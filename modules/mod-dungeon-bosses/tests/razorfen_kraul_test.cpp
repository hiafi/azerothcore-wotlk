// Host tests for RazorfenKraulRework.h (WP-S0, the Razorfen Kraul skeleton; handoff section 3.2 item 11): slots, data
// ids and the id slices; every slot x reload; the empty and legacy saves; the hard mode flag, its arming, the pull and
// the loot bit x reload; both rares' roll persistence; Agathelos's walk x reload; Willix's defense x reload; the end
// goblin; the completed-mask seed; the rooms against the spots; the normal health; every listed boss file's NoAssist
// call (rule 29) and the instance's source and loader lines.
#include "../src/RazorfenKraul/RazorfenKraulRework.h"
#include "check.h"
#include <cmath>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <string>

using namespace RazorfenKraulRework;
namespace S = DungeonKit::State;
namespace R = DungeonKit::Roll;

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
        return std::filesystem::path(__FILE__).parent_path().parent_path() / "src" / "RazorfenKraul";
    }

    std::size_t Count(std::string const& text, std::string const& what)
    {
        std::size_t n = 0;
        for (std::size_t at = text.find(what); at != std::string::npos; at = text.find(what, at + what.size()))
            ++n;
        return n;
    }

    RfkSave Reloaded(RfkSave const& s, bool heroic)
    {
        RfkSave out;
        CHECK(ParseRfkSave(FormatRfkSave(s), out, heroic));
        return out;
    }

    bool SameSave(RfkSave const& a, RfkSave const& b)
    {
        return a.states == b.states && a.hardMode == b.hardMode && a.vialUsed == b.vialUsed
            && a.halmgarRoll == b.halmgarRoll && a.hunterRoll == b.hunterRoll && a.agathelosWalk == b.agathelosWalk
            && a.willixDefense == b.willixDefense;
    }

    void TestSlotsAndIds()
    {
        CHECK(kBossCount == 10 && kEncounterBossCount == 6);
        CHECK(BOSS_ROOGUG == 0 && BOSS_AGGEM == 1 && BOSS_JARGBA == 2 && BOSS_RAMTUSK == 3 && BOSS_CHARLGA == 4
            && BOSS_AGATHELOS == 5 && BOSS_HALMGAR == 6 && BOSS_BLIND_HUNTER == 7 && BOSS_TAINTED_BLOOD == 8
            && BOSS_OUR_NEW_ALLIES == 9);
        CHECK(kEncounterNormal[BOSS_CHARLGA] == 443 && kEncounterNormal[BOSS_AGATHELOS] == 883);
        CHECK(kEncounterHeroic[BOSS_ROOGUG] == 1165 && kEncounterHeroic[BOSS_AGGEM] == 1166
            && kEncounterHeroic[BOSS_JARGBA] == 1164 && kEncounterHeroic[BOSS_RAMTUSK] == 1167
            && kEncounterHeroic[BOSS_CHARLGA] == 1169 && kEncounterHeroic[BOSS_AGATHELOS] == 1168);
        CHECK(kLfgNormal == 16 && kLfgHeroic == 335);
        CHECK(std::string(kInstanceScriptName) == "instance_razorfen_kraul");
        CHECK(std::string(kSaveHeader) == "RFKR");
        std::set<std::string> keys;
        for (char const* key : kBossKeys)
            keys.insert(key);
        CHECK(keys.size() == kBossCount);
        // data ids from 100 (section 3.2 item 1), the GM's apart
        for (std::uint32_t id : { std::uint32_t(DATA_HARD_MODE), std::uint32_t(DATA_HARD_MODE_ARM),
            std::uint32_t(DATA_VIAL_USED), std::uint32_t(DATA_HARD_MODE_PULL), std::uint32_t(DATA_HARD_MODE_KILLED),
            std::uint32_t(DATA_HALMGAR_ROLL), std::uint32_t(DATA_HUNTER_ROLL), std::uint32_t(DATA_AGATHELOS_WALK),
            std::uint32_t(DATA_WILLIX_DEFENSE), std::uint32_t(DATA_END_GOBLIN_PRESENT) })
            CHECK(id >= 100 && id < DATA_GM_SLOT);
        // guid keys clear of the slots
        CHECK(kGuidBossBase + BOSS_OUR_NEW_ALLIES < kGuidEndGoblin);
        // the respawn veto list: every slot 0 to 8 has a spawn, the Spearhides with Ramtusk
        std::set<std::uint32_t> slots;
        std::set<std::uint32_t> guids;
        for (BossSpawn const& spawn : kBossSpawns)
        {
            slots.insert(spawn.slot);
            guids.insert(spawn.guid);
        }
        CHECK(slots.size() == 9 && !slots.count(BOSS_OUR_NEW_ALLIES));
        CHECK(guids.size() == kBossSpawns.size());
        CHECK(guids.count(87387) == 1 && guids.count(87388) == 1);
        CHECK(kTaintedBloodSpawnGuid == NPC_TAINTED_BLOOD * 10);
        // the immunity sets (s7 #8 A): Charlga's is the boss set without SNARE
        CHECK(kImmunityCharlgaMask == 1234597030u);
        CHECK((kImmunityBossMask & (1u << 11)) != 0 && (kImmunityCharlgaMask & (1u << 11)) == 0);
    }

    void TestSlices()
    {
        IdSlice const* prev = nullptr;
        std::uint32_t total = 0;
        for (IdSlice const& slice : kSpellSlices)
        {
            CHECK(slice.first <= slice.last);
            CHECK(kSpellsReservation.Contains(slice.first) && kSpellsReservation.Contains(slice.last));
            if (prev)
                CHECK(slice.first == prev->last + 1);
            prev = &slice;
            total += slice.Size();
        }
        CHECK(kSpellSlices.front().first == kSpellsReservation.first);
        CHECK(kSpellSlices.back().last == kSpellsReservation.last);
        CHECK(total == kSpellsReservation.Size());
        for (std::uint32_t npc : { std::uint32_t(NPC_PATCH_STALKER), std::uint32_t(NPC_END_GOBLIN),
            std::uint32_t(NPC_SLICK_STALKER), std::uint32_t(NPC_STOLEN_BODY), std::uint32_t(NPC_WAR_BANNER),
            std::uint32_t(NPC_STONE_RUMBLER), std::uint32_t(NPC_BLOOD_POOL), std::uint32_t(NPC_RISEN_DEATHS_HEAD),
            std::uint32_t(NPC_TAINTED_BLOOD), std::uint32_t(NPC_TAINTED_PUDDLE_STALKER) })
            CHECK(kCreaturesReservation.Contains(npc));
        CHECK(kDrillTagBlock.Contains(kDrillTagBlockShared.first)
            && kDrillTagBlock.Contains(kDrillTagBlockShared.last));
    }

    void TestEverySlotReload()
    {
        for (bool heroic : { false, true })
            for (std::uint32_t slot = 0; slot < kBossCount; ++slot)
                for (std::uint32_t state : { S::NotStarted, S::InProgress, S::Fail, S::Done, S::Special,
                    S::ToBeDecided })
                {
                    RfkSave s;
                    s.states[slot] = state;
                    if (slot == BOSS_OUR_NEW_ALLIES)
                        s.states[BOSS_CHARLGA] = S::Done;
                    RfkSave const back = Reloaded(s, heroic);
                    // a fight never survives a reload
                    std::uint32_t const want = state == S::Done ? S::Done : S::NotStarted;
                    CHECK(back.states[slot] == want);
                    for (std::uint32_t other = 0; other < kBossCount; ++other)
                        if (other != slot && !(slot == BOSS_OUR_NEW_ALLIES && other == BOSS_CHARLGA))
                            CHECK(back.states[other] == S::NotStarted);
                }
        // slot 9 DONE without slot 4 DONE does not load
        RfkSave s;
        s.states[BOSS_OUR_NEW_ALLIES] = S::Done;
        CHECK(Reloaded(s, true).states[BOSS_OUR_NEW_ALLIES] == S::NotStarted);
        // a whole run
        RfkSave full;
        for (std::uint32_t slot = 0; slot < kBossCount; ++slot)
            full.states[slot] = S::Done;
        full.halmgarRoll = R::Present;
        full.hunterRoll = R::Absent;
        full.agathelosWalk = WALK_AT_STOP;
        full.willixDefense = WILLIX_DONE;
        full.vialUsed = 1;
        CHECK(SameSave(Reloaded(full, true), full));
    }

    void TestEmptyAndLegacySave()
    {
        RfkSave out;
        out.hardMode = 7;
        CHECK(!ParseRfkSave("", out, false));
        CHECK(out.hardMode == 0);   // reset to fresh
        CHECK(!ParseRfkSave("S T K 3 3 3 3 3 3 3 0 0 0 0", out, false));    // a foreign header
        CHECK(!ParseRfkSave("garbage", out, true));
        CHECK(!ParseRfkSave("R F K R", out, true));    // no field
        // a short tail (an older build) leaves the rest at their defaults
        CHECK(ParseRfkSave("R F K R 3 3", out, false));
        CHECK(out.states[0] == S::Done && out.states[1] == S::Done && out.states[2] == S::NotStarted);
        CHECK(out.halmgarRoll == R::Unrolled && out.willixDefense == WILLIX_IDLE);
        // the format: every header character followed by a space
        RfkSave fresh;
        CHECK(FormatRfkSave(fresh).rfind("R F K R ", 0) == 0);
        // the completed-encounter seed of a fresh lockout: bits 0 to 5 only
        BossStates states{};
        CHECK(SeedFromCompletedMask(states, 0x3F | 0xC0) == 0x3F);
        for (std::uint32_t slot = 0; slot < kBossCount; ++slot)
            CHECK(states[slot] == (slot < kEncounterBossCount ? S::Done : S::NotStarted));
        BossStates none{};
        CHECK(SeedFromCompletedMask(none, 0) == 0);
        CHECK(SeedFromCompletedMask(states, 0x3F) == 0);    // already DONE: nothing new
    }

    void TestHardMode()
    {
        // arming: heroic, flag off, Charlga neither fighting nor DONE, slot 9 not DONE
        CHECK(HardModeArmAllowed(true, 0, S::NotStarted, S::NotStarted));
        CHECK(!HardModeArmAllowed(false, 0, S::NotStarted, S::NotStarted));
        CHECK(!HardModeArmAllowed(true, 1, S::NotStarted, S::NotStarted));
        CHECK(!HardModeArmAllowed(true, 0, S::InProgress, S::NotStarted));
        CHECK(!HardModeArmAllowed(true, 0, S::Done, S::NotStarted));
        CHECK(!HardModeArmAllowed(true, 0, S::NotStarted, S::Done));
        // the vial's whole check: a human out of combat, Charlga alive and out of combat
        CHECK(VialArmAllowed(true, 0, S::NotStarted, S::NotStarted, true, false, false, false));
        CHECK(!VialArmAllowed(true, 0, S::NotStarted, S::NotStarted, false, false, false, false));
        CHECK(!VialArmAllowed(true, 0, S::NotStarted, S::NotStarted, true, true, false, false));
        CHECK(!VialArmAllowed(true, 0, S::NotStarted, S::NotStarted, true, false, true, false));
        CHECK(!VialArmAllowed(true, 0, S::NotStarted, S::NotStarted, true, false, false, true));
        // the pull and the loot bit
        CHECK(HardModePull(true, 1) && !HardModePull(false, 1) && !HardModePull(true, 0));
        CHECK(HardModeLootLit(true, S::InProgress));
        CHECK(!HardModeLootLit(true, S::NotStarted) && !HardModeLootLit(false, S::InProgress));
        CHECK(AlliesDoneAtKill(true) && !AlliesDoneAtKill(false));
        // the GM
        CHECK(GmHardModeAllowed(true, S::NotStarted, 1) && GmHardModeAllowed(false, S::NotStarted, 0));
        CHECK(!GmHardModeAllowed(false, S::NotStarted, 1) && !GmHardModeAllowed(true, S::InProgress, 0));
        CHECK(!GmHardModeAllowed(true, S::Done, 1));
        // x reload: the flag holds through a wipe and a reload on heroic (s7 #13 A), never on normal, never past
        // Charlga's DONE
        RfkSave s;
        s.hardMode = 1;
        s.vialUsed = 1;
        CHECK(Reloaded(s, true).hardMode == 1 && Reloaded(s, true).vialUsed == 1);
        CHECK(Reloaded(s, false).hardMode == 0);
        s.states[BOSS_CHARLGA] = S::Done;
        CHECK(Reloaded(s, true).hardMode == 0);
        s.states[BOSS_OUR_NEW_ALLIES] = S::Done;
        CHECK(Reloaded(s, true).states[BOSS_OUR_NEW_ALLIES] == S::Done);
        s.hardMode = 5;     // any non-zero loads as 1
        s.states[BOSS_CHARLGA] = S::NotStarted;
        CHECK(Reloaded(s, true).hardMode == 1);
    }

    void TestRares()
    {
        CHECK(kRarePresentPct == 30);
        CHECK(IsRareSlot(BOSS_HALMGAR) && IsRareSlot(BOSS_BLIND_HUNTER) && !IsRareSlot(BOSS_TAINTED_BLOOD));
        CHECK(RollDataOf(BOSS_HALMGAR) == DATA_HALMGAR_ROLL && RollDataOf(BOSS_BLIND_HUNTER) == DATA_HUNTER_ROLL);
        CHECK(RollDataOf(BOSS_ROOGUG) == 0);
        CHECK(RareHidden(R::Absent, S::NotStarted) && !RareHidden(R::Absent, S::Done));
        CHECK(!RareHidden(R::Present, S::NotStarted) && !RareHidden(R::Unrolled, S::NotStarted));
        CHECK(RareDespawnNow(R::Absent, S::NotStarted, true, false));
        CHECK(!RareDespawnNow(R::Absent, S::NotStarted, true, true) && !RareDespawnNow(R::Absent, S::NotStarted,
            false, false));
        CHECK(RareCountsDone(R::Absent, S::NotStarted) && RareCountsDone(R::Present, S::Done));
        CHECK(!RareCountsDone(R::Present, S::NotStarted));
        // persistence: rolled once, saved, never rerolled; an out-of-range value loads unrolled
        for (std::uint32_t h : { R::Unrolled, R::Present, R::Absent })
            for (std::uint32_t b : { R::Unrolled, R::Present, R::Absent })
            {
                RfkSave s;
                s.halmgarRoll = h;
                s.hunterRoll = b;
                RfkSave const back = Reloaded(s, false);
                CHECK(back.halmgarRoll == h && back.hunterRoll == b);
            }
        RfkSave bad;
        bad.halmgarRoll = 9;
        CHECK(Reloaded(bad, false).halmgarRoll == R::Unrolled);
        CHECK(DungeonKit::ResolveRoll(29, kRarePresentPct) == R::Present);
        CHECK(DungeonKit::ResolveRoll(30, kRarePresentPct) == R::Absent);
    }

    void TestAgathelosWalk()
    {
        CHECK(AgathelosWalkAdvance(WALK_PENNED, WALK_WALKING) && AgathelosWalkAdvance(WALK_WALKING, WALK_AT_STOP));
        CHECK(AgathelosWalkAdvance(WALK_PENNED, WALK_AT_STOP));
        CHECK(!AgathelosWalkAdvance(WALK_AT_STOP, WALK_PENNED) && !AgathelosWalkAdvance(WALK_WALKING, WALK_WALKING));
        CHECK(!AgathelosWalkAdvance(WALK_PENNED, 7));
        // placement after a reload
        CHECK(PlaceAtStopDue(WALK_WALKING, S::NotStarted, true, false, 90.f, false));
        CHECK(PlaceAtStopDue(WALK_AT_STOP, S::NotStarted, true, false, 90.f, false));
        CHECK(!PlaceAtStopDue(WALK_PENNED, S::NotStarted, true, false, 90.f, false));
        CHECK(!PlaceAtStopDue(WALK_WALKING, S::Done, true, false, 90.f, false));
        CHECK(!PlaceAtStopDue(WALK_WALKING, S::NotStarted, true, true, 90.f, false));
        CHECK(!PlaceAtStopDue(WALK_WALKING, S::NotStarted, true, false, 2.f, false));
        CHECK(!PlaceAtStopDue(WALK_WALKING, S::NotStarted, true, false, 90.f, true));     // walking now
        // a walk this load that never arrives (R-1-FW m-2): overdue past the timeout, then placed like a reload
        CHECK(!AgathelosWalkOverdue(WALK_WALKING, true, kAgathelosWalkTimeoutMs - 1));
        CHECK(AgathelosWalkOverdue(WALK_WALKING, true, kAgathelosWalkTimeoutMs));
        CHECK(!AgathelosWalkOverdue(WALK_WALKING, false, kAgathelosWalkTimeoutMs));      // a reload: already due
        CHECK(!AgathelosWalkOverdue(WALK_AT_STOP, true, kAgathelosWalkTimeoutMs));
        CHECK(!AgathelosWalkOverdue(WALK_PENNED, true, kAgathelosWalkTimeoutMs));
        {
            bool const overdue = AgathelosWalkOverdue(WALK_WALKING, true, kAgathelosWalkTimeoutMs);
            CHECK(PlaceAtStopDue(WALK_WALKING, S::NotStarted, true, false, 90.f, true && !overdue));
            CHECK(!PlaceAtStopDue(WALK_WALKING, S::NotStarted, true, true, 90.f, true && !overdue));   // a fight first
        }
        // the timeout ends before DC's wait for AtStop (MoveToHoldUntilInstanceData 90 s) and after a 94 yd walk
        static_assert(kAgathelosWalkTimeoutMs < 90000 && kAgathelosWalkTimeoutMs > 94000 / 2.5f);
        // x reload
        for (std::uint32_t walk = 0; walk < kAgathelosWalkCount; ++walk)
        {
            RfkSave s;
            s.agathelosWalk = walk;
            CHECK(Reloaded(s, false).agathelosWalk == walk);
        }
        RfkSave bad;
        bad.agathelosWalk = 3;
        CHECK(Reloaded(bad, false).agathelosWalk == WALK_PENNED);
        // the stop sits in his hall, the pen outside it
        CHECK(AgathelosArena().Contains(kAgathelosStop.XY(), kAgathelosStop.z));
        CHECK(!AgathelosArena().Contains(kAgathelosPenSpawn.XY(), kAgathelosPenSpawn.z));
        CHECK(AgathelosPenRegion().Contains(kAgathelosPenSpawn.XY(), kAgathelosPenSpawn.z));
    }

    void TestWillix()
    {
        CHECK(WillixDefenseAdvance(WILLIX_IDLE, WILLIX_RUNNING));
        CHECK(WillixDefenseAdvance(WILLIX_RUNNING, WILLIX_DONE) && WillixDefenseAdvance(WILLIX_RUNNING, WILLIX_FAILED));
        CHECK(WillixDefenseAdvance(WILLIX_FAILED, WILLIX_IDLE) && WillixDefenseAdvance(WILLIX_FAILED, WILLIX_RUNNING));
        CHECK(!WillixDefenseAdvance(WILLIX_IDLE, WILLIX_DONE) && !WillixDefenseAdvance(WILLIX_DONE, WILLIX_IDLE));
        CHECK(!WillixDefenseAdvance(WILLIX_IDLE, WILLIX_IDLE) && !WillixDefenseAdvance(WILLIX_IDLE, 9));
        // x reload: Running and Failed come back Idle
        std::array<std::uint32_t, kWillixStateCount> const want{ { WILLIX_IDLE, WILLIX_IDLE, WILLIX_DONE,
            WILLIX_IDLE } };
        for (std::uint32_t state = 0; state < kWillixStateCount; ++state)
        {
            RfkSave s;
            s.willixDefense = state;
            CHECK(Reloaded(s, false).willixDefense == want[state]);
        }
        RfkSave bad;
        bad.willixDefense = 8;
        CHECK(Reloaded(bad, false).willixDefense == WILLIX_IDLE);
    }

    void TestEndGoblin()
    {
        CHECK(EndGoblinDue(false, S::Done, false, true));
        CHECK(!EndGoblinDue(true, S::Done, false, true));       // normal only
        CHECK(!EndGoblinDue(false, S::InProgress, false, true));
        CHECK(!EndGoblinDue(false, S::Done, true, true));
        CHECK(!EndGoblinDue(false, S::Done, false, false));
        CHECK(CharlgaArena().Contains(kEndGoblinSpot.XY(), kEndGoblinSpot.z));
    }

    void TestDoneStaysDone()
    {
        CHECK(!BossStateChangeAllowed(S::Done, S::NotStarted, false));
        CHECK(BossStateChangeAllowed(S::Done, S::NotStarted, true));
        CHECK(BossStateChangeAllowed(S::Done, S::Done, false));
        CHECK(BossStateChangeAllowed(S::NotStarted, S::InProgress, false));
        CHECK(SettledSlotState(S::ToBeDecided) == S::NotStarted && SettledSlotState(S::Done) == S::Done);
    }

    void TestRooms()
    {
        // every boss spot inside its own room and nobody else's (the stacked caves: the z bands keep them apart)
        for (std::uint32_t slot = 0; slot < BOSS_OUR_NEW_ALLIES; ++slot)
        {
            Point3 const& p = kBossSpots[slot];
            CHECK(ArenaFor(slot).Contains(p.XY(), p.z));
            for (std::uint32_t other = 0; other < BOSS_OUR_NEW_ALLIES; ++other)
                if (other != slot)
                    CHECK(!ArenaFor(other).Contains(p.XY(), p.z));
        }
        CHECK(CharlgaArena().Contains(kCharlgaRampFoot.XY(), kCharlgaRampFoot.z));
        CHECK(CharlgaPlatformRegion().Contains(kCharlgaSpot.XY(), kCharlgaSpot.z));
        CHECK(RamtuskArena().Contains(kSpearhideSpawnA.XY(), kSpearhideSpawnA.z));
        CHECK(RamtuskArena().Contains(kSpearhideSpawnB.XY(), kSpearhideSpawnB.z));
        CHECK(WillixArena().Contains(kWillixSpot.XY(), kWillixSpot.z));
        CHECK(WillixArena().Contains(kHeralathSpot.XY(), kHeralathSpot.z));
        // the lower cave layer (20 to 22 yd under her platform) is outside her room
        CHECK(!CharlgaArena().Contains(kCharlgaSpot.XY(), kCharlgaSpot.z - 20.f));
        // the zone-in and the trunk junction are in no boss room
        for (std::uint32_t slot = 0; slot < kBossCount; ++slot)
        {
            CHECK(!ArenaFor(slot).Contains(kZoneIn.XY(), kZoneIn.z));
            CHECK(!ArenaFor(slot).Contains(kTrunkJunction.XY(), kTrunkJunction.z));
        }
        CHECK(FloorBoundsStrict(BOSS_CHARLGA) && !FloorBoundsStrict(BOSS_ROOGUG));
    }

    void TestHealth()
    {
        struct Row
        {
            std::uint32_t base;
            float modifier;
            std::uint32_t normal;
        };
        Row const rows[] = {
            { kBaseHealthPaladin26, HealthModifier::kRoogug, Health::kRoogug.normal },
            { kBaseHealthPaladin27, HealthModifier::kJargba, Health::kJargba.normal },
            { kBaseHealthPaladin27, HealthModifier::kAggem, Health::kAggem.normal },
            { kBaseHealthWarrior27, HealthModifier::kRamtusk, Health::kRamtusk.normal },
            { kBaseHealthPaladin27, HealthModifier::kHalmgar, Health::kHalmgar.normal },
            { kBaseHealthWarrior27, HealthModifier::kAgathelos, Health::kAgathelos.normal },
            { kBaseHealthWarrior27, HealthModifier::kBlindHunter, Health::kBlindHunter.normal },
            { kBaseHealthPaladin27, HealthModifier::kCharlga, Health::kCharlga.normal },
            { kBaseHealthWarrior27, HealthModifier::kTaintedBlood, Health::kTaintedBlood.normal },
        };
        for (Row const& row : rows)
        {
            double const built = std::ceil(double(row.base) * double(row.modifier));
            CHECK(std::fabs(built - double(row.normal)) <= 5.0);
        }
        // the table (section 3.6)
        CHECK(Health::kRoogug.normal == 42003 && Health::kCharlga.heroic == 500000);
        CHECK(Health::kOurNewAllies == 520000 && Health::kOurNewAllies >= Health::kCharlga.heroic);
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
                std::size_t const call = body.find("RazorfenKraulRework::NoAssist(me);", update);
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
        // the adds S0 binds call it too
        CHECK(Count(ReadFile(dir / "boss_aggem_thorncurse_rework.cpp"), "RazorfenKraulRework::NoAssist(me);") == 2);
        CHECK(Count(ReadFile(dir / "boss_overlord_ramtusk_rework.cpp"), "RazorfenKraulRework::NoAssist(me);") == 2);
    }

    void TestInstanceSource()
    {
        std::string const text = ReadFile(SourceDir() / "instance_razorfen_kraul_rework.cpp");
        CHECK(!text.empty());
        CHECK(Count(text, "InstanceMapScript(kInstanceScriptName, MAP_RAZORFEN_KRAUL)") == 1);
        CHECK(Count(text, "SetBossNumber(kBossCount)") == 1);
        CHECK(Count(text, "SetHeaders(kSaveHeader)") == 1);
        CHECK(Count(text, "RegisterBossSpawn(spawn.guid, spawn.slot)") == 1);
        CHECK(Count(text, "BossStateChangeAllowed(before, uint32(state), _gmSlotWrite)") == 1);
        CHECK(Count(text, "ParseRfkSave(in, save, Heroic())") == 1);
        CHECK(Count(text, "SeedFromCompletedMask(states, GetCompletedEncounterMask())") == 1);
        CHECK(Count(text, "ForceBossState(BOSS_OUR_NEW_ALLIES, DONE)") == 1);
        CHECK(Count(text, "DungeonKit::RollOnce(this, DATA_HALMGAR_ROLL, kRarePresentPct)") == 1);
        CHECK(Count(text, "DungeonKit::RollOnce(this, DATA_HUNTER_ROLL, kRarePresentPct)") == 1);
        CHECK(Count(text, "_armedPull = HardModePull(Heroic(), _hardMode);") == 1);
        CHECK(Count(text, "goblin->AI()->DoAction(kActionEndGoblinArrive);") == 1);     // W32
        // R-1-FW m-2: a walk this load that never arrives is placed by the watch once overdue
        CHECK(Count(text, "AgathelosWalkOverdue(_walk, _walkingThisLoad, _walkAgeMs)") == 1);
        CHECK(Count(text, "_walkingThisLoad && !force && !overdue))") == 1);
        CHECK(Count(text, "WALK_WALKING;\n            _walkAgeMs = 0;") == 1);       // every SetWalk restarts it
        // R-1-B n3: every rare despawn goes through DespawnRare (Halmgar's summons with him)
        CHECK(Count(text, "rare->DespawnOrUnsummon(") == 1);
        CHECK(Count(text, "DespawnRare(rare, ") == 3);
        // the loot bit only through ApplyHardModeLoot, never at a death; the instance never rides a death hook
        CHECK(Count(text, "DungeonKit::SetHardModeLoot(") == 1);
        CHECK(Count(text, "JustDied(") == 0);
        CHECK(Count(text, "AddSC_instance_razorfen_kraul()") == 0);   // the stock one is never registered here
        std::string const loader = ReadFile(SourceDir().parent_path() / "dungeon_bosses_loader.cpp");
        for (char const* call : { "    AddSC_instance_razorfen_kraul_rework();",
            "    AddSC_dungeon_bosses_kraul_commandscript();", "    AddSC_charlga_hard_mode();",
            "    AddSC_npc_willix_defense_rework();", "    AddSC_boss_roogug_rework();",
            "    AddSC_boss_death_speaker_jargba_rework();", "    AddSC_boss_aggem_thorncurse_rework();",
            "    AddSC_boss_overlord_ramtusk_rework();", "    AddSC_boss_earthcaller_halmgar_rework();",
            "    AddSC_boss_agathelos_the_raging_rework();", "    AddSC_boss_blind_hunter_rework();",
            "    AddSC_boss_charlga_razorflank_rework();", "    AddSC_boss_the_tainted_blood_rework();" })
            CHECK(Count(loader, call) == 1);
        std::string const rfkKit = ReadFile(SourceDir() / "RazorfenKraulKit.cpp");
        CHECK(Count(rfkKit, "rule.nonTank = false;") == 1);
        // LaneCharge, Walker and SummonSet moved to the shared kit with the same code (Blackfathom Deeps KT-BFD F80)
        std::string const kit = ReadFile(SourceDir().parent_path() / "Kit" / "DungeonKitLanes.cpp");
        CHECK(Count(rfkKit, "DungeonKit::CleanSpot(ArenaFor(slot), margin)") == 1);
        CHECK(Count(kit, "AddUnitState(UNIT_STATE_IGNORE_PATHFINDING);") == 3);      // W25: the charge, the walks
        CHECK(Count(kit, "ClearUnitState(UNIT_STATE_IGNORE_PATHFINDING);") == 2);
        CHECK(Count(kit, "_core.TakeAll();") == 1);                                   // W15
        // R-1-A m2: the lane's end floor from three origins, and the drawn lane's z band
        CHECK(Count(kit, "LaneEndZPick(moverZ, LaneExpectedEndZ(") == 1);
        CHECK(Count(kit, "strike.zTolerance = std::max(strike.zTolerance, LaneZTolerance(_z, _endZ));") == 1);
        std::string const command = ReadFile(SourceDir() / "RazorfenKraulTestCommand.cpp");
        CHECK(Count(command, "shell.mapId = kMapRazorfenKraul;") == 1);
        // Q registers Willix's AI and the goblins' together with the DT binding (4508, 301875, 301876)
        std::string const willix = ReadFile(SourceDir() / "npc_willix_defense_rework.cpp");
        CHECK(Count(willix, "\n    RegisterDungeonReworkCreatureAI(") == 2);
        // the rares queue their despawn after _Reset (K53)
        for (char const* file : { "boss_earthcaller_halmgar_rework.cpp", "boss_blind_hunter_rework.cpp" })
        {
            std::string const rare = ReadFile(SourceDir() / file);
            std::size_t const reset = rare.find("_Reset();");
            std::size_t const hold = rare.find("HoldAbsentRoll();");
            CHECK(reset != std::string::npos && hold != std::string::npos && reset < hold);
        }
    }
}

int main()
{
    TestSlotsAndIds();
    TestSlices();
    TestEverySlotReload();
    TestEmptyAndLegacySave();
    TestHardMode();
    TestRares();
    TestAgathelosWalk();
    TestWillix();
    TestEndGoblin();
    TestDoneStaysDone();
    TestRooms();
    TestHealth();
    TestNoAssistInEveryBossFile();
    TestInstanceSource();
    return Report("razorfen_kraul_test");
}
