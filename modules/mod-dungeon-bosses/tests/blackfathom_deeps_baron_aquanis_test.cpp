// Host tests for BaronAquanisLogic.h and boss_baron_aquanis_rework.cpp (D1, Baron Aquanis; the stub WP-S0 pre-wired,
// handoff section 3.2): the spell slice and the tag block, the slot, the key and the script, the normal health against
// the HealthModifier, and the stub's source rules (NoAssist before UpdateVictim, the arena guard, the registration).
// D1's own: the ids and tags (G1's drill numbers), the Tune floors and value order, the rocks (BM-B1's island boxes,
// pinned against mod-boss-mechanics MechanicLinks.h when that worktree is linked; the dry spots and wash points), the
// rock picks (Swell's rock, the heroic dry rock never twice running, Surge's calm rock), the slot schedule (normal and
// the heroic shrinking gap, the rule 20 row at the built heroic health), the fling's rocks, Waterlogged, and the
// script's source rules (the body, the bounds on every mechanic, the boss data).
#include "../src/BlackfathomDeeps/BaronAquanisLogic.h"
#include "check.h"
#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

using namespace BaronAquanis;
namespace R = BlackfathomDeepsRework;

namespace
{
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

    void TestSliceAndTags()
    {
        CHECK(kSpellSlice.first == 221000 && kSpellSlice.last == 221059);
        CHECK(kSpellSlice.Size() == 60);
        CHECK(R::kSpellsReservation.Contains(kSpellSlice.first) && R::kSpellsReservation.Contains(kSpellSlice.last));
        CHECK(kSpellsUsed <= kSpellSlice.Size());
        CHECK(kTagBlock.first == 900 && kTagBlock.last == 919);
        CHECK(R::kDrillTagBlock.Contains(kTagBlock.first) && R::kDrillTagBlock.Contains(kTagBlock.last));
        CHECK(R::kDrillTagsBaron.Contains(kTagBlock.first) && R::kDrillTagsBaron.Contains(kTagBlock.last));
        CHECK(Tune::kWarnFloorMs >= 1500);
    }

    void TestSlotKeyScript()
    {
        CHECK(kSlot == R::SLOT_BARON && kSlot == 4);
        CHECK(kEntry == 12876);
        CHECK(std::string(kKey) == R::kBossKeys[kSlot]);
        CHECK(std::string(R::kBossScriptNames[kSlot]) == "boss_baron_aquanis_rework");
        CHECK(std::string(R::kBossFiles[kSlot]) == "boss_baron_aquanis_rework.cpp");
    }

    void TestHealth()
    {
        // Built health = ceil(basehp0 x HealthModifier): within 5 of the section 3.6 normal number.
        double const built = std::ceil(double(R::kBaseHealthPaladin23) * double(R::HealthModifier::kBaron) - 1e-6);
        CHECK(built >= double(R::Health::kBaron.normal));
        CHECK(built <= double(R::Health::kBaron.normal) + 5.0);
    }

    void TestSource()
    {
        std::string const text = ReadFile(SourceDir() / "boss_baron_aquanis_rework.cpp");
        CHECK(!text.empty());
        std::size_t const update = text.find("void UpdateAI(");
        std::size_t const noAssist = text.find("BlackfathomDeepsRework::NoAssist(me);", update);
        std::size_t const victim = text.find("UpdateVictim()", update);
        CHECK(update != std::string::npos && noAssist != std::string::npos && victim != std::string::npos);
        CHECK(noAssist < victim);
        CHECK(text.find("RegisterDungeonReworkCreatureAI(boss_baron_aquanis_rework, "
            "BlackfathomDeepsRework::kInstanceScriptName)")
            != std::string::npos);
        CHECK(text.find("BlackfathomDeepsTest::RegisterBoss(kKey") != std::string::npos);
        // S0's leash, on the fight's own arena (F-1c, R-1-A M-2): the rocks and the water; his leash keeps S0's box.
        CHECK(text.find("_arena(BaronFightArena(), BaronLeash())") != std::string::npos);
        CHECK(text.find("DungeonKit::ArenaGuardOptions options = LeashOptions(kKey);") != std::string::npos);
        CHECK(text.find("options.bossLeashArena = ArenaFor(SLOT_BARON);") != std::string::npos);
        CHECK(text.find("OnBossPull(me, kKey") != std::string::npos);
        CHECK(text.find("void AddSC_boss_baron_aquanis_rework()") != std::string::npos);
    }

