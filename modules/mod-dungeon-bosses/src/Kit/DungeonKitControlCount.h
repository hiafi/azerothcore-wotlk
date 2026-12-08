/*
 * mod-dungeon-bosses, the shared dungeon kit (Dire Maul WP-KT-DM, handoff section 3.11, F62): a boss that counts the
 * controls landed on it by kind and lets each kind work in full, then for less, then not at all (Guard Fengus's Shrug
 * It Off, N GF3: per chase, slows, roots, stuns and knockbacks at 100%, 50%, 0% with at most 4 s; the taunt 3 s, 1.5 s,
 * none; Da Court reuses his chase, HM6/HM7). The pure rules are DungeonKitControlCountLogic.h.
 *
 * Call OnSpellHit from the boss AI's SpellHit (the spell already landed: its aura is on the boss with the duration
 * the core gave it). A spell's kinds come from mod-boss-mechanics' BossMechanics::ControlKindsOf (BM-D2, F61), the
 * same classification the bots' control picker uses, so the boss counts exactly what the bots think they spend. Every
 * kind a spell carries counts (Typhoon: a knockback and a daze). Only player-side casters count (players, their pets
 * and totems).
 *
 * What the counter does by itself:
 *   - the aura kinds (slow, root, stun, taunt): the spell's aura from that caster is cut to the verdict's duration,
 *     or removed when the kind is shrugged (DungeonKit::ShortenAura);
 *   - a knockback: the core does not push a dungeon or world boss (Spell::EffectKnockBack voids it; a giant or a
 *     knockback-immune creature too), so the counter pushes him itself at the verdict's percent of the spell's own
 *     speeds (BM-D2 report Q1: pair it with ControlEntry::KnockbackByScript()). A unit the core already pushed is
 *     left as it is (a push cannot be shortened: logged);
 *   - the bots: after every change, mod-boss-mechanics' ControlEntry worth of the counted unit (Desc::SetControlWorth
 *     inside Mechanic::EditDescriptor) follows the count for the kinds in `syncKinds`, so `boss control` spends only
 *     the fresh kinds and a HoldEntry::Controls(...).FreshOnly() hands the spent ones back to the rotations.
 * What it leaves to the boss script (onUse): the taunt's turn on the taunter (the verdict's tauntMs; a chaser that is
 * taunt immune still gets SpellHit), the "Dat not work twice!" yell on a shrug, and NewChase at each new mark.
 *
 *     DungeonKit::ControlCounter _shrug;
 *     _shrug.Arm(me, DireMaulRework::ShrugItOff(NPC_FENGUS, [this](Unit* caster, DungeonKit::ControlVerdict const& v)
 *         { if (v.tauntMs) TurnOn(caster, v.tauntMs); if (v.AnyShrugged()) Talk(SAY_SHRUG); }));
 *     void SpellHit(Unit* caster, SpellInfo const* spell) override { _shrug.OnSpellHit(me, caster, spell); }
 *     // a new chase: _shrug.NewChase(me);
 */

#ifndef MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_CONTROL_COUNT_H
#define MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_CONTROL_COUNT_H

#include "Define.h"
#include "DungeonKitControlCountLogic.h"
#include <functional>
#include <optional>

class Creature;
class SpellInfo;
class Unit;

namespace DungeonKit
{
    struct ControlCounterSpec
    {
        ControlCountRule rule;
        // The unit's ControlEntry in the owner's descriptor (mod-boss-mechanics): by `guid` when not 0, else by
        // `entry`. Both 0: no sync (the script tells the bots itself).
        uint32 entry = 0;
        uint64 guid = 0;
        uint8 syncKinds = kControlKindAll;      // the kinds whose worth the counter writes (an entry without the taunt:
                                                // leave it out here too, or the bots would start taunting)
        bool scriptKnockback = true;            // push by script where the core voids the push (see above)
        // After the cut and the push. Capture guids only.
        std::function<void(Unit* caster, ControlVerdict const& verdict)> onUse;
        char const* dungeon = "kit";            // LogMechanic: "<dungeon> <boss> control ..."
        char const* boss = "control";
    };

    class ControlCounter
    {
    public:
        // Counts from fresh (a pull); syncs the worth. Call after the descriptor holding the ControlEntry is
        // described.
        void Arm(Creature* owner, ControlCounterSpec spec);
        void Disarm() { _armed = false; }
        bool Armed() const { return _armed; }

        // A new chase (a new mark): every kind fresh again, the worth synced.
        void NewChase(Creature* owner);

        // From the boss AI's SpellHit. nullopt: not counted (not armed, not a control, not a player-side caster).
        std::optional<ControlVerdict> OnSpellHit(Creature* owner, Unit* caster, SpellInfo const* spell);

        ControlCount const& Count() const { return _count; }
        ControlCounterSpec const& Spec() const { return _spec; }

        // Writes the current worth of `syncKinds` into the owner's ControlEntry (Arm, NewChase and OnSpellHit do).
        void SyncWorth(Creature* owner) const;

    private:
        // The push the core skipped, at `pct` percent of the spell's speeds, away from `caster`.
        void PushByScript(Creature* owner, Unit* caster, SpellInfo const* spell, uint8 pct) const;

        ControlCounterSpec _spec;
        ControlCount _count;
        bool _armed = false;
    };
}

#endif
