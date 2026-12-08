/*
 * mod-dungeon-bosses, the shared dungeon kit (Dire Maul WP-KT-DM, handoff section 3.11, F36; section 3.5 rule 59;
 * s7 #29 A): Turned, a boss's mind control of a player that holds until the group beats the player down to a health
 * line. The pure rules are DungeonKitTurnedLogic.h.
 *
 * Generalizes this repository's two charms of players (both by this repository's author; no other core's code):
 *   - Shadowfang Keep, Archmage Arugal AR6 (src/ShadowfangKeep/boss_archmage_arugal_rework.cpp Turn, PruneTurned,
 *     KillTurnedIfAllTurned, ClearFight; spell 206069): a permanent MOD_CHARM plus a creature's shape, released when
 *     he dies, evades or resets; every living player turned = they die;
 *   - Zul'Gurub, Jin'do JD8 (src/ZulGurub/boss_jindo_rework.cpp PlantTotem, UpdateBrainWash; Brain Wash 216140): one
 *     caster charms many (not channeled), same all-charmed end.
 * New here: the release at a health line (polled every 250 ms, with a unit hook that cuts any hit so a turned player
 * never drops below the line: no overkill), the top-up at the turn, the damage-taken cut (an aura effect of the
 * spell, MOD_DAMAGE_PERCENT_TAKEN), a return value, and the callbacks (turned, released, all turned).
 *
 * The spell (one aura for everything, so it lasts exactly as long as the charm): MOD_CHARM (BasePoints 99 + DieSides
 * 1, up to level 100), MOD_DAMAGE_PERCENT_TAKEN (-90, all schools), optionally TRANSFORM (a creature's look); Dispel
 * none, Mechanic none, NO_IMMUNITIES, ALWAYS_HIT, IGNORE_LINE_OF_SIGHT, duration -1, ends on a map change (Dire Maul:
 * 217220, DireMaulKit.h). The boss casts it (triggered), so the core's charm AI fights for the boss.
 *
 * The bots (s7 #29 A): Describe() adds the aura to the descriptor's hostilePlayerAuras and a HostilePlayers target
 * entry, so the playerbots fork's hostile-teammate hook (AttackersValue::IsHostileTeammate) makes the bots attack a
 * turned teammate (a turned bot tank included) and the healers skip them; the aura's drop ends it on their next tick.
 *
 * Call Update from UpdateAI (in combat), ReleaseAll from Reset, JustDied and EnterEvadeMode (and the hard mode's end).
 * The unit hook needs AddSC_dungeon_kit_turned() once at load (DireMaulKit.cpp's AddSC_dire_maul_kit calls it).
 *
 *     DungeonKit::TurnedSet _turned;
 *     _turned.Arm(me, DireMaulRework::TurnedTemplate("alzzin", [this](Player* p, DungeonKit::TurnedRelease why)
 *         { SetCorruption(p, 50); }));
 *     if (_turned.Turn(me, player) == DungeonKit::TurnResult::Turned) Talk(SAY_TURNED, player);
 */

#ifndef MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_TURNED_H
#define MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_TURNED_H

#include "BossMechanics.h"
#include "Define.h"
#include "DungeonKitTurnedLogic.h"
#include "ObjectGuid.h"
#include <functional>
#include <vector>

class Creature;
class Player;
class Unit;

namespace DungeonKit
{
    struct TurnedSpec
    {
        uint32 aura = 0;                    // the charm aura (see above); the boss casts it, triggered
        uint32 burstSpell = 0;              // optional: a look the player casts on itself at the turn (triggered)
        uint8 releasePct = 50;              // released at or below this percent of max health (0: never by health)
        uint8 fillPct = 100;                // at the turn, health raised to this percent of max (0: as it is)
        bool floor = true;                  // the unit hook keeps a turned player at or above the line (no overkill)
        // "All turned" (every living fight player turned, rule 59): called once per episode, on the poll after the
        // last turn. Empty: the kit's own end, KillTurned (each released, then killed by the owner: the precedents).
        std::function<void(std::vector<Player*> const& turned)> onAllTurned;
        // Capture guids only. Called after the change.
        std::function<void(Player* player)> onTurn;
        std::function<void(Player* player, TurnedRelease why)> onRelease;   // `player` may be null (Left)
        // The fight's living players (the all-turned count). Empty: every living, non-GM player on the owner's map
        // (a five-player dungeon). Turned players must be in it.
        std::function<std::vector<Player*>(Creature* owner)> fightPlayers;
        char const* dungeon = "kit";        // LogMechanic: "<dungeon> <boss> turned|released|all-turned ..."
        char const* boss = "turned";
    };

    class TurnedSet
    {
    public:
        static uint32 constexpr kPollMs = 250;

        // The spec for this fight (call at the pull, or before the first Turn). Registers the aura with the unit hook.
        void Arm(Creature* owner, TurnedSpec spec);
        bool Armed() const { return _spec.aura != 0; }
        TurnedSpec const& Spec() const { return _spec; }

        // Turns `player` (the top-up, the burst, the charm). Logged either way.
        TurnResult Turn(Creature* owner, Player* player);
        // Releases one turned player now (the aura removed, onRelease called).
        void Release(Creature* owner, Player* player, TurnedRelease why = TurnedRelease::Script);
        // The fight's end: every turned player released, and the aura swept off every player on the map (a player
        // turned before a reload, a list that lost one). Clears the set. Safe to call twice.
        void ReleaseAll(Creature* owner, TurnedRelease why = TurnedRelease::FightEnd);
        // The precedents' all-turned end: each turned player released (TurnedRelease::AllTurned), then killed by the
        // owner. The caller then wipes the attempt as it does any wipe.
        void KillTurned(Creature* owner);

        // The poll: releases at the line, drops the dead and the gone, and calls the all-turned end.
        void Update(Creature* owner, uint32 diff);

        bool IsTurned(Unit const* unit) const;
        std::size_t Count() const { return _turned.size(); }
        GuidSet const& Turned() const { return _turned; }

        // The bots (s7 #29 A): the aura into `d.hostilePlayerAuras` and a TargetEntry::HostilePlayers(priority, who,
        // when). Call inside Describe or EditDescriptor.
        void Describe(BossMechanics::Descriptor& d, int8 priority = 1,
            BossMechanics::Who who = BossMechanics::Who::Dps, BossMechanics::Condition when = {}) const;

    private:
        std::vector<Player*> FightPlayers(Creature* owner) const;
        void Erase(ObjectGuid guid);

        TurnedSpec _spec;
        GuidSet _turned;
        uint32 _pollMs = 0;
        bool _allTurnedFired = false;
    };

    // The unit hook behind TurnedSpec::floor (a UnitScript OnDamage: a hit on a player carrying a registered aura is
    // cut by FloorDamage). Idempotent; call once from an AddSC_ at load. Without it, Turned still works and the poll
    // releases at the line, but a hit may carry a player past it.
    void AddSC_dungeon_kit_turned();
    // Registers `aura` with the hook at `pct` (Arm does it). Up to 8 auras process-wide; the same aura again updates
    // its percent. False when the table is full (logged).
    bool RegisterTurnedFloor(uint32 aura, uint8 pct);
}

#endif
