// Host tests for the T1 world bosses' open-world framework (WP-WS0; HANDOFF section 3.2, section 5): the contract
// (entries, slices against ids.yaml, the section 3.6 health table, respawn), the lockout book (keyed on release, a
// battle resurrection escapes, marks cleared at a fight's end, section 7 #4 A), the live-fight table (add, prune,
// lookup, per-map isolation, deaths by the boss or his summons), the evade reasons, the test knobs (the scale and the
// floor only from `.wbtest` and SIM-K), the pull latch, the loot count, the ground rule with a fake height function,
// and the source wiring (every boss on the frame, the loader line, the scope feed, the leash latch).
#include "../src/WorldBosses/WorldBossKitLogic.h"
#include "../src/WorldBosses/WorldBossesRework.h"
#include "DungeonKitRaidCount.h"
#include "check.h"
#include <cmath>
#include <filesystem>
#include <fstream>
#include <optional>
#include <regex>
#include <set>
#include <sstream>
#include <string>
#include <vector>

using namespace WorldBossesRework;
using namespace WorldBossKit;

namespace
{
    std::string ReadFile(std::filesystem::path const& path)
    {
        std::ifstream in(path);
        std::stringstream text;
        text << in.rdbuf();
        return text.str();
    }

    std::filesystem::path ModuleDir()
    {
        return std::filesystem::absolute(std::filesystem::path(__FILE__)).parent_path().parent_path();
    }

    std::filesystem::path SourceDir()
    {
        return ModuleDir() / "src" / "WorldBosses";
    }

    std::size_t Count(std::string const& text, std::string const& what)
    {
        std::size_t n = 0;
        for (std::size_t at = text.find(what); at != std::string::npos; at = text.find(what, at + what.size()))
            ++n;
        return n;
    }

    bool Near(float a, float b, float eps = 0.01f)
    {
        return std::fabs(a - b) <= eps;
    }

    // ---- the contract ----------------------------------------------------------------------------------------------
    void TestContract()
    {
        CHECK(kBosses.size() == 2);
        CHECK(BossByEntry(NPC_AZUREGOS) == &kAzuregos);
        CHECK(BossByEntry(NPC_LORD_KAZZAK) == &kKazzak);
        CHECK(BossByEntry(1) == nullptr);
        CHECK(BossByKey("azuregos") == &kAzuregos);
        CHECK(BossByKey("Kazzak") == &kKazzak);
        CHECK(BossByKey("a2") == &kAzuregos);
        CHECK(BossByKey("K2") == &kKazzak);
        CHECK(BossByKey("onyxia") == nullptr);
        CHECK(BossByKey("") == nullptr);

        CHECK(kAzuregos.map == kMapKalimdor && kKazzak.map == kMapEasternKingdoms);
        CHECK(std::string(kAzuregos.scriptName) == "boss_azuregos_rework");
        CHECK(std::string(kKazzak.scriptName) == "boss_lord_kazzak_rework");
        CHECK(kAzuregos.spawnGuid == 52349 && kKazzak.spawnGuid == 5300002);
        CHECK(kAzuregos.pathId == 523490 && kKazzak.pathId == 53000020);
        CHECK(kRespawnSeconds == 259200);
        CHECK(kTestCorpseMs == 600000);
        CHECK(kLeashRadius == 150.f && kLockoutRadius == 50.f);
        CHECK(kLockoutMarkMs == 900000);
        CHECK(kPollMs == DungeonKit::RaidCount::kPollMs);
        CHECK(std::string(kLogDungeon) == "world-bosses");
        CHECK(std::string(kTestCommand) == "wbtest");
        // Text groups: stock Azuregos 0-2, Kazzak 0-7 (FS 4.4): new lines start after them.
        CHECK(kAzuregos.firstNewTextGroup == 3 && kKazzak.firstNewTextGroup == 8);
        // The test spots (NAVMESH section 4): A2 on the plateau (z 94-110), K2 on the basin floor (z -1 to 6).
        CHECK(kAzuregos.testSpot.z >= 94.f && kAzuregos.testSpot.z <= 110.f);
        CHECK(kKazzak.testSpot.z >= -1.f && kKazzak.testSpot.z <= 6.f);
        // The patrol start is within a few yards of Azuregos's spawn row; Kazzak's row stands ~98 yd off his node 1.
        CHECK(std::hypot(kAzuregos.spawn.x - kAzuregos.pathStart.x, kAzuregos.spawn.y - kAzuregos.pathStart.y) < 5.f);
        CHECK(std::hypot(kKazzak.spawn.x - kKazzak.pathStart.x, kKazzak.spawn.y - kKazzak.pathStart.y) > 90.f);
        CHECK(ACTION_PULL > 1000);
    }

