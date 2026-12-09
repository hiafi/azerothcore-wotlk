/*
 * mod-dungeon-bosses, Wailing Caverns: the skeleton's engine glue (WailingCavernsKit.h), the instance side of the fang
 * lords' dream and Fragment contract (FangLordDream.h) and the awakening's helpers (NaralexAwakening.h); the job object
 * go_wc_dwell_object (WP-S0; handoff section 3.2 items 2, 3, 8 and 9). Every helper reads or writes the instance
 * through its data ids (WailingCavernsRework.h WailingCavernsData): the instance keeps the state (rule 39).
 */

#include "WailingCavernsKit.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitObjectJobs.h"
#include "FangLordDream.h"
#include "InstanceScript.h"
#include "Log.h"
#include "Map.h"
#include "NaralexAwakening.h"
#include "Player.h"
#include "Random.h"
#include "ScriptedCreature.h"
#include "StringFormat.h"
#include "WorldSession.h"
#include <cmath>
#include <utility>
#include <vector>

using namespace WailingCavernsRework;

namespace
{
    char constexpr kLog[] = "module.dungeonbosses";
    float constexpr kFragmentClearanceYd = 2.f;
    float constexpr kFragmentFloorDeltaYd = 6.f;    // the spot's floor within this of the arrival's
    float constexpr kFragmentStepYd = 1.5f;         // a clearance probe's floor within this of the spot's

    // The floor under (x, y) near `z` in `phaseMask`, or nullopt.
    std::optional<float> FloorAt(Map* map, uint32 phaseMask, float x, float y, float z)
    {
        float const h = map->GetHeight(phaseMask, x, y, z + 3.f, true);
        if (h <= INVALID_HEIGHT || std::fabs(h - z) > kFragmentFloorDeltaYd)
            return std::nullopt;
        return h;
    }
}

