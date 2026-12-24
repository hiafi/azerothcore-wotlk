/*
 * mod-dungeon-bosses, Molten Core D9: Majordomo Executus and his household
 * (docs/dungeons/molten-core-majordomo-rework.md; HANDOFF 3.2, 3.6, 3.7, 3.12). McRaidBossAI (MoltenCoreKit.h) does
 * the pull, evade and kill lines, the reset, the carried brands and the embers; the numbers and pure rules are
 * MajordomoLogic.h.
 *
 * He cannot be attacked and does nothing himself: his AI owns the encounter and runs every clock of the eight guards,
 * one a kind of ability (FightMs), and the living of that kind take turns. The guards' own AI
 * (npc_mcore_majordomo_guard) holds threat, swings (the Elite only) and hands damage, casts, moves and deaths to him.
 * They are his summons: every end of a fight but the kill takes them away and the idle update puts them back.
 *
 *   N1      the wing shields: a return of half the damage, by kind; they trade every 30 s; Mixed ranks within 15 yd
 *   N2      into the coals: 1 player per 10 lands on them and carries a coal to a guard, which stands open for 15 s
 *   N3-N7   Charge and Thunderclap; Flame Strike; Shadow Step and Volley; Ward; Renew
 *   N8      the last guard heals to full and takes up what the dead kinds did
 *   H9      heroic: every survivor does, from the second death of a kind; H10-H13 Ignite, Crash, Whirlwind, Nova
 *
 * The fight ends through RaidBossAI::Win() when the last guard falls. Damage hooks, casts, moves and deaths only queue;
 * the next update acts on them. Every percent is RefFlat with Majordomo as the owner, whoever deals it.
 *
 * Mirrored stock code (AGENTS.md credit rule): the defeat, the gossip and the summoning of Ragnaros, with their texts,
 * times and positions, are boss_majordomo_executus.cpp's.
 */

#include "Chat.h"
#include "ChatCommand.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitLanes.h"
#include "DungeonKitLink.h"
#include "DungeonKitRaid.h"
#include "DungeonKitRaidCount.h"
#include "EventMap.h"
#include "GameObject.h"
#include "InstanceScript.h"
#include "MajordomoLogic.h"
#include "Map.h"
#include "MechanicDescriptor.h"
#include "MoltenCoreKit.h"
#include "MoltenCoreRework.h"
#include "MoltenCoreTestCommand.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Random.h"
#include "ScriptedCreature.h"
#include "ScriptedGossip.h"
#include "SpellInfo.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <string>
#include <utility>
#include <vector>

using namespace Acore::ChatCommands;

struct boss_majordomo_rework;

namespace
{
    using namespace McMajordomo;
    using BossMechanics::MechanicHandle;

    constexpr uint8 kSchoolFire = 2;
    constexpr uint32 kIdlePollMs = 1000;
    constexpr uint32 kCastSlackMs = 1500;       // a cast with no answer this long past its end is lost
    constexpr uint32 kCarryPollMs = 250;
    constexpr uint32 kCrashLookMs = 3000;
    constexpr uint32 kHomePoint = 1;
    constexpr float kHomeYd = 1.5f;
    constexpr float kRaidYd = 120.f;            // "everyone": the room and its doors

    Milliseconds Ms(uint32 ms)
    {
        return Milliseconds(ms);
    }

    Position PositionOf(Point3 const& p)
    {
        return Position(p.x, p.y, p.z, p.o);
    }

    // What of a guard comes back, by the spell that brings it.
    enum Return : uint8
    {
        RETURN_WHITE,
        RETURN_PURPLE,
        RETURN_WARD
    };
    constexpr uint32 kReturnSpells[] = { SPELL_RETURN_WHITE, SPELL_RETURN_PURPLE, SPELL_RETURN_WARD };

    enum class CastEnd : uint8
    {
        None,
        Done,
        Stopped
    };

    // The one cast a guard has under way.
    struct CastRun
    {
        uint32 spell = 0;           // 0: none
        ObjectGuid target;
        uint32 startMs = 0;
        uint32 castMs = 0;
        CastEnd end = CastEnd::None;
    };

    // Off its place, or bound to it by a mechanic.
    enum class Away : uint8
    {
        None,
        Turn,       // facing whom it will charge
        Run,        // the charge
        Step,       // stepped to a player, casting
        Walk,       // on its way back
        Spin,       // Whirlwind
        Pulse       // Holy Nova's warning
    };

    struct GuardRun
    {
        ObjectGuid guid;
        bool alive = false;
        CastRun cast;
        Away away = Away::None;
        uint32 awayUntilMs = 0;
        uint32 lookAtMs = 0;        // Spin, Pulse: the warning is over
        ObjectGuid prey;            // Turn: whom it charges
        uint32 burnedUntilMs = 0;
        uint32 wardUntilMs = 0;
        uint32 wardReadyMs = 0;
        uint8 wears = WEARS_NONE;
        std::vector<MechanicHandle> marks;      // go with it when it dies
    };

    struct StrikeRun
    {
        std::size_t guard = 0;
        uint32 landAtMs = 0;
        uint32 dead = 0;            // the floor burns at the strike's own strength
        bool inspired = false;
        std::vector<Position> spots;
    };

    struct CrashRun
    {
        Position spot;
        uint32 landAtMs = 0;
    };

    struct CarrierRun
    {
        ObjectGuid player;
        uint32 thrownAtMs = 0;
        bool seen = false;          // on the coals, since the throw (CoalPickup)
        bool carrying = false;      // off the coals
        uint32 untilMs = 0;
        uint32 burnAtMs = 0;
        std::size_t called = kGuards;       // bots: the guard they run to
        Position spot;
        MechanicHandle spotRun;
    };

    struct Counts
    {
        uint32 trades = 0;
        uint32 throws = 0;
        uint32 thrown = 0;
        uint32 delivered = 0;
        uint32 lost = 0;
        uint32 wards = 0;
        uint32 volleys = 0;
        uint32 kicked = 0;
        uint32 mixed = 0;
        uint64 returned = 0;
        std::array<uint32, AB_COUNT> fired{};
        std::array<uint32, AB_COUNT> skipped{};
    };

    struct Fight
    {
        std::array<GuardRun, kGuards> guards;
        Wing white = WING_NORTH;
        uint32 dead = 0;
        bool champion = false;
        uint32 tradeAtMs = Tune::kTradeEveryMs;
        bool tradeSaid = false;
        uint32 throwAtMs = Tune::kThrowFirstMs;
        bool throwSaid = false;
        uint32 shieldPollMs = 0;
        uint32 carryPollMs = 0;
        uint32 parkAtMs = 0;
        std::array<uint32, AB_COUNT> dueMs{};
        std::array<std::size_t, AB_COUNT> turn{};
        std::size_t wardTurn = kGuards - 1;
        std::vector<StrikeRun> strikes;
        std::vector<CrashRun> crashes;
        std::vector<CarrierRun> carriers;
        std::map<uint32, MechanicHandle> floors;        // by the percent they burn for
        MechanicHandle coals;
        std::array<MechanicHandle, WING_COUNT> parks;
        std::size_t charger = kGuards;
        // Queued by the hooks for the next update.
        std::vector<std::pair<std::size_t, ObjectGuid>> deaths;
        std::map<std::pair<ObjectGuid, uint8>, std::pair<uint32, ObjectGuid>> returns;  // (who, kind): amount, guard
        std::vector<std::pair<ObjectGuid, ObjectGuid>> coalsLanded;                    // player, guard
        Counts n;
    };

