/*
 * mod-dungeon-bosses, Dire Maul: the henchmen's moves for Da Court (handoff section 3.2 item 10, section 3.5 D10 to
 * D14 and D15H; N 1426-1570 HM6 to HM15). The contract only: each henchman WP (D10 Mol'dar, D11 Kreeg, D12 Fengus,
 * D13 Slip'kik, D14 Kromcrush) exports its moves by registering a function here from its AddSC_; D15H (Da Court,
 * gordok_hard_mode.cpp) runs them with an owner it chooses (the henchman at his post around the challenge circle, or
 * a stand-in). The registry itself is S0's (DireMaulKit.cpp); after S0 reports, this file is the orchestrator's.
 *
 * Rules (section 3.5):
 *   - A move is owner-parameterized: it casts, registers and summons through `args.owner` only (the registry owner of
 *     its BM shapes, rule 31), never through a unit it looks up itself, and reads no other wing's state (ruling 12).
 *   - A move starts its shapes and returns how long it runs (ms) so D15H can time the next beat; it never blocks. It
 *     cleans up after itself (its registry handles and summons die with the owner's fight: track them on the owner's
 *     fight, which D15H passes in `args.track`).
 *   - `args.hardMode` is always true from D15H; a henchman's own fight may call its move with false (normal or heroic
 *     values) so both share one body.
 *   - Targets: `args.targets` is the beat's chosen players (empty: the move picks by its own rule, e.g. the farthest
 *     player for Mol'dar's lane, HM8); `args.anchor` is the challenge circle's center on Da Court (836, 483) or the
 *     henchman's own spot.
 *   - A move with no registered body is skipped by RunHenchmanMove (returns 0 and logs once): D15H keeps working while
 *     a henchman WP is still in flight.
 *
 * The moves (one id each; a WP may register more under new ids by a shared-file request):
 *   MOVE_MOLDAR_LANE         D10 Shield Charge lanes through the farthest player (HM8)
 *   MOVE_MOLDAR_DOOR         D10 the Door's full-circle Stomp with the rear safe cone (HM10)
 *   MOVE_KREEG_ROUND         D11 the throw, the five mugs, the Whirlwind along a shown path (HM12)
 *   MOVE_FENGUS_CHASE        D12 the chase of four players, 5 s each (HM6)
 *   MOVE_FENGUS_WHIRLWIND    D12 the Whirlwind around him (HM7)
 *   MOVE_SLIPKIK_WEB         D13 the web: three trapped triangles, sprung on the last beat (HM11)
 *   MOVE_KROMCRUSH_ORDERS    D14 the Reavers' orders, Again / Backwards (HM14, HM15; CalledCombination)
 */

#ifndef MOD_DUNGEON_BOSSES_DIRE_MAUL_HENCHMAN_MOVES_H
#define MOD_DUNGEON_BOSSES_DIRE_MAUL_HENCHMAN_MOVES_H

#include "BossMechanics.h"
#include "Define.h"
#include "ObjectGuid.h"
#include "Position.h"
#include <functional>
#include <vector>

class Creature;

namespace DireMaulHenchmen
{
    enum HenchmanMove : uint32
    {
        MOVE_MOLDAR_LANE        = 0,
        MOVE_MOLDAR_DOOR        = 1,
        MOVE_KREEG_ROUND        = 2,
        MOVE_FENGUS_CHASE       = 3,
        MOVE_FENGUS_WHIRLWIND   = 4,
        MOVE_SLIPKIK_WEB        = 5,
        MOVE_KROMCRUSH_ORDERS   = 6,
    };
    uint32 constexpr kHenchmanMoveCount = 7;

    struct HenchmanMoveArgs
    {
        Creature* owner = nullptr;                  // casts, registers and summons; never null when a move runs
        Position anchor;                            // the circle's center on Da Court, or the henchman's own spot
        std::vector<ObjectGuid> targets;            // the beat's players (empty: the move picks)
        uint32 beat = 0;                            // the beat's number inside its round (Again / Backwards replays)
        bool hardMode = true;
        std::function<void(BossMechanics::MechanicHandle)> track;  // the owner fight's handle tracker (may be empty)
    };

    // Returns the move's running time in ms (0: nothing started).
    using HenchmanMoveFn = std::function<uint32(HenchmanMoveArgs const&)>;

    // From the henchman WP's AddSC_ (once per move id; a second registration replaces the first and logs it).
    void RegisterHenchmanMove(HenchmanMove move, HenchmanMoveFn fn);
    bool HasHenchmanMove(HenchmanMove move);
    // From D15H (or a henchman's own fight): runs the registered body; 0 and one log line when none is registered or
    // the owner is missing.
    uint32 RunHenchmanMove(HenchmanMove move, HenchmanMoveArgs const& args);
}

// D12 Fengus's Da Court hooks (boss_guard_fengus_rework.cpp): the court owner's AI forwards SpellHit to
// FengusCourtSpellHit so Shrug It Off counts and pushes; FengusCourtCancel(owner) ends a run early (a wipe, the round's
// end). The owner must be hostile to players during the round (the yielded Fengus is faction 35).
class SpellInfo;
class Unit;
void FengusCourtSpellHit(Creature* owner, Unit* caster, SpellInfo const* spell);
void FengusCourtCancel(Creature* owner);
// D13 Slip'kik's Da Court hook (slipkik_court_move.cpp): ends a web run early (a wipe, the round's end).
void SlipkikCourtCancel(Creature* owner);
// D14 Kromcrush's Da Court hook (kromcrush_court_move.cpp): ends an orders run early (a wipe, the round's end).
void KromcrushCourtCancel(Creature* owner);

#endif
