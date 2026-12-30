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

// Custom: Class Advancement UI H4, enchants with the Evoker pilot (.agents/plans/classless-ui/h4-census/
// H4-BUILD-SPEC.md; rulings 180B-197A, open decisions built as option A behind `H4 ruling 1xx`), and the taught spells
// of the classless enchants P1 (.agents/plans/classless-fusions/census-p1/SYSTEM-DESIGN.md). The definitions and the
// pure rules are MysticEnchants.{h,cpp}; this file is the Player side.
//
// - Classless realm only (182A) and its own switch (Custom.MysticEnchants.Enable): on the Classic realm nothing here
//   runs, the CMYS messages get no answer and the scroll cannot be used.
// - The library (180B) is per account; the characters database is per realm, so account_mystic_enchant needs no realm
//   column. Read at login into a per-account cache, erased at logout (one session per account).
// - The slots (181, 183A) are the build on's enchants column (H5's character_saved_build, written at every change
//   through custom_mystic_enchants.h). A slot beyond the level's count keeps its entry but is off. While an enchant is
//   on (an open slot, in the library) the player has its auras and knows its taught spells (RefreshEnchants): at
//   login, after a build load (the reserved step of custom_saved_builds.cpp), at a level up and at every slot change;
//   and on the next update after a respec, a spec swap or a forgotten taught spell (`.reset spells`).
// - At login the taught spells are learned before the character's spells and action buttons are read
//   (OnPlayerLoadFromDB), so the client's spellbook holds them and their buttons stay.
// - Players with a client only: bots, sims and drivers (headless) get no library, no slots and no auras, except the
//   GM test path `.mystic force` (H4 ruling 201A).
//
// The "CMYS" addon protocol (a whisper to self swallowed in OnPlayerCanUseChat, as CBLD; the replies are a LANG_ADDON
// whisper "CMYS\t<body>"; a body is at most 240 bytes). Slots are numbered 1-6:
//
//   C->S GET (or HELLO)             -> CFG, LIB*, SL
//   C->S SLOT;<slot>;<id>           -> MR;SLOT;<code>;<slot>, SL
//   C->S UNSLOT;<slot>              -> MR;UNSLOT;<code>;<slot>, SL
//   S->C CFG;<slots>;<nextUnlockLevel>          the open slot count, the level the next opens at (0: all 6 open)
//   S->C LIB;<part>/<parts>;<id>:<mask>,...     the library; mask = the usable clauses, bit 0 = clause 1
//   S->C SL;<id>,<id>,...                       always 6 entries, 0 = empty
// LIB and SL are sent again unprompted after a build load, a level up and a library change (scroll, GM learn); LIB
// after a slot change (a clause may need another enchant to be on), a respec, a spec swap, a focus change and a change
// of the worn items a clause can need (a polearm, a shield, an off-hand weapon, a cloth chest piece; breaking counts).
//
// MR codes (SavedBuilds::Code): 0 ok, 1 in combat, 2 a boss of this instance is dead, 3 battleground or arena in
// progress, 4 dead, 16 on a flight path or flying, 20 busy (a build load, a far teleport, or writes 200 ms apart),
// 21 malformed, 30 not in the library, 31 the slot opens at a higher level, 32 not a slot number, 33 the enchant is in
// another slot (H4 ruling 207A), 34 enchants are off (never sent: the realm or the switch gives no answer at all).
//
// The protocol, commands, login and logout run on the world thread (CMSG_MESSAGECHAT is PROCESS_THREADUNSAFE). A refresh
// from the player's events and a level up from a kill run in the map update: they may only look up the account's
// Libraries entry, which the login made, and must never insert or erase one.

#include "Chat.h"
#include "ChatCommand.h"
#include "Config.h"
#include "DatabaseEnv.h"
#include "EnchantFormGate.h"
#include "EnchantWornItems.h"
#include "GameTime.h"
#include "HeadlessSession.h"
#include "HunterMechanics.h"
#include "Item.h"
#include "Log.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "SavedBuilds.h"
#include "ScriptMgr.h"
#include "SpellScript.h"
#include "StringFormat.h"
#include "WorldPacket.h"
#include "WorldSession.h"
#include "custom_mystic_enchants.h"
#include <algorithm>
#include <chrono>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

