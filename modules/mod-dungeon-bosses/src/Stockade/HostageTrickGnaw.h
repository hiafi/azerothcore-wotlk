/*
 * mod-dungeon-bosses, Stormwind Stockade: two additions to the Gnaw hostage trick (HostageTrickGnaw.cpp, WP-D3's),
 * kept here until they fold into HostageTricks.h's Gnaw interface (F-1c's request to the HostageTricks.h owner).
 *
 *   GnawVictimOf      the victim a raised unit walks to or gnaws now: the owner's rule 43 split reads the trick's
 *                     own retargets (R-1-A m3: Dextren counted only his first assignments)
 *   SetGnawPeerHolds  a trick that retargets also counts the holds of the owner's other tricks (Dextren's Risen
 *                     Inmates and Risen Guards share one guard trio on heroic)
 *
 * Both are no-ops on a Gnaw that MakeGnaw did not make.
 */

#ifndef MOD_DUNGEON_BOSSES_STOCKADE_HOSTAGE_TRICK_GNAW_H
#define MOD_DUNGEON_BOSSES_STOCKADE_HOSTAGE_TRICK_GNAW_H

#include "HostageTricks.h"
#include <functional>

namespace HostageTricks
{
    // The victim `raised` (one of the trick's raised units) is assigned to now; Empty when idle, dead or not the
    // trick's.
    ObjectGuid GnawVictimOf(Gnaw const& trick, ObjectGuid raised);

    // Holds on `victim` that other tricks of the same owner have (their raised units walking to or gnawing it).
    using GnawPeerHolds = std::function<uint32(ObjectGuid victim)>;

    // The trick adds `holds` to its own count when a raised unit picks its next victim (rule 43). Capture guids only.
    void SetGnawPeerHolds(Gnaw& trick, GnawPeerHolds holds);
}

#endif