    // ---- D1 ---------------------------------------------------------------------------------------------------------

    bool Near(double a, double b, double eps = 1e-3)
    {
        return std::fabs(a - b) <= eps;
    }

    std::size_t Count(std::string const& text, std::string const& what)
    {
        std::size_t n = 0;
        for (std::size_t at = text.find(what); at != std::string::npos; at = text.find(what, at + what.size()))
            ++n;
        return n;
    }

    void TestIds()
    {
        CHECK(SPELL_SWELL_HIT == 221000 && SPELL_WATERLOGGED_HIT == 221011);
        CHECK(kSpellsUsed == 12);
        CHECK(kSpellSlice.Contains(SPELL_SWELL_HIT) && kSpellSlice.Contains(SPELL_WATERLOGGED_HIT));
        CHECK(NPC_ROCK_STALKER == 301922 && R::kCreaturesBaron.Contains(NPC_ROCK_STALKER));
        // G1's drill numbers (BM MechanicDrill.h kBfdTagBa*): the same tag for the same mechanic.
        CHECK(TAG_SWELL_RIDGE == 900 && TAG_SWELL_SMALL == 901 && TAG_SWELL_BIG == 902 && TAG_SURGE == 903);
        CHECK(TAG_SLOWED == 904 && TAG_FROSTBOLT == 905 && TAG_SURGE_HIT == 906 && TAG_FLOOD == 907);
        CHECK(kTagBlock.Contains(TAG_FLOOD));
        CHECK(TEXT_AGGRO == 0 && TEXT_SWELL == 1 && TEXT_SURGE_YELL == 2 && TEXT_SURGE_EMOTE == 3 && TEXT_DEATH == 4);
    }

    void TestTune()
    {
        CHECK(Tune::kSwellWarnMs >= Tune::kWarnFloorMs && Tune::kSurgeBarMs >= Tune::kWarnFloorMs);
        CHECK(Tune::kFrostboltCastMs >= Tune::kWarnFloorMs);
        CHECK(Tune::kSwellPct.normal == 30.f && Tune::kSwellPct.heroic == 60.f);
        CHECK(Tune::kSurgePct.normal == 50.f && Tune::kSurgePct.heroic == 150.f);
        CHECK(Tune::kFrostboltPct.normal == 25.f && Tune::kFrostboltPct.heroic == 40.f);
        CHECK(Tune::kSlowMs.normal == 4000 && Tune::kSlowMs.heroic == 0);
        CHECK(Tune::kFloodMs.normal == 10000 && Tune::kFloodMs.heroic == 0);
        CHECK(Tune::kSpatDwellMs == 1500);
        CHECK(Tune::kScale == 5.f && Tune::kCombatReach == 15.f);
        // Melee range at reach 15 (player reach 1.5 + 4/3): about 17.8 yd, the spec's number.
        CHECK(Near(Tune::kCombatReach + 1.5 + 4.0 / 3.0, 17.83, 0.01));
    }

