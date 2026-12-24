/*
 * mod-dungeon-bosses, Molten Core: MoltenCoreKit.h's engine half (WP KT-MC; HANDOFF 3.11). Mirrored stock code
 * (AGENTS.md credit rule): none; the shapes follow the shared kit and this repo's earlier dungeons.
 */

#include "MoltenCoreKit.h"
#include "Brands.h"
#include "Creature.h"
#include "InstanceScript.h"
#include "Log.h"
#include "Map.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "Trash.h"
#include "UnitScript.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <limits>
#include <map>
#include <mutex>

namespace MoltenCoreKit
{
    namespace
    {
        constexpr uint8 kSchoolFire = 2;
        constexpr float kPullerHealthPct = 60.f;
        constexpr uint32 kBurstSlackMs = 500;           // past the clock, when the registry gave no answer
        constexpr float kNoRangePick = 1.0e6f;          // a pick rule nobody satisfies

        Milliseconds Ms(uint32 ms)
        {
            return Milliseconds(ms);
        }

        void Say(char const* key, char const* mechanic, std::string const& detail)
        {
            DungeonKit::LogMechanic(kLogDungeon, key, mechanic, detail);
        }

        bool Fighting(Creature const* c)
        {
            return c && c->IsInWorld() && c->IsAlive() && !c->IsInEvadeMode();
        }

        // ---- the marches by unit (creature guids repeat between instances: the map key goes with them) ----
        using UnitKey = std::pair<uint64, uint64>;

        struct MarchBook
        {
            std::mutex lock;
            std::map<UnitKey, FireswornMarch*> byUnit;
        };

        MarchBook& Marches()
        {
            static MarchBook book;
            return book;
        }

        // ---- the burnable curses ----
        constexpr std::size_t kMaxCurses = 8;
        std::array<std::atomic<uint32>, kMaxCurses> gCurses{};

        struct BurnBook
        {
            std::mutex lock;
            std::map<std::pair<uint64, uint32>, BurnQueue> byMapAndSpell;
        };

        BurnBook& Burns()
        {
            static BurnBook book;
            return book;
        }
    }

    bool CountsAsPlayer(Player const* player)
    {
        return player && player->IsInWorld() && player->IsAlive() && !player->IsGameMaster() && !player->IsSpectator();
    }

    std::vector<Player*> LivingPlayers(WorldObject const* on, float yd)
    {
        std::vector<Player*> out;
        if (!on || !on->IsInWorld())
            return out;
        for (auto const& ref : on->GetMap()->GetPlayers())
            if (Player* p = ref.GetSource(); CountsAsPlayer(p) && on->GetExactDist2d(p) <= yd)
                out.push_back(p);
        return out;
    }