using namespace Acore::ChatCommands;
using namespace MysticEnchants;

static std::string const MysticPrefix = "CMYS";

// The 3.3.5 client caps an addon message near 255 bytes including the prefix and the tab.
static std::size_t constexpr MaxBodySize = 240;

static std::chrono::milliseconds constexpr MinWriteInterval{ 200 };

// The event groups of ScheduleRefresh (HeroAbilities.cpp and custom_saved_builds.cpp hold 0xB6-0xB9).
static uint8 constexpr REFRESH_EVENT_GROUP = 0xBA;
static uint8 constexpr TALENTS_REFRESH_EVENT_GROUP = 0xBB;

static bool EnchantsEnabled = true;

// The library of each account with a player logged in (read at login or at first need), erased at logout.
static std::unordered_map<uint32, std::set<uint32>> Libraries;

// What the player wore for the clauses (WornItems::Worn) when it was last looked at. On the player, since its updates run
// on the map threads.
struct WornData : public DataMap::Base
{
    std::optional<uint8> worn;
};

static std::string const WORN_KEY = "MysticEnchantsWorn";

// The last slot change per player, erased at logout.
static std::unordered_map<ObjectGuid, std::chrono::steady_clock::time_point> LastWrite;

static bool IsPlayerWithClient(Player const* player)
{
    return !IsHeadlessSession(player->GetSession());
}

// 182A: the Classless realm, with the switch on.
static bool EnchantsOn()
{
    return EnchantsEnabled && Hunter::IsClasslessRealm();
}

static bool IsEnchantPlayer(Player const* player)
{
    return EnchantsOn() && IsPlayerWithClient(player);
}

static std::set<uint32>& Library(Player const* player)
{
    uint32 const account = player->GetSession()->GetAccountId();
    auto [itr, inserted] = Libraries.try_emplace(account);
    if (!inserted)
        return itr->second;

    CharacterDatabasePreparedStatement* stmt = CharacterDatabase.GetPreparedStatement(CHAR_SEL_ACCOUNT_MYSTIC_ENCHANTS);
    stmt->SetData(0, account);
    if (PreparedQueryResult result = CharacterDatabase.Query(stmt))
    {
        do
        {
            itr->second.insert(result->Fetch()[0].Get<uint32>());
        } while (result->NextRow());
    }

    return itr->second;
}

static bool InLibrary(Player const* player, uint32 id)
{
    return Library(player).contains(id) && FindDefinition(id);
}

// The build on's slots; a text that does not parse reads as empty slots (the next change writes it whole).
static Slots CurrentSlots(Player* player)
{
    std::string const* text = CustomSavedBuilds::ActiveEnchants(player);
    if (!text)
        return Slots{};

    if (std::optional<Slots> const slots = ParseSlots(*text))
        return *slots;

    LOG_ERROR("entities.player", "character_saved_build: {} has a malformed enchants column '{}', read as empty",
        player->GetGUID().ToString(), *text);
    return Slots{};
}

// The enchants that are on.
static std::vector<Definition const*> EnchantsOnFor(Player const* player, Slots const& slots)
{
    std::vector<Definition const*> on;
    auto const inLibrary = [player](uint32 enchant) { return InLibrary(player, enchant); };
    for (uint32 id : ActiveEnchants(slots, player->GetLevel(), inLibrary))
        on.push_back(FindDefinition(id));

    return on;
}

// The auras and taught spells of the enchants that are on replace every other enchant's. Returns whether anything
// changed.
static bool RefreshEnchants(Player* player, Slots const& slots)
{
    return SetEnchants(player, EnchantsOnFor(player, slots));
}

// ---- messages ----

static void SendMysticMessage(Player* player, std::string const& body)
{
    if (!IsPlayerWithClient(player))
        return;

    WorldPacket data;
    ChatHandler::BuildChatPacket(data, CHAT_MSG_WHISPER, LANG_ADDON, player, player, MysticPrefix + '\t' + body);
    player->SendDirectMessage(&data);
}