    void TestRocks()
    {
        // BM-B1's island boxes (MechanicLinks.h BlackfathomDeepsRocks), the z band above the water.
        CHECK(Near(kRocks[ROCK_RIDGE].box.minX, -355.3) && Near(kRocks[ROCK_RIDGE].box.maxY, 44.3));
        CHECK(Near(kRocks[ROCK_SMALL].box.minY, 47.3) && Near(kRocks[ROCK_SMALL].box.maxX, -328.7));
        CHECK(Near(kRocks[ROCK_BIG].box.minX, -324.2) && Near(kRocks[ROCK_BIG].box.maxY, 63.3));
        CHECK(Tune::kRockZMin == -56.f && Tune::kRockZMax == -50.f);
        CHECK(Tune::kRockZMin > R::kFirstPoolSurfaceZ && Tune::kRockZMax > R::kBaronRockTopZ);
        // Pinned against BM-B1's table when the worktree is linked beside this module.
        std::filesystem::path const links = std::filesystem::path(__FILE__).parent_path().parent_path().parent_path()
            / "mod-boss-mechanics" / "src" / "MechanicLinks.h";
        if (std::filesystem::exists(links))
        {
            std::string const text = ReadFile(links);
            CHECK(text.find("\"ridge\", -355.3f, 31.7f, -331.3f, 44.3f, zMin, zMax") != std::string::npos);
            CHECK(text.find("\"small island\", -345.3f, 47.3f, -328.7f, 61.7f, zMin, zMax") != std::string::npos);
            CHECK(text.find("\"big island\", -324.2f, 33.3f, -298.3f, 63.3f, zMin, zMax") != std::string::npos);
            CHECK(text.find("float const zMin = -56.f;") != std::string::npos);
            CHECK(text.find("float const zMax = -50.f;") != std::string::npos);
        }
        // The boxes never overlap (a body is on one rock at most), and the rocks are a line.
        for (std::uint8_t a = 0; a < ROCK_COUNT; ++a)
            for (std::uint8_t b = a + 1; b < ROCK_COUNT; ++b)
            {
                RockBox const& p = kRocks[a].box;
                RockBox const& q = kRocks[b].box;
                CHECK(p.maxX < q.minX || q.maxX < p.minX || p.maxY < q.minY || q.maxY < p.minY);
            }
        CHECK(Neighbors(ROCK_RIDGE, ROCK_SMALL) && Neighbors(ROCK_SMALL, ROCK_BIG) && !Neighbors(ROCK_RIDGE, ROCK_BIG));
        CHECK(!Neighbors(ROCK_SMALL, ROCK_SMALL) && !Neighbors(ROCK_NONE, ROCK_SMALL));
        CHECK(FarEnd(ROCK_RIDGE) == ROCK_BIG && FarEnd(ROCK_BIG) == ROCK_RIDGE && FarEnd(ROCK_SMALL) == ROCK_NONE);
        R::Point3 const baron = R::kBaronSpot;
        for (std::uint8_t r = 0; r < ROCK_COUNT; ++r)
        {
            RockDef const& def = kRocks[r];
            CHECK(def.swellTag == TAG_SWELL_RIDGE + r);
            CHECK(RockAt(def.center.x, def.center.y, def.center.z) == r);
            for (R::Point3 const& p : def.dry)
            {
                CHECK(RockAt(p.x, p.y, p.z) == r);      // on its own rock, inside the band
                double const d = std::sqrt(double(p.x - baron.x) * (p.x - baron.x)
                    + double(p.y - baron.y) * (p.y - baron.y) + double(p.z - baron.z) * (p.z - baron.z));
                CHECK(d <= 15.6);                       // inside his reach: a flung melee can swing
            }
            for (R::Point3 const& w : def.wash)
            {
                CHECK(RockAt(w.x, w.y, w.z) == ROCK_NONE);     // in the water
                CHECK(w.z == R::kFirstPoolSurfaceZ);
                for (R::Point3 const& p : def.dry)
                    CHECK(std::hypot(double(w.x - p.x), double(w.y - p.y)) >= 3.0);
            }
        }
        CHECK(RockAt(-338.5f, 40.f, -58.1f) == ROCK_NONE);      // a swimmer over the ridge's box
        CHECK(RockAt(baron.x, baron.y, baron.z) == ROCK_NONE);  // he hovers over the water between them
        // The nearest wash point.
        R::Point3 const w = WashPoint(ROCK_BIG, -300.f, 46.f);
        CHECK(Near(w.x, -296.0) && Near(w.y, 45.0));
    }

