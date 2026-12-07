/*
 * mod-dungeon-bosses, Stormwind Stockade: one addition to the Execution hostage trick (HostageTrickExecution.cpp,
 * WP-D1's), kept here until it folds into HostageTricks.h (F-1c's request to the HostageTricks.h owner).
 *
 *   DropExecutionImmunities  takes off the kick, interrupt and silence immunity the trick puts on its owner while
 *                            Headsman's Guard holds. Targorr's AuraScript on the shield
 *                            (spell_stockade_headsmans_guard) calls it in the same call that removes the used-up
 *                            absorb, so no kick lands between the break and the owner's next update on an immune
 *                            boss (R-1-A m1).
 */

#ifndef MOD_DUNGEON_BOSSES_STOCKADE_HOSTAGE_TRICK_EXECUTION_H
#define MOD_DUNGEON_BOSSES_STOCKADE_HOSTAGE_TRICK_EXECUTION_H

class Unit;

namespace HostageTricks
{
    // Safe on any unit and twice (the trick's own release calls it too).
    void DropExecutionImmunities(Unit* owner);
}

#endif