    void TestSlices()
    {
        CHECK(kSpellsReservation.first == 215200 && kSpellsReservation.last == 215399);
        std::uint32_t next = kSpellsReservation.first;
        for (IdSlice const& s : kSpellSlices)
        {
            CHECK(s.first == next);
            CHECK(s.first <= s.last);
            next = s.last + 1;
        }
        CHECK(next == kSpellsReservation.last + 1);
        next = kCreaturesReservation.first;
        for (IdSlice const& s : kCreatureSlices)
        {
            CHECK(s.first == next);
            next = s.last + 1;
        }
        CHECK(next == kCreaturesReservation.last + 1);
        CHECK(kCreaturesKazzak.Contains(301315) && kCreaturesKazzak.Contains(301318));
        CHECK(kSpellsAzuregos.Contains(kSuggestedMarkOfFrost) && kSpellsAzuregos.Contains(kSuggestedAuraOfFrost));
        CHECK(kSpellsKazzak.Contains(kSuggestedSiphonedSoulMark) && kSpellsKazzak.Contains(kSuggestedSiphonedSoul));

        // ids.yaml `world_bosses_t1` (WB-0) holds the same blocks.
        std::filesystem::path const ids = ModuleDir().parent_path().parent_path() / "apps" / "dbc-tools" / "source" /
            "ids.yaml";
        if (!std::filesystem::exists(ids))
        {
            std::printf("skip ids.yaml check (%s not found)\n", ids.string().c_str());
            return;
        }
        std::string const text = ReadFile(ids);
        std::size_t const at = text.find("  world_bosses_t1:");
        CHECK(at != std::string::npos);
        if (at == std::string::npos)
            return;
        std::string const block = text.substr(at, 400);
        CHECK(block.find("spell: {start: 215200, end: 215399}") != std::string::npos);
        CHECK(block.find("creature: {start: 301300, end: 301339}") != std::string::npos);
        CHECK(block.find("spellvisual: {start: 90850, end: 90899}") != std::string::npos);
        CHECK(block.find("creaturedisplayinfo: {start: 90900, end: 90919}") != std::string::npos);

        // dbc-tools' twin of this contract (source/npcs/world_bosses_t1/_common.py, WS0) holds the same numbers.
        std::filesystem::path const common = ids.parent_path() / "npcs" / "world_bosses_t1" / "_common.py";
        std::string const py = ReadFile(common);
        CHECK(!py.empty());
        for (std::string const line : {
                 "AZUREGOS = 6109\n", "LORD_KAZZAK = 12397\n", "SCRIPT_AZUREGOS = 'boss_azuregos_rework'\n",
                 "SCRIPT_KAZZAK = 'boss_lord_kazzak_rework'\n", "SPAWN_GUID_AZUREGOS = 52349\n",
                 "SPAWN_GUID_KAZZAK = 5300002\n", "PATH_AZUREGOS = 523490\n", "PATH_KAZZAK = 53000020\n",
                 "RESPAWN_SECONDS = 259200\n", "HEALTH_PER_PLAYER_AZUREGOS = 335000\n",
                 "HEALTH_PER_PLAYER_KAZZAK = 198000\n", "FIRST_NEW_TEXT_GROUP_AZUREGOS = 3\n",
                 "FIRST_NEW_TEXT_GROUP_KAZZAK = 8\n", "SPELLS_AZUREGOS = (215220, 215289)\n",
                 "SPELLS_KAZZAK = (215290, 215369)\n", "CREATURES_KAZZAK = (301315, 301334)\n",
                 "SUGGESTED_MARK_OF_FROST = 215244\n", "SUGGESTED_SIPHONED_SOUL = 215314\n",
                 "LOCKOUT_MARK_MS = 15 * 60 * 1000\n" })
        {
            bool const found = py.find(line) != std::string::npos;
            CHECK(found);
            if (!found)
                std::printf("  _common.py lacks: %s", line.c_str());
        }
    }

    // Section 3.6: health = per player x the clamped held count; loot = floor(held / 5), unclamped, minimum 1.
    void TestHealthAndLoot()
    {
        using DungeonKit::RaidCount::HealthFor;
        using DungeonKit::RaidCount::LootItems;
        CHECK(HealthFor(10, kAzuregos.healthPerPlayer) == 3350000);
        CHECK(HealthFor(20, kAzuregos.healthPerPlayer) == 6700000);
        CHECK(HealthFor(30, kAzuregos.healthPerPlayer) == 10050000);
        CHECK(HealthFor(40, kAzuregos.healthPerPlayer) == 13400000);
        CHECK(HealthFor(10, kKazzak.healthPerPlayer) == 1980000);
        CHECK(HealthFor(20, kKazzak.healthPerPlayer) == 3960000);
        CHECK(HealthFor(30, kKazzak.healthPerPlayer) == 5940000);
        CHECK(HealthFor(40, kKazzak.healthPerPlayer) == 7920000);
        CHECK(HealthFor(5, kKazzak.healthPerPlayer) == 1980000);     // clamped up to 10
        CHECK(HealthFor(45, kKazzak.healthPerPlayer) == 7920000);    // clamped down to 40
        CHECK(LootItems(1) == 1 && LootItems(5) == 1 && LootItems(10) == 2 && LootItems(20) == 4);
        CHECK(LootItems(30) == 6 && LootItems(40) == 8 && LootItems(45) == 9);
    }