    void TestPicks()
    {
        using Counts = std::array<std::uint32_t, ROCK_COUNT>;
        CHECK(MostPopulated(Counts{ 1, 3, 1 }, ROCK_RIDGE) == ROCK_SMALL);
        CHECK(MostPopulated(Counts{ 2, 2, 1 }, ROCK_SMALL) == ROCK_SMALL);     // a tie goes to the tank's rock
        CHECK(MostPopulated(Counts{ 2, 0, 2 }, ROCK_SMALL) == ROCK_RIDGE);     // the tank not in the tie
        CHECK(MostPopulated(Counts{ 0, 0, 0 }, ROCK_BIG) == ROCK_BIG);
        CHECK(MostPopulated(Counts{ 0, 0, 0 }, ROCK_NONE) == ROCK_NONE);

        // Heroic dry rock: a neighbor of the group's rock, never the last dry rock.
        CHECK(HeroicDryRock(ROCK_SMALL, ROCK_SMALL, 0.f) == ROCK_RIDGE);
        CHECK(HeroicDryRock(ROCK_SMALL, ROCK_SMALL, 0.99f) == ROCK_BIG);
        CHECK(HeroicDryRock(ROCK_SMALL, ROCK_RIDGE, 0.f) == ROCK_BIG);
        CHECK(HeroicDryRock(ROCK_RIDGE, ROCK_RIDGE, 0.5f) == ROCK_SMALL);
        CHECK(HeroicDryRock(ROCK_RIDGE, ROCK_SMALL, 0.5f) == ROCK_SMALL);      // the fallback: the neighbor anyway
        CHECK(HeroicDryRock(ROCK_NONE, ROCK_RIDGE, 0.f) == ROCK_SMALL);
        // A run where the group always stands on the last dry rock: every Swell moves it to a neighbor.
        std::uint8_t dry = ROCK_RIDGE;
        float const rolls[] = { 0.1f, 0.9f, 0.4f, 0.6f, 0.0f, 0.99f, 0.5f, 0.3f };
        for (float roll : rolls)
        {
            std::uint8_t const next = HeroicDryRock(dry, dry, roll);
            CHECK(next != dry && Neighbors(next, dry));
            dry = next;
        }

        // Surge's calm rock: never the group's; heroic the far end when there is one.
        CHECK(CalmRock(true, ROCK_RIDGE, 0.f) == ROCK_BIG && CalmRock(true, ROCK_BIG, 0.9f) == ROCK_RIDGE);
        CHECK(CalmRock(true, ROCK_SMALL, 0.f) == ROCK_RIDGE && CalmRock(true, ROCK_SMALL, 0.99f) == ROCK_BIG);
        for (std::uint8_t g = 0; g < ROCK_COUNT; ++g)
            for (float roll : rolls)
                CHECK(CalmRock(false, g, roll) != g && ValidRock(CalmRock(false, g, roll)));
        CHECK(ValidRock(CalmRock(false, ROCK_NONE, 0.7f)));

        // Swell's rocks: normal the group's; heroic every rock but the dry one.
        std::array<bool, ROCK_COUNT> const n = SwellRocks(false, ROCK_SMALL, ROCK_NONE);
        CHECK(!n[0] && n[1] && !n[2]);
        std::array<bool, ROCK_COUNT> const h = SwellRocks(true, ROCK_SMALL, ROCK_BIG);
        CHECK(h[0] && h[1] && !h[2]);
        CHECK(PickIndex(3, 1.f) == 2 && PickIndex(3, -1.f) == 0 && PickIndex(0, 0.5f) == 0);
    }

    void TestSchedule()
    {
        // Normal: 8, 23, 38 (Surge), 53, 68, 83 (Surge): the spec's timeline.
        std::uint64_t const normal[] = { 8000, 23000, 38000, 53000, 68000, 83000 };
        for (std::uint32_t k = 0; k < 6; ++k)
            CHECK(SlotAtMs(false, k) == normal[k]);
        CHECK(KindOfSlot(0) == SlotKind::Swell && KindOfSlot(1) == SlotKind::Swell && KindOfSlot(2) == SlotKind::Surge);
        CHECK(KindOfSlot(5) == SlotKind::Surge && KindOfSlot(6) == SlotKind::Swell);
        CHECK(!GapAtFloor(false, 100));

        // Heroic: 15 s less 1 s a slot; the gaps down to 4 s add up to 114 s (the spec's number).
        std::uint64_t const heroic[] = { 8000, 23000, 37000, 50000, 62000, 73000, 83000, 92000, 100000, 107000,
            113000, 118000, 122000 };
        for (std::uint32_t k = 0; k < 13; ++k)
            CHECK(SlotAtMs(true, k) == heroic[k]);
        std::uint64_t sum = 0;
        for (std::uint32_t k = 0; k < 12; ++k)
            sum += DesignGapMs(true, k);
        CHECK(sum == 114000);
        CHECK(DesignGapMs(true, 11) == 4000 && !GapAtFloor(true, 11));
        CHECK(DesignGapMs(true, 12) == 3000 && GapAtFloor(true, 12));
        CHECK(DesignGapMs(true, 15) == 0 && DesignGapMs(true, 40) == 0);       // no design floor
        for (std::uint32_t k = 0; k < 60; ++k)
        {
            CHECK(GapMs(true, k) >= Tune::kGapTechnicalFloorMs);                // the technical floor
            CHECK(GapMs(true, k) <= GapMs(false, k));                           // value order: heroic never slower
        }

        // Rule 20 (handoff section 3.6, rule 111): the built heroic health at the pinned basis (1,776 effective) is a
        // 115 s kill; by then 11 slots have fired: 8 Swells and 3 Surges (37, 73 and 100 s), the gap at 5 s.
        double const killMs = double(R::Health::kBaron.heroic) / 1776.0 * 1000.0;
        CHECK(killMs > 115000.0 && killMs < 116000.0);
        std::uint32_t swells = 0;
        std::uint32_t surges = 0;
        for (std::uint32_t k = 0; double(SlotAtMs(true, k)) <= killMs; ++k)
            ++(KindOfSlot(k) == SlotKind::Surge ? surges : swells);
        CHECK(swells == 8 && surges == 3);
        CHECK(SlotAtMs(true, 2) == 37000 && SlotAtMs(true, 5) == 73000 && SlotAtMs(true, 8) == 100000);
        CHECK(DesignGapMs(true, 10) == 5000);
    }

