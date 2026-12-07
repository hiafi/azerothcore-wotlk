/*
 * mod-dungeon-bosses, the shared dungeon kit (Dire Maul WP-KT-DM, handoff section 3.11, F52): pure rules of a job at a
 * named object (Immol'thar's Chain Him Yourselves, W IM9: Forge the Chain, a 5 s use of a dark pylon). Humans use the
 * object (a cast they cannot move through); bots get a held Soak (DwellSoaks) at the object the script names, and
 * stand down while a human is at it. No engine headers; host-tested by tests/dire_maul_kit_test.cpp. The engine half
 * is DungeonKitObjectJobs.h (ObjectJobs, JobObjectAI).
 *
 *   JobUserStep       one human user of the object, polled: done (the cast's marker is on them, in range), still
 *                     casting, out of range, or broken (the cast stopped without the marker)
 *   JobSoakWanted     the bots' held Soak is live: the job is open and named for bots, no human is casting at it, and
 *                     the last human cast stopped at least `yieldBackMs` ago (a human who stops gives it back)
 *   PickJobTaker      a human and a bot finishing on the same poll: the human takes it (the job yields to humans)
 */

#ifndef MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_OBJECT_JOB_LOGIC_H
#define MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_OBJECT_JOB_LOGIC_H

#include <array>
#include <cstdint>

namespace DungeonKit
{
    enum class JobUser : std::uint8_t
    {
        Done,           // the marker is on them and they are in range: the job is theirs
        Casting,        // still casting the use spell
        OutOfRange,     // the marker, but too far from the object (a teleport, a knockback after the cast): dropped
        Broken          // neither casting nor marked: the cast stopped (moved, interrupted): dropped
    };
    inline std::array<char const*, 4> constexpr kJobUserNames{ { "done", "casting", "out-of-range", "broken" } };

    constexpr JobUser JobUserStep(bool hasMarker, bool inRange, bool casting)
    {
        if (hasMarker)
            return inRange ? JobUser::Done : JobUser::OutOfRange;
        return casting ? JobUser::Casting : JobUser::Broken;
    }

    constexpr bool JobSoakWanted(bool open, bool named, bool humanCasting, std::uint32_t msSinceHumanCast,
        std::uint32_t yieldBackMs)
    {
        return open && named && !humanCasting && msSinceHumanCast >= yieldBackMs;
    }

    enum class JobTaker : std::uint8_t
    {
        None,
        Human,
        Bot
    };

    constexpr JobTaker PickJobTaker(bool humanDone, bool botDone)
    {
        return humanDone ? JobTaker::Human : (botDone ? JobTaker::Bot : JobTaker::None);
    }
}

#endif
