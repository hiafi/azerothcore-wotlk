/*
 * mod-dungeon-bosses, Razorfen Downs: the pure half of RazorfenDownsKit (WP-S0; handoff section 3.11 P6), no engine
 * headers (tests/razorfen_downs_shared_test.cpp). The engine half is RazorfenDownsKit.h; KT-RFD's climb has its own
 * pure header (RazorfenDownsClimbLogic.h).
 *
 *   P6, the boss eats for stacks (the Idol's Devour, Glutton's Feeding): promoted to the shared kit by Maraudon KT-MAR
 *   (src/Kit/DungeonKitFeastLogic.h, HANDOFF section 7 #9 A); the names below are re-exported here unchanged:
 *     PickFood     the meal: the nearest valid food (in reach when maxYd > 0), ties within kFoodTieYd broken by the
 *                  lower rank, then the lower guid (rule 117: Glutton's meal is the nearest corpse at the emote + 3 s)
 *     FeastClock   one meal: Approach (the boss walks to it or it is pulled in; `approachMs` 0 = no limit) until
 *                  within reachYd, then Eating for mealMs, then the Meal step (heal, stack, consume)
 *     FeastStacks  the stacks a fight has eaten, capped (`cap` 0 = none: heroic Devour)
 *     HealAmount   a meal's heal: `pct` percent of the maximum health, rounded
 */

#ifndef MOD_DUNGEON_BOSSES_RAZORFEN_DOWNS_KIT_LOGIC_H
#define MOD_DUNGEON_BOSSES_RAZORFEN_DOWNS_KIT_LOGIC_H

#include "DungeonKitFeastLogic.h"
#include "DungeonKitMath.h"

namespace RazorfenDownsKit
{
    using DungeonKit::Vec2;

    // P6 lives in the shared kit (Maraudon KT-MAR, HANDOFF section 7 #9 A): the same names, re-exported.
    using DungeonKit::FeastClock;
    using DungeonKit::FeastPhase;
    using DungeonKit::FeastStacks;
    using DungeonKit::FeastStep;
    using DungeonKit::FeastTuning;
    using DungeonKit::FoodView;
    using DungeonKit::HealAmount;
    using DungeonKit::kFoodTieYd;
    using DungeonKit::PickFood;
}

#endif
