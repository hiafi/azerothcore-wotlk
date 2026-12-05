/*
 * mod-dungeon-bosses, the shared dungeon kit (Zul'Gurub WP KT-R, HANDOFF section 3.2.1, F17): spirit form. While a
 * boss arms it, a lethal hit on a player of its instance is caught (the player keeps 1 health and is never dead, so
 * nothing releases or loses buffs), the player becomes a ghost (the ghost aura and the ghost look), is sent to a spot,
 * and is raised at full health on reaching a target unit (a chained spirit, which is then spent). Mandokir's heroic
 * spirit run (SPEC MK14, ruling 112, section 7 #25 A). Pure state: DungeonKitRaidLogic.h SpiritBook.
 *
 *   catch     a global UnitScript OnDamage hook (AddSC_dungeon_kit_raid, registered by the loader): only players,
 *             only on a map with an armed catcher, only a hit at or past the player's health (DealDamage paths: melee,
 *             spells, periodic, instakill effects (Spell::EffectInstaKill deals the target's health through
 *             DealDamage), environment and falls). A direct Unit::Kill (a script's Kill, `.die`, the expiry below) is
 *             NOT caught: a boss that must leave a ghost kills through DealDamage, never Unit::Kill (R-FW m7). A ghost
 *             takes no damage at all. A catch needs a free target (targets left > ghosts running): with every spirit
 *             spent or reserved, a death is a death.
 *   ghost     the ghost aura (data, `ghostAura`) and the look (`displayId`, default 16031 = the Spirit of Redemption
 *             model, reasserted each poll) on at once, the teleport to `entry` at the next poll (250 ms)
 *   raise     a ghost within `raiseRadiusYd` (3D) of a target: the ghost state off, full health, the target spent
 *             (onRaised: the boss despawns or marks it)
 *   expire    a ghost running longer than `maxGhostMs` (0: never) dies for real (Unit::Kill, so it is not caught again)
 *   end       Disarm (the boss's OnFightEnd, every path) restores every ghost alive where it stands; the destructor
 *             unregisters without touching players
 *
 * The ghost aura (D6 mints it in its slice): pacify and silence (MOD_PACIFY_SILENCE), unattackable (MOD_UNATTACKABLE)
 * and damage immunity, no duration or one longer than maxGhostMs, removed on logout. It must NOT carry
 * SPELL_AURA_SPIRIT_OF_REDEMPTION (176) nor shapeshift form 32 (FORM_SPIRITOFREDEMPTION): the form auto-casts 27795,
 * whose aura 176 kills the player when it is removed (AuraEffect::HandleSpiritOfRedemption: "die at aura end";
 * 27795 is stock, not overridden live). The look therefore comes from SetDisplayId, not the form.
 *
 *     DungeonKit::SpiritForm _spirits;                             // a member of the boss
 *     // heroic pull:
 *     DungeonKit::SpiritFormSpec spec; spec.dungeon = "zg"; spec.key = "mandokir"; spec.ghostAura = SPELL_GHOST;
 *     spec.entry = kRoomEntry;
 *     _spirits.onCaught = [this](Player* p) { PayExperience(kDeathXp); };
 *     _spirits.onRaised = [this](Player* p, Creature* spirit) { SpendSpirit(spirit); };
 *     _spirits.Arm(me, spec, UnspentSpiritGuids());
 *     // UpdateFight: _spirits.Update(me, diff);           OnFightEnd: _spirits.Disarm(me);
 */

#ifndef MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_SPIRIT_H
#define MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_SPIRIT_H

#include "Define.h"
#include "DungeonKitRaidLogic.h"
#include "ObjectGuid.h"
#include "Position.h"
#include <functional>
#include <vector>

class Creature;
class Player;

namespace DungeonKit
{
    struct SpiritFormSpec
    {
        char const* dungeon = "zg";
        char const* key = "";
        uint32 ghostAura = 0;               // the ghost state (data); 0: the look only
        uint32 displayId = 16031;           // the ghost look (Spirit of Redemption model); 0: the player's own model
        Position entry;                     // where a caught player is sent (the room's entry)
        bool teleport = true;
        float raiseRadiusYd = 3.f;
        uint32 maxGhostMs = 60000;          // then the ghost dies for real (0: never)
    };

    class SpiritForm
    {
    public:
        static constexpr uint32 kPollMs = 250;

        SpiritForm() = default;
        SpiritForm(SpiritForm const&) = delete;
        SpiritForm& operator=(SpiritForm const&) = delete;
        ~SpiritForm();

        // On for `owner`'s instance with `targets` (the unspent spirits). A second Arm replaces the spec and targets
        // and keeps the ghosts running.
        void Arm(Creature* owner, SpiritFormSpec spec, std::vector<ObjectGuid> targets);
        // Off: every ghost restored alive where it stands (the ghost aura and look removed), the catcher unregistered.
        void Disarm(Creature* owner);
        bool Armed() const { return _book.Armed(); }

        // The unspent targets now (a spirit died or was spent by the boss itself).
        void SetTargets(std::vector<ObjectGuid> targets);
        std::vector<ObjectGuid> const& Targets() const { return _targets; }

        // Every 250 ms from the owner's update (in or out of combat while armed): teleports, look, raises, expiries.
        void Update(Creature* owner, uint32 diff);

        bool IsGhost(ObjectGuid player) const { return _book.IsGhost(player.GetRawValue()); }
        std::size_t Ghosts() const { return _book.Ghosts(); }
        uint32 Free() const { return _book.Free(); }

        // Optional filter: false leaves the hit alone (a player outside the fight dies normally).
        std::function<bool(Player*)> canCatch;
        // After the ghost state is on (pay the death's experience).
        std::function<void(Player*)> onCaught;
        // The ghost reached `target` and stands raised; the target is spent (removed from Targets()).
        std::function<void(Player*, Creature* target)> onRaised;
        // A ghost ran out of time and died (maxGhostMs).
        std::function<void(Player*)> onExpired;

        // The unit hook's entry (the instance's map thread): a hit of `damage` on `victim`.
        void OnHit(Player* victim, uint32& damage);

    private:
        void Restore(Player* p) const;
        void Unregister();

        SpiritFormSpec _spec;
        Raid::SpiritBook _book;
        std::vector<ObjectGuid> _targets;
        std::vector<ObjectGuid> _pending;   // caught, not teleported yet
        ObjectGuid _owner;
        uint64 _key = 0;
        bool _registered = false;
        uint32 _pollMs = 0;
    };
}

// The kit's raid hooks: the spirit form's unit hook and the instance cleanup of the raid test knobs. The loader calls
// it once (dungeon_bosses_loader.cpp, beside AddSC_dungeon_kit_spells).
void AddSC_dungeon_kit_raid();

#endif
