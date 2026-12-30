// Host tests for AvatarOfHakkarLogic.h and boss_avatar_of_hakkar_rework.cpp (D5, the Avatar of Hakkar; the stub WP-S0
// pre-wired, handoff section 3.2): the spell slice, the tag block and the creature slice, the entry and the key, the
// health, and the stub's source rules (NoAssist before UpdateVictim, the arena guard, the registration). D5 extends it
// with its own rules.
#include "../src/SunkenTemple/AvatarOfHakkarLogic.h"
#include "check.h"
#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

using namespace AvatarOfHakkar;
namespace R = SunkenTempleRework;

namespace
{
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

    bool Has(std::string const& text, std::string const& what)
    {
        return text.find(what) != std::string::npos;
    }

    void TestSliceAndTags()
    {
        CHECK(kSpellSlice.first == 223960 && kSpellSlice.last == 224059);
        CHECK(R::kSpellsReservation.Contains(kSpellSlice.first) && R::kSpellsReservation.Contains(kSpellSlice.last));
        CHECK(kSpellsUsed <= kSpellSlice.Size());
        CHECK(kTagBlock.first == 1490 && kTagBlock.last == 1509);
        CHECK(R::kDrillTagBlock.Contains(kTagBlock.first) && R::kDrillTagBlock.Contains(kTagBlock.last));
        CHECK(kCreatureSlice.first == 302150 && kCreatureSlice.last == 302159);
        CHECK(R::kCreaturesReservation.Contains(kCreatureSlice.first)
            && R::kCreaturesReservation.Contains(kCreatureSlice.last));
        CHECK(Tune::kWarnFloorMs >= 1500);
    }

    void TestEntryAndKey()
    {
        CHECK(kSlot == R::SLOT_AVATAR && kSlot == 7);
        CHECK(kEntry == 8443);
        CHECK(kGameObjectSlice.first == 301620 && kGameObjectSlice.last == 301622);
        CHECK(std::string(kKey) == R::kKeyAvatar);
    }

    void TestHealth()
    {
        CHECK(Tune::kHealth.normal == R::Health::kAvatar.normal);
        CHECK(Tune::kHealth.heroic > Tune::kHealth.normal);
    }

    void TestSource()
    {
        std::string const text = ReadFile(SourceDir() / "boss_avatar_of_hakkar_rework.cpp");
        CHECK(!text.empty());
        {
            std::size_t const update = text.find("void UpdateAI(",
                text.find("struct boss_avatar_of_hakkar_rework : public"));
            std::size_t const noAssist = text.find("SunkenTempleRework::NoAssist(me);", update);
            std::size_t const victim = text.find("UpdateVictim()", update);
            CHECK(update != std::string::npos && noAssist != std::string::npos && victim != std::string::npos);
            CHECK(noAssist < victim);
            CHECK(Has(text, "RegisterDungeonReworkCreatureAI(boss_avatar_of_hakkar_rework, "
                "SunkenTempleRework::kInstanceScriptName)"));
            CHECK(Has(text, "BossAI(creature, SLOT_AVATAR)"));
        }
        CHECK(Has(text, "SunkenTempleTest::RegisterBoss(kKey, TestCommands())"));
        CHECK(Has(text, "OnBossPull(me, kKey"));
        CHECK(Has(text, "void AddSC_boss_avatar_of_hakkar_rework()"));
    }
    bool Near(float a, float b, float eps = 0.01f)
    {
        return std::fabs(a - b) <= eps;
    }

    bool HasBeat(std::vector<Beat> const& beats, Beat beat)
    {
        for (Beat b : beats)
            if (b == beat)
                return true;
        return false;
    }

