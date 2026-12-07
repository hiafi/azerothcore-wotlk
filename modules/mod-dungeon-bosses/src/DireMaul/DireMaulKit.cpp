/*
 * mod-dungeon-bosses, Dire Maul: the skeleton's engine glue (DireMaulKit.h), the henchman move registry
 * (HenchmanMoves.h) and the two hard mode trigger objects (WP-S0; handoff section 3.2 items 5 to 10, section 3.7).
 * The trigger objects follow the Zul'Gurub altar (ZulGurubKit.cpp go_zg_altar, this repository): a questgiver
 * gameobject whose AI answers the gossip, gives bots no menu and asks the instance for the arm.
 */

#include "DireMaulKit.h"
#include "Creature.h"
#include "CreatureAIImpl.h"
#include "DungeonKit.h"
#include "GameObject.h"
#include "GameObjectAI.h"
#include "HenchmanMoves.h"
#include "InstanceScript.h"
#include "Log.h"
#include "Map.h"
#include "Player.h"
#include "ScriptedGossip.h"
#include "StringFormat.h"
#include "WorldSession.h"
#include <array>
#include <utility>
#include <vector>

using namespace DireMaulRework;

namespace
{
    char constexpr kLog[] = "module.dungeonbosses";
    uint32 constexpr kFactionFriendly = 35;
}

namespace DireMaulRework
{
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

    void OnBossPull(Creature* boss, char const* bossKey, bool hardMode)
    {
        if (!boss)
            return;
        DungeonKit::LogMechanic(kLogDungeon, bossKey, "pull", Acore::StringFormat("health={} heroic={} hardmode={}",
            boss->GetMaxHealth(), DungeonKit::IsHeroicMap(boss) ? 1 : 0, hardMode ? 1 : 0));
    }

    BossMechanics::SpotBounds BoundsOf(Arena const& arena)
    {
        BossMechanics::SpotBounds bounds;
        for (ArenaRegion const& region : arena.regions)
        {
            switch (region.kind)
            {
                case ArenaRegion::Kind::Polygon:
                {
                    std::vector<Position> points;
                    points.reserve(region.polygon.size());
                    for (Vec2 const& p : region.polygon)
                        points.emplace_back(p.x, p.y, 0.f);
                    bounds.Polygon(std::move(points), region.zMin, region.zMax);
                    break;
                }
                case ArenaRegion::Kind::Circle:
                    bounds.Circle(Position(region.center.x, region.center.y, 0.f), region.radius, region.zMin,
                        region.zMax);
                    break;
                default:
                    break;      // the first cuts are boxes as polygons; a WP's frame box cuts its own bounds
            }
        }
        return bounds;
    }

    BossMechanics::SpotBounds FloorBounds(uint32 slot)
    {
        return BoundsOf(ArenaFor(slot));
    }

    InstanceScript* DireMaulInstance(WorldObject const* o)
    {
        if (!o || o->GetMapId() != kMapDireMaul || !InstanceHasScript(o, kInstanceScriptName))
            return nullptr;
        return o->GetInstanceScript();
    }

    uint32 SlotState(InstanceScript const* instance, uint32 slot)
    {
        if (!instance || slot >= kBossCount)
            return DungeonKit::State::NotStarted;
        return SettledSlotState(uint32(instance->GetBossState(slot)));
    }

    bool IsHardModePull(InstanceScript const* instance, uint32 section)
    {
        uint32 const id = PullArmedData(section);
        return instance && id && instance->GetData(id) != 0;
    }

    uint32 FavorMask(InstanceScript const* instance)
    {
        return instance ? instance->GetData(DATA_FAVOR_MASK) & kFavorMaskAll : 0;
    }

    bool IsYielded(InstanceScript const* instance, uint32 favor)
    {
        if (!instance || favor >= kFavorCount)
            return false;
        return HenchmanYielded(SlotState(instance, SlotOfFavor(favor)), instance->GetData(DATA_YIELDED_MASK), favor);
    }

