/*
 * mod-dungeon-bosses, the shared dungeon kit: the feast (promoted from Razorfen Downs' RazorfenDownsKit.h, RFD WP-S0
 * P6, by Maraudon KT-MAR, HANDOFF section 7 #9 A; behavior unchanged). The pure rules are DungeonKitFeastLogic.h. Not
 * included by DungeonKit.h: include this header. Razorfen Downs re-exports it (RazorfenDownsKit::Feast, FeastSpec with
 * its own log dungeon), so its scripts and tests did not change.
 *
 *   Feast  the boss eats for stacks: PickFood (pure) picks the meal; Feast::Begin walks the boss to it
 *          (FeastHow::BossWalks) or pulls the food in (FeastHow::FoodPulled, MovePoint on the food); within reachYd it
 *          eats for mealMs; then the meal: `healPct` of his maximum health, one `stackSpell` cast on himself
 *          (triggered) below the cap, onMeal (the WP consumes the food: kill, despawn, the corpse's ability). Feast
 *          never stops the boss's melee or other timers: the WP pauses what it must while Active(). The walk's
 *          MovePoint id is kFeastPointId (MovementInform).
 *
 *     DungeonKit::Feast _feast;                           // the boss AI's member
 *     DungeonKit::FeastSpec spec;
 *     spec.tuning.mealMs = 2000; spec.tuning.healPct = 4.f; spec.tuning.reachYd = 3.f;
 *     spec.how = DungeonKit::FeastHow::FoodPulled; spec.stackSpell = SPELL_ENGORGED;
 *     spec.logDungeon = kLogDungeon; spec.logPrefix = "noxxion";
 *     spec.onMeal = [](Creature* boss, Creature* food) { food->DespawnOrUnsummon(); };
 *     _feast.Begin(me, food, spec);
 *     // UpdateAI: _feast.Update(me, diff);  Reset / JustDied / EnterEvadeMode: _feast.Stop(); _feast.ResetStacks();
 *
 * Lambdas kept by this helper capture guids only, never a Unit*.
 */

#ifndef MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_FEAST_H
#define MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_FEAST_H

#include "Define.h"
#include "DungeonKitFeastLogic.h"
#include "ObjectGuid.h"
#include <functional>
#include <string>

class Creature;

namespace DungeonKit
{
    uint32 constexpr kFeastPointId = 47201;     // the MovePoint id of a feast's walk (MovementInform)

    enum class FeastHow : uint8
    {
        BossWalks,      // the boss walks to the food (MovePoint)
        FoodPulled,     // the food is moved to the boss (MovePoint on the food creature)
    };

    struct FeastSpec
    {
        FeastTuning tuning;
        FeastHow how = FeastHow::BossWalks;
        uint32 stackSpell = 0;              // cast on the boss (triggered) at each meal below the cap; 0: none
        // LogMechanic("<logDungeon> <logPrefix> feast-start|feast-meal|feast-fail").
        std::string logDungeon = "kit";
        std::string logPrefix = "feast";
        // Capture guids only.
        std::function<void(Creature* boss, Creature* food)> onStart;    // Begin
        std::function<void(Creature* boss, Creature* food)> onArrive;   // the eating starts
        std::function<void(Creature* boss, Creature* food)> onMeal;     // after the heal and the stack
        std::function<void(Creature* boss, ObjectGuid food)> onFail;    // the food vanished or the walk timed out
    };

    class Feast
    {
    public:
        // Starts a meal on `food` (false: no boss or food, or a meal already running). The stacks carry over meals
        // until ResetStacks (the WP's reset).
        bool Begin(Creature* boss, Creature* food, FeastSpec const& spec);
        void Update(Creature* boss, uint32 diff);
        // Ends the meal now (no heal, no stack). The boss's movement is the WP's.
        void Stop();

        bool Active() const { return _clock.Active(); }
        bool Eating() const { return _clock.Phase() == FeastPhase::Eating; }
        ObjectGuid Food() const { return _food; }
        uint32 Stacks() const { return _stacks.Stacks(); }
        void ResetStacks() { _stacks.Reset(); }

    private:
        void Fail(Creature* boss, char const* why);

        FeastSpec _spec;
        FeastClock _clock;
        FeastStacks _stacks;
        ObjectGuid _food;
    };
}

#endif
