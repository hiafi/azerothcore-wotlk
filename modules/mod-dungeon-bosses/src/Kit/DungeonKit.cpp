/*
 * mod-dungeon-bosses, the shared dungeon kit (DungeonKit.h). RefFlat, IsHeroicMap, Linger, ImpactThenLinger, CastBar,
 * ShortenAura and ToPosition are the Deadmines Pilot's DeadminesKit code, moved here unchanged.
 */

#include "DungeonKit.h"
#include "Creature.h"
#include "CreatureAI.h"
#include "GameObject.h"
#include "InstanceScript.h"
#include "Log.h"
#include "Map.h"
#include "MotionMaster.h"
#include "MovementTypedefs.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Random.h"
#include "ScriptMgr.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "TemporarySummon.h"
#include "Unit.h"
#include "Vehicle.h"
#include <algorithm>

static_assert(DungeonKit::State::NotStarted == NOT_STARTED && DungeonKit::State::InProgress == IN_PROGRESS
    && DungeonKit::State::Fail == FAIL && DungeonKit::State::Done == DONE
    && DungeonKit::State::Special == SPECIAL && DungeonKit::State::ToBeDecided == TO_BE_DECIDED,
    "DungeonKitState.h mirrors InstanceScript.h's EncounterState");

namespace DungeonKit
{
    uint32 RefFlat(Unit const* owner, float pct, bool tank)
    {
        // mod-boss-mechanics' own helper: the registry's content key, reference row and rounding.
        return Mechanic::RefFlat(owner, pct, tank);
    }

    uint32 RefFlatOn(Unit const* owner, Unit const* target, float pct)
    {
        Player const* player = target ? target->ToPlayer() : nullptr;
        bool const tank = player && BossMechanics::GetRoleProvider().Get(owner, player) == BossMechanics::Role::Tank;
        return RefFlat(owner, pct, tank);
    }

    bool IsHeroicMap(WorldObject const* me)
    {
        Map const* map = me ? me->FindMap() : nullptr;
        return map && map->IsHeroic();
    }

    BossMechanics::MechanicRef Linger(Unit* owner, BossMechanics::ZoneSpec const& shape, LingerSpec const& linger)
    {
        if (!owner)
            return {};
        BossMechanics::MechanicRef ref = Mechanic::Zone(owner, shape, linger.tick);
        ref.Persistent(linger.duration, linger.tick).Damage(linger.pct).School(linger.school).NoFillTimer();
        if (linger.spellId)
            ref.Spell(linger.spellId);
        if (linger.slow && linger.slowSpell)
            ref.Rider(linger.slowSpell);
        if (linger.noCross)
            ref.NoCross();
        if (linger.bounds)
            ref.Within(*linger.bounds);
        if (linger.color)
            ref.Color(*linger.color);
        if (linger.tag)
            ref.Tag(linger.tag);
        return ref;
    }

    BossMechanics::MechanicRef ImpactThenLinger(Unit* owner, ImpactSpec const& impact, LingerSpec const& linger)
    {
        if (!owner)
            return {};
        BossMechanics::MechanicRef ref = Mechanic::Zone(owner, impact.shape, impact.warn);
        ref.Damage(impact.pct).School(impact.school);
        if (impact.tankPct >= 0.f)
            ref.TankDamage(impact.tankPct);
        if (impact.spellId)
            ref.Spell(impact.spellId);
        if (impact.weakened)
            ref.Weakened();
        if (impact.tag)
            ref.Tag(impact.tag);

        // Capture the map and guid only (a lambda kept by the registry must not hold a Unit*; STAGE-M5-R-REPORT m-4).
        // The registry calls OnResolve only while the owner is present, and Add from a callback is safe.
        Map* map = owner->GetMap();
        ObjectGuid const ownerGuid = owner->GetGUID();
        BossMechanics::ZoneSpec const lingerShape = linger.shape ? *linger.shape : impact.shape;
        LingerSpec const lingerCopy = linger;
        ref.OnResolve([map, ownerGuid, lingerShape, lingerCopy](BossMechanics::ResolveResult const& result)
        {
            if (result.fizzled || !map)
                return;
            if (Creature* source = map->GetCreature(ownerGuid))
                Linger(source, lingerShape, lingerCopy);
        });
        return ref;
    }

    void CastBar(Creature* caster, uint32 spellId, Unit* target, std::optional<uint8> textGroup,
        WorldObject const* textTarget)
    {
        if (!caster)
            return;
        caster->CastSpell(target ? target : caster, spellId, false);
        if (textGroup && caster->IsAIEnabled && caster->AI())
            caster->AI()->Talk(*textGroup, textTarget);
    }