    // ---- the lockout book (section 3.2 item 6) ----------------------------------------------------------------------
    void TestLockoutBook()
    {
        LockoutBook book;
        Key const tank = 11, healer = 12, mage = 13, stranger = 99;
        book.Seen(tank);
        book.Seen(healer);
        book.Seen(mage);

        // A stranger never seen in the fight: his death is not this fight's (unless the boss or a summon killed him).
        CHECK(!book.Died(stranger));
        CHECK(!book.Released(stranger));
        CHECK(book.Deaths() == 0);

        // Marked on release, never on death.
        CHECK(book.Died(tank));
        CHECK(book.IsDead(tank) && !book.IsMarked(tank));
        CHECK(!book.Died(tank));                    // the second hook of the same death does not count again
        CHECK(book.Deaths() == 1);
        CHECK(book.Released(tank));
        CHECK(book.IsMarked(tank) && !book.IsDead(tank));
        CHECK(!book.Released(tank));                // one mark per death

        // A battle resurrection before release escapes (rulings 22, 37).
        CHECK(book.Died(healer));
        book.Raised(healer);
        CHECK(!book.IsDead(healer));
        CHECK(!book.Released(healer));
        CHECK(!book.IsMarked(healer));
        CHECK(book.Deaths() == 2);

        // A raise after release (the corpse run, a spirit healer) keeps the mark.
        book.Raised(tank);
        CHECK(book.IsMarked(tank));

        // The scan's effect uses the mark up; dying again in the same fight marks again at the next release.
        CHECK(book.Applied(tank));
        CHECK(!book.IsMarked(tank));
        CHECK(!book.Applied(tank));
        CHECK(book.Died(tank));
        CHECK(book.Released(tank));
        CHECK(book.IsMarked(tank));
        CHECK(book.Deaths() == 3);

        // Killed by the boss or a summon without ever being seen: counts.
        CHECK(book.Died(stranger, true));
        CHECK(book.WasSeen(stranger));
        CHECK(book.Released(stranger));

        // A mark that went away on its own (expired) is forgotten without an effect.
        book.Unmark(stranger);
        CHECK(!book.IsMarked(stranger));

        // The fight ends: every mark and effect of this fight to strip, then an empty book (section 7 #4 A).
        CHECK(book.Died(mage));
        CHECK(book.Released(mage));
        LockoutBook::Cleared const cleared = book.Clear();
        CHECK((std::set<Key>(cleared.marked.begin(), cleared.marked.end()) == std::set<Key>{ tank, mage }));
        CHECK((std::set<Key>(cleared.affected.begin(), cleared.affected.end()) == std::set<Key>{ tank }));
        CHECK(book.SeenCount() == 0 && book.DeadCount() == 0 && book.MarkedCount() == 0 && book.AffectedCount() == 0);
        CHECK(book.Deaths() == 0);
        // After the end a release marks nothing (the lockout covers only the fight you died in).
        CHECK(!book.Released(mage));
    }

    // ---- the live-fight table (section 3.2 item 2) ------------------------------------------------------------------
    FightRecord Record(std::uint32_t map, Key boss, char const* key, std::uint32_t mark, std::uint32_t effect)
    {
        FightRecord r;
        r.map = map;
        r.boss = boss;
        r.bossKey = key;
        r.markSpell = mark;
        r.effectSpell = effect;
        return r;
    }

