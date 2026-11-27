/*
 * mod-dungeon-bosses, Uldaman D4: the Obsidian Sentinel (7023), pure half (no engine headers;
 * tests/uldaman_sentinel_test.cpp). WP-S0's stub; WP-D4 owns it: its spell ids (inside
 * UldamanRework::kSpellsSentinel), creature and text ids it adds, its `namespace Tune` (every percent a static
 * constexpr, timers named with a static_assert on the 1.5 s warning floor: rule 24), its picks and rules.
 */

#ifndef MOD_DUNGEON_BOSSES_ULDAMAN_OBSIDIANSENTINEL_LOGIC_H
#define MOD_DUNGEON_BOSSES_ULDAMAN_OBSIDIANSENTINEL_LOGIC_H

#include "UldamanRework.h"
#include <cstdint>

namespace UldamanSentinel
{
    using UldamanRework::kSpellsSentinel;
}

#endif