    bool ShortenAura(Unit* target, uint32 spellId, ObjectGuid caster, Milliseconds duration)
    {
        if (!target)
            return false;
        Aura* aura = target->GetAura(spellId, caster);
        if (!aura)
            return false;
        int32 const ms = static_cast<int32>(duration.count());
        aura->SetMaxDuration(ms);
        aura->SetDuration(ms);
        return true;
    }

    Position ToPosition(Vec2 p, float z, float orientation)
    {
        return Position(p.x, p.y, z, orientation);
    }

    Vec2 PlaneOf(WorldObject const* o)
    {
        return { o->GetPositionX(), o->GetPositionY() };
    }

    BossMechanics::RoomFrame ToRoomFrame(FrameRect const& frame, float z)
    {
        BossMechanics::RoomFrame out;
        out.origin = ToPosition(frame.origin, z, frame.angle);
        out.angle = frame.angle;
        out.sizeX = frame.sizeX;
        out.sizeY = frame.sizeY;
        return out;
    }

    void JumpTo(Unit* unit, Position const& dest, float speedXY, float minSpeedZ, uint32 lookSpell, Unit* lookCaster)
    {
        if (!unit || speedXY <= 0.f)
            return;
        // Mirrors Spell::EffectPullTowards (AzerothCore): a jump whose arc lands at the destination.
        float const dist = Distance(PlaneOf(unit), { dest.GetPositionX(), dest.GetPositionY() });
        float const speedZ = std::max(minSpeedZ, static_cast<float>(dist / speedXY * 0.5 * Movement::gravity));
        if (lookSpell && lookCaster)
            lookCaster->CastSpell(unit, lookSpell, true);
        unit->GetMotionMaster()->MoveJump(dest.GetPositionX(), dest.GetPositionY(), dest.GetPositionZ(), speedXY,
            speedZ);
        if (Player* player = unit->ToPlayer())
            sScriptMgr->AnticheatSetUnderACKmount(player);
    }

    void SetRunSpeedPct(Creature* creature, float pctOfPlayerRun)
    {
        if (creature)
            creature->SetSpeed(MOVE_RUN, SpeedFor(pctOfPlayerRun));
    }

    bool SeatInVehicle(Player* player, Creature* vehicle, int8 seat)
    {
        return SeatInVehicleWhy(player, vehicle, seat) == SeatRefusal::None;
    }

    SeatRefusal SeatInVehicleWhy(Player* player, Creature* vehicle, int8 seat, uint32* castResult)
    {
        if (castResult)
            *castResult = SPELL_CAST_OK;
        if (!player || !vehicle)
            return SeatRefusal::NoUnit;
        if (!player->IsAlive())
            return SeatRefusal::PlayerDead;
        if (!vehicle->IsAlive())
            return SeatRefusal::VehicleDead;
        if (!player->IsInWorld())
            return SeatRefusal::NotInWorld;
        if (player->IsBeingTeleported())
            return SeatRefusal::Teleporting;
        if (player->IsInFlight())
            return SeatRefusal::InFlight;
        Vehicle* kit = vehicle->GetVehicleKit();
        if (!kit || !kit->HasEmptySeat(seat))
            return SeatRefusal::NoSeat;
        if (player->GetVehicle())
            player->ExitVehicle();
        // Unit::EnterVehicle's cast, plus TRIGGERED_IGNORE_CASTER_AURAS: the ride spell's caster checks would refuse
        // a stunned, feared or Ice Blocked player. 46598 is on the global cooldown category (133): without
        // TRIGGERED_IGNORE_GCD a player who cast anything in the last 1.5 s was refused SPELL_FAILED_NOT_READY (BR-ML:
        // 7 of 8 bots Mar'li wrapped in the bot run).
        SpellCastResult const result = player->CastCustomSpell(VEHICLE_SPELL_RIDE_HARDCODED, SPELLVALUE_BASE_POINT0,
            seat + 1, vehicle, TriggerCastFlags(TRIGGERED_IGNORE_GCD | TRIGGERED_IGNORE_SPELL_AND_CATEGORY_CD
                | TRIGGERED_IGNORE_CASTER_MOUNTED_OR_ON_VEHICLE | TRIGGERED_IGNORE_CASTER_AURAS));
        if (castResult)
            *castResult = static_cast<uint32>(result);
        sScriptMgr->AnticheatSetUnderACKmount(player);
        if (player->GetVehicleBase() == vehicle)
            return SeatRefusal::None;
        return result != SPELL_CAST_OK ? SeatRefusal::CastFailed : SeatRefusal::NotSeated;
    }

