// Host tests for GizlockLogic.h and boss_tinkerer_gizlock_rework.cpp (D8, Tinkerer Gizlock): the spell slice, the
// tag block (G1's numbers 1340-1346) and the creature slice, the entry and the key, the health against the
// HealthModifier, the Tune pins against the build spec (B21), heroic at or above normal (rule 136), the pure rules
// (the mines a Bomb lays, the ceiling, the scatter, the flame's cone and turn, a mine near him, the yell's gap), a
// whole normal and heroic fight's beats as sequences on the AI's clock (B12), the rule 20 heroic timeline (rule 111),
// and the source rules (NoAssist before UpdateVictim, the arena guard, the registration, the kit's BarLatch,
// TwoRingMines and ONE MineField, the floor filter, no IsInWater, the cleanup).
#include "../src/Maraudon/GizlockLogic.h"
#include "check.h"
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

using namespace Gizlock;
namespace R = MaraudonRework;

namespace
{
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

    bool Has(std::string const& text, std::string const& what)
    {
        return text.find(what) != std::string::npos;
    }

    bool Near(double a, double b, double eps = 1e-4)
    {
        return std::fabs(a - b) <= eps;
    }

    constexpr float kDeg = DungeonKit::kPi / 180.f;

    void TestSliceAndTags()
    {
        CHECK(kSpellSlice.first == 222760 && kSpellSlice.last == 222829);
        CHECK(R::kSpellsReservation.Contains(kSpellSlice.first) && R::kSpellsReservation.Contains(kSpellSlice.last));
        CHECK(kSpellsUsed <= kSpellSlice.Size());
        CHECK(kSpellsUsed == 16);
        CHECK(SPELL_BOMB_BAR == 222760 && SPELL_BOMB_HIT == 222761 && SPELL_BOMB_LOOK == 222762);
        CHECK(SPELL_MINE_HIT == 222763 && SPELL_MINE_BLAST_LOOK == 222764 && SPELL_MINE_GLOW == 222765);
        CHECK(SPELL_MINE_SELF_HIT == 222766 && SPELL_FLASH_BAR == 222767 && SPELL_FLASH_HIT == 222768);
        CHECK(SPELL_FLASH_SIGHT == 222769 && SPELL_GUN_WINDUP == 222770 && SPELL_GUN_CHANNEL == 222771);
        CHECK(SPELL_GUN_FLAME == 222772 && SPELL_BEACON == 222773 && SPELL_FURROW == 222774);
        CHECK(SPELL_SHOOT_LOOK == 222775);
        CHECK(kSpellShoot == 16100);
        CHECK(kTagBlock.first == 1340 && kTagBlock.last == 1359);
        CHECK(R::kDrillTagBlock.Contains(kTagBlock.first) && R::kDrillTagBlock.Contains(kTagBlock.last));
        // G1-TAGS-READY.txt row 8: the same number for the same mechanic (rule 29)
        CHECK(TAG_BOMB == 1340 && TAG_MINE == 1341 && TAG_FIELD == 1342 && TAG_GUN == 1343);
        CHECK(TAG_SWEPT == 1344 && TAG_DIG == 1345 && TAG_NEAR_HIM == 1346);
        CHECK(kCreatureSlice.first == 302084 && kCreatureSlice.last == 302091);
        CHECK(R::kCreaturesReservation.Contains(kCreatureSlice.first)
            && R::kCreaturesReservation.Contains(kCreatureSlice.last));
        CHECK(NPC_HYPERTECH_MINE == 302084 && NPC_BOMB_BLAST == 302085);
        CHECK(Tune::kWarnFloorMs >= 1500);
        // the visual picks: VR's flags (the WRONG ids never wired)
        CHECK(Visual::kBomb == 94180 && Visual::kFlash == 94181 && Visual::kGun == 94182);
        CHECK(Visual::kGlow == 94183 && Visual::kFurrow == 94184 && Visual::kMoundDisplay == 90422);
        CHECK(Visual::kMineDisplay == 6271 && Visual::kMineBlast == 889 && Visual::kShootMissile == 567);
        CHECK(Visual::kBeacon >= Visual::kBeaconFirst && Visual::kBeacon <= Visual::kBeaconLast);
        CHECK(Visual::kBomb != Visual::kWrongBomb && Visual::kFlash != Visual::kWrongFlash);
        CHECK(Visual::kGun != Visual::kWrongGun && Visual::kMineBlast != Visual::kWrongBlast);
    }

