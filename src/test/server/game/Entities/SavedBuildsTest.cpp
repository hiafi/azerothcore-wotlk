/*
 * This file is part of the AzerothCore Project. See AUTHORS file for Copyright information
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 * FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for
 * more details.
 *
 * You should have received a copy of the GNU General Public License along
 * with this program. If not, see <http://www.gnu.org/licenses/>.
 */

// Custom: Class Advancement UI H5, saved builds - pins the pure rules (SavedBuilds.h): names, the count, the swap and
// delete checks, the row blob formats, the BL message, the glyph fit (161A, H5 ruling 166A) and the load's fixpoint
// loop with its 156 leftovers. The rules take plain values, so no Player is needed.

#include "SavedBuilds.h"
#include "gtest/gtest.h"
#include <map>
#include <set>
#include <string>
#include <vector>

namespace
{
using namespace SavedBuilds;

Build MakeBuild(uint8 id, std::string name, bool active = false, uint8 sortOrder = 0, std::string set = "")
{
    Build build;
    build.id = id;
    build.name = std::move(name);
    build.active = active;
    build.sortOrder = sortOrder ? sortOrder : id;
    build.equipmentSet = std::move(set);
    return build;
}

// ---- names ----

TEST(SavedBuildsTest, NamesAreTrimmedAndOneToTwentyFourBytes)
{
    std::vector<Build> const builds;
    std::string out;
    EXPECT_EQ(CheckName("  Raid Heals\t", builds, 0, out), Code::Ok);
    EXPECT_EQ(out, "Raid Heals");
    EXPECT_EQ(CheckName("   ", builds, 0, out), Code::BadName);
    EXPECT_EQ(CheckName("", builds, 0, out), Code::BadName);
    EXPECT_EQ(CheckName(std::string(24, 'a'), builds, 0, out), Code::Ok);
    EXPECT_EQ(CheckName(std::string(25, 'a'), builds, 0, out), Code::BadName);
    // 24 bytes after the trim is fine even with padding around it
    EXPECT_EQ(CheckName("  " + std::string(24, 'b') + "  ", builds, 0, out), Code::Ok);
}

TEST(SavedBuildsTest, NamesRefuseSeparatorsAndControlCharacters)
{
    std::vector<Build> const builds;
    std::string out;
    for (std::string bad : std::vector<std::string>{ "a;b", "a:b", "a,b", "a|cff", std::string("a\x01" "b"),
                                                     std::string("a\x7f"), std::string("a\nb") })
        EXPECT_EQ(CheckName(bad, builds, 0, out), Code::BadName) << bad;

    // UTF-8 counts bytes: 12 two-byte letters fit, 13 do not
    std::string umlauts;
    for (int i = 0; i < 12; ++i)
        umlauts += "\xc3\xa4";

    EXPECT_EQ(CheckName(umlauts, builds, 0, out), Code::Ok);
    EXPECT_EQ(CheckName(umlauts + "\xc3\xa4", builds, 0, out), Code::BadName);
}

TEST(SavedBuildsTest, NamesAreUniqueCaseInsensitivelyExceptTheRenamedBuild)
{
    std::vector<Build> const builds = { MakeBuild(1, "Build 1", true), MakeBuild(2, "PvP") };
    std::string out;
    EXPECT_EQ(CheckName("build 1", builds, 0, out), Code::DuplicateName);
    EXPECT_EQ(CheckName(" pvp ", builds, 0, out), Code::DuplicateName);
    EXPECT_EQ(CheckName("PVP", builds, 2, out), Code::Ok);   // renaming build 2 to its own name, recased
    EXPECT_EQ(out, "PVP");
    EXPECT_EQ(CheckName("pvp", builds, 1, out), Code::DuplicateName);
}

TEST(SavedBuildsTest, UniqueNameAddsANumberWithinTheByteCap)
{
    std::vector<Build> builds = { MakeBuild(1, "Second Spec") };
    EXPECT_EQ(UniqueName("Second Spec", builds), "Second Spec 2");
    builds.push_back(MakeBuild(2, "second spec 2"));
    EXPECT_EQ(UniqueName("Second Spec", builds), "Second Spec 3");
    EXPECT_EQ(UniqueName("Fresh", builds), "Fresh");

    std::vector<Build> const full = { MakeBuild(1, std::string(24, 'x')) };
    std::string const name = UniqueName(std::string(24, 'x'), full);
    EXPECT_EQ(name, std::string(22, 'x') + " 2");
    EXPECT_LE(name.size(), MAX_NAME_BYTES);
}

TEST(SavedBuildsTest, FirstBuildAndCastConstants)
{
    EXPECT_EQ(FIRST_BUILD_NAME, "Build 1");      // H5 ruling 162A
    EXPECT_EQ(CAST_MS, 5000u);                   // H5 ruling 164A
    EXPECT_EQ(MAX_BUILDS, 5u);                   // 153A
    EXPECT_EQ(MAX_NAME_BYTES, 24u);
    std::string out;
    EXPECT_EQ(CheckName(FIRST_BUILD_NAME, {}, 0, out), Code::Ok);
    EXPECT_EQ(CheckName(CONVERTED_BUILD_NAME, {}, 0, out), Code::Ok);
}

// ---- the count, ids and the active row ----

TEST(SavedBuildsTest, FiveBuildsAtMost)
{
    EXPECT_EQ(CheckNew(0), Code::Ok);
    EXPECT_EQ(CheckNew(4), Code::Ok);
    EXPECT_EQ(CheckNew(5), Code::Limit);
    EXPECT_EQ(CheckNew(6), Code::Limit);

    // H5 ruling 168A: a converted second group needs a free slot
    EXPECT_TRUE(KeepsConvertedGroup(4));
    EXPECT_FALSE(KeepsConvertedGroup(5));
}

TEST(SavedBuildsTest, IdsAreTheLowestFreeAndOrderGoesLast)
{
    std::vector<Build> builds = { MakeBuild(1, "a", true, 1), MakeBuild(3, "b", false, 7) };
    EXPECT_EQ(NextBuildId(builds), 2);
    EXPECT_EQ(NextSortOrder(builds), 8);
    EXPECT_EQ(NextBuildId({}), 1);
    EXPECT_EQ(NextSortOrder({}), 1);

    std::vector<Build> all;
    for (uint32 id = 1; id <= MAX_BUILD_ID; ++id)
        all.push_back(MakeBuild(uint8(id), std::to_string(id), false, 255));

    EXPECT_EQ(NextBuildId(all), 0);
    EXPECT_EQ(NextSortOrder(all), 255);
}

TEST(SavedBuildsTest, NormalizeKeepsExactlyOneActiveInSavedOrder)
{
    std::vector<Build> builds = { MakeBuild(2, "b", true, 2), MakeBuild(1, "a", false, 5), MakeBuild(3, "c", true, 1) };
    EXPECT_TRUE(Normalize(builds));
    ASSERT_EQ(builds.size(), 3u);
    EXPECT_EQ(builds[0].id, 3);   // sortOrder 1 first
    EXPECT_TRUE(builds[0].active);
    EXPECT_FALSE(builds[1].active);
    EXPECT_FALSE(builds[2].active);
    EXPECT_FALSE(Normalize(builds));

    std::vector<Build> none = { MakeBuild(4, "x", false, 3), MakeBuild(5, "y", false, 2) };
    EXPECT_TRUE(Normalize(none));
    EXPECT_EQ(none.front().id, 5);
    EXPECT_TRUE(none.front().active);
    EXPECT_EQ(ActiveBuild(none)->id, 5);
    EXPECT_EQ(FindBuild(none, 4)->name, "x");
    EXPECT_EQ(FindBuild(none, 9), nullptr);
}

// ---- delete (H5 ruling 165A) ----

TEST(SavedBuildsTest, DeleteNeverTheBuildOnNorTheLast)
{
    std::vector<Build> const one = { MakeBuild(1, "a", true) };
    EXPECT_EQ(CheckDelete(one, 1, false), Code::DeleteLast);
    EXPECT_EQ(CheckDelete(one, 2, false), Code::Unknown);

    std::vector<Build> const two = { MakeBuild(1, "a", true), MakeBuild(2, "b") };
    EXPECT_EQ(CheckDelete(two, 1, false), Code::DeleteActive);
    EXPECT_EQ(CheckDelete(two, 2, false), Code::Ok);
    EXPECT_EQ(CheckDelete(two, 2, true), Code::Busy);   // a load is pending
}

// ---- the swap checks (154A) ----

SwapState GoodSwap()
{
    SwapState state;
    state.targetExists = true;
    return state;
}

TEST(SavedBuildsTest, SwapIsAllowedOutOfCombatAliveWithAnotherBuild)
{
    EXPECT_EQ(CheckSwap(GoodSwap()), Code::Ok);
}

TEST(SavedBuildsTest, SwapRefusalsEachHaveTheirCode)
{
    auto with = [](auto change) { SwapState state = GoodSwap(); change(state); return CheckSwap(state); };
    EXPECT_EQ(with([](SwapState& s) { s.enabled = false; }), Code::Disabled);
    EXPECT_EQ(with([](SwapState& s) { s.targetExists = false; }), Code::Unknown);
    EXPECT_EQ(with([](SwapState& s) { s.targetActive = true; }), Code::AlreadyOn);
    EXPECT_EQ(with([](SwapState& s) { s.loadPending = true; }), Code::Busy);
    EXPECT_EQ(with([](SwapState& s) { s.teleportingFar = true; }), Code::Busy);
    EXPECT_EQ(with([](SwapState& s) { s.alive = false; }), Code::Dead);
    EXPECT_EQ(with([](SwapState& s) { s.inCombat = true; }), Code::InCombat);
    EXPECT_EQ(with([](SwapState& s) { s.battlegroundRunning = true; }), Code::Battleground);   // H5 ruling 167A
    EXPECT_EQ(with([](SwapState& s) { s.bossDead = true; }), Code::BossDead);
    EXPECT_EQ(with([](SwapState& s) { s.targetDamaged = true; }), Code::Damaged);
    EXPECT_EQ(with([](SwapState& s) { s.flying = true; }), Code::Mounted);
}

TEST(SavedBuildsTest, ADamagedTargetIsRefusedBeforeTheCharacterChecks)
{
    SwapState state = GoodSwap();
    state.targetDamaged = true;
    state.inCombat = true;
    EXPECT_EQ(CheckSwap(state), Code::Damaged);
    state.targetActive = true;
    EXPECT_EQ(CheckSwap(state), Code::AlreadyOn);
}

TEST(SavedBuildsTest, FlyingIsCheckedAfterCombatAndBeforeTheInstance)
{
    SwapState state = GoodSwap();
    state.flying = true;
    state.bossDead = true;
    EXPECT_EQ(CheckSwap(state), Code::Mounted);
    state.inCombat = true;
    EXPECT_EQ(CheckSwap(state), Code::InCombat);
}

TEST(SavedBuildsTest, SwapChecksRunInOrder)
{
    SwapState state = GoodSwap();
    state.inCombat = true;
    state.bossDead = true;
    state.alive = false;
    EXPECT_EQ(CheckSwap(state), Code::Dead);
    state.alive = true;
    EXPECT_EQ(CheckSwap(state), Code::InCombat);
    state.inCombat = false;
    EXPECT_EQ(CheckSwap(state), Code::BossDead);
    state.enabled = false;
    EXPECT_EQ(CheckSwap(state), Code::Disabled);
}

TEST(SavedBuildsTest, CodesArePinned)
{
    EXPECT_EQ(uint32(Code::Ok), 0u);
    EXPECT_EQ(uint32(Code::InCombat), 1u);
    EXPECT_EQ(uint32(Code::BossDead), 2u);
    EXPECT_EQ(uint32(Code::Battleground), 3u);
    EXPECT_EQ(uint32(Code::Dead), 4u);
    EXPECT_EQ(uint32(Code::Limit), 5u);
    EXPECT_EQ(uint32(Code::Unknown), 6u);
    EXPECT_EQ(uint32(Code::BadName), 7u);
    EXPECT_EQ(uint32(Code::DuplicateName), 8u);
    EXPECT_EQ(uint32(Code::AlreadyOn), 9u);
    EXPECT_EQ(uint32(Code::DeleteActive), 10u);
    EXPECT_EQ(uint32(Code::CastFailed), 11u);
    EXPECT_EQ(uint32(Code::NoGearSet), 12u);
    EXPECT_EQ(uint32(Code::Interrupted), 13u);
    EXPECT_EQ(uint32(Code::Disabled), 14u);
    EXPECT_EQ(uint32(Code::DeleteLast), 15u);
    EXPECT_EQ(uint32(Code::Mounted), 16u);
    EXPECT_EQ(uint32(Code::Damaged), 17u);
    EXPECT_EQ(uint32(Code::Busy), 20u);
    EXPECT_EQ(uint32(Code::Malformed), 21u);
    EXPECT_EQ(uint32(ResetReason::TalentChanged), 1u);
    EXPECT_EQ(uint32(ResetReason::AbilityGone), 2u);
    EXPECT_EQ(uint32(ResetReason::OverBudget), 3u);
    EXPECT_EQ(uint32(ResetReason::LevelTooLow), 4u);
}

// ---- blobs ----

TEST(SavedBuildsTest, TalentsRoundTrip)
{
    std::vector<TalentRank> const talents = { { 1843, 1 }, { 23, 5 }, { 74, 3 } };
    std::string const text = SerializeTalents(talents);
    EXPECT_EQ(text, "1843:1,23:5,74:3");
    EXPECT_EQ(ParseTalents(text), talents);
    EXPECT_EQ(SerializeTalents({}), "");
    ASSERT_TRUE(ParseTalents(""));
    EXPECT_TRUE(ParseTalents("")->empty());
}

TEST(SavedBuildsTest, TalentsRefuseBadEntries)
{
    for (char const* bad : { "1843", "1843:0", "1843:6", "0:1", "a:1", "1:1,", ",1:1", "1:1:1", "1:-1", "1: 1" })
        EXPECT_FALSE(ParseTalents(bad)) << bad;
}

TEST(SavedBuildsTest, PurchasesRoundTripInLearnOrder)
{
    std::vector<uint32> const purchases = { 200863, 133, 59672 };
    EXPECT_EQ(SerializePurchases(purchases), "200863,133,59672");
    EXPECT_EQ(ParsePurchases("200863,133,59672"), purchases);
    EXPECT_FALSE(ParsePurchases("1,,2"));
    EXPECT_FALSE(ParsePurchases("0"));
    EXPECT_FALSE(ParsePurchases("x"));
    EXPECT_TRUE(ParsePurchases("")->empty());
}

TEST(SavedBuildsTest, ActionsRoundTripAndKeepTheirLimits)
{
    std::vector<ActionEntry> const actions = { { 0, 133, 0 }, { 11, 6948, 128 }, { 143, 0x00FFFFFF, 64 } };
    std::string const text = SerializeActions(actions);
    EXPECT_EQ(text, "0:133:0,11:6948:128,143:16777215:64");
    EXPECT_EQ(ParseActions(text), actions);
    EXPECT_FALSE(ParseActions("144:1:0"));          // button 144 is past MAX_ACTION_BUTTONS
    EXPECT_FALSE(ParseActions("1:16777216:0"));     // 25 bits
    EXPECT_FALSE(ParseActions("1:1:256"));
    EXPECT_FALSE(ParseActions("1:1"));
    EXPECT_TRUE(ParseActions("")->empty());
}

TEST(SavedBuildsTest, GlyphsAreAlwaysSix)
{
    Glyphs const glyphs = { 251, 0, 712, 0, 0, 0 };
    EXPECT_EQ(SerializeGlyphs(glyphs), "251,0,712,0,0,0");
    EXPECT_EQ(ParseGlyphs("251,0,712,0,0,0"), glyphs);
    EXPECT_EQ(ParseGlyphs(""), Glyphs{});
    EXPECT_FALSE(ParseGlyphs("1,2,3"));
    EXPECT_FALSE(ParseGlyphs("1,2,3,4,5,6,7"));
    EXPECT_FALSE(ParseGlyphs("1,2,3,4,5,70000"));    // uint16 in character_glyphs
}

// ---- the BL message ----

TEST(SavedBuildsTest, ColumnsParseWholeOrNotAtAll)
{
    BuildData data;
    ASSERT_TRUE(ParseColumns({ "23:5,74:3", "100,200", "0:133:0,5:6603:0", "1,0,0,0,0,0" }, data));
    EXPECT_EQ(data.talents, (std::vector<TalentRank>{ { 23, 5 }, { 74, 3 } }));
    EXPECT_EQ(data.purchases, (std::vector<uint32>{ 100, 200 }));
    EXPECT_EQ(data.actions.size(), 2u);
    EXPECT_EQ(data.glyphs[0], 1u);

    BuildData empty;
    EXPECT_TRUE(ParseColumns({}, empty));
    EXPECT_TRUE(empty.talents.empty());

    // One bad column (a truncated talent entry, a glyph list of five) refuses the row and leaves `data` as it was.
    BuildData kept = data;
    EXPECT_FALSE(ParseColumns({ "23:", "100", "", "" }, kept));
    EXPECT_FALSE(ParseColumns({ "23:5", "100", "", "1,0,0,0,0" }, kept));
    EXPECT_EQ(kept.talents, data.talents);
    EXPECT_EQ(kept.purchases, data.purchases);
}

TEST(SavedBuildsTest, SkippedButtonsGoBackOnlyOnEmptySlots)
{
    std::vector<ActionEntry> live = { { 0, 133, 0 }, { 7, 6603, 0 } };
    std::vector<ActionEntry> const skipped = { { 3, 12294, 0 }, { 7, 12294, 0 } };
    MergeSkippedActions(live, skipped);
    EXPECT_EQ(live, (std::vector<ActionEntry>{ { 0, 133, 0 }, { 3, 12294, 0 }, { 7, 6603, 0 } }));

    std::vector<ActionEntry> none = live;
    MergeSkippedActions(none, {});
    EXPECT_EQ(none, live);
}

TEST(SavedBuildsTest, BuildListIsOnePartInSavedOrder)
{
    std::vector<Build> const builds = { MakeBuild(1, "Build 1", true), MakeBuild(4, "PvP", false, 2, "Arena Set") };
    std::vector<std::string> const bodies = BuildListBodies(builds, 240);
    ASSERT_EQ(bodies.size(), 1u);
    EXPECT_EQ(bodies[0], "BL;1/1;1;1:0:Build 1,4:1:PvP");
    EXPECT_EQ(BuildListBodies({}, 240), std::vector<std::string>{ "BL;1/1;0;" });
}

TEST(SavedBuildsTest, FiveLongNamesFitOneMessage)
{
    std::vector<Build> builds;
    for (uint8 id = 1; id <= 5; ++id)
        builds.push_back(MakeBuild(id, std::string(23, 'a') + char('0' + id), id == 3, id, "set"));

    std::vector<std::string> const bodies = BuildListBodies(builds, 240);
    ASSERT_EQ(bodies.size(), 1u);
    EXPECT_LE(bodies[0].size(), 240u);
    EXPECT_EQ(bodies[0].substr(0, 9), "BL;1/1;3;");
}

TEST(SavedBuildsTest, BuildListSplitsIntoPartsUnderTheCap)
{
    std::vector<Build> builds;
    for (uint8 id = 1; id <= 5; ++id)
        builds.push_back(MakeBuild(id, std::string(24, char('a' + id)), id == 1, id));

    std::vector<std::string> const bodies = BuildListBodies(builds, 80);
    ASSERT_GT(bodies.size(), 1u);
    std::string joined;
    for (std::size_t i = 0; i < bodies.size(); ++i)
    {
        EXPECT_LE(bodies[i].size(), 80u);
        std::string const head = "BL;" + std::to_string(i + 1) + '/' + std::to_string(bodies.size()) + ";1;";
        ASSERT_EQ(bodies[i].substr(0, head.size()), head);
        joined += (joined.empty() ? "" : ",") + bodies[i].substr(head.size());
    }

    EXPECT_EQ(std::count(joined.begin(), joined.end(), ','), 4);
}

// ---- glyphs (161A, H5 ruling 166A) ----

TEST(SavedBuildsTest, GlyphSocketsOpenByLevel)
{
    EXPECT_EQ(GlyphSocketLevel(0), 15);
    EXPECT_EQ(GlyphSocketLevel(1), 15);
    EXPECT_EQ(GlyphSocketLevel(2), 50);
    EXPECT_EQ(GlyphSocketLevel(3), 30);
    EXPECT_EQ(GlyphSocketLevel(4), 70);
    EXPECT_EQ(GlyphSocketLevel(5), 80);
}

TEST(SavedBuildsTest, AGlyphThatDoesNotFitIsLeftOutAndTheRestLoad)
{
    Glyphs const glyphs = { 10, 20, 30, 40, 50, 60 };
    auto const fitsAll = [](std::size_t, uint32) { return true; };

    GlyphFit const at80 = FitGlyphs(glyphs, 80, fitsAll);
    EXPECT_EQ(at80.load, glyphs);
    EXPECT_TRUE(at80.dropped.empty());

    // level 40: slots 0, 1 (15) and 3 (30) open
    GlyphFit const at40 = FitGlyphs(glyphs, 40, fitsAll);
    EXPECT_EQ(at40.load, (Glyphs{ 10, 20, 0, 40, 0, 0 }));
    EXPECT_EQ(at40.dropped, (std::vector<uint32>{ 30, 50, 60 }));

    // a type mismatch or a glyph that no longer exists drops that one only
    GlyphFit const typed = FitGlyphs(glyphs, 80, [](std::size_t slot, uint32) { return slot != 1; });
    EXPECT_EQ(typed.load, (Glyphs{ 10, 0, 30, 40, 50, 60 }));
    EXPECT_EQ(typed.dropped, std::vector<uint32>{ 20 });
}

TEST(SavedBuildsTest, AGlyphTwiceLoadsOnce)
{
    Glyphs const glyphs = { 10, 10, 0, 0, 0, 0 };
    GlyphFit const fit = FitGlyphs(glyphs, 80, [](std::size_t, uint32) { return true; });
    EXPECT_EQ(fit.load, (Glyphs{ 10, 0, 0, 0, 0, 0 }));
    EXPECT_EQ(fit.dropped, std::vector<uint32>{ 10 });
    EXPECT_TRUE(FitGlyphs(Glyphs{}, 1, [](std::size_t, uint32) { return false; }).dropped.empty());
}

// ---- the fixpoint loop and 156 ----

// A tiny model of the load: a talent needs `points` in its tree first (the row gate) or a purchase (a Mage talent
// depending on a talent ability); a purchase needs tree points (a talent ability's 2N) or nothing.
struct Model
{
    std::map<uint32, uint32> talentNeedsTree;       // talent -> tree points needed
    std::map<uint32, uint32> talentNeedsPurchase;   // talent -> purchase spell
    std::map<uint32, uint32> purchaseNeedsTree;     // purchase -> tree points needed
    std::set<uint32> refusedPurchases;
    uint32 talentPointBudget = 71;