    // G1-TAGS-READY D5 block: the numbers the drills and DC read.
    void TestTagNumbers()
    {
        CHECK(TAG_AV_PLAGUE == 1490);
        CHECK(TAG_AV_DRAIN == 1491);
        CHECK(TAG_AV_DRAIN_SOAK == 1492);
        CHECK(TAG_AV_KEEPER_FED == 1493);
        CHECK(TAG_AV_POOL == 1494);
        CHECK(TAG_AV_AIM == 1495);
        CHECK(TAG_AV_NOVA == 1496);
        CHECK(TAG_AV_DRINK == 1497);
        CHECK(TAG_AV_DRAIN_BAR == 1498);
        CHECK(TAG_AV_PLAGUE_TICK == 1499);
        CHECK(TAG_AV_TANK_HOLD == 1500);
        CHECK(kTagBlock.Contains(TAG_AV_PLAGUE) && kTagBlock.Contains(TAG_AV_TANK_HOLD));
    }

    void TestIds()
    {
        CHECK(SPELL_AV_DRAIN_BAR == kSpellSlice.first);
        CHECK(SPELL_AV_FEED_LOOK == kSpellSlice.first + kSpellsUsed - 1);
        CHECK(kCreatureSlice.Contains(NPC_AV_BLOODKEEPER) && kCreatureSlice.Contains(NPC_AV_POOL));
        CHECK(kGameObjectSlice.Contains(GO_AV_FOCUS));
        CHECK(GO_DOOR_SOUTH == 149432 && GO_DOOR_NORTH == 149433);
        CHECK(JoinsHisFight(NPC_AV_BLOODKEEPER) && !JoinsHisFight(NPC_AV_POOL));
    }

    void TestBeats()
    {
        // One cycle from the pull: every beat once, Nova twice.
        std::vector<Beat> const first = BeatsDue(0, Tune::kCycleMs);
        CHECK(first.size() == kBeats.size());
        CHECK(HasBeat(first, Beat::Corrupt) && HasBeat(first, Beat::Drain) && HasBeat(first, Beat::Tongues));
        // A tick straddling 3 s fires Corrupt only; the cycle repeats every 20 s.
        std::vector<Beat> const corrupt = BeatsDue(2950, 3000);
        CHECK(corrupt.size() == 1 && corrupt[0] == Beat::Corrupt);
        std::vector<Beat> const later = BeatsDue(Tune::kCycleMs + 16900, Tune::kCycleMs + 17000);
        CHECK(later.size() == 1 && later[0] == Beat::Drain);
        CHECK(BeatsDue(3000, 3000).empty());
        // A long tick (a lag spike) fires both Novas.
        std::uint32_t novas = 0;
        for (Beat b : BeatsDue(7000, 17000))
            novas += b == Beat::Nova ? 1 : 0;
        CHECK(novas == 2);
        // The heroic flames' spells: one per feeding, heroic only.
        CHECK(BeatUnlocked(Beat::Corrupt, 0, false) && BeatUnlocked(Beat::Drain, 0, true));
        CHECK(!BeatUnlocked(Beat::Tongues, 4, false));
        CHECK(!BeatUnlocked(Beat::Tongues, 0, true) && BeatUnlocked(Beat::Tongues, 1, true));
        CHECK(!BeatUnlocked(Beat::Lash, 1, true) && BeatUnlocked(Beat::Lash, 2, true));
        CHECK(!BeatUnlocked(Beat::Insanity, 2, true) && BeatUnlocked(Beat::Insanity, 3, true));
    }

    void TestDrink()
    {
        // The fourth heroic feeding: Drain Blood cures nobody.
        CHECK(DrinkCures(3, true) && !DrinkCures(4, true) && DrinkCures(20, false));
        Drink const carrier = DrinkFor(false, true, 0, false);
        CHECK(Near(carrier.pct, 20.f) && carrier.cures && Near(carrier.hurtsHimPct, 1.f) && carrier.healsHimPct == 0.f);
        Drink const cleanTank = DrinkFor(true, false, 0, true);
        CHECK(Near(cleanTank.pct, 30.f) && !cleanTank.weakened && Near(cleanTank.healsHimPct, 3.f));
        Drink const cleanOther = DrinkFor(false, false, 0, false);
        CHECK(Near(cleanOther.pct, 40.f) && cleanOther.weakened && Near(cleanOther.healsHimPct, 1.f));
        CHECK(!DrinkFor(false, true, 4, true).cures);
    }

