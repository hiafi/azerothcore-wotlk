/*
 * mod-dungeon-bosses, Molten Core: the seven carried brands (WP KT-MC; HANDOFF 3.12, 7.7 a to d, section 10 #2, #19 and
 * #21). On heroic the brand of every dead rune boss whose rune still burns fires in every later fight: one brand every
 * 30 s from 0:10 of the pull, in kill order, the position kept by the instance between pulls. A fight that is busy
 * delays a beat by at most 5 s. The pure rules are BrandsLogic.h; only this file fires a brand (rule 12).
 *
 * One director a fight, owned by the fight's frame: McRaidBossAI has one, a trash pack's owner has one. The saved state
 * is the instance's: which brands are held (S0's BrandsInFight; latched for Ragnaros), the kill order and the last one
 * fired (DATA_BRAND_ORDER, DATA_BRAND_LAST; NoteBrand at every firing). Of two fights at once in one instance only one
 * director fires: the first to begin, or a boss in place of a trash pack. The other begins at 0:10 of its own once the
 * first is over.
 *
 * Every shape, unit and aura belongs to the fight's owner and goes with it: FightEnded clears all of it on every end
 * path (reset, evade, wipe, GM, kill, win).
 *
 *   Kress  1 per 5 players marked 4 s, a 4 yd pool under each: 25% a second, 60 s (one ZoneSet)
 *   Mohn   every player +2 stacks, 10% less healing each, 5 at most; a Fire hit burns 1, a curse removal takes 3
 *   Blaz   a Firesworn rises 20 yd from a player and marches on them: FireswornMarch
 *   Mazj   a portal pair on two players; 3 s later 40% Arcane within 10 yd of each, Weakened
 *   Zeth   one Living Bomb, 8 s: 60% within 15 yd, 30% to its carrier. Its own spell id, never Geddon's
 *   Koro   a flame spear, 8 yd, 2 s, 40%, Weakened; then a standard for 60 s: Standards
 *   Theri  a chain between two players for 10 s, burning after 2 s: 40% to anyone else who crosses it, Weakened
 *
 * The hard mode phase (D10H) switches the running director over with BeginTurning: the fixed order from 0:05 every
 * 20 s, and `onTurned(brand)` when the raid turned one on him; that brand never fires again.
 */

#ifndef MOD_DUNGEON_BOSSES_MOLTEN_CORE_BRANDS_H
#define MOD_DUNGEON_BOSSES_MOLTEN_CORE_BRANDS_H

#include "BrandsLogic.h"
#include "DungeonKitChain.h"
#include "MoltenCoreKit.h"
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

class Creature;
class Map;
class Player;

namespace MoltenCoreKit
{
    // What a fight hands its director at the pull. McRaidBossAI fills it from its hooks.
    struct BrandFight
    {
        uint32 slot = kBossCount;               // kBossCount: a trash pull
        uint32 held = 0;                        // the raid count of the pull
        uint32 healthPct = 100;                 // the test health scale
        float rangeYd = 100.f;                  // who can be picked, from the owner
        std::function<bool(uint32 brand)> busy;
        std::function<std::vector<Creature*>()> enemies;
        std::function<std::vector<uint32>()> markAuras;
        std::function<bool(Player const*)> outOfPlay;
    };

    // The hard mode phase (D10H).
    struct TurnSpec
    {
        // A brand that keeps its turn until this says otherwise: Kress until 1 s after the hammer landed.
        std::function<bool(uint32 brand)> holds;
        // A Kress pool landed at `at`: is it inside the hammer's circle while the hammer lies in the floor?
        std::function<bool(Position const& at)> poolTurns;
        // Once a brand, when it is turned: the stack of damage taken, the rune's look and the text are D10H's.
        std::function<void(uint32 brand)> onTurned;
        // Every firing, whom it picked (Mohn: nobody): where the bots should take it.
        std::function<void(uint32 brand, GuidVector const& picked)> onFired;
        float nearYd = TurnTune::kNearYd;               // Zeth, Blaz, Mazj: from his center
        float chainYd = TurnTune::kChainAcrossYd;       // Theri: from his center to the chain
    };