    uint32 tree = 0;
    std::set<uint32> bought;
    std::vector<std::string> log;

    bool Learn(TalentRank const& talent)
    {
        auto need = talentNeedsTree.find(talent.talent);
        if (need != talentNeedsTree.end() && tree < need->second)
            return false;

        auto purchase = talentNeedsPurchase.find(talent.talent);
        if (purchase != talentNeedsPurchase.end() && !bought.count(purchase->second))
            return false;

        if (tree + talent.rank > talentPointBudget)
            return false;

        tree += talent.rank;
        log.push_back("T" + std::to_string(talent.talent));
        return true;
    }

    bool Buy(uint32 spell)
    {
        if (refusedPurchases.count(spell))
            return false;

        auto need = purchaseNeedsTree.find(spell);
        if (need != purchaseNeedsTree.end() && tree < need->second)
            return false;

        bought.insert(spell);
        log.push_back("P" + std::to_string(spell));
        return true;
    }
};

Leftovers RunLoad(Model& model, std::vector<TalentRank> talents, std::vector<uint32> purchases)
{
    return LoadFixpoint(std::move(talents), std::move(purchases),
        [&](TalentRank const& t) { return model.Learn(t); }, [&](uint32 s) { return model.Buy(s); });
}

TEST(SavedBuildsTest, FixpointLoadsAValidBuildWhole)
{
    Model model;
    model.talentNeedsTree = { { 2, 5 } };
    Leftovers const left = RunLoad(model, { { 1, 5 }, { 2, 3 } }, { 133 });
    EXPECT_TRUE(left.empty());
    EXPECT_EQ(model.log, (std::vector<std::string>{ "T1", "T2", "P133" }));
}

TEST(SavedBuildsTest, FixpointLearnsATalentAbilityThenTheTalentThatDependsOnIt)
{
    // The ability needs 8 tree points, the talent (Ice Barrier style) needs the ability: two passes.
    Model model;
    model.purchaseNeedsTree = { { 700, 8 } };
    model.talentNeedsPurchase = { { 2214, 700 } };
    Leftovers const left = RunLoad(model, { { 1, 5 }, { 2214, 1 }, { 3, 3 } }, { 700 });
    EXPECT_TRUE(left.empty());
    EXPECT_EQ(model.log, (std::vector<std::string>{ "T1", "T3", "P700", "T2214" }));
}

TEST(SavedBuildsTest, FixpointHandsBackWhatCannotLoad)
{
    Model model;
    model.refusedPurchases = { 999 };              // gone from the table
    model.talentNeedsPurchase = { { 50, 999 } };  // and a talent that needed it
    model.talentNeedsTree = { { 60, 40 } };       // a row the build never reaches
    Leftovers const left = RunLoad(model, { { 1, 5 }, { 50, 1 }, { 60, 1 } }, { 133, 999 });
    EXPECT_FALSE(left.empty());
    EXPECT_EQ(left.talents, (std::vector<TalentRank>{ { 50, 1 }, { 60, 1 } }));
    EXPECT_EQ(left.purchases, std::vector<uint32>{ 999 });
    EXPECT_TRUE(model.bought.count(133));
}

TEST(SavedBuildsTest, FixpointStopsOverBudget)
{
    Model model;
    model.talentPointBudget = 10;
    Leftovers const left = RunLoad(model, { { 1, 5 }, { 2, 5 }, { 3, 1 } }, {});
    EXPECT_EQ(left.talents, (std::vector<TalentRank>{ { 3, 1 } }));
    EXPECT_EQ(TalentRankTotal(std::vector<TalentRank>{ { 1, 5 }, { 2, 5 }, { 3, 1 } }), 11u);
}

TEST(SavedBuildsTest, AnEmptyBuildLoadsAtOnce)
{
    Model model;
    EXPECT_TRUE(RunLoad(model, {}, {}).empty());
    EXPECT_TRUE(model.log.empty());
}

TEST(SavedBuildsTest, ResetReasonPrefersLevelThenTalentThenAbility)
{
    EXPECT_EQ(PickResetReason(true, true, true), ResetReason::LevelTooLow);
    EXPECT_EQ(PickResetReason(false, true, true), ResetReason::TalentChanged);
    EXPECT_EQ(PickResetReason(false, false, true), ResetReason::AbilityGone);
    EXPECT_EQ(PickResetReason(false, false, false), ResetReason::OverBudget);
}
}