    // `unit` stays where it is and stops chasing.
    void StopHere(Creature* unit)
    {
        unit->GetMotionMaster()->Clear();
        unit->GetMotionMaster()->MoveIdle();
        unit->StopMoving();
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// Majordomo
// ---------------------------------------------------------------------------------------------------------------------

struct boss_majordomo_rework : public MoltenCoreKit::McRaidBossAI
{
    explicit boss_majordomo_rework(Creature* creature) : McRaidBossAI(creature, kSlot), _room(ArenaFor(kSlot))
    {
        _arena.Configure(_room, LeashOptions(kBossKeys[kSlot]));
        _coal.Configure(CoalSpec());
    }

    // ---- the engine's hooks he answers himself ----

    // He engages, never attacks.
    void AttackStart(Unit* who) override
    {
        if (who && !Won() && !Defeated() && !me->IsEngaged())
            me->EngageWithTarget(who);
    }

    bool CanAIAttack(Unit const* /*target*/) const override { return !Won() && !Defeated(); }

    void KilledUnit(Unit* victim) override { SlewOne(victim); }

    // Nothing hurts him but Ragnaros's fire at the end of the summoning (stock: his death line, gone 10 s later).
    void DamageTaken(Unit* /*attacker*/, uint32& damage, DamageEffectType /*type*/, SpellSchoolMask /*mask*/) override
    {
        if (!_summoning)
        {
            damage = 0;
            return;
        }
        if (damage >= me->GetHealth() && !_burnt)
        {
            _burnt = true;
            Talk(SAY_DEATH);
            me->DespawnOrUnsummon(Ms(SceneTime::kGone));
        }
    }

    // ---- the guards' AI ----

    // The index of a living guard of this fight, kGuards otherwise.
    std::size_t IndexOfGuard(Creature const* guard) const
    {
        for (std::size_t i = 0; i < kGuards; ++i)
            if (_f.guards[i].alive && _f.guards[i].guid == guard->GetGUID())
                return i;
        return kGuards;
    }

    // It follows its threat list now: on its place, or an Elite on its way back to its tank.
    bool Fights(Creature const* guard) const
    {
        std::size_t const i = IndexOfGuard(guard);
        if (i == kGuards)
            return !InFight();

        Away const away = _f.guards[i].away;
        return away == Away::None || (away == Away::Walk && KindAt(i) == KIND_ELITE);
    }

    void GuardDamaged(Creature* guard, Unit* attacker, uint32 damage, SpellSchoolMask mask)
    {
        std::size_t const i = InFight() ? IndexOfGuard(guard) : kGuards;
        if (i == kGuards || !attacker || !attacker->IsPlayer() || !damage)
            return;

        uint8 const wears = _f.guards[i].wears;
        bool const physical = (mask & SPELL_SCHOOL_MASK_NORMAL) != 0;
        uint32 const back = ReturnedOf(std::min(damage, guard->GetHealth()),
            ReturnPct(wears, physical, guard->GetVictim() == attacker));
        if (!back)
            return;

        Return const kind = wears & WEARS_WARD ? RETURN_WARD : physical ? RETURN_WHITE : RETURN_PURPLE;
        auto& slot = _f.returns[{ attacker->GetGUID(), kind }];
        slot.first += back;
        slot.second = guard->GetGUID();
    }

    void GuardDied(Creature* guard, Unit* killer)
    {
        if (std::size_t const i = InFight() ? IndexOfGuard(guard) : kGuards; i != kGuards)
            _f.deaths.emplace_back(i, killer ? killer->GetGUID() : ObjectGuid::Empty);
    }

    void GuardCastEnded(Creature* guard, uint32 spell, bool done)
    {
        std::size_t const i = InFight() ? IndexOfGuard(guard) : kGuards;
        if (i == kGuards || _f.guards[i].cast.spell != spell || _f.guards[i].cast.end != CastEnd::None)
            return;
        _f.guards[i].cast.end = done ? CastEnd::Done : CastEnd::Stopped;
    }

    void GuardMoved(Creature* guard, uint32 type, uint32 id)
    {
        if (std::size_t const i = IndexOfGuard(guard); i != kGuards && i == _f.charger)
            _lane.MovementInform(type, id);
    }

    // The household yells through him.
    void SlewOne(Unit* victim)
    {
        if (InFight() && victim && victim->IsPlayer() && roll_chance_i(int32(Tune::kSlayYellPct)))
            Talk(SAY_SLAY, victim);
    }

    void HouseholdPulled(Unit* who)
    {
        if (!InFight() && !Won())
            DungeonKit::LinkPull(me, who);
    }

    // ---- the defeat and the summoning (stock) ----

    void SpellHit(Unit* /*caster*/, SpellInfo const* spell) override
    {
        if (spell->Id != SPELL_TELEPORT_SELF || !Defeated() || _summoning)
            return;

        me->SetNpcFlag(UNIT_NPC_FLAG_GOSSIP);
        Position place = PositionOf(kMajordomoAtRagnaros);
        me->SetHomePosition(place);
        me->NearTeleportTo(place);
        _scene.Reset();
    }

    void sGossipSelect(Player* player, uint32 menuId, uint32 /*gossipListId*/) override
    {
        if (menuId != kGossipMenu || !Defeated())
            return;

        CloseGossipMenuFor(player);
        me->RemoveNpcFlag(UNIT_NPC_FLAG_GOSSIP);
        Talk(SAY_RAG_SUM_1, player);
        DoAction(ACTION_START_RAGNAROS_INTRO);
    }

    void DoAction(int32 action) override
    {
        if (action != ACTION_START_RAGNAROS_INTRO || _summoning || !Defeated())
            return;

        _summoning = true;
        _scene.Reset();
        _scene.ScheduleEvent(SCENE_WALK, Ms(SceneTime::kWalk));
    }

    void MovementInform(uint32 type, uint32 id) override
    {
        if (!_summoning || type != POINT_MOTION_TYPE || id != kSummonWalkPoint)
            return;

        DoCastAOE(SPELL_SUMMON_RAGNAROS);
        _scene.ScheduleEvent(SCENE_BEHOLD, Ms(SceneTime::kBehold));
    }

protected:
    // ================================================================================================================
    // The frame's hooks
    // ================================================================================================================

    bool BrandBusy(uint32 /*brand*/) const override { return BrandBusyAt(FightMs(), !_f.champion); }

    std::vector<uint32> MarkAuras() const override { return { SPELL_COAL_CARRIED }; }

    // He is none: nothing can hit him, and a standard's spear must not be spent on him.
    std::vector<Creature*> FightEnemies() override
    {
        std::vector<Creature*> out;
        for (std::size_t i = 0; i < kGuards; ++i)
            if (Creature* guard = Living(i))
                out.push_back(guard);
        return out;
    }

    bool OutOfPlay(Player const* player) const override
    {
        return McRaidBossAI::OutOfPlay(player) || std::any_of(_f.carriers.begin(), _f.carriers.end(),
            [player](CarrierRun const& c) { return !c.carrying && c.player == player->GetGUID(); });
    }

    void FightAuras(std::vector<uint32>& spells) const override
    {
        spells.insert(spells.end(), { SPELL_COAL_CARRIED, SPELL_THUNDER_CLAP_HIT, SPELL_HOLY_FIRE_BURN,
            SPELL_IGNITE });
    }

    // The guards are sent by the pull itself; the stalkers and Ragnaros never are.
    bool ZoneSummon(Creature* /*summon*/) const override { return false; }

    void OnSummoned(Creature* summon) override
    {
        if (summon->GetEntry() != NPC_RAGNAROS)
            return;

        summons.Despawn(summon);        // off the list only: his own death must not take Ragnaros away
        summon->CastSpell(summon, SPELL_RAGNAROS_FADE);
        summon->CastSpell(summon, SPELL_RAGNAROS_SUBMERGED, true);
        summon->SetUnitFlag(UNIT_FLAG_NON_ATTACKABLE);
        summon->SetImmuneToAll(true);
        summon->SetReactState(REACT_PASSIVE);
    }

    void OnSummonDespawned(Creature* summon) override
    {
        for (std::size_t i = 0; i < kGuards; ++i)
        {
            if (_bodies[i] != summon->GetGUID())
                continue;

            _bodies[i].Clear();
            if (InFight() && _f.guards[i].alive)        // taken away alive (a GM): it counts as dead
                _f.deaths.emplace_back(i, ObjectGuid::Empty);
        }
    }

    void OnReset() override
    {
        _f = Fight();
        _arena.Reset();
        _idleMs = kIdlePollMs;      // the household is back at the next idle update
        me->SetReactState(REACT_PASSIVE);
        if (Defeated())
            Yield();
        else
        {
            me->RemoveNpcFlag(UNIT_NPC_FLAG_GOSSIP);
            me->SetUnitFlag(UNIT_FLAG_NON_ATTACKABLE);
        }
    }

    void OnPull(Unit* /*who*/) override
    {
        _f = Fight();
        BossMechanics::EncounterOptions options;
        options.bossStateId = kSlot;
        Mechanic::BeginEncounter(me, options);

        Household();
        for (std::size_t i = 0; i < kGuards; ++i)
        {
            Creature* guard = Body(i);
            if (!guard)
                continue;

            _f.guards[i].guid = guard->GetGUID();
            _f.guards[i].alive = true;
            ApplyAddHealth(guard, DungeonKit::RaidCount::HealthFor(Held(), GuardHealthPerPlayer(Heroic())));
            Mechanic::TrackUnit(me, guard);
        }
        for (std::size_t i = 0; i < kGuards; ++i)
            if (Creature* guard = Living(i))
                DoZoneInCombat(guard);
        for (uint8 a = 0; a < AB_COUNT; ++a)
        {
            _f.dueMs[a] = kAbilities[a].firstMs;
            _f.turn[a] = kGuards - 1;
        }
        _f.white = urand(0, 1) ? WING_NORTH : WING_SOUTH;

        _f.coals = Mechanic::ZoneSet(me, BossMechanics::ZoneSets::Spec().Tick(Ms(Tune::kCoalTickMs)))
            .Damage(Tune::kCoalsPct).TankDamage(Tune::kCoalsPct).School(kSchoolFire).Spell(SPELL_COAL_BURN)
            .Color(BossMechanics::Color::Orange).Tag(TAG_COALS).Handle();
        if (_f.coals)
            Mechanic::ZoneSetAdd(me, _f.coals, At(kCoals, kCoalsZ), Tune::kCoalsYd, Ms(0));

        _arena.Engage(me);
        UpdateShields();
        Describe();
        Talk(SAY_AGGRO);
        Fired("household", Acore::StringFormat("n={} per_player={} white={}", CountLiving(AliveNow()),
            GuardHealthPerPlayer(Heroic()), _f.white == WING_NORTH ? "north" : "south"));
    }

    void OnFightEnd(DungeonKit::Raid::FightEnd why) override
    {
        // The slot falls back to NOT_STARTED after this, and the instance would raise the dead Healers and Elites.
        if (why != DungeonKit::Raid::FightEnd::Kill)
            for (ObjectGuid const& guid : _corpses)
                if (Creature* corpse = ObjectAccessor::GetCreature(*me, guid))
                    corpse->DespawnOrUnsummon();
        _corpses.clear();
        if (_f.charger < kGuards)
            _lane.Stop(Body(_f.charger));
        _coal.Clear(me);
        for (GuardRun& g : _f.guards)
            DropAll(g.marks);
        for (CarrierRun& c : _f.carriers)
            Drop(c.spotRun);
        for (MechanicHandle& h : _f.parks)
            Drop(h);
        for (auto& [pct, floor] : _f.floors)
            Drop(floor);
        Drop(_f.coals);
        _arena.Reset();
        LogSummary(me, kBossKeys[kSlot], Counters());
        _f = Fight();
    }

    std::string PullDetail() const override
    {
        return Acore::StringFormat("guards={}", kGuards);
    }

    std::string KillDetail() const override
    {
        return Acore::StringFormat("trades={} coals={}/{} kicked={} returned={}", _f.n.trades, _f.n.delivered,
            _f.n.thrown, _f.n.kicked, _f.n.returned);
    }

    // The Cache is his loot: the instance is told how much before the frame lets go of the raid's count. It fills the
    // chest when it is first opened, and hands out the encounter's credit.
    void OnKill(Unit* /*killer*/) override
    {
        if (instance)
            instance->SetData(DATA_CACHE_LOOT, LootCount());
    }

    // The last guard fell: he gives up (stock's lines and times).
    void OnWon() override
    {
        Yield();
        Talk(SAY_DEFEAT);
        _scene.Reset();
        _scene.ScheduleEvent(SCENE_DEFEAT_2, Ms(SceneTime::kDefeat2));
    }

    void UpdateIdle(uint32 diff) override
    {
        if (Won() || Defeated())
        {
            UpdateScene(diff);
            return;
        }

        _idleMs += diff;
        if (_idleMs < kIdlePollMs || !me->IsAlive() || me->IsInEvadeMode() || InFight())
            return;

        _idleMs = 0;
        Household();
    }

    void UpdateFight(uint32 diff) override
    {
        if (!_arena.Update(me, diff))
            return;     // nobody was left in the room: evading

        if (BuryTheDead())
            return;     // the last one: the fight is won and its state gone

        uint32 const now = FightMs();
        PayReturns();
        UpdateGuards(now);
        UpdateCasts(now);
        UpdateAway(now, diff);
        LandStrikes(now);
        LandCrashes(now);
        UpdateTrades(now);
        UpdateThrows(now);
        UpdateCarriers(now, diff);
        UpdateAbilities(now);
        CallWards(now);
        _f.shieldPollMs += diff;
        if (_f.shieldPollMs >= Tune::kShieldPollMs)
        {
            _f.shieldPollMs = 0;
            UpdateShields();
        }
    }

    void OnBeat() override
    {
        uint32 const now = FightMs();
        KeepNear();
        SendBots();
        if (now >= _f.parkAtMs)
        {
            _f.parkAtMs = now + Tune::kParkRenewMs;
            RenewParks();
        }
    }

private:
    // ================================================================================================================
    // Helpers
    // ================================================================================================================

    bool Defeated() const { return instance && instance->GetBossState(kSlot) == DONE; }

    Creature* Body(std::size_t i) const
    {
        return _bodies[i] ? ObjectAccessor::GetCreature(*me, _bodies[i]) : nullptr;
    }

    // Guard `i` when it stands in this fight.
    Creature* Living(std::size_t i) const
    {
        Creature* guard = i < kGuards && _f.guards[i].alive ? Body(i) : nullptr;
        return guard && guard->IsAlive() ? guard : nullptr;
    }

    McMajordomo::Living AliveNow() const
    {
        McMajordomo::Living alive{};
        for (std::size_t i = 0; i < kGuards; ++i)
            alive[i] = Living(i) != nullptr;
        return alive;
    }

    // It stands on its place with nothing under way.
    bool Free(std::size_t i) const
    {
        GuardRun const& g = _f.guards[i];
        return Living(i) && !g.cast.spell && g.away == Away::None;
    }

    void Fired(char const* mechanic, std::string const& detail = {}) const
    {
        LogFiring(me, kBossKeys[kSlot], mechanic, FightMs(), detail);
    }

    // What the living guards have left, in thousands: two of these lines give the raid's damage.
    uint64 HealthLeftK() const
    {
        uint64 left = 0;
        for (std::size_t i = 0; i < kGuards; ++i)
            if (Creature const* guard = Living(i))
                left += guard->GetHealth();
        return left / 1000;
    }

    static std::string NameOf(std::size_t i)
    {
        return Acore::StringFormat("{}-{}", WingAt(i) == WING_NORTH ? "north" : "south", kKinds[KindAt(i)].key);
    }

    void Drop(MechanicHandle& handle)
    {
        if (handle)
            Mechanic::Cancel(me, handle);
        handle = {};
    }

    void DropAll(std::vector<MechanicHandle>& handles)
    {
        for (MechanicHandle& h : handles)
            Drop(h);
        handles.clear();
    }

    Position At(Spot const& spot, float nearZ = kFloorZ) const
    {
        float const z = me->GetMapHeight(spot.x, spot.y, nearZ + 4.f);
        return Position(spot.x, spot.y, z > INVALID_HEIGHT ? z : nearZ, 0.f);
    }

    static Spot PlaneOf(WorldObject const* o) { return { o->GetPositionX(), o->GetPositionY() }; }

    bool InRoom(Spot const& spot, float z) const { return _room.Contains({ spot.x, spot.y }, z); }

    // The players a pick may take: living, no game master, in the room, off the coals.
    std::vector<Player*> Raid() const
    {
        std::vector<Player*> out = MoltenCoreKit::LivingPlayers(me, Tune::kRoomYd);
        std::erase_if(out, [this](Player const* p) { return OutOfPlay(p); });
        return out;
    }

    static std::vector<Player*> Draw(std::vector<Player*> from, uint32 count)
    {
        std::vector<Player*> out;
        while (out.size() < count && !from.empty())
        {
            std::size_t const i = urand(0, uint32(from.size()) - 1);
            out.push_back(from[i]);
            from.erase(from.begin() + std::ptrdiff_t(i));
        }
        return out;
    }

    static Player* AnyOf(std::vector<Player*> const& from)
    {
        return from.empty() ? nullptr : from[urand(0, uint32(from.size()) - 1)];
    }

    // Some guard is on them, or tanking is what they are here for.
    bool Tanks(Player* p) const
    {
        if (p->HasTankSpec())
            return true;
        for (std::size_t i = 0; i < kGuards; ++i)
            if (Creature const* guard = Living(i); guard && guard->GetVictim() == p)
                return true;
        return false;
    }

    // Guard `i`'s percent: Encouragement and a standard's Inspire are not on the script's hits by themselves.
    float Pct(std::size_t i, float pct) const
    {
        return GuardPct(pct, _f.dead, Inspired(i));
    }

    bool Inspired(std::size_t i) const
    {
        Creature const* guard = Living(i);
        return guard && guard->HasAura(MoltenCoreKit::SPELL_BRAND_INSPIRE);
    }

    // A percent of the reference row on one unit (the tank row on a tank), whoever deals it.
    void Hit(Unit* dealer, Unit* target, uint32 spell, float pct)
    {
        int32 const amount = int32(DungeonKit::RefFlatOn(me, target, pct));
        dealer->CastCustomSpell(target, spell, &amount, nullptr, nullptr, true);
    }

    std::string Counters() const
    {
        Counts const& n = _f.n;
        std::string fired;
        for (uint8 a = 0; a < AB_COUNT; ++a)
            fired += Acore::StringFormat(" {}={}/{}", kAbilities[a].key, n.fired[a], n.skipped[a]);
        return Acore::StringFormat("deaths={} trades={} throws={} thrown={} delivered={} lost={} wards={} volleys={} "
            "kicked={} mixed={} returned={}{}", _f.dead, n.trades, n.throws, n.thrown, n.delivered, n.lost, n.wards,
            n.volleys, n.kicked, n.mixed, n.returned, fired);
    }

    // ================================================================================================================
    // The household: called, buried
    // ================================================================================================================

    // Every guard that is not there stands on its place again.
    void Household()
    {
        for (std::size_t i = 0; i < kGuards; ++i)
        {
            if (Creature const* body = Body(i); body && body->IsAlive())
                continue;

            Position at = At(kSpots[i]);
            at.SetOrientation(me->GetAbsoluteAngle(at.GetPositionX(), at.GetPositionY()));      // facing outward
            Creature* guard = me->SummonCreature(kKinds[KindAt(i)].entry, at, TEMPSUMMON_MANUAL_DESPAWN);
            if (!guard)
                continue;

            _bodies[i] = guard->GetGUID();
            guard->SetHomePosition(at);
        }
    }

    // The deaths since the last update. True: that was the last guard, and the fight is over.
    bool BuryTheDead()
    {
        if (_f.deaths.empty())
            return false;

        ObjectGuid last;
        std::vector<Kind> gone;
        for (auto const& [i, killer] : std::exchange(_f.deaths, {}))
        {
            if (!_f.guards[i].alive)
                continue;

            last = killer;
            _f.guards[i].alive = false;
            ++_f.dead;
            StopGuard(i);
            if (Creature* corpse = Body(i))
            {
                summons.Despawn(corpse);        // off the list only: its corpse stays when he gives up
                _corpses.push_back(corpse->GetGUID());
            }
            _bodies[i].Clear();
            McMajordomo::Living const alive = AliveNow();
            if (!LivingOf(KindAt(i), alive))
                gone.push_back(KindAt(i));
            Fired("guard-down", Acore::StringFormat("who={} dead={} left={}", NameOf(i), _f.dead, CountLiving(alive)));
        }

        uint32 const left = CountLiving(AliveNow());
        if (!left)
        {
            Win(ObjectAccessor::GetUnit(*me, last));
            return true;
        }

        for (std::size_t i = 0; i < kGuards; ++i)
            if (Creature* guard = Living(i))
                if (uint32 const has = DungeonKit::Stacks(guard, SPELL_ENCOURAGEMENT); has < _f.dead)
                    DungeonKit::AddStacks(guard, SPELL_ENCOURAGEMENT, int32(_f.dead - has), guard,
                        Tune::kEncourageMax);
        if (Heroic())
            for (Kind const k : gone)
            {
                Talk(EMOTE_DUTY);
                Fired("duty", Acore::StringFormat("kind={} heirs={}", kKinds[k].key, left));
            }
        if (left == 1)
            RaiseChampion();
        UpdateShields();
        Describe();
        return false;
    }

    void RaiseChampion()
    {
        for (std::size_t i = 0; i < kGuards; ++i)
            if (Creature* guard = Living(i))
            {
                _f.champion = true;
                uint32 const healed = guard->GetMaxHealth() - guard->GetHealth();
                guard->SetFullHealth();
                guard->CastSpell(guard, SPELL_CHAMPION, true);
                Talk(SAY_LAST_ADD);
                Fired("champion", Acore::StringFormat("who={} healed={} dead={}", NameOf(i), healed, _f.dead));
            }
    }

    // What it had under way goes with it (floor already burning burns out).
    void StopGuard(std::size_t i)
    {
        GuardRun& g = _f.guards[i];
        if (_f.charger == i)
        {
            _lane.Stop(Body(i));
            _f.charger = kGuards;
        }
        DropAll(g.marks);
        std::erase_if(_f.strikes, [i](StrikeRun const& s) { return s.guard == i; });
        g.cast = CastRun();
        g.away = Away::None;
        g.wears = WEARS_NONE;
    }

    // Separation Anxiety: a guard dragged more than 40 yd from him. One that stepped or charged is not dragged.
    void KeepNear()
    {
        for (std::size_t i = 0; i < kGuards; ++i)
            if (Creature* guard = Living(i); guard && _f.guards[i].away == Away::None
                && guard->GetExactDist2d(me) > Tune::kSeparationYd && !guard->HasAura(SPELL_SEPARATION_ANXIETY))
            {
                guard->CastSpell(guard, SPELL_SEPARATION_ANXIETY, true);
                Fired("separation", Acore::StringFormat("who={} yd={:.0f}", NameOf(i), guard->GetExactDist2d(me)));
            }
    }

    // ================================================================================================================
    // N1 the wing shields
    // ================================================================================================================

    void UpdateShields()
    {
        std::array<GuardView, kGuards> views;
        for (std::size_t i = 0; i < kGuards; ++i)
            if (Creature const* guard = Living(i))
                views[i] = { true, _f.guards[i].burnedUntilMs != 0, _f.guards[i].away != Away::None, PlaneOf(guard) };
        std::array<uint8, kGuards> const worn = ShieldsOf(views, _f.white);
        for (std::size_t i = 0; i < kGuards; ++i)
        {
            Creature* guard = Living(i);
            if (!guard)
                continue;

            GuardRun& g = _f.guards[i];
            bool const mixed = worn[i] == (WEARS_WHITE | WEARS_PURPLE);
            if (mixed && (g.wears & (WEARS_WHITE | WEARS_PURPLE)) != worn[i])
            {
                ++_f.n.mixed;
                Fired("mixed", Acore::StringFormat("who={}", NameOf(i)));
            }
            g.wears = uint8(worn[i] | (g.wardUntilMs ? WEARS_WARD : WEARS_NONE));
            Wear(guard, SPELL_SHIELD_WHITE, (worn[i] & WEARS_WHITE) != 0);
            Wear(guard, SPELL_SHIELD_PURPLE, (worn[i] & WEARS_PURPLE) != 0);
        }
    }

    static void Wear(Creature* guard, uint32 spell, bool on)
    {
        if (on == guard->HasAura(spell))
            return;
        if (on)
            guard->CastSpell(guard, spell, true);
        else
            guard->RemoveAurasDueToSpell(spell);
    }

    void UpdateTrades(uint32 now)
    {
        if (_f.champion)
            return;

        if (!_f.tradeSaid && now + Tune::kTradeWarnMs >= _f.tradeAtMs)
        {
            _f.tradeSaid = true;
            Talk(EMOTE_TRADE);
        }
        if (now >= _f.tradeAtMs)
            Trade(now);
    }

    void Trade(uint32 now)
    {
        ++_f.n.trades;
        _f.white = _f.white == WING_NORTH ? WING_SOUTH : WING_NORTH;
        _f.tradeAtMs = TradeAfter(now);
        _f.tradeSaid = false;
        UpdateShields();
        Fired("trade", Acore::StringFormat("n={} white={} next={} left_k={}", _f.n.trades,
            _f.white == WING_NORTH ? "north" : "south", _f.tradeAtMs / 1000, HealthLeftK()));
    }

    // What the shields and Wards sent back since the last update.
    void PayReturns()
    {
        for (auto const& [who, what] : std::exchange(_f.returns, {}))
        {
            Player* p = ObjectAccessor::GetPlayer(*me, who.first);
            if (!p || !p->IsAlive())
                continue;

            _f.n.returned += what.first;
            int32 const amount = int32(what.first);
            Creature* guard = ObjectAccessor::GetCreature(*me, what.second);
            Unit* dealer = guard && guard->IsAlive() ? guard : me;
            dealer->CastCustomSpell(p, kReturnSpells[who.second], &amount, nullptr, nullptr, true);
        }
    }

    // ================================================================================================================
    // N2 into the coals
    // ================================================================================================================

    MoltenCoreKit::StandardSpec CoalSpec()
    {
        MoltenCoreKit::StandardSpec spec;
        spec.plant = false;
        spec.flightSpell = SPELL_COAL_FLIGHT;
        spec.flightSpeed = Tune::kFlightSpeed;
        spec.enemies = [this] { return FightEnemies(); };
        spec.onPierce = [this](ObjectGuid puller, Creature* target)
        {
            if (target)
                _f.coalsLanded.emplace_back(puller, target->GetGUID());
        };
        spec.key = kBossKeys[kSlot];
        return spec;
    }

    void UpdateThrows(uint32 now)
    {
        if (!_f.throwSaid && now + Tune::kThrowWarnMs >= _f.throwAtMs)
        {
            _f.throwSaid = true;
            Talk(EMOTE_COALS);
        }
        if (now < _f.throwAtMs)
            return;

        _f.throwAtMs = ThrowAfter(now);
        _f.throwSaid = false;
        ThrowInto(nullptr);
    }

    bool ThrowInto(Player* forced)
    {
        std::vector<Player*> picked;
        if (forced)
            picked.push_back(forced);
        else
        {
            std::vector<Player*> pool = Raid();
            std::erase_if(pool, [this](Player* p) { return Tanks(p) || p->HasAura(SPELL_COAL_CARRIED); });
            picked = Draw(std::move(pool), Targets(Tune::kThrowPer));
        }
        ++_f.n.throws;
        std::string who;
        for (uint32 i = 0; i < picked.size(); ++i)
        {
            Player* p = picked[i];
            Position const at = At(LandingSpot(i, uint32(picked.size())), kCoalsZ);
            me->CastSpell(p, SPELL_INTO_THE_COALS, true);
            p->NearTeleportTo(at.GetPositionX(), at.GetPositionY(), at.GetPositionZ(), p->GetOrientation());
            CarrierRun run;
            run.player = p->GetGUID();
            run.thrownAtMs = FightMs();
            _f.carriers.push_back(run);
            ++_f.n.thrown;
            who += Acore::StringFormat("{}{}", who.empty() ? "" : ",", p->GetName());
        }
        SendBots();
        Fired("coals", Acore::StringFormat("n={} who={} left_k={}", picked.size(), who.empty() ? "-" : who,
            HealthLeftK()));
        return !picked.empty();
    }

    void UpdateCarriers(uint32 now, uint32 diff)
    {
        _coal.Update(me, diff);
        for (auto const& [player, guard] : std::exchange(_f.coalsLanded, {}))
            for (std::size_t i = 0; i < kGuards; ++i)
                if (_f.guards[i].guid == guard && Living(i))
                    Burn(i, player, now);

        // Every update: whoever leaves the coals at once is still seen on them.
        for (CarrierRun& c : _f.carriers)
            if (Player const* p = c.seen ? nullptr : ObjectAccessor::GetPlayer(*me, c.player))
                c.seen = OnCoals(p);

        _f.carryPollMs += diff;
        if (_f.carryPollMs < kCarryPollMs)
            return;

        _f.carryPollMs = 0;
        // Out of the fight's list first: a burn may kill its carrier, and the hooks read the list.
        std::vector<CarrierRun> carriers = std::exchange(_f.carriers, {});
        std::erase_if(carriers, [this, now](CarrierRun& c) { return Carried(c, now); });
        _f.carriers.insert(_f.carriers.begin(), carriers.begin(), carriers.end());
    }

    static bool OnCoals(Player const* p)
    {
        return YardsSq(PlaneOf(p), kCoals) <= Tune::kCoalsYd * Tune::kCoalsYd;
    }

    // One carrier's step. True: the coal is gone.
    bool Carried(CarrierRun& c, uint32 now)
    {
        Player* p = ObjectAccessor::GetPlayer(*me, c.player);
        if (!p || !p->IsAlive())
            return CoalLost(c, p, "carrier-gone");
        if (c.carrying && !p->HasAura(SPELL_COAL_CARRIED))
            return CoalLost(c, p, now + kCarryPollMs >= c.untilMs ? "burnt-out" : "put-down");

        if (!c.carrying)
        {
            CoalStep const step = CoalPickup(c.seen, OnCoals(p), now - c.thrownAtMs);
            if (step == CoalStep::Lost)
                return CoalLost(c, p, "never-landed");
            if (step == CoalStep::Wait)
                return false;       // the coals burn whoever stands on them (TAG_COALS)

            c.carrying = true;
            c.untilMs = now + Tune::kCarryMs;
            c.burnAtMs = now + Tune::kCoalTickMs;
            me->CastSpell(p, SPELL_COAL_CARRIED, true);
            if (!p->HasAura(SPELL_COAL_CARRIED))
                return CoalLost(c, p, "immune");
        }
        if (std::size_t const to = CoalGoal(c, p); to != kGuards)
        {
            Creature* guard = Living(to);
            if (guard && p->IsWithinDistInMap(guard, Tune::kDeliverYd))
            {
                p->RemoveAurasDueToSpell(SPELL_COAL_CARRIED);
                _coal.FlyAt(me, p, guard, p->GetGUID());
                Drop(c.spotRun);
                return true;
            }
        }
        if (now >= c.untilMs)
            return CoalLost(c, p, "burnt-out");
        if (now >= c.burnAtMs)
        {
            c.burnAtMs += Tune::kCoalTickMs;
            Hit(me, p, SPELL_COAL_CARRY_BURN, Tune::kCarryPct);
        }
        return false;
    }

    bool CoalLost(CarrierRun& c, Player* p, char const* why)
    {
        ++_f.n.lost;
        Drop(c.spotRun);
        if (p)
            p->RemoveAurasDueToSpell(SPELL_COAL_CARRIED);
        Fired("coal-lost", Acore::StringFormat("who={} why={}", p ? p->GetName() : "?", why));
        return true;
    }

    // Whom this coal is for: a bot's called guard; a player's own target when it is a guard; else the nearest.
    std::size_t CoalGoal(CarrierRun const& c, Player* p) const
    {
        if (IsBotPlayer(p) && Living(c.called))
            return c.called;
        for (ObjectGuid const& guid : { p->GetTarget(), p->GetVictim() ? p->GetVictim()->GetGUID() : ObjectGuid() })
            for (std::size_t i = 0; i < kGuards; ++i)
                if (guid && _f.guards[i].guid == guid && Living(i))
                    return i;
        std::size_t nearest = kGuards;
        for (std::size_t i = 0; i < kGuards; ++i)
            if (Creature const* guard = Living(i))
                if (nearest == kGuards || p->GetExactDist2d(guard) < p->GetExactDist2d(Living(nearest)))
                    nearest = i;
        return nearest;
    }

    // The coal landed: 15 s open to everyone; a second only starts the time over.
    void Burn(std::size_t i, ObjectGuid by, uint32 now)
    {
        Creature* guard = Living(i);
        GuardRun& g = _f.guards[i];
        bool const again = g.burnedUntilMs != 0;
        bool const warded = g.wardUntilMs != 0;
        ++_f.n.delivered;
        g.burnedUntilMs = now + Tune::kBurnedMs;
        g.wardUntilMs = 0;
        guard->RemoveAurasDueToSpell(SPELL_WARD);
        guard->RemoveAurasDueToSpell(SPELL_RENEW);
        guard->RemoveAurasDueToSpell(SPELL_BURNED_GUARD);
        guard->CastSpell(guard, SPELL_BURNED_GUARD, true);
        UpdateShields();
        Player const* p = ObjectAccessor::GetPlayer(*me, by);
        Fired("coal-lands", Acore::StringFormat("who={} by={} again={} ward={}", NameOf(i), p ? p->GetName() : "?",
            again ? 1 : 0, warded ? 1 : 0));
    }

    // Every bot with a coal, or on the coals, is sent to the guard it burns.
    void SendBots()
    {
        for (CarrierRun& c : _f.carriers)
        {
            Player* p = ObjectAccessor::GetPlayer(*me, c.player);
            if (!p || !p->IsAlive() || !IsBotPlayer(p))
                continue;

            std::vector<CoalTarget> guards;
            for (std::size_t i = 0; i < kGuards; ++i)
                if (Living(i) && _f.guards[i].away == Away::None)
                    guards.push_back({ i, kKinds[KindAt(i)].killRank, _f.guards[i].wardUntilMs != 0,
                        _f.guards[i].burnedUntilMs != 0, std::any_of(_f.carriers.begin(), _f.carriers.end(),
                        [&c, i](CarrierRun const& o) { return &o != &c && o.called == i; }) });
            std::size_t const call = CallGuard(guards).value_or(kGuards);
            Creature const* guard = Living(call);
            if (!guard)
            {
                Drop(c.spotRun);
                c.called = kGuards;
                continue;
            }
            // Beside it, on the coals' side.
            float const a = std::atan2(kCoals.y - guard->GetPositionY(), kCoals.x - guard->GetPositionX());
            Position const spot(guard->GetPositionX() + std::cos(a) * Tune::kCarrySpotYd,
                guard->GetPositionY() + std::sin(a) * Tune::kCarrySpotYd, guard->GetPositionZ(), 0.f);
            if (c.spotRun && c.called == call && c.spot.GetExactDist2d(&spot) < 2.f)
                continue;

            Drop(c.spotRun);
            c.called = call;
            c.spot = spot;
            std::unordered_map<ObjectGuid, Position> spots{ { c.player, spot } };
            c.spotRun = Mechanic::Spot(me, spots, Ms(Tune::kCarryMs), 2.f).NoTelegraph().Tag(TAG_CARRY).Handle();
        }
    }

    // ================================================================================================================
    // The guards' states and casts
    // ================================================================================================================

    void UpdateGuards(uint32 now)
    {
        for (std::size_t i = 0; i < kGuards; ++i)
        {
            Creature* guard = Living(i);
            if (!guard)
                continue;

            GuardRun& g = _f.guards[i];
            if (g.burnedUntilMs && now >= g.burnedUntilMs)
            {
                g.burnedUntilMs = 0;
                guard->RemoveAurasDueToSpell(SPELL_BURNED_GUARD);
                UpdateShields();
            }
            if (g.wardUntilMs && now >= g.wardUntilMs)
            {
                g.wardUntilMs = 0;
                g.wears &= uint8(~WEARS_WARD);
                guard->RemoveAurasDueToSpell(SPELL_WARD);
            }
        }
    }

    bool StartCast(std::size_t i, uint32 spell, Unit* target, uint32 castMs)
    {
        Creature* guard = Living(i);
        if (!guard || !target)
            return false;

        CastRun& cast = _f.guards[i].cast;
        cast = CastRun();
        cast.spell = spell;
        cast.target = target->GetGUID();
        cast.startMs = FightMs();
        cast.castMs = castMs;
        guard->CastSpell(target, spell, false);
        if (guard->FindCurrentSpellBySpellId(spell))
            return true;

        cast = CastRun();           // its school is still locked by a kick
        return false;
    }

    void UpdateCasts(uint32 now)
    {
        for (std::size_t i = 0; i < kGuards; ++i)
        {
            GuardRun& g = _f.guards[i];
            Creature* guard = Living(i);
            if (!guard || !g.cast.spell)
                continue;

            // A cast that ended with neither callback is polled.
            if (g.cast.end == CastEnd::None && (now > g.cast.startMs + g.cast.castMs + kCastSlackMs
                || (now > g.cast.startMs + 500 && !guard->FindCurrentSpellBySpellId(g.cast.spell))))
                g.cast.end = CastEnd::Stopped;
            if (g.cast.end == CastEnd::None)
                continue;

            CastRun const cast = std::exchange(g.cast, CastRun());
            if (cast.end == CastEnd::Done)
                CastLands(i, guard, cast, now);
            else
            {
                ++_f.n.kicked;
                Fired("stopped", Acore::StringFormat("who={} spell={}", NameOf(i), cast.spell));
            }
        }
    }

    void CastLands(std::size_t i, Creature* guard, CastRun const& cast, uint32 now)
    {
        Unit* target = ObjectAccessor::GetUnit(*me, cast.target);
        if (cast.spell == SPELL_VOLLEY)
        {
            ++_f.n.volleys;
            std::vector<Player*> const hit = MoltenCoreKit::LivingPlayers(guard, Tune::kVolleyYd);
            for (Player* p : hit)
                Hit(guard, p, SPELL_VOLLEY_HIT, Pct(i, Tune::kVolleyPct));
            Fired("volley", Acore::StringFormat("who={} hit={}", NameOf(i), hit.size()));
            return;
        }
        if (!target || !target->IsAlive())
            return;

        switch (cast.spell)
        {
            case SPELL_WARD_CAST:
                LayWard(target, now);
                break;
            case SPELL_FIREBALL:
                Hit(guard, target, SPELL_FIREBALL_HIT, Pct(i, Tune::kFireballPct));
                break;
            case SPELL_SHADOW_BOLT:
                Hit(guard, target, SPELL_SHADOW_BOLT_HIT, Pct(i, Tune::kShadowBoltPct));
                break;
            case SPELL_HOLY_FIRE:
                Hit(guard, target, SPELL_HOLY_FIRE_BURN, Pct(i, Tune::kHolyBurnPct));
                Hit(guard, target, SPELL_HOLY_FIRE_HIT, Pct(i, Tune::kHolyFirePct));
                break;
            default:
                break;              // Flame Strike: the ground owns the hit
        }
    }

    // ================================================================================================================
    // N6 Ward
    // ================================================================================================================

    // Under 30% a Healer (or an heir) is called for it, once per guard every 30 s.
    void CallWards(uint32 now)
    {
        for (std::size_t i = 0; i < kGuards; ++i)
        {
            Creature* guard = Living(i);
            GuardRun& g = _f.guards[i];
            if (guard && guard->GetHealthPct() < Tune::kWardBelowPct && !g.burnedUntilMs && !g.wardUntilMs
                && now >= g.wardReadyMs)
                CallWard(i, now);
        }
    }

    bool CallWard(std::size_t i, uint32 now)
    {
        std::optional<std::size_t> const caster = TakeTurn(CasterPool(KIND_HEALER, Duty::Signature, Heroic(),
            AliveNow()), _f.wardTurn, [this](std::size_t c) { return Free(c); });
        if (!caster || !StartCast(*caster, SPELL_WARD_CAST, Living(i), Tune::kWardCastMs))
            return false;

        _f.wardTurn = *caster;
        _f.guards[i].wardReadyMs = now + Tune::kWardGapMs;
        Fired("ward-cast", Acore::StringFormat("by={} on={}", NameOf(*caster), NameOf(i)));
        return true;
    }

    void LayWard(Unit* target, uint32 now)
    {
        for (std::size_t i = 0; i < kGuards; ++i)
        {
            GuardRun& g = _f.guards[i];
            if (g.guid != target->GetGUID() || g.burnedUntilMs)
                continue;

            ++_f.n.wards;
            g.wardUntilMs = now + Tune::kWardMs;
            g.wears |= WEARS_WARD;
            target->CastSpell(target, SPELL_WARD, true);
            Fired("ward", Acore::StringFormat("on={}", NameOf(i)));
        }
    }

    // ================================================================================================================
    // Off their places
    // ================================================================================================================

    void UpdateAway(uint32 now, uint32 diff)
    {
        for (std::size_t i = 0; i < kGuards; ++i)
        {
            Creature* guard = Living(i);
            GuardRun& g = _f.guards[i];
            if (!guard || g.away == Away::None)
                continue;

            switch (g.away)
            {
                case Away::Turn:
                    if (now >= g.awayUntilMs)
                        Rush(i, guard);
                    break;
                case Away::Run:
                    if (_lane.Update(guard, diff) != DungeonKit::ChargeStep::Running)
                        Clap(i, guard);
                    break;
                case Away::Step:
                    if (!g.cast.spell)
                        WalkBack(i, guard);
                    break;
                case Away::Walk:
                    if (Back(i, guard) || now >= g.awayUntilMs)
                        Settle(i, guard);
                    break;
                case Away::Spin:
                case Away::Pulse:
                    if (g.lookAtMs && now >= g.lookAtMs)
                    {
                        g.lookAtMs = 0;
                        if (g.away == Away::Spin)
                            guard->CastSpell(guard, SPELL_WHIRLWIND, true);
                        else
                            NovaBursts(i, guard);
                    }
                    if (now >= g.awayUntilMs)
                    {
                        g.marks.clear();        // resolved
                        g.away = Away::None;
                        Chase(i, guard);
                    }
                    break;
                default:
                    break;
            }
        }
    }

    static void Chase(std::size_t i, Creature* guard)
    {
        if (KindAt(i) == KIND_ELITE && guard->GetVictim())
            guard->GetMotionMaster()->MoveChase(guard->GetVictim());
    }

    void WalkBack(std::size_t i, Creature* guard)
    {
        GuardRun& g = _f.guards[i];
        g.away = Away::Walk;
        g.awayUntilMs = FightMs() + Tune::kWalkMaxMs;
        guard->GetMotionMaster()->Clear();
        if (KindAt(i) == KIND_ELITE)
            Chase(i, guard);
        else
            guard->GetMotionMaster()->MovePoint(kHomePoint, At(kSpots[i]));
    }

    bool Back(std::size_t i, Creature* guard) const
    {
        if (KindAt(i) == KIND_ELITE)
            return guard->GetVictim() && guard->IsWithinMeleeRange(guard->GetVictim());
        return YardsSq(PlaneOf(guard), kSpots[i]) <= kHomeYd * kHomeYd;
    }

    void Settle(std::size_t i, Creature* guard)
    {
        if (KindAt(i) != KIND_ELITE)
        {
            if (!Back(i, guard))
            {
                Position place = At(kSpots[i]);
                guard->NearTeleportTo(place);
            }
            StopHere(guard);
            if (guard->GetVictim())
                guard->SetFacingToObject(guard->GetVictim());
        }
        _f.guards[i].away = Away::None;
    }

    // ================================================================================================================
    // The type timers
    // ================================================================================================================

    void UpdateAbilities(uint32 now)
    {
        McMajordomo::Living const alive = AliveNow();
        for (uint8 a = 0; a < AB_COUNT; ++a)
        {
            AbilityRow const& row = kAbilities[a];
            if (now < _f.dueMs[a])
                continue;

            std::vector<std::size_t> const pool = CasterPool(row.kind, row.duty, Heroic(), alive);
            std::optional<std::size_t> const caster = TakeTurn(pool, _f.turn[a],
                [this, &row](std::size_t i) { return row.instant || Free(i); });
            if (!pool.empty() && !caster && now < _f.dueMs[a] + row.retryMs)
                continue;           // all of them are busy: its turn waits a little

            _f.dueMs[a] = NextDue(_f.dueMs[a], row.everyMs, now);
            if (!caster)
            {
                if (!pool.empty())
                    ++_f.n.skipped[a];
                continue;
            }
            _f.turn[a] = *caster;
            ++(Fire(Ability(a), *caster, nullptr) ? _f.n.fired[a] : _f.n.skipped[a]);
            NoteNext(Ability(a), pool, now);
        }
    }

    // The bots keep a kick for the next of it.
    void NoteNext(Ability a, std::vector<std::size_t> const& pool, uint32 now)
    {
        if (a != AB_STEP && a != AB_HOLY_FIRE)
            return;
        if (std::optional<std::size_t> const next = TakeTurn(pool, _f.turn[a], [](std::size_t) { return true; }))
            if (Creature* guard = Living(*next))
                Mechanic::NoteNextCastIn(guard, a == AB_STEP ? SPELL_VOLLEY : SPELL_HOLY_FIRE,
                    Ms(_f.dueMs[a] - now));
    }

    bool Fire(Ability a, std::size_t i, Player* forced)
    {
        Creature* guard = Living(i);
        if (!guard)
            return false;

        switch (a)
        {
            case AB_FLAME_STRIKE:   return FlameStrike(i, guard, forced);
            case AB_CHARGE:         return Charge(i, guard, forced);
            case AB_STEP:           return Step(i, guard, forced);
            case AB_WHIRLWIND:      return Whirlwind(i, guard);
            case AB_HOLY_NOVA:      return HolyNova(i, guard);
            case AB_SHADOW_CRASH:   return ShadowCrash(i, guard, forced);
            case AB_IGNITE:         return Ignite(i, guard);
            case AB_RENEW:          return Renew(i, guard);
            case AB_FIREBALL:       return Fireball(i, guard, forced);
            case AB_SHADOW_BOLT:    return Bolt(i, guard, SPELL_SHADOW_BOLT);
            case AB_HOLY_FIRE:      return Bolt(i, guard, SPELL_HOLY_FIRE);
            default:                return false;
        }
    }

    // ---- N4 ----

    bool FlameStrike(std::size_t i, Creature* guard, Player* forced)
    {
        std::vector<Player*> const picked = forced ? std::vector<Player*>{ forced }
            : Draw(Raid(), Targets(Tune::kStrikePer));
        if (picked.empty())
            return false;

        StrikeRun run;
        run.guard = i;
        run.landAtMs = FightMs() + Tune::kStrikeWarnMs;
        run.dead = _f.dead;
        run.inspired = Inspired(i);
        GuardRun& g = _f.guards[i];
        g.marks.clear();            // its last ones have long resolved
        for (Player* p : picked)
        {
            run.spots.push_back(p->GetPosition());
            float const pct = Pct(i, Tune::kStrikePct);
            g.marks.push_back(Mechanic::Circle(me, BossMechanics::Anchor(p->GetPosition()), Tune::kStrikeYd,
                Ms(Tune::kStrikeWarnMs)).Damage(pct).TankDamage(pct).Spell(SPELL_FLAME_STRIKE_HIT).Weakened()
                .Color(BossMechanics::Color::Red).Tag(TAG_FLAME_STRIKE).Handle());
        }
        _f.strikes.push_back(std::move(run));
        StartCast(i, SPELL_FLAME_STRIKE, guard, Tune::kStrikeWarnMs);
        Fired("strike", Acore::StringFormat("by={} n={} pct={:.0f}", NameOf(i), picked.size(),
            Pct(i, Tune::kStrikePct)));
        return true;
    }

    void LandStrikes(uint32 now)
    {
        for (StrikeRun const& run : _f.strikes)
            if (now >= run.landAtMs)
                for (Position const& at : run.spots)
                    BurnFloor(at, GuardPct(Tune::kFloorPct, run.dead, run.inspired));
        std::erase_if(_f.strikes, [now](StrikeRun const& run) { return now >= run.landAtMs; });
    }

    // One ZoneSet a strength: Encouragement does not touch what already burns.
    void BurnFloor(Position const& at, float pct)
    {
        MechanicHandle& floor = _f.floors[uint32(std::lround(pct * 10.f))];
        if (!floor)
            floor = Mechanic::ZoneSet(me, BossMechanics::ZoneSets::Spec().Tick(Ms(Tune::kFloorTickMs))).Damage(pct)
                .TankDamage(pct).School(kSchoolFire).Spell(SPELL_FLAME_STRIKE_BURN)
                .Color(BossMechanics::Color::Orange).Tag(TAG_FLAME_STRIKE_BURN).Handle();
        if (!floor)
            return;

        Mechanic::ZoneSetAdd(me, floor, at, Tune::kStrikeYd, Ms(Tune::kFloorGraceMs), Ms(Tune::kFloorMs));
        Look(at, SPELL_FLAME_STRIKE_GROUND, Tune::kFloorGraceMs + Tune::kFloorMs);
    }

    // A stalker that shows `spell` for `ms`.
    void Look(Position const& at, uint32 spell, uint32 ms)
    {
        if (Creature* look = me->SummonCreature(MoltenCoreKit::NPC_KIT_STALKER, at, TEMPSUMMON_TIMED_DESPAWN, ms))
        {
            look->SetReactState(REACT_PASSIVE);
            look->CastSpell(look, spell, true);
        }
    }

    // ---- N3 ----

    bool Charge(std::size_t i, Creature* guard, Player* forced)
    {
        Player* target = forced;
        if (!target)
            for (Player* p : Raid())
                if (float const yd = guard->GetExactDist2d(p); yd >= Tune::kChargeMinYd
                    && (!target || yd > guard->GetExactDist2d(target)))
                    target = p;
        if (!target || _f.charger != kGuards)
            return false;

        GuardRun& g = _f.guards[i];
        g.marks.clear();
        g.away = Away::Turn;
        g.awayUntilMs = FightMs() + Tune::kChargeTurnMs;
        g.prey = target->GetGUID();
        StopHere(guard);
        guard->SetFacingToObject(target);
        // The circle is a warning only: the clap comes with the guard, not with a clock.
        uint32 const runMs = uint32(guard->GetExactDist2d(target) / Tune::kChargeSpeed * 1000.f);
        g.marks.push_back(Mechanic::RunOut(me, target, Tune::kClapYd, Ms(Tune::kChargeTurnMs + runMs))
            .Color(BossMechanics::Color::Red).Tag(TAG_CHARGE).Handle());
        Fired("charge", Acore::StringFormat("by={} at={} yd={:.0f}", NameOf(i), target->GetName(),
            guard->GetExactDist2d(target)));
        return true;
    }

    void Rush(std::size_t i, Creature* guard)
    {
        GuardRun& g = _f.guards[i];
        Player* target = ObjectAccessor::GetPlayer(*me, g.prey);
        if (!target || !target->IsAlive() || OutOfPlay(target))
        {
            DropAll(g.marks);
            Fired("charge-over", "why=prey-gone");
            WalkBack(i, guard);
            return;
        }
        DungeonKit::LaneChargeSpec spec;
        spec.strike.overrun = 0.f;
        spec.room = &_room;
        spec.rayYd = Tune::kRoomYd;
        spec.speed = Tune::kChargeSpeed;
        guard->CastSpell(target, SPELL_CHARGE, true);
        g.away = Away::Run;
        if (_lane.Launch(guard, _lane.Plan(guard, target, spec), spec))
            _f.charger = i;
        else
            Clap(i, guard);         // they stand at its feet
    }

    void Clap(std::size_t i, Creature* guard)
    {
        GuardRun& g = _f.guards[i];
        _f.charger = kGuards;
        DropAll(g.marks);
        guard->CastSpell(guard, SPELL_THUNDER_CLAP, true);
        std::vector<Player*> const hit = MoltenCoreKit::LivingPlayers(guard, Tune::kClapYd);
        for (Player* p : hit)
            Hit(guard, p, SPELL_THUNDER_CLAP_HIT, Pct(i, Tune::kClapPct));
        Fired("clap", Acore::StringFormat("by={} hit={} pct={:.0f}", NameOf(i), hit.size(), Pct(i, Tune::kClapPct)));
        WalkBack(i, guard);
    }

    // ---- N5 ----

    bool Step(std::size_t i, Creature* guard, Player* forced)
    {
        Player* target = forced;
        if (!target)
        {
            std::vector<Player*> pool = Raid();
            std::erase_if(pool, [this, guard](Player* p)
            {
                return Tanks(p) || guard->GetExactDist2d(p) < Tune::kStepMinYd;
            });
            target = AnyOf(pool);
        }
        if (!target)
            return false;

        // Beside them, on its own side of them.
        float const a = std::atan2(guard->GetPositionY() - target->GetPositionY(),
            guard->GetPositionX() - target->GetPositionX());
        Spot const beside{ target->GetPositionX() + std::cos(a) * Tune::kStepBesideYd,
            target->GetPositionY() + std::sin(a) * Tune::kStepBesideYd };
        Position to = InRoom(beside, target->GetPositionZ()) ? At(beside, target->GetPositionZ())
            : target->GetPosition();
        to.SetOrientation(Position::NormalizeOrientation(a + float(M_PI)));
        StopHere(guard);
        guard->NearTeleportTo(to);
        guard->CastSpell(guard, SPELL_SHADOW_STEP, true);
        GuardRun& g = _f.guards[i];
        g.away = Away::Step;
        bool const casts = StartCast(i, SPELL_VOLLEY, guard, Tune::kVolleyCastMs);
        Fired("step", Acore::StringFormat("by={} to={} casts={}", NameOf(i), target->GetName(), casts ? 1 : 0));
        return true;
    }

    // ---- N7 ----

    bool Renew(std::size_t i, Creature* guard)
    {
        std::size_t most = kGuards;
        for (std::size_t j = 0; j < kGuards; ++j)
            if (Creature const* g = Living(j); g && !_f.guards[j].burnedUntilMs && !g->IsFullHealth()
                && (most == kGuards || g->GetHealthPct() < Living(most)->GetHealthPct()))
                most = j;
        Creature* target = Living(most);
        if (!target)
            return false;

        int32 const amount = int32(double(target->GetMaxHealth()) * Tune::kRenewTickPct / 100.);
        guard->CastCustomSpell(target, SPELL_RENEW, &amount, nullptr, nullptr, true);
        Fired("renew", Acore::StringFormat("by={} on={}", NameOf(i), NameOf(most)));
        return true;
    }

    // ---- the baselines ----

    bool Fireball(std::size_t i, Creature* guard, Player* forced)
    {
        Player* target = forced;
        if (!target)
        {
            std::vector<Player*> pool = Raid();
            std::erase_if(pool, [guard](Player const* p) { return guard->GetVictim() == p; });
            target = AnyOf(pool);
        }
        return target && StartCast(i, SPELL_FIREBALL, target, Tune::kBoltCastMs);
    }

    bool Bolt(std::size_t i, Creature* guard, uint32 spell)
    {
        return guard->GetVictim() && StartCast(i, spell, guard->GetVictim(), Tune::kBoltCastMs);
    }

    // ---- H10 to H13 ----

    bool Ignite(std::size_t i, Creature* guard)
    {
        std::vector<Player*> const raid = MoltenCoreKit::LivingPlayers(me, kRaidYd);
        for (Player* p : raid)
            Hit(guard, p, SPELL_IGNITE, Pct(i, Tune::kIgnitePct));
        Fired("ignite", Acore::StringFormat("by={} hit={} pct={:.1f}", NameOf(i), raid.size(),
            Pct(i, Tune::kIgnitePct)));
        return true;
    }

    bool ShadowCrash(std::size_t i, Creature* guard, Player* forced)
    {
        Player* target = forced ? forced : AnyOf(Raid());
        if (!target)
            return false;

        float const pct = Pct(i, Tune::kCrashPct);
        // The orb is in the air: it lands though its caster falls.
        Mechanic::Circle(me, BossMechanics::Anchor(target->GetPosition()), Tune::kCrashYd, Ms(Tune::kCrashMs))
            .Damage(pct).TankDamage(pct).Spell(SPELL_SHADOW_CRASH_HIT).Color(BossMechanics::Color::Purple)
            .Tag(TAG_SHADOW_CRASH);
        _f.crashes.push_back({ target->GetPosition(), FightMs() + Tune::kCrashMs });
        guard->CastSpell(guard, SPELL_SHADOW_CRASH, true);
        Fired("crash", Acore::StringFormat("by={} at={} pct={:.0f}", NameOf(i), target->GetName(), pct));
        return true;
    }

    void LandCrashes(uint32 now)
    {
        for (CrashRun const& run : _f.crashes)
            if (now >= run.landAtMs)
                Look(run.spot, SPELL_SHADOW_CRASH_LANDS, kCrashLookMs);
        std::erase_if(_f.crashes, [now](CrashRun const& run) { return now >= run.landAtMs; });
    }

    bool Whirlwind(std::size_t i, Creature* guard)
    {
        GuardRun& g = _f.guards[i];
        float const pct = Pct(i, Tune::kWhirlPct);
        uint32 const now = FightMs();
        g.away = Away::Spin;
        g.lookAtMs = now + Tune::kWhirlWarnMs;
        g.awayUntilMs = now + Tune::kWhirlWarnMs + Tune::kWhirlMs;
        StopHere(guard);
        g.marks.clear();
        g.marks.push_back(Mechanic::Circle(me, BossMechanics::Anchor(guard), Tune::kWhirlYd, Ms(Tune::kWhirlWarnMs))
            .Damage(pct).TankDamage(pct).Spell(SPELL_WHIRLWIND_HIT).Persistent(Ms(Tune::kWhirlMs),
            Ms(Tune::kWhirlTickMs)).Color(BossMechanics::Color::Red).Tag(TAG_WHIRLWIND).Handle());
        Fired("whirl", Acore::StringFormat("by={} pct={:.0f}", NameOf(i), pct));
        return true;
    }

    bool HolyNova(std::size_t i, Creature* guard)
    {
        GuardRun& g = _f.guards[i];
        float const pct = Pct(i, Tune::kNovaPct);
        g.away = Away::Pulse;
        g.lookAtMs = g.awayUntilMs = FightMs() + Tune::kNovaWarnMs;
        StopHere(guard);
        g.marks.clear();
        g.marks.push_back(Mechanic::Circle(me, BossMechanics::Anchor(guard), Tune::kNovaYd, Ms(Tune::kNovaWarnMs))
            .Damage(pct).TankDamage(pct).Spell(SPELL_HOLY_NOVA_HIT).Color(BossMechanics::Color::White)
            .Tag(TAG_HOLY_NOVA).Handle());
        Fired("nova", Acore::StringFormat("by={} pct={:.0f}", NameOf(i), pct));
        return true;
    }

    void NovaBursts(std::size_t i, Creature* guard)
    {
        guard->CastSpell(guard, SPELL_HOLY_NOVA, true);
        uint32 healed = 0;
        for (std::size_t j = 0; j < kGuards; ++j)
        {
            Creature* other = Living(j);
            if (!other || other->GetExactDist2d(guard) > Tune::kNovaYd || other->IsFullHealth())
                continue;

            ++healed;
            int32 const amount = int32(double(other->GetMaxHealth()) * Tune::kNovaHealPct / 100.);
            guard->CastCustomSpell(other, SPELL_HOLY_NOVA_HEAL, &amount, nullptr, nullptr, true);
        }
        if (healed)
            Fired("nova-heals", Acore::StringFormat("by={} n={}", NameOf(i), healed));
    }

    // ================================================================================================================
    // The bots
    // ================================================================================================================

    // Each wing's Elite on its own side, clear of its Healer's Nova and of the other wing.
    void RenewParks()
    {
        BossMechanics::Eligibility tanks;
        tanks.roles = BossMechanics::Role::Tank;
        for (uint8 w = 0; w < WING_COUNT; ++w)
        {
            Drop(_f.parks[w]);
            Creature const* elite = Living(IndexOf(Wing(w), KIND_ELITE));
            if (!elite)
                continue;

            _f.parks[w] = Mechanic::Circle(me, BossMechanics::Anchor(At(kParks[w])), Tune::kParkYd,
                Ms(Tune::kParkRenewMs)).Park(elite).ParkClear().NoTelegraph().Eligible(tanks)
                .Within(FloorBounds(kSlot)).Tag(w == WING_NORTH ? TAG_PARK_NORTH : TAG_PARK_SOUTH).Handle();
        }
    }

    // The wing choice is a filter on the kill order (ruling 85): weapons leave white, spells leave purple, everyone a
    // Ward; kicks are always allowed. A guard burned by a coal comes first for all.
    void Describe()
    {
        using BossMechanics::Condition;
        using BossMechanics::IgnoreEntry;
        using BossMechanics::TargetEntry;
        using BossMechanics::Who;
        BossMechanics::Descriptor d;
        for (KindRow const& kind : kKinds)
        {
            d.targets.emplace_back(kind.entry, int8(kind.killRank + 10), Who::Dps,
                Condition::HasAura(SPELL_BURNED_GUARD));
            d.targets.emplace_back(kind.entry, kind.killRank, Who::Weapon, Condition::LacksAura(SPELL_SHIELD_WHITE));
            d.targets.emplace_back(kind.entry, kind.killRank, Who::Spell, Condition::LacksAura(SPELL_SHIELD_PURPLE));
            d.ignores.push_back(IgnoreEntry(kind.entry, Condition::HasAura(SPELL_SHIELD_WHITE)).For(Who::Weapon)
                .KicksOk());
            d.ignores.push_back(IgnoreEntry(kind.entry, Condition::HasAura(SPELL_SHIELD_PURPLE)).For(Who::Spell)
                .KicksOk());
            d.ignores.push_back(IgnoreEntry(kind.entry, Condition::HasAura(SPELL_WARD)).For(Who::Dps).KicksOk());
        }
        // One tank a wing; the Champion is the main tank's.
        for (std::size_t i = 0; i < kGuards; ++i)
            if (Creature const* guard = Living(i))
                d.targets.push_back(TargetEntry::ForUnit(guard->GetGUID().GetRawValue(),
                    KindAt(i) == KIND_ELITE ? int8(4) : int8(2),
                    _f.champion || WingAt(i) == WING_NORTH ? Who::MainTank : Who::AssistTank));
        // Named by the spell: on heroic any guard may cast it.
        d.interrupts.emplace_back(uint32(0), uint32(SPELL_VOLLEY), uint8(3), Ms(kAbilities[AB_STEP].everyMs));
        d.interrupts.emplace_back(uint32(0), uint32(SPELL_WARD_CAST), uint8(2));
        d.interrupts.emplace_back(uint32(0), uint32(SPELL_HOLY_FIRE), uint8(1), Ms(kAbilities[AB_HOLY_FIRE].everyMs));
        d.dispels.emplace_back(uint32(SPELL_HOLY_FIRE_BURN), uint8(2));
        d.purges.emplace_back(uint32(0), uint32(SPELL_RENEW), uint8(1));
        Mechanic::Describe(me, std::move(d));
    }

    // ================================================================================================================
    // The defeat and the summoning of Ragnaros (stock)
    // ================================================================================================================

    void Yield()
    {
        me->RemoveUnitFlag(UNIT_FLAG_NON_ATTACKABLE);
        me->SetImmuneToAll(true);
        me->SetFaction(kFactionFriendly);
        // Brought back beside the pool (a new map, the slot saved): he waits for the raid's word.
        if (!_summoning && me->GetExactDist2d(kMajordomoAtRagnaros.x, kMajordomoAtRagnaros.y) < 50.f)
            me->SetNpcFlag(UNIT_NPC_FLAG_GOSSIP);
    }

    Creature* Ragnaros() const
    {
        return instance ? instance->GetCreature(SLOT_RAGNAROS) : nullptr;
    }

    GameObject* Lava(uint32 data) const
    {
        return ObjectAccessor::GetGameObject(*me, instance->GetGuidData(data));
    }

    void UpdateScene(uint32 diff)
    {
        _scene.Update(diff);
        while (uint32 const step = _scene.ExecuteEvent())
        {
            Creature* ragnaros = Ragnaros();
            switch (step)
            {
                case SCENE_DEFEAT_2:
                    Talk(SAY_DEFEAT_2);
                    _scene.ScheduleEvent(SCENE_DEFEAT_3, Ms(SceneTime::kDefeat3));
                    break;
                case SCENE_DEFEAT_3:
                    Talk(SAY_DEFEAT_3);
                    _scene.ScheduleEvent(SCENE_TELEPORT, Ms(SceneTime::kTeleport));
                    break;
                case SCENE_TELEPORT:
                    DoCastSelf(SPELL_TELEPORT_SELF);
                    break;
                case SCENE_WALK:
                    for (uint32 const lava : { DATA_LAVA_SPLASH, DATA_LAVA_STEAM })
                        if (GameObject* go = Lava(lava))
                        {
                            go->SetRespawnTime(900);
                            go->Refresh();
                        }
                    Talk(SAY_RAG_SUM_2);
                    me->SetWalk(true);
                    me->GetMotionMaster()->MovePoint(kSummonWalkPoint, PositionOf(kSummonWalk),
                        FORCED_MOVEMENT_NONE, 0.f, true, false);
                    break;
                case SCENE_BEHOLD:
                    if (GameObject* steam = Lava(DATA_LAVA_STEAM))
                        me->SetFacingToObject(steam);
                    Talk(SAY_SUMMON_MAJ);
                    _scene.ScheduleEvent(SCENE_RAGNAROS_1, Ms(SceneTime::kRagnaros1));
                    _scene.ScheduleEvent(SCENE_EMERGE, Ms(SceneTime::kEmerge));
                    break;
                case SCENE_EMERGE:
                    if (ragnaros)
                    {
                        ragnaros->RemoveAurasDueToSpell(SPELL_RAGNAROS_FADE);
                        ragnaros->CastSpell(ragnaros, SPELL_RAGNA_EMERGE);
                    }
                    break;
                case SCENE_RAGNAROS_1:
                    if (ragnaros)
                        ragnaros->AI()->Talk(SAY_ARRIVAL1_RAG);
                    _scene.ScheduleEvent(SCENE_INFIDELS, Ms(SceneTime::kInfidels));
                    break;
                case SCENE_INFIDELS:
                    Talk(SAY_ARRIVAL2_MAJ);
                    _scene.ScheduleEvent(SCENE_RAGNAROS_3, Ms(SceneTime::kRagnaros3));
                    break;
                case SCENE_RAGNAROS_3:
                    if (ragnaros)
                        ragnaros->AI()->Talk(SAY_ARRIVAL3_RAG);
                    _scene.ScheduleEvent(SCENE_FIRE, Ms(SceneTime::kFire));
                    break;
                case SCENE_FIRE:
                    if (ragnaros)
                    {
                        ragnaros->CastSpell(me, SPELL_ELEMENTAL_FIRE, true);
                        ragnaros->AI()->DoAction(ACTION_FINISH_RAGNAROS_INTRO);
                    }
                    break;
                default:
                    break;
            }
        }
    }

public:
    // ================================================================================================================
    // `.dbtest mc majordomo ...`
    // ================================================================================================================

    std::string TestState() const
    {
        uint32 const now = FightMs();
        auto left = [now](uint32 due) { return due > now ? (due - now) / 1000 : 0; };
        std::string guards;
        for (std::size_t i = 0; i < kGuards; ++i)
            if (Creature const* guard = Body(i); guard && guard->IsAlive())
                guards += Acore::StringFormat(" {}={:.0f}%/{}{}{}{}", NameOf(i), guard->GetHealthPct(),
                    _f.guards[i].wears & WEARS_WHITE ? "w" : "", _f.guards[i].wears & WEARS_PURPLE ? "p" : "",
                    _f.guards[i].wears & WEARS_WARD ? "W" : "", _f.guards[i].burnedUntilMs ? "b" : "");
        return Acore::StringFormat("{}{} trade_in={}s throw_in={}s carriers={} cache={} {}", StateLine(), guards,
            left(_f.tradeAtMs), left(_f.throwAtMs), _f.carriers.size(),
            instance ? instance->GetData(DATA_CACHE_LOOT) : 0, Counters());
    }

    // One mechanic now, on `who` when it takes a player. False: out of a fight, nobody to cast it, or no target.
    bool TestFire(std::string const& what, Player* who)
    {
        if (!InFight())
            return false;

        uint32 const now = FightMs();
        if (what == "trade")
            return Trade(now), true;
        if (what == "coals")
            return ThrowInto(who);
        if (what == "ward")
        {
            std::size_t most = kGuards;
            for (std::size_t i = 0; i < kGuards; ++i)
                if (Creature const* guard = Living(i))
                    if (most == kGuards || guard->GetHealthPct() < Living(most)->GetHealthPct())
                        most = i;
            return most != kGuards && CallWard(most, now);
        }
        for (uint8 a = 0; a < AB_COUNT; ++a)
        {
            if (what != kAbilities[a].key)
                continue;

            std::optional<std::size_t> const caster = TakeTurn(CasterPool(kAbilities[a].kind, kAbilities[a].duty,
                Heroic(), AliveNow()), _f.turn[a], [this](std::size_t i) { return Free(i); });
            return caster && Fire(Ability(a), *caster, who);
        }
        return false;
    }

    // Kills the first living guard of that kind.
    bool TestDown(std::string const& kind, Player* by)
    {
        for (std::size_t i = 0; InFight() && i < kGuards; ++i)
            if (Creature* guard = Living(i); guard && kind == kKinds[KindAt(i)].key)
            {
                Unit::Kill(by, guard);
                return true;
            }
        return false;
    }

private:
    Arena _room;
    DungeonKit::ArenaGuard _arena;
    DungeonKit::LaneCharge _lane;                   // one charge at a time
    MoltenCoreKit::Standards _coal;                 // the coals' flight only
    std::array<ObjectGuid, kGuards> _bodies;        // the household, in and out of a fight
    std::vector<ObjectGuid> _corpses;               // this fight's dead
    Fight _f;
    EventMap _scene;                                // the defeat and the summoning
    uint32 _idleMs = 0;
    bool _summoning = false;
    bool _burnt = false;
};

namespace
{
    boss_majordomo_rework* MajordomoAI(Creature* c)
    {
        if (!c || c->GetEntry() != NPC_MAJORDOMO_EXECUTUS || !c->IsAIEnabled)
            return nullptr;

        return dynamic_cast<boss_majordomo_rework*>(c->AI());
    }

    boss_majordomo_rework* MasterOf(Creature* guard)
    {
        TempSummon const* summon = guard->ToTempSummon();
        return summon ? MajordomoAI(ObjectAccessor::GetCreature(*guard, summon->GetSummonerGUID())) : nullptr;
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// The guards
// ---------------------------------------------------------------------------------------------------------------------

struct npc_mcore_majordomo_guard : public ScriptedAI
{
    explicit npc_mcore_majordomo_guard(Creature* creature) : ScriptedAI(creature), _kind(KindOf(creature->GetEntry()))
    {
    }

    void JustEngagedWith(Unit* who) override
    {
        if (boss_majordomo_rework* boss = MasterOf(me))
            boss->HouseholdPulled(who);
    }

    // Only the Elite walks; the others stand where they are and cast.
    void AttackStart(Unit* who) override
    {
        boss_majordomo_rework const* boss = MasterOf(me);
        if (!who || (boss && !boss->Fights(me)))
            return;

        if (_kind == KIND_ELITE)
            ScriptedAI::AttackStart(who);
        else
            me->Attack(who, false);
    }

    // He ends the fight for them.
    void EnterEvadeMode(EvadeReason why) override
    {
        if (boss_majordomo_rework const* boss = MasterOf(me); !boss || !boss->InFight())
            ScriptedAI::EnterEvadeMode(why);
    }

    void DamageTaken(Unit* attacker, uint32& damage, DamageEffectType type, SpellSchoolMask mask) override
    {
        if (type == SELF_DAMAGE || type == NODAMAGE)
            return;
        if (boss_majordomo_rework* boss = MasterOf(me))
            boss->GuardDamaged(me, attacker, damage, mask);
    }

    void JustDied(Unit* killer) override
    {
        if (boss_majordomo_rework* boss = MasterOf(me))
            boss->GuardDied(me, killer);
    }

    void KilledUnit(Unit* victim) override
    {
        if (boss_majordomo_rework* boss = MasterOf(me))
            boss->SlewOne(victim);
    }

    void OnSpellCast(SpellInfo const* spell) override
    {
        if (boss_majordomo_rework* boss = MasterOf(me))
            boss->GuardCastEnded(me, spell->Id, true);
    }

    void OnSpellFailed(SpellInfo const* spell) override
    {
        if (boss_majordomo_rework* boss = MasterOf(me))
            boss->GuardCastEnded(me, spell->Id, false);
    }

    void MovementInform(uint32 type, uint32 id) override
    {
        if (boss_majordomo_rework* boss = MasterOf(me))
            boss->GuardMoved(me, type, id);
    }

    void UpdateAI(uint32 diff) override
    {
        NoAssist(me);
        boss_majordomo_rework* boss = MasterOf(me);
        if (!boss || !boss->Fights(me) || !UpdateVictim())
            return;

        // The link did not take (he was still walking home): asked again.
        _linkMs += diff;
        if (!boss->InFight() && _linkMs >= kIdlePollMs)
        {
            _linkMs = 0;
            boss->HouseholdPulled(me->GetVictim());
        }
        if (_kind == KIND_ELITE)
            DoMeleeAttackIfReady();
    }

private:
    Kind _kind;
    uint32 _linkMs = 0;
};

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest mc majordomo ...`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    boss_majordomo_rework* FindAI(ChatHandler* handler)
    {
        Creature* boss = McTest::FindBoss(handler, NPC_MAJORDOMO_EXECUTUS);
        if (!boss)
            return nullptr;

        boss_majordomo_rework* ai = MajordomoAI(boss);
        if (!ai)
            handler->SendErrorMessage("{}", "Majordomo is not running boss_majordomo_rework (check the ScriptName).");
        return ai;
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_majordomo_rework const* ai = FindAI(handler);
        if (!ai)
            return false;

        handler->PSendSysMessage("Majordomo: {}", ai->TestState());
        return true;
    }

    // `fire <trade|coals|ward|strike|charge|step|whirl|nova|crash|ignite|renew|fireball|shadowbolt|holyfire>`: now, on
    // the selected player when it takes one.
    bool HandleFire(ChatHandler* handler, std::string what)
    {
        boss_majordomo_rework* ai = FindAI(handler);
        if (!ai)
            return false;

        if (!ai->TestFire(what, handler->getSelectedPlayer()))
        {
            handler->SendErrorMessage("Majordomo: {} refused (trade, coals, ward, strike, charge, step, renew, "
                "fireball, shadowbolt, holyfire; heroic whirl, nova, crash, ignite; in the fight, a free guard for "
                "it).", what);
            return false;
        }
        handler->PSendSysMessage("Majordomo: {} fired.", what);
        return true;
    }

    // `down <elite|caster|weaver|healer>`: the next of that kind dies.
    bool HandleDown(ChatHandler* handler, std::string kind)
    {
        boss_majordomo_rework* ai = FindAI(handler);
        if (!ai)
            return false;

        if (!ai->TestDown(kind, handler->GetPlayer()))
        {
            handler->SendErrorMessage("Majordomo: no living {} (elite, caster, weaver, healer; in the fight).", kind);
            return false;
        }
        handler->PSendSysMessage("Majordomo: a {} is down.", kind);
        return true;
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "", McTest::BossRun<kSlot>, SEC_GAMEMASTER, Console::No },
            { "info", McTest::BossInfo<kSlot>, SEC_GAMEMASTER, Console::No },
            { "state", HandleState, SEC_GAMEMASTER, Console::No },
            { "fire", HandleFire, SEC_GAMEMASTER, Console::No },
            { "down", HandleDown, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_majordomo_rework()
{
    RegisterDungeonReworkCreatureAI(boss_majordomo_rework, kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_mcore_majordomo_guard, kInstanceScriptName);
    McTest::RegisterBoss(kBossKeys[kSlot], TestCommands());
}
