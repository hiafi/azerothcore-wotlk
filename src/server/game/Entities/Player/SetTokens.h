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

#ifndef _SET_TOKENS_H
#define _SET_TOKENS_H

#include "DBCStructure.h"
#include "Item.h"
#include "Optional.h"
#include "Player.h"
#include "StringConvert.h"
#include "StringFormat.h"
#include <algorithm>
#include <chrono>
#include <string>
#include <string_view>
#include <vector>

/**
 * Custom: the rules of the set tokens (custom_set_tokens.cpp). They take plain values, so they can be unit tested.
 *
 * Addon messages under the "CSETT" prefix, both ways a LANG_ADDON whisper from the player to the player. The client
 * half is SetTokenFrame.lua (client/ui-overrides); change both together.
 *
 *   S->C  O;<token>;<part>/<parts>;<set>:<item>,...   open the window: every choice, in window order
 *   C->S  P;<token>;<set>                             trade the token last used for this set's piece
 *   S->C  R;<code>                                    the answer to P (Result); a rate limited P gets none
 *   S->C  C                                           close the window (reserved: the server never needs it today)
 */
namespace SetTokens
{
    inline std::string const MessagePrefix = "CSETT\t";

    // The 3.3.5 client caps an addon message near 255 bytes, prefix included.
    inline constexpr std::size_t MAX_BODY_LENGTH = 240;

    inline constexpr std::chrono::milliseconds MIN_REQUEST_INTERVAL{ 200 };

    // Sent to the client by number.
    enum class Result : uint8
    {
        Done           = 0,
        TokenGone      = 1,
        InCombat       = 2,
        Dead           = 3,
        BagsFull       = 4,
        SetUnavailable = 5,
        Busy           = 6,
        CarryLimit     = 7,
        Failed         = 8
    };

    // One row of `set_token_choice`.
    struct Choice
    {
        uint32 SetId = 0;
        uint32 Item = 0;
        uint32 Cost = 0; // ItemExtendedCost id: what a refund of the item returns
    };

    struct Pick
    {
        uint32 Token = 0;
        uint32 SetId = 0;
    };

    // Where the remembered token is now.
    enum class TokenPlace : uint8
    {
        NotCarried, // gone, in the bank, or nothing is remembered
        Backpack,
        Bag         // one of the four equipped bags
    };

    // What the server knows when a pick arrives.
    struct PickState
    {
        bool Alive = false;
        bool InCombat = false;
        bool Busy = false;            // trading, teleporting or looting the token
        TokenPlace Place = TokenPlace::NotCarried;
        uint32 TokenEntry = 0;        // of the remembered token
        uint32 TokenCount = 0;
        uint32 PickedEntry = 0;       // the token the message names
        bool HasChoice = false;
        InventoryResult Store = EQUIP_ERR_OK; // storing the piece while the token still takes its slot
        bool BagTakesPiece = false;   // the token's bag may hold the piece; only read for TokenPlace::Bag
    };

    inline bool IsPriceOfOneToken(ItemExtendedCostEntry const& cost, uint32 token)
    {
        if (cost.reqhonorpoints || cost.reqarenapoints || cost.reqpersonalarenarating)
            return false;

        uint32 tokens = 0;
        for (uint8 i = 0; i < MAX_ITEM_EXTENDED_COST_REQUIREMENTS; ++i)
        {
            if (!cost.reqitem[i] || !cost.reqitemcount[i])
                continue;

            if (cost.reqitem[i] != token)
                return false;

            tokens += cost.reqitemcount[i];
        }

        return tokens == 1;
    }

    inline Choice const* FindChoice(std::vector<Choice> const& choices, uint32 setId)
    {
        auto itr = std::find_if(choices.begin(), choices.end(), [setId](Choice const& choice)
        {
            return choice.SetId == setId;
        });
        return itr != choices.end() ? &*itr : nullptr;
    }

    // "P;<token>;<set>", nothing else.
    inline Optional<Pick> ParsePick(std::string_view body)
    {
        if (!body.starts_with("P;"))
            return std::nullopt;

        body.remove_prefix(2);
        std::size_t const separator = body.find(';');
        if (separator == std::string_view::npos)
            return std::nullopt;

        Optional<uint32> const token = Acore::StringTo<uint32>(body.substr(0, separator));
        Optional<uint32> const setId = Acore::StringTo<uint32>(body.substr(separator + 1));
        if (!token || !setId)
            return std::nullopt;

        return Pick{ *token, *setId };
    }

    inline std::string BuildResultBody(Result result)
    {
        return Acore::StringFormat("R;{}", uint32(result));
    }