    class BrandDirector
    {
    public:
        BrandDirector();
        ~BrandDirector();
        BrandDirector(BrandDirector const&) = delete;
        BrandDirector& operator=(BrandDirector const&) = delete;

        // ---- the frame's (McRaidBossAI, the pack's owner) ----
        void FightBegan(Creature* owner, BrandFight fight);     // after the owner's encounter and descriptor are up
        void Update(Creature* owner, uint32 diff);
        void FightEnded(Creature* owner);

        // ---- the hard mode phase ----
        // He takes the brands back: nothing carried fires any more and everything standing goes.
        void StopCarried(Creature* owner);
        void BeginTurning(Creature* owner, TurnSpec spec);
        bool Turning() const { return _turn.has_value(); }
        uint32 TurnedMask() const { return _turned; }

        // ---- anyone's ----
        // Fires `brand` now, outside the schedule (tests, `.dbtest mc fire`). False: nobody to pick.
        bool Fire(Creature* owner, uint32 brand);
        uint32 InForce() const { return _schedule.Held(); }     // the brands this fight faces
        bool Fighting() const { return _fighting; }
        // The registry mechanics it holds now (the G0 and sweep log line).
        std::string StateLine() const;

        // The director that fires on `map` now (null: none).
        static BrandDirector* OnMap(Map const* map, ObjectGuid* owner = nullptr);

    private:
        struct Gate
        {
            GuidVector players;
            uint32 leftMs = 0;
        };
        struct Chain
        {
            DungeonKit::LiveChain chain;
            ChainLook look;                     // cold while it warns, fire once it burns
            BossMechanics::MechanicHandle pair; // the two run together (bots)
            GuidVector players;
        };

        std::vector<Player*> Pick(Creature* owner, uint32 count) const;
        bool TakeLease(Creature* owner);
        void DropLease();
        void KeepRows(Creature* owner);
        void ClearShapes(Creature* owner);
        void Turned(uint32 brand);
        bool NearOwner(Creature const* owner, Position const& at) const;

        bool FireKress(Creature* owner, GuidVector& picked);
        bool FireMohn(Creature* owner);
        bool FireBlaz(Creature* owner, GuidVector& picked);
        bool FireMazj(Creature* owner, GuidVector& picked);
        bool FireZeth(Creature* owner, GuidVector& picked);
        bool FireKoro(Creature* owner, GuidVector& picked);
        bool FireTheri(Creature* owner, GuidVector& picked);
        void OpenGate(Creature* owner, GuidVector const& players);
        void EndChain(Creature* owner, Chain& chain);

        BrandFight _fight;
        BrandSchedule _schedule;
        std::optional<TurnSpec> _turn;
        uint32 _turned = 0;
        uint32 _curseCheckMs = 0;               // hard mode phase: until "nobody carries it" is read

        LavaPools _pools;                       // Kress
        HealingCurse _curse;                    // Mohn
        std::vector<std::unique_ptr<FireswornMarch>> _marches;  // Blaz
        std::vector<Gate> _gates;               // Mazj, marked ahead
        GuidVector _portals;                    // ... the portal looks
        LivingBombs _bombs;                     // Zeth
        Standards _standards;                   // Koro
        std::vector<std::unique_ptr<Chain>> _chains;            // Theri

        ObjectGuid _owner;
        uint64 _mapKey = 0;
        uint32 _rowMs = 0;
        uint32 _fired = 0;
        bool _fighting = false;
        bool _leased = false;
        bool _cursed = false;
    };
}

// npc_mcore_brand_firesworn and `.dbtest mc fire` (called by AddSC_mcore_kit: no loader line of its own).
void AddSC_mcore_brands();

#endif