namespace WailingCavernsRework
{
    // ----------------------------------------------------------------------------------------------------------------
    // WailingCavernsKit.h
    // ----------------------------------------------------------------------------------------------------------------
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
                    break;      // no frame rooms here; a WP's frame box cuts its own bounds
            }
        }
        return bounds;
    }

    BossMechanics::SpotBounds FloorBounds(uint32 slot)
    {
        return BoundsOf(ArenaFor(slot));
    }

    InstanceScript* WailingInstance(WorldObject const* o)
    {
        if (!o || o->GetMapId() != kMapWailingCaverns || !InstanceHasScript(o, kInstanceScriptName))
            return nullptr;
        return o->GetInstanceScript();
    }

    uint32 SlotState(InstanceScript const* instance, uint32 slot)
    {
        if (!instance || slot >= kBossCount)
            return DungeonKit::State::NotStarted;
        return SettledSlotState(uint32(instance->GetBossState(slot)));
    }

    DungeonKit::PickRule RandomPlayerRule(float maxRange)
    {
        DungeonKit::PickRule rule;
        rule.nonTank = false;       // s7 #30 h A: the tank is a random player unless the spec says otherwise
        rule.maxRange = maxRange;
        return rule;
    }

    Player* RandomPlayer(Creature* me, float maxRange)
    {
        return me ? DungeonKit::PickPlayer(me, RandomPlayerRule(maxRange)) : nullptr;
    }

    bool IsBotPlayer(Player const* player)
    {
        WorldSession* session = player ? player->GetSession() : nullptr;
        return !session || session->IsSocketClosed();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // FangLordDream.h
    // ----------------------------------------------------------------------------------------------------------------
    DreamPlan const* DreamPlanOf(uint32 lord)
    {
        return lord < kLordCount ? &kDreamPlans[lord] : nullptr;
    }

    DreamPlanNow DreamPlanFor(WorldObject const* me, uint32 lord)
    {
        DreamPlan const& plan = lord < kLordCount ? kDreamPlans[lord] : kMutanusDreamPlan;
        bool const heroic = DungeonKit::IsHeroicMap(me);
        DreamPlanNow now;
        now.lord = lord < kLordCount ? lord : kLordCount;
        now.portalEntry = lord < kLordCount ? uint32(GO_DREAM_PORTAL) : uint32(GO_NIGHTMARE_PORTAL);
        float z = plan.portal.z;
        if (me && me->GetMap())
            if (std::optional<float> const floor = FloorAt(me->GetMap(), kPhaseAwake, plan.portal.x, plan.portal.y,
                plan.portal.z))
                z = *floor;
        now.portal = Position(plan.portal.x, plan.portal.y, z, plan.portal.o);
        now.places = plan.places(heroic);
        now.openMs = plan.openMs;
        now.dreamLimitMs = plan.dreamLimitMs(heroic);
        now.firstMs = plan.firstMs(heroic);
        now.everyMs = plan.everyMs;
        now.fragment = lord < kLordCount && FragmentDue(me, lord);
        return now;
    }

    std::optional<uint32> LordOfEntry(uint32 entry)
    {
        switch (entry)
        {
            case NPC_ANACONDRA:
                return uint32(LORD_ANACONDRA);
            case NPC_COBRAHN:
                return uint32(LORD_COBRAHN);
            case NPC_PYTHAS:
                return uint32(LORD_PYTHAS);
            case NPC_SERPENTIS:
                return uint32(LORD_SERPENTIS);
            default:
                return std::nullopt;
        }
    }

    uint32 DreamLook(WorldObject const* any)
    {
        InstanceScript const* instance = WailingInstance(any);
        uint32 const look = instance ? instance->GetData(DATA_DREAM_LOOK) : 0;
        return look < kDreamLookCount ? look : 0;
    }

    bool FragmentDue(WorldObject const* any, uint32 lord)
    {
        InstanceScript const* instance = WailingInstance(any);
        return instance && lord < kLordCount && instance->GetData(DATA_FRAGMENT_HEALTH_BASE + lord) > 0;
    }

    uint32 FragmentHealth(WorldObject const* any, uint32 lord)
    {
        InstanceScript const* instance = WailingInstance(any);
        return instance && lord < kLordCount ? instance->GetData(DATA_FRAGMENT_HEALTH_BASE + lord) : 0;
    }

    uint32 FragmentCount(WorldObject const* any)
    {
        InstanceScript const* instance = WailingInstance(any);
        return instance ? instance->GetData(DATA_FRAGMENT_COUNT) : 0;
    }

    void ReportFragment(WorldObject const* reporter, uint32 lord, uint32 healthLeft)
    {
        InstanceScript* instance = WailingInstance(reporter);
        if (!instance || lord >= kLordCount)
        {
            LOG_ERROR(kLog, "{} fragment report refused: no Wailing Caverns instance or lord {}", kLogDungeon, lord);
            return;
        }
        instance->SetData(DATA_FRAGMENT_HEALTH_BASE + lord, healthLeft);
    }

    Position FragmentSpot(Map* map, uint32 lord, Position const& arrival)
    {
        if (!map || lord >= kLordCount)
            return arrival;
        Arena const room = ArenaFor(kLordSlot[lord]);
        Vec2 const from{ arrival.GetPositionX(), arrival.GetPositionY() };
        uint32 const start = urand(0, kFragmentBearings - 1);      // rule 82, RB-103: a uniform start
        for (uint32 i = 0; i < kFragmentBearings; ++i)
        {
            Vec2 const p = FragmentCandidate(from, start + i);
            std::optional<float> const z = FloorAt(map, kPhaseBoth, p.x, p.y, arrival.GetPositionZ());
            if (!z || !room.Contains(p, *z))
                continue;
            bool clear = true;
            for (uint32 k = 0; k < 4 && clear; ++k)
            {
                float const a = float(k) * 1.5707963f;
                std::optional<float> const probe = FloorAt(map, kPhaseBoth, p.x + std::cos(a) * kFragmentClearanceYd,
                    p.y + std::sin(a) * kFragmentClearanceYd, *z);
                clear = probe && std::fabs(*probe - *z) <= kFragmentStepYd;
            }
            if (!clear)
                continue;
            float const facing = std::atan2(from.y - p.y, from.x - p.x);
            return Position(p.x, p.y, *z, facing);
        }
        DungeonKit::LogMechanic(kLogDungeon, kLordKeys[lord], "fragment", "no floor at 15 yd: placed at the arrival");
        return arrival;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // NaralexAwakening.h
    // ----------------------------------------------------------------------------------------------------------------
    uint32 AwakeningStateOf(WorldObject const* any)
    {
        InstanceScript const* instance = WailingInstance(any);
        return instance ? instance->GetData(DATA_AWAKENING) : uint32(AWAKE_IDLE);
    }

    bool SetAwakeningState(WorldObject const* any, uint32 to, char const* why)
    {
        InstanceScript* instance = WailingInstance(any);
        if (!instance)
            return false;
        uint32 const from = instance->GetData(DATA_AWAKENING);
        instance->SetData(DATA_AWAKENING, to);
        bool const taken = instance->GetData(DATA_AWAKENING) == to;
        DungeonKit::LogMechanic(kLogDungeon, "awakening", "set", Acore::StringFormat("{}->{} why={} taken={}",
            from < kAwakeningStateCount ? kAwakeningNames[from] : "?",
            to < kAwakeningStateCount ? kAwakeningNames[to] : "?", why ? why : "", taken ? 1 : 0));
        return taken;
    }

    Creature* FindDisciple(WorldObject const* any)
    {
        InstanceScript* instance = WailingInstance(any);
        return instance ? instance->GetCreature(kGuidDisciple) : nullptr;
    }

    Creature* FindNaralex(WorldObject const* any)
    {
        InstanceScript* instance = WailingInstance(any);
        return instance ? instance->GetCreature(kGuidNaralex) : nullptr;
    }

    uint32 DiscipleMenuFor(WorldObject const* any)
    {
        return DiscipleMenu(AwakeningStateOf(any));
    }

    bool PlainWakeOfferedNow(WorldObject const* any)
    {
        InstanceScript const* instance = WailingInstance(any);
        return instance && PlainWakeOffered(instance->GetData(DATA_AWAKENING), instance->GetData(DATA_HARD_MODE),
            instance->GetData(DATA_HARD_MODE_OFFERED) != 0);
    }

    bool HardModeOfferedNow(WorldObject const* any)
    {
        InstanceScript const* instance = WailingInstance(any);
        return instance && instance->GetData(DATA_HARD_MODE_OFFERED) != 0;
    }

    bool ArmHardModeAt(Player* player, Creature* disciple)
    {
        InstanceScript* instance = WailingInstance(disciple ? static_cast<WorldObject const*>(disciple) : player);
        if (!instance || !player)
            return false;
        if (IsBotPlayer(player) || player->IsInCombat())
        {
            DungeonKit::LogMechanic(kLogDungeon, "mutanus", "hardmode-refused", Acore::StringFormat(
                "player={} bot={} combat={}", player->GetName(), IsBotPlayer(player) ? 1 : 0,
                player->IsInCombat() ? 1 : 0));
            return false;
        }
        instance->SetData(DATA_HARD_MODE_ARM, 1);
        return instance->GetData(DATA_HARD_MODE) != 0;
    }

    void SendMutanusVerdict(Creature* mutanus, bool armed)
    {
        if (InstanceScript* instance = WailingInstance(mutanus))
            instance->SetData(DATA_HARD_MODE_VERDICT, armed ? kVerdictArmed : kVerdictPlain);
    }

    bool IsHardModePull(WorldObject const* any)
    {
        InstanceScript const* instance = WailingInstance(any);
        return instance && HardModeArmed(DungeonKit::IsHeroicMap(any), instance->GetData(DATA_HARD_MODE),
            instance->GetData(DATA_HARD_MODE_VERDICT));
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// go_wc_dwell_object (kDwellObjectScript): the dungeon's job object (the Dream Portals 301540 / 301541, and any boss
// WP's rod or thorn GO with this ScriptName). A human's use casts the open job's spell; with no job open it does
// nothing. KT-WC's portal config and the boss WPs arm it through DungeonKit::ObjectJobs.
// ---------------------------------------------------------------------------------------------------------------------
struct go_wc_dwell_object : public DungeonKit::JobObjectAI
{
    explicit go_wc_dwell_object(GameObject* go) : DungeonKit::JobObjectAI(go) { }
};

void AddSC_wailing_caverns_kit()
{
    RegisterDungeonReworkGameObjectAI(go_wc_dwell_object, WailingCavernsRework::kInstanceScriptName);
    DungeonKit::AddSC_dungeon_kit_dream();      // the dream sweeps and the Fragment's AI (KT-WC)
}
