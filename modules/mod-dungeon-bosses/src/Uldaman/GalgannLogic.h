/*
 * mod-dungeon-bosses, Uldaman D6: Galgann Firehammer (7291), pure half (no engine headers;
 * tests/uldaman_galgann_test.cpp). WP-S0's stub; WP-D6 owns it: its spell ids (inside
 * UldamanRework::kSpellsGalgann), creature and text ids it adds, its `namespace Tune` (every percent a static
 * constexpr, timers named with a static_assert on the 1.5 s warning floor: rule 24), its picks and rules.
 */

#ifndef MOD_DUNGEON_BOSSES_ULDAMAN_GALGANN_LOGIC_H
#define MOD_DUNGEON_BOSSES_ULDAMAN_GALGANN_LOGIC_H

#include "UldamanRework.h"
#include <cstdint>

namespace UldamanGalgann
{
    using UldamanRework::kSpellsGalgann;
}

#endif