    void TestFightTable()
    {
        FightTable table;
        CHECK(table.Empty());
        Key const azuregos = 1000, kazzak = 2000, shade = 2001;
        CHECK(!table.Open(Record(kMapKalimdor, azuregos, "azuregos", kSuggestedMarkOfFrost, kSuggestedAuraOfFrost)));
        CHECK(!table.Open(Record(kMapEasternKingdoms, kazzak, "kazzak", kSuggestedSiphonedSoulMark,
            kSuggestedSiphonedSoul)));
        CHECK(table.Size() == 2);
        CHECK(table.Find(kMapKalimdor, azuregos) != nullptr);
        CHECK(table.Find(kMapEasternKingdoms, azuregos) == nullptr);      // the key is (map, boss)
        // A re-open of the same key replaces the stale record.
        CHECK(table.Open(Record(kMapKalimdor, azuregos, "azuregos", kSuggestedMarkOfFrost, kSuggestedAuraOfFrost)));
        CHECK(table.Size() == 2);

        Key const p1 = 1, p2 = 2, p3 = 3;
        table.Find(kMapKalimdor, azuregos)->book.Seen(p1);
        table.Find(kMapEasternKingdoms, kazzak)->book.Seen(p2);

        // Per map: p1 dying on map 0 is nothing to Azuregos's fight on map 1.
        CHECK(table.NoteDeath(kMapEasternKingdoms, p1).empty());
        std::vector<DeathNote> const d1 = table.NoteDeath(kMapKalimdor, p1);
        CHECK(d1.size() == 1 && d1[0].bossKey == "azuregos" && d1[0].deaths == 1 && d1[0].boss == azuregos);
        // A death by the boss's summon counts though p3 was never seen.
        std::vector<DeathNote> const d3 = table.NoteDeath(kMapEasternKingdoms, p3, shade, kazzak);
        CHECK(d3.size() == 1 && d3[0].bossKey == "kazzak");
        // A death by the boss himself, likewise.
        CHECK(table.NoteDeath(kMapEasternKingdoms, 4, kazzak).size() == 1);
        // A death by something else of an unseen player: not this fight's.
        CHECK(table.NoteDeath(kMapEasternKingdoms, 5, 777, 0).empty());

        // Release: one mark order per fight with a lockout that saw the death.
        std::vector<MarkOrder> const o1 = table.NoteRelease(kMapKalimdor, p1);
        CHECK(o1.size() == 1 && o1[0].markSpell == kSuggestedMarkOfFrost && o1[0].bossKey == "azuregos");
        CHECK(table.NoteRelease(kMapKalimdor, p1).empty());
        CHECK(table.NoteRelease(kMapKalimdor, p2).empty());               // p2 fights on map 0

        // A battle resurrection on the map forgets the unreleased death.
        CHECK(table.NoteDeath(kMapEasternKingdoms, p2).size() == 1);
        table.NoteRaised(kMapEasternKingdoms, p2);
        CHECK(table.NoteRelease(kMapEasternKingdoms, p2).empty());

        // A fight with no lockout spells marks nobody.
        Key const p6 = 6;
        CHECK(!table.Open(Record(kMapKalimdor, 3000, "azuregos", 0, 0)));
        table.Find(kMapKalimdor, 3000)->book.Seen(p6);
        CHECK(table.NoteDeath(kMapKalimdor, p6).size() == 1);
        CHECK(table.NoteRelease(kMapKalimdor, p6).empty());

        // p1, marked and raised at his corpse, dies again in Azuregos's fight: a new death, a new mark at release.
        std::vector<DeathNote> const again = table.NoteDeath(kMapKalimdor, p1);
        CHECK(again.size() == 1 && again[0].boss == azuregos && again[0].deaths == 2);
        CHECK(table.NoteRelease(kMapKalimdor, p1).size() == 1);

        // Prune: only the asked map, only the bosses gone.
        std::vector<FightRecord> const pruned = table.PruneMap(kMapKalimdor, [](Key boss) { return boss == 3000; });
        CHECK(pruned.size() == 1 && pruned[0].boss == 3000);
        CHECK(table.Size() == 2);
        CHECK(table.PruneMap(kMapKalimdor, [](Key) { return false; }).empty());
        CHECK(table.PruneMap(7, [](Key) { return true; }).empty());

        // Close hands back the record with its book (the marks to strip).
        std::optional<FightRecord> closed = table.Close(kMapKalimdor, azuregos);
        CHECK(closed.has_value() && closed->book.IsMarked(p1));
        CHECK(!table.Close(kMapKalimdor, azuregos).has_value());
        CHECK(table.Size() == 1);
        // After the close, Azuregos's dead do not mark (their fight is over).
        CHECK(table.NoteRelease(kMapKalimdor, p1).empty());

        std::size_t seen = 0;
        table.ForEach([&seen](FightRecord const&) { ++seen; });
        CHECK(seen == 1);
    }

