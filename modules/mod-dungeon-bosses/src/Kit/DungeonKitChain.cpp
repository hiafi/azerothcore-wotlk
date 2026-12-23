/*
 * mod-dungeon-bosses, the shared dungeon kit: the burning chain's engine part (DungeonKitChain.h; Molten Core WP
 * KT-MC, F28).
 */

#include "DungeonKitChain.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitFields.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace DungeonKit
{
    bool LiveChain::Start(Creature* owner, Unit* a, Unit* b, ChainSpec spec)
    {
        Stop(owner);
        if (!owner || !owner->IsInWorld() || !a || !b || a == b || !a->IsAlive() || !b->IsAlive())
            return false;
        _spec = std::move(spec);
        _a = a->GetGUID();
        _b = b->GetGUID();
        _judge = CrossingJudge(_spec.width / 2.f);
        _active = true;
        SetLit(owner, true);
        return true;
    }

    void LiveChain::Light(Creature* owner, Unit* a, Unit* b)
    {
        Milliseconds const left = _spec.life.count() > 0
            ? std::max(Milliseconds(kPollMs), _spec.life - Milliseconds(_ageMs)) : kWholeFight;
        BossMechanics::Eligibility who;
        who.excludeAuras = _spec.excludeAuras;
        _zone = Mechanic::Line(owner, BossMechanics::Anchor(a), BossMechanics::Anchor(b), _spec.width, 0ms)
            .LiveLength().Persistent(left, 1000ms).Eligible(who).NoTelegraph().NoCross().Tag(_spec.tag);
    }

    void LiveChain::SetLit(Creature* owner, bool lit)
    {
        if (!_active || lit == _lit || !owner)
            return;
        _lit = lit;
        _judge.Clear();     // whoever stands in it as it lights is hit by the next poll
        _across.Reset();
        if (!lit)
        {
            if (_zone)
                Mechanic::Cancel(owner, _zone);
            _zone = {};
            return;
        }
        Unit* a = ObjectAccessor::GetUnit(*owner, _a);
        Unit* b = ObjectAccessor::GetUnit(*owner, _b);
        if (a && b)
            Light(owner, a, b);
    }

    void LiveChain::Update(Creature* owner, uint32 diff)
    {
        if (!_active || !owner || !owner->IsInWorld())
            return;
        _ageMs += diff;
        _pollMs += diff;
        if (_pollMs < kPollMs)
            return;
        _pollMs = 0;

        Unit* a = ObjectAccessor::GetUnit(*owner, _a);
        Unit* b = ObjectAccessor::GetUnit(*owner, _b);
        if (!a || !b || !a->IsAlive() || !b->IsAlive())
        {
            Finish(owner, true);
            return;
        }
        if (_spec.life.count() > 0 && _ageMs >= static_cast<uint32>(_spec.life.count()))
        {
            Finish(owner, false);
            return;
        }
        if (!_lit)
            return;

        Vec2 const from = PlaneOf(a);
        Vec2 const to = PlaneOf(b);
        GuidSet crossed;
        for (auto const& ref : owner->GetMap()->GetPlayers())
        {
            Player* p = ref.GetSource();
            if (!p || p == a || p == b)
                continue;
            uint64 const key = p->GetGUID().GetRawValue();
            bool const out = !p->IsAlive() || p->IsGameMaster() || std::any_of(_spec.excludeAuras.begin(),
                _spec.excludeAuras.end(), [p](uint32 aura) { return p->HasAura(aura); });
            if (out)
            {
                _judge.Forget(key);
                continue;
            }
            ChainSpot const spot = SpotOnChain(from, to, PlaneOf(p));
            float const t = spot.length > 0.01f ? std::clamp(spot.along / spot.length, 0.f, 1.f) : 0.f;
            float const lineZ = a->GetPositionZ() + (b->GetPositionZ() - a->GetPositionZ()) * t;
            if (std::abs(p->GetPositionZ() - lineZ) > _spec.zBand)
            {
                _judge.Forget(key);
                continue;
            }
            if (_judge.Observe(key, spot))
                crossed.insert(p->GetGUID());
        }
        if (crossed.empty())
            return;
        RegistryHitSpec hit;
        hit.pct = _spec.pct;
        hit.tankPct = _spec.tankPct;
        hit.school = _spec.school;
        hit.spellId = _spec.spellId;
        hit.weakened = _spec.weakened;
        hit.tag = _spec.tag;
        hit.onHit = _spec.onCross;
        RegistryHit(owner, crossed, hit);
    }

    void LiveChain::Finish(Creature* owner, bool gone)
    {
        auto const onEnd = _spec.onEnd;
        ObjectGuid const a = _a;
        ObjectGuid const b = _b;
        Stop(owner);
        if (onEnd)
            onEnd(a, b, gone);
    }

    void LiveChain::Stop(Creature* owner)
    {
        if (owner && _zone)
            Mechanic::Cancel(owner, _zone);
        _zone = {};
        _judge.Clear();
        _across.Reset();
        _pollMs = 0;
        _ageMs = 0;
        _acrossAtMs = 0;
        _active = false;
        _lit = false;
    }

    uint32 LiveChain::AcrossMs(Creature* owner, Position const& center, float radius)
    {
        if (!Lit() || !owner)
            return 0;
        Unit const* a = ObjectAccessor::GetUnit(*owner, _a);
        Unit const* b = ObjectAccessor::GetUnit(*owner, _b);
        if (!a || !b)
            return 0;
        uint32 const diff = _ageMs - std::min(_ageMs, _acrossAtMs);
        _acrossAtMs = _ageMs;
        return _across.Observe(PlaneOf(a), PlaneOf(b), { center.GetPositionX(), center.GetPositionY() }, radius, diff);
    }
}