static void SendConfig(Player* player)
{
    SendMysticMessage(player, Acore::StringFormat("CFG;{};{}", SlotCount(player->GetLevel()),
        NextUnlockLevel(player->GetLevel())));
}

static void SendLibrary(Player* player)
{
    std::vector<std::pair<uint32, uint32>> entries;
    for (uint32 id : Library(player))
    {
        Definition const* definition = FindDefinition(id);
        entries.emplace_back(id, definition ? UsableClauseMask(player, *definition) : 0);
    }

    for (std::string const& body : LibraryBodies(entries, MaxBodySize))
        SendMysticMessage(player, body);
}

static void SendSlots(Player* player, Slots const& slots)
{
    SendMysticMessage(player, "SL;" + SerializeSlots(slots));
}

static void SendResult(Player* player, std::string_view verb, Code code, uint32 slot)
{
    SendMysticMessage(player, Acore::StringFormat("MR;{};{};{}", verb, uint32(code), slot));
}

static void SendSystemLine(Player* player, std::string const& text)
{
    if (IsPlayerWithClient(player))
        ChatHandler(player->GetSession()).SendSysMessage(text);
}

// Refreshes the player's enchants on the next update, one queued at a time. For the hooks that run in the middle of a
// change: a build load fires OnPlayerAfterSpecSlotChanged while the build it leaves is still the build on, and a spell
// must not be taught again while the reset that removed it runs. LIB follows when something changed, and always after a
// respec or spec swap (`talentsChanged`: the clause masks).
static void ScheduleRefresh(Player* player, bool talentsChanged)
{
    uint8 const group = talentsChanged ? TALENTS_REFRESH_EVENT_GROUP : REFRESH_EVENT_GROUP;
    player->m_Events.CancelEventGroup(group);
    player->m_Events.AddEventAtOffset([player, talentsChanged]()
    {
        if (!player->IsInWorld() || !IsEnchantPlayer(player))
            return;

        if (RefreshEnchants(player, CurrentSlots(player)) || talentsChanged)
            SendLibrary(player);
    }, 1ms, group);
}

// ---- the library ----

// Into the account's library (scroll, GM learn): false when the account already has it.
static bool LearnEnchant(Player* player, Definition const& definition)
{
    if (!Library(player).insert(definition.id).second)
        return false;

    CharacterDatabasePreparedStatement* stmt = CharacterDatabase.GetPreparedStatement(CHAR_INS_ACCOUNT_MYSTIC_ENCHANT);
    stmt->SetData(0, player->GetSession()->GetAccountId());
    stmt->SetData(1, uint16(definition.id));
    stmt->SetData(2, uint32(GameTime::GetGameTime().count()));
    CharacterDatabase.Execute(stmt);

    LOG_INFO("entities.player", "Mystic enchants: account {} ({}) learned enchant {} ({})",
        player->GetSession()->GetAccountId(), player->GetGUID().ToString(), definition.id, definition.name);
    SendSystemLine(player, Acore::StringFormat("You have learned the enchant {}.", definition.name));
    if (IsEnchantPlayer(player))
    {
        // A slot may already name it (a GM unlearn and learn again): it is on again.
        RefreshEnchants(player, CurrentSlots(player));
        SendLibrary(player);
    }

    return true;
}

// Out of the account's library (GM only): false when the account does not have it. A slot naming it keeps its entry
// and is off.
static bool UnlearnEnchant(Player* player, Definition const& definition)
{
    if (!Library(player).erase(definition.id))
        return false;

    CharacterDatabasePreparedStatement* stmt = CharacterDatabase.GetPreparedStatement(CHAR_DEL_ACCOUNT_MYSTIC_ENCHANT);
    stmt->SetData(0, player->GetSession()->GetAccountId());
    stmt->SetData(1, uint16(definition.id));
    CharacterDatabase.Execute(stmt);

    if (IsEnchantPlayer(player))
    {
        Slots const slots = CurrentSlots(player);
        RefreshEnchants(player, slots);
        SendLibrary(player);
        SendSlots(player, slots);
    }

    return true;
}

