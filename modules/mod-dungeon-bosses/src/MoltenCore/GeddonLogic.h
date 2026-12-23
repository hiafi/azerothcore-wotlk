/*
 * mod-dungeon-bosses, Molten Core: Baron Geddon's pure rules and numbers (D6;
 * docs/dungeons/molten-core-baron-geddon-rework.md). No engine header: tests/mcore_geddon_test.cpp includes it as it
 * is. A stub by WP-S0; D6 owns it.
 */

#ifndef MOD_DUNGEON_BOSSES_MOLTEN_CORE_GEDDON_LOGIC_H
#define MOD_DUNGEON_BOSSES_MOLTEN_CORE_GEDDON_LOGIC_H

#include "MoltenCoreRework.h"
#include <cstdint>

namespace McGeddon
{
    using namespace MoltenCoreRework;

    constexpr std::uint32_t kSlot = SLOT_GEDDON;
}

#endif