    void TestEntryAndKey()
    {
        CHECK(kSlot == R::SLOT_GIZLOCK && kSlot == 5);
        CHECK(std::string(kKey) == R::kBossKeys[kSlot]);
        CHECK(kEntry == 13601);
    }

    void TestHealth()
    {
        // Built health = ceil(basehp0 x HealthModifier): within 5 of the section 3.6 normal number.
        double const built = std::ceil(double(R::kBaseHealthWarrior48) * double(R::HealthModifier::kGizlock) - 1e-6);
        CHECK(built >= double(R::Health::kGizlock.normal));
        CHECK(built <= double(R::Health::kGizlock.normal) + 5.0);
        CHECK(Tune::kHealth.normal == R::Health::kGizlock.normal);
        CHECK(Tune::kHealth.heroic == R::Health::kGizlock.heroic);
        CHECK(Tune::kHealth.heroic > Tune::kHealth.normal);
        CHECK(Tune::kHealth.normal == 230000 && Tune::kHealth.heroic == 480000);
    }

    // B21: the build spec's numbers (S:1565-1599) and the D8 digest's.
    void TestTunePins()
    {
        CHECK(Tune::kShootEveryMs == 2000);
        CHECK(Tune::kBombFirstMs == 6000 && Tune::kBombEveryMs == 12000 && Tune::kBombCastMs == 2000);
        CHECK(Tune::kBombCastMs >= Tune::kWarnFloorMs);
        CHECK(Tune::kBombTargets == 2 && Near(Tune::kBombRadiusYd, 5.f));
        CHECK(Near(Tune::kBombPct.normal, 30.f) && Near(Tune::kBombPct.heroic, 60.f));
        CHECK(Tune::kMinesPerBomb.normal == 2 && Tune::kMinesPerBomb.heroic == 3);
        CHECK(Near(Tune::kScatterYd, 8.f) && Near(Tune::kScatterClearYd, 4.f));
        CHECK(Near(Tune::kMineTriggerYd, 3.f) && Near(Tune::kMineBlastYd, 5.f));
        CHECK(Tune::kMineArmMs == 3000);
        CHECK(Tune::kMineGraceMs.normal == 500 && Tune::kMineGraceMs.heroic == 0);
        CHECK(Near(Tune::kMinePct.normal, 35.f) && Near(Tune::kMinePct.heroic, 70.f));
        CHECK(Tune::kMineCapNormal == 16);
        CHECK(Near(Tune::kChainYd.normal, 0.f) && Near(Tune::kChainYd.heroic, 8.f));
        CHECK(Tune::kMineCeiling >= 120);          // RB-121: about twice a whole heroic fight's mines
        CHECK(Near(Tune::kNearHimYd, 5.f) && Near(Tune::kNearHimPct, 1.f));
        CHECK(Tune::kFlashFirstMs == 10000 && Tune::kFlashEveryMs == 20000 && Tune::kFlashCastMs == 1500);
        CHECK(Tune::kFlashCastMs >= Tune::kWarnFloorMs);
        CHECK(Near(Tune::kFlashPct.normal, 8.f) && Near(Tune::kFlashPct.heroic, 15.f));
        CHECK(Tune::kFlashGlowMs == 6000);
        CHECK(Tune::kSightDetect > 1);              // the markers carry 1
        CHECK(Tune::kGunFirstMs == 18000 && Tune::kGunEveryMs == 25000);
        CHECK(Tune::kGunWindupMs == 2000 && Tune::kGunChannelMs == 8000);
        CHECK(Tune::kGunWindupMs >= Tune::kWarnFloorMs);
        CHECK(Near(Tune::kGunAngleDeg, 30.f) && Near(Tune::kGunLengthYd, 20.f) && Near(Tune::kGunTurnDegPerSec, 30.f));
        CHECK(Tune::kGunTickMs == 1000);
        CHECK(Near(Tune::kGunPct.normal, 8.f) && Near(Tune::kGunPct.heroic, 15.f));
        CHECK(Tune::kBeaconLeadMs == 8000 && Tune::kBeaconMs == 8000);
        CHECK(Near(Tune::kDigWithinYd, 20.f) && Near(Tune::kDigSpeed, 3.5f));
        CHECK(Tune::kBeaconMs <= Tune::kBeaconLeadMs);   // the dig ends by the wind-up
        CHECK(Tune::kYellGapMs == 10000);
    }