    void TestFlingAndWaterlogged()
    {
        using Flags = std::array<bool, ROCK_COUNT>;
        Flags const none{ { false, false, false } };
        Flags const a = FlingRocks(Flags{ { true, false, false } }, Flags{ { false, true, false } });
        CHECK(!a[0] && !a[1] && a[2]);                          // dry and not about to be hit
        Flags const b = FlingRocks(Flags{ { true, false, false } }, Flags{ { false, true, true } });
        CHECK(!b[0] && b[1] && b[2]);                           // every dry rock is about to be hit: any dry one
        Flags const c = FlingRocks(Flags{ { true, true, true } }, none);
        CHECK(c[0] && c[1] && c[2]);                            // all flooded: anywhere
        CHECK(DrySpotsOf(a).size() == kDrySpotsPerRock && DrySpotsOf(c).size() == 3 * kDrySpotsPerRock);
        // Heroic Surge: every rock but the calm one is about to be hit, so a fling lands on the calm rock.
        Flags const d = FlingRocks(none, Flags{ { true, false, true } });
        CHECK(!d[0] && d[1] && !d[2]);

        CHECK(Near(WaterloggedPct(60.f, 0), 60.0) && Near(WaterloggedPct(60.f, 1), 90.0));
        CHECK(Near(WaterloggedPct(60.f, 2), 120.0));                           // the spec's 60, 90, 120
        CHECK(Near(WaterloggedSurchargePct(150.f, 1), 75.0) && Near(WaterloggedSurchargePct(30.f, 0), 0.0));
        CHECK(WaterloggedAfter(0) == 1 && WaterloggedAfter(254) == 255 && WaterloggedAfter(255) == 255);
    }

