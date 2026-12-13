/*
 * Razorfen Downs, the climb (KT-RFD, F66 and F67; HANDOFF §3.11 P9): The Long Cold's Cast Down. The pure rules are
 * RazorfenDownsClimbLogic.h (RazorfenDownsKit::ClimbTracker). Part of RazorfenDownsKit (one user: the hard mode);
 * include this header (RazorfenDownsKit.h may re-export it).
 *
 *   Climb   Begin: onWarn (the yell); `warnMs` later every living player on the owner's map in the fight (on his
 *           threat list; R-1-C m-2) is cast down to the landing (NearTeleportTo, its orientation; castDownSpell cast
 *           on each, triggered, for the look; onLand after each) and the owner's ArenaGuard is paused
 *           (kGuardPauseClimb, F67: no grip back up, no leash, no evade while the group is off the arena). A player
 *           in the air at that moment (falling or jumping) waits until it is down, at most tuning.airborneRetryMs
 *           (D6H request 2; it already counts as a climber). Each climber gains a `stackSpell` stack firstStackMs
 *           after landing, then every stackEveryMs, until it stands in the arrival region (its stacks removed:
 *           onArrive). The owner is out of reach until the first living player is within reachYd of him (onResume;
 *           with untargetableWhileOut he carries UNIT_FLAG_NOT_SELECTABLE until then, §7 #12). At that resume (once)
 *           the guard resumes, so he turns to that player (user #56 C), but its nobody-inside evade stays held until
 *           the climb ends (every climber arrived, died or left, or tuning.maxMs): then onEnd, exactly once, with
 *           Active() true until that tick. Stop (every exit) removes every stack, resumes the guard, lifts the evade
 *           hold and clears the flag, and never calls onEnd.
 *
 * Lambdas kept here capture guids only, never a Unit*.
 *
 *     RazorfenDownsKit::Climb _climb;                     // the boss AI's member (D6H)
 *     RazorfenDownsKit::ClimbSpec spec;
 *     spec.landing = Position(2398.0256f, 930.129f, 42.1578f, 0.047f);
 *     spec.arrival = kSummitArena; spec.stackSpell = SPELL_DEEPENING_COLD; spec.guard = &_arena;
 *     spec.onWarn = [this](Creature*) { Talk(SAY_CAST_DOWN); };
 *     _climb.Begin(me, spec);
 *     // UpdateAI: _climb.Update(me, diff);  Reset / JustDied / EnterEvadeMode: _climb.Stop(me);
 */

#ifndef MOD_DUNGEON_BOSSES_RAZORFEN_DOWNS_CLIMB_H
#define MOD_DUNGEON_BOSSES_RAZORFEN_DOWNS_CLIMB_H

#include "ArenaGuard.h"
#include "Define.h"
#include "DungeonKitArena.h"
#include "ObjectGuid.h"
#include "Position.h"
#include "RazorfenDownsClimbLogic.h"
#include <functional>
#include <string>
#include <vector>

class Creature;
class Player;

namespace RazorfenDownsKit
{
    struct ClimbSpec
    {
        Position landing;                       // every player lands here (its orientation kept)
        DungeonKit::Arena arrival;              // the summit: a climber inside it has arrived
        ClimbTuning tuning;
        uint32 stackSpell = 0;                  // Deepening Cold (0: no stacks; the clock still runs)
        uint32 castDownSpell = 0;               // the look cast on each player at the cast-down (0: none)
        DungeonKit::ArenaGuard* guard = nullptr;    // the owner's guard: paused from the cast-down to the end
        uint32 guardPauseReason = DungeonKit::kGuardPauseClimb;
        bool untargetableWhileOut = false;      // §7 #12: the owner unselectable while out of reach
        bool includeGameMasters = false;        // a GM with .gm on is never cast down (false)
        std::string logPrefix = "rfd climb";
        // Capture guids only.
        std::function<void(Creature* owner)> onWarn;                    // Begin (the yell)
        std::function<void(Creature* owner, Player* p)> onLand;         // after each teleport
        std::function<void(Creature* owner, Player* p)> onArrive;       // a climber reached the summit
        std::function<void(Creature* owner, Player* first)> onResume;   // back in reach (first: nullptr on the safety)
        std::function<void(Creature* owner, uint32 landed, uint32 arrived, bool timedOut)> onEnd;
    };

    class Climb
    {
    public:
        // The yell and the warning; false while a climb runs or with no owner.
        bool Begin(Creature* owner, ClimbSpec spec);
        void Update(Creature* owner, uint32 diff);
        // Every exit: stacks removed from every landed climber, the guard resumed, the owner selectable again.
        void Stop(Creature* owner);

        bool Active() const { return _tracker.Active(); }
        bool Warning() const { return _tracker.Phase() == ClimbPhase::Warning; }
        bool Climbing() const { return _tracker.Phase() == ClimbPhase::Climbing; }
        bool OutOfReach() const { return _tracker.OutOfReach(); }
        uint32 StacksOf(ObjectGuid player) const { return _tracker.Stacks(player.GetRawValue()); }
        ClimbTracker const& Tracker() const { return _tracker; }

    private:
        void CastDown(Creature* owner);
        // The queued cast-downs due now (D6H request 2); returns how many went.
        uint32 SendDue(Creature* owner, uint32 diff);
        // A climber (Counts) within reachYd of the owner and not waiting to be cast down.
        bool InReach(Creature* owner, Player* p) const;
        void ClearStacks(Creature* owner, ObjectGuid player);
        void SetOut(Creature* owner, bool out);
        void Finish(Creature* owner);

        ClimbSpec _spec;
        ClimbTracker _tracker;
        CastDownQueue _queue;
        bool _paused = false;
        bool _evadeHeld = false;    // the guard's nobody-inside evade, held from the resume to the end
        bool _setUnselectable = false;
    };
}

#endif
