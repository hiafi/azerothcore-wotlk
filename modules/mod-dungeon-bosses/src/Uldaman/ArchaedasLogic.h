/*
 * mod-dungeon-bosses, Uldaman D9: Archaedas (2748), pure half (no engine headers;
 * tests/uldaman_archaedas_test.cpp). WP-S0's stub; WP-D9 owns it: its spell ids (inside
 * UldamanRework::kSpellsArchaedas), creature and text ids it adds, its `namespace Tune` (every percent a static
 * constexpr, timers named with a static_assert on the 1.5 s warning floor: rule 24), its picks and rules.
 */

#ifndef MOD_DUNGEON_BOSSES_ULDAMAN_ARCHAEDAS_LOGIC_H
#define MOD_DUNGEON_BOSSES_ULDAMAN_ARCHAEDAS_LOGIC_H

#include "UldamanRework.h"
#include <cstdint>

namespace UldamanArchaedas
{
    using UldamanRework::kSpellsArchaedas;

    // The fight's mode (ArchaedasFight.h FightMode): the hard mode is heroic with the package built.
    enum class Mode : std::uint8_t
    {
        Normal,
        Heroic,
        HardMode,
    };
}

#endif
