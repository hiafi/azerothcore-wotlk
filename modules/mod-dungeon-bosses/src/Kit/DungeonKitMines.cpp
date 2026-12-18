/*
 * mod-dungeon-bosses, the shared dungeon kit: two-ring mines (DungeonKitMines.h, Gnomeregan WP-KT-G).
 */

#include "DungeonKitMines.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitFields.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "StringFormat.h"
#include "Unit.h"
#include <algorithm>
#include <cmath>
#include <string>
#include <utility>

namespace DungeonKit
{
    namespace
    {
        uint32 MsOf(Milliseconds d)
        {
            return static_cast<uint32>(std::max<int64>(0, d.count()));
        }

        void Say(TwoRingMineSpec const& spec, char const* what, std::string const& detail)
        {
            LogMechanic(spec.dungeon, spec.boss, (std::string(spec.name) + "-" + what).c_str(), detail);
        }
    }

    void TwoRingMines::Configure(TwoRingMineSpec spec)
    {
        _spec = std::move(spec);
    }

    uint32 TwoRingMines::Add(Creature* owner, Position const& at)
    {
        if (!owner || !owner->IsInWorld() || !MineRings{ _spec.triggerYd, _spec.blastYd }.Valid())
            return 0;
        uint32 const id = _nextId++;

        // The trigger: the registry's mine, telegraph-only (the blast is the kit's). Players only, as every kind.
        BossMechanics::MechanicRef trigger = Mechanic::Mine(owner, at, _spec.triggerYd, _spec.arm, _spec.grace);
        if (!trigger.IsValid())
            return 0;
        std::weak_ptr<std::vector<uint32>> queue = _tripped;
        trigger.ZTolerance(_spec.zBand).OnResolve([queue, id](BossMechanics::ResolveResult const& r)
        {
            if (r.fizzled)
                return;
            if (std::shared_ptr<std::vector<uint32>> q = queue.lock())
                q->push_back(id);     // the blast waits for Update: no registration inside the resolve
        });
        if (_spec.triggerColor)
            trigger.Color(*_spec.triggerColor);
        if (_spec.tag)
            trigger.Tag(_spec.tag);
        if (_spec.configureTrigger)
            _spec.configureTrigger(trigger);

        Entry e;
        e.id = id;
        e.at = at;
        e.spec = _spec;
        e.trigger = trigger.Handle();

        // The blast ring: lasting, telegraph-only, outline only; it warns over the arming and keeps the bots out.
        // blastHotOnDetonate (GN2 A): the same outline as a Decoy, which the bots never see (drawBlast false: no ring).
        bool const decoy = _spec.blastHotOnDetonate;
        if (!decoy || _spec.drawBlast)
        {
            BossMechanics::MechanicRef ring = Mechanic::Circle(owner, at, _spec.blastYd, _spec.arm);
            if (ring.IsValid())
            {
                if (decoy)
                    ring.Decoy();
                ring.Persistent(Milliseconds(kForeverMs), Milliseconds(0)).NoFillTimer().ZTolerance(_spec.zBand);
                if (!_spec.drawBlast)
                    ring.NoTelegraph();
                if (_spec.blastColor)
                    ring.Color(*_spec.blastColor);
                if (uint32 const tag = _spec.blastTag ? _spec.blastTag : _spec.tag)
                    ring.Tag(tag);      // RF7 N3: the Decoy outline keeps the blast ring's tag
                if (_spec.configureBlast && !decoy)
                    _spec.configureBlast(ring);
                e.ring = ring.Handle();
            }
        }

        _book.Add(id, _nowMs, MsOf(_spec.arm), MsOf(_spec.life));
        _mines.push_back(std::move(e));
        if (decoy && _heat.Covers(_book.ArmAt(id), _nowMs))
            Heat(owner, _mines.back());     // laid under a running bar that will set it off
        Say(_spec, "add", Acore::StringFormat("id={} at=({:.1f}, {:.1f}) trigger={:.1f}yd blast={:.1f}yd arm={}ms "
            "life={}ms live={}{}", id, at.GetPositionX(), at.GetPositionY(), _spec.triggerYd, _spec.blastYd,
            MsOf(_spec.arm), MsOf(_spec.life), _mines.size(), decoy ? " ring=detonator-only" : ""));
        return id;
    }