    void TestFedBonus()
    {
        CHECK(Near(FedBonusPct(0, false), 0.f) && Near(FedBonusPct(4, false), 40.f));
        CHECK(CountedFeeds(9, false) == Tune::kFeedCapNormal);
        CHECK(CountedFeeds(25, true) == Tune::kFeedCeilingHeroic && Near(FedBonusPct(25, true), 200.f));
        CHECK(!CeilingBinds(20, true) && CeilingBinds(21, true) && !CeilingBinds(30, false));
        // Decision 59: normal grows the plague and Blood Nova only; heroic grows every avoidable hit.
        CHECK(Near(HitPct(Hit::Plague, 2, false), 4.f * 1.2f) && Near(HitPct(Hit::Nova, 2, false), 15.f * 1.2f));
        CHECK(Near(HitPct(Hit::Drink, 2, false), 20.f) && Near(HitPct(Hit::CleanDrink, 2, false), 40.f));
        CHECK(Near(HitPct(Hit::Drink, 2, true), 30.f * 1.2f) && Near(HitPct(Hit::Pool, 2, true), 20.f * 1.2f));
        CHECK(Near(HitPct(Hit::CleanDrink, 1, true), 50.f * 1.1f));
        // A hard mode never drops below heroic: every heroic base at least the normal one.
        for (Hit h : { Hit::Plague, Hit::Nova, Hit::Drink, Hit::CleanDrink })
            CHECK(BasePct(h, true) >= BasePct(h, false));
    }

    void TestCarriersAndJumps()
    {
        CHECK(CarriersToPick(5, false) == 2 && CarriersToPick(5, true) == 3);
        CHECK(CarriersToPick(1, true) == 1 && CarriersToPick(0, false) == 0);
        CHECK(JumpReaches(5.f, 0.f, false) && !JumpReaches(5.1f, 0.f, false));
        CHECK(JumpReaches(8.f, 0.f, true) && !JumpReaches(8.1f, 0.f, true));
        CHECK(!JumpReaches(1.f, Tune::kJumpZYd + 1.f, true) && JumpReaches(1.f, -Tune::kJumpZYd, true));
        CHECK(CarrierEmote({ "Ann" }) == "Ann carries Corrupted Blood. Keep away from them!");
        CHECK(CarrierEmote({ "Ann", "Bob" }) == "Ann and Bob carry Corrupted Blood. Keep away from them!");
        CHECK(CarrierEmote({ "Ann", "Bob", "Cy" }) == "Ann, Bob and Cy carry Corrupted Blood. Keep away from them!");
    }

    // R-1 GB m1: the drink lands at 20 s, the plague ticks at the same _fightMs before the 1 s cure: a drunk carrier
    // (in _toCure) passes nothing on; a carrier not yet drunk still does.
    void TestPlagueSkipsDrunkCarriers()
    {
        for (bool heroic : { false, true })
        {
            std::vector<PlagueBody> bodies{
                { { 0.f, 0.f }, 0.f, true, true },      // drunk carrier, cure pending
                { { 3.f, 0.f }, 0.f, false, false },    // the just-drunk tank 3 yd away: stays clean
            };
            CHECK(PlagueJumps(bodies, heroic).empty());
            bodies[0].drunk = false;                    // the same carrier, not drunk: it jumps
            std::vector<std::size_t> const caught = PlagueJumps(bodies, heroic);
            CHECK(caught.size() == 1 && caught[0] == 1);
        }
        // Two carriers, one drunk: only the other one's neighbors catch it, each once.
        std::vector<PlagueBody> const mix{
            { { 0.f, 0.f }, 0.f, true, true },
            { { 20.f, 0.f }, 0.f, true, false },
            { { 2.f, 0.f }, 0.f, false, false },        // next to the drunk one: clean
            { { 22.f, 0.f }, 0.f, false, false },       // next to the live one: caught
            { { 21.f, 1.f }, 0.f, false, false },       // caught
            { { 21.f, 0.f }, 10.f, false, false },      // out of the z band: clean
        };
        std::vector<std::size_t> const caught = PlagueJumps(mix, false);
        CHECK(caught.size() == 2 && caught[0] == 3 && caught[1] == 4);
    }