    // Rule 136: every heroic value at least the normal one (the mine's grace is a reaction window: heroic shorter).
    void TestHeroicFloors()
    {
        CHECK(Tune::kHealth.heroic >= Tune::kHealth.normal);
        CHECK(Tune::kBombPct.heroic >= Tune::kBombPct.normal);
        CHECK(Tune::kMinesPerBomb.heroic >= Tune::kMinesPerBomb.normal);
        CHECK(Tune::kMinePct.heroic >= Tune::kMinePct.normal);
        CHECK(Tune::kChainYd.heroic >= Tune::kChainYd.normal);
        CHECK(Tune::kFlashPct.heroic >= Tune::kFlashPct.normal);
        CHECK(Tune::kGunPct.heroic >= Tune::kGunPct.normal);
        CHECK(Tune::kMineGraceMs.heroic <= Tune::kMineGraceMs.normal);
        // heroic has no cap: its ceiling is at least the normal cap
        CHECK(Tune::kMineCeiling >= Tune::kMineCapNormal);
    }

    void TestRules()
    {
        // NextDue: on the grid, never sooner than half a period after it fired
        CHECK(NextDue(6000, 12000, 6000) == 18000);
        CHECK(NextDue(18000, 12000, 28000) == 34000);
        CHECK(NextDue(18000, 12000, 40000) == 46000);
        // the mines a Bomb's landing lays
        CHECK(MinesToLay(false, 0) == 2 && MinesToLay(false, 14) == 2 && MinesToLay(false, 15) == 1);
        CHECK(MinesToLay(false, 16) == 0 && MinesToLay(false, 40) == 0);
        CHECK(MinesToLay(true, 0) == 3 && MinesToLay(true, 16) == 3 && MinesToLay(true, 500) == 3);
        CHECK(!OverCeiling(Tune::kMineCeiling) && OverCeiling(Tune::kMineCeiling + 1));
        // the scatter: within 8 yd of the landing, 4 yd clear of every player
        DungeonKit::Vec2 const land{ 0.f, 0.f };
        CHECK(ScatterOk({ 7.9f, 0.f }, land, {}));
        CHECK(!ScatterOk({ 8.2f, 0.f }, land, {}));
        CHECK(!ScatterOk({ 3.f, 0.f }, land, { { 0.f, 0.f } }));     // the Bomb's target still on its landing
        CHECK(ScatterOk({ 4.1f, 0.f }, land, { { 0.f, 0.f } }));
        for (float a : { 0.f, 0.25f, 0.5f, 0.99f })
            for (float r : { 0.f, 0.3f, 0.999f, 1.f })
                CHECK(DungeonKit::Distance(ScatterPoint(land, a, r), land) <= Tune::kScatterYd + 1e-3f);
        CHECK(Near(DungeonKit::Distance(ScatterPoint(land, 0.3f, 0.25f), land), 4.0, 1e-3));   // sqrt: by area
        // the flame: 20 yd, 30 degrees on his facing
        CHECK(InFlame(land, 0.f, { 10.f, 0.f }) && InFlame(land, 0.f, { 19.9f, 0.f }));
        CHECK(!InFlame(land, 0.f, { 20.5f, 0.f }) && !InFlame(land, 0.f, { -5.f, 0.f }));
        CHECK(!InFlame(land, 0.f, { 10.f, 10.f }));                  // 45 degrees off: outside the 15 degree half
        CHECK(InFlame(land, DungeonKit::kPi / 2.f, { 0.f, 10.f }));
        // the turn: 30 degrees a second, the short way, wrapped
        CHECK(Near(AngleDelta(0.1f, DungeonKit::kTwoPi - 0.1f), -0.2, 1e-4));
        CHECK(Near(TurnToward(0.f, 90.f * kDeg, 1000), 30.f * kDeg, 1e-4));
        CHECK(Near(TurnToward(0.f, 10.f * kDeg, 1000), 10.f * kDeg, 1e-4));
        CHECK(Near(TurnToward(10.f * kDeg, DungeonKit::kTwoPi - 10.f * kDeg, 500), DungeonKit::kTwoPi - 5.f * kDeg,
            1e-3));
        // a full channel turns at most 240 degrees: a player who runs round him fast enough leaves the flame
        CHECK(Near(Tune::kGunTurnDegPerSec * float(Tune::kGunChannelMs) / 1000.f, 240.f));
        // a mine near him: 5 yd, 1%, never the killing blow
        CHECK(NearHim({ 4.9f, 0.f }, land) && NearHim({ 5.f, 0.f }, land) && !NearHim({ 5.2f, 0.f }, land));
        CHECK(NearHimAmount(230000) == 2300 && NearHimAmount(480000) == 4800 && NearHimAmount(10) == 1);
        CHECK(NearHimAllowed(2301, 2300) && !NearHimAllowed(2300, 2300) && !NearHimAllowed(1, 2300));
        // the yell's gap
        CHECK(YellDue(0, 0, false) && !YellDue(9999, 0, true) && YellDue(10000, 0, true));
    }

