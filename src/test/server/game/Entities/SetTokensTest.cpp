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

// Custom: set tokens - pins the pure rules (SetTokens.h): the price check, the CSETT messages both ways, the rate
// limit, the order of the checks and what a full bag means. The rules take plain values, so no Player is needed.

#include "SetTokens.h"
#include "gtest/gtest.h"
#include <chrono>
#include <string>
#include <vector>

namespace
{
using namespace SetTokens;
using namespace std::chrono_literals;

ItemExtendedCostEntry MakeCost(uint32 item, uint32 count)
{
    ItemExtendedCostEntry cost{};
    cost.reqitem[0] = item;
    cost.reqitemcount[0] = count;
    return cost;
}

PickState MakeGoodState()
{
    PickState state;
    state.Alive = true;
    state.Place = TokenPlace::Backpack;
    state.TokenEntry = 70500;
    state.TokenCount = 1;
    state.PickedEntry = 70500;
    state.HasChoice = true;
    return state;
}

// Records the steps of RunTrade.
struct FakeTrade
{
    bool HasSpace = true;
    std::vector<std::string> Log;

    void SpendToken() { Log.push_back("spend"); }
    void BeginPurchase() { Log.push_back("begin"); }
    bool StorePiece() { Log.push_back("store"); return HasSpace; }
    void MarkRefundable() { Log.push_back("refundable"); }
    void MailPiece() { Log.push_back("mail"); }
    void EndPurchase() { Log.push_back("end"); }
    void Save() { Log.push_back("save"); }
};

// ---- table rows ----

TEST(SetTokensTest, PriceMustBeExactlyOneOfTheToken)
{
    EXPECT_TRUE(IsPriceOfOneToken(MakeCost(70500, 1), 70500));
    EXPECT_FALSE(IsPriceOfOneToken(MakeCost(70500, 2), 70500));
    EXPECT_FALSE(IsPriceOfOneToken(MakeCost(70501, 1), 70500));
    EXPECT_FALSE(IsPriceOfOneToken(ItemExtendedCostEntry{}, 70500));

    // The token may sit in any column, but only once and alone
    ItemExtendedCostEntry cost{};
    cost.reqitem[4] = 70500;
    cost.reqitemcount[4] = 1;
    EXPECT_TRUE(IsPriceOfOneToken(cost, 70500));
    cost.reqitem[0] = 70500;
    cost.reqitemcount[0] = 1;
    EXPECT_FALSE(IsPriceOfOneToken(cost, 70500));
    cost.reqitem[0] = 40752;
    EXPECT_FALSE(IsPriceOfOneToken(cost, 70500));
}

TEST(SetTokensTest, PriceWithHonorArenaOrRatingIsRefused)
{
    ItemExtendedCostEntry cost = MakeCost(70500, 1);
    cost.reqhonorpoints = 1;
    EXPECT_FALSE(IsPriceOfOneToken(cost, 70500));

    cost = MakeCost(70500, 1);
    cost.reqarenapoints = 1;
    EXPECT_FALSE(IsPriceOfOneToken(cost, 70500));

    cost = MakeCost(70500, 1);
    cost.reqpersonalarenarating = 1500;
    EXPECT_FALSE(IsPriceOfOneToken(cost, 70500));
}

TEST(SetTokensTest, ChoiceIsFoundBySet)
{
    std::vector<Choice> const choices = { { 181, 16686, 3000 }, { 182, 16693, 3001 } };
    ASSERT_NE(FindChoice(choices, 182), nullptr);
    EXPECT_EQ(FindChoice(choices, 182)->Item, 16693u);
    EXPECT_EQ(FindChoice(choices, 183), nullptr);
    EXPECT_EQ(FindChoice({}, 181), nullptr);
}

// ---- messages ----

TEST(SetTokensTest, WireConstantsFitTheClient)
{
    EXPECT_EQ(MessagePrefix, "CSETT\t");
    EXPECT_EQ(MAX_BODY_LENGTH, 240u);
    EXPECT_LE(MessagePrefix.size() + MAX_BODY_LENGTH, 255u);
}

TEST(SetTokensTest, PickIsParsed)
{
    Optional<Pick> const pick = ParsePick("P;70500;181");
    ASSERT_TRUE(pick);
    EXPECT_EQ(pick->Token, 70500u);
    EXPECT_EQ(pick->SetId, 181u);
}

TEST(SetTokensTest, MalformedPicksAreRefused)
{
    // The two adjacent literals are one string: the style check refuses a doubled semicolon
    for (char const* body : { "", "P", "P;", "P;" ";", "P;70500", "P;70500;", "P;" ";181", "P;70500;181;",
        "P;70500;181;1", "P;a;181", "P;70500;1x", "P;-1;181", "P; 70500;181", "P;70500;4294967296", "O;70500;181",
        "p;70500;181", "R;0" })
        EXPECT_FALSE(ParsePick(body)) << body;
}

TEST(SetTokensTest, ResultsKeepTheirNumbers)
{
    EXPECT_EQ(BuildResultBody(Result::Done), "R;0");
    EXPECT_EQ(BuildResultBody(Result::TokenGone), "R;1");
    EXPECT_EQ(BuildResultBody(Result::InCombat), "R;2");
    EXPECT_EQ(BuildResultBody(Result::Dead), "R;3");
    EXPECT_EQ(BuildResultBody(Result::BagsFull), "R;4");
    EXPECT_EQ(BuildResultBody(Result::SetUnavailable), "R;5");
    EXPECT_EQ(BuildResultBody(Result::Busy), "R;6");
    EXPECT_EQ(BuildResultBody(Result::CarryLimit), "R;7");
    EXPECT_EQ(BuildResultBody(Result::Failed), "R;8");
}

TEST(SetTokensTest, OpenFitsTenSetsInOneMessage)
{
    std::vector<Choice> choices;
    for (uint32 i = 0; i < 10; ++i)
        choices.push_back({ 1004 + i, 71815 + i, 3000 });

    std::vector<std::string> const bodies = BuildOpenBodies(70500, choices);
    ASSERT_EQ(bodies.size(), 1u);
    EXPECT_EQ(bodies[0], "O;70500;1/1;1004:71815,1005:71816,1006:71817,1007:71818,1008:71819,1009:71820,"
        "1010:71821,1011:71822,1012:71823,1013:71824");
}

TEST(SetTokensTest, OpenWithoutChoicesSendsNothing)
{
    EXPECT_TRUE(BuildOpenBodies(70500, {}).empty());
}

TEST(SetTokensTest, OpenSplitsAndKeepsTheOrder)
{
    for (uint32 count : { 17u, 18u, 40u, 200u })
    {
        std::vector<Choice> choices;
        std::string expected;
        for (uint32 i = 0; i < count; ++i)
        {
            choices.push_back({ 4000000000u + i, 4100000000u - i, 3000 });
            expected += (i ? "," : "") + std::to_string(4000000000u + i) + ':' + std::to_string(4100000000u - i);
        }

        std::vector<std::string> const bodies = BuildOpenBodies(4294967295u, choices);
        EXPECT_GT(bodies.size(), 1u);

        std::string joined;
        for (std::size_t i = 0; i < bodies.size(); ++i)
        {
            EXPECT_LE(bodies[i].size(), MAX_BODY_LENGTH);
            std::string const header = "O;4294967295;" + std::to_string(i + 1) + '/' + std::to_string(bodies.size()) +
                ';';
            ASSERT_EQ(bodies[i].substr(0, header.size()), header);
            joined += (i ? "," : "") + bodies[i].substr(header.size());
        }
        EXPECT_EQ(joined, expected);
    }
}

// ---- rate limit ----

TEST(SetTokensTest, RequestsAreLimitedTo200Milliseconds)
{
    std::chrono::steady_clock::time_point last;
    std::chrono::steady_clock::time_point const start{ 1h };
    EXPECT_TRUE(AcceptRequest(last, start));
    EXPECT_FALSE(AcceptRequest(last, start));
    EXPECT_FALSE(AcceptRequest(last, start + 199ms));
    // The refused requests did not restart the wait
    EXPECT_TRUE(AcceptRequest(last, start + 200ms));
    EXPECT_FALSE(AcceptRequest(last, start + 399ms));
}

// ---- checks ----

TEST(SetTokensTest, GoodPickIsDone)
{
    EXPECT_EQ(CheckPick(MakeGoodState()), Result::Done);
}

TEST(SetTokensTest, FirstReasonWins)
{
    PickState state;
    state.PickedEntry = 70500;
    state.InCombat = true;
    state.Busy = true;
    state.Store = EQUIP_ERR_INVENTORY_FULL;

    EXPECT_EQ(CheckPick(state), Result::Dead);
    state.Alive = true;
    EXPECT_EQ(CheckPick(state), Result::InCombat);
    state.InCombat = false;
    EXPECT_EQ(CheckPick(state), Result::Busy);
    state.Busy = false;
    EXPECT_EQ(CheckPick(state), Result::TokenGone);
    state.Place = TokenPlace::Bag;
    EXPECT_EQ(CheckPick(state), Result::Failed);
    state.TokenEntry = 70500;
    state.TokenCount = 1;
    EXPECT_EQ(CheckPick(state), Result::SetUnavailable);
    state.HasChoice = true;
    EXPECT_EQ(CheckPick(state), Result::BagsFull);
    state.Store = EQUIP_ERR_OK;
    EXPECT_EQ(CheckPick(state), Result::Done);
}

TEST(SetTokensTest, FullBagsUseTheTokensOwnSlotWhenItFits)
{
    for (InventoryResult full : { EQUIP_ERR_BAG_FULL, EQUIP_ERR_INVENTORY_FULL, EQUIP_ERR_BAG_FULL3,
        EQUIP_ERR_BAG_FULL4, EQUIP_ERR_BAG_FULL6 })
    {
        EXPECT_EQ(CheckStore(full, false), Result::BagsFull) << full;
        EXPECT_EQ(CheckStore(full, true), Result::Done) << full;
    }
}

TEST(SetTokensTest, FreedSlotDoesNotLiftOtherRefusals)
{
    for (bool fits : { false, true })
    {
        EXPECT_EQ(CheckStore(EQUIP_ERR_CANT_CARRY_MORE_OF_THIS, fits), Result::CarryLimit);
        EXPECT_EQ(CheckStore(EQUIP_ERR_ITEM_MAX_LIMIT_CATEGORY_COUNT_EXCEEDED, fits), Result::CarryLimit);
        EXPECT_EQ(CheckStore(EQUIP_ERR_ITEM_NOT_FOUND, fits), Result::Failed);
        EXPECT_EQ(CheckStore(EQUIP_ERR_ALREADY_LOOTED, fits), Result::Failed);
    }
}

TEST(SetTokensTest, OnlyTheBackpackAndEquippedBagsCountAsCarried)
{
    EXPECT_EQ(PlaceOf(INVENTORY_SLOT_BAG_0, INVENTORY_SLOT_ITEM_START), TokenPlace::Backpack);
    EXPECT_EQ(PlaceOf(INVENTORY_SLOT_BAG_0, INVENTORY_SLOT_ITEM_END - 1), TokenPlace::Backpack);
    EXPECT_EQ(PlaceOf(INVENTORY_SLOT_BAG_START, 0), TokenPlace::Bag);
    EXPECT_EQ(PlaceOf(INVENTORY_SLOT_BAG_END - 1, 35), TokenPlace::Bag);

    // Worn, bank, buyback, keyring, a bank bag, and an item in no slot at all
    for (uint8 slot : { uint8(EQUIPMENT_SLOT_HEAD), uint8(INVENTORY_SLOT_BAG_START), uint8(BANK_SLOT_ITEM_START),
        uint8(BANK_SLOT_ITEM_END - 1), uint8(BUYBACK_SLOT_START), uint8(KEYRING_SLOT_START), uint8(NULL_SLOT) })
        EXPECT_EQ(PlaceOf(INVENTORY_SLOT_BAG_0, slot), TokenPlace::NotCarried) << uint32(slot);

    EXPECT_EQ(PlaceOf(BANK_SLOT_BAG_START, 0), TokenPlace::NotCarried);
    EXPECT_EQ(PlaceOf(BANK_SLOT_BAG_END - 1, 0), TokenPlace::NotCarried);
}

TEST(SetTokensTest, FreedSlotNeedsTheLastTokenAndABagThatTakesThePiece)
{
    EXPECT_TRUE(FreedSlotFits(TokenPlace::Backpack, 1, false));
    EXPECT_TRUE(FreedSlotFits(TokenPlace::Bag, 1, true));
    EXPECT_FALSE(FreedSlotFits(TokenPlace::Bag, 1, false));
    EXPECT_FALSE(FreedSlotFits(TokenPlace::NotCarried, 1, true));
    // A stack keeps its slot
    EXPECT_FALSE(FreedSlotFits(TokenPlace::Backpack, 2, true));
    EXPECT_FALSE(FreedSlotFits(TokenPlace::Bag, 2, true));
}

TEST(SetTokensTest, FullBagsAreJudgedByTheTokensSlot)
{
    PickState state = MakeGoodState();
    state.Store = EQUIP_ERR_INVENTORY_FULL;
    EXPECT_EQ(CheckPick(state), Result::Done);
    state.TokenCount = 2;
    EXPECT_EQ(CheckPick(state), Result::BagsFull);
    state.TokenCount = 1;
    state.Place = TokenPlace::Bag;
    EXPECT_EQ(CheckPick(state), Result::BagsFull);
    state.BagTakesPiece = true;
    EXPECT_EQ(CheckPick(state), Result::Done);
}

TEST(SetTokensTest, PickForAnotherTokenKeepsTheRememberedOne)
{
    PickState state = MakeGoodState();
    state.PickedEntry = 70501;
    EXPECT_EQ(CheckPick(state), Result::Failed);
    EXPECT_FALSE(ForgetsToken(CheckPick(state)));

    // The next pick names the remembered token and goes through
    state.PickedEntry = 70500;
    EXPECT_EQ(CheckPick(state), Result::Done);
}

TEST(SetTokensTest, SpentOrGoneTokenIsForgottenAndNothingElse)
{
    for (Result result : { Result::Done, Result::TokenGone })
        EXPECT_TRUE(ForgetsToken(result)) << uint32(result);

    for (Result result : { Result::InCombat, Result::Dead, Result::BagsFull, Result::SetUnavailable, Result::Busy,
        Result::CarryLimit, Result::Failed })
        EXPECT_FALSE(ForgetsToken(result)) << uint32(result);

    // A second pick after a success finds no remembered token
    PickState state = MakeGoodState();
    state.Place = TokenPlace::NotCarried;
    state.TokenEntry = 0;
    state.TokenCount = 0;
    EXPECT_EQ(CheckPick(state), Result::TokenGone);
}

// ---- the trade ----

TEST(SetTokensTest, TradeMarksTheRefundInsideThePurchaseAndSavesLast)
{
    FakeTrade trade;
    RunTrade(trade);
    EXPECT_EQ(trade.Log, (std::vector<std::string>{ "spend", "begin", "store", "refundable", "end", "save" }));
}

TEST(SetTokensTest, PieceWithoutSpaceIsMailed)
{
    FakeTrade trade;
    trade.HasSpace = false;
    RunTrade(trade);
    EXPECT_EQ(trade.Log, (std::vector<std::string>{ "spend", "begin", "store", "mail", "end", "save" }));
}
}
