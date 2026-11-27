/*
 * mod-dungeon-bosses, the shared dungeon kit (Uldaman WP-KT-U, handoff section 3.11, FACTS-FRAMEWORK F9, F10): a swap
 * rotation with a threat handover. The pure rules are DungeonKitSwapLogic.h (SwapClock).
 *
 *   SwapRotation    several creatures take turns at the front (the Lost Dwarves' LD1: one active on the tank, two
 *                   out back doing their specialty, a swap every 20 s, 15 s on heroic, order Olaf, Baelog, Eric). The
 *                   active member is aggressive; the out-back ones are passive (casts stopped, melee stopped) and
 *                   walk to their spot, still attackable and in combat. At each swap the newcomer takes over the
 *                   outgoing member's threat (HandOverThreat), the outgoing one's threat is set to 0 (its entries
 *                   kept, so it stays engaged), it takes the spot the newcomer left, and onSwap runs. onCall runs
 *                   callAhead before each swap (the "Your turn, Olaf!" yell). A swap is held while canSwap says no
 *                   (a cast to finish), at most maxHold, then goes ahead.
 *   HandOverThreat  the newcomer takes the outgoing unit's threat list: every fight player (anyone on either list or in
 *                   combat with either) is added at 0 threat first (the one-threat-entry rule, BRD LESSONS A5: a
 *                   unit with one entry evades when that entry dies or feigns), then the outgoing list's values are
 *                   copied (the newcomer's own threat reset first), so the tank keeps the newcomer without a taunt.
 *
 * Owned by one AI (a leader member, or the instance's controller): Start at the pull (after the members are engaged),
 * Update from that AI's UpdateAI (every tick, also while casting), Stop from Reset, JustDied and EnterEvadeMode. The
 * other members' AIs ask IsActive(me) before using their active kit or their out-back specialty, and must not chase
 * (no UpdateVictim-driven melee) while out back; the kit keeps them in the fight (every fight player at 0 threat, every
 * second). Callbacks run from the owner's Update, never from a registry callback; capture guids only.
 *
 *     DungeonKit::SwapRotation _swap;
 *     _swap.Start(me, { .members = { olaf, baelog, eric }, .outBack = { eastEnd, westEnd }, .period = 20000ms,
 *         .callAhead = 2000ms, .onCall = [](Creature* owner, Creature* outgoing, Creature* incoming) { ... },
 *         .onSwap = [](Creature* owner, Creature* incoming, Creature* outgoing, uint32 n) { ... },
 *         .dungeon = "uldaman-build", .boss = "dwarves" });
 */

#ifndef MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_SWAP_H
#define MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_SWAP_H

#include "Define.h"
#include "DungeonKitSwapLogic.h"
#include "Duration.h"
#include "ObjectGuid.h"
#include "Position.h"
#include <functional>
#include <optional>
#include <vector>

class Creature;

namespace DungeonKit
{
    struct HandOverOptions
    {
        bool resetFrom = true;          // the outgoing unit's threat set to 0 (entries kept: it stays engaged)
        bool attack = true;             // the newcomer attacks its top threat at once
    };

    // The newcomer `to` takes `from`'s threat list (see the header). Returns how many entries were copied (0: refused,
    // a null or dead unit, or units on two maps). Logs nothing; the caller does.
    uint32 HandOverThreat(Creature* from, Creature* to, HandOverOptions const& options = {});

    // Every player in the fight (alive, no GM, on either unit's threat list or in combat with either) added to `who`
    // at 0 threat, so `who` stays engaged. Returns how many were new.
    uint32 AddFightPlayersAtZero(Creature* who, Creature* fight);

    struct SwapRotationSpec
    {
        std::vector<ObjectGuid> members;    // the rotation order; members[0] is active at Start
        std::vector<Position> outBack;      // the out-back spots (members - 1 of them; a missing spot: stays put)
        Milliseconds period{ 20000 };       // LD1: 20 s, heroic 15 s
        Milliseconds first{ 0 };            // the first swap (0: one period)
        Milliseconds callAhead{ 0 };        // onCall this long before each swap (0: at the swap)
        Milliseconds maxHold{ 3000 };       // canSwap can hold a due swap this long, then it goes ahead
        bool handOverThreat = true;
        bool passiveOutBack = true;         // out back: casts and melee stopped, REACT_PASSIVE, walk to the spot
        // Where an out-back member stands, overriding outBack (Olaf beside the active dwarf): nullopt leaves it to the
        // script (the kit does not move it). Empty: outBack[spot].
        std::function<std::optional<Position>(Creature* member, uint8 spot)> spotOf;
        // false holds a due swap (the outgoing member is casting, a play is running). Empty: never held.
        std::function<bool(Creature* outgoing, Creature* incoming)> canSwap;
        std::function<void(Creature* owner, Creature* outgoing, Creature* incoming)> onCall;
        // After the handover and the moves. `n` counts swaps from 1.
        std::function<void(Creature* owner, Creature* incoming, Creature* outgoing, uint32 n)> onSwap;
        char const* dungeon = "kit";        // LogMechanic: "<dungeon> <boss> <name>-start|-call|-swap|-held|-stop"
        char const* boss = "swap";
        char const* name = "swap";
    };

    class SwapRotation
    {
    public:
        static uint32 constexpr kPointOutBack = 0x53574150;    // MovePoint id of the walk to the spot ("SWAP")
        static uint32 constexpr kKeepInFightMs = 1000;

        // Member 0 active (aggressive, attacking its top threat), the others out back. False (and inactive) with no
        // owner or fewer than two members found alive.
        bool Start(Creature* owner, SwapRotationSpec spec);
        // The clock, the call, the swap (held by canSwap up to maxHold), and the out-back members kept in the fight.
        void Update(Creature* owner, uint32 diff);
        // A swap now, due or not (an interrupt that breaks a turn). `incoming` empty: the next in the order. False when
        // no member could come in.
        bool SwapNow(Creature* owner, ObjectGuid incoming = ObjectGuid::Empty);
        // The period from the next wait on (heroic from the pull: pass it in the spec instead).
        void SetPeriod(Milliseconds period);
        // The next swap `delay` from now.
        void Delay(Milliseconds delay);
        // Ends the rotation; the members are left as they are (their own AIs reset them on a wipe).
        void Stop(Creature* owner);

        bool Active() const { return _active; }
        ObjectGuid ActiveMember() const;
        ObjectGuid NextMember() const;
        bool IsActive(ObjectGuid member) const { return _active && member == ActiveMember(); }
        bool IsOutBack(ObjectGuid member) const { return _active && IndexOf(member) >= 0 && member != ActiveMember(); }
        // The member's out-back spot index (SwapClock::kNoSpot: active, or not a member).
        uint8 SpotOf(ObjectGuid member) const;
        uint32 Swaps() const { return _clock.Swaps(); }
        uint32 LeftMs() const { return _clock.LeftMs(); }
        SwapClock const& Clock() const { return _clock; }
        std::vector<ObjectGuid> const& Members() const { return _spec.members; }

    private:
        int IndexOf(ObjectGuid member) const;
        Creature* Member(Creature* owner, uint8 i) const;
        // The first living member after the active one in the order (SwapClock::kNoSpot: none).
        uint8 PickIncoming(Creature* owner) const;
        bool DoSwap(Creature* owner, uint8 incoming, char const* why);
        void SendOutBack(Creature* owner, Creature* member, uint8 index);
        void BringIn(Creature* member);
        void KeepInFight(Creature* owner);

        SwapRotationSpec _spec;
        SwapClock _clock;
        uint32 _keepLeftMs = 0;
        bool _active = false;
    };
}

#endif