    void EjectAll(Creature* vehicle)
    {
        if (!vehicle)
            return;
        if (Vehicle* kit = vehicle->GetVehicleKit())
            kit->RemoveAllPassengers();
    }

    bool HasPassenger(Creature const* vehicle)
    {
        Vehicle const* kit = vehicle ? vehicle->GetVehicleKit() : nullptr;
        if (!kit)
            return false;
        for (auto const& entry : kit->Seats)
            if (!entry.second.IsEmpty())
                return true;
        return false;
    }

    bool ReleaseOrphanedVehicle(Creature* vehicle, bool ownerGone)
    {
        if (!vehicle || !ownerGone || !HasPassenger(vehicle))
            return false;
        LOG_INFO(kLogCategory, "kit vehicle orphaned entry={} guid={}: ejecting and despawning", vehicle->GetEntry(),
            vehicle->GetGUID().ToString());
        EjectAll(vehicle);
        vehicle->DespawnOrUnsummon();
        return true;
    }

    namespace
    {
        // The players on `me`'s threat list, as pick candidates (parallel to `players`).
        void PickCandidates(Creature* me, std::vector<Player*>& players, std::vector<PickCandidate>& candidates)
        {
            Unit const* victim = me->GetVictim();
            for (ThreatReference const* ref : me->GetThreatMgr().GetUnsortedThreatList())
            {
                Unit* unit = ref->GetVictim();
                Player* player = unit ? unit->ToPlayer() : nullptr;
                if (!player || !player->IsInWorld() || !player->IsAlive() || player->IsGameMaster()
                    || !player->IsInMap(me))
                    continue;
                PickCandidate c;
                c.id = player->GetGUID().GetRawValue();
                c.distance = me->GetExactDist2d(player);
                c.tank = player == victim;
                c.healer = BossMechanics::GetRoleProvider().Get(me, player) == BossMechanics::Role::Healer;
                c.inLos = me->IsWithinLOSInMap(player);
                players.push_back(player);
                candidates.push_back(c);
            }
        }

        uint32 RandomBelow(uint32 n)
        {
            return n ? urand(0, n - 1) : 0;
        }
    }

    Player* PickPlayer(Creature* me, PickRule const& rule)
    {
        if (!me)
            return nullptr;
        std::vector<Player*> players;
        std::vector<PickCandidate> candidates;
        PickCandidates(me, players, candidates);
        std::optional<std::size_t> const pick = PickFrom(candidates, rule, RandomBelow);
        return pick ? players[*pick] : nullptr;
    }

    std::vector<Player*> PickPlayers(Creature* me, PickRule const& rule, uint32 count)
    {
        std::vector<Player*> out;
        if (!me)
            return out;
        std::vector<Player*> players;
        std::vector<PickCandidate> candidates;
        PickCandidates(me, players, candidates);
        for (std::size_t const i : PickDistinctFrom(candidates, rule, count, RandomBelow))
            out.push_back(players[i]);
        return out;
    }

    void ExcludeGuids(PickRule& rule, GuidSet const& guids)
    {
        for (ObjectGuid const& guid : guids)
            rule.exclude.push_back(guid.GetRawValue());
    }

    LineStrikeResult LineStrike(Unit* owner, Position const& from, Position const& target, LineStrikeSpec const& spec)
    {
        LineStrikeResult out;
        if (!owner)
            return out;
        LinePath const path = LineStrikePath({ from.GetPositionX(), from.GetPositionY() },
            { target.GetPositionX(), target.GetPositionY() }, spec.overrun, from.GetOrientation(), spec.clip,
            from.GetPositionZ(), spec.inset);
        out.end = ToPosition(path.end, target.GetPositionZ(), path.facing);
        out.length = path.length;
        out.clipped = path.clipped;
        if (path.length <= 0.f)
            return out;

        Position const start = ToPosition(path.from, from.GetPositionZ(), path.facing);
        BossMechanics::MechanicRef ref = Mechanic::Line(owner, start, path.facing, path.length, spec.width, spec.warn);
        ref.Damage(spec.pct).School(spec.school);
        if (spec.tankPct >= 0.f)
            ref.TankDamage(spec.tankPct);
        if (spec.spellId)
            ref.Spell(spec.spellId);
        if (spec.weakened)
            ref.Weakened();
        if (spec.rider)
            ref.Rider(spec.rider);
        if (spec.excludeSourceEnd > 0.f)
            ref.ExcludeSourceEnd(spec.excludeSourceEnd);
        if (spec.zTolerance > 0.f)
            ref.ZTolerance(spec.zTolerance);
        if (spec.color)
            ref.Color(*spec.color);
        if (spec.tag)
            ref.Tag(spec.tag);
        if (spec.onHit)
            ref.OnHit(spec.onHit);
        out.handle = ref.Handle();
        return out;     // the ref commits here
    }