// ---- the protocol ----

static bool AcceptWrite(Player const* player)
{
    auto const now = std::chrono::steady_clock::now();
    auto [itr, inserted] = LastWrite.try_emplace(player->GetGUID(), now);
    if (inserted)
        return true;

    if (now - itr->second < MinWriteInterval)
        return false;

    itr->second = now;
    return true;
}

static std::pair<std::string_view, std::string_view> SplitFirst(std::string_view text)
{
    std::size_t const pos = text.find(';');
    if (pos == std::string_view::npos)
        return { text, {} };

    return { text.substr(0, pos), text.substr(pos + 1) };
}

static void SendAll(Player* player)
{
    SendConfig(player);
    SendLibrary(player);
    SendSlots(player, CurrentSlots(player));
}

// SLOT;<slot>;<id> and UNSLOT;<slot>: the H5 edit rules (183A, free, no cast), then the slot rules (197A, 207A).
static void HandleSlotChange(Player* player, std::string_view verb, std::string_view rest)
{
    bool const slotting = verb == "SLOT";
    auto const [slotText, idText] = SplitFirst(rest);
    std::optional<uint32> const slot = SavedBuilds::ParseNumber(slotText);
    std::optional<uint32> const id = slotting ? SavedBuilds::ParseNumber(idText) : std::optional<uint32>(0);
    Slots slots = CurrentSlots(player);
    if (!slot || !id || (!slotting && !idText.empty()))
    {
        SendResult(player, verb, Code::Malformed, 0);
        SendSlots(player, slots);
        return;
    }

    Code code = CustomSavedBuilds::CheckEdit(player);
    if (code == Code::Ok)
        code = slotting ? CheckSlot(slots, *slot, *id, player->GetLevel(), InLibrary(player, *id)) :
            CheckUnslot(*slot);

    bool const change = code == Code::Ok && slots[*slot - 1] != *id;
    if (change)
    {
        slots[*slot - 1] = *id;
        CustomSavedBuilds::SetActiveEnchants(player, SerializeSlots(slots));
        RefreshEnchants(player, slots);
    }

    SendResult(player, verb, code, *slot <= MAX_SLOTS ? *slot : 0);
    SendSlots(player, slots);
    // Another enchant's clause may need this one.
    if (change)
        SendLibrary(player);
}

static void HandleMysticMessage(Player* player, std::string_view body)
{
    auto const [verb, rest] = SplitFirst(body);
    if (verb == "GET" || verb == "HELLO")
    {
        SendAll(player);
        return;
    }

    if (verb != "SLOT" && verb != "UNSLOT")
    {
        LOG_DEBUG("scripts.custom", "CMYS: unknown message from {}", player->GetGUID().ToString());
        return;
    }

    if (!AcceptWrite(player))
    {
        SendResult(player, verb, Code::Busy, 0);
        SendSlots(player, CurrentSlots(player));
        return;
    }

    HandleSlotChange(player, verb, rest);
}

// Sends the clause masks when the player meets another item requirement than at the last look. A feral form hides the
// weapons, so it is not looked at: a shift is not a change of items.
static void SendMasksOnItemChange(Player* player)
{
    if (!player->IsInWorld() || player->IsInFeralForm())
        return;

    uint8 const worn = WornItems::Worn(player);
    WornData* last = player->CustomData.GetDefault<WornData>(WORN_KEY);
    if (last->worn == worn)
        return;

    // The first look, at login: the client asks for the library itself.
    bool const first = !last->worn;
    last->worn = worn;
    if (!first)
        SendLibrary(player);
}

// ---- the reserved load step (custom_mystic_enchants.h) ----

namespace CustomMysticEnchants
{
    void ApplyLoadedBuild(Player* player, std::string_view enchants)
    {
        if (!IsEnchantPlayer(player))
            return;

        std::optional<Slots> const parsed = ParseSlots(enchants);
        Slots const slots = parsed ? *parsed : Slots{};
        RefreshEnchants(player, slots);
        SendLibrary(player);
        SendSlots(player, slots);
    }