    struct Fight
    {
        std::vector<std::uint64_t> bombs, flashes, guns, beacons;
        std::uint32_t mines = 0;    // laid (no mine goes off in the sim: the worst case)
        std::uint32_t capped = 0;   // landings that laid none (normal cap)
        bool overlapped = false;    // a bar or a Bomb inside the gun, or two bars at once
    };

    // B12: the AI's beat loop on a 100 ms clock: the bars (2 s Bomb, 1.5 s Flash Bomb) and the gun (2 s wind-up, 8 s
    // channel) hold the next beat; the beacon never waits. Each Bomb has two landings; each lays MinesToLay.
    Fight RunFight(bool heroic, std::uint64_t endMs)
    {
        Fight f;
        Beats beats;
        beats.Start(heroic);
        std::uint64_t barUntil = 0;
        std::uint64_t gunUntil = 0;
        for (std::uint64_t now = 0; now < endMs; now += 100)
        {
            for (int guard = 0; guard < 4; ++guard)
            {
                Beat const beat = beats.Due(now, now < barUntil, now < gunUntil);
                if (beat == Beat::None)
                    break;
                if (beat != Beat::Beacon && (now < barUntil || now < gunUntil))
                    f.overlapped = true;
                beats.Fired(beat, now);
                if (beat == Beat::Beacon)
                {
                    f.beacons.push_back(now);
                    continue;
                }
                if (beat == Beat::Gun)
                {
                    f.guns.push_back(now);
                    gunUntil = now + Tune::kGunWindupMs + Tune::kGunChannelMs;
                }
                else if (beat == Beat::Bomb)
                {
                    f.bombs.push_back(now);
                    barUntil = now + Tune::kBombCastMs;
                    for (std::uint32_t landing = 0; landing < Tune::kBombTargets; ++landing)
                    {
                        std::uint32_t const n = MinesToLay(heroic, f.mines);
                        if (!n)
                            ++f.capped;
                        f.mines += n;
                    }
                }
                else if (beat == Beat::Flash)
                {
                    f.flashes.push_back(now);
                    barUntil = now + Tune::kFlashCastMs;
                }
                break;
            }
        }
        return f;
    }