    void TestScriptSource()
    {
        std::string const text = ReadFile(SourceDir() / "boss_baron_aquanis_rework.cpp");
        // The body: scale 5 first, then the reach (SetObjectScale rewrites it), gravity off, rooted.
        std::size_t const scale = text.find("me->SetObjectScale(Tune::kScale);");
        std::size_t const reach = text.find("me->SetFloatValue(UNIT_FIELD_COMBATREACH, Tune::kCombatReach);");
        CHECK(scale != std::string::npos && reach != std::string::npos && scale < reach);
        CHECK(text.find("me->SetDisableGravity(true);") != std::string::npos);
        CHECK(text.find("me->SetControlled(true, UNIT_STATE_ROOT);") != std::string::npos);
        // Every registry mechanic carries the rocks' bounds (the hops), and the shapes their height band.
        std::size_t const registered = Count(text, "Mechanic::Zone(me, RockShape(") + Count(text,
            "Mechanic::Stack(me, RockShape(");
        CHECK(registered == 4);
        CHECK(Count(text, ".Within(RockBounds())") == registered);
        CHECK(Count(text, ".ZTolerance(Tune::kRockZToleranceYd)") == registered);
        CHECK(text.find("bounds.InsideFirst();") != std::string::npos);
        // Callbacks queue only (rule 11): the registry's resolves go through QueueHits.
        CHECK(Count(text, "ai.QueueHits(result.hits") == 3);
        // Boss data: Frostbolt the kick, the Surge bar do-not-kick, both slows on the dispel list.
        CHECK(text.find("d.interrupts.emplace_back(NPC_BARON, SPELL_SURGE_BAR, uint8(0));") != std::string::npos);
        CHECK(text.find("d.interrupts.emplace_back(NPC_BARON, SPELL_FROSTBOLT,") != std::string::npos);
        CHECK(text.find("d.dispels.emplace_back(SPELL_FROSTBOLT_SLOW,") != std::string::npos);
        CHECK(text.find("d.dispels.emplace_back(SPELL_FROSTBOLT_SLOW_HEROIC,") != std::string::npos);
        // The texts (rule 33) and the test keys.
        for (char const* t : { "Talk(TEXT_AGGRO);", "Talk(TEXT_SWELL);", "Talk(TEXT_SURGE_YELL);",
            "Talk(TEXT_SURGE_EMOTE);", "Talk(TEXT_DEATH);" })
            CHECK(text.find(t) != std::string::npos);
        for (char const* key : { "\"info\"", "\"state\"", "\"swell\"", "\"surge\"", "\"fling\"", "\"frostbolt\"" })
            CHECK(text.find(key) != std::string::npos);
        // RB-1: the fight's player auras come off in the one Cleanup.
        CHECK(text.find("p->RemoveAurasDueToSpell(SPELL_WATERLOGGED);") != std::string::npos);
        CHECK(text.find("p->RemoveAurasDueToSpell(SPELL_FROSTBOLT_SLOW_HEROIC);") != std::string::npos);
    }

    // ---- F-1c (R-1-A) ----------------------------------------------------------------------------------------------

    // M-1 (R-1 ruling 1 A): a heroic run of Swells and Surges with the floods held between Swells. Before the fix the
    // Surge lifted only the calm rock, and after two Swells the middle rock could stand flooded between the group's end
    // and the far end (the calm rock); now every held flood lifts for the bar, so the calm rock is always reachable.
    void TestSurgeFloods()
    {
        using Flags = std::array<bool, ROCK_COUNT>;
        Flags const all{ { true, true, true } };
        Flags const kept = FloodsDuringSurge(all, ROCK_BIG);
        CHECK(!kept[0] && !kept[1] && !kept[2]);
        CHECK(!CalmReachable(Flags{ { false, true, false } }, ROCK_RIDGE, ROCK_BIG));
        CHECK(CalmReachable(Flags{ { true, false, true } }, ROCK_RIDGE, ROCK_BIG));     // ends: start and lifted calm
        CHECK(CalmReachable(Flags{ { false, true, false } }, ROCK_RIDGE, ROCK_SMALL));
        CHECK(CalmReachable(all, ROCK_NONE, ROCK_BIG));

        // Every heroic run of 12 slots (8 Swells, 4 Surges), every start rock, every dry-rock roll (low or high).
        std::uint32_t oldBlocked = 0;
        std::uint32_t newBlocked = 0;
        std::uint32_t surges = 0;
        for (std::uint8_t start = 0; start < ROCK_COUNT; ++start)
            for (std::uint32_t mask = 0; mask < 256; ++mask)
            {
                for (bool fixed : { false, true })
                {
                    Flags flooded{ { false, false, false } };
                    std::uint8_t group = start;
                    std::uint8_t lastDry = ROCK_NONE;
                    std::uint32_t swell = 0;
                    for (std::uint32_t slot = 0; slot < 12; ++slot)
                    {
                        if (KindOfSlot(slot) == SlotKind::Swell)
                        {
                            float const roll = (mask >> (swell++ % 8)) & 1u ? 0.99f : 0.f;
                            std::uint8_t const dry = HeroicDryRock(group, lastDry, roll);
                            flooded[dry] = false;       // lifted as the Swell is marked
                            Flags const hit = SwellRocks(true, group, dry);
                            for (std::uint8_t r = 0; r < ROCK_COUNT; ++r)
                                flooded[r] = flooded[r] || hit[r];      // heroic: held until lifted
                            group = dry;                // the group hops to the neighbor dry rock
                            lastDry = dry;
                            continue;
                        }
                        std::uint8_t const calm = CalmRock(true, group, 0.5f);
                        if (fixed)
                            flooded = FloodsDuringSurge(flooded, calm);
                        else
                            flooded[calm] = false;      // the old rule: the calm rock only
                        bool const ok = CalmReachable(flooded, group, calm);
                        if (fixed)
                        {
                            newBlocked += ok ? 0 : 1;
                            ++surges;
                        }
                        else
                            oldBlocked += ok ? 0 : 1;
                        group = calm;
                        lastDry = calm;
                    }
                }
            }
        CHECK(surges == 3u * 256u * 4u);
        CHECK(oldBlocked > 0);      // the review's sequence: the old rule forced a flooded crossing
        CHECK(newBlocked == 0);

        // The script lifts through the rule, at the bar's start, before the Stack is registered.
        std::string const text = ReadFile(SourceDir() / "boss_baron_aquanis_rework.cpp");
        std::size_t const start = text.find("void StartSurge()");
        std::size_t const rule = text.find("FloodsDuringSurge(FloodedRocks(), _calm)", start);
        std::size_t const stack = text.find("Mechanic::Stack(me, RockShape(_calm)", start);
        CHECK(start != std::string::npos && rule != std::string::npos && stack != std::string::npos);
        CHECK(rule < stack);
        CHECK(text.find("Lift(_calm, \"calm\");") == std::string::npos);
    }