    void TestKeepersAndFlames()
    {
        std::vector<Door> const w0 = WaveDoors(0, false);
        std::vector<Door> const w1 = WaveDoors(1, false);
        CHECK(w0.size() == 1 && w1.size() == 1 && w0[0] == Door::North && w1[0] == Door::South);
        CHECK(WaveDoors(0, true).size() == 2);
        CHECK(Near(DoorPoint(Door::North).x, R::kAvatarDoorNorth.x) && Near(DoorPoint(Door::South).x,
            R::kAvatarDoorSouth.x));

        // R-1 #7 A: the Bloodkeepers enter at the alcove's mouth, about 42 yd out (the flames' ring), inside the arena;
        // the walk to the door's nearest flame stays near 15 s (the rule 20 window) and 38 to 42.5 yd from the middle.
        auto const arena = R::AvatarArena();
        for (Door door : { Door::North, Door::South })
        {
            R::Point3 const at = KeeperSpawn(door);
            float const out = DungeonKit::Distance(at.XY(), R::kAvatarFocus.XY());
            CHECK(Near(out, Tune::kKeeperSpawnYd, 0.05f) && out <= 42.5f);
            CHECK(arena.Contains(at.XY(), at.z));
            CHECK(DungeonKit::Distance(at.XY(), DoorPoint(door).XY()) > 10.f);     // not at the door any more
            std::array<FlameState, Tune::kFlames> const none{};
            std::optional<std::uint32_t> const flame = PickFlame(at.XY(), none, false);
            CHECK(flame.has_value());
            if (!flame)
                continue;
            std::uint32_t const ms = KeeperWalkMs(at.XY(), *flame);
            CHECK(ms >= 14500 && ms <= 15500);
            R::Vec2 const f = R::kAvatarFlames[*flame].XY();
            for (int i = 0; i <= 20; ++i)
            {
                float const t = float(i) / 20.f;
                R::Vec2 const p{ at.x + (f.x - at.x) * t, at.y + (f.y - at.y) * t };
                float const r = DungeonKit::Distance(p, R::kAvatarFocus.XY());
                CHECK(r >= 38.f && r <= 42.6f);
            }
        }
        // The heroic pair (one by each door) enters 80 yd apart, not the doors' 102.
        CHECK(Near(DungeonKit::Distance(KeeperSpawn(Door::North).XY(), KeeperSpawn(Door::South).XY()), 80.f, 0.1f));

        std::array<FlameState, Tune::kFlames> flames{};
        // From the north door (east, x -416) the nearest flames are 0 and 3 (x -435).
        std::optional<std::uint32_t> const first = PickFlame(R::kAvatarDoorNorth.XY(), flames, false);
        CHECK(first && (*first == 0 || *first == 3));
        flames[0].feeds = 1;
        flames[3].reserved = true;
        std::optional<std::uint32_t> const next = PickFlame(R::kAvatarDoorNorth.XY(), flames, false);
        CHECK(next && (*next == 1 || *next == 2));
        for (FlameState& f : flames)
        {
            f.feeds = 1;
            f.reserved = false;
        }
        CHECK(!PickFlame(R::kAvatarDoorNorth.XY(), flames, false));      // normal: four at most
        flames[2].feeds = 2;
        flames[1].feeds = 3;
        std::optional<std::uint32_t> const heroic = PickFlame(R::kAvatarDoorNorth.XY(), flames, true);
        CHECK(heroic && (*heroic == 0 || *heroic == 3));            // the least-fed, nearest among equals
        flames[0].reserved = true;
        flames[3].reserved = true;
        std::optional<std::uint32_t> const rest = PickFlame(R::kAvatarDoorNorth.XY(), flames, true);
        CHECK(rest && *rest == 2);
    }