    void SendClauseMasks(Player* player)
    {
        if (IsEnchantPlayer(player))
            SendLibrary(player);
    }
}

// ---- scripts ----

class Custom_MysticEnchantsWorld : public WorldScript
{
public:
    Custom_MysticEnchantsWorld() : WorldScript("Custom_MysticEnchantsWorld",
        { WORLDHOOK_ON_AFTER_CONFIG_LOAD, WORLDHOOK_ON_STARTUP }) { }

    void OnAfterConfigLoad(bool /*reload*/) override
    {
        EnchantsEnabled = sConfigMgr->GetOption<bool>("Custom.MysticEnchants.Enable", true);
    }

    void OnStartup() override
    {
        LoadDefinitions();
    }
};

class Custom_MysticEnchants : public PlayerScript
{
public:
    Custom_MysticEnchants() : PlayerScript("Custom_MysticEnchants",
        { PLAYERHOOK_ON_LOGIN, PLAYERHOOK_ON_LOGOUT, PLAYERHOOK_ON_LEVEL_CHANGED,
          PLAYERHOOK_CAN_PLAYER_USE_PRIVATE_CHAT, PLAYERHOOK_ON_LOAD_FROM_DB, PLAYERHOOK_ON_FORGOT_SPELL,
          PLAYERHOOK_ON_AFTER_SPEC_SLOT_CHANGED, PLAYERHOOK_ON_AFTER_UPDATE }) { }

    using PlayerScript::OnPlayerCanUseChat;

    // Before the character's skills, spells and action buttons are read: the taught spells only, no packet. The build
    // on is only looked at; the login below makes a character's first build.
    void OnPlayerLoadFromDB(Player* player) override
    {
        if (!IsEnchantPlayer(player))
            return;

        std::optional<std::string> const text = CustomSavedBuilds::PeekActiveEnchants(player);
        std::optional<Slots> const slots = text ? ParseSlots(*text) : std::nullopt;
        if (slots)
            SetTaughtSpells(player, EnchantsOnFor(player, *slots));
    }

    // A respec, a spec swap, the talent steps of a build load or a talent plan.
    void OnPlayerAfterSpecSlotChanged(Player* player, uint8 /*newSlot*/) override
    {
        if (IsEnchantPlayer(player))
            ScheduleRefresh(player, true);
    }

    // `.reset spells`, `.unlearn`: a taught spell comes back while its enchant is on. In an enchant's form any
    // forgotten spell may be the one its clause needs (Cat Form unlearned in the ability window): the refresh ends it.
    void OnPlayerForgotSpell(Player* player, uint32 spellId) override
    {
        if ((IsTaughtSpell(spellId) || MysticEnchants::FormGate::InAnyForm(player)) &&
            IsEnchantPlayer(player))
            ScheduleRefresh(player, false);
    }

    void OnPlayerAfterUpdate(Player* player, uint32 /*diff*/) override
    {
        if (IsEnchantPlayer(player))
            SendMasksOnItemChange(player);
    }

    void OnPlayerLogin(Player* player) override
    {
        if (!IsEnchantPlayer(player))
            return;

        Library(player);    // read here, on the world thread: the player's updates only look it up
        RefreshEnchants(player, CurrentSlots(player));
    }

    void OnPlayerLogout(Player* player) override
    {
        // A headless alt on the same account (a bot) leaving keeps the player's cache (H4 review LOW-3).
        if (IsPlayerWithClient(player))
            Libraries.erase(player->GetSession()->GetAccountId());
        LastWrite.erase(player->GetGUID());
    }

    // 181: a slot may open (its entry turns on) and the clause masks may change.
    void OnPlayerLevelChanged(Player* player, uint8 /*oldLevel*/) override
    {
        if (!IsEnchantPlayer(player))
            return;

        Slots const slots = CurrentSlots(player);
        RefreshEnchants(player, slots);
        SendConfig(player);
        SendLibrary(player);
        SendSlots(player, slots);
    }

