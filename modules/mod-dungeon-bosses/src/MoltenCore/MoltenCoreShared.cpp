/*
 * mod-dungeon-bosses, Molten Core: MoltenCoreShared.h's engine glue (WP-S0; HANDOFF sections 3.2 items 5 and 6, 3.11).
 * Pure rules: MoltenCoreRework.h. Mirrored stock code (AGENTS.md credit rule): none; the shapes follow this repo's
 * earlier rework skeletons and the shared kit.
 */

#include "MoltenCoreShared.h"
#include "Chat.h"
#include "Creature.h"
#include "CreatureAIImpl.h"
#include "DatabaseEnv.h"
#include "InstanceScript.h"
#include "Item.h"
#include "Log.h"
#include "Mail.h"
#include "Map.h"
#include "ObjectMgr.h"
#include "Player.h"
#include "StringFormat.h"
#include "WorldPacket.h"
#include "WorldSession.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace MoltenCoreRework
{
    namespace
    {
        char constexpr kLog[] = "module.dungeonbosses";
        char constexpr kEmberSubject[] = "Hydraxian Embers";
        char constexpr kEmberBody[] = "Your bags were full when the brands paid out. The Hydraxian Waterlords "
            "kept your embers for you.";

        uint32 PctOf(Creature const* source)
        {
            return source ? uint32(std::lround(source->GetHealthPct())) : 0;
        }

        void SendRaidLine(WorldObject const* source, std::string_view text, ChatMsg type)
        {
            if (!source || !source->IsInWorld() || text.empty())
                return;
            WorldPacket data;
            ChatHandler::BuildChatPacket(data, type, LANG_UNIVERSAL, source, nullptr, text);
            source->GetMap()->SendToPlayers(&data);
        }

        // `count` embers by mail, in stacks.
        bool MailEmbers(Player* player, uint32 count)
        {
            ItemTemplate const* proto = sObjectMgr->GetItemTemplate(ITEM_HYDRAXIAN_EMBER);
            if (!proto)
                return false;
            CharacterDatabaseTransaction trans = CharacterDatabase.BeginTransaction();
            MailDraft draft(kEmberSubject, kEmberBody);
            uint32 left = count;
            while (left)
            {
                uint32 const stack = std::min(left, std::max<uint32>(proto->GetMaxStackSize(), 1));
                Item* item = Item::CreateItem(ITEM_HYDRAXIAN_EMBER, stack, player);
                if (!item)
                    break;
                item->SaveToDB(trans);
                draft.AddItem(item);
                left -= stack;
            }
            if (left == count)
                return false;
            draft.SendMailTo(trans, MailReceiver(player), MailSender(MAIL_NORMAL, 0, MAIL_STATIONERY_GM));
            CharacterDatabase.CommitTransaction(trans);
            return left == 0;
        }

        // `count` embers into the bags; how many did not fit.
        uint32 StoreEmbers(Player* player, uint32 count)
        {
            uint32 noSpace = 0;
            ItemPosCountVec dest;
            InventoryResult const result = player->CanStoreNewItem(NULL_BAG, NULL_SLOT, dest, ITEM_HYDRAXIAN_EMBER,
                count, &noSpace);
            uint32 const fits = result == EQUIP_ERR_OK ? count : count - std::min(noSpace, count);
            if (!fits || !player->AddItem(ITEM_HYDRAXIAN_EMBER, fits))
                return count;
            return count - fits;
        }
    }

    void NoAssist(Creature* me)
    {
        if (me)
            me->SetAssistanceTimer(0);
    }

    DungeonKit::ArenaGuardOptions LeashOptions(std::string const& boss)
    {
        DungeonKit::LeashSpec spec;
        spec.bossGraceMs = kLeashBossGraceMs;
        spec.noTargetInsideMs = kLeashNoTargetMs;
        spec.switchToInside = kLeashSwitchToInside;
        return DungeonKit::LeashPreset(std::string(kLogDungeon) + " " + boss + " arena", spec);
    }

    DungeonKit::RaidBossSpec FrameSpec(uint32 slot)
    {
        DungeonKit::RaidBossSpec spec;
        spec.dungeon = kLogDungeon;
        if (slot < kBossCount)
        {
            spec.key = kBossKeys[slot];
            spec.healthPerPlayer = kHealthPerPlayer[slot].normal;
            spec.heroicHealthPerPlayer = kHealthPerPlayer[slot].heroic;
        }
        return spec;
    }

    void LogFiring(Creature const* source, char const* key, char const* mechanic, uint32 fightMs,
        std::string const& detail)
    {
        std::string line = Acore::StringFormat("hp={} t={}", PctOf(source), fightMs / 1000);
        if (!detail.empty())
            line += " " + detail;
        DungeonKit::LogMechanic(kLogDungeon, key, mechanic, line);
    }

    void LogSummary(Creature const* source, char const* key, std::string const& counters)
    {
        DungeonKit::LogMechanic(kLogDungeon, key, "summary", Acore::StringFormat("hp={} {}", PctOf(source), counters));
    }

    void RaidEmote(WorldObject const* source, std::string_view text)
    {
        SendRaidLine(source, text, CHAT_MSG_RAID_BOSS_EMOTE);
    }

    void RaidYell(WorldObject const* source, std::string_view text)
    {
        SendRaidLine(source, text, CHAT_MSG_MONSTER_YELL);
    }

    BossMechanics::SpotBounds BoundsOf(Arena const& arena)
    {
        BossMechanics::SpotBounds bounds;
        for (ArenaRegion const& region : arena.regions)
        {
            if (region.kind == ArenaRegion::Kind::Polygon)
            {
                std::vector<Position> points;
                points.reserve(region.polygon.size());
                for (Vec2 const& p : region.polygon)
                    points.emplace_back(p.x, p.y, 0.f);
                bounds.Polygon(std::move(points), region.zMin, region.zMax);
            }
            else if (region.kind == ArenaRegion::Kind::Circle)
                bounds.Circle(Position(region.center.x, region.center.y, 0.f), region.radius, region.zMin,
                    region.zMax);
        }
        return bounds;
    }

    BossMechanics::SpotBounds FloorBounds(uint32 slot)
    {
        return BoundsOf(ArenaFor(slot));
    }

    DungeonKit::PickRule RandomPlayerRule(Creature* me, uint32 slot, bool nonTank, float maxRange)
    {
        DungeonKit::PickRule rule;
        rule.nonTank = nonTank;
        rule.maxRange = maxRange;
        if (!me || slot >= kBossCount)
            return rule;
        Arena const room = ArenaFor(slot);
        for (MapReference const& ref : me->GetMap()->GetPlayers())
            if (Player const* p = ref.GetSource())
                if (!room.Contains({ p->GetPositionX(), p->GetPositionY() }, p->GetPositionZ()))
                    rule.exclude.push_back(p->GetGUID().GetRawValue());
        return rule;
    }

    Player* RandomPlayer(Creature* me, uint32 slot, bool nonTank, float maxRange)
    {
        return me ? DungeonKit::PickPlayer(me, RandomPlayerRule(me, slot, nonTank, maxRange)) : nullptr;
    }

    std::vector<Player*> RandomPlayers(Creature* me, uint32 slot, uint32 count, bool nonTank, float maxRange)
    {
        if (!me)
            return {};
        return DungeonKit::PickPlayers(me, RandomPlayerRule(me, slot, nonTank, maxRange), count);
    }

    bool IsBotPlayer(Player const* player)
    {
        WorldSession* session = player ? player->GetSession() : nullptr;
        return !session || session->IsSocketClosed();
    }

    InstanceScript* McInstance(WorldObject const* o)
    {
        if (!o || o->GetMapId() != kMapMoltenCore || !InstanceHasScript(o, kInstanceScriptName))
            return nullptr;
        return o->GetInstanceScript();
    }

    uint32 SlotState(InstanceScript const* instance, uint32 slot)
    {
        if (!instance || slot >= kBossCount)
            return DungeonKit::State::NotStarted;
        return SettledSlotState(uint32(instance->GetBossState(slot)));
    }

    uint32 HeldBrands(InstanceScript const* instance)
    {
        return instance ? instance->GetData(DATA_HELD_BRANDS) : 0;
    }

    uint32 LatchedBrands(InstanceScript const* instance)
    {
        return instance ? instance->GetData(DATA_LATCHED_BRANDS) : 0;
    }

    uint32 BrandsInFight(InstanceScript const* instance, uint32 slot)
    {
        if (slot == SLOT_RAGNAROS && SlotState(instance, slot) == DungeonKit::State::InProgress)
            return LatchedBrands(instance);
        return BrandsAgainst(slot, HeldBrands(instance));
    }

    uint32 NextBrandFor(InstanceScript const* instance, uint32 mask)
    {
        if (!instance)
            return BRAND_NONE;
        uint32 const last = instance->GetData(DATA_BRAND_LAST);
        return NextBrand(mask, instance->GetData(DATA_BRAND_ORDER), last ? last - 1 : uint32(BRAND_NONE));
    }

    void NoteBrand(InstanceScript* instance, uint32 brand)
    {
        if (instance && brand < kBrandCount)
            instance->SetData(DATA_BRAND_LAST, brand);
    }

    bool IsHardModePull(InstanceScript const* instance)
    {
        return instance && instance->GetData(DATA_HARD_MODE_PULL);
    }

    bool GeddonWalked(InstanceScript const* instance)
    {
        return instance && instance->GetData(DATA_GEDDON_WALKED);
    }

    void SetGeddonWalked(InstanceScript* instance)
    {
        if (instance)
            instance->SetData(DATA_GEDDON_WALKED, 1);
    }

    uint32 EmbersFor(InstanceScript const* instance, uint32 slot)
    {
        if (!instance || SlotState(instance, slot) == DungeonKit::State::Done)
            return 0;
        return EmbersOwed(slot, BrandsInFight(instance, slot));
    }

    uint32 GrantEmbers(InstanceScript* instance, uint32 slot)
    {
        if (!instance || slot >= kBossCount)
            return 0;
        if (SlotState(instance, slot) == DungeonKit::State::Done)
        {
            // Too late: the slot's own brand would count. Every caller grants from OnKill or Win(), before DONE.
            LOG_ERROR(kLog, "mc {} embers refused: the slot is already DONE", kBossKeys[slot]);
            return 0;
        }

        uint32 const each = EmbersFor(instance, slot);
        uint32 players = 0;
        uint32 mailed = 0;
        uint32 lost = 0;
        if (each)
            for (MapReference const& ref : instance->instance->GetPlayers())
            {
                Player* player = ref.GetSource();
                if (!player)
                    continue;
                ++players;
                uint32 const left = StoreEmbers(player, each);
                if (!left)
                    continue;
                if (MailEmbers(player, left))
                    ++mailed;
                else
                {
                    ++lost;
                    LOG_ERROR(kLog, "mc {} embers: {} of {} for {} reached neither bags nor mail", kBossKeys[slot],
                        left, each, player->GetName());
                }
            }
        DungeonKit::LogMechanic(kLogDungeon, kBossKeys[slot], "embers", Acore::StringFormat("each={} players={} "
            "mailed={} lost={}", each, players, mailed, lost));
        return each;
    }

    std::vector<DungeonKit::LootDraw> BrandChestDraws(uint32 latched)
    {
        std::vector<DungeonKit::LootDraw> draws;
        uint32 const count = ChestItems(latched);
        if (!count)
            return draws;

        // One pool from every held boss's heroic list, so no item comes twice (LootDraw takes one list reference).
        std::string refs;
        for (uint32 const ref : ChestListRefs(latched))
            refs += Acore::StringFormat("{}{}", refs.empty() ? "" : ",", ref);
        DungeonKit::LootDraw draw;
        draw.count = count;
        draw.draw = DungeonKit::Draw::Distinct;
        draw.label = "brands";
        if (QueryResult result = WorldDatabase.Query("SELECT DISTINCT Item FROM reference_loot_template WHERE Entry IN "
            "({}) AND Reference = 0 ORDER BY Item", refs))
        {
            do
                draw.items.push_back(result->Fetch()[0].Get<uint32>());
            while (result->NextRow());
        }
        if (draw.items.empty())
            LOG_ERROR(kLog, "mc brand chest: the lists {} hold no item", refs);
        draws.push_back(std::move(draw));
        return draws;
    }

    DungeonKit::RaidLoot OpenBrandChest(DungeonKit::RaidBossAI& ragnaros, Position const* at)
    {
        uint32 const latched = LatchedBrands(McInstance(ragnaros.me));
        std::vector<DungeonKit::LootDraw> const draws = BrandChestDraws(latched);
        DungeonKit::LogMechanic(kLogDungeon, kBossKeys[SLOT_RAGNAROS], "brand-chest",
            Acore::StringFormat("latched={:#x} items={}", latched, ChestItems(latched)));
        if (draws.empty())
            return {};
        return ragnaros.LootChest(GO_BRAND_CHEST, draws, kBrandChestLifeSec, at);
    }
}