    // M-2 (R-1 ruling 2 A): the fight's arena is the rocks and the pool's water; the shore is outside, so a group that
    // stands only on the shore resets him (the leash's 10 s); his own leash keeps S0's box.
    void TestFightArena()
    {
        R::Arena const arena = BaronFightArena();
        auto in = [&arena](float x, float y, float z) { return arena.Contains(R::Vec2{ x, y }, z); };
        // The shore (NAVMESH 5.1 and the DC chain): the take-off, the pocket top, the far corner, the shore by the big
        // and the small island, two waterline points at -57.0 (the shore's lowest top layer inside S0's box).
        CHECK(!in(-360.27f, 34.96f, -53.09f));
        CHECK(R::ArenaFor(R::SLOT_BARON).Contains(R::Vec2{ -360.27f, 34.96f }, -53.09f));     // the bug: S0's box
        CHECK(R::ArenaFor(R::SLOT_BARON).Contains(R::Vec2{ -314.77f, 68.71f }, -53.57f));     // held the shore
        CHECK(!in(-358.1f, 32.8f, -54.9f));
        CHECK(!in(-314.77f, 68.71f, -53.57f));
        CHECK(!in(-316.3f, 67.5f, -53.8f));
        CHECK(!in(-355.2f, 62.4f, -56.0f));
        CHECK(!in(-364.f, 14.f, -57.0f));
        CHECK(!in(-284.f, 17.f, -57.0f));
        // Every rock's center and dry spots, a hop's apex, the hop captures (BM-B1's links).
        for (RockDef const& def : kRocks)
        {
            CHECK(in(def.center.x, def.center.y, def.center.z));
            CHECK(in(def.center.x, def.center.y, R::kBaronRockTopZ + 1.6f));
            for (R::Point3 const& p : def.dry)
                CHECK(in(p.x, p.y, p.z));
            // A washed player swims under the surface at his wash point.
            for (R::Point3 const& w : def.wash)
                CHECK(in(w.x, w.y, w.z - 1.f));
        }
        CHECK(in(-337.728f, 42.625f, -53.128f) && in(-337.459f, 42.760f, -53.128f));
        CHECK(in(-335.207f, 49.034f, -53.128f) && in(-329.717f, 49.536f, -53.128f));
        CHECK(in(-323.251f, 49.448f, -53.128f) && in(-323.719f, 49.042f, -53.128f));
        // The water: a swimmer at the surface beside him, the pool floor.
        CHECK(in(R::kBaronSpot.x, R::kBaronSpot.y, R::kFirstPoolSurfaceZ - 0.5f));
        CHECK(in(-330.f, 0.f, -70.f));
        CHECK(in(-330.f, 0.f, R::kFirstPoolFloorZ));
        // Off the room: below the floor, high over the rocks.
        CHECK(!in(-330.f, 0.f, -76.f));
        CHECK(!in(kRocks[ROCK_BIG].center.x, kRocks[ROCK_BIG].center.y, -40.f));
        // He hovers off every rock over the surface: outside the fight's arena, inside his own leash (S0's box).
        CHECK(!in(R::kBaronSpot.x, R::kBaronSpot.y, R::kBaronSpot.z));
        CHECK(R::ArenaFor(R::SLOT_BARON).Contains(R::Vec2{ R::kBaronSpot.x, R::kBaronSpot.y }, R::kBaronSpot.z));
        // The plane is S0's box (the water box Spat Back watches is the same plane).
        std::string const text = ReadFile(SourceDir() / "boss_baron_aquanis_rework.cpp");
        CHECK(text.find("WaterBox::Polygon({ { -364.f, -40.f }, { -270.f, -40.f }, { -270.f, 77.f },")
            != std::string::npos);
        CHECK(Near(kPoolPlane[0].x, -364.0) && Near(kPoolPlane[2].x, -270.0) && Near(kPoolPlane[2].y, 77.0));
        // RF-m1: a hop's arc crosses air between the rock boxes, outside every region (ridge to small and small to
        // big), so the guard must not switch his victim while the tank is in the air: BaronLeash turns the switch off.
        for (std::uint8_t const to : { std::uint8_t(ROCK_SMALL), std::uint8_t(ROCK_BIG) })
        {
            R::Point3 const& a = kRocks[to == ROCK_SMALL ? ROCK_RIDGE : ROCK_SMALL].center;
            R::Point3 const& b = kRocks[to].center;
            float const z = R::kBaronRockTopZ + 2.f;
            int gapSteps = 0;
            for (int i = 1; i < 100; ++i)
            {
                float const x = a.x + (b.x - a.x) * float(i) / 100.f;
                float const y = a.y + (b.y - a.y) * float(i) / 100.f;
                bool overRock = false;
                for (RockDef const& def : kRocks)
                    overRock = overRock || def.box.ContainsPlane(x, y);
                if (overRock)
                    continue;
                ++gapSteps;
                CHECK(!in(x, y, z));
            }
            CHECK(gapSteps > 0);
        }
        std::size_t const leash = text.find("DungeonKit::ArenaGuardOptions BaronLeash()");
        std::size_t const off = text.find("options.switchWhenVictimOff = false;", leash);
        std::size_t const ret = text.find("return options;", leash);
        CHECK(leash != std::string::npos && off != std::string::npos && ret != std::string::npos && off < ret);
    }