    // Normal: 230,000 at the normal basis (~1,476) is about 156 s.
    void TestNormalSequence()
    {
        Fight const f = RunFight(false, 156000);
        CHECK(!f.overlapped);
        CHECK(f.beacons.empty());
        CHECK(f.bombs.size() == 12 && f.flashes.size() == 8 && f.guns.size() == 6);
        CHECK(f.bombs.front() == 6000 && f.flashes.front() == 10000 && f.guns.front() == 18000);
        // the first gun holds the 18 s Bomb back to 28 s; the next is 6 s later, never 2 s (NextDue)
        CHECK(f.bombs.size() > 3 && f.bombs[1] == 28000 && f.bombs[2] == 34000);
        for (std::size_t i = 1; i < f.bombs.size(); ++i)
            CHECK(f.bombs[i] - f.bombs[i - 1] >= Tune::kBombEveryMs / 2);
        for (std::size_t i = 1; i < f.guns.size(); ++i)
            CHECK(f.guns[i] - f.guns[i - 1] >= Tune::kGunEveryMs && f.guns[i] - f.guns[i - 1] <= 26000);
        // no Bomb or Flash Bomb starts inside a gun
        for (std::uint64_t g : f.guns)
        {
            for (std::uint64_t b : f.bombs)
                CHECK(b < g || b >= g + Tune::kGunWindupMs + Tune::kGunChannelMs);
            for (std::uint64_t x : f.flashes)
                CHECK(x < g || x >= g + Tune::kGunWindupMs + Tune::kGunChannelMs);
        }
        // the cap: 16 by the fourth Bomb (53 s); every later landing lays none while nothing goes off
        CHECK(f.mines == Tune::kMineCapNormal);
        CHECK(f.bombs.size() > 3 && f.bombs[3] == 53000);
        CHECK(f.capped == (f.bombs.size() - 4) * Tune::kBombTargets);
    }

    // Heroic: 122 s at the pinned basis; a beacon 8 s before every wind-up; 54 mines, all live in one ZoneSet.
    void TestHeroicSequence()
    {
        Fight const f = RunFight(true, 122000);
        CHECK(!f.overlapped);
        CHECK(f.bombs.size() == 9 && f.flashes.size() == 6 && f.guns.size() == 5 && f.beacons.size() == 5);
        if (f.guns.size() == f.beacons.size())
            for (std::size_t i = 0; i < f.guns.size(); ++i)
            {
                // the gun fires 8 s after its beacon, a bar holding it 2 s at most (the dig ends by the wind-up)
                CHECK(f.guns[i] >= f.beacons[i] + Tune::kBeaconLeadMs);
                CHECK(f.guns[i] <= f.beacons[i] + Tune::kBeaconLeadMs + Tune::kBombCastMs);
            }
        CHECK(!f.beacons.empty() && f.beacons.front() == 10000 && f.guns.front() == 18000);
        CHECK(f.mines == 9 * Tune::kBombTargets * Tune::kMinesPerBomb.heroic);
        CHECK(f.mines == 54 && f.capped == 0);
        CHECK(!OverCeiling(f.mines));
        // a slow group (160 s) is still under the ceiling
        Fight const slow = RunFight(true, 160000);
        CHECK(!OverCeiling(slow.mines));
    }

    // Rule 20 / rule 111: the heroic timeline on the built numbers (section 3.6: 1,250 per DPS, 4,625 for the group,
    // about 3,930 effective after 15% movement).
    void TestRule20Timeline()
    {
        CHECK(Near(1250.0 * 3.7, 4625.0) && Near(4625.0 * 0.85, 3931.25));
        CHECK(Near(kHeroicBasisDps, 3930.f, 1.0));
        double const sec = KillSec(true, kHeroicBasisDps);
        CHECK(sec > 121.0 && sec < 123.0);
        // the spec's "less about 15% for movement" on top of the effective basis: the slow end
        double const slow = KillSec(true, kHeroicBasisDps * (1.f - kMovementShare));
        CHECK(slow > 142.0 && slow < 145.0);
        // twenty mines blown on him take a fifth of his health
        double const helped = KillSec(true, kHeroicBasisDps, 20);
        CHECK(helped > 97.0 && helped < 99.0);
        // normal at 1,476 (the normal basis) is about 156 s
        double const normal = KillSec(false, 1476.f);
        CHECK(normal > 154.0 && normal < 158.0);
    }