    // ---- evade reasons, knobs, latch --------------------------------------------------------------------------------
    void TestEvadeReasons()
    {
        CHECK(EvadeReasonFor(true, false, 180.f, kLeashRadius) == FightEnd::Gm);
        CHECK(EvadeReasonFor(false, false, 180.f, kLeashRadius) == FightEnd::Wipe);
        CHECK(EvadeReasonFor(false, true, 150.5f, kLeashRadius) == FightEnd::Leash);
        CHECK(EvadeReasonFor(false, true, 150.f, kLeashRadius) == FightEnd::Evade);
        CHECK(EvadeReasonFor(false, true, 10.f, kLeashRadius) == FightEnd::Evade);
        CHECK(std::string(FightEndName(FightEnd::Leash)) == "leash");
        CHECK(std::string(FightEndName(FightEnd::Wipe)) == "wipe");
        CHECK(std::string(FightEndName(FightEnd::Gm)) == "gm");
        CHECK(std::string(FightEndName(FightEnd::Kill)) == "kill");
        CHECK(std::string(FightEndName(FightEnd::Evade)) == "other");

        // Review R-1 m5: only a seen player still at the fight keeps an evade from being a wipe.
        CHECK(kWipePresenceYd == 200.f);
        CHECK(PresentAtEvade(true, true, 400.f, kWipePresenceYd));         // on the threat list, wherever
        CHECK(PresentAtEvade(true, false, 200.f, kWipePresenceYd));        // near the pull point
        CHECK(!PresentAtEvade(true, false, 264.f, kWipePresenceYd));       // revived at the spirit healer
        CHECK(!PresentAtEvade(false, true, 10.f, kWipePresenceYd));        // dead
        // The raid at the boss died; a bot revived 300 yd away is alive: still a wipe.
        bool const anyPresent = PresentAtEvade(false, false, 5.f, kWipePresenceYd)
            || PresentAtEvade(true, false, 300.f, kWipePresenceYd);
        CHECK(EvadeReasonFor(false, anyPresent, 10.f, kLeashRadius) == FightEnd::Wipe);
        // A raid that dragged him past the leash stands within the presence range: a leash.
        CHECK(EvadeReasonFor(false, PresentAtEvade(true, false, 185.f, kWipePresenceYd), 151.f, kLeashRadius)
            == FightEnd::Leash);
    }

    // ---- `.wbtest` on real spawn rows and forgotten summons (review R-1 M1, m3) -------------------------------------
    void TestTestSafety()
    {
        CHECK(kTestForceMs == 600000);
        CHECK(kTestIdleDespawnMs == 900000);
        // SIM-K's longest idle stretch on a summon is the pre-pull buff phase, capped at 10 min (ITERATION_GAP_MS);
        // its summons have no idle limit anyway, but `.wbtest spawn` must outlast a GM's own setup.
        CHECK(kTestIdleDespawnMs > 10u * 60u * 1000u);

        // A summon always; a spawn row only inside the force window.
        CHECK(TestActionAllowed(true, 5000, 0));
        CHECK(!TestActionAllowed(false, 5000, 0));
        CHECK(TestActionAllowed(false, 5000, 5001));
        CHECK(!TestActionAllowed(false, 5001, 5001));

        // Knobs on an idle spawn row lapse when the window closes; a summon's and a fight's stay.
        CHECK(KnobsLapse(false, false, true, 7000, 7000));
        CHECK(!KnobsLapse(false, false, true, 6999, 7000));
        CHECK(!KnobsLapse(false, true, true, 9000, 7000));
        CHECK(!KnobsLapse(true, false, true, 9000, 0));
        CHECK(!KnobsLapse(false, false, false, 9000, 0));

        // The idle despawn: diff-counted, reset by any busy update, never with a 0 limit.
        IdleExpiry never;
        CHECK(!never.Tick(kTestIdleDespawnMs * 2, true));
        IdleExpiry idle;
        idle.limitMs = kTestIdleDespawnMs;
        bool expired = false;
        for (std::uint32_t t = 0; t < 14u * 60u; ++t)
            expired = idle.Tick(1000, true) || expired;
        CHECK(!expired && idle.idleMs == 14u * 60u * 1000u);
        CHECK(!idle.Tick(1000, false) && idle.idleMs == 0);                 // a pull (or combat) starts it again
        for (std::uint32_t t = 0; t < 15u * 60u - 1u; ++t)
            expired = idle.Tick(1000, true) || expired;
        CHECK(!expired);
        CHECK(idle.Tick(1000, true));                                       // the 900th idle second
        IdleExpiry big;
        big.limitMs = 1000;
        big.idleMs = 999;
        CHECK(big.Tick(0xFFFFFFFFu, true) && big.idleMs == 1000);           // no overflow on a huge diff
    }

    void TestKnobsAndLatch()
    {
        CHECK(ScaledPerPlayer(kAzuregos.healthPerPlayer, 100) == 335000);
        CHECK(ScaledPerPlayer(kAzuregos.healthPerPlayer, 30) == 100500);
        CHECK(ScaledPerPlayer(kKazzak.healthPerPlayer, 45) == 89100);
        CHECK(ScaledPerPlayer(3, 10) == 1);                         // rounds to 0.3: at least 1
        CHECK(ScaledPerPlayer(5, 50) == 3);                         // 2.5 rounds half up
        CHECK(ScaledPerPlayer(0, 50) == 0);
        CHECK(!TestKnobs::ValidPct(0) && TestKnobs::ValidPct(1) && TestKnobs::ValidPct(100));
        CHECK(!TestKnobs::ValidPct(101));
        TestKnobs knobs;
        CHECK(!knobs.Any() && !knobs.Scaled());
        knobs.healthPct = 40;
        knobs.countFloor = 20;
        CHECK(knobs.Any() && knobs.Scaled());
        knobs.Clear();
        CHECK(!knobs.Any() && knobs.healthPct == 100 && knobs.countFloor == 0);

        // The floor feeds the hold, which the frame resets at the pull and then floors again.
        DungeonKit::RaidCount::Hold hold;
        hold.Observe(6);
        hold.SetFloor(20);
        CHECK(hold.Held() == 20 && hold.Targets(5) == 4 && hold.Loot() == 4);
        hold.Reset();
        CHECK(hold.Held() == 0 && hold.Floor() == 0);

        PullLatch latch;
        CHECK(latch.Latch(1.f, 2.f, 3.f));
        CHECK(!latch.Latch(10.f, 20.f, 30.f));
        CHECK(latch.x == 1.f && latch.y == 2.f && latch.z == 3.f);
        CHECK(Near(latch.Distance2d(4.f, 6.f), 5.f));
        latch.Clear();
        CHECK(!latch.latched);
        CHECK(latch.Latch(10.f, 20.f, 30.f) && latch.x == 10.f);
    }

