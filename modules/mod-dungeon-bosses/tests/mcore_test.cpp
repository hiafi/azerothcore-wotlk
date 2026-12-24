// Host tests for MoltenCoreRework.h (WP-S0, the Molten Core skeleton; HANDOFF sections 3.2, 3.3, 3.8, 3.11): the slots
// in stock order, ids and slices, the runes and brands, what a rune shows and who may douse it, the held set, the kill
// order and the cycle, embers, the brand chest, the hard mode, Majordomo's arrival, both save strings ("RMC1" and the
// stock "MC") with every slot and rune through a reload, rooms and places, the `.dbtest mc` options, and the source
// pins: the instance, the runes' script, every boss file's stub contract, the loader and the runner.
#include "../src/MoltenCore/MoltenCoreRework.h"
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

using namespace MoltenCoreRework;

namespace
{
    std::uint32_t constexpr kNotStarted = DungeonKit::State::NotStarted;
    std::uint32_t constexpr kInProgress = DungeonKit::State::InProgress;
    std::uint32_t constexpr kFail = DungeonKit::State::Fail;
    std::uint32_t constexpr kDone = DungeonKit::State::Done;

    std::filesystem::path ModuleDir()
    {
        return std::filesystem::path(__FILE__).parent_path().parent_path();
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

    bool Has(std::string const& text, std::string const& what)
    {
        return text.find(what) != std::string::npos;
    }

    States AllDone()
    {
        States s;
        s.fill(kDone);
        return s;
    }

    // Slots 0 to 7 DONE, Majordomo and Ragnaros not.
    States EightDown()
    {
        States s = AllDone();
        s[SLOT_MAJORDOMO] = kNotStarted;
        s[SLOT_RAGNAROS] = kNotStarted;
        return s;
    }

    void TestSlotsAndIds()
    {
        CHECK(kMapMoltenCore == 409 && std::string(kInstanceScriptName) == "instance_molten_core");
        CHECK(std::string(kTestCommand) == "dbtest mc" && std::string(kLogDungeon) == "mc");
        // The stock order (molten_core.h), which is the DungeonEncounter bit order.
        CHECK(SLOT_LUCIFRON == 0 && SLOT_MAGMADAR == 1 && SLOT_GEHENNAS == 2 && SLOT_GARR == 3 && SLOT_SHAZZRAH == 4);
        CHECK(SLOT_GEDDON == 5 && SLOT_SULFURON == 6 && SLOT_GOLEMAGG == 7 && SLOT_MAJORDOMO == 8);
        CHECK(SLOT_RAGNAROS == 9 && kBossCount == 10);
        CHECK(kBossEntries[SLOT_GEDDON] == 12056 && kBossEntries[SLOT_RAGNAROS] == 11502);
        CHECK(DATA_LAVA_STEAM == 10 && DATA_LAVA_SPLASH == 11);
        CHECK(ITEM_HYDRAXIAN_EMBER == 70660 && GO_BRAND_CHEST == 301650);
        CHECK(kGameObjectsShared.Contains(GO_BRAND_CHEST));

        std::set<std::string> keys;
        for (std::uint32_t slot = 0; slot < kBossCount; ++slot)
        {
            keys.insert(kBossKeys[slot]);
            CHECK(SlotOfKey(kBossKeys[slot]) == slot);
        }
        CHECK(keys.size() == kBossCount && !keys.count(kHardModeKey) && !keys.count(kTrashKey));
        CHECK(SlotOfKey("") == kBossCount && SlotOfKey("garr2") == kBossCount);

        for (std::uint32_t slot = 0; slot < kBossSpawns.size(); ++slot)
            CHECK(kBossSpawns[slot].slot == slot);

        std::set<std::uint32_t> lists{ kListRefHardMode };
        for (std::uint32_t slot = 0; slot < kBossCount; ++slot)
        {
            lists.insert(BossListRef(slot, false));
            lists.insert(BossListRef(slot, true));
        }
        CHECK(lists.size() == 2 * kBossCount + 1);
        CHECK(BossListRef(kBossCount, true) == 0);
    }

    void TestSlices()
    {
        std::vector<std::vector<IdRange>> const kinds{
            { kSpellsShared, kSpellsLucifron, kSpellsMagmadar, kSpellsGehennas, kSpellsGarr, kSpellsShazzrah,
                kSpellsGeddon, kSpellsSulfuron, kSpellsGolemagg, kSpellsMajordomo, kSpellsRagnaros, kSpellsHardMode,
                kSpellsTrashA, kSpellsTrashB, kSpellsSpare },
            { kCreaturesShared, kCreaturesLucifron, kCreaturesMagmadar, kCreaturesGehennas, kCreaturesGarr,
                kCreaturesShazzrah, kCreaturesGeddon, kCreaturesSulfuron, kCreaturesGolemagg, kCreaturesMajordomo,
                kCreaturesRagnaros, kCreaturesHardMode, kCreaturesTrashA, kCreaturesTrashB, kCreaturesSpare },
            { kGameObjectsShared, kGameObjectsShazzrah, kGameObjectsSulfuron, kGameObjectsMajordomo,
                kGameObjectsRagnaros, kGameObjectsHardMode, kGameObjectsSpare },
            { kDrillTagsShared, kDrillTagsLucifron, kDrillTagsMagmadar, kDrillTagsGehennas, kDrillTagsGarr,
                kDrillTagsShazzrah, kDrillTagsGeddon, kDrillTagsSulfuron, kDrillTagsGolemagg, kDrillTagsMajordomo,
                kDrillTagsRagnaros, kDrillTagsHardMode, kDrillTagsTrashA, kDrillTagsTrashB }
        };
        std::array<IdRange, 4> const blocks{ { { 224800, 226199 }, { 302250, 302449 }, { 301650, 301699 },
            { 1600, 1799 } } };
        for (std::size_t k = 0; k < kinds.size(); ++k)
        {
            // Back to back from the first id to the last: no gap, no overlap.
            std::uint32_t next = blocks[k].first;
            for (IdRange const& r : kinds[k])
            {
                CHECK(r.first == next && r.last >= r.first);
                next = r.last + 1;
            }
            CHECK(next == blocks[k].last + 1);
        }
    }

    void TestRunes()
    {
        std::set<std::uint32_t> gos;
        for (std::uint32_t b = 0; b < kBrandCount; ++b)
        {
            Rune const& r = kRunes[b];
            CHECK(r.brand == b && BrandOfSlot(r.slot) == b && SlotOfBrand(b) == r.slot);
            CHECK(RuneOfGo(r.rune) == &r && RuneOfGo(r.circle) == &r);
            CHECK(r.rune >= 176951 && r.rune <= 176957 && r.circle >= 178187 && r.circle <= 178193);
            gos.insert(r.rune);
            gos.insert(r.circle);
        }
        CHECK(gos.size() == 14 && RuneOfGo(GO_CACHE_OF_THE_FIRELORD) == nullptr);
        CHECK(BrandOfSlot(SLOT_LUCIFRON) == BRAND_NONE && BrandOfSlot(SLOT_MAJORDOMO) == BRAND_NONE);
        CHECK(BrandOfSlot(SLOT_RAGNAROS) == BRAND_NONE && BrandBit(BRAND_NONE) == 0);
        CHECK(kRunes[BRAND_KRESS].rune == 176956 && kRunes[BRAND_KRESS].slot == SLOT_MAGMADAR);
        CHECK(kRunes[BRAND_THERI].slot == SLOT_GOLEMAGG && std::string(BrandName(BRAND_THERI)) == "Theri");
        CHECK(BrandOfKey("zeth") == BRAND_ZETH && BrandOfKey("geddon") == BRAND_ZETH);
        CHECK(BrandOfKey("lucifron") == BRAND_NONE && BrandOfKey("x") == BRAND_NONE);
        CHECK(BrandCount(0) == 0 && BrandCount(kBrandMaskAll) == 7 && BrandCount(0x15) == 3);
    }

    void TestRuneStates()
    {
        CHECK(RuneStateOf(true, kNotStarted, false) == RUNE_SEALED);
        CHECK(RuneStateOf(true, kInProgress, true) == RUNE_SEALED);
        CHECK(RuneStateOf(true, kDone, false) == RUNE_BURNING);
        CHECK(RuneStateOf(true, kDone, true) == RUNE_DOUSED);
        CHECK(RuneStateOf(false, kDone, false) == RUNE_DOUSED);     // normal: out at the kill
    }

    // Dousing takes the right rune out and no other.
    void TestDouse()
    {
        States const eight = EightDown();
        for (std::uint32_t slot = 0; slot < kBossCount; ++slot)
        {
            std::uint32_t const brand = BrandOfSlot(slot);
            DouseVerdict const verdict = DouseCheck(slot, true, eight, 0, false);
            CHECK(verdict == (brand == BRAND_NONE ? DOUSE_NO_RUNE : DOUSE_OK));
            if (brand == BRAND_NONE)
                continue;
            CHECK(DouseCheck(slot, true, eight, BrandBit(brand), false) == DOUSE_NOT_BURNING);
            CHECK(DouseCheck(slot, true, eight, kBrandMaskAll & ~BrandBit(brand), false) == DOUSE_OK);
            CHECK(DouseCheck(slot, false, eight, 0, false) == DOUSE_NOT_BURNING);
            CHECK(DouseCheck(slot, true, eight, 0, true) == DOUSE_IN_COMBAT);
            States alive = eight;
            alive[slot] = kNotStarted;
            CHECK(DouseCheck(slot, true, alive, 0, false) == DOUSE_NOT_BURNING);
            CHECK(HeldMask(true, eight, BrandBit(brand)) == (kBrandMaskAll & ~BrandBit(brand)));
        }
        CHECK(DouseCheck(kBossCount + 3, true, eight, 0, false) == DOUSE_NO_RUNE);
        CHECK(std::string(DouseText(DOUSE_BOT)) == "a bot never touches a rune");
    }

    void TestHeld()
    {
        States s{};
        CHECK(HeldMask(true, s, 0) == 0);
        s[SLOT_LUCIFRON] = kDone;
        CHECK(HeldMask(true, s, 0) == 0);
        s[SLOT_GARR] = kDone;
        s[SLOT_MAGMADAR] = kFail;
        CHECK(HeldMask(true, s, 0) == BrandBit(BRAND_BLAZ));
        CHECK(HeldMask(false, s, 0) == 0);
        CHECK(HeldMask(false, AllDone(), 0) == 0 && HeldMask(true, AllDone(), 0) == kBrandMaskAll);
        // The boss's own brand is never against him.
        CHECK(BrandsAgainst(SLOT_GARR, kBrandMaskAll) == (kBrandMaskAll & ~BrandBit(BRAND_BLAZ)));
        CHECK(BrandsAgainst(SLOT_LUCIFRON, kBrandMaskAll) == kBrandMaskAll);
        CHECK(BrandsAgainst(SLOT_RAGNAROS, kBrandMaskAll) == kBrandMaskAll);
        CHECK(BrandsAgainst(kBossCount, 0x7F) == 0x7F);
    }

    void TestCycle()
    {
        // Killed: Garr, Magmadar, Theri's Golemagg.
        std::uint32_t order = 0;
        for (std::uint32_t const b : { BRAND_BLAZ, BRAND_KRESS, BRAND_THERI, BRAND_BLAZ })
            order = AddKill(order, b);
        CHECK((KillOrderOf(order) == std::vector<std::uint32_t>{ BRAND_BLAZ, BRAND_KRESS, BRAND_THERI }));
        CHECK(PackKillOrder(KillOrderOf(order)) == order);

        std::uint32_t const held = BrandBit(BRAND_BLAZ) | BrandBit(BRAND_KRESS) | BrandBit(BRAND_THERI);
        std::vector<std::uint32_t> fired;
        std::uint32_t last = BRAND_NONE;
        for (int i = 0; i < 6; ++i)
            fired.push_back(last = NextBrand(held, order, last));
        CHECK((fired == std::vector<std::uint32_t>{ BRAND_BLAZ, BRAND_KRESS, BRAND_THERI, BRAND_BLAZ, BRAND_KRESS,
            BRAND_THERI }));

        // The one that fired last is doused: the next one still follows its place.
        CHECK(NextBrand(held & ~BrandBit(BRAND_KRESS), order, BRAND_KRESS) == BRAND_THERI);
        // A new kill joins at the end of the round.
        std::uint32_t const more = AddKill(order, BRAND_MOHN);
        CHECK(NextBrand(held | BrandBit(BRAND_MOHN), more, BRAND_THERI) == BRAND_MOHN);
        CHECK(NextBrand(held | BrandBit(BRAND_MOHN), more, BRAND_MOHN) == BRAND_BLAZ);
        // Alone, it comes again; with none held, nothing does.
        CHECK(NextBrand(BrandBit(BRAND_KORO), order, BRAND_KORO) == BRAND_KORO);
        CHECK(NextBrand(0, order, BRAND_KRESS) == BRAND_NONE);
        // No order known (`brands=` in a test, an old save): rune order.
        CHECK(NextBrand(kBrandMaskAll, 0, BRAND_NONE) == BRAND_KRESS);
        CHECK(NextBrand(kBrandMaskAll, 0, BRAND_THERI) == BRAND_KRESS);

        std::set<std::uint32_t> all;
        for (std::uint32_t const b : FullOrder(order))
            all.insert(b);
        CHECK(all.size() == kBrandCount);
        CHECK((KillOrderOf(KeepKills(order, BrandBit(BRAND_THERI))) == std::vector<std::uint32_t>{ BRAND_THERI }));
        CHECK(KillOrderOf(0xFFFFFFFFu).size() <= kBrandCount);
        CHECK(AddKill(order, BRAND_NONE) == order);
    }

    // A whole heroic run with no rune doused, in slot order: 0 to 6, then 7 and 7.
    void TestEmbers()
    {
        States s{};
        std::uint32_t total = 0;
        std::vector<std::uint32_t> paid;
        for (std::uint32_t slot = 0; slot < kBossCount; ++slot)
        {
            // GrantEmbers runs before the slot is DONE, and the boss's own brand never counts, not even if it were.
            std::uint32_t const owed = EmbersOwed(slot, HeldMask(true, s, 0));
            s[slot] = kDone;
            CHECK(EmbersOwed(slot, HeldMask(true, s, 0)) == owed);
            paid.push_back(owed);
            total += owed;
        }
        CHECK((paid == std::vector<std::uint32_t>{ 0, 0, 1, 2, 3, 4, 5, 6, 7, 7 }));
        CHECK(total == 35);
        CHECK(EmbersOwed(SLOT_GARR, BrandBit(BRAND_BLAZ)) == 0);
        CHECK(EmbersOwed(SLOT_GOLEMAGG, kBrandMaskAll) == 6);
        CHECK(EmbersOwed(kBossCount, kBrandMaskAll) == 0);
    }

    void TestChestAndHardMode()
    {
        std::array<std::uint32_t, 8> const items{ { 0, 0, 1, 1, 2, 2, 3, 3 } };
        std::uint32_t mask = 0;
        for (std::uint32_t n = 0; n <= kBrandCount; ++n)
        {
            CHECK(ChestItems(mask) == items[n]);
            CHECK(ChestListRefs(mask).size() == n);
            mask |= BrandBit(n);
        }
        // The heroic lists of the bosses whose brands were latched, no others.
        CHECK((ChestListRefs(BrandBit(BRAND_KRESS) | BrandBit(BRAND_KORO)) == std::vector<std::uint32_t>{
            BossListRef(SLOT_MAGMADAR, true), BossListRef(SLOT_SULFURON, true) }));

        CHECK(HardModeArmed(true, kBrandMaskAll) && !HardModeArmed(false, kBrandMaskAll));
        for (std::uint32_t b = 0; b < kBrandCount; ++b)
            CHECK(!HardModeArmed(true, kBrandMaskAll & ~BrandBit(b)));
        CHECK(kHardModeLootPerK == 10);
    }

    // He comes when all eight are dead, Lucifron included, burning runes or not (the check never sees the runes).
    void TestMajordomo()
    {
        States s = EightDown();
        CHECK(HeldMask(true, s, 0) == kBrandMaskAll);
        CHECK(MajordomoDue(s, false, false) == MAJORDOMO_BATTLE);
        for (std::uint32_t slot = 0; slot < SLOT_MAJORDOMO; ++slot)
        {
            States one = s;
            one[slot] = kFail;
            CHECK(MajordomoDue(one, false, false) == MAJORDOMO_NOWHERE);
        }
        CHECK(MajordomoDue(s, true, false) == MAJORDOMO_NOWHERE);
        s[SLOT_MAJORDOMO] = kDone;
        CHECK(MajordomoDue(s, false, false) == MAJORDOMO_AT_RAGNAROS);
        CHECK(MajordomoDue(s, false, true) == MAJORDOMO_NOWHERE);
        s[SLOT_RAGNAROS] = kDone;
        CHECK(MajordomoDue(s, false, false) == MAJORDOMO_NOWHERE);
    }

    void TestSlotRules()
    {
        CHECK(!SlotWriteAllowed(kDone, kNotStarted, false) && !SlotWriteAllowed(kDone, kInProgress, false));
        CHECK(SlotWriteAllowed(kDone, kNotStarted, true) && SlotWriteAllowed(kDone, kDone, false));
        CHECK(SlotWriteAllowed(kInProgress, kDone, false));
        CHECK(SettledSlotState(DungeonKit::State::ToBeDecided) == kNotStarted && SettledSlotState(kDone) == kDone);
        CHECK(FightOver(kInProgress, kNotStarted) && FightOver(kInProgress, kDone));
        CHECK(!FightOver(kNotStarted, kInProgress) && !FightOver(kNotStarted, kNotStarted));
    }

    bool Same(McSave const& a, McSave const& b)
    {
        return a.states == b.states && a.doused == b.doused && a.brandOrder == b.brandOrder
            && a.brandLast == b.brandLast && a.geddonWalked == b.geddonWalked && a.hardModeKill == b.hardModeKill;
    }

    void TestSave()
    {
        McSave s;
        s.states = AllDone();
        s.doused = BrandBit(BRAND_MOHN) | BrandBit(BRAND_THERI);
        for (std::uint32_t b = kBrandCount; b-- > 0;)
            s.brandOrder = AddKill(s.brandOrder, b);
        s.brandLast = BRAND_KORO + 1;
        s.geddonWalked = 1;
        s.hardModeKill = 1;
        McSave back;
        CHECK(ParseMcSave(FormatMcSave(s), back) && Same(s, back));
        CHECK(FormatMcSave(back) == FormatMcSave(s));
        CHECK(FormatMcSave(s).rfind("R M C 1 ", 0) == 0);

        // Every slot, DONE alone, through a reload.
        for (std::uint32_t slot = 0; slot < kBossCount; ++slot)
        {
            McSave one;
            one.states[slot] = kDone;
            CHECK(ParseMcSave(FormatMcSave(one), back) && Same(one, back));
        }

        // Every rune on heroic: burning before the reload, burning after it, and the other way round.
        for (std::uint32_t b = 0; b < kBrandCount; ++b)
        {
            McSave run;
            run.states = EightDown();
            run.doused = BrandBit(b);
            CHECK(ParseMcSave(FormatMcSave(run), back));
            for (std::uint32_t other = 0; other < kBrandCount; ++other)
                CHECK(RuneStateOf(true, back.states[SlotOfBrand(other)], (back.doused & BrandBit(other)) != 0)
                    == (other == b ? RUNE_DOUSED : RUNE_BURNING));
            CHECK(HeldMask(true, back.states, back.doused) == (kBrandMaskAll & ~BrandBit(b)));
        }

        // The cycle goes on where it stood: position and order survive.
        McSave cycle;
        cycle.states[SLOT_GARR] = kDone;
        cycle.states[SLOT_MAGMADAR] = kDone;
        cycle.brandOrder = AddKill(AddKill(0, BRAND_BLAZ), BRAND_KRESS);
        cycle.brandLast = BRAND_BLAZ + 1;
        CHECK(ParseMcSave(FormatMcSave(cycle), back));
        CHECK(NextBrand(HeldMask(true, back.states, back.doused), back.brandOrder, back.brandLast - 1) == BRAND_KRESS);

        // A fight cut off by the save loads as not started.
        McSave cut;
        cut.states[SLOT_RAGNAROS] = kInProgress;
        CHECK(ParseMcSave(FormatMcSave(cut), back) && back.states[SLOT_RAGNAROS] == kNotStarted);
    }

    void TestStockSave()
    {
        McSave back;
        // Magmadar, Garr and Lucifron dead in a raid saved by the stock script: no brand, their runes out.
        CHECK(ParseMcSave("M C 3 3 0 3 0 0 0 0 0 0 ", back));
        CHECK(back.states[SLOT_LUCIFRON] == kDone && back.states[SLOT_MAGMADAR] == kDone);
        CHECK(back.states[SLOT_GEHENNAS] == kNotStarted && back.states[SLOT_GARR] == kDone);
        CHECK(back.doused == (BrandBit(BRAND_KRESS) | BrandBit(BRAND_BLAZ)));
        CHECK(HeldMask(true, back.states, back.doused) == 0 && back.brandOrder == 0 && back.brandLast == 0);
        CHECK(!back.geddonWalked && !back.hardModeKill);
        // The completed-encounter mask fills what the string lacks.
        CHECK(ParseMcSave("M C 3 3 0 3 0 0 0 0 0 0 ", back, 1u << SLOT_GEHENNAS));
        CHECK(back.states[SLOT_GEHENNAS] == kDone && (back.doused & BrandBit(BRAND_MOHN)));
        // The mask is a stock save's help only: this build's string is complete.
        McSave none;
        CHECK(ParseMcSave(FormatMcSave(none), back, 0x3FF) && Same(none, back));

        CHECK(!ParseMcSave("", back) && !ParseMcSave("X Y 1 2 3", back) && !ParseMcSave("R M C", back));
    }

    void TestSanitize()
    {
        McSave s;
        s.states[SLOT_GARR] = kDone;
        s.doused = 0xFFFFFFFFu;
        s.brandOrder = PackKillOrder({ BRAND_KRESS, BRAND_BLAZ });
        s.brandLast = 99;
        s.geddonWalked = 1;
        s.hardModeKill = 1;
        SanitizeMcSave(s);
        CHECK(s.doused == BrandBit(BRAND_BLAZ));
        CHECK((KillOrderOf(s.brandOrder) == std::vector<std::uint32_t>{ BRAND_BLAZ }));
        CHECK(!s.brandLast && !s.geddonWalked && !s.hardModeKill);
        s.states[SLOT_SHAZZRAH] = kDone;
        s.geddonWalked = 1;
        SanitizeMcSave(s);
        CHECK(s.geddonWalked == 1);
    }

    void TestRooms()
    {
        for (std::uint32_t slot = 0; slot < kBossSpots.size(); ++slot)
        {
            Arena const room = ArenaFor(slot);
            Point3 const& at = kBossSpots[slot];
            CHECK(room.Contains(at.XY(), at.z));
            CHECK(!room.Contains(kPlaces[0].at.XY(), kPlaces[0].at.z));
        }
        // Majordomo and Ragnaros at their stock points.
        CHECK(ArenaFor(SLOT_MAJORDOMO).Contains(kMajordomoSummonSpot.XY(), kMajordomoSummonSpot.z));
        Arena const pool = ArenaFor(SLOT_RAGNAROS);
        CHECK(pool.Contains(kRagnarosSpot.XY(), kRagnarosSpot.z));
        CHECK(pool.Contains(kMajordomoAtRagnaros.XY(), kMajordomoAtRagnaros.z));
        CHECK(pool.Contains(kRagnarosCheckpoint.XY(), kRagnarosCheckpoint.z));

        std::set<std::string> names;
        for (Place const& place : kPlaces)
            names.insert(place.name);
        CHECK(names.size() == kPlaces.size());
        for (char const* key : kBossKeys)
            CHECK(names.count(key) == 1);
        for (std::uint32_t slot = 0; slot < SLOT_MAJORDOMO; ++slot)
            CHECK(names.count("after-" + std::string(kBossKeys[slot])) == 1);
    }

    void TestHealth()
    {
        for (std::uint32_t slot = 0; slot < kBossCount; ++slot)
        {
            CHECK((kHealthPerPlayer[slot].normal == 0) == (slot == SLOT_MAJORDOMO));
            CHECK(kHealthPerPlayer[slot].heroic >= kHealthPerPlayer[slot].normal);
        }
        CHECK(kHealthPerPlayer[SLOT_RAGNAROS].normal == 340000 && kHealthPerPlayer[SLOT_RAGNAROS].heroic == 450000);
    }

    void TestOptions()
    {
        RunOptions o = ParseRunOptions("");
        CHECK(!o.heroic && !o.pull && !o.brands && !o.health && o.error.empty());
        o = ParseRunOptions("  health 25 brands=0x7F  pull heroic ");
        CHECK(o.heroic && o.pull && o.brands == 0x7Fu && o.health == 25u && o.error.empty());
        CHECK(ParseRunOptions("brands=127").brands == 127u && ParseRunOptions("brands=0").brands == 0u);
        CHECK(ParseRunOptions("brands=128").error == "brands=128");
        CHECK(!ParseRunOptions("brands=").error.empty() && !ParseRunOptions("brands=x").error.empty());
        CHECK(ParseRunOptions("pull now").error == "now");
        CHECK(ParseRunOptions("health").error == "health" && ParseRunOptions("health 0").error == "0");
        CHECK(ParseRunOptions("health 101").error == "101");
        CHECK(!ReadNumber("") && !ReadNumber("0x") && ReadNumber("0x10") == 16u && !ReadNumber("-1"));
    }

    // What only the engine can prove is pinned in the source here, and listed as unverified in the S0 report.
    void TestInstanceSource()
    {
        std::string const cpp = ReadFile(ModuleDir() / "src/MoltenCore/instance_molten_core_rework.cpp");
        CHECK(!cpp.empty());
        CHECK(Has(cpp, "InstanceMapScript(kInstanceScriptName, kMapMoltenCore)"));
        CHECK(Has(cpp, "RegisterDungeonReworkGameObjectAI(go_mcore_rune, kInstanceScriptName)"));
        CHECK(Has(cpp, "as of commit 2c4b7c3cd4"));
        CHECK(Has(cpp, "RegisterBossSpawn(spawn.guid, spawn.slot)"));
        // The latch and the verdict: written at the pull, and read by the frame through one accessor.
        CHECK(Has(cpp, "_latched = Held();"));
        // The Lava Burst objects are no longer handed to Ragnaros.
        CHECK(!Has(cpp, "case GO_LAVA_BURST") && !Has(cpp, "DATA_LAVA_BURST"));
        // Majordomo never dies: his encounter credit is given at his win, once, and not over the stock script's own.
        CHECK(Count(cpp, "UpdateEncounterState(") == 1 && Has(cpp, "majordomo && DungeonKit::RaidAIOf(majordomo)"));
        // One saver and one reader.
        CHECK(Count(cpp, "FormatMcSave(") == 1 && Count(cpp, "ParseMcSave(") == 1);
        // A click never falls through to the engine's button, and a bot's click is refused before the instance sees it.
        std::size_t const click = cpp.find("bool GossipHello");
        CHECK(click != std::string::npos);
        CHECK(cpp.find("IsBotPlayer(player)", click) < cpp.find("SetData(DATA_DOUSE_RUNE", click));
    }

    void TestSharedSource()
    {
        std::string const cpp = ReadFile(ModuleDir() / "src/MoltenCore/MoltenCoreShared.cpp");
        CHECK(Count(cpp, "ITEM_HYDRAXIAN_EMBER") >= 1);
        // Nothing else in the folder gives the ember.
        for (auto const& entry : std::filesystem::directory_iterator(ModuleDir() / "src/MoltenCore"))
        {
            std::string const name = entry.path().filename().string();
            std::string const text = ReadFile(entry.path());
            if (name != "MoltenCoreRework.h" && name != "MoltenCoreShared.cpp")
                CHECK(!Has(text, "ITEM_HYDRAXIAN_EMBER") && !Has(text, "70660"));
        }
    }

    struct BossFile
    {
        char const* name;
        std::uint32_t slot;
    };

    // The contract every boss package keeps: one file, one script name, the kit's frame, its own `.dbtest mc` key, and
    // no embers of its own (McRaidBossAI pays them once, at the kill or the win, before the slot is DONE).
    void TestBossFiles()
    {
        std::array<BossFile, kBossCount> const files{ {
            { "boss_lucifron_rework", SLOT_LUCIFRON }, { "boss_magmadar_rework", SLOT_MAGMADAR },
            { "boss_gehennas_rework", SLOT_GEHENNAS }, { "boss_garr_rework", SLOT_GARR },
            { "boss_shazzrah_rework", SLOT_SHAZZRAH }, { "boss_baron_geddon_rework", SLOT_GEDDON },
            { "boss_sulfuron_rework", SLOT_SULFURON }, { "boss_golemagg_rework", SLOT_GOLEMAGG },
            { "boss_majordomo_rework", SLOT_MAJORDOMO }, { "boss_ragnaros_rework", SLOT_RAGNAROS },
        } };
        for (BossFile const& file : files)
        {
            std::string const name = file.name;
            std::string const cpp = ReadFile(ModuleDir() / "src/MoltenCore" / (name + ".cpp"));
            CHECK(Has(cpp, "void AddSC_" + name + "()"));
            CHECK(Has(cpp, "RegisterDungeonReworkCreatureAI(" + name + ", kInstanceScriptName)"));
            CHECK(Has(cpp, "McTest::RegisterBoss(") && Has(cpp, "McTest::BossRun<"));
            CHECK(Has(cpp, "McRaidBossAI(") && !Has(cpp, "GrantEmbers("));
        }
        std::string const ragnaros = ReadFile(ModuleDir() / "src/MoltenCore/boss_ragnaros_rework.cpp");
        CHECK(Has(ragnaros, "IsHardModePull(instance)") && Count(ragnaros, "OpenBrandChest(") == 1);
    }

    void TestLoaderAndRunner()
    {
        std::string const loader = ReadFile(ModuleDir() / "src/dungeon_bosses_loader.cpp");
        std::string const runner = ReadFile(ModuleDir() / "tests/run.sh");
        // Every AddSC_ of this folder is declared and called once by the loader, or called by another one here (the
        // kit's two parts); every mcore_ test is in the runner's list.
        std::string folder;
        for (auto const& entry : std::filesystem::directory_iterator(ModuleDir() / "src/MoltenCore"))
            if (entry.path().extension() == ".cpp")
                folder += ReadFile(entry.path());
        std::size_t scripts = 0;
        for (std::size_t at = folder.find("\nvoid AddSC_"); at != std::string::npos;
            at = folder.find("\nvoid AddSC_", at + 1))
        {
            std::string const name = folder.substr(at + 6, folder.find('(', at) - at - 6);
            std::size_t const inner = Count(folder, "    " + name + "();");
            CHECK(Count(loader, "void " + name + "();") + inner == 1);
            CHECK(Count(loader, "    " + name + "();") + inner == 1);
            ++scripts;
        }
        CHECK(scripts >= 15 + 2);       // S0's instance, shell and 13 stubs; the gear's two
        for (auto const& entry : std::filesystem::directory_iterator(ModuleDir() / "tests"))
        {
            std::string const stem = entry.path().stem().string();
            if (stem.rfind("mcore_", 0) == 0 && entry.path().extension() == ".cpp")
                CHECK(Has(runner, "\n  " + stem + "\n"));
        }
        CHECK(Has(runner, "[mcore]='^mcore_"));
        // The shell comes after the boss files, whose tables it collects.
        CHECK(loader.find("    AddSC_ragnaros_hard_mode_rework();")
            < loader.find("    AddSC_dungeon_bosses_mc_commandscript();"));
    }
}

int main()
{
    TestSlotsAndIds();
    TestSlices();
    TestRunes();
    TestRuneStates();
    TestDouse();
    TestHeld();
    TestCycle();
    TestEmbers();
    TestChestAndHardMode();
    TestMajordomo();
    TestSlotRules();
    TestSave();
    TestStockSave();
    TestSanitize();
    TestRooms();
    TestHealth();
    TestOptions();
    TestInstanceSource();
    TestSharedSource();
    TestBossFiles();
    TestLoaderAndRunner();
    return Report("mcore_test");
}