    void TwoRingMines::Heat(Creature* owner, Entry& e)
    {
        if (e.hot || !e.spec.blastHotOnDetonate || !owner)
            return;
        // RF7 I1: it resolves at the land (the bots' view times it as the real blast) and stays hot for two slacks.
        BlastHeat::RingTiming const t = _heat.RingAt(_nowMs, MsOf(e.spec.hotSlack));
        if (!t.warnMs)
            return;     // the bar has landed: nothing left to keep out of
        BossMechanics::MechanicRef hot = Mechanic::Circle(owner, e.at, e.spec.blastYd, Milliseconds(t.warnMs));
        if (!hot.IsValid())
            return;
        hot.Persistent(Milliseconds(t.holdMs), Milliseconds(0)).NoTelegraph().NoFillTimer().ZTolerance(e.spec.zBand);
        if (uint32 const tag = e.spec.blastTag ? e.spec.blastTag : e.spec.tag)
            hot.Tag(tag);
        if (e.spec.configureBlast)
            e.spec.configureBlast(hot);
        e.hot = hot.Handle();
    }

    void TwoRingMines::CoolAll(Creature* owner)
    {
        for (Entry& e : _mines)
        {
            if (e.hot && owner)
                Mechanic::Cancel(owner, e.hot);
            e.hot = {};
        }
    }

    uint32 TwoRingMines::HeatBlastRings(Creature* owner, Milliseconds bar, bool armedOnly)
    {
        if (!owner || !owner->IsInWorld())
            return 0;
        _heat.Arm(_nowMs, MsOf(bar), MsOf(_spec.hotSlack), armedOnly);
        uint32 n = 0;
        for (Entry& e : _mines)
        {
            if (!e.spec.blastHotOnDetonate || !_heat.Covers(_book.ArmAt(e.id), _nowMs))
                continue;
            Heat(owner, e);
            if (e.hot)
                ++n;
        }
        Say(_spec, "rings-hot", Acore::StringFormat("hot={} live={} bar={}ms", n, _mines.size(), MsOf(bar)));
        return n;
    }

    void TwoRingMines::CoolBlastRings(Creature* owner)
    {
        bool const any = HotCount() > 0;
        _heat.Stop();
        CoolAll(owner);
        if (any)
            Say(_spec, "rings-cool", Acore::StringFormat("live={}", _mines.size()));
    }

    std::size_t TwoRingMines::HotCount() const
    {
        return static_cast<std::size_t>(std::count_if(_mines.begin(), _mines.end(),
            [](Entry const& e) { return static_cast<bool>(e.hot); }));
    }

    void TwoRingMines::Update(Creature* owner, uint32 diff)
    {
        _nowMs += diff;
        if (!owner || !owner->IsInWorld())
            return;
        if (!_tripped->empty())
        {
            std::vector<uint32> tripped = std::move(*_tripped);
            _tripped->clear();
            for (uint32 const id : tripped)
                if (_book.Has(id))
                    Blast(owner, id, true);
        }
        for (uint32 const id : _book.Expired(_nowMs))
        {
            Say(_spec, "fizzle", Acore::StringFormat("id={} after life", id));
            Drop(owner, id);
        }
        // The bar's window ran out without a land or a kick reported: the hot rings go.
        if (!_heat.Live(_nowMs) && HotCount() > 0)
            CoolBlastRings(owner);
        // KT-MAR (F80): the dig steps after the blasts (a mine that blew this tick never moves).
        StepDig(owner, diff);
    }

