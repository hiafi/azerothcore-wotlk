/*
 * mod-dungeon-bosses, the shared dungeon kit: DungeonKitFeast.h's engine half (promoted from Razorfen Downs'
 * RazorfenDownsKit.cpp, RFD WP-S0 P6, by Maraudon KT-MAR; behavior unchanged, the log dungeon is the spec's). Mirrored
 * stock code (AGENTS.md credit rule): none.
 */

#include "DungeonKitFeast.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "StringFormat.h"
#include "Unit.h"

namespace DungeonKit
{
    bool Feast::Begin(Creature* boss, Creature* food, FeastSpec const& spec)
    {
        if (!boss || !food || !food->IsInWorld() || Active())
            return false;

        _spec = spec;
        _stacks.SetCap(spec.tuning.stackCap);
        _food = food->GetGUID();
        _clock.Begin(spec.tuning);
        if (spec.how == FeastHow::BossWalks)
            boss->GetMotionMaster()->MovePoint(kFeastPointId, food->GetPosition());
        else
            food->GetMotionMaster()->MovePoint(kFeastPointId, boss->GetPosition());
        LogMechanic(_spec.logDungeon.c_str(), _spec.logPrefix.c_str(), "feast-start",
            Acore::StringFormat("food={} how={} stacks={}", food->GetEntry(),
                spec.how == FeastHow::BossWalks ? "walk" : "pull", _stacks.Stacks()));
        if (_spec.onStart)
            _spec.onStart(boss, food);
        return true;
    }

    void Feast::Update(Creature* boss, uint32 diff)
    {
        if (!boss || !Active())
            return;

        Creature* food = ObjectAccessor::GetCreature(*boss, _food);
        if (!food || !food->IsInWorld())
        {
            Fail(boss, "food-gone");
            return;
        }
        switch (_clock.Update(diff, boss->GetDistance2d(food)))
        {
            case FeastStep::Arrived:
                if (_spec.how == FeastHow::BossWalks)
                    boss->StopMoving();
                else
                    food->StopMoving();
                boss->SetFacingToObject(food);
                if (_spec.onArrive)
                    _spec.onArrive(boss, food);
                break;
            case FeastStep::Meal:
            {
                uint32 const heal = HealAmount(boss->GetMaxHealth(), _spec.tuning.healPct);
                if (heal && boss->IsAlive())
                    boss->ModifyHealth(int32(heal));
                bool const grew = !_stacks.AtCap();
                uint32 const stacks = _stacks.Eat();
                if (grew && _spec.stackSpell)
                    boss->CastSpell(boss, _spec.stackSpell, true);
                LogMechanic(_spec.logDungeon.c_str(), _spec.logPrefix.c_str(), "feast-meal",
                    Acore::StringFormat("food={} heal={} stacks={} cap={}", food->GetEntry(), heal, stacks,
                        _stacks.Cap()));
                if (_spec.onMeal)
                    _spec.onMeal(boss, food);
                break;
            }
            case FeastStep::TimedOut:
                Fail(boss, "timeout");
                break;
            default:
                break;
        }
    }

    void Feast::Stop()
    {
        _clock.Stop();
        _food.Clear();
    }

    void Feast::Fail(Creature* boss, char const* why)
    {
        ObjectGuid const food = _food;
        Stop();
        LogMechanic(_spec.logDungeon.c_str(), _spec.logPrefix.c_str(), "feast-fail", why);
        if (_spec.onFail)
            _spec.onFail(boss, food);
    }
}
