/*
 * mod-dungeon-bosses, the shared dungeon kit (Sunken Temple KT-ST, handoff sections 3.4 and 3.11 P13, rule 146; F50,
 * FACTS-FRAMEWORK finding 7 "waking by touch"): a dreamer's phase-1 stand-in. A dreamer is a player in the dream phase
 * that an awake player cannot see or touch (MovingTouch takes creatures only), so each dreamer gets a sleeping body in
 * the waking world: a creature that follows them, untargetable and passive, in a MovingTouch set that only present,
 * awake players (humans only by default: bots never wake a dreamer, S:919) can touch. A touch wakes its dreamer through
 * the world (DreamWorld::Wake) and the stand-in goes. The pure rules (StandInMayTouch, StandInShouldSnap,
 * StandInKeeps) are DungeonKitDreamLogic.h. Not included by DungeonKit.h: include this header.
 *
 *   DreamStandIns   Start (the spec), Add (a dreamer gets a stand-in, at Enter or onEnter), Update (the follow, the
 *                   drop of stand-ins whose dreamer woke, died or left, then the touch poll; a touch is queued and the
 *                   wake runs after the poll, never inside MovingTouch's callback), Remove (one), Clear (every end
 *                   path: the stand-ins despawned, the set forgotten). A stand-in is JustSummoned-safe (rule 146,
 *                   RB-155): passive, rooted, not selectable or attackable, immune to players and creatures, and
 *                   out of any combat a BossAI owner's JustSummoned zoned it into. Its template should be faction 35
 *                   with the same flags (the kit sets them again at summon).
 *
 * Owned by the boss AI beside its DreamFight / DreamWorld; Update from UpdateAI (also while holding for a dream),
 * Clear from every end path (Reset, JustDied, EnterEvadeMode), before the world's ReleaseAll. Lambdas capture guids or
 * the owning AI only.
 *
 *     DungeonKit::DreamStandIns _standIns;                                        // Morphaz's member
 *     _standIns.Start(me, { .entry = NPC_SLEEPING_BODY, .wakeAs = DungeonKit::DreamWake::Script,
 *         .onWake = [this](Creature*, Player* waker, ObjectGuid dreamer) { ++_wakes; },
 *         .dungeon = SunkenTempleRework::kLogDungeon, .boss = "pair" });
 *     if (_dream.World().Enter(me, player) == DungeonKit::DreamEnter::Entered)
 *         _standIns.Add(me, player);                                              // Lucid Dreaming, each sleeper
 *     _standIns.Update(me, _dream.World(), diff);                                 // UpdateAI
 *     _standIns.Clear(me);                                                        // Reset / JustDied / evade
 */

#ifndef MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_DREAM_WAKE_H
#define MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_DREAM_WAKE_H

#include "Define.h"
#include "DungeonKitDreamLogic.h"
#include "DungeonKitTouch.h"
#include "ObjectGuid.h"
#include <functional>
#include <map>
#include <utility>
#include <vector>

class Creature;
class Player;

namespace DungeonKit
{
    class DreamWorld;

    struct StandInSpec
    {
        uint32 entry = 0;                   // the sleeping body's template (passive; the kit sets its flags)
        uint32 awakePhase = kAwakePhase;    // the waking world's phase
        bool mirrorLook = true;             // the stand-in takes its dreamer's display (their body asleep)
        bool sleep = true;                  // UNIT_STAND_STATE_SLEEP
        uint32 look = 0;                    // an aura the stand-in casts on itself at summon (0: none)
        float radius = 3.f;                 // the touch radius (2D), MovingTouch's
        float zBand = 6.f;
        float snapYd = 1.f;                 // it snaps to its dreamer once they are farther than this
        uint32 pollMs = 250;                // the follow and the touch poll
        bool humansOnly = true;             // S:919: bots never wake a dreamer
        // Who may touch besides the kit's rule (StandInMayTouch). Capture guids only.
        std::function<bool(Player* who)> eligible;
        DreamWake wakeAs = DreamWake::Script;   // the wake's reason (Job plays the clean wake look)
        // After the wake (the dreamer's aura is gone, the stand-in despawned). `dreamer` is the woken player's guid.
        // Capture guids or the owning AI only.
        std::function<void(Creature* owner, Player* waker, ObjectGuid dreamer)> onWake;
        char const* dungeon = "kit";        // LogMechanic: "<dungeon> <boss> stand-in-add|-drop|-wake ..."
        char const* boss = "dream";
    };

    class DreamStandIns
    {
    public:
        // The spec for this fight (at the pull). Forgets any earlier set (Clear first when one may be up).
        void Start(Creature* owner, StandInSpec spec);
        // `dreamer` gets a stand-in at their spot in the waking world. Null: refused (not started, no entry, the
        // dreamer not present, one already up for them, the summon failed: logged).
        Creature* Add(Creature* owner, Player* dreamer);
        // The dreamer's stand-in goes (despawned). False: none.
        bool Remove(Creature* owner, ObjectGuid dreamer);
        // The poll: each stand-in follows its dreamer (StandInShouldSnap), goes when its dreamer no longer dreams in
        // `world` or is not present (StandInKeeps), then the touches; each touch wakes its dreamer
        // (world.Wake(owner, dreamer, spec.wakeAs)) after the touch poll, then onWake.
        void Update(Creature* owner, DreamWorld& world, uint32 diff);
        // Every end path: every stand-in despawned, the set and the touch forgotten. Safe to call twice.
        void Clear(Creature* owner);

        bool Active() const { return _active; }
        std::size_t Count() const { return _byDreamer.size(); }
        ObjectGuid StandInOf(ObjectGuid dreamer) const;
        ObjectGuid DreamerOf(ObjectGuid standIn) const;
        uint32 Wakes() const { return _wakes; }

    private:
        void Drop(Creature* owner, ObjectGuid dreamer, char const* why);

        StandInSpec _spec;
        MovingTouch _touch;
        std::map<ObjectGuid, ObjectGuid> _byDreamer;                // dreamer -> stand-in
        std::vector<std::pair<ObjectGuid, ObjectGuid>> _touched;    // (stand-in, waker), queued by the touch poll
        uint32 _pollLeftMs = 0;
        uint32 _wakes = 0;
        bool _active = false;
    };
}

#endif