    void TwoRingMines::Blast(Creature* owner, uint32 id, bool tripped)
    {
        auto it = std::find_if(_mines.begin(), _mines.end(), [id](Entry const& e) { return e.id == id; });
        if (it == _mines.end())
            return;
        Entry const e = *it;
        Drop(owner, id);

        GuidSet hit;
        Vec2 const center{ e.at.GetPositionX(), e.at.GetPositionY() };
        for (auto const& ref : owner->GetMap()->GetPlayers())
        {
            Player* player = ref.GetSource();
            if (!player || !player->IsInWorld() || !player->IsAlive() || player->IsGameMaster())
                continue;
            if (InBlast(center, e.at.GetPositionZ(), { player->GetPositionX(), player->GetPositionY() },
                    player->GetPositionZ(), e.spec.blastYd, e.spec.zBand))
                hit.insert(player->GetGUID());
        }
        if (!hit.empty())
        {
            RegistryHitSpec h;
            h.pct = e.spec.pct;
            h.tankPct = e.spec.tankPct;
            h.school = e.spec.school;
            h.spellId = e.spec.spellId;
            h.weakened = e.spec.weakened;
            h.rider = e.spec.rider;
            h.tag = e.spec.tag;
            h.onHit = e.spec.onHit;
            RegistryHit(owner, hit, h);
        }
        // Gnomeregan HEROIC-13 A: where it blew and who it hit, on the same line.
        std::string names;
        for (ObjectGuid const& guid : hit)
        {
            Player const* player = ObjectAccessor::GetPlayer(*owner, guid);
            names += Acore::StringFormat("{}{}", names.empty() ? "" : ",",
                player ? player->GetName() : guid.ToString());
        }
        Say(e.spec, "blast", Acore::StringFormat("id={} by={} hits={} live={} at=({:.1f}, {:.1f}) names={}", id,
            tripped ? "trigger" : "detonator", hit.size(), _mines.size(), center.x, center.y,
            names.empty() ? "-" : names));
        if (e.spec.onBlast)
            e.spec.onBlast(owner, id, e.at, hit, tripped);
    }

    void TwoRingMines::Drop(Creature* owner, uint32 id)
    {
        _book.Remove(id);
        _dig.Drop(id);
        auto it = std::find_if(_mines.begin(), _mines.end(), [id](Entry const& e) { return e.id == id; });
        if (it == _mines.end())
            return;
        if (owner)
        {
            if (it->trigger)
                Mechanic::Cancel(owner, it->trigger);
            if (it->ring)
                Mechanic::Cancel(owner, it->ring);
            if (it->hot)
                Mechanic::Cancel(owner, it->hot);
        }
        _mines.erase(it);
    }

    bool TwoRingMines::Detonate(Creature* owner, uint32 id)
    {
        if (!owner || !owner->IsInWorld() || !_book.Has(id))
            return false;
        Blast(owner, id, false);
        return true;
    }

    uint32 TwoRingMines::DetonateAll(Creature* owner, bool armedOnly)
    {
        if (!owner || !owner->IsInWorld())
            return 0;
        uint32 n = 0;
        for (uint32 const id : _book.Detonations(_nowMs, armedOnly))
            if (Detonate(owner, id))
                ++n;
        Say(_spec, "detonate-all", Acore::StringFormat("blown={} armedOnly={} left={}", n, armedOnly, _mines.size()));
        return n;
    }

    void TwoRingMines::Remove(Creature* owner, uint32 id)
    {
        if (_book.Has(id))
            Say(_spec, "fizzle", Acore::StringFormat("id={} removed", id));
        Drop(owner, id);
    }

    void TwoRingMines::Clear(Creature* owner)
    {
        EndDig(owner, "clear");
        for (uint32 const id : _book.Ids())
            Drop(owner, id);
        _book.Clear();
        _heat.Stop();
        _mines.clear();
        _tripped->clear();
        _nowMs = 0;
    }

