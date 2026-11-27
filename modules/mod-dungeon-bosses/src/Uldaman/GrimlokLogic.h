/*
 * mod-dungeon-bosses, Uldaman D7: Grimlok (4854) and his basilisk (301244), pure half (no engine headers;
 * tests/uldaman_grimlok_test.cpp). WP-S0's stub; WP-D7 owns it: its spell ids (inside
 * UldamanRework::kSpellsGrimlok), creature and text ids it adds, its `namespace Tune` (every percent a static
 * constexpr, timers named with a static_assert on the 1.5 s warning floor: rule 24), its picks and rules.
 */

#ifndef MOD_DUNGEON_BOSSES_ULDAMAN_GRIMLOK_LOGIC_H
#define MOD_DUNGEON_BOSSES_ULDAMAN_GRIMLOK_LOGIC_H

#include "UldamanRework.h"
#include <cstdint>

namespace UldamanGrimlok
{
    using UldamanRework::kSpellsGrimlok;
}

#endif
