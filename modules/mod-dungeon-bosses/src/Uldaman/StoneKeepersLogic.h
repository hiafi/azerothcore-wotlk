/*
 * mod-dungeon-bosses, Uldaman D8: the Stone Keepers (4857 x4) and the trial controller (301250), pure half (no
 * engine headers; tests/uldaman_keepers_test.cpp). WP-S0's stub; WP-D8 owns it: its spell ids (inside
 * UldamanRework::kSpellsStoneKeepers), creature and text ids it adds, its `namespace Tune` (every percent a static
 * constexpr, timers named with a static_assert on the 1.5 s warning floor: rule 24), its picks and rules.
 */

#ifndef MOD_DUNGEON_BOSSES_ULDAMAN_STONEKEEPERS_LOGIC_H
#define MOD_DUNGEON_BOSSES_ULDAMAN_STONEKEEPERS_LOGIC_H

#include "UldamanRework.h"
#include <cstdint>

namespace UldamanKeepers
{
    using UldamanRework::kSpellsStoneKeepers;
}

#endif
