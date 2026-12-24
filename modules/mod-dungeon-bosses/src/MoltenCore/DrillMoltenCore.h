/*
 * mod-dungeon-bosses, Molten Core: what the build's drill drivers share (DrillMoltenCore.cpp: WP G0;
 * DrillMoltenCoreBosses.cpp: WP G1). Drill only: nothing here runs on a live server.
 */

#ifndef MOD_DUNGEON_BOSSES_MOLTEN_CORE_DRILL_MOLTEN_CORE_H
#define MOD_DUNGEON_BOSSES_MOLTEN_CORE_DRILL_MOLTEN_CORE_H

#include "BossMechanics.h"
#include "Config.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "GameTime.h"
#include "Map.h"
#include "MoltenCoreDrill.h"
#include "MoltenCoreKit.h"
#include "Player.h"
#include "ScriptedCreature.h"
#include "TemporarySummon.h"
#include <string>
#include <vector>

namespace MoltenCoreDrill
{
    namespace Mc = BossMechanics::Drill::MoltenCore;
    namespace Kit = MoltenCoreKit;

    inline constexpr uint32 NPC_MARKER = 300400;       // mod-boss-mechanics: an invisible stalker, on every world
    inline constexpr uint32 NPC_DRILL_BODY = 300405;   // mod-boss-mechanics: the Drill Add
    inline constexpr uint32 kTickMs = 250;

    inline Milliseconds Ms(uint32 ms)
    {
        return Milliseconds(ms);
    }

    // "mc drill <row> ..." in module.dungeonbosses: what G0- and G1-RUN-PLAN read.
    inline void Say(char const* row, std::string const& detail)
    {
        DungeonKit::LogMechanic(MoltenCoreRework::kLogDungeon, "drill", row, detail);
    }

    // The iterations of this sweep; they run in one process, so a static count lasts from the first to the last.
    inline uint32 Iterations()
    {
        return sConfigMgr->GetOption<uint32>("DpsSim.Iterations", 0, false);
    }

    // A failure of the whole raid: no player to blame.
    inline void PostGroupFailure(Creature* owner, uint32 tag)
    {
        BossMechanics::FailureEvent e;
        e.encounter = owner->GetGUID();
        e.tag = tag;
        e.kind = BossMechanics::Kind::Zone;
        e.type = BossMechanics::FailureEvent::Type::MissedSoak;
        e.at = GameTime::GetGameTimeMS();
        BossMechanics::Registry::GetOrCreate(owner->GetMap()).PostFailure(e);
    }

    inline BossMechanics::Flee::Vec2 Flat(WorldObject const* o)
    {
        return { o->GetPositionX(), o->GetPositionY() };
    }

    inline Position Ground(WorldObject const* on, float x, float y)
    {
        float const z = on->GetMap()->GetHeight(on->GetPhaseMask(), x, y, on->GetPositionZ() + 5.f, true, 15.f);
        return Position(x, y, z > INVALID_HEIGHT ? z : on->GetPositionZ(), 0.f);
    }

    inline std::vector<Player*> Raid(Creature* owner)
    {
        std::vector<Player*> out;
        for (auto const& ref : owner->GetMap()->GetPlayers())
            if (Player* p = ref.GetSource(); p && p->IsAlive() && p->IsWithinDist(owner, 80.f))
                out.push_back(p);
        return out;
    }

    // The base of every driver: it finds the stand-in that summoned it, stands out of everyone's way and ticks.
    class DriverAI : public ScriptedAI
    {
    public:
        explicit DriverAI(Creature* c) : ScriptedAI(c)
        {
            me->SetReactState(REACT_PASSIVE);
            me->SetCombatMovement(false);
            me->SetUnitFlag(UNIT_FLAG_NON_ATTACKABLE | UNIT_FLAG_NOT_SELECTABLE | UNIT_FLAG_IMMUNE_TO_PC);
        }

        void AttackStart(Unit* /*who*/) override { }
        void MoveInLineOfSight(Unit* /*who*/) override { }
        void EnterEvadeMode(EvadeReason /*why*/) override { }

        void UpdateAI(uint32 diff) final
        {
            TempSummon* const summon = me->ToTempSummon();
            Creature* const boss = summon ? summon->GetSummonerCreatureBase() : nullptr;
            if (!boss || !boss->IsAlive() || _over)
                return;
            if (!_begun)
            {
                _begun = true;
                // The program puts the aura on after the summon: read here, never in the constructor.
                _otherMode = me->HasAura(Mc::kDriverModeAura);
                Begin(boss);
            }
            _ms += diff;
            Tick(boss, diff);
        }

    protected:
        virtual void Begin(Creature* boss) = 0;
        virtual void Tick(Creature* boss, uint32 diff) = 0;

        uint32 Clock() const { return _ms; }
        bool OtherMode() const { return _otherMode; }
        void Over() { _over = true; }

    private:
        uint32 _ms = 0;
        bool _begun = false;
        bool _otherMode = false;
        bool _over = false;
    };

    // The drivers of rows 3 to 10 (DrillMoltenCoreBosses.cpp). AddSC_mcore_drills calls it in the sim alone.
    void RegisterBossDrills();
    // The trash pulls (DrillMoltenCoreTrash.cpp), the same way.
    void RegisterTrashDrills();
}

#endif
