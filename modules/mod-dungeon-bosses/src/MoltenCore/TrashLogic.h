/*
 * mod-dungeon-bosses, Molten Core: the pure rules of the trash frame (WP KT-MC; HANDOFF 3.13, section 10 #3 A and
 * #8 A): the pack table, a pull's health, who opens a pack, when a mob takes the others' enemy, when a pack is over. No
 * engine header: tests/mcore_trash_test.cpp includes it as it is.
 */

#ifndef MOD_DUNGEON_BOSSES_MOLTEN_CORE_TRASH_LOGIC_H
#define MOD_DUNGEON_BOSSES_MOLTEN_CORE_TRASH_LOGIC_H

#include "DungeonKitRaidCount.h"
#include "MoltenCoreKitLogic.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace MoltenCoreKit
{
    constexpr std::uint32_t kTrashHealthPerPlayer = 45000;          // a pull, whatever its size
    constexpr std::uint32_t kTrashHealthPerPlayerHeroic = 56250;    // +25% (section 10 #3)
    constexpr std::uint32_t kTrashPulls = 33;

    constexpr std::uint32_t TrashPerPlayer(bool heroic)
    {
        return heroic ? kTrashHealthPerPlayerHeroic : kTrashHealthPerPlayer;
    }

    struct TrashRow
    {
        std::uint32_t pull = 0;         // 1 to 33 (the table of HANDOFF 3.13)
        std::uint32_t guid = 0;         // creature.guid
    };

    class TrashTable
    {
    public:
        // The rows it cannot use (a pull outside 1..33, a guid 0 or listed twice) are left out and returned.
        std::vector<TrashRow> Set(std::vector<TrashRow> const& rows)
        {
            std::vector<TrashRow> bad;
            _rows.clear();
            for (TrashRow const& r : rows)
            {
                if (!r.guid || !r.pull || r.pull > kTrashPulls || PullOf(r.guid))
                    bad.push_back(r);
                else
                    _rows.push_back(r);
            }
            return bad;
        }

        // 0: not in the table (a pack of its own).
        std::uint32_t PullOf(std::uint32_t guid) const
        {
            for (TrashRow const& r : _rows)
                if (r.guid == guid)
                    return r.pull;
            return 0;
        }

        std::vector<std::uint32_t> GuidsOf(std::uint32_t pull) const
        {
            std::vector<std::uint32_t> out;
            for (TrashRow const& r : _rows)
                if (r.pull == pull)
                    out.push_back(r.guid);
            return out;
        }

        std::size_t Size() const { return _rows.size(); }

    private:
        std::vector<TrashRow> _rows;
    };

    // The members' max health at the pull: per player x the clamped count, split by weight, at the test scale.
    inline std::vector<std::uint32_t> PackHealth(bool heroic, std::uint32_t held, std::uint32_t scalePct,
        std::vector<float> const& weights)
    {
        std::uint64_t const whole = std::uint64_t(TrashPerPlayer(heroic)) * DungeonKit::RaidCount::Clamp(held)
            * std::max<std::uint32_t>(1, scalePct) / 100;
        return SplitHealth(whole, weights);
    }

    // A mob is in combat now (JustEngagedWith): what it does about a pack.
    enum class EngageStep : std::uint8_t
    {
        Fight,          // it has a pack, or is opening one
        OpenPack,       // the first of its pull
        Alone,          // a summon with no pack: it never opens one (a raised imp would raise a swarm of its own)
    };

    constexpr EngageStep StepOnEngage(bool inPack, bool opening, bool summoned)
    {
        if (inPack || opening)
            return EngageStep::Fight;

        return summoned ? EngageStep::Alone : EngageStep::OpenPack;
    }

    // CreatureAI::EvadeReason, mirrored (Trash.cpp pins the values).
    enum class EvadeKind : std::uint8_t
    {
        NoHostiles = 0,
        Boundary = 1,
        SequenceBreak = 2,
        NoPath = 3,
        Other = 4,      // what Creature::SelectVictim gives when nobody is left to fight
    };

    // Nobody left for this one mob: it asks the others for theirs before the pack goes home.
    constexpr bool AsksTheOthers(EvadeKind why)
    {
        return why == EvadeKind::NoHostiles || why == EvadeKind::Other;
    }

    // May a mob hand its enemy on? `target`: its threat list has one it can fight at this moment, not the victim it
    // last swung at. Two mobs that hand each other a stale victim would never go home. A charmed one fights its own pack.
    constexpr bool HandsOn(bool engaged, bool charmed, bool target)
    {
        return engaged && !charmed && target;
    }

    // A spawn of the pull that was not in the pack (dead or not loaded at the pull), once the pack is over.
    enum class AbsentFate : std::uint8_t
    {
        Leave,
        StandUp,        // the pack went home whole
        StayDown,       // killed with the pack: its respawn goes past the lockout
        TakeAway,       // it stood up while the pack died: gone the same way
    };

    struct AbsentSpawn
    {
        bool alive = false;         // in the world and alive
        bool otherPack = false;     // in an open pack of its own
        bool dead = false;          // a corpse, or a respawn that is due within the day
    };

    constexpr AbsentFate JudgeAbsent(AbsentSpawn const& s, bool killed)
    {
        if (s.otherPack)
            return AbsentFate::Leave;
        if (killed)
            return s.alive ? AbsentFate::TakeAway : AbsentFate::StayDown;

        return !s.alive && s.dead ? AbsentFate::StandUp : AbsentFate::Leave;
    }

    // A player a knock carries, no pick may take him (rule 6). A jump of his own (7.96 yd/s up) does not count, or
    // hopping would make a player safe; the trash's own knocks throw at 12.5.
    constexpr float kOwnJumpSpeed = 8.f;

    inline bool ThrownInTheAir(bool serverJump, bool falling, float speedZ)
    {
        return serverJump || (falling && std::fabs(speedZ) > kOwnJumpSpeed);
    }

    enum class PackVerdict : std::uint8_t
    {
        Fighting,
        Killed,         // everyone who counts is down
        Evade,          // someone who counts is up and nobody fights any more
    };

    struct PackMember
    {
        bool up = false;            // alive, and not a body that waits for the others (a downed Core Hound)
        bool fighting = false;
    };

    // `graceOver`: the pull is a moment old, so every linked member had its tick to engage.
    inline PackVerdict JudgePack(std::vector<PackMember> const& members, bool graceOver)
    {
        bool up = false;
        bool fighting = false;
        for (PackMember const& m : members)
        {
            up = up || m.up;
            fighting = fighting || (m.up && m.fighting);
        }
        if (!up)
            return PackVerdict::Killed;
        return fighting || !graceOver ? PackVerdict::Fighting : PackVerdict::Evade;
    }
}

#endif