    void TestPoolsAndRule20()
    {
        CHECK(Near(PoolScale(Tune::kPoolQuadHalfYd), 1.f));
        CHECK(Near(PoolScale(4.f), 4.f / 5.04f) && Near(PoolScale(5.f), 5.f / 5.04f));
        // Rule 20: a wave's health over its 15 s walk, against the group's DPS (3 DPS players).
        CHECK(Near(KeeperWaveDps(false), 800.f, 1.f) && Near(KeeperWaveDps(true), 2666.7f, 1.f));
        CHECK(Near(KeeperWaveShare(false), 0.444f) && Near(KeeperWaveShare(true), 0.711f));
    }

    // Section 7 #1 A: Cause Insanity is never a bot dispel nor a hostile player aura; the three scripts register.
    void TestSourceRules()
    {
        std::string const text = ReadFile(SourceDir() / "boss_avatar_of_hakkar_rework.cpp");
        CHECK(!Has(text, "dispels.emplace_back(SPELL_AV_CAUSE_INSANITY"));
        CHECK(!Has(text, "hostilePlayerAuras"));
        CHECK(Has(text, "d.dispels.emplace_back(SPELL_AV_TONGUES"));
        CHECK(Has(text, "RegisterDungeonReworkCreatureAI(npc_hakkari_bloodkeeper_rework, "
            "SunkenTempleRework::kInstanceScriptName)"));
        CHECK(Has(text, "RegisterDungeonReworkGameObjectAI(go_sunk_avatar_focus, "
            "SunkenTempleRework::kInstanceScriptName)"));
        CHECK(Has(text, "void Cleanup()"));
        CHECK(Has(text, "LogSummary(me, kKey"));
        for (char const* tag : { "TAG_AV_PLAGUE)", "TAG_AV_DRAIN)", "TAG_AV_DRAIN_SOAK)", "TAG_AV_KEEPER_FED)",
            "TAG_AV_POOL)", "TAG_AV_AIM)", "TAG_AV_NOVA)", "TAG_AV_DRINK)", "TAG_AV_PLAGUE_TICK)",
            "TAG_AV_TANK_HOLD)" })
            CHECK(Has(text, tag));
        CHECK(Has(text, ".tag = TAG_AV_DRAIN_BAR"));
        // R-1 GB m1 / N-1 / #7 A: the tick reads the cure list, a pool's new carrier refreshes the bots' view, and the
        // Bloodkeepers enter at KeeperSpawn (never at the door point).
        CHECK(Has(text, "_toCure.count(p->GetGUID())") && Has(text, "PlagueJumps(bodies, _heroic)"));
        CHECK(Has(text, "ai->_carriersChanged = true") && Has(text, "if (_carriersChanged)"));
        CHECK(Has(text, "Point3 const from = KeeperSpawn(door)") && !Has(text, "Point3 const from = DoorPoint(door)"));
    }
}

