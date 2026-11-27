/*
 * mod-dungeon-bosses, Uldaman D5: the Ancient Stone Keeper (7206), pure half (no engine headers;
 * tests/uldaman_keeper_test.cpp). WP-S0's stub; WP-D5 owns it: its spell ids (inside
 * UldamanRework::kSpellsStoneKeeper), creature and text ids it adds, its `namespace Tune` (every percent a static
 * constexpr, timers named with a static_assert on the 1.5 s warning floor: rule 24), its picks and rules.
 */

#ifndef MOD_DUNGEON_BOSSES_ULDAMAN_ANCIENTSTONEKEEPER_LOGIC_H
#define MOD_DUNGEON_BOSSES_ULDAMAN_ANCIENTSTONEKEEPER_LOGIC_H

#include "UldamanRework.h"
#include <cstdint>

namespace UldamanStoneKeeper
{
    using UldamanRework::kSpellsStoneKeeper;
}

#endif