    // m-2: the shared Fling lands a pet 2 yd past its owner's landing, away from the take-off (the water for Baron),
    // not back toward it.
    void TestFlingPetSide()
    {
        std::string const text = ReadFile(SourceDir() / "BlackfathomDeepsShared.cpp");
        CHECK(text.find("std::atan2(spot.y - player->GetPositionY(), spot.x - player->GetPositionX())")
            != std::string::npos);
        CHECK(text.find("std::atan2(player->GetPositionY() - spot.y, player->GetPositionX() - spot.x)")
            == std::string::npos);
        // RF-n1: Wash (rock to water) keeps the pet back toward the rock; Spat Back (water to rock) keeps the default.
        CHECK(text.find("petSide == PetSide::Back ? -kPetBesideYd : kPetBesideYd") != std::string::npos);
        std::string const baron = ReadFile(SourceDir() / "boss_baron_aquanis_rework.cpp");
        std::size_t const wash = baron.find("void Wash(Player* player, char const* why)");
        std::size_t const back = baron.find("BlackfathomDeepsShared::PetSide::Back", wash);
        std::size_t const washEnd = baron.find("++_washes;", wash);
        CHECK(wash != std::string::npos && back != std::string::npos && washEnd != std::string::npos);
        CHECK(back < washEnd);
        CHECK(Count(baron, "PetSide::Back") == 1);
    }
}

int main()
{
    TestSliceAndTags();
    TestSlotKeyScript();
    TestHealth();
    TestSource();
    TestIds();
    TestTune();
    TestRocks();
    TestPicks();
    TestSchedule();
    TestFlingAndWaterlogged();
    TestScriptSource();
    TestSurgeFloods();
    TestFightArena();
    TestFlingPetSide();
    return Report("blackfathom_deeps_baron_aquanis_test");
}