    // Every whisper to self under the prefix is swallowed; only an enchant player on the Classless realm is answered.
    bool OnPlayerCanUseChat(Player* player, uint32 type, uint32 language, std::string& msg, Player* receiver) override
    {
        if (language != LANG_ADDON || type != CHAT_MSG_WHISPER || receiver != player ||
            msg.compare(0, MysticPrefix.size() + 1, MysticPrefix + '\t') != 0)
            return true;

        if (IsEnchantPlayer(player))
            HandleMysticMessage(player, std::string_view(msg).substr(MysticPrefix.size() + 1));

        return false;
    }
};

// 222223 - the scroll's use (194A): teaches the account the enchant of the scroll that cast it. A refusal does not
// use the scroll up (it sells to a vendor).
class spell_custom_mystic_scroll : public SpellScript
{
    PrepareSpellScript(spell_custom_mystic_scroll);

    static void Refuse(Player* player, char const* text)
    {
        if (player)
            ChatHandler(player->GetSession()).SendNotification(text);
    }

    SpellCastResult CheckCast()
    {
        Player* player = GetCaster()->ToPlayer();
        Item const* item = GetCastItem();
        Definition const* definition = item ? FindDefinitionByItem(item->GetEntry()) : nullptr;
        if (!player || !definition || !IsEnchantPlayer(player))
        {
            Refuse(player, "You can't use that here.");
            return SPELL_FAILED_DONT_REPORT;
        }

        if (Library(player).contains(definition->id))
        {
            Refuse(player, "Your account already knows this enchant.");
            return SPELL_FAILED_DONT_REPORT;
        }

        _enchant = definition->id;
        return SPELL_CAST_OK;
    }

    void HandleLearn(SpellEffIndex effIndex)
    {
        PreventHitDefaultEffect(effIndex);
        Player* player = GetHitPlayer();
        Definition const* definition = FindDefinition(_enchant);
        if (player && player == GetCaster() && definition)
            LearnEnchant(player, *definition);
    }

    void Register() override
    {
        OnCheckCast += SpellCheckCastFn(spell_custom_mystic_scroll::CheckCast);
        OnEffectHitTarget += SpellEffectFn(spell_custom_mystic_scroll::HandleLearn, EFFECT_0,
            SPELL_EFFECT_SCRIPT_EFFECT);
    }

    // The enchant CheckCast found (the cast item is gone by the time the effect runs).
    uint32 _enchant = 0;
};

// H4 ruling 202A: `.mystic learn|unlearn|item|list <id>` on the selected player's account (else self); H4 ruling 201A:
// `.mystic force <id>` turns an enchant on (auras, taught spells) for the selected headless actor (a bot or sim actor)
// until it logs out, for tests (no library, no slots, nothing saved).
class Custom_MysticEnchantsCommands : public CommandScript
{
public:
    Custom_MysticEnchantsCommands() : CommandScript("Custom_MysticEnchantsCommands") { }

    ChatCommandTable GetCommands() const override
    {
        static ChatCommandTable mysticTable =
        {
            { "learn",   HandleLearnCommand,   SEC_GAMEMASTER, Console::No },
            { "unlearn", HandleUnlearnCommand, SEC_GAMEMASTER, Console::No },
            { "item",    HandleItemCommand,    SEC_GAMEMASTER, Console::No },
            { "list",    HandleListCommand,    SEC_GAMEMASTER, Console::No },
            { "force",   HandleForceCommand,   SEC_GAMEMASTER, Console::No }
        };

        static ChatCommandTable commandTable =
        {
            { "mystic", mysticTable }
        };

        return commandTable;
    }

    static constexpr char const* OffText =
        "Enchants are off on this realm (Custom.Realm.Classless, Custom.MysticEnchants.Enable).";

    static bool Fail(ChatHandler* handler, std::string const& text)
    {
        handler->SendSysMessage(text);
        handler->SetSentErrorMessage(true);
        return false;
    }

    // The realm and switch check, then the enchant.
    static Definition const* Prepare(ChatHandler* handler, uint32 id)
    {
        if (!EnchantsOn())
        {
            Fail(handler, OffText);
            return nullptr;
        }

        Definition const* definition = FindDefinition(id);
        if (!definition)
            Fail(handler, Acore::StringFormat("There is no enchant {} (world table mystic_enchant).", id));

        return definition;
    }