    // ---- the ground rule (section 3.2.5) with a fake height function ------------------------------------------------
    // A plateau at z 100 around (0, 0) out to 40 yd; a pit (z 60) in the quarter x > 0, |y| < x tan(20 deg) beyond 15
    // yd (bearing 0 at 25 yd lands in it); a ledge (z 109) in the west quarter y > 20; nothing beyond 60 yd.
    std::optional<float> FakeFloor(float x, float y, float /*refZ*/)
    {
        float const r = std::hypot(x, y);
        if (r > 60.f)
            return std::nullopt;
        if (x > 15.f && std::fabs(y) < x * std::tan(20.f * kPi / 180.f))
            return 60.f;
        if (y > 20.f)
            return 109.f;
        return 100.f;
    }

    bool ReachAll(float, float, float)
    {
        return true;
    }

    void TestGroundRule()
    {
        // The bearing ladder: 0, +45, -45, +90, -90, +135, -135, 180 (normalized to [0, 2 pi)).
        float const step = kPi / 4.f;
        CHECK(Near(BearingAt(0.f, 0, step), 0.f));
        CHECK(Near(BearingAt(0.f, 1, step), step));
        CHECK(Near(BearingAt(0.f, 2, step), 2.f * kPi - step));
        CHECK(Near(BearingAt(0.f, 3, step), 2.f * step));
        CHECK(Near(BearingAt(0.f, 4, step), 2.f * kPi - 2.f * step));
        CHECK(Near(BearingAt(0.f, 7, step), kPi, 0.02f));

        GroundRule const rule;
        float z = 0.f;
        // A plain cell on the plateau.
        CHECK(CheckCell(-20.f, 0.f, 100.f, FakeFloor, ReachAll, rule, z) == GroundVerdict::Ok && z == 100.f);
        // Into the pit: 40 yd below the boss.
        CHECK(CheckCell(25.f, 0.f, 100.f, FakeFloor, ReachAll, rule, z) == GroundVerdict::OffLevel);
        // The ledge is 9 yd above him: off level too.
        CHECK(CheckCell(0.f, 30.f, 100.f, FakeFloor, ReachAll, rule, z) == GroundVerdict::OffLevel);
        // Beyond the world's edge.
        CHECK(CheckCell(70.f, 0.f, 100.f, FakeFloor, ReachAll, rule, z) == GroundVerdict::NoFloor);
        // 1 yd from the pit's rim on the plateau: a drop within 2 yd (rule 13).
        float const rimX = 20.f;
        float const rimY = rimX * std::tan(20.f * kPi / 180.f) + 1.f;
        CHECK(CheckCell(rimX, rimY, 100.f, FakeFloor, ReachAll, rule, z) == GroundVerdict::Edge);
        // 1 yd below the ledge on the plateau: rising ground is not a drop.
        CHECK(CheckCell(-5.f, 19.f, 100.f, FakeFloor, ReachAll, rule, z) == GroundVerdict::Ok);
        // The path check has the last word.
        auto noPath = [](float, float, float) { return false; };
        CHECK(CheckCell(-20.f, 0.f, 100.f, FakeFloor, noPath, rule, z) == GroundVerdict::Unreachable);

        // Bearing 0 at 25 yd is in the pit: the rule steps to +45 (also clear of the 20 degree pit).
        std::vector<std::pair<float, GroundVerdict>> verdicts;
        std::optional<GroundSpot> const spot = PickRingSpot(0.f, 0.f, 100.f, 25.f, 0.f, FakeFloor, ReachAll, rule,
            &verdicts);
        CHECK(spot.has_value());
        if (spot)
        {
            CHECK(Near(spot->bearing, step));
            CHECK(spot->tries == 2);
            CHECK(Near(std::hypot(spot->x, spot->y), 25.f, 0.05f));
            CHECK(spot->z == 100.f);
        }
        CHECK(verdicts.size() == 2 && verdicts[0].second == GroundVerdict::OffLevel);
        CHECK(verdicts.size() == 2 && verdicts[1].second == GroundVerdict::Ok);

        // West at 30 yd (bearing 90) is the ledge: the next tries are +45 (at 135, plateau? y = 21.2 > 20: ledge) and
        // then 45 (y = 21.2: ledge too), then 180: plateau.
        std::vector<std::pair<float, GroundVerdict>> west;
        std::optional<GroundSpot> const w = PickRingSpot(0.f, 0.f, 100.f, 30.f, kPi / 2.f, FakeFloor, ReachAll, rule,
            &west);
        CHECK(w.has_value());
        if (w)
        {
            CHECK(Near(w->bearing, kPi, 0.02f));
            CHECK(w->y <= 20.f);
        }
        CHECK(west.size() == 4);

        // Nowhere passes: nullopt after the 8 bearings (the caller falls back).
        std::vector<std::pair<float, GroundVerdict>> all;
        CHECK(!PickRingSpot(0.f, 0.f, 100.f, 25.f, 0.f, FakeFloor, noPath, rule, &all).has_value());
        CHECK(all.size() == rule.bearings);
        std::set<float> distinct;
        for (auto const& v : all)
            distinct.insert(std::round(v.first * 1000.f));
        CHECK(distinct.size() == rule.bearings);

        // The Vacuum's ring: random spots 3-8 yd from him, on his ground; a fixed sequence for the test.
        float seq[] = { 0.1f, 0.0f, 0.5f, 1.0f, 0.9f, 0.5f, 0.25f, 0.75f };
        std::size_t i = 0;
        auto rng = [&seq, &i] { return seq[(i++) % (sizeof(seq) / sizeof(seq[0]))]; };
        for (int n = 0; n < 20; ++n)
        {
            std::optional<GroundSpot> const s = PickAnnulusSpot(0.f, 0.f, 100.f, 3.f, 8.f, FakeFloor, ReachAll, rng);
            CHECK(s.has_value());
            if (s)
            {
                float const r = std::hypot(s->x, s->y);
                CHECK(r >= 3.f - 0.01f && r <= 8.f + 0.01f);
                CHECK(s->z == 100.f);
            }
        }
        // Next to the pit (center at 12 yd east): a ring spot that would fall in is rejected, never returned.
        for (int n = 0; n < 20; ++n)
        {
            std::optional<GroundSpot> const s = PickAnnulusSpot(12.f, 0.f, 100.f, 3.f, 8.f, FakeFloor, ReachAll, rng);
            if (s)
                CHECK(FakeFloor(s->x, s->y, 100.f) == std::optional<float>(100.f));
        }
        // No ground at all: nullopt after the tries.
        auto none = [](float, float, float) { return std::optional<float>(); };
        CHECK(!PickAnnulusSpot(0.f, 0.f, 100.f, 3.f, 8.f, none, ReachAll, rng, 5).has_value());
        CHECK(std::string(GroundVerdictName(GroundVerdict::Edge)) == "edge");
    }