namespace
{
    // WP Q: his death fills the Egg of Hakkar of each holder of The God Hakkar (3528), on either difficulty.
    void TestEggFill()
    {
        CHECK(Egg::QUEST_GOD_HAKKAR == 3528u);
        CHECK(Egg::ITEM_EGG == 10465u);
        CHECK(Egg::ITEM_FILLED_EGG == 10662u);
        CHECK(Egg::FillsEgg(true, true, false));
        CHECK(!Egg::FillsEgg(false, true, false));     // no quest, a complete one or a rewarded one: never
        CHECK(!Egg::FillsEgg(true, false, false));     // no empty egg in the bags
        CHECK(!Egg::FillsEgg(true, true, true));       // a filled egg already (the quest is complete)

        std::string const text = ReadFile(SourceDir() / "boss_avatar_of_hakkar_rework.cpp");
        std::size_t const died = text.find("void JustDied(Unit* killer) override");
        std::size_t const fill = text.find("FillEggs();", died);
        std::size_t const done = text.find("EventDone(me);", died);
        CHECK(died != std::string::npos && fill != std::string::npos && done != std::string::npos && done < fill);
        // the whole map, both difficulties: no heroic or difficulty check in the fill
        std::size_t const body = text.find("void FillEggs()");
        std::size_t const end = text.find("\n    }\n", body);
        CHECK(body != std::string::npos && end != std::string::npos);
        std::string const fillBody = text.substr(body, end - body);
        CHECK(Has(fillBody, "me->GetMap()->GetPlayers()"));
        CHECK(Has(fillBody, "FillEgg(ref.GetSource())"));
        CHECK(!Has(fillBody, "Heroic") && !Has(fillBody, "_heroic"));

        // One player's fill (SunkenTempleShared FillEgg, shared by the death and the catch-up).
        std::string const shared = ReadFile(SourceDir() / "SunkenTempleShared.cpp");
        std::size_t const one = shared.find("bool FillEgg(Player* player)");
        std::size_t const oneEnd = shared.find("\n    }\n", one);
        CHECK(one != std::string::npos && oneEnd != std::string::npos);
        std::string const oneBody = shared.substr(one, oneEnd - one);
        CHECK(Has(oneBody, "GetQuestStatus(Egg::QUEST_GOD_HAKKAR) == QUEST_STATUS_INCOMPLETE"));
        CHECK(Has(oneBody, "HasItemCount(Egg::ITEM_EGG, 1, false)"));      // bags only: the slot it frees is used
        CHECK(Has(oneBody, "DestroyItemCount(Egg::ITEM_EGG, 1, true)"));
        CHECK(Has(oneBody, "AddItem(Egg::ITEM_FILLED_EGG, 1)"));
        CHECK(Has(oneBody, "AddItem(Egg::ITEM_EGG, 1)"));                  // a failed store gives the egg back
        CHECK(oneBody.find("DestroyItemCount") < oneBody.find("AddItem(Egg::ITEM_FILLED_EGG"));
        CHECK(!Has(oneBody, "Heroic") && !Has(oneBody, "GetPlayers"));
    }

    // F-Q (Q-BATCH #4 A): the catch-up. A holder who was off the map at the death (released, logged out) or took the
    // quest later is filled as he enters, once slot 7 is DONE; only the entering player, only on this map.
    void TestEggCatchUp()
    {
        CHECK(Egg::CatchUpFill(true, true));
        CHECK(!Egg::CatchUpFill(false, true));      // the Avatar alive, unpulled or reset: never
        CHECK(!Egg::CatchUpFill(true, false));      // a player off this map: never (another map's thread)
        CHECK(!Egg::CatchUpFill(false, false));

        std::string const text = ReadFile(SourceDir() / "instance_sunken_temple_rework.cpp");
        std::size_t const body = text.find("void OnPlayerEnter(Player* player) override");
        std::size_t const end = text.find("\n        }\n", body);
        CHECK(body != std::string::npos && end != std::string::npos);
        std::string const enter = text.substr(body, end - body);
        CHECK(Has(enter, "InstanceScript::OnPlayerEnter(player)"));
        CHECK(Has(enter, "Egg::CatchUpFill(Slot(SLOT_AVATAR) == DONE, player->FindMap() == instance)"));
        CHECK(Has(enter, "FillEgg(player)"));
        CHECK(enter.find("CatchUpFill") < enter.find("FillEgg(player)"));
        CHECK(!Has(enter, "GetPlayers") && !Has(enter, "Heroic"));    // the entering player alone, both difficulties
    }
}

int main()
{
    TestSliceAndTags();
    TestEntryAndKey();
    TestHealth();
    TestSource();
    TestTagNumbers();
    TestIds();
    TestBeats();
    TestDrink();
    TestFedBonus();
    TestCarriersAndJumps();
    TestPlagueSkipsDrunkCarriers();
    TestKeepersAndFlames();
    TestPoolsAndRule20();
    TestSourceRules();
    TestEggFill();
    TestEggCatchUp();
    return Report("sunk_avatar_test");
}