    // The O messages for a token, each at most MAX_BODY_LENGTH bytes. None without choices.
    inline std::vector<std::string> BuildOpenBodies(uint32 token, std::vector<Choice> const& choices)
    {
        // Room for "99/99" is always kept: far more parts than any token needs.
        std::string const start = Acore::StringFormat("O;{};", token);
        std::size_t const room = MAX_BODY_LENGTH - start.size() - std::string_view("99/99;").size();

        std::vector<std::string> parts;
        for (Choice const& choice : choices)
        {
            std::string const entry = Acore::StringFormat("{}:{}", choice.SetId, choice.Item);
            if (parts.empty() || parts.back().size() + 1 + entry.size() > room)
                parts.push_back(entry);
            else
                parts.back() += ',' + entry;
        }

        std::vector<std::string> bodies;
        bodies.reserve(parts.size());
        for (std::size_t i = 0; i < parts.size(); ++i)
            bodies.push_back(Acore::StringFormat("{}{}/{};{}", start, i + 1, parts.size(), parts[i]));

        return bodies;
    }

    // False drops the request without an answer. A dropped request does not restart the wait.
    inline bool AcceptRequest(std::chrono::steady_clock::time_point& last, std::chrono::steady_clock::time_point now)
    {
        if (last.time_since_epoch().count() && now - last < MIN_REQUEST_INTERVAL)
            return false;

        last = now;
        return true;
    }

    inline TokenPlace PlaceOf(uint8 bag, uint8 slot)
    {
        if (bag == INVENTORY_SLOT_BAG_0)
            return slot >= INVENTORY_SLOT_ITEM_START && slot < INVENTORY_SLOT_ITEM_END ? TokenPlace::Backpack
                                                                                       : TokenPlace::NotCarried;

        return bag >= INVENTORY_SLOT_BAG_START && bag < INVENTORY_SLOT_BAG_END ? TokenPlace::Bag
                                                                               : TokenPlace::NotCarried;
    }

    // True when spending one token empties its slot and that slot would take the piece.
    inline bool FreedSlotFits(TokenPlace place, uint32 tokenCount, bool bagTakesPiece)
    {
        return tokenCount == 1 && (place == TokenPlace::Backpack || (place == TokenPlace::Bag && bagTakesPiece));
    }

    // Done when the piece can be stored once the token is spent.
    inline Result CheckStore(InventoryResult store, bool freedSlotFits)
    {
        switch (store)
        {
            case EQUIP_ERR_OK:
                return Result::Done;
            case EQUIP_ERR_BAG_FULL:
            case EQUIP_ERR_INVENTORY_FULL:
            case EQUIP_ERR_BAG_FULL3:
            case EQUIP_ERR_BAG_FULL4:
            case EQUIP_ERR_BAG_FULL6:
                return freedSlotFits ? Result::Done : Result::BagsFull;
            case EQUIP_ERR_CANT_CARRY_MORE_OF_THIS:
            case EQUIP_ERR_ITEM_MAX_LIMIT_CATEGORY_COUNT_EXCEEDED:
                return Result::CarryLimit;
            default:
                return Result::Failed;
        }
    }

    // The first reason that applies is the one the player reads.
    inline Result CheckPick(PickState const& state)
    {
        if (!state.Alive)
            return Result::Dead;

        if (state.InCombat)
            return Result::InCombat;

        if (state.Busy)
            return Result::Busy;

        if (state.Place == TokenPlace::NotCarried)
            return Result::TokenGone;

        // Another token was used since the client built this pick. Neither is spent.
        if (state.TokenEntry != state.PickedEntry)
            return Result::Failed;

        if (!state.HasChoice)
            return Result::SetUnavailable;

        return CheckStore(state.Store, FreedSlotFits(state.Place, state.TokenCount, state.BagTakesPiece));
    }

    // Whether the remembered token is forgotten after this answer: once spent or gone, no later pick may find it.
    inline bool ForgetsToken(Result result)
    {
        return result == Result::Done || result == Result::TokenGone;
    }

    // The trade, in the only safe order. The refund mark comes inside the purchase, which is what keeps mod-transmog
    // from collecting the look of a piece that can still be refunded, and the save covers both items.
    template <typename Steps>
    void RunTrade(Steps& steps)
    {
        steps.SpendToken();
        steps.BeginPurchase();
        if (steps.StorePiece())
            steps.MarkRefundable();
        else
            steps.MailPiece();

        steps.EndPurchase();
        steps.Save();
    }
}

#endif