    bool IsYielded(Creature const* me)
    {
        if (!me)
            return false;
        std::optional<uint32> const slot = SlotOfBossEntry(me->GetEntry());
        std::optional<uint32> const favor = slot ? FavorOfSlot(*slot) : std::nullopt;
        return favor && IsYielded(DireMaulInstance(me), *favor);
    }

    bool IsBotPlayer(Player const* player)
    {
        WorldSession* session = player ? player->GetSession() : nullptr;
        return !session || session->IsSocketClosed();
    }

    Position ThroneSpot(uint32 favor)
    {
        Point3 const& s = kThroneSpots[favor < kFavorCount ? favor : 0];
        return Position(s.x, s.y, s.z, s.o);
    }

    void ApplyYieldedState(Creature* henchman, uint32 favor)
    {
        if (!henchman || !henchman->IsAlive() || favor >= kFavorCount)
            return;
        henchman->AttackStop();
        henchman->CombatStop(true);
        henchman->GetThreatMgr().ClearAllThreat();
        henchman->SetReactState(REACT_PASSIVE);
        henchman->SetFaction(kFactionFriendly);
        if (CreatureTemplate const* tmpl = henchman->GetCreatureTemplate())
            henchman->ReplaceAllNpcFlags(NPCFlags(tmpl->npcflag));
        henchman->setActive(true);
        DungeonKit::LogMechanic(kLogDungeon, kFavorNames[favor], "yielded-state");
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The hard mode triggers
    // ----------------------------------------------------------------------------------------------------------------
    ArmVerdict ArmHardMode(Player* player, uint32 section, uint32 pod, bool gm)
    {
        InstanceScript* instance = DireMaulInstance(player);
        uint32 const flagData = HardModeFlagData(section);
        if (!instance || !flagData)
        {
            LOG_ERROR(kLog, "{} arm: no Dire Maul instance or section {}", kLogDungeon, section);
            return ARM_NOT_HEROIC;
        }
        ArmInputs in;
        in.heroic = DungeonKit::IsHeroicMap(player);
        in.bot = !gm && IsBotPlayer(player);
        in.inCombat = !gm && player->IsInCombat();
        in.flag = instance->GetData(flagData);
        in.endSlot = SlotState(instance, EndSlotOf(section));
        if (section == SECTION_WEST)
            in.princeSlot = SlotState(instance, BOSS_PRINCE);
        if (section == SECTION_NORTH)
            in.favorMask = FavorMask(instance);
        ArmVerdict const verdict = HardModeArmCheck(section, in);
        if (verdict != ARM_OK)
        {
            DungeonKit::LogMechanic(kLogDungeon, kSectionNames[section], "hardmode-refused", Acore::StringFormat(
                "{} player={} pod={}", kArmVerdictNames[verdict], player->GetName(), pod));
            return verdict;
        }
        // The instance checks it again and commits it (East: the pod's number, which also marks the pod used).
        if (section == SECTION_EAST)
            instance->SetData(DATA_POD_USED, pod);
        else
            instance->SetData(flagData, 1);
        if (!instance->GetData(flagData))
        {
            DungeonKit::LogMechanic(kLogDungeon, kSectionNames[section], "hardmode-refused", Acore::StringFormat(
                "instance player={} pod={}", player->GetName(), pod));
            return ARM_ALREADY_SET;
        }
        DungeonKit::LogMechanic(kLogDungeon, kSectionNames[section], "hardmode-armed", Acore::StringFormat(
            "player={} pod={} gm={}", player->GetName(), pod, gm ? 1 : 0));
        return ARM_OK;
    }

    bool KromcrushOptInHello(Player* player, Creature* kromcrush)
    {
        if (!player || !kromcrush || kromcrush->GetEntry() != NPC_KROMCRUSH)
            return false;
        InstanceScript* instance = DireMaulInstance(kromcrush);
        if (!instance || !IsYielded(instance, FAVOR_KROMCRUSH) || IsBotPlayer(player))
            return false;   // not his time (or a bot): D14 shows its own menu
        CreatureTemplate const* tmpl = kromcrush->GetCreatureTemplate();
        player->PrepareGossipMenu(kromcrush, tmpl ? tmpl->GossipMenuId : 0, true);
        bool const heroic = DungeonKit::IsHeroicMap(kromcrush);
        uint32 const mask = FavorMask(instance);
        uint32 const king = SlotState(instance, BOSS_GORDOK);
        uint32 text = kTextKromcrushMissing;
        if (instance->GetData(DATA_HARD_MODE_NORTH) || king == DungeonKit::State::InProgress
            || king == DungeonKit::State::Done)
            text = kTextKromcrushSet;
        else if (heroic && (mask & kFavorMaskAll) == kFavorMaskAll)
        {
            text = kTextKromcrushReady;
            AddGossipItemFor(player, kKromcrushGossipMenu, kGossipOptionArm, GOSSIP_SENDER_MAIN, kKromcrushOptInAction);
        }
        else if (heroic)
            kromcrush->Whisper(Acore::StringFormat("{} of the King's men still stand against you.",
                kFavorCount - FavorCount(mask)), LANG_UNIVERSAL, player);
        SendGossipMenuFor(player, text, kromcrush->GetGUID());
        return true;
    }

    bool KromcrushOptInSelect(Player* player, Creature* kromcrush, uint32 action)
    {
        if (action != kKromcrushOptInAction || !player || !kromcrush)
            return false;
        CloseGossipMenuFor(player);
        if (DireMaulInstance(kromcrush) && IsYielded(kromcrush))
            ArmHardMode(player, SECTION_NORTH);
        return true;
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// The henchman move registry (HenchmanMoves.h)
// ---------------------------------------------------------------------------------------------------------------------
namespace DireMaulHenchmen
{
    namespace
    {
        std::array<HenchmanMoveFn, kHenchmanMoveCount>& Moves()
        {
            static std::array<HenchmanMoveFn, kHenchmanMoveCount> moves;
            return moves;
        }

        std::array<bool, kHenchmanMoveCount>& MissingLogged()
        {
            static std::array<bool, kHenchmanMoveCount> logged{};
            return logged;
        }
    }

    void RegisterHenchmanMove(HenchmanMove move, HenchmanMoveFn fn)
    {
        if (move >= kHenchmanMoveCount)
        {
            LOG_ERROR(kLog, "{} henchman move {} out of range", kLogDungeon, uint32(move));
            return;
        }
        if (Moves()[move])
            LOG_INFO(kLog, "{} henchman move {} registered again (replaced)", kLogDungeon, uint32(move));
        Moves()[move] = std::move(fn);
    }

    bool HasHenchmanMove(HenchmanMove move)
    {
        return move < kHenchmanMoveCount && Moves()[move];
    }

    uint32 RunHenchmanMove(HenchmanMove move, HenchmanMoveArgs const& args)
    {
        if (!HasHenchmanMove(move) || !args.owner)
        {
            if (move < kHenchmanMoveCount && !MissingLogged()[move])
            {
                MissingLogged()[move] = true;
                DungeonKit::LogMechanic(kLogDungeon, "henchmen", "move-skipped", Acore::StringFormat(
                    "move={} registered={} owner={}", uint32(move), HasHenchmanMove(move) ? 1 : 0, args.owner ? 1 : 0));
            }
            return 0;
        }
        return Moves()[move](args);
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// go_dm_fel_ripe_pod (GO 301501, heroic, placed by the instance): "Break the pod open." arms the East hard mode (the
// box asks first) and marks this pod used. Refused while Alzzin fights or once he is dead; bots get no menu at all.
// ---------------------------------------------------------------------------------------------------------------------
struct go_dm_fel_ripe_pod : public GameObjectAI
{
    explicit go_dm_fel_ripe_pod(GameObject* go) : GameObjectAI(go) { }

    bool GossipHello(Player* player, bool reportUse) override
    {
        if (reportUse || !player)
            return true;
        InstanceScript* instance = DireMaulInstance(me);
        if (!instance || IsBotPlayer(player))
            return true;
        bool const heroic = DungeonKit::IsHeroicMap(me);
        uint32 const alzzin = SlotState(instance, BOSS_ALZZIN);
        uint32 text = kTextPodRipe;
        if (!heroic)
            text = kTextPodNormal;
        else if (instance->GetData(DATA_HARD_MODE_EAST))
            text = kTextPodSet;
        else if (alzzin == DungeonKit::State::InProgress || alzzin == DungeonKit::State::Done || !PodNumber(instance))
            text = kTextPodClosed;
        ClearGossipMenuFor(player);
        if (text == kTextPodRipe)
            AddGossipItemFor(player, kPodGossipMenu, kGossipOptionArm, GOSSIP_SENDER_MAIN, kPodGossipMenu);
        SendGossipMenuFor(player, text, me->GetGUID());
        return true;
    }

    // The option was chosen (after the box): every check again (the state may have moved).
    bool GossipSelect(Player* player, uint32 /*menuId*/, uint32 gossipListId) override
    {
        if (!player)
            return true;
        uint32 const action = player->PlayerTalkClass->GetGossipOptionAction(gossipListId);
        ClearGossipMenuFor(player);     // the engine's own gossip select then finds nothing to do
        CloseGossipMenuFor(player);
        InstanceScript* instance = DireMaulInstance(me);
        if (action != kPodGossipMenu || !instance)
            return true;
        if (uint32 const pod = PodNumber(instance))
            ArmHardMode(player, SECTION_EAST, pod);
        return true;
    }

private:
    // This pod's number (1 to 5) as the instance tracks it; 0 when it is not one of the five.
    uint32 PodNumber(InstanceScript* instance) const
    {
        for (uint32 i = 0; i < kPodCount; ++i)
            if (instance->GetGuidData(kGuidPodFirst + i) == me->GetGUID())
                return i + 1;
        return 0;
    }
};

// ---------------------------------------------------------------------------------------------------------------------
// go_dm_arcane_limiter (GO 301509, heroic, placed by the instance in the Athenaeum): "Overload the pylons." arms the
// West hard mode (the box asks first) once the Prince is dead. Refused while Immol'thar fights or once he is dead;
// bots get no menu at all.
// ---------------------------------------------------------------------------------------------------------------------
struct go_dm_arcane_limiter : public GameObjectAI
{
    explicit go_dm_arcane_limiter(GameObject* go) : GameObjectAI(go) { }

    bool GossipHello(Player* player, bool reportUse) override
    {
        if (reportUse || !player)
            return true;
        InstanceScript* instance = DireMaulInstance(me);
        if (!instance || IsBotPlayer(player))
            return true;
        bool const heroic = DungeonKit::IsHeroicMap(me);
        uint32 const immolthar = SlotState(instance, BOSS_IMMOLTHAR);
        uint32 text = kTextLimiterReady;
        if (!heroic)
            text = kTextLimiterNormal;
        else if (instance->GetData(DATA_HARD_MODE_WEST))
            text = kTextLimiterSet;
        else if (immolthar == DungeonKit::State::InProgress || immolthar == DungeonKit::State::Done)
            text = kTextLimiterClosed;
        else if (!WestGateOpen(SlotState(instance, BOSS_PRINCE)))
            text = kTextLimiterPrince;
        ClearGossipMenuFor(player);
        if (text == kTextLimiterReady)
            AddGossipItemFor(player, kLimiterGossipMenu, kGossipOptionArm, GOSSIP_SENDER_MAIN, kLimiterGossipMenu);
        SendGossipMenuFor(player, text, me->GetGUID());
        return true;
    }

    bool GossipSelect(Player* player, uint32 /*menuId*/, uint32 gossipListId) override
    {
        if (!player)
            return true;
        uint32 const action = player->PlayerTalkClass->GetGossipOptionAction(gossipListId);
        ClearGossipMenuFor(player);
        CloseGossipMenuFor(player);
        if (action == kLimiterGossipMenu && DireMaulInstance(me))
            ArmHardMode(player, SECTION_WEST);
        return true;
    }
};

void AddSC_dire_maul_kit()
{
    RegisterDungeonReworkGameObjectAI(go_dm_fel_ripe_pod, DireMaulRework::kInstanceScriptName);
    RegisterDungeonReworkGameObjectAI(go_dm_arcane_limiter, DireMaulRework::kInstanceScriptName);
}