    static Player* Target(ChatHandler* handler)
    {
        Player* target = handler->getSelectedPlayerOrSelf();
        if (!target)
            Fail(handler, handler->GetAcoreString(LANG_NO_CHAR_SELECTED));

        return target;
    }

    static bool HandleLearnCommand(ChatHandler* handler, uint32 id)
    {
        Definition const* definition = Prepare(handler, id);
        Player* target = definition ? Target(handler) : nullptr;
        if (!target)
            return false;

        if (!LearnEnchant(target, *definition))
            return Fail(handler, Acore::StringFormat("Account {} ({}) already knows the enchant {}.",
                target->GetSession()->GetAccountId(), target->GetName(), definition->name));

        handler->PSendSysMessage("Account {} ({}) learned the enchant {}.", target->GetSession()->GetAccountId(),
            target->GetName(), definition->name);
        return true;
    }

    static bool HandleUnlearnCommand(ChatHandler* handler, uint32 id)
    {
        Definition const* definition = Prepare(handler, id);
        Player* target = definition ? Target(handler) : nullptr;
        if (!target)
            return false;

        if (!UnlearnEnchant(target, *definition))
            return Fail(handler, Acore::StringFormat("Account {} ({}) does not know the enchant {}.",
                target->GetSession()->GetAccountId(), target->GetName(), definition->name));

        handler->PSendSysMessage("Account {} ({}) unlearned the enchant {}.", target->GetSession()->GetAccountId(),
            target->GetName(), definition->name);
        return true;
    }

    static bool HandleItemCommand(ChatHandler* handler, uint32 id)
    {
        Definition const* definition = Prepare(handler, id);
        Player* target = definition ? Target(handler) : nullptr;
        if (!target)
            return false;

        if (!target->AddItem(definition->item, 1))
            return Fail(handler, Acore::StringFormat("{} has no room for item {}.", target->GetName(),
                definition->item));

        handler->PSendSysMessage("{} received item {} (the enchant {}).", target->GetName(), definition->item,
            definition->name);
        return true;
    }

    // The library of the selected player's account, with each enchant's usable clauses, and the build on's slots.
    static bool HandleListCommand(ChatHandler* handler)
    {
        if (!EnchantsOn())
            return Fail(handler, OffText);

        Player* target = Target(handler);
        if (!target)
            return false;

        std::set<uint32> const& library = Library(target);
        handler->PSendSysMessage("Account {} ({}): {} enchants.", target->GetSession()->GetAccountId(),
            target->GetName(), library.size());
        for (uint32 id : library)
        {
            Definition const* definition = FindDefinition(id);
            handler->PSendSysMessage("  {} {} (usable clauses mask {})", id, definition ? definition->name : "?",
                definition ? UsableClauseMask(target, *definition) : 0);
        }

        if (!IsPlayerWithClient(target))
            handler->SendSysMessage("No slots: a headless player has no builds.");
        else
            handler->PSendSysMessage("Slots ({} open at level {}): {}", SlotCount(target->GetLevel()),
                target->GetLevel(), SerializeSlots(CurrentSlots(target)));

        return true;
    }

    static bool HandleForceCommand(ChatHandler* handler, uint32 id)
    {
        Definition const* definition = Prepare(handler, id);
        if (!definition)
            return false;

        Unit* unit = handler->getSelectedUnit();
        Player* actor = unit ? unit->ToPlayer() : nullptr;
        if (!actor || IsPlayerWithClient(actor))
            return Fail(handler, "Select a bot or a simulation actor (a player without a client).");

        ForceEnchant(actor, *definition);
        handler->PSendSysMessage("{} has the enchant {} (aura {}) until it logs out.", actor->GetName(),
            definition->name, definition->aura);
        return true;
    }
};

void AddSC_custom_mystic_enchants()
{
    new Custom_MysticEnchantsWorld();
    new Custom_MysticEnchants();
    RegisterSpellScript(spell_custom_mystic_scroll);
    new Custom_MysticEnchantsCommands();
}