    std::optional<Position> TwoRingMines::PositionOf(uint32 id) const
    {
        for (Entry const& e : _mines)
            if (e.id == id)
                return e.at;
        return std::nullopt;
    }

    BossMechanics::MechanicHandle TwoRingMines::TriggerOf(uint32 id) const
    {
        for (Entry const& e : _mines)
            if (e.id == id)
                return e.trigger;
        return {};
    }

    BossMechanics::MechanicHandle TwoRingMines::BlastRingOf(uint32 id) const
    {
        for (Entry const& e : _mines)
            if (e.id == id)
                return e.ring;
        return {};
    }

    BossMechanics::MechanicHandle TwoRingMines::HotRingOf(uint32 id) const
    {
        for (Entry const& e : _mines)
            if (e.id == id)
                return e.hot;
        return {};
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Maraudon KT-MAR (F80): moving mines
    // ----------------------------------------------------------------------------------------------------------------

    bool TwoRingMines::RegisterShapes(Creature* owner, Entry& e, uint32 armLeftMs)
    {
        Milliseconds const arm(std::max<uint32>(armLeftMs, 1));
        uint32 const id = e.id;
        BossMechanics::MechanicRef trigger = Mechanic::Mine(owner, e.at, e.spec.triggerYd, arm, e.spec.grace);
        if (!trigger.IsValid())
            return false;
        std::weak_ptr<std::vector<uint32>> queue = _tripped;
        trigger.ZTolerance(e.spec.zBand).OnResolve([queue, id](BossMechanics::ResolveResult const& r)
        {
            if (r.fizzled)
                return;
            if (std::shared_ptr<std::vector<uint32>> q = queue.lock())
                q->push_back(id);
        });
        if (e.spec.triggerColor)
            trigger.Color(*e.spec.triggerColor);
        if (e.spec.tag)
            trigger.Tag(e.spec.tag);
        if (e.spec.configureTrigger)
            e.spec.configureTrigger(trigger);
        e.trigger = trigger.Handle();

        bool const decoy = e.spec.blastHotOnDetonate;
        if (!decoy || e.spec.drawBlast)
        {
            BossMechanics::MechanicRef ring = Mechanic::Circle(owner, e.at, e.spec.blastYd, arm);
            if (ring.IsValid())
            {
                if (decoy)
                    ring.Decoy();
                ring.Persistent(Milliseconds(kForeverMs), Milliseconds(0)).NoFillTimer().ZTolerance(e.spec.zBand);
                if (!e.spec.drawBlast)
                    ring.NoTelegraph();
                if (e.spec.blastColor)
                    ring.Color(*e.spec.blastColor);
                if (uint32 const tag = e.spec.blastTag ? e.spec.blastTag : e.spec.tag)
                    ring.Tag(tag);
                if (e.spec.configureBlast && !decoy)
                    e.spec.configureBlast(ring);
                e.ring = ring.Handle();
            }
        }
        return true;
    }

    bool TwoRingMines::Move(Creature* owner, uint32 id, Position const& to)
    {
        if (!owner || !owner->IsInWorld() || !_book.Has(id))
            return false;
        auto it = std::find_if(_mines.begin(), _mines.end(), [id](Entry const& e) { return e.id == id; });
        if (it == _mines.end())
            return false;
        Entry& e = *it;
        if (e.trigger)
            Mechanic::Cancel(owner, e.trigger);
        if (e.ring)
            Mechanic::Cancel(owner, e.ring);
        if (e.hot)
            Mechanic::Cancel(owner, e.hot);
        e.trigger = {};
        e.ring = {};
        e.hot = {};
        e.at = to;
        std::optional<uint32> const armAt = _book.ArmAt(id);
        uint32 const armLeft = armAt && *armAt > _nowMs ? *armAt - _nowMs : 0;
        if (!RegisterShapes(owner, e, armLeft))
        {
            Say(_spec, "fizzle", Acore::StringFormat("id={} move refused at=({:.1f}, {:.1f})", id,
                to.GetPositionX(), to.GetPositionY()));
            Drop(owner, id);
            return false;
        }
        return true;
    }

    bool TwoRingMines::DigActive() const
    {
        return static_cast<bool>(_digGoal);
    }

    uint32 TwoRingMines::Dig(Creature* owner, Unit* goal, MineDigSpec spec)
    {
        if (!owner || !owner->IsInWorld() || !goal || !goal->IsInWorld() || !goal->IsAlive()
            || goal->GetMap() != owner->GetMap())
            return 0;
        if (DigActive())
            EndDig(owner, "replaced");

        std::vector<MineSpot> spots;
        spots.reserve(_mines.size());
        for (Entry const& e : _mines)
            spots.push_back({ e.id, { e.at.GetPositionX(), e.at.GetPositionY() }, e.at.GetPositionZ(),
                _book.Armed(e.id, _nowMs) });
        std::vector<uint32> ids = DiggersWithin(spots, { goal->GetPositionX(), goal->GetPositionY() },
            goal->GetPositionZ(), spec.withinYd, spec.zBand, spec.armedOnly);
        uint32 const n = uint32(ids.size());
        Say(_spec, "dig", Acore::StringFormat("goal={} diggers={} live={} within={:.1f}yd speed={:.1f}",
            goal->GetName(), n, _mines.size(), spec.withinYd, spec.speed));
        if (!n)
            return 0;
        _digSpec = std::move(spec);
        _digGoal = goal->GetGUID();
        _digStepMs = 0;
        _dig.Begin(std::move(ids), _nowMs, MsOf(_digSpec.duration), _digSpec.speed, _digSpec.stopYd);
        return n;
    }

    void TwoRingMines::StopDig(Creature* owner)
    {
        EndDig(owner, "stop");
    }

    void TwoRingMines::EndDig(Creature* owner, char const* why)
    {
        if (!DigActive())
            return;
        _dig.Stop();
        _digGoal.Clear();
        _digStepMs = 0;
        Say(_spec, "dig-end", why);
        auto const onEnd = _digSpec.onEnd;     // a copy: the callback may start a new dig
        if (onEnd && owner)
            onEnd(owner);
    }

    void TwoRingMines::StepDig(Creature* owner, uint32 diff)
    {
        if (!DigActive())
            return;
        if (!_dig.Live(_nowMs))
        {
            EndDig(owner, "time");
            return;
        }
        Unit* goal = ObjectAccessor::GetUnit(*owner, _digGoal);
        if (!goal || !goal->IsInWorld() || !goal->IsAlive() || goal->GetMap() != owner->GetMap())
        {
            EndDig(owner, "goal-gone");
            return;
        }
        _digStepMs += diff;
        if (_digStepMs < MsOf(_digSpec.step))
            return;
        uint32 const dt = _digStepMs;
        _digStepMs = 0;
        Vec2 const target{ goal->GetPositionX(), goal->GetPositionY() };
        std::vector<uint32> const ids = _dig.Ids();
        for (uint32 const id : ids)
        {
            std::optional<Position> const at = PositionOf(id);
            if (!at)
            {
                _dig.Drop(id);
                continue;
            }
            Vec2 const from{ at->GetPositionX(), at->GetPositionY() };
            Vec2 const next = DigStep(from, target, _dig.Speed(), dt, _dig.StopYd());
            if (Distance(from, next) < 0.05f)
                continue;
            float z = at->GetPositionZ();
            float const h = owner->GetMapHeight(next.x, next.y, z + 3.f);
            if (h > INVALID_HEIGHT && std::fabs(h - z) <= _spec.zBand)
                z = h;
            Position const to(next.x, next.y, z, at->GetOrientation());
            if (Move(owner, id, to) && _digSpec.onMove)
                _digSpec.onMove(owner, id, to);
        }
    }
}