    void TestSource()
    {
        std::string const text = ReadFile(SourceDir() / "boss_tinkerer_gizlock_rework.cpp");
        CHECK(!text.empty());
        std::size_t const update = text.find("void UpdateAI(",
            text.find("struct boss_tinkerer_gizlock_rework : public"));
        std::size_t const noAssist = text.find("MaraudonRework::NoAssist(me);", update);
        std::size_t const victim = text.find("UpdateVictim()", update);
        CHECK(update != std::string::npos && noAssist != std::string::npos && victim != std::string::npos);
        CHECK(noAssist < victim);
        CHECK(Has(text, "RegisterDungeonReworkCreatureAI(boss_tinkerer_gizlock_rework, "
            "MaraudonRework::kInstanceScriptName)"));
        CHECK(Has(text, "MaraudonTest::RegisterBoss(kKey, TestCommands())"));
        CHECK(Has(text, "BossAI(creature, SLOT_GIZLOCK), _arena(ArenaFor(SLOT_GIZLOCK), LeashOptions(kKey))"));
        CHECK(Has(text, "options.bossStateId = SLOT_GIZLOCK;"));
        CHECK(Has(text, "OnBossPull(me, kKey"));
        CHECK(Has(text, "void AddSC_boss_tinkerer_gizlock_rework()"));
        // the kit's shared helpers, never a local copy (section 3.11 P1, P5)
        CHECK(Has(text, "DungeonKit::BarLatch _bars{ kLogDungeon, kKey };"));
        CHECK(Has(text, "DungeonKit::TwoRingMines _mines;"));
        CHECK(Has(text, "DungeonKit::MineField _field;"));
        CHECK(Has(text, "_field.DetonateWhere(me,") && Has(text, "_field.Dig(me, marked"));
        CHECK(Has(text, "spec.chainYd = Tune::kChainYd.heroic;") && Has(text, "spec.rings = false;"));
        CHECK(Has(text, "ref.SeenOnlyWith(Tune::kSightType);"));
        // the gun: a turning persistent cone, the tank included, rooted while it runs
        CHECK(Has(text, "ref.FollowFacing().Persistent(Ms(Tune::kGunChannelMs), Ms(Tune::kGunTickMs))"));
        CHECK(Has(text, ".Spell(SPELL_GUN_FLAME).ExactFacing()") && Has(text, ".Tag(TAG_GUN)"));
        CHECK(Has(text, "me->SetControlled(true, UNIT_STATE_ROOT);"));
        CHECK(Has(text, "me->SetControlled(false, UNIT_STATE_ROOT);"));
        // the Bomb hits the tank too and is Weakened
        CHECK(Has(text, "ref.Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_FIRE).Spell(SPELL_BOMB_HIT).Weakened()"));
        // rule 133: every scatter through the floor filter; B16: never IsInWater; B14: picks stay on his ledge
        CHECK(Has(text, "FloorFilterFor(SLOT_GIZLOCK, landing.GetPositionZ())"));
        CHECK(Has(text, "SlideToFloor(me, filter, center, wanted)"));
        CHECK(Has(text, "ScatterOk(PlaneOfPos(*spot), center, players)"));
        CHECK(!Has(text, "IsInWater"));
        CHECK(Has(text, "DungeonKit::ExcludeGuids(rule, off);"));
        // a mine near him: never the killing blow
        CHECK(Has(text, "if (NearHimAllowed(me->GetHealth(), amount))"));
        // RB-121's ceiling and its log lines
        CHECK(Has(text, "while (OverCeiling(LiveMines())"));
        CHECK(Has(text, "\"mine-ceiling\"") && Has(text, "\"mines-live\""));
        // RB-1: one cleanup takes back the bars, the gun, the beacon, the landings, both mine sets and the stalkers
        std::size_t const cleanup = text.find("void Cleanup(char const* why)");
        CHECK(cleanup != std::string::npos);
        std::string const body = text.substr(cleanup, text.find("DungeonKit::ArenaGuard _arena;", cleanup) - cleanup);
        for (char const* call : { "_bars.Cancel(me);", "_bars.Reset();", "EndGun(why);", "EndBeacon(why);",
                                  "Mechanic::Cancel(me, l.handle);", "_mines.Clear(me);", "_field.Clear(me);",
                                  "_scenery.DespawnAll(me);", "ClearPlayers();" })
            CHECK(Has(body, call));
    }
}

int main()
{
    TestSliceAndTags();
    TestEntryAndKey();
    TestHealth();
    TestTunePins();
    TestHeroicFloors();
    TestRules();
    TestNormalSequence();
    TestHeroicSequence();
    TestRule20Timeline();
    TestSource();
    return Report("mara_gizlock_test");
}