    LineStrikeResult LineStrike(Unit* owner, Unit const* from, Unit const* target, LineStrikeSpec const& spec)
    {
        if (!from || !target)
            return {};
        return LineStrike(owner, from->GetPosition(), target->GetPosition(), spec);
    }

    bool LethalGuard::Intercept(Unit* unit, uint32& damage, std::function<void()> const& onZero)
    {
        if (!unit)
            return false;
        LethalLatch::Result const r = _latch.Apply(unit->GetHealth(), damage);
        if (!r.clamped)
            return false;
        damage = r.damage;
        if (r.fire && onZero)
            onZero();
        return true;
    }

    bool InterceptLethal(Unit* unit, uint32& damage, bool& fired, std::function<void()> const& onZero)
    {
        if (!unit)
            return false;
        uint32 const health = unit->GetHealth();
        if (damage < health)
            return false;
        damage = ClampLethal(health, damage);
        if (!fired)
        {
            fired = true;
            if (onZero)
                onZero();
        }
        return true;
    }

    std::vector<std::pair<ObjectGuid, uint32>> SplitShares(Unit const* owner, std::vector<Unit*> const& inside,
        float totalPct, float capPct)
    {
        std::vector<std::pair<ObjectGuid, uint32>> out;
        std::vector<Unit const*> units;
        for (Unit const* unit : inside)
            if (unit)
                units.push_back(unit);
        if (!owner || units.empty())
            return out;
        uint32 const total = RefFlat(owner, totalPct);
        uint32 const cap = capPct > 0.f ? RefFlat(owner, capPct) : 0;
        std::vector<uint32> const shares = SplitDamage(total, static_cast<uint32>(units.size()), cap);
        for (std::size_t i = 0; i < units.size(); ++i)
            out.emplace_back(units[i]->GetGUID(), shares[i]);
        return out;
    }