    Position DrySpot(Unit const* on, Position const& at)
    {
        if (!on || !on->IsInWorld())
            return at;
        std::optional<Position> const dry = Mechanic::DryFloorNear(on, at);
        return dry ? *dry : at;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // McRaidBossAI
    // ----------------------------------------------------------------------------------------------------------------

    McRaidBossAI::McRaidBossAI(Creature* creature, uint32 slot) : RaidBossAI(creature, slot, FrameSpec(slot)),
        _slot(slot), _brands(std::make_unique<BrandDirector>())
    {
    }

    McRaidBossAI::~McRaidBossAI() = default;

    std::vector<Creature*> McRaidBossAI::FightEnemies()
    {
        std::vector<Creature*> out;
        if (Fighting(me))
            out.push_back(me);
        for (ObjectGuid const& guid : summons)
            if (Creature* c = ObjectAccessor::GetCreature(*me, guid); Fighting(c) && c->IsInCombat()
                && !c->HasUnitFlag(UNIT_FLAG_NON_ATTACKABLE))
                out.push_back(c);
        return out;
    }

    bool McRaidBossAI::OutOfPlay(Player const* player) const
    {
        return _slot < kBossCount && player && !ArenaFor(_slot).Contains({ player->GetPositionX(),
            player->GetPositionY() }, player->GetPositionZ());
    }

    void McRaidBossAI::FrameTick(uint32 /*diff*/)
    {
        NoAssist(me);
    }

    void McRaidBossAI::FramePulled(Unit* /*who*/)
    {
        BrandFight fight;
        fight.slot = _slot;
        fight.held = Held();
        fight.healthPct = HealthScalePct();
        fight.busy = [this](uint32 brand) { return BrandBusy(brand); };
        fight.enemies = [this]() { return FightEnemies(); };
        fight.markAuras = [this]() { return MarkAuras(); };
        fight.outOfPlay = [this](Player const* p) { return OutOfPlay(p); };
        _brands->FightBegan(me, std::move(fight));
    }

    void McRaidBossAI::FrameUpdate(uint32 diff)
    {
        _brands->Update(me, diff);
    }

    void McRaidBossAI::FrameEnding(DungeonKit::Raid::FightEnd /*why*/)
    {
        _brands->FightEnded(me);
    }

    void McRaidBossAI::FrameKilled(Unit* /*killer*/)
    {
        GrantEmbers(instance, _slot);       // logs its own line; the slot is not DONE yet
    }

    // ----------------------------------------------------------------------------------------------------------------
    // LavaPools
    // ----------------------------------------------------------------------------------------------------------------

    BossMechanics::MechanicHandle LavaPools::Mark(Creature* owner, Player* player, uint32 markMs, uint32 markAura,
        uint32 tag)
    {
        if (!owner || !CountsAsPlayer(player))
            return {};
        DungeonKit::ImpactSpec impact;          // telegraph only: the pool is the hit
        impact.pct = 0.f;
        impact.weakened = false;
        impact.tag = tag;
        ObjectGuid const carrier = player->GetGUID();
        BossMechanics::MechanicHandle const h = DungeonKit::FollowThenLand(owner, player, _spec.radius, Ms(markMs),
            impact, [this, carrier](Creature* boss, Position const& spot, BossMechanics::ResolveResult const&)
            {
                if (boss && CountsAsPlayer(ObjectAccessor::GetPlayer(*boss, carrier)))
                    _dropped.push_back(spot);
            }).DropSpot(BossMechanics::DropSpotRule().Away()).Color(BossMechanics::Color::Green).Handle();
        if (!h)
            return h;
        _falling.Add(h, markMs);
        if (markAura)
        {
            if (Aura* aura = owner->AddAura(markAura, player))
                aura->SetDuration(int32(markMs));
            _marks.push_back({ carrier, markAura, markMs });
        }
        return h;
    }

    uint32 LavaPools::Drop(Creature* owner, Position const& at)
    {
        if (!owner || !owner->IsInWorld())
            return 0;
        if (!_set)
        {
            _set = Mechanic::ZoneSet(owner, BossMechanics::ZoneSets::Spec().Tick(Ms(_spec.tickMs)))
                .Damage(_spec.pct).TankDamage(_spec.pct).School(_spec.school).Spell(_spec.burnSpell)
                .Eligible(_spec.who).Color(_spec.color).Tag(_spec.tag)
                .OnHit([onHit = _spec.onHit](Unit* hit)
                {
                    if (onHit)
                        onHit(hit);
                }).Handle();
            if (!_set)
                return 0;
        }
        Position const spot = DrySpot(owner, at);
        uint32 const id = Mechanic::ZoneSetAdd(owner, _set, spot, _spec.radius, 0ms, Ms(_spec.lifeMs));
        if (!id)
            return 0;
        Pool pool;
        pool.id = id;
        pool.at = spot;
        pool.leftMs = _spec.lifeMs;
        if (_spec.lookSpell)
            if (Creature* look = owner->SummonCreature(NPC_KIT_STALKER, spot, TEMPSUMMON_MANUAL_DESPAWN))
            {
                look->SetReactState(REACT_PASSIVE);
                look->CastSpell(look, _spec.lookSpell, true);
                pool.look = look->GetGUID();
            }
        _pools.push_back(pool);
        if (_spec.onDrop)
            _spec.onDrop(id, spot);
        return id;
    }

    void LavaPools::DropLook(Creature* owner, Pool const& pool)
    {
        if (Creature* look = owner && pool.look ? ObjectAccessor::GetCreature(*owner, pool.look) : nullptr)
            look->DespawnOrUnsummon();
    }

    bool LavaPools::Remove(Creature* owner, uint32 id)
    {
        auto const it = std::find_if(_pools.begin(), _pools.end(), [id](Pool const& p) { return p.id == id; });
        if (it == _pools.end())
            return false;
        Pool const gone = *it;
        _pools.erase(it);
        if (owner && _set)
            Mechanic::ZoneSetRemove(owner, _set, id);
        DropLook(owner, gone);
        return true;
    }

    bool LavaPools::Detonate(Creature* owner, uint32 id, PoolBlastSpec const& blast)
    {
        auto const it = std::find_if(_pools.begin(), _pools.end(), [id](Pool const& p) { return p.id == id; });
        if (!owner || it == _pools.end() || it->lit)
            return false;
        BossMechanics::MechanicRef ref = Mechanic::Circle(owner, it->at, blast.radius, Ms(blast.warnMs));
        ref.Damage(blast.pct).TankDamage(blast.pct).School(_spec.school).Tag(blast.tag);
        if (blast.spellId)
            ref.Spell(blast.spellId);
        if (blast.weakened)
            ref.Weakened();
        ref.OnResolve([this, id, blast](BossMechanics::ResolveResult const&) { _landed.emplace_back(id, blast); });
        if (!ref.IsValid())
            return false;
        it->lit = true;
        return true;
    }

    void LavaPools::Landed(Creature* owner, uint32 id, PoolBlastSpec const& blast)
    {
        auto const it = std::find_if(_pools.begin(), _pools.end(), [id](Pool const& p) { return p.id == id; });
        if (it == _pools.end())
            return;
        PoolSpot const from{ id, { it->at.GetPositionX(), it->at.GetPositionY() }, _spec.radius };
        std::vector<uint32> next;
        if (blast.chainYd > 0.f)
        {
            std::vector<uint32> done;
            for (Pool const& p : _pools)
                if (p.lit)
                    done.push_back(p.id);
            next = PoolsReached(All(), from, blast.chainYd, done);
        }
        Remove(owner, id);
        for (uint32 const other : next)
            Detonate(owner, other, blast);
    }

    void LavaPools::Update(Creature* owner, uint32 diff)
    {
        if (!owner)
            return;
        std::vector<Position> const dropped = std::move(_dropped);
        _dropped.clear();
        for (Position const& at : dropped)
            Drop(owner, at);
        _falling.Tick(diff);
        std::vector<std::pair<uint32, PoolBlastSpec>> const landed = std::move(_landed);
        _landed.clear();
        for (auto const& [id, blast] : landed)
            Landed(owner, id, blast);
        std::erase_if(_marks, [diff](Carry& m)
        {
            m.leftMs = m.leftMs > diff ? m.leftMs - diff : 0;
            return m.leftMs == 0;       // the aura ran out by itself
        });

        _pollMs += diff;
        if (_pollMs < kPollMs)
            return;
        uint32 const step = _pollMs;
        _pollMs = 0;
        if (!_spec.lifeMs)
            return;
        std::vector<uint32> over;
        for (Pool& p : _pools)
        {
            p.leftMs = p.leftMs > step ? p.leftMs - step : 0;
            if (!p.leftMs && !p.lit)
                over.push_back(p.id);
        }
        for (uint32 const id : over)
            Remove(owner, id);
    }

    void LavaPools::Clear(Creature* owner)
    {
        if (owner)
        {
            for (BossMechanics::MechanicHandle const h : _falling.TakeAll())
                Mechanic::Cancel(owner, h);
            for (Pool const& p : _pools)
                DropLook(owner, p);
            for (Carry const& m : _marks)
                if (Player* p = ObjectAccessor::GetPlayer(*owner, m.carrier))
                    p->RemoveAurasDueToSpell(m.aura);
            if (_set)
                Mechanic::Cancel(owner, _set);
        }
        _falling = {};
        _pools.clear();
        _marks.clear();
        _landed.clear();
        _dropped.clear();
        _set = {};
        _pollMs = 0;
    }

    std::vector<PoolSpot> LavaPools::All() const
    {
        std::vector<PoolSpot> out;
        for (Pool const& p : _pools)
            out.push_back({ p.id, { p.at.GetPositionX(), p.at.GetPositionY() }, _spec.radius });
        return out;
    }

    std::optional<uint32> LavaPools::At(Position const& p) const
    {
        for (Pool const& pool : _pools)
            if (pool.at.GetExactDist2d(&p) <= _spec.radius)
                return pool.id;
        return std::nullopt;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // LivingBombs
    // ----------------------------------------------------------------------------------------------------------------

    bool LivingBombs::Arm(Creature* owner, Player* carrier, BombSpec spec)
    {
        if (!owner || !CountsAsPlayer(carrier) || Carries(carrier->GetGUID()))
            return false;
        ObjectGuid const guid = carrier->GetGUID();
        BossMechanics::MechanicRef ref = Mechanic::RunOut(owner, carrier, spec.radius, Ms(spec.fuseMs));
        ref.Damage(spec.pct).TankDamage(spec.pct).School(kSchoolFire).Tag(spec.tag);
        if (spec.blastSpell)
            ref.Spell(spec.blastSpell);
        if (spec.weakened)
            ref.Weakened();
        Map* map = owner->GetMap();
        ref.OnResolve([this, map, guid](BossMechanics::ResolveResult const& r)
        {
            if (Player* p = ObjectAccessor::GetPlayer(map, guid))
                _burst.push_back({ guid, { p->GetPosition(), r } });
        });
        BossMechanics::MechanicHandle const h = ref.Handle();
        if (!h)
            return false;
        if (spec.auraSpell)
            if (Aura* aura = owner->AddAura(spec.auraSpell, carrier))
            {
                aura->SetMaxDuration(int32(spec.fuseMs));
                aura->SetDuration(int32(spec.fuseMs));
            }
        Bomb bomb;
        bomb.carrier = guid;
        bomb.leftMs = spec.fuseMs;
        bomb.run = h;
        bomb.spec = std::move(spec);
        _bombs.push_back(std::move(bomb));
        return true;
    }

    void LivingBombs::Update(Creature* owner, uint32 diff)
    {
        if (!owner)
            return;
        // The bursts the registry judged since the last update: the carrier's own hit, then the script's follow-up.
        auto const bursts = std::move(_burst);
        _burst.clear();
        for (auto const& [guid, what] : bursts)
        {
            auto const it = std::find_if(_bombs.begin(), _bombs.end(), [&guid = guid](Bomb const& b)
            {
                return b.carrier == guid;
            });
            if (it == _bombs.end())
                continue;
            Bomb const bomb = std::move(*it);
            _bombs.erase(it);
            Player* carrier = ObjectAccessor::GetPlayer(*owner, guid);
            if (carrier)
            {
                if (bomb.spec.auraSpell)
                    carrier->RemoveAurasDueToSpell(bomb.spec.auraSpell);
                if (bomb.spec.carrierPct > 0.f)
                {
                    DungeonKit::RegistryHitSpec self;
                    self.pct = bomb.spec.carrierPct;
                    self.tankPct = bomb.spec.carrierPct;
                    self.school = kSchoolFire;
                    self.spellId = bomb.spec.selfSpell;
                    self.weakened = false;      // the carrier cannot avoid it
                    self.tag = bomb.spec.tag;
                    DungeonKit::RegistryHit(owner, { guid }, self);
                }
            }
            if (bomb.spec.onBlast)
                bomb.spec.onBlast(carrier, what.first, what.second);
        }

        std::vector<Bomb> lost;
        for (auto it = _bombs.begin(); it != _bombs.end();)
        {
            it->leftMs = it->leftMs > diff ? it->leftMs - diff : 0;
            if (CountsAsPlayer(ObjectAccessor::GetPlayer(*owner, it->carrier)))
            {
                ++it;
                continue;
            }
            lost.push_back(std::move(*it));
            it = _bombs.erase(it);
        }
        for (Bomb const& bomb : lost)
        {
            Mechanic::Cancel(owner, bomb.run);
            if (bomb.spec.onLost)
                bomb.spec.onLost(bomb.carrier);
        }
    }

    bool LivingBombs::Disarm(Creature* owner, ObjectGuid carrier)
    {
        auto const it = std::find_if(_bombs.begin(), _bombs.end(), [&carrier](Bomb const& b)
        {
            return b.carrier == carrier;
        });
        if (it == _bombs.end())
            return false;
        Bomb const bomb = std::move(*it);
        _bombs.erase(it);
        if (owner)
        {
            Mechanic::Cancel(owner, bomb.run);
            if (Player* p = ObjectAccessor::GetPlayer(*owner, carrier))
                p->RemoveAurasDueToSpell(bomb.spec.auraSpell);
        }
        return true;
    }

    void LivingBombs::Clear(Creature* owner)
    {
        while (!_bombs.empty())
            Disarm(owner, _bombs.back().carrier);
        _burst.clear();
    }

    bool LivingBombs::Carries(ObjectGuid player) const
    {
        return std::any_of(_bombs.begin(), _bombs.end(), [&player](Bomb const& b) { return b.carrier == player; });
    }

    uint32 LivingBombs::LeftMs() const
    {
        uint32 least = 0;
        for (Bomb const& b : _bombs)
            if (!least || b.leftMs < least)
                least = b.leftMs;
        return least;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // FixatedRunner
    // ----------------------------------------------------------------------------------------------------------------

    bool FixatedRunner::Start(Creature* owner, Creature* chaser, Unit* target, RunnerSpec spec)
    {
        if (!owner || !chaser || !target)
            return false;
        Stop(owner);
        _spec = std::move(spec);
        _owner = owner->GetGUID();
        _body = chaser->GetGUID();
        _spec.chase.onArrive = [this](Creature* c, Unit* t)
        {
            if (_spec.onArrive)
                _spec.onArrive(c, t);
        };
        _spec.chase.onTarget = [this](Creature* c, Unit* t) { Aimed(c, t); };
        _spec.chase.onEnd = [this](Creature* c, DungeonKit::ChaseEnd why)
        {
            if (why == DungeonKit::ChaseEnd::NoTarget && _spec.pickNext)
                if (Unit* next = _spec.pickNext(c); next && Launch(c, next))
                    return;
            if (Creature* boss = ObjectAccessor::GetCreature(*c, _owner))
                Unmark(boss);
            if (_spec.onEnd)
                _spec.onEnd(c, why);
        };
        if (_spec.pickNext)
            _spec.chase.pick.minRange = kNoRangePick;   // the script picks, never the chaser's own threat list
        return Launch(chaser, target);
    }

    bool FixatedRunner::Launch(Creature* chaser, Unit* target)
    {
        if (!_chaser.Start(chaser, target, _spec.chase))
            return false;
        Aimed(chaser, target);
        return true;
    }

    void FixatedRunner::Unmark(Creature* owner)
    {
        if (_flee)
            Mechanic::Cancel(owner, _flee);
        _flee = {};
        if (_marked && _spec.markAura)
            if (Unit* old = ObjectAccessor::GetUnit(*owner, _marked))
                old->RemoveAurasDueToSpell(_spec.markAura);
        _marked.Clear();
    }

    void FixatedRunner::Aimed(Creature* chaser, Unit* target)
    {
        Creature* owner = ObjectAccessor::GetCreature(*chaser, _owner);
        if (!owner)
            return;
        Unmark(owner);
        if (target->IsPlayer())
        {
            _marked = target->GetGUID();
            if (_spec.markAura)
                owner->AddAura(_spec.markAura, target);
            if (_spec.fleeYd > 0.f)
            {
                BossMechanics::Eligibility who;
                who.carriers.insert(target->GetGUID());
                who.playersOnly = true;
                _flee = Mechanic::Circle(owner, BossMechanics::Anchor(chaser), _spec.fleeYd, 500ms)
                    .Persistent(DungeonKit::PuddleField::kWholeFight, 500ms).Eligible(who).NoTelegraph()
                    .Flee(BossMechanics::Flee::Spec().TowardRoles(_spec.toward).TankStays(_spec.tankStays))
                    .Tag(_spec.tag).Handle();
            }
        }
        if (_spec.onTarget)
            _spec.onTarget(chaser, target);
    }

    void FixatedRunner::Update(Creature* owner, uint32 diff)
    {
        if (!owner || !_chaser.Active())
            return;
        Creature* chaser = ObjectAccessor::GetCreature(*owner, _body);
        if (!chaser || !chaser->IsAlive())
        {
            _chaser.Stop(chaser);
            Unmark(owner);
            return;
        }
        _chaser.Update(chaser, diff);
        if (!_chaser.Active())
            Unmark(owner);
    }

    void FixatedRunner::Stop(Creature* owner)
    {
        if (owner)
        {
            _chaser.Stop(_body ? ObjectAccessor::GetCreature(*owner, _body) : nullptr);
            Unmark(owner);
        }
        _body.Clear();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // FireswornMarch
    // ----------------------------------------------------------------------------------------------------------------

    FireswornMarch::~FireswornMarch()
    {
        Finish();
    }

    void FireswornMarch::Finish()
    {
        _active = false;
        MarchBook& book = Marches();
        std::lock_guard<std::mutex> guard(book.lock);
        std::erase_if(book.byUnit, [this](auto const& row) { return row.second == this; });
    }

    FireswornMarch* FireswornMarch::Of(Creature const* unit)
    {
        if (!unit || !unit->IsInWorld())
            return nullptr;
        MarchBook& book = Marches();
        std::lock_guard<std::mutex> guard(book.lock);
        auto const it = book.byUnit.find({ DungeonKit::RaidTest::KeyOf(unit->GetMap()),
            unit->GetGUID().GetRawValue() });
        return it == book.byUnit.end() ? nullptr : it->second;
    }

    bool FireswornMarch::Start(Creature* owner, Creature* unit, Unit* goal, MarchSpec spec)
    {
        if (!owner || !unit || !goal || !unit->IsAlive())
            return false;
        if (_active)
            Stop(owner, false);
        _spec = std::move(spec);
        _clock = MarchClock(_spec.timing);
        _guard.Reset();
        _entered = false;
        _burst = {};
        _owner = owner->GetGUID();
        _body = unit->GetGUID();

        RunnerSpec run;
        run.chase.speed = _spec.speed;
        run.chase.reach = _spec.touchYd;
        run.chase.endOnArrive = true;
        run.chase.fixate = false;               // it marches and never swings
        run.fleeYd = _spec.flee ? _spec.touchYd + 3.f : 0.f;
        run.tankStays = _spec.tankStays;
        run.markAura = _spec.markAura;
        run.tag = _spec.fleeTag;
        run.pickNext = [this](Creature* c) -> Unit*
        {
            if (_spec.pickNext)
                return _spec.pickNext(c);
            std::vector<Player*> const near = LivingPlayers(c, 80.f);
            return near.empty() ? nullptr : near[urand(0, uint32(near.size()) - 1)];
        };
        run.onArrive = [this](Creature*, Unit*) { _clock.Touch(); };
        unit->SetReactState(REACT_PASSIVE);
        unit->AttackStop();
        if (!_runner.Start(owner, unit, goal, std::move(run)))
            return false;
        _active = true;
        {
            MarchBook& book = Marches();
            std::lock_guard<std::mutex> guard(book.lock);
            book.byUnit[{ DungeonKit::RaidTest::KeyOf(unit->GetMap()), _body.GetRawValue() }] = this;
        }
        if (_spec.onStep)
            _spec.onStep(unit, MarchStep::Marching);
        return true;
    }

    bool FireswornMarch::Intercept(Creature* unit, uint32& damage)
    {
        if (!_active || !unit || unit->GetGUID() != _body)
            return false;
        if (_clock.Step() != MarchStep::Marching)
        {
            damage = 0;
            return true;
        }
        return _guard.Intercept(unit, damage, [this]() { _clock.Kill(); });
    }

    // The first update after a touch or a kill: it stands where it is and the burst is drawn.
    void FireswornMarch::Enter(Creature* owner, Creature* unit)
    {
        _entered = true;
        _runner.Stop(owner);
        unit->SetUnitFlag(UNIT_FLAG_NON_ATTACKABLE);        // the kill order lets go of it
        unit->StopMoving();
        unit->GetMotionMaster()->Clear();
        unit->SetControlled(true, UNIT_STATE_ROOT);
        bool const killed = _clock.Step() == MarchStep::Kneel;
        unit->CastSpell(unit, killed ? SPELL_FIRESWORN_KNEEL : SPELL_FIRESWORN_CHANNEL, true);
        float const pct = killed ? _spec.killPct : _spec.touchPct;
        BossMechanics::MechanicRef ref = Mechanic::Circle(owner, BossMechanics::Anchor(unit), _spec.radius,
            Ms(_clock.LeftMs()));
        ref.Damage(pct).TankDamage(pct).School(kSchoolFire).Tag(_spec.burstTag);
        if (_spec.burstSpell)
            ref.Spell(_spec.burstSpell);
        if (_spec.weakened)
            ref.Weakened();
        _burst = ref.Handle();
        if (_spec.onStep)
            _spec.onStep(unit, _clock.Step());
    }

    void FireswornMarch::Update(Creature* owner, uint32 diff)
    {
        if (!_active || !owner)
            return;
        Creature* unit = ObjectAccessor::GetCreature(*owner, _body);
        if (!unit || !unit->IsAlive())
        {
            _runner.Stop(owner);
            if (_burst)
                Mechanic::Cancel(owner, _burst);
            Finish();
            return;
        }
        if (_clock.Step() == MarchStep::Marching)
        {
            _runner.Update(owner, diff);
            if (_clock.Step() == MarchStep::Marching && !_runner.Active())
            {
                // Nobody left to march on: it goes without a burst.
                Stop(owner, _spec.despawnMs != 0);
                return;
            }
        }
        if (_clock.Step() != MarchStep::Marching && !_entered)
        {
            Enter(owner, unit);
            return;                 // the clock starts with the drawn circle
        }
        if (!_clock.Update(diff))
            return;
        bool const killed = _clock.Killed();
        Position const at = unit->GetPosition();
        MarchSpec const spec = _spec;
        Finish();
        if (spec.despawnMs)
            unit->DespawnOrUnsummon(Ms(spec.despawnMs + kBurstSlackMs));
        if (spec.onStep)
            spec.onStep(unit, MarchStep::Burst);
        if (spec.onBurst)
            spec.onBurst(unit, at, killed);
    }

    void FireswornMarch::Stop(Creature* owner, bool despawn)
    {
        if (!owner)
        {
            Finish();
            return;
        }
        bool const was = _active;
        _runner.Stop(owner);
        if (was && _burst)
            Mechanic::Cancel(owner, _burst);
        _burst = {};
        if (was)
            if (Creature* unit = ObjectAccessor::GetCreature(*owner, _body))
            {
                if (despawn)
                    unit->DespawnOrUnsummon();
                else
                {
                    unit->RemoveAurasDueToSpell(SPELL_FIRESWORN_CHANNEL);
                    unit->RemoveAurasDueToSpell(SPELL_FIRESWORN_KNEEL);
                    unit->SetControlled(false, UNIT_STATE_ROOT);
                    unit->RemoveUnitFlag(UNIT_FLAG_NON_ATTACKABLE);
                }
            }
        Finish();
    }

    float FireswornMarch::YardsLeft(Creature* owner) const
    {
        float constexpr kFar = std::numeric_limits<float>::max();
        if (!_active || !owner || _clock.Step() != MarchStep::Marching)
            return kFar;
        Creature* unit = ObjectAccessor::GetCreature(*owner, _body);
        Unit* goal = ObjectAccessor::GetUnit(*owner, _runner.Target());
        return unit && goal ? std::max(0.f, unit->GetExactDist2d(goal) - _spec.touchYd) : kFar;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Standards
    // ----------------------------------------------------------------------------------------------------------------

    bool Standards::Throw(Creature* owner, Player* target)
    {
        if (!owner || !CountsAsPlayer(target))
            return false;
        owner->CastSpell(target, _spec.flightSpell, true);
        DungeonKit::ImpactSpec impact;
        impact.pct = _spec.spearPct;
        impact.tankPct = _spec.spearPct;
        impact.school = kSchoolFire;
        impact.spellId = _spec.spearSpell;
        impact.weakened = _spec.spearWeakened;
        impact.tag = _spec.spearTag;
        ObjectGuid const guid = target->GetGUID();
        BossMechanics::MechanicHandle const h = DungeonKit::FollowThenLand(owner, target, _spec.spearRadius,
            Ms(_spec.spearWarnMs), impact, [this, guid](Creature* boss, Position const& spot,
                BossMechanics::ResolveResult const&)
            {
                if (!boss)
                    return;
                // The circle spares the player it stands on: their own hit, without Weakened (they cannot dodge it).
                DungeonKit::RegistryHitSpec self;
                self.pct = _spec.spearPct;
                self.tankPct = _spec.spearPct;
                self.school = kSchoolFire;
                self.spellId = _spec.spearSpell;
                self.weakened = false;
                self.tag = _spec.spearTag;
                DungeonKit::RegistryHit(boss, { guid }, self);
                if (_spec.plant)
                    _landed.push_back(spot);
            }).Handle();
        if (h)
            _falling.Add(h, _spec.spearWarnMs);
        return bool(h);
    }

    Creature* Standards::Plant(Creature* owner, Position const& at)
    {
        if (!owner || !owner->IsInWorld())
            return nullptr;
        if (!_burn && _spec.burnPct > 0.f)
            _burn = Mechanic::ZoneSet(owner, BossMechanics::ZoneSets::Spec().Tick(Ms(_spec.burnTickMs)))
                .Damage(_spec.burnPct).TankDamage(_spec.burnPct).School(kSchoolFire).Spell(_spec.burnSpell)
                .Color(BossMechanics::Color::Orange).Tag(_spec.burnTag).Handle();
        Position const spot = DrySpot(owner, at);
        Creature* unit = owner->SummonCreature(_spec.entry, spot, TEMPSUMMON_MANUAL_DESPAWN);
        if (!unit)
            return nullptr;
        unit->SetReactState(REACT_PASSIVE);
        if (_spec.lookSpell)
            unit->CastSpell(unit, _spec.lookSpell, true);

        Standard s;
        s.unit = unit->GetGUID();
        s.at = spot;
        s.leftMs = _spec.lifeMs;
        if (_burn)
        {
            // The warning is part of its life.
            uint32 const burnMs = _spec.lifeMs > _spec.burnWarnMs ? _spec.lifeMs - _spec.burnWarnMs : _spec.lifeMs;
            s.circle = Mechanic::ZoneSetAdd(owner, _burn, spot, _spec.burnRadius, Ms(_spec.burnWarnMs), Ms(burnMs));
        }
        if (_spec.pullSpell)
        {
            DungeonKit::ClickJobSpec job;
            job.clickSpell = _spec.pullSpell;
            job.dwell = Ms(_spec.pullMs);
            job.radius = 4.f;
            job.useRangeYd = 10.f;
            job.color = BossMechanics::Color::Blue;
            job.tag = _spec.pullTag;
            job.dungeon = kLogDungeon;
            job.boss = _spec.key;
            job.name = "pull-spear";
            job.configureSoak = [](BossMechanics::MechanicRef& ref) { ref.MustMeet(); };    // it stands in its fire
            ObjectGuid const guid = s.unit;
            job.botCarriers = [this, guid](Creature*) -> std::vector<ObjectGuid>
            {
                for (Standard const& one : _standing)
                    if (one.unit == guid && one.puller)
                        return { one.puller };
                return {};
            };
            job.onDone = [this](Player* taker, Creature* target)
            {
                _pulled.emplace_back(taker->GetGUID(), target->GetGUID());
            };
            s.job = _jobs.Open(owner, unit, std::move(job));
        }
        _standing.push_back(s);
        Say(_spec.key, "standard", Acore::StringFormat("standing={}", _standing.size()));
        if (_spec.onPlant)
            _spec.onPlant(unit);
        return unit;
    }

    bool Standards::Remove(Creature* owner, ObjectGuid standard)
    {
        auto const it = std::find_if(_standing.begin(), _standing.end(), [&standard](Standard const& s)
        {
            return s.unit == standard;
        });
        if (it == _standing.end())
            return false;
        Standard const gone = *it;
        _standing.erase(it);
        if (!owner)
            return true;
        if (gone.circle)
            Mechanic::ZoneSetRemove(owner, _burn, gone.circle);
        if (gone.job)
            _jobs.Close(owner, gone.job);
        if (Creature* unit = ObjectAccessor::GetCreature(*owner, standard))
            unit->DespawnOrUnsummon(1s);        // the caster of the flight's look until the look is on its way
        return true;
    }

    Player* Standards::DefaultPuller(Creature* standard, ObjectGuid last) const
    {
        Player* best = nullptr;
        Player* again = nullptr;
        float bestYd = 0.f;
        for (Player* p : LivingPlayers(standard, 60.f))
        {
            if (!IsBotPlayer(p) || p->HasTankSpec() || p->HasHealSpec() || p->GetHealthPct() < kPullerHealthPct
                || p->HasUnitState(UNIT_STATE_CONTROLLED))
                continue;
            if (std::any_of(_standing.begin(), _standing.end(), [p, standard](Standard const& s)
                { return s.puller == p->GetGUID() && s.unit != standard->GetGUID(); }))
                continue;
            if (p->GetGUID() == last)
            {
                again = p;
                continue;
            }
            float const yd = standard->GetExactDist2d(p);
            if (!best || yd < bestYd)
            {
                best = p;
                bestYd = yd;
            }
        }
        return best ? best : again;
    }

    Creature* Standards::DefaultTarget(Player* puller, Creature* standard) const
    {
        std::vector<Creature*> const side = _spec.enemies ? _spec.enemies() : std::vector<Creature*>();
        auto const among = [&side](Unit const* u) -> Creature*
        {
            for (Creature* c : side)
                if (c == u)
                    return c;
            return nullptr;
        };
        if (puller)
        {
            if (Creature* c = among(puller->GetSelectedUnit()))
                return c;
            if (Creature* c = among(puller->GetVictim()))
                return c;
        }
        Creature* best = nullptr;
        for (Creature* c : side)
            if (!best || standard->GetExactDist2d(c) < standard->GetExactDist2d(best))
                best = c;
        return best;
    }

    void Standards::FlyAt(Creature* owner, Unit* from, Creature* target, ObjectGuid puller)
    {
        if (!owner || !target)
            return;
        Unit* source = from ? from : owner;
        source->CastSpell(target, _spec.flightSpell, true);
        float const speed = std::max(1.f, _spec.flightSpeed);
        _flights.push_back({ target->GetGUID(), puller, uint32(source->GetExactDist(target) / speed * 1000.f) });
    }

    void Standards::Pulled(Creature* owner, Player* puller, Creature* standard)
    {
        if (!owner || !standard)
            return;
        if (puller && _spec.pullPct > 0.f)
        {
            DungeonKit::RegistryHitSpec hit;
            hit.pct = _spec.pullPct;
            hit.tankPct = _spec.pullPct;
            hit.school = kSchoolFire;
            hit.spellId = _spec.pullHitSpell;
            hit.weakened = false;               // the price of the job, not a mistake
            hit.tag = _spec.pullTag;
            DungeonKit::RegistryHit(owner, { puller->GetGUID() }, hit);
        }
        Creature* target = _spec.pickTarget ? _spec.pickTarget(puller, standard) : DefaultTarget(puller, standard);
        Say(_spec.key, "pull-spear", Acore::StringFormat("by={} at={}", puller ? puller->GetName() : "?",
            target ? target->GetEntry() : 0));
        ObjectGuid const who = puller ? puller->GetGUID() : ObjectGuid::Empty;
        if (target)
            FlyAt(owner, standard, target, who);
        else if (_spec.onPierce)
            _spec.onPierce(who, nullptr);
        Remove(owner, standard->GetGUID());
    }

    // Every enemy within the standard's reach carries the aura; it runs out `inspireLingerMs` after the last one.
    void Standards::Inspire(Creature* owner)
    {
        if (!_spec.inspireSpell || !_spec.enemies || _standing.empty())
            return;
        for (Creature* c : _spec.enemies())
        {
            bool const near = std::any_of(_standing.begin(), _standing.end(), [this, c](Standard const& s)
            {
                return s.at.GetExactDist2d(c) <= _spec.inspireYd && std::fabs(s.at.GetPositionZ() - c->GetPositionZ())
                    <= 6.f;
            });
            if (!near)
                continue;
            Aura* aura = c->GetAura(_spec.inspireSpell);
            if (!aura)
            {
                aura = owner->AddAura(_spec.inspireSpell, c);
                _inspired.insert(c->GetGUID());
            }
            if (aura)
                aura->SetDuration(int32(_spec.inspireLingerMs));
        }
    }

    void Standards::Update(Creature* owner, uint32 diff)
    {
        if (!owner)
            return;
        std::vector<Position> const landed = std::move(_landed);
        _landed.clear();
        for (Position const& at : landed)
            Plant(owner, at);

        _falling.Tick(diff);
        _jobs.Update(owner, diff);
        auto const pulled = std::move(_pulled);
        _pulled.clear();
        for (auto const& [player, unit] : pulled)
            Pulled(owner, ObjectAccessor::GetPlayer(*owner, player), ObjectAccessor::GetCreature(*owner, unit));

        std::vector<Flight> arrived;
        std::erase_if(_flights, [diff, &arrived](Flight& f)
        {
            f.leftMs = f.leftMs > diff ? f.leftMs - diff : 0;
            if (f.leftMs)
                return false;
            arrived.push_back(f);
            return true;
        });
        for (Flight const& f : arrived)
        {
            Creature* target = ObjectAccessor::GetCreature(*owner, f.target);
            if (!Fighting(target))
                target = nullptr;
            if (target && _spec.piercedSpell)
            {
                AddTaken(target, _spec.piercedSpell, 1, _spec.key, _spec.piercedMax);
                _inspired.insert(target->GetGUID());        // Clear takes both auras off
            }
            if (_spec.onPierce)
                _spec.onPierce(f.puller, target);
        }

        _pollMs += diff;
        if (_pollMs < kPollMs)
            return;
        uint32 const step = _pollMs;
        _pollMs = 0;
        std::vector<ObjectGuid> over;
        for (Standard& s : _standing)
        {
            Creature* unit = ObjectAccessor::GetCreature(*owner, s.unit);
            s.ageMs += step;
            s.leftMs = s.leftMs > step ? s.leftMs - step : 0;
            if (!unit || (_spec.lifeMs && !s.leftMs))
            {
                over.push_back(s.unit);
                continue;
            }
            if (!s.job || s.ageMs < _spec.botsAfterMs)
                continue;
            Player* now = s.puller ? ObjectAccessor::GetPlayer(*owner, s.puller) : nullptr;
            s.sentMs += step;
            if (!KeepsPull(CountsAsPlayer(now), now && now->HasUnitState(UNIT_STATE_CONTROLLED), s.sentMs,
                now ? now->GetExactDist2d(unit) : 0.f))
            {
                Player* next = _spec.pickPuller ? _spec.pickPuller(unit) : DefaultPuller(unit, s.puller);
                s.puller = next ? next->GetGUID() : ObjectGuid::Empty;
                s.sentMs = 0;
            }
            if (s.puller && !s.named)
                s.named = _jobs.NameForBots(owner, s.job);
        }
        for (ObjectGuid const& guid : over)
            Remove(owner, guid);
        Inspire(owner);
    }

    void Standards::Clear(Creature* owner)
    {
        while (!_standing.empty())
            Remove(owner, _standing.back().unit);
        _jobs.Clear(owner);
        if (owner)
        {
            for (BossMechanics::MechanicHandle const h : _falling.TakeAll())
                Mechanic::Cancel(owner, h);
            if (_burn)
                Mechanic::Cancel(owner, _burn);
            for (ObjectGuid const& guid : _inspired)
                if (Creature* c = ObjectAccessor::GetCreature(*owner, guid))
                {
                    c->RemoveAurasDueToSpell(_spec.inspireSpell);
                    if (_spec.piercedSpell)
                        c->RemoveAurasDueToSpell(_spec.piercedSpell);
                }
        }
        _burn = {};
        _falling = {};
        _inspired.clear();
        _flights.clear();
        _landed.clear();
        _pulled.clear();
        _pollMs = 0;
    }

    std::vector<ObjectGuid> Standards::Standing() const
    {
        std::vector<ObjectGuid> out;
        for (Standard const& s : _standing)
            out.push_back(s.unit);
        return out;
    }

    bool Standards::Near(Position const& p) const
    {
        return std::any_of(_standing.begin(), _standing.end(), [this, &p](Standard const& s)
        {
            return s.at.GetExactDist2d(&p) <= _spec.burnRadius;
        });
    }

    // ----------------------------------------------------------------------------------------------------------------
    // HealingCurse
    // ----------------------------------------------------------------------------------------------------------------

    void RegisterBurnableCurse(uint32 spell)
    {
        for (std::atomic<uint32>& slot : gCurses)
        {
            uint32 empty = 0;
            if (slot.load() == spell || slot.compare_exchange_strong(empty, spell))
                return;
        }
        LOG_ERROR(DungeonKit::kLogCategory, "mc kit: no room for burnable curse {} ({} at most)", spell, kMaxCurses);
    }

    uint32 HealingCurse::Add(Creature* owner, Player* player, uint32 stacks) const
    {
        if (!owner || !_spec.spell || !CountsAsPlayer(player))
            return 0;
        return DungeonKit::AddStacks(player, _spec.spell, int32(stacks), owner, _spec.cap);
    }

    void HealingCurse::AddAll(Creature* owner, uint32 stacks, float yd, SkipFn const& skip) const
    {
        for (Player* p : LivingPlayers(owner, yd))
            if (!skip || !skip(p))
                Add(owner, p, stacks);
    }

    void HealingCurse::Update(Creature* owner, uint32 diff)
    {
        _pollMs += diff;
        if (_pollMs < 100 || !owner || !_spec.spell)
            return;
        _pollMs = 0;
        std::vector<std::pair<uint64, uint32>> hits;
        {
            BurnBook& book = Burns();
            std::lock_guard<std::mutex> guard(book.lock);
            auto const it = book.byMapAndSpell.find({ DungeonKit::RaidTest::KeyOf(owner->GetMap()), _spec.spell });
            if (it == book.byMapAndSpell.end())
                return;
            hits = it->second.Drain();
        }
        for (auto const& [raw, count] : hits)
        {
            Player* p = ObjectAccessor::GetPlayer(*owner, ObjectGuid(raw));
            uint32 const had = p ? DungeonKit::Stacks(p, _spec.spell) : 0;
            if (!had)
                continue;
            uint32 const left = BurnedDown(had, count, _spec.perFireHit);
            DungeonKit::AddStacks(p, _spec.spell, -int32(had - left), owner, _spec.cap);
            if (_spec.onBurned)
                _spec.onBurned(p, had - left, left);
        }
    }

    void HealingCurse::Clear(Creature* owner)
    {
        if (!owner || !_spec.spell || !owner->FindMap())
            return;
        for (auto const& ref : owner->GetMap()->GetPlayers())
            if (Player* p = ref.GetSource())
                p->RemoveAurasDueToSpell(_spec.spell);
        BurnBook& book = Burns();
        std::lock_guard<std::mutex> guard(book.lock);
        book.byMapAndSpell.erase({ DungeonKit::RaidTest::KeyOf(owner->GetMap()), _spec.spell });
    }

    uint32 HealingCurse::Carriers(Creature const* owner, float yd, SkipFn const& skip) const
    {
        uint32 n = 0;
        for (Player* p : LivingPlayers(owner, yd))
            n += p->HasAura(_spec.spell) && (!skip || !skip(p)) ? 1 : 0;
        return n;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Small ones
    // ----------------------------------------------------------------------------------------------------------------

    uint32 AddTaken(Creature* boss, uint32 spell, int32 delta, char const* key, uint32 max)
    {
        if (!boss || !boss->IsAlive() || !spell)
            return 0;
        uint32 const now = DungeonKit::AddStacks(boss, spell, delta, boss, max);
        Say(key, "taken", Acore::StringFormat("unit={} spell={} stacks={} hp={:.1f}", boss->GetEntry(), spell, now,
            boss->GetHealthPct()));
        return now;
    }

    bool ChainLook::Show(Creature* owner, Unit* a, Unit* b, bool burning, uint32 lifeMs)
    {
        Drop(owner);
        if (!owner || !owner->IsInWorld() || !a || !b)
            return false;
        std::array<Unit*, 2> const on{ a, b };
        for (std::size_t i = 0; i < on.size(); ++i)
        {
            Creature* end = owner->SummonCreature(NPC_KIT_STALKER, on[i]->GetPosition(),
                lifeMs ? TEMPSUMMON_TIMED_DESPAWN : TEMPSUMMON_MANUAL_DESPAWN, lifeMs);
            if (!end)
            {
                Drop(owner);
                return false;
            }
            end->SetReactState(REACT_PASSIVE);
            end->SetSpeed(MOVE_RUN, 2.f);
            end->GetMotionMaster()->MoveFollow(on[i], 0.f, 0.f);
            _ends[i] = end->GetGUID();
        }
        _burning = burning;
        Cast(owner);
        return true;
    }

    void ChainLook::Burn(Creature* owner, bool burning)
    {
        if (!owner || !Shown() || burning == _burning)
            return;
        _burning = burning;
        Cast(owner);
    }

    // The new channel ends the one before it (Unit::SetCurrentCastedSpell).
    void ChainLook::Cast(Creature* owner)
    {
        Creature* from = ObjectAccessor::GetCreature(*owner, _ends[0]);
        Creature* to = ObjectAccessor::GetCreature(*owner, _ends[1]);
        if (from && to)
            from->CastSpell(to, _burning ? SPELL_CHAIN_LOOK : SPELL_CHAIN_LOOK_COLD, true);
    }

    void ChainLook::Drop(Creature* owner)
    {
        for (ObjectGuid& guid : _ends)
        {
            if (Creature* end = owner && guid ? ObjectAccessor::GetCreature(*owner, guid) : nullptr)
                end->DespawnOrUnsummon();
            guid.Clear();
        }
        _burning = false;
    }

    void HoldAtOne::Reset()
    {
        _guard.Reset();
        _last.Clear();
    }

    bool HoldAtOne::Intercept(Creature* me, Unit* attacker, uint32& damage, std::function<void()> const& onZero)
    {
        bool const held = _guard.Intercept(me, damage, onZero);
        if (held && attacker)
            if (Player* p = attacker->GetCharmerOrOwnerPlayerOrPlayerItself())
                _last = p->GetGUID();
        return held;
    }

    void HoldAtOne::LetDie(Creature* me)
    {
        _guard.Disarm();
        if (!me || !me->IsAlive())
            return;
        Player* killer = _last ? ObjectAccessor::GetPlayer(*me, _last) : nullptr;
        Unit::Kill(killer ? static_cast<Unit*>(killer) : me, me);
    }

    void HoldAtOne::GoOn(Creature* me, float healthPct, bool again)
    {
        if (again)
            Reset();
        else
            _guard.Disarm();
        if (me && me->IsAlive())
            me->SetHealth(std::max<uint32>(1, me->CountPctFromMaxHealth(int32(std::lround(healthPct)))));
    }

    Player* FarthestCharge::Start(Creature* owner, Creature* mover, FarthestChargeSpec spec)
    {
        if (!owner || !mover || !mover->IsAlive())
            return nullptr;
        Stop(owner, mover);
        Player* far = nullptr;
        float farYd = 0.f;
        for (Player* p : LivingPlayers(mover, spec.maxYd))
        {
            float const yd = mover->GetExactDist2d(p);
            if (yd < spec.minYd || (spec.skip && spec.skip(p)) || (far && yd <= farYd))
                continue;
            far = p;
            farYd = yd;
        }
        if (!far)
            return nullptr;
        DungeonKit::LanePlan const plan = _lane.Plan(mover, far, spec.lane);
        if (!plan.valid)
            return nullptr;
        _strike = _lane.Mark(owner, mover, plan, spec.lane);
        if (!_strike)
            return nullptr;
        _spec = std::move(spec);
        _target = far->GetGUID();
        _leftMs = uint32(_spec.lane.strike.warn.count());
        _active = true;
        _launched = false;
        if (_spec.markAura)
            if (Aura* aura = owner->AddAura(_spec.markAura, far))
                aura->SetDuration(int32(_leftMs));
        return far;
    }

    void FarthestCharge::Unmark(Creature* owner)
    {
        if (owner && _spec.markAura && _target)
            if (Player* p = ObjectAccessor::GetPlayer(*owner, _target))
                p->RemoveAurasDueToSpell(_spec.markAura);
        _target.Clear();
    }

    bool FarthestCharge::Update(Creature* owner, Creature* mover, uint32 diff)
    {
        if (!_active || !owner)
            return false;
        if (!mover || !mover->IsAlive())
        {
            Stop(owner, mover);
            return false;
        }
        if (!_launched)
        {
            _leftMs = _leftMs > diff ? _leftMs - diff : 0;
            if (_leftMs)
                return false;
            _launched = true;
            Unmark(owner);
            if (_lane.Launch(mover))
                return false;
            _active = false;
            return true;
        }
        if (_lane.Update(mover, diff) == DungeonKit::ChargeStep::Running)
            return false;
        _active = false;
        return true;
    }

    void FarthestCharge::Stop(Creature* owner, Creature* mover)
    {
        if (!_active)
            return;
        if (!_launched && owner && _strike)
            Mechanic::Cancel(owner, _strike);
        Unmark(owner);
        _lane.Stop(mover);
        _active = false;
        _launched = false;
    }

    namespace
    {
        // The damage hook of the burnable curses: a queue entry and nothing else (rule 11).
        class mcore_burnable_curse_hook : public UnitScript
        {
        public:
            mcore_burnable_curse_hook() : UnitScript("mcore_burnable_curse_hook", true,
                { UNITHOOK_ON_SPELL_DAMAGE_TAKEN_FINAL })
            {
            }

            void OnSpellDamageTakenFinal(Unit* target, Unit* /*attacker*/, int32 damage, SpellInfo const* spellInfo,
                bool /*isCrit*/) override
            {
                if (damage <= 0 || !target || !target->IsPlayer() || target->GetMapId() != kMapMoltenCore || !spellInfo
                    || !(spellInfo->GetSchoolMask() & SPELL_SCHOOL_MASK_FIRE))
                    return;
                for (std::atomic<uint32> const& slot : gCurses)
                {
                    uint32 const curse = slot.load();
                    if (!curse)
                        return;
                    if (!target->HasAura(curse))
                        continue;
                    BurnBook& book = Burns();
                    std::lock_guard<std::mutex> guard(book.lock);
                    book.byMapAndSpell[{ DungeonKit::RaidTest::KeyOf(target->GetMap()), curse }]
                        .Note(target->GetGUID().GetRawValue());
                }
            }
        };

        // A curse removal takes three stacks, not one.
        class spell_mcore_burnable_curse : public AuraScript
        {
            PrepareAuraScript(spell_mcore_burnable_curse);

            void TakeThree(DispelInfo* dispelInfo)
            {
                dispelInfo->SetRemovedCharges(uint8(BrandTune::kMohnPerDispel));
            }

            void Register() override
            {
                OnDispel += AuraDispelFn(spell_mcore_burnable_curse::TakeThree);
            }
        };
    }
}

void AddSC_mcore_kit()
{
    using namespace MoltenCoreKit;
    new mcore_burnable_curse_hook();
    RegisterSpellScript(spell_mcore_burnable_curse);
    RegisterBurnableCurse(SPELL_BRAND_CURSE);
    AddSC_mcore_brands();
    AddSC_mcore_trash_frame();
}