    // ---- the source wiring ------------------------------------------------------------------------------------------
    void TestSourceWiring()
    {
        std::string const kit = ReadFile(SourceDir() / "WorldBossKit.cpp");
        std::string const command = ReadFile(SourceDir() / "WorldBossesTestCommand.cpp");
        std::string const loader = ReadFile(ModuleDir() / "src" / "dungeon_bosses_loader.cpp");
        CHECK(!kit.empty() && !command.empty() && !loader.empty());

        // One loader line; the frame's AddSC_ calls both bosses and the command.
        CHECK(Count(loader, "AddSC_world_bosses_rework();") == 2);         // the declaration and the call
        CHECK(Count(kit, "AddSC_boss_azuregos_rework();") == 2);
        CHECK(Count(kit, "AddSC_boss_lord_kazzak_rework();") == 2);
        CHECK(Count(kit, "AddSC_world_bosses_test_commandscript();") == 2);

        // The scope feed (section 7 #6 A), the leash latch and release (CORE-L), the deferred encounter end.
        CHECK(Count(kit, "SetScopePlayers(") == 1);
        CHECK(Count(kit, "LeashMechanics::Set(me,") == 1);
        CHECK(Count(kit, "LeashMechanics::Clear(me)") == 2);              // the fight's end and the destructor
        CHECK(Count(kit, "DeferEndEncounter(") == 1);
        CHECK(Count(kit, "AddDistinctLoot(") == 1);
        CHECK(Count(kit, "SetAssistanceTimer(0)") == 1);
        // The lockout hooks: release, resurrection, both death paths; never a mark at death.
        CHECK(Count(kit, "PLAYERHOOK_ON_PLAYER_RELEASED_GHOST") == 1);
        CHECK(Count(kit, "PLAYERHOOK_ON_PLAYER_RESURRECT") == 1);
        CHECK(Count(kit, "PLAYERHOOK_ON_PLAYER_JUST_DIED") == 1);
        CHECK(Count(kit, "PLAYERHOOK_ON_PLAYER_KILLED_BY_CREATURE") == 1);

        // Every boss file: on the frame, registered by its ScriptName, no instance factory.
        std::size_t bossFiles = 0;
        std::regex const bossStruct(R"(struct (boss_[a-z_]+_rework) : public WorldBossKit::OpenWorldBossAI)");
        for (auto const& entry : std::filesystem::directory_iterator(SourceDir()))
        {
            std::string const name = entry.path().filename().string();
            if (name.rfind("boss_", 0) != 0 || entry.path().extension() != ".cpp")
                continue;
            ++bossFiles;
            std::string const text = ReadFile(entry.path());
            std::smatch m;
            CHECK(std::regex_search(text, m, bossStruct));
            if (!m.empty())
                CHECK(Count(text, "RegisterCreatureAI(" + m[1].str() + ")") == 1);
            CHECK(Count(text, "RegisterDungeonReworkCreatureAI") == 0);
            // The test scale is test-only: no boss sets it (section 3.5 rule 36).
            CHECK(Count(text, "SetTestHealthPct(") == 0);
            CHECK(Count(text, "SetTestCountFloor(") == 0);
        }
        CHECK(bossFiles == 2);
        CHECK(Count(ReadFile(SourceDir() / "boss_azuregos_rework.cpp"), "boss_azuregos_rework") >= 2);
        CHECK(Count(ReadFile(SourceDir() / "boss_lord_kazzak_rework.cpp"), "boss_lord_kazzak_rework") >= 2);

        // The test knobs are set only by `.wbtest` and the summon (SIM-K) in the module's sources.
        std::size_t setters = 0;
        for (auto const& entry : std::filesystem::recursive_directory_iterator(ModuleDir() / "src"))
        {
            if (!entry.is_regular_file() || entry.path().extension() != ".cpp")
                continue;
            std::string const name = entry.path().filename().string();
            std::size_t const n = Count(ReadFile(entry.path()), "->SetTestHealthPct(");
            if (n)
                CHECK(name == "WorldBossesTestCommand.cpp" || name == "WorldBossKit.cpp");
            setters += n;
        }
        CHECK(setters == 2);
        CHECK(Count(command, "{ WorldBossesRework::kTestCommand, commands }") == 1);

        // Review R-1 M1: every acting subcommand (pull, count, health, clock, the boss files' mech tables) goes through
        // FindBossAI, which refuses a spawn row outside its force window; `.wbtest force` opens it.
        CHECK(Count(command, "ai->TestActionAllowed()") == 1);
        CHECK(Count(command, "{ \"force\",   HandleForce,   SEC_GAMEMASTER, Console::No }") == 1);
        CHECK(Count(command, "AllowTestOnSpawnRow(") == 1);
        for (char const* handler : { "HandlePull", "HandleCount", "HandleHealth", "HandleClock" })
        {
            std::size_t const at = command.find(std::string("bool ") + handler + "(");
            CHECK(at != std::string::npos);
            if (at != std::string::npos)
                CHECK(command.find("WorldBossTest::FindBossAI(handler", at) < command.find("\n    }\n", at));
        }
        for (char const* boss : { "boss_azuregos_rework.cpp", "boss_lord_kazzak_rework.cpp" })
        {
            std::string const text = ReadFile(SourceDir() / boss);
            CHECK(Count(text, "WorldBossTest::FindBossAI(handler,") >= 1);
            CHECK(Count(text, "WorldBossTest::FindBoss(handler") == 0);     // never around the gate
        }
        // Review R-1 m1: with alive false, the lookup searches the living and the dead.
        CHECK(Count(command, "for (bool const living : { true, false })") == 1);
        // Review R-1 m3: `.wbtest spawn` arms the idle despawn; the frame ticks it on idle updates.
        CHECK(Count(command, "opt.idleDespawnMs = WorldBossesRework::kTestIdleDespawnMs;") == 1);
        CHECK(Count(kit, "ai->SetIdleDespawn(opt.idleDespawnMs);") == 1);
        CHECK(Count(kit, "if (UpdateTestIdle(diff))") == 1);
        CHECK(Count(kit, "KnobsLapse(") == 2);                              // the idle beat and the pull
        // Review R-1 m5: the wipe test counts only seen players still at the fight.
        CHECK(Count(kit, "PresentAtEvade(") == 1);
    }
}

int main()
{
    TestContract();
    TestSlices();
    TestHealthAndLoot();
    TestLockoutBook();
    TestFightTable();
    TestEvadeReasons();
    TestTestSafety();
    TestKnobsAndLatch();
    TestGroundRule();
    TestSourceWiring();
    return Report("world_bosses_test");
}
