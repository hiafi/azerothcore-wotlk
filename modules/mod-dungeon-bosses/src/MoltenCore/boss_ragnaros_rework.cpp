/*
 * mod-dungeon-bosses, Molten Core D10: Ragnaros (docs/dungeons/molten-core-ragnaros-rework.md; HANDOFF 3.2, 3.6, 3.7).
 * A stub by WP-S0; D10 owns this file. McRaidBossAI (MoltenCoreKit.h) already does the health per player, the pull,
 * evade and kill lines, the reset, the carried brands and the embers; the fight is D10's. No creature is bound to this
 * script yet: D10's data does that.
 *
 * It also holds the registry of RagnarosFight.h. D10 makes the AI a RagnarosFight too, creates the package in OnPull
 * when HardMode(), and calls its hooks.
 */

#include "Chat.h"
#include "ChatCommand.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "Map.h"
#include "MoltenCoreKit.h"
#include "MoltenCoreRework.h"
#include "MoltenCoreShared.h"
#include "MoltenCoreTestCommand.h"
#include "RagnarosFight.h"
#include "RagnarosLogic.h"
#include <memory>
#include <utility>

using namespace Acore::ChatCommands;

namespace
{
    using namespace McRagnaros;

    struct boss_ragnaros_rework : public MoltenCoreKit::McRaidBossAI
    {
        explicit boss_ragnaros_rework(Creature* creature) : McRaidBossAI(creature, kSlot) { }

        bool IsHardModePull() const override { return MoltenCoreRework::IsHardModePull(instance); }

        // The slot is not DONE yet: the chest reads the brands latched at his pull.
        void OnKill(Unit* /*killer*/) override { OpenBrandChest(*this); }
    };

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "", McTest::BossRun<kSlot>, SEC_GAMEMASTER, Console::No },
            { "info", McTest::BossInfo<kSlot>, SEC_GAMEMASTER, Console::No },
            { "hardmode", McTest::ArmHardMode, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

namespace McRagnaros
{
    namespace
    {
        SevenRunesFactory& Factory()
        {
            static SevenRunesFactory factory;
            return factory;
        }
    }

    void RegisterSevenRunes(SevenRunesFactory factory)
    {
        Factory() = std::move(factory);
    }

    bool SevenRunesRegistered()
    {
        return static_cast<bool>(Factory());
    }

    std::unique_ptr<SevenRunesPackage> CreateSevenRunes(RagnarosFight& fight)
    {
        return SevenRunesRegistered() ? Factory()(fight) : nullptr;
    }

    // The stub has no fight to find: D10 looks up his AI on `map`.
    RagnarosFight* FindRagnarosFight(Map* /*map*/)
    {
        return nullptr;
    }
}

void AddSC_boss_ragnaros_rework()
{
    RegisterDungeonReworkCreatureAI(boss_ragnaros_rework, kInstanceScriptName);
    McTest::RegisterBoss(kBossKeys[kSlot], TestCommands());
}