    uint32 AddStacks(Unit* target, uint32 spellId, int32 delta, Unit* caster, uint32 max)
    {
        if (!target)
            return 0;
        Unit* source = caster ? caster : target;
        Aura* aura = target->GetAura(spellId, source->GetGUID());
        uint32 const current = aura ? aura->GetStackAmount() : 0;
        SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId);
        uint32 const want = ClampStacks(current, delta, StackCap(max, info ? info->StackAmount : 0));
        if (!want)
        {
            if (aura)
                target->RemoveAura(aura);
            return 0;
        }
        if (!aura)
        {
            aura = source->AddAura(spellId, target);
            if (!aura)
                return 0;
        }
        if (aura->GetStackAmount() != want)
            aura->SetStackAmount(static_cast<uint8>(std::min<uint32>(want, 255)));
        aura->RefreshDuration();
        return aura->GetStackAmount();
    }

    uint32 Stacks(Unit const* target, uint32 spellId, ObjectGuid caster)
    {
        if (!target)
            return 0;
        Aura const* aura = target->GetAura(spellId, caster);
        return aura ? aura->GetStackAmount() : 0;
    }

    uint32 RollOnce(InstanceScript* instance, uint32 dataId, uint32 presentChancePct)
    {
        if (!instance)
            return Roll::Unrolled;
        uint32 roll = SanitizeLoadedRoll(instance->GetData(dataId));
        if (roll == Roll::Unrolled)
        {
            roll = ResolveRoll(urand(0, 99), presentChancePct);
            instance->SetData(dataId, roll);
        }
        return roll;
    }

    void SetHardModeLoot(Creature* boss, bool lit)
    {
        if (!boss)
            return;
        if (lit)
            boss->AddLootMode(LOOT_MODE_HARD_MODE_1);
        else
            boss->RemoveLootMode(LOOT_MODE_HARD_MODE_1);
    }

    Creature* SpawnBreakableDoor(GameObject* door, uint32 standInEntry, uint32 health, WorldObject* summoner)
    {
        if (!door || !door->IsInWorld() || !standInEntry)
            return nullptr;
        if (summoner)
            if (Creature const* creature = summoner->ToCreature())
                if (creature->IsAIEnabled && dynamic_cast<BossAI const*>(creature->AI()))
                {
                    LOG_ERROR(kLogCategory, "dungeon-kit breakable door {}: boss {} may not summon stand-in {} (its "
                        "summons despawn on death and evade); the door summons it", door->GetEntry(),
                        creature->GetEntry(), standInEntry);
                    summoner = nullptr;
                }
        if (!summoner)
            summoner = door;
        TempSummon* standIn = summoner->SummonCreature(standInEntry, door->GetPosition(), TEMPSUMMON_MANUAL_DESPAWN);
        if (!standIn)
            return nullptr;
        if (health)
        {
            standIn->SetMaxHealth(health);
            standIn->SetHealth(health);
        }
        if (standIn->IsAIEnabled && standIn->AI())
            standIn->AI()->SetGUID(door->GetGUID(), BreakableDoorAI::kSetDoorGuid);
        return standIn;
    }

    BreakableDoorAI::BreakableDoorAI(Creature* creature) : ScriptedAI(creature)
    {
        me->SetReactState(REACT_PASSIVE);
    }

    void BreakableDoorAI::Reset()
    {
        me->SetReactState(REACT_PASSIVE);
        me->SetControlled(true, UNIT_STATE_ROOT);
        me->SetRegeneratingHealth(!keepDamage);
        _quiet.Reset();
    }

    void BreakableDoorAI::DamageTaken(Unit* /*attacker*/, uint32& /*damage*/, DamageEffectType /*damageType*/,
        SpellSchoolMask /*schoolMask*/)
    {
        _quiet.Hit();
    }

    void BreakableDoorAI::EnterEvadeMode(EvadeReason why)
    {
        uint32 const health = me->GetHealth();
        ScriptedAI::EnterEvadeMode(why);
        if (keepDamage && me->IsAlive() && health)
            me->SetHealth(health);
    }

    void BreakableDoorAI::UpdateAI(uint32 diff)
    {
        // Passive: UpdateVictim never picks a victim, only ends an engagement whose combat is over.
        if (!UpdateVictim())
            return;
        if (_quiet.Update(me->IsInCombat(), diff))
            EnterEvadeMode(EVADE_REASON_NO_HOSTILES);
    }

    void BreakableDoorAI::SetGUID(ObjectGuid const& guid, int32 id)
    {
        if (id == kSetDoorGuid)
            _door = guid;
    }

    void BreakableDoorAI::JustDied(Unit* /*killer*/)
    {
        if (GameObject* door = _door ? me->GetMap()->GetGameObject(_door) : nullptr)
        {
            door->SetGoState(GO_STATE_ACTIVE);
            OnDoorOpened(door);
        }
        me->DespawnOrUnsummon(Milliseconds(1000));
    }

    void BreakableDoorAI::OnDoorOpened(GameObject* door)
    {
        LOG_INFO(kLogCategory, "dungeon-kit breakable door {} opened by stand-in {}", door->GetEntry(),
            me->GetEntry());
    }

    uint32 Pickups::Add(Creature* owner, Position const& at, PickupSpec spec)
    {
        if (!owner || !owner->IsInWorld() || spec.radius <= 0.f)
            return 0;
        Entry e;
        e.id = _nextId++;
        e.at = at;
        e.dwell = DwellTracker(static_cast<uint32>(spec.dwell.count()));
        // The Soak never resolves: Update cancels it at `life`, 5 s before its warn ends (no MissedSoak, even after a
        // long map stall).
        Milliseconds const warn = spec.life + Milliseconds(5000);
        {
            BossMechanics::MechanicRef ref = Mechanic::Soak(owner, at, spec.radius, std::max<uint8>(1, spec.count),
                warn);
            ref.Eligible(spec.who).NoFillTimer();
            if (spec.color)
                ref.Color(*spec.color);
            if (spec.tag)
                ref.Tag(spec.tag);
            e.soak = ref.Handle();
        }
        if (spec.visualEntry)
            if (TempSummon* look = owner->SummonCreature(spec.visualEntry, at, TEMPSUMMON_TIMED_DESPAWN,
                    static_cast<uint32>(spec.life.count()) + 1000))
            {
                look->SetReactState(REACT_PASSIVE);
                e.visual = look->GetGUID();
            }
        if (spec.goEntry)
            if (GameObject* go = owner->SummonGameObject(spec.goEntry, at.GetPositionX(), at.GetPositionY(),
                    at.GetPositionZ(), at.GetOrientation(), 0.f, 0.f, 0.f, 0.f,
                    static_cast<uint32>(spec.life.count() / 1000) + 1))
                e.object = go->GetGUID();
        e.spec = std::move(spec);
        _pickups.push_back(std::move(e));
        return _pickups.back().id;
    }

    void Pickups::Remove(Creature* owner, Entry& e)
    {
        Mechanic::Cancel(owner, e.soak);
        Map* map = owner->GetMap();
        if (Creature* look = e.visual ? map->GetCreature(e.visual) : nullptr)
            look->DespawnOrUnsummon();
        if (GameObject* go = e.object ? map->GetGameObject(e.object) : nullptr)
            go->Delete();
    }

    void Pickups::Update(Creature* owner, uint32 diff)
    {
        if (!owner || _pickups.empty())
            return;
        _pollMs += diff;
        if (_pollMs < kPollMs)
            return;
        uint32 const elapsed = _pollMs;
        _pollMs = 0;

        // Work on a copy of the ids: a callback may add or cancel pickups.
        std::vector<uint32> ids;
        for (Entry const& e : _pickups)
            ids.push_back(e.id);
        Map* map = owner->GetMap();
        BossMechanics::Registry const* reg = BossMechanics::Registry::Get(map);
        for (uint32 const id : ids)
        {
            auto it = std::find_if(_pickups.begin(), _pickups.end(), [id](Entry const& e) { return e.id == id; });
            if (it == _pickups.end())
                continue;
            it->ageMs += elapsed;

            // The Soak's own eligibility (roles, carriers, stacks, test scope): the rule the bots follow. Without it
            // (the registry refused the Soak) only carriers and stacks can be checked here.
            BossMechanics::ActiveMechanic const* soak = reg ? reg->Find(it->soak.id) : nullptr;
            std::vector<uint64> inside;
            std::vector<Player*> players;
            for (auto const& ref : map->GetPlayers())
            {
                Player* player = ref.GetSource();
                if (!player || !player->IsAlive() || player->IsGameMaster())
                    continue;
                if (!InPickupRange(player->GetExactDist2d(it->at), player->GetPositionZ() - it->at.GetPositionZ(),
                        it->spec.radius, it->spec.zBand))
                    continue;
                if (soak)
                {
                    if (!reg->IsEligible(*soak, player))
                        continue;
                }
                else
                {
                    if (!it->spec.who.carriers.empty() && !it->spec.who.carriers.count(player->GetGUID()))
                        continue;
                    if (it->spec.who.auraSpell)
                    {
                        uint32 const stacks = Stacks(player, it->spec.who.auraSpell);
                        if (stacks < it->spec.who.minStacks || stacks > it->spec.who.maxStacks)
                            continue;
                    }
                }
                inside.push_back(player->GetGUID().GetRawValue());
                players.push_back(player);
            }

            uint64 const taker = it->dwell.Update(inside, elapsed);
            if (taker)
            {
                Player* player = nullptr;
                for (Player* p : players)
                    if (p->GetGUID().GetRawValue() == taker)
                        player = p;
                Entry e = std::move(*it);
                _pickups.erase(it);
                Remove(owner, e);
                if (e.spec.onPick && player)
                    e.spec.onPick(player);
                continue;
            }
            if (it->ageMs >= static_cast<uint32>(it->spec.life.count()))
            {
                Entry e = std::move(*it);
                _pickups.erase(it);
                Remove(owner, e);
                if (e.spec.onExpire)
                    e.spec.onExpire();
            }
        }
    }

    void Pickups::Cancel(Creature* owner, uint32 id)
    {
        auto it = std::find_if(_pickups.begin(), _pickups.end(), [id](Entry const& e) { return e.id == id; });
        if (it == _pickups.end())
            return;
        Entry e = std::move(*it);
        _pickups.erase(it);
        if (owner)
            Remove(owner, e);
    }

    void Pickups::Clear(Creature* owner)
    {
        std::vector<Entry> all = std::move(_pickups);
        _pickups.clear();
        _pollMs = 0;
        if (owner)
            for (Entry& e : all)
                Remove(owner, e);
    }

    void LogMechanic(char const* dungeon, char const* boss, char const* mechanic, std::string const& detail)
    {
        if (detail.empty())
            LOG_INFO(kLogCategory, "{} {} {}", dungeon, boss, mechanic);
        else
            LOG_INFO(kLogCategory, "{} {} {} {}", dungeon, boss, mechanic, detail);
    }
}
