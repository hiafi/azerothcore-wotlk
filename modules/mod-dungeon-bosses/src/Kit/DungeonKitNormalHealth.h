/*
 * This file is part of the AzerothCore Project. See AUTHORS file for Copyright information
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License as published by the
 * Free Software Foundation; either version 2 of the License, or (at your
 * option) any later version.
 */

#ifndef DUNGEON_KIT_NORMAL_HEALTH_H
#define DUNGEON_KIT_NORMAL_HEALTH_H

#include <cstdint>

/*
 * The normal boss health scale of the dungeons below level 60. The headers' Health tables hold the unscaled design
 * numbers; creature_template carries the scaled ones (apps/dbc-tools/lib/normal_boss_health.py HEALTH_SCALE, pinned to
 * this value by lib/test_normal_boss_health.py). A script that sets a boss's normal health itself uses this.
 */
namespace DungeonKit
{
    inline constexpr std::uint32_t kNormalBossHealthPct = 60;

    constexpr std::uint32_t NormalBossHealth(std::uint32_t designHealth, bool heroic)
    {
        return heroic ? designHealth : designHealth / 100 * kNormalBossHealthPct;
    }
}

#endif
