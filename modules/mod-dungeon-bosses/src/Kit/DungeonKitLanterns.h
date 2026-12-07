/*
 * mod-dungeon-bosses, the shared dungeon kit: lights the group stands in (Stormwind Stockade WP KT-S, HANDOFF section
 * 3.11, section 7 #23 A, F53, F54; Bazil's hard mode Lights Out). The pure rules are DungeonKitLanternLogic.h. Include
 * this header (it includes DungeonKit.h).
 *
 *   LanternAssigner  lanterns on units (the living guards): each player is sent to a usable lantern (alive, not dark)
 *                    by one registry Stack per lantern whose carriers are the players sent there; the tank goes to
 *                    the lantern nearest the boss (so the boss stands in light, F54), the melee with him, the rest
 *                    stay put while their lantern holds, else the nearest with room. A lantern that dies or darkens
 *                    (Darken: the Flurry, 6 s) re-sends its players at the next update. The glow aura (optional) is
 *                    kept on the usable lanterns only.
 *
 * One truth for "lit" (KT-S brief: the assigner and BM-S's frontal protect list must agree): LitCondition() and
 * ProtectEntries() read the same shared cell the assigner's own picks use, refreshed on every poll (a dead guard or a
 * relit lantern shows within 250 ms) and at once on AddLantern, RemoveLantern and Darken, whose players are re-sent at
 * the next Update call. Lambdas capture that cell only, never a Unit* or `this`.
 */

#ifndef MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_LANTERNS_H
#define MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_LANTERNS_H

#include "BossMechanics.h"
#include "DungeonKit.h"
#include "DungeonKitLanternLogic.h"
#include "Duration.h"
#include "ObjectGuid.h"
#include "Position.h"
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <vector>

class Creature;
class Player;
class Unit;

namespace DungeonKit
{
    struct LanternAssignerSpec
    {
        float radius = kLanternRadiusYd;    // AddLantern's default (8 yd for Dextren's guards: pass it there)
        // The glow (VR: SV 90952 / 90953 states): kept on every usable lantern (Unit::AddAura) and off a dark or dead
        // one. 0: the script draws the light itself.
        uint32 litAura = 0;
        LanternRules rules;
        Milliseconds stackWarn{ 1500 };     // a Stack's outline before it is live (a re-sent player's walk)
        Milliseconds stackTick{ 1000 };     // the lasting Stack's pass (MissedStack: the failure ledger only)
        float zTolerance = 0.f;             // 0: the registry's default
        std::optional<BossMechanics::Color> color;
        uint32 tag = 0;
        // Extra registry options on every Stack (capture guids only).
        std::function<void(BossMechanics::MechanicRef&)> configure;
        // A player's lantern changed (empty guid: none usable). Run from Update.
        std::function<void(Player* player, ObjectGuid lantern)> onAssign;
    };

    // Owned by the encounter owner's AI (`owner`: Bazil; the Stacks are his, so his death ends them, rule 31). Arm at
    // Lights Out, AddLantern for every living guard, Update from UpdateAI, Disarm from Reset / JustDied /
    // EnterEvadeMode. The players are every living non-GM player on the owner's map; the tank is the role provider's
    // (the owner's victim), the melee BossMechanics::IsMeleeDamageDealer.
    //
    //     _lights.Arm(me, { .litAura = SPELL_LANTERN_5, .tag = TAG_LIGHTS });
    //     for (ObjectGuid g : _guards.Guards(kAnyTrio, GuardState::Free))
    //         if (Creature* c = me->GetMap()->GetCreature(g))
    //             _lights.AddLantern(me, c, _guards.TrioOf(g) == TRIO_DEXTREN ? kLanternWideRadiusYd : 0.f);
    //     Mechanic::EditDescriptor(me, [p = _lights.ProtectEntries()](Descriptor& d)
    //         { d.frontalProtects.insert(d.frontalProtects.end(), p.begin(), p.end()); });
    //     ... Flurry: for each lantern in the cone: _lights.Darken(me, lantern);
    class LanternAssigner
    {
    public:
        static uint32 constexpr kPollMs = 250;
        static Milliseconds constexpr kWholeFight{ 4 * 3600 * 1000 };  // the lasting Stacks' life (Disarm ends them)

        LanternAssigner();

        void Arm(Creature* owner, LanternAssignerSpec spec);
        bool Armed() const { return _armed; }
        // A lantern on `unit` (alive). radius 0: spec.radius. False: not armed, no unit, dead, already there.
        bool AddLantern(Creature* owner, Unit* unit, float radius = 0.f);
        void RemoveLantern(Creature* owner, ObjectGuid lantern);
        // Dark for `ms` (the Flurry: 6 s): unusable at once (LitCondition), its players re-sent at the next Update
        // call. False: not armed, unknown or dead.
        bool Darken(Creature* owner, ObjectGuid lantern, Milliseconds ms = Milliseconds(kLanternDarkMs));

        bool Usable(ObjectGuid lantern) const;
        // Clear air at a spot: the usable lantern whose light holds it (empty: dark there).
        ObjectGuid LightAt(Position const& at) const;
        bool InLight(Position const& at) const { return !LightAt(at).IsEmpty(); }
        ObjectGuid LanternOf(ObjectGuid player) const;
        std::vector<ObjectGuid> Lanterns() const;

        // True for a unit that is a usable lantern now (BM descriptor condition, judged on the unit).
        BossMechanics::Condition LitCondition() const;
        // One frontal protect entry per lantern known now (ForUnit, `when` = LitCondition): add them to the boss's
        // descriptor after the last AddLantern. A dark or dead lantern weighs nothing, so the tank never walks to
        // spare it. For lanterns added later, an entry-based FrontalProtectEntry(<guard entry>, weight, LitCondition())
        // covers them too.
        std::vector<BossMechanics::FrontalProtectEntry> ProtectEntries(
            float weight = BossMechanics::kFrontalProtectWeight) const;

        void Update(Creature* owner, uint32 diff);
        void Disarm(Creature* owner);

        LanternBook const& Book() const { return _book; }
        LanternMap const& Assignment() const { return _assign; }
        uint64 NowMs() const { return _clockMs; }

    private:
        struct Cell
        {
            std::set<uint64> usable;
        };

        struct StackEntry
        {
            BossMechanics::MechanicHandle handle;
            std::vector<LanternKey> carriers;
        };

        void Poll(Creature* owner);
        void Reassign(Creature* owner);
        void Register(Creature* owner, LanternKey lantern, std::vector<LanternKey> const& carriers);
        void Unregister(Creature* owner, LanternKey lantern);
        void SyncGlow(Creature* owner);
        void Publish();

        LanternAssignerSpec _spec;
        LanternBook _book;
        LanternMap _assign;
        std::map<LanternKey, StackEntry> _stacks;
        std::shared_ptr<Cell> _cell;
        uint64 _clockMs = 0;
        uint32 _pollMs = 0;
        bool _armed = false;
        bool _dirty = false;    // a lantern added, removed or darkened: assign at the next Update call
    };
}

#endif
