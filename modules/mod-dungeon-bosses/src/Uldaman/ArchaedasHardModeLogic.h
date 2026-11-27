/*
 * mod-dungeon-bosses, Uldaman D9H: The Makers' Lights (Archaedas's heroic hard mode), pure half (no engine headers;
 * tests/uldaman_hard_mode_test.cpp). WP-S0's stub; WP-D9H owns it: its spell ids (inside
 * UldamanRework::kSpellsHardMode), its `namespace Tune` (rule 24), the marcher counts (ruling 37: five from the pull,
 * one more at every 20%), the own-color stop, the Wall of Stone's complementary gaps, the hammers' stop at 25%.
 */

#ifndef MOD_DUNGEON_BOSSES_ULDAMAN_ARCHAEDAS_HARD_MODE_LOGIC_H
#define MOD_DUNGEON_BOSSES_ULDAMAN_ARCHAEDAS_HARD_MODE_LOGIC_H

#include "MakersLightsLogic.h"
#include "UldamanRework.h"
#include <cstdint>

namespace UldamanMakers
{
    using UldamanRework::kSpellsHardMode;
}

#endif
