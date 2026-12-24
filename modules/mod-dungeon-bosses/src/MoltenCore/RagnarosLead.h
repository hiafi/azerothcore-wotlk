/*
 * mod-dungeon-bosses, Molten Core: a Living Meteor's run and, for a hunted bot, its lead in front of a trap (HANDOFF
 * section 7 #29 A; the rule is MeteorLead in RagnarosLogic.h). One code for boss_ragnaros_rework.cpp and for its drill
 * (DrillMoltenCoreBosses.cpp).
 *
 * A bot that is led has a Spot of its own instead of the run from the meteor: the run is started again without its Flee
 * circle, on the same player, and again with it when the lead ends. A person is never led: the run is what it was.
 * Mirrored stock code (AGENTS.md credit rule): none.
 */

#ifndef MOD_DUNGEON_BOSSES_MOLTEN_CORE_RAGNAROS_LEAD_H
#define MOD_DUNGEON_BOSSES_MOLTEN_CORE_RAGNAROS_LEAD_H

#include "BossMechanics.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "MoltenCoreKit.h"
#include "MoltenCoreShared.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "RagnarosLogic.h"
#include <algorithm>
#include <functional>
#include <optional>
#include <unordered_map>
#include <utility>
#include <vector>

namespace McRagnaros
{
    using MeteorTouched = std::function<void(Creature* chaser, Unit* target)>;

    // `fleeYd` 0: its bot is led.
    inline MoltenCoreKit::RunnerSpec MeteorRun(float fleeYd, std::uint32_t markAura, MeteorTouched touched)
    {
        MoltenCoreKit::RunnerSpec spec;
        spec.chase.speed = Tune::kMeteorSpeed;
        spec.chase.honorSlows = false;
        spec.chase.reach = Tune::kMeteorReachYd;
        spec.chase.pauseOnControl = Milliseconds(0);
        spec.chase.endOnArrive = true;
        spec.chase.fixate = false;
        spec.fleeYd = fleeYd;
        spec.markAura = markAura;
        spec.tag = TAG_METEOR;
        spec.onArrive = std::move(touched);
        return spec;
    }

    // One meteor's. Update after the run's own, while it hunts; Drop when the meteor is gone, resting or thrown.
    class LedMeteor
    {
    public:
        struct Scene
        {
            bool allowed = false;               // nothing is about to burn, and the hunted one is free to walk
            std::uint32_t landsInMs = kNever;   // the next Wrath's throws
            std::vector<TrapSpot> traps;        // the armed ones
            std::uint32_t barred = 0;           // the one no meteor may be led to
            std::uint32_t markAura = 0;
            BossMechanics::SpotBounds bounds;
            MeteorTouched touched;
            std::function<bool(Vec2)> dry;      // the drill's laid lava; unset: the map's own ground says it all
        };

        bool Active() const { return _lead.Active(); }
        std::uint32_t Trap() const { return _lead.Active() ? _lead.Plan().trap : 0; }

        // What it did, for the log.
        MeteorLead::Step Update(Creature* him, Creature* body, MoltenCoreKit::FixatedRunner& run, Scene const& scene,
            std::vector<Player*> const& raid)
        {
            Player* const prey = run.Active() ? ObjectAccessor::GetPlayer(*him, run.Target()) : nullptr;
            std::optional<LeadView> view;
            if (scene.allowed && prey && prey->IsAlive() && MoltenCoreKit::IsBotPlayer(prey))
            {
                view.emplace();
                view->boss = DungeonKit::PlaneOf(him);
                view->meteor = DungeonKit::PlaneOf(body);
                view->prey = DungeonKit::PlaneOf(prey);
                view->landsInMs = scene.landsInMs;
                view->traps = scene.traps;
                view->barred = scene.barred;
                for (Player* p : raid)
                    if (p != prey)
                        view->others.push_back(DungeonKit::PlaneOf(p));
            }
            bool const led = _lead.Active();
            MeteorLead::Step const step = _lead.Update(view, [prey, &scene](Vec2 from, Vec2 to)
            {
                return DryAllTheWay(prey, from, to, scene.dry);
            });
            if (step == MeteorLead::Step::Go)
            {
                Mechanic::Cancel(him, _spot);
                // The meteor stays on its player; only the circle the bot runs from goes.
                if (!led && !run.Start(him, body, prey, MeteorRun(0.f, scene.markAura, scene.touched)))
                {
                    _lead.Reset();
                    return MeteorLead::Step::None;
                }
                Vec2 const at = _lead.Plan().wait;
                Position spot(at.x, at.y, prey->GetPositionZ(), 0.f);
                prey->UpdateGroundPositionZ(at.x, at.y, spot.m_positionZ);
                std::unordered_map<ObjectGuid, Position> const spots{ { prey->GetGUID(), spot } };
                _spot = Mechanic::Spot(him, spots, Milliseconds(scene.landsInMs), Tune::kLeadSpotYd).NoTelegraph()
                    .Within(scene.bounds).Handle();
            }
            else if (step == MeteorLead::Step::Stop)
            {
                Mechanic::Cancel(him, _spot);
                _spot = {};
                if (prey && prey->IsAlive())
                    run.Start(him, body, prey, MeteorRun(Tune::kMeteorFleeYd, scene.markAura, scene.touched));
            }
            return step;
        }

        void Drop(Creature* him)
        {
            _lead.Reset();
            Mechanic::Cancel(him, _spot);
            _spot = {};
        }

    private:
        static bool DryAllTheWay(Player* walker, Vec2 from, Vec2 to, std::function<bool(Vec2)> const& laid)
        {
            float const yd = DungeonKit::Distance(from, to);
            float const bearing = DungeonKit::BearingTo(from, to);
            for (float at = std::min(yd, 3.f); ; at = std::min(yd, at + 3.f))
            {
                Vec2 const p = DungeonKit::Advance(from, bearing, at);
                if (laid && !laid(p))
                    return false;
                Position const spot(p.x, p.y, walker->GetPositionZ(), 0.f);
                std::optional<Position> const dry = Mechanic::DryFloorNear(walker, spot, 2.f, 0.f);
                if (!dry)
                    return false;
                if (at >= yd)
                    return true;
            }
        }

        MeteorLead _lead;
        BossMechanics::MechanicHandle _spot;
    };
}

#endif
