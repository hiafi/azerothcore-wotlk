/*
 * mod-dungeon-bosses, Uldaman D2: the Lost Dwarves (Baelog 6906, Eric "The Swift" 6907, Olaf 6908), section 1, normal
 * and heroic. Build spec: docs/dungeons/uldaman-rework.md "## The Lost Dwarves" (LD1-LD8, Build spec 713), rulings 12,
 * 13, 14 and 36; handoff section 3.5 row D2, rules 1-47 and the kick and dispel table, sections 3.6, 3.8 (the dish),
 * 3.9 row 3, 3.11 (KT-U's SwapRotation, HandOverThreat and TurningLights::TurnTo), section 7 #5 A, #9 A, #10 A, #11 A,
 * #12 A, #24 A, #25 A, #26 (b) A, section 10. Replaces SmartAI 6906-6908 (dropped by rev_skeleton_uldaman.sql; Shoot
 * 15620 retired). Bound by apps/dbc-tools source/npcs/uldaman/lost_dwarves.py; numbers in LostDwarvesLogic.h, health
 * in UldamanRework.h Health; the texts and Baelog's start gossip in rev_lost_dwarves_uldaman.sql.
 *
 *   Start      Section 7 #12 A: the three stand friendly to both factions (faction 35) with Baelog's quests. A player
 *              picks "We came for that Medallion." in Baelog's gossip 5300023: all three turn hostile and engage the
 *              room, on one shared health pool. A wipe (any dwarf evading) sends all three home friendly with the
 *              gossip back; dead dwarves stay dead (slot 1 DONE: no gossip).
 *   LD1        Switch Viking: one pool (DungeonKit::SharedHealthPool, held by Baelog's AI; 105,000 normal, the bodies
 *              synced; it kills all three in one tick, Baelog last: encounter 548 credits his kill, s7 #5 A). One dwarf
 *              is active (the marker aura, the bots' tank and DPS target), the other two out back; every 20 s (heroic
 *              15 s) the active one calls the next ("Your turn, X!" 2 s ahead) and they swap in the order Olaf, Baelog,
 *              Eric: the newcomer takes the outgoing dwarf's threat (KT-U SwapRotation + HandOverThreat). The active
 *              dwarf fights the tank only (s7 #24 A) with his stock kit: Baelog's Strike, Eric's melee with Rushing
 *              Charge, Olaf's Shield Slam (heroic copies at 10% of the tank row).
 *   LD2        Arrow Volley (Baelog out back, at the room end farther from the fight): two 5 yd circles under two
 *              players, tank included, 2 s, 35% / 45%, Weakened; every 6 s from 3 s into his turn at the side.
 *   LD3        Headbutt Laps (Eric out back): a 3 yd line from Eric through a player to the wall (at least 10 yd, else
 *              along the room: s7 #26 (b)), 1.5 s, then he runs it and the hit rides his body; 30% / 45%, Weakened;
 *              every 5 s from 2 s, each lap from where the last ended.
 *   LD4        Olaf's Guard (Olaf out back, 5 yd beside the active dwarf): a 120 degree 10 yd cone (KT-U
 *              TurningLights) turned every 8 s in a 2 s step toward the most players (BestCover); a Shield Bash every
 *              2 s inside (15% / 25%); players inside deal 75% less damage to the three (the script, at the hit).
 *   LD5        Heroic plays: every 25 s from 12 s, the pair out back calls a 2 s Arcane play (the interrupt list).
 *              Kicked: the caller is Dazed 4 s (+25% damage taken). Missed: LD6, LD7 or LD8 by who is out back. A
 *              play in progress holds the swap (up to 8 s).
 *   LD6        Shield Bounce (Olaf and Eric out back): three 8 yd bursts round Olaf, each shown 1.5 s before, 2 s
 *              apart, 45%, Weakened; Eric bounces between the wall and Olaf's shield.
 *   LD7        Over the Top (Olaf and Baelog out back; s7 #11 A): a Stack on a 6 yd disc 5 yd behind Olaf (away from
 *              Baelog) and a 60% hit outside it, 3 s; Olaf's shield turns to face Baelog.
 *   LD8        Pin and Charge (Baelog and Eric out back): Baelog roots a player 1.5 s, Eric charges the 3 yd line to
 *              him: 45% and Weakened to anyone else in it, 30% to the pinned player.
 *
 * Baelog conducts: the pool, the rotation, the specialties, the plays, the registry encounter (bossStateId 1) and the
 * descriptor live on his AI; every shape is registered with him as the owner (all three die in one tick). Every timer
 * runs on the AI's own clock; every firing logs one INFO line "uldaman-build dwarves <mechanic> ..."; `.dbtest
 * uldaman dwarves <mechanic>` fires one (start, swap, volley, laps, turn, play) and `state` prints the clocks.
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitLights.h"
#include "DungeonKitPool.h"
#include "DungeonKitSwap.h"
#include "InstanceScript.h"
#include "LostDwarvesLogic.h"
#include "Map.h"
#include "MechanicDescriptor.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "ScriptedCreature.h"
#include "ScriptedGossip.h"
#include "SpellInfo.h"
#include "StringFormat.h"
#include "UldamanKit.h"
#include "UldamanRework.h"
#include "UldamanTestCommand.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <string>
#include <vector>

using namespace Acore::ChatCommands;
using namespace UldamanRework;
using namespace UldamanDwarves;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;

namespace
{
    char const* const kKey = "dwarves";

    // The Guard cone's stalker (TurningLights summons one per light; its display is not the look: the registry cone
    // is): its own invisible helper, Olaf's Guard Stalker 301205 (lost_dwarves.py: KIT_HELPER on the stalker skin
    // 11686, no script; from the shared spares 301205-301209, F-1 queue), so no other boss's helper is reused.
    uint32 constexpr kGuardStalkerEntry = 301205;
    uint32 constexpr kPointGuard = 2;               // MovePoint id of Olaf's walk beside the active dwarf
    std::size_t constexpr kLiveHandleCap = 48;      // the oldest handles (long resolved) are dropped past this
    // The floor height near each room end (NAVMESH dwarves.out: mean z -44.8 at y 110-115, -48.1 at y 140-145).
    std::array<float, 2> constexpr kEndRefZ{ { -44.8f, -48.1f } };

    Milliseconds Ms(uint32 ms)
    {
        return Milliseconds(ms);
    }

    void LogLd(char const* mechanic, std::string const& detail = {})
    {
        DungeonKit::LogMechanic(kLogDungeon, kKey, mechanic, detail);
    }

    bool CountsAsPlayer(Player const* player)
    {
        return player && player->IsInWorld() && player->IsAlive() && !player->IsGameMaster();
    }

    Vec2 XY(WorldObject const* o)
    {
        return { o->GetPositionX(), o->GetPositionY() };
    }

    std::string NameOrNone(WorldObject const* o)
    {
        return o ? o->GetName() : std::string("none");
    }

    std::string Until(uint32 at, uint32 now)
    {
        return at > now ? std::to_string(at - now) : std::string("0");
    }

    // The floor under (x, y): the map's height within 4 yd of `refZ`, else nullopt.
    std::optional<float> FloorZ(WorldObject const* probe, float x, float y, float refZ)
    {
        float const h = probe->GetMapHeight(x, y, refZ + 2.f);
        if (h <= INVALID_HEIGHT || std::fabs(h - refZ) > 4.f)
            return std::nullopt;
        return h;
    }

    // The pool (KT-D2's SharedHealthPool): sized by the members' own max health (every body carries the whole pool:
    // 105,005 normal by lost_dwarves.py, 400,000 heroic by WP-H's override), a cleave counted once per cast, the
    // threat of a merged hit kept, logged as "uldaman-build dwarves pool-*".
    DungeonKit::SharedHealthPoolSpec PoolSpec()
    {
        DungeonKit::SharedHealthPoolSpec spec;
        spec.maxHealth = 0;
        spec.castWindowMs = DungeonKit::kPoolCastWindowMs;
        spec.keepThreat = true;
        spec.dungeon = kLogDungeon;
        spec.boss = kKey;
        return spec;
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// One AI on all three dwarves (each its own subclass below, for the script names and the NoAssist check). Every dwarf
// runs its tank kit when active; Baelog also conducts (IsConductor).
// ---------------------------------------------------------------------------------------------------------------------
class LostDwarfAI : public BossAI
{
public:
    LostDwarfAI(Creature* creature, Dwarf dwarf)
        : BossAI(creature, BOSS_LOST_DWARVES), _dwarf(dwarf), _arena(DwarvesArena(), LeashOptions(kKey)),
        _room(DwarvesArena()), _bounds(DwarvesFloorBounds()), _pool(PoolSpec())
    {
    }

    static LostDwarfAI* AIOf(Creature* c)
    {
        return c && c->IsAIEnabled ? dynamic_cast<LostDwarfAI*>(c->AI()) : nullptr;
    }

    Dwarf Kind() const { return _dwarf; }
    bool IsConductor() const { return _dwarf == Dwarf::Baelog; }
    bool Fighting() const { return _fighting; }

    // ----------------------------------------------------------------------------------------------------------------
    // Engine hooks (every dwarf)
    // ----------------------------------------------------------------------------------------------------------------

    // Spawn, and the end of every evade: friendly to both factions at its spot (s7 #12 A), Baelog's start gossip back
    // unless the encounter is done. The slot is reset only while it is not DONE (a dwarf respawned by a GM after the
    // kill never reopens it).
    void Reset() override
    {
        CleanupBody("reset");
        if (IsConductor())
            EndFight(false, "reset");
        if (!me->IsAlive())
            return;
        bool const done = SlotState(instance, BOSS_LOST_DWARVES) == DONE;
        if (!done)
            _Reset();
        me->SetFaction(kFactionIdle);
        me->SetImmuneToPC(true);
        me->SetReactState(REACT_AGGRESSIVE);
        if (IsConductor())
        {
            if (done)
                me->RemoveNpcFlag(UNIT_NPC_FLAG_GOSSIP);
            else
                me->SetNpcFlag(UNIT_NPC_FLAG_GOSSIP);
        }
    }

    // The active dwarf alone picks a victim (s7 #24 A: the tank); the two out back stay passive.
    void AttackStart(Unit* who) override
    {
        if (!_fighting || !IsActiveNow())
            return;
        BossAI::AttackStart(who);
    }

    // Only the start engages them; anything else (a GM's combat) sends the unit home.
    void JustEngagedWith(Unit* who) override
    {
        if (!_fighting)
        {
            LogLd("engage-refused", Acore::StringFormat("dwarf={} who={}", NameOf(_dwarf), NameOrNone(who)));
            BossAI::EnterEvadeMode(EVADE_REASON_OTHER);
            return;
        }
        BossAI::JustEngagedWith(who);       // slot 1 IN_PROGRESS, the zone in combat
        _arena.Engage(me);
    }

    // RB-26, rule 42: any dwarf evading (its leash, nobody left, the wipe) ends the attempt for all three.
    void EnterEvadeMode(EvadeReason why) override
    {
        if (_fighting && !_inWipe)
        {
            LogLd("evade", Acore::StringFormat("dwarf={} reason={}", NameOf(_dwarf), uint32(why)));
            if (LostDwarfAI* conductor = Conductor())
            {
                conductor->WipeAll(why);
                return;
            }
            WipeOne(why);
            return;
        }
        BossAI::EnterEvadeMode(why);
    }

    void JustDied(Unit* killer) override
    {
        bool const fought = _fighting;
        _fighting = false;
        CleanupBody("death");
        if (IsConductor())
        {
            if (fought)
                Talk(SAY_BAELOG_DEATH);
            KillTheOthers(killer);      // the pool kills Baelog last; a GM kill of Baelog takes the other two along
            EndFight(true, "death");
            BossAI::JustDied(killer);   // slot 1 DONE (Baelog's kill credits 548), saved
        }
        else
            summons.DespawnAll();       // only Baelog writes the slot (a GM kill of Eric or Olaf leaves it open)
        LogLd("death", Acore::StringFormat("dwarf={} killer={}", NameOf(_dwarf), NameOrNone(killer)));
    }

    // The shared pool: every hit on a dwarf comes off the pool (a cleave once per cast), every heal goes in. A player
    // inside Olaf's Guard deals 75% less (LD4).
    void DamageTaken(Unit* attacker, uint32& damage, DamageEffectType type, SpellSchoolMask /*mask*/) override
    {
        if (!_fighting)
            return;
        LostDwarfAI* conductor = Conductor();
        if (!conductor)
            return;
        damage = conductor->GuardCutFor(attacker, damage);
        conductor->_pool.DamageTaken(me, attacker, damage, type);
    }

    void HealReceived(Unit* healer, uint32& heal) override
    {
        if (!_fighting)
            return;
        if (LostDwarfAI* conductor = Conductor())
            conductor->_pool.HealReceived(me, healer, heal);
    }

    // The kit units (the Guard's stalker) are tracked for the cleanup and kept passive: no zone in combat.
    void JustSummoned(Creature* summon) override
    {
        summons.Summon(summon);
        summon->SetReactState(REACT_PASSIVE);
    }

    // LD5: a call that went off is the play; a call that failed (a kick) is the Dazed caller.
    void OnSpellCast(SpellInfo const* spell) override
    {
        BossAI::OnSpellCast(spell);
        if (!spell || !_fighting || !IsCallSpell(spell->Id))
            return;
        if (LostDwarfAI* conductor = Conductor())
            conductor->PlayCalled(_dwarf);
    }

    void OnSpellFailed(SpellInfo const* spell) override
    {
        BossAI::OnSpellFailed(spell);
        if (!spell || !_fighting || !IsCallSpell(spell->Id) || !me->IsAlive())
            return;     // a death interrupts the call before JustDied: no Dazed on the corpse
        if (LostDwarfAI* conductor = Conductor())
            conductor->PlayKicked(_dwarf);
    }

    // Section 7 #12 A: Baelog's "We came for that Medallion." starts the fight.
    void sGossipSelect(Player* player, uint32 menuId, uint32 gossipListId) override
    {
        if (!IsConductor() || !player || menuId != kGossipMenuStart || gossipListId != kGossipOptionStart)
            return;
        CloseGossipMenuFor(player);
        StartFight(player, "gossip");
    }

    void DoAction(int32 action) override
    {
        if (!IsConductor() || !_fighting)
            return;
        switch (action)
        {
            case ACTION_TEST_SWAP:
                _swap.SwapNow(me);
                break;
            case ACTION_TEST_VOLLEY:
                RunVolley(true);
                break;
            case ACTION_TEST_LAPS:
                RunLaps(true);
                break;
            case ACTION_TEST_TURN:
                TurnGuard("test");
                break;
            case ACTION_TEST_PLAY:
                if (_play.phase == PlayPhase::Idle)
                    StartCall(true);
                break;
            default:
                break;
        }
    }

    uint32 GetData(uint32 id) const override
    {
        switch (id)
        {
            case DATA_TEST_FIGHTING:
                return _fighting ? 1 : 0;
            case DATA_TEST_SWAPS:
                return _swap.Swaps();
            case DATA_TEST_PLAYS:
                return _plays;
            case DATA_TEST_KICKED:
                return _kicked;
            default:
                return 0;
        }
    }

    // `.dbtest uldaman dwarves start`: the gossip's start for a GM (out of GM mode, near the dish).
    bool TestStart(Player* player)
    {
        return IsConductor() && StartFight(player, "test");
    }

    // `.dbtest uldaman dwarves state`.
    std::string DescribeState() const
    {
        Creature* active = _swap.Active() ? me->GetMap()->GetCreature(_swap.ActiveMember()) : nullptr;
        return Acore::StringFormat("fighting={} heroic={} t={} | active={} swaps={} next swap in {} | pool={}/{} | "
            "volley in {} lap in {} (pending={} running={}) | guard={} turn in {} | play={} phase={} next in {} | "
            "volleys={} laps={} turns={} bashes={} plays={} kicked={}", _fighting ? 1 : 0, _heroic ? 1 : 0, _fightMs,
            NameOrNone(active), _swap.Swaps(), _swap.LeftMs(), _pool.Current(), _pool.Max(), Until(_volleyAt, _fightMs),
            Until(_lapAt, _fightMs), _lap.pending ? 1 : 0, _lap.running ? 1 : 0, _guard.Active() ? 1 : 0,
            Until(_guardTurnAt, _fightMs), NameOf(_play.kind), uint32(_play.phase), Until(_playAt, _fightMs), _volleys,
            _laps, _turns, _bashes, _plays, _kicked);
    }

protected:
    // UpdateAI's halves (each subclass's UpdateAI runs NoAssist, BeforeVictim, UpdateVictim, AfterVictim). False:
    // nothing more this tick (dead, the pool's death tick, idle and friendly).
    bool BeforeVictim(uint32 diff)
    {
        if (LostDwarfAI* conductor = Conductor())
            conductor->_pool.Update(me);    // the mirror; once the pool is empty, the death tick kills all three
        if (!me->IsAlive())
            return false;
        if (IsConductor() && _fighting)
            Conduct(diff);
        return _fighting && me->IsAlive();
    }

    void AfterVictim(uint32 diff)
    {
        if (!_arena.Update(me, diff))
            return;     // off the dish, or nobody on it for 10 s: evading (the wipe)
        if (!IsActiveNow())
            return;     // out back: passive, no melee (the conductor runs the specialty)
        _kitMs += diff;
        if (me->HasUnitState(UNIT_STATE_CASTING))
            return;
        RunTankKit();
        DoMeleeAttackIfReady();
    }

private:
    enum class PlayPhase : uint8
    {
        Idle = 0,
        Calling = 1,
        Running = 2,
    };

    struct PlayState
    {
        Play kind = Play::None;
        Dwarf caller = Dwarf::Olaf;
        PlayPhase phase = PlayPhase::Idle;
        uint32 startedAt = 0;       // the call's start (Calling), the call's end (Running)
        uint32 step = 0;            // Shield Bounce: shown / landed steps done
        float wallBearing = 0.f;    // Shield Bounce: where Eric bounces back to
        ObjectGuid pinned;          // Pin and Charge
        Position pinnedAt;
        bool ran = false;
        uint32 runAt = 0;
        uint32 hitAt = 0;
        uint32 endAt = 0;
    };

    struct LapRun
    {
        bool pending = false;       // shown, Eric not running yet
        bool running = false;
        uint32 runAt = 0;
        uint32 doneAt = 0;
        Position to;
        MechanicHandle line;        // its registry line (it rides Eric's body: cancelled when he comes in)
    };

    struct VolleyLook
    {
        uint32 at = 0;
        Position pos;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Units
    // ----------------------------------------------------------------------------------------------------------------

    static bool IsCallSpell(uint32 id)
    {
        return id == SPELL_CALL_SHIELD_BOUNCE || id == SPELL_CALL_OVER_THE_TOP || id == SPELL_CALL_PIN_AND_CHARGE;
    }

    Creature* DwarfUnit(Dwarf d) const
    {
        if (d == _dwarf)
            return me;
        if (!instance || !me->IsInWorld())
            return nullptr;
        uint32 key = kGuidBossBase + BOSS_LOST_DWARVES;
        if (d == Dwarf::Eric)
            key = kGuidEric;
        else if (d == Dwarf::Olaf)
            key = kGuidOlaf;
        Creature* c = me->GetMap()->GetCreature(instance->GetGuidData(key));
        return c && c->IsInWorld() ? c : nullptr;
    }

    // Baelog's AI (the pool, the rotation, the plays): never cached (RB-1).
    LostDwarfAI* Conductor()
    {
        return IsConductor() ? this : AIOf(DwarfUnit(Dwarf::Baelog));
    }

    bool IsActiveNow()
    {
        LostDwarfAI* conductor = Conductor();
        return conductor && conductor->_swap.IsActive(me->GetGUID());
    }

    Creature* ActiveUnit() const
    {
        return _swap.Active() ? me->GetMap()->GetCreature(_swap.ActiveMember()) : nullptr;
    }

    bool IsOutBack(Creature* c) const
    {
        return c && c->IsAlive() && _swap.IsOutBack(c->GetGUID());
    }

    // The fight's players: alive, not GMs, in combat with Baelog, on the dish (rule 5: a corpse runner or a player on
    // the tunnel floor below the east tip is never picked).
    std::vector<Player*> FightPlayers() const
    {
        std::vector<Player*> out;
        for (auto const& ref : me->GetMap()->GetPlayers())
        {
            Player* player = ref.GetSource();
            if (CountsAsPlayer(player) && me->IsInCombatWith(player)
                && _room.Contains(XY(player), player->GetPositionZ()))
                out.push_back(player);
        }
        return out;
    }

    std::vector<Vec2> PlayerPoints() const
    {
        std::vector<Vec2> out;
        for (Player* p : FightPlayers())
            out.push_back(XY(p));
        return out;
    }

    MechanicHandle Track(MechanicHandle handle)
    {
        if (!handle)
            return handle;
        if (_live.size() >= kLiveHandleCap)
            _live.erase(_live.begin());
        _live.push_back(handle);
        return handle;
    }

    // A floor point from `from` toward `bearing`, as far as `maxYd` reaches on this floor (a wall clips it, a drop
    // steps it back), `margin` short of where it stopped (rule 47). 0 when nothing of `minYd` or more is left.
    float ProbeRun(WorldObject const* from, float bearing, float maxYd, float minYd, float margin,
        Position* end) const
    {
        float const x0 = from->GetPositionX();
        float const y0 = from->GetPositionY();
        float const z0 = from->GetPositionZ();
        float const c = std::cos(bearing);
        float const s = std::sin(bearing);
        for (float yd = maxYd; yd >= minYd + margin; yd -= Tune::kLapsProbeStepYd)
        {
            float x = x0 + c * yd;
            float y = y0 + s * yd;
            float z = z0;
            from->GetMap()->CanReachPositionAndGetValidCoords(from, x, y, z, false, false);
            float const reached = std::min(yd, std::hypot(x - x0, y - y0));
            float const run = reached - margin;
            if (run < minYd)
                continue;
            float const ex = x0 + c * run;
            float const ey = y0 + s * run;
            std::optional<float> const ez = FloorZ(from, ex, ey, z0);
            if (!ez || !_room.Contains({ ex, ey }, *ez))
                continue;   // a drop or off the dish: step back
            if (end)
                end->Relocate(ex, ey, *ez, bearing);
            return run;
        }
        return 0.f;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The body (every dwarf)
    // ----------------------------------------------------------------------------------------------------------------

    void Join(bool heroic)
    {
        _fighting = true;
        _inWipe = false;
        _heroic = heroic;
        _kitMs = 0;
        _kitAt = 0;
        me->SetFaction(kFactionFight);
        me->SetImmuneToPC(false);
        if (IsConductor())
            me->RemoveNpcFlag(UNIT_NPC_FLAG_GOSSIP);
    }

    // The swap made this dwarf active: the marker (the bots' tank and DPS target), its tank kit on fresh timers.
    void BecameActive()
    {
        me->RemoveAurasDueToSpell(SPELL_OLAFS_GUARD);
        me->CastSpell(me, SPELL_SWITCH_VIKING, true);
        _kitMs = 0;
        switch (_dwarf)
        {
            case Dwarf::Baelog:
                _kitAt = urand(Tune::kStrikeFirstMinMs, Tune::kStrikeFirstMaxMs);
                break;
            case Dwarf::Olaf:
                _kitAt = urand(Tune::kShieldSlamFirstMinMs, Tune::kShieldSlamFirstMaxMs);
                break;
            default:
                _kitAt = urand(Tune::kRushingChargeFirstMinMs, Tune::kRushingChargeFirstMaxMs);
                break;
        }
    }

    void BecameOutBack()
    {
        me->RemoveAurasDueToSpell(SPELL_SWITCH_VIKING);
    }

    // LD1a: the active dwarf's stock kit on its victim (the tank); heroic Strike and Shield Slam are the copies at 10%
    // of the tank row (the script's base point).
    void RunTankKit()
    {
        if (_kitMs < _kitAt)
            return;
        Unit* victim = me->GetVictim();
        if (!victim)
            return;
        SpellCastResult result = SPELL_FAILED_DONT_REPORT;
        uint32 next = 0;
        char const* what = "";
        uint32 amount = 0;
        switch (_dwarf)
        {
            case Dwarf::Baelog:
                what = "strike";
                if (_heroic)
                {
                    amount = DungeonKit::RefFlatOn(me, victim, Tune::kHeroicTankHitPct);
                    result = me->CastSpell(victim, SPELL_STRIKE_HEROIC, CastSpellExtraArgs().AddSpellBP0(
                        int32(amount)));
                }
                else
                    result = me->CastSpell(victim, SPELL_STOCK_STRIKE, false);
                next = urand(Tune::kStrikeEveryMinMs, Tune::kStrikeEveryMaxMs);
                break;
            case Dwarf::Olaf:
                what = "shield-slam";
                if (_heroic)
                {
                    amount = DungeonKit::RefFlatOn(me, victim, Tune::kHeroicTankHitPct);
                    result = me->CastSpell(victim, SPELL_SHIELD_SLAM_HEROIC, CastSpellExtraArgs().AddSpellBP0(
                        int32(amount)));
                }
                else
                    result = me->CastSpell(victim, SPELL_STOCK_SHIELD_SLAM, false);
                next = urand(Tune::kShieldSlamEveryMinMs, Tune::kShieldSlamEveryMaxMs);
                break;
            default:
                what = "rushing-charge";
                result = me->CastSpell(me, SPELL_STOCK_RUSHING_CHARGE, false);
                next = urand(Tune::kRushingChargeEveryMinMs, Tune::kRushingChargeEveryMaxMs);
                break;
        }
        if (result != SPELL_CAST_OK)
        {
            _kitAt = _kitMs + Tune::kKitRetryMs;    // rule 15: a refused cast is retried
            return;
        }
        _kitAt = _kitMs + next;
        LogLd(what, Acore::StringFormat("dwarf={} target={} amount={}", NameOf(_dwarf), victim->GetName(),
            amount ? std::to_string(amount) : std::string("stock")));
    }

    // RB-1: everything a dwarf carries, on every end.
    void CleanupBody(char const* /*why*/)
    {
        for (uint32 spell : { uint32(SPELL_SWITCH_VIKING), uint32(SPELL_OLAFS_GUARD), uint32(SPELL_DAZED) })
            me->RemoveAurasDueToSpell(spell);
        _arena.Reset();
        _kitMs = 0;
        _kitAt = 0;
        if (me->IsAlive())
            me->SetReactState(REACT_AGGRESSIVE);
    }

    void WipeOne(EvadeReason why)
    {
        if (_inWipe)
            return;
        _inWipe = true;
        _fighting = false;
        CleanupBody("wipe");
        BossAI::EnterEvadeMode(why);    // home; Reset makes it friendly again
        _inWipe = false;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The start, the end (Baelog conducts)
    // ----------------------------------------------------------------------------------------------------------------

    bool StartFight(Player* challenger, char const* how)
    {
        auto refuse = [&](std::string const& why)
        {
            LogLd("start-refused", Acore::StringFormat("how={} by={} why={}", how, NameOrNone(challenger), why));
            return false;
        };
        if (!IsConductor() || _fighting || !me->IsAlive())
            return refuse("fighting or dead");
        uint32 const state = SlotState(instance, BOSS_LOST_DWARVES);
        if (state == DONE || state == IN_PROGRESS)
            return refuse(state == DONE ? "done" : "in progress");
        std::array<Creature*, kDwarfCount> units{};
        for (std::size_t i = 0; i < kDwarfCount; ++i)
        {
            Dwarf const d = kRotation[i];
            units[i] = DwarfUnit(d);
            if (!units[i] || !units[i]->IsAlive() || !AIOf(units[i]))
                return refuse(Acore::StringFormat("{} missing or dead", NameOf(d)));
            if (units[i]->IsInEvadeMode())
                return refuse(Acore::StringFormat("{} is still going home", NameOf(d)));
        }
        Creature* olaf = units[0];
        Creature* eric = units[2];

        _heroic = DungeonKit::IsHeroicMap(me);
        ResetConductor();
        for (Creature* c : units)
            AIOf(c)->Join(_heroic);
        _pool.ClearMembers();
        for (Creature* c : { olaf, eric, me })      // Baelog last: his death (the credit) ends the death tick
            _pool.Add(c);
        for (Creature* c : units)
            DoZoneInCombat(c, Tune::kEngageYd);
        if (!me->IsEngaged())
        {
            for (Creature* c : units)
                AIOf(c)->WipeOne(EVADE_REASON_NO_HOSTILES);
            return refuse("nobody to fight");
        }
        if (challenger && challenger->IsAlive() && olaf->CanHaveThreatList())
            olaf->GetThreatMgr().AddThreat(challenger, 1.f, nullptr, true, true);

        _pool.Engage(me);
        BossMechanics::EncounterOptions options;
        options.bossStateId = BOSS_LOST_DWARVES;
        Mechanic::BeginEncounter(me, options);
        _registered = true;
        Mechanic::TrackUnit(me, olaf);
        Mechanic::TrackUnit(me, eric);
        Describe();
        StartSwap(units);
        AIOf(olaf)->Talk(SAY_OLAF_AGGRO);
        OnBossPull(me, kKey);
        LogLd("engage", Acore::StringFormat("how={} by={} heroic={} pool={} swap={}ms", how, NameOrNone(challenger),
            _heroic ? 1 : 0, _pool.Max(), Tune::kSwapEveryMs(_heroic)));
        return true;
    }

    void ResetConductor()
    {
        _fightMs = 0;
        _volleyAt = 0;
        _lapAt = 0;
        _guardTurnAt = 0;
        _guardCheckAt = 0;
        _playAt = Tune::kPlayFirstMs;
        _lap = LapRun{};
        _play = PlayState{};
        _looks.clear();
        _volleys = 0;
        _laps = 0;
        _turns = 0;
        _bashes = 0;
        _plays = 0;
        _kicked = 0;
    }

    // LD1: the rotation Olaf, Baelog, Eric (KT-U SwapRotation; callbacks capture nothing: they reach the conductor
    // through the owner or a member).
    void StartSwap(std::array<Creature*, kDwarfCount> const& units)
    {
        DungeonKit::SwapRotationSpec s;
        for (Creature* c : units)
            s.members.push_back(c->GetGUID());
        for (std::size_t end = 0; end < kOutBackEnds.size(); ++end)
            s.outBack.push_back(EndSpot(static_cast<uint8>(end)));
        s.period = Ms(Tune::kSwapEveryMs(_heroic));
        s.callAhead = Ms(Tune::kSwapCallAheadMs);
        s.maxHold = Ms(Tune::kSwapMaxHoldMs);
        s.handOverThreat = true;
        s.passiveOutBack = true;
        s.spotOf = [](Creature* member, uint8 /*spot*/) -> std::optional<Position>
        {
            LostDwarfAI* ai = AIOf(member);
            LostDwarfAI* conductor = ai ? ai->Conductor() : nullptr;
            return conductor ? conductor->SpotFor(member) : std::nullopt;
        };
        s.canSwap = [](Creature* /*outgoing*/, Creature* incoming)
        {
            LostDwarfAI* ai = AIOf(incoming);
            LostDwarfAI* conductor = ai ? ai->Conductor() : nullptr;
            return !conductor || conductor->_play.phase == PlayPhase::Idle;
        };
        s.onCall = [](Creature* /*owner*/, Creature* outgoing, Creature* /*incoming*/)
        {
            if (LostDwarfAI* out = AIOf(outgoing))
                out->Talk(SwapTextOf(out->Kind()));
        };
        s.onSwap = [](Creature* owner, Creature* incoming, Creature* outgoing, uint32 n)
        {
            if (LostDwarfAI* conductor = AIOf(owner))
                conductor->OnSwap(incoming, outgoing, n);
        };
        s.dungeon = kLogDungeon;
        s.boss = kKey;
        s.name = "swap";
        if (!_swap.Start(me, std::move(s)))
        {
            LogLd("swap-failed", "fewer than two dwarves alive");
            return;
        }
        for (Creature* c : units)
        {
            LostDwarfAI* ai = AIOf(c);
            if (_swap.IsActive(c->GetGUID()))
                ai->BecameActive();
            else
                ai->BecameOutBack();
        }
        _volleyAt = _fightMs + Tune::kVolleyFirstMs;
        _lapAt = _fightMs + Tune::kLapsFirstMs;
    }

    Position EndSpot(uint8 end) const
    {
        Vec2 const p = kOutBackEnds[end];
        float const z = FloorZ(me, p.x, p.y, kEndRefZ[end]).value_or(kEndRefZ[end]);
        return Position(p.x, p.y, z, 0.f);
    }

    // Where an out-back dwarf goes at the swap: Baelog to the room end farther from the new active dwarf, Olaf beside
    // it (LD4), Eric nowhere (his laps start where he stands).
    std::optional<Position> SpotFor(Creature* member)
    {
        Creature* active = ActiveUnit();
        if (!member || !active)
            return std::nullopt;
        switch (DwarfOf(member->GetEntry()).value_or(Dwarf::Eric))
        {
            case Dwarf::Baelog:
                return EndSpot(FartherEnd(XY(active)));
            case Dwarf::Olaf:
                return GuardSpotNow(active);
            default:
                return std::nullopt;
        }
    }

    std::optional<Position> GuardSpotNow(Creature* active) const
    {
        std::optional<Vec2> tank;
        if (Unit* victim = active->GetVictim())
            tank = XY(victim);
        Vec2 const spot = GuardSpot(XY(active), tank);
        std::optional<float> const z = FloorZ(active, spot.x, spot.y, active->GetPositionZ());
        if (!z || !_room.Contains(spot, *z))
            return std::nullopt;
        return Position(spot.x, spot.y, *z, 0.f);
    }

    // The swap went through (KT-U's onSwap: the threat is handed over, the outgoing dwarf sent out back).
    void OnSwap(Creature* incoming, Creature* outgoing, uint32 n)
    {
        LostDwarfAI* in = AIOf(incoming);
        LostDwarfAI* out = AIOf(outgoing);
        if (out)
            out->BecameOutBack();
        if (in)
            in->BecameActive();
        Dwarf const din = in ? in->Kind() : Dwarf::Olaf;
        Dwarf const dout = out ? out->Kind() : Dwarf::Olaf;
        if (in && din == Dwarf::Olaf)
            StopGuard();
        if (out)
        {
            switch (dout)
            {
                case Dwarf::Olaf:
                    StartGuard();
                    break;
                case Dwarf::Baelog:
                    _volleyAt = _fightMs + Tune::kVolleyFirstMs;
                    break;
                default:
                    _lapAt = _fightMs + Tune::kLapsFirstMs;
                    break;
            }
        }
        if (in && din == Dwarf::Eric)
        {
            // His lap ends, and its line with it: the line tracks his body (ProjectileUnit), which now chases the tank
            // (R-1-S1A m1, rule 11).
            if (_lap.line)
                Mechanic::Cancel(me, _lap.line);
            _lap = LapRun{};
        }
        LogLd("turn", Acore::StringFormat("n={} in={} out={} t={}", n, in ? NameOf(din) : "none",
            out ? NameOf(dout) : "none", _fightMs));
    }

    // The attempt ends for all three: each cleans up and goes home (Reset makes it friendly, the gossip comes back),
    // the pool fills, the players lose the fight's auras, the slot goes back to NOT_STARTED.
    void WipeAll(EvadeReason why)
    {
        if (_wiping)
            return;
        _wiping = true;
        LogLd("wipe", Acore::StringFormat("reason={} t={} swaps={} pool={}/{}", uint32(why), _fightMs, _swap.Swaps(),
            _pool.Current(), _pool.Max()));
        EndFight(false, "wipe");
        for (Dwarf d : kRotation)
            if (d != Dwarf::Baelog)
                if (LostDwarfAI* ai = AIOf(DwarfUnit(d)))
                    ai->WipeOne(why);
        WipeOne(why);
        _wiping = false;
    }

    // RB-1, rule 6: the rotation, the Guard, every shape, the encounter, the pool (a wipe fills it; a kill leaves it
    // dead), the players' auras. Safe to call twice.
    void EndFight(bool killed, char const* why)
    {
        bool const was = _registered || _swap.Active() || _guard.Active();
        _swap.Stop(me);
        StopGuard();
        for (MechanicHandle const& handle : _live)
            Mechanic::Cancel(me, handle);
        _live.clear();
        _looks.clear();
        _lap = LapRun{};
        _play = PlayState{};
        if (_registered)
        {
            Mechanic::EndEncounter(me);
            _registered = false;
        }
        if (!killed)
            _pool.Reset();
        if (!was)
            return;     // nothing ran (a spawn's Reset, the second call of a wipe)
        if (instance)
            for (uint32 spell : { uint32(SPELL_PIN), uint32(SPELL_SHIELDED_OFF) })
                instance->DoRemoveAurasDueToSpellOnPlayers(spell);
        for (Dwarf d : kRotation)
            if (Creature* c = DwarfUnit(d))
                for (uint32 spell : { uint32(SPELL_SWITCH_VIKING), uint32(SPELL_OLAFS_GUARD), uint32(SPELL_DAZED) })
                    c->RemoveAurasDueToSpell(spell);
        LogLd("end", Acore::StringFormat("why={} killed={} t={} swaps={} volleys={} laps={} turns={} bashes={} "
            "plays={} kicked={}", why, killed ? 1 : 0, _fightMs, _swap.Swaps(), _volleys, _laps, _turns, _bashes,
            _plays, _kicked));
        _fightMs = 0;
    }

    void KillTheOthers(Unit* killer)
    {
        for (Dwarf d : kRotation)
        {
            if (d == Dwarf::Baelog)
                continue;
            Creature* c = DwarfUnit(d);
            if (!c || !c->IsAlive())
                continue;
            Unit* by = killer && killer->IsInWorld() && killer->GetMap() == c->GetMap() ? killer : c;
            LogLd("death-shared", Acore::StringFormat("dwarf={} by={}", NameOf(d), by->GetName()));
            Unit::Kill(by, c);
        }
    }

    // Boss data: the bots' tank and DPS go for the active dwarf (the marker aura: G1's `partner who=tank` flip, F11),
    // the two out back below him (no kill order: one pool); heroic, the three play calls on the interrupt list.
    void Describe()
    {
        using BossMechanics::Condition;
        using BossMechanics::Who;
        BossMechanics::Descriptor d;
        for (Dwarf dwarf : kRotation)
        {
            uint32 const entry = EntryOf(dwarf);
            d.targets.emplace_back(entry, int8(2), Who::Tank, Condition::HasAura(SPELL_SWITCH_VIKING));
            d.targets.emplace_back(entry, int8(1), Who::Tank, Condition::LacksAura(SPELL_SWITCH_VIKING));
            d.targets.emplace_back(entry, int8(2), Who::Dps, Condition::HasAura(SPELL_SWITCH_VIKING));
            d.targets.emplace_back(entry, int8(1), Who::Dps, Condition::LacksAura(SPELL_SWITCH_VIKING));
        }
        if (_heroic)
            for (Dwarf active : kRotation)
            {
                PlayPick const pick = PlayFor(active);
                d.interrupts.emplace_back(EntryOf(pick.caller), CallSpellOf(pick.play), Tune::kCallKickPriority,
                    Ms(Tune::kPlayEveryMs));
            }
        Mechanic::Describe(me, std::move(d));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The conductor's beat (Baelog, every tick, out back or active)
    // ----------------------------------------------------------------------------------------------------------------

    void Conduct(uint32 diff)
    {
        _fightMs += diff;
        _swap.Update(me, diff);
        if (!_fighting)
            return;     // a callback ended the fight
        UpdateGuard(diff);
        RunLooks();
        RunVolley(false);
        RunLaps(false);
        RunPlay();
    }

    // ---- LD2 Arrow Volley --------------------------------------------------------------------------------------

    void RunVolley(bool forced)
    {
        if (!forced && (!IsOutBack(me) || _fightMs < _volleyAt))
            return;
        std::vector<Player*> const players = FightPlayers();
        if (players.empty())
        {
            _volleyAt = _fightMs + Tune::kKitRetryMs;
            return;
        }
        float const pct = Tune::kVolleyPct(_heroic);
        std::string who;
        for (std::size_t i : PickDistinct(players.size(), Tune::kVolleyTargets, urand(0, 0xFFFFFF)))
        {
            Position const at = players[i]->GetPosition();
            MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(at), Tune::kVolleyYd, Ms(Tune::kVolleyWarnMs));
            ref.Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_NORMAL).Spell(SPELL_ARROW_VOLLEY_HIT).Weakened()
                .Within(_bounds).Tag(TAG_VOLLEY);
            Track(ref.Handle());
            _looks.push_back({ _fightMs + Tune::kVolleyWarnMs, at });
            who += (who.empty() ? "" : ",") + players[i]->GetName();
        }
        if (!forced)
            _volleyAt = NextDue(_volleyAt, Tune::kVolleyEveryMs, _fightMs);
        ++_volleys;
        LogLd("volley", Acore::StringFormat("n={} pct={:.0f} on={} forced={}", _volleys, pct, who, forced ? 1 : 0));
    }

    // The arrows land as the circles resolve (a dest look from Baelog).
    void RunLooks()
    {
        for (auto it = _looks.begin(); it != _looks.end();)
        {
            if (_fightMs < it->at)
            {
                ++it;
                continue;
            }
            me->CastSpell(it->pos.GetPositionX(), it->pos.GetPositionY(), it->pos.GetPositionZ(),
                SPELL_ARROW_VOLLEY_LOOK, true);
            it = _looks.erase(it);
        }
    }

    // ---- LD3 Headbutt Laps -------------------------------------------------------------------------------------

    bool PlayHolds(Dwarf d) const
    {
        return _play.phase != PlayPhase::Idle && PlayUses(_play.kind, d);
    }

    void RunLaps(bool forced)
    {
        Creature* eric = DwarfUnit(Dwarf::Eric);
        if (!eric || !eric->IsAlive())
            return;
        if (_lap.pending && _fightMs >= _lap.runAt)
        {
            float const yd = eric->GetExactDist2d(_lap.to.GetPositionX(), _lap.to.GetPositionY());
            eric->CastSpell(eric, SPELL_HEADBUTT_CHARGE_LOOK, true);
            eric->GetMotionMaster()->MoveCharge(_lap.to.GetPositionX(), _lap.to.GetPositionY(),
                _lap.to.GetPositionZ(), Tune::kLapsSpeed, kPointRun);
            _lap.pending = false;
            _lap.running = true;
            _lap.doneAt = _fightMs + RunMs(yd, Tune::kLapsSpeed) + 100;
        }
        if (_lap.running && _fightMs >= _lap.doneAt)
            _lap.running = false;
        if (_lap.pending || _lap.running)
            return;
        if (!forced && (!IsOutBack(eric) || _fightMs < _lapAt || PlayHolds(Dwarf::Eric)))
            return;
        if (!IsOutBack(eric))
            return;     // a lap only runs out back (a forced one too)

        std::vector<Player*> const players = FightPlayers();
        if (players.empty())
        {
            _lapAt = _fightMs + Tune::kLapsRetryMs;
            return;
        }
        Player* target = players[urand(0, uint32(players.size() - 1))];
        Vec2 const from = XY(eric);
        float const toPlayer = DungeonKit::BearingTo(from, XY(target));
        Position ends[3];
        float const playerRun = ProbeRun(eric, toPlayer, Tune::kLapsMaxYd, Tune::kLapsShortestYd,
            Tune::kLapsWallMarginYd, &ends[0]);
        float const alongRun = ProbeRun(eric, DegToRad(kLongAxisDeg), Tune::kLapsMaxYd, Tune::kLapsShortestYd,
            Tune::kLapsWallMarginYd, &ends[1]);
        float const backRun = ProbeRun(eric, DegToRad(kLongAxisDeg + 180.f), Tune::kLapsMaxYd,
            Tune::kLapsShortestYd, Tune::kLapsWallMarginYd, &ends[2]);
        LapPick const pick = PickLapBearing(toPlayer, playerRun, alongRun, backRun);
        if (pick.run < Tune::kLapsShortestYd)
        {
            _lapAt = _fightMs + Tune::kLapsRetryMs;
            LogLd("laps-cornered", Acore::StringFormat("runs={:.1f}/{:.1f}/{:.1f}", playerRun, alongRun, backRun));
            return;
        }
        Position const to = !pick.aimed ? ends[0]
            : std::fabs(pick.bearing - DegToRad(kLongAxisDeg)) < 0.01f ? ends[1] : ends[2];
        float const pct = Tune::kLapsPct(_heroic);
        MechanicRef ref = Mechanic::Line(me, BossMechanics::Anchor(eric->GetPosition()), BossMechanics::Anchor(to),
            Tune::kLapsWidthYd, Ms(Tune::kLapsWarnMs));
        ref.Projectile(Tune::kLapsSpeed).ProjectileUnit(eric).Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_NORMAL)
            .Spell(SPELL_HEADBUTT_LAPS_HIT).Rider(SPELL_HEADBUTT_IMPACT_LOOK).Weakened().Within(_bounds)
            .Tag(TAG_LAPS);
        Track(ref.Handle());
        eric->SetFacingTo(pick.bearing);    // he stands (no move this tick: RB-19)
        _lap.line = ref.Handle();
        _lap.pending = true;
        _lap.running = false;
        _lap.runAt = _fightMs + Tune::kLapsWarnMs;
        _lap.to = to;
        if (!forced)
            _lapAt = NextDue(_lapAt, Tune::kLapsEveryMs, _fightMs);
        ++_laps;
        LogLd("laps", Acore::StringFormat("n={} through={} run={:.1f} aimed={} pct={:.0f} forced={}", _laps,
            target->GetName(), pick.run, pick.aimed ? 1 : 0, pct, forced ? 1 : 0));
    }

    // ---- LD4 Olaf's Guard --------------------------------------------------------------------------------------

    void StartGuard()
    {
        Creature* olaf = DwarfUnit(Dwarf::Olaf);
        if (!olaf || !olaf->IsAlive() || _guard.Active())
            return;
        std::vector<Vec2> const points = PlayerPoints();
        DungeonKit::CoverPick const start = DungeonKit::BestCover(XY(olaf), points, Tune::kGuardDeg, Tune::kGuardYd,
            olaf->GetOrientation());
        ObjectGuid const olafGuid = olaf->GetGUID();
        BossMechanics::SpotBounds const bounds = _bounds;

        DungeonKit::TurningLightsSpec k;
        k.anchorUnit = olafGuid;
        k.stalkerEntry = kGuardStalkerEntry;
        k.count = 1;
        k.startBearing = start.bearing;
        k.degPerSec = 0.f;
        k.angleDeg = Tune::kGuardDeg;
        k.lengthYd = Tune::kGuardYd;
        k.zBand = Tune::kGuardZBandYd;
        k.litAfter = Ms(0);
        k.life = Ms(0);
        k.latch = Ms(Tune::kGuardPulseMs);
        k.lookAhead = Ms(Tune::kGuardLookAheadMs);
        k.lookAheadStep = Ms(0);
        k.drawLookAhead = false;
        k.drawLights = true;
        k.color = BossMechanics::Color::Orange;
        k.tag = TAG_GUARD;
        k.eligible = [olafGuid](Player* who)
        {
            Creature* o = who->GetMap()->GetCreature(olafGuid);
            return o && o->IsAlive() && o->IsInCombatWith(who);
        };
        k.onSpotted = [](Creature* owner, Player* who, uint8 /*light*/)
        {
            if (LostDwarfAI* conductor = AIOf(owner))
                conductor->ShieldBash(who);
        };
        k.configureLight = [bounds](MechanicRef& ref) { ref.Within(bounds); };
        k.configureLookAhead = [bounds](MechanicRef& ref) { ref.Within(bounds).Tag(TAG_GUARD_FLOOR); };
        k.dungeon = kLogDungeon;
        k.boss = kKey;
        k.name = "guard";
        if (!_guard.Start(me, std::move(k)))
        {
            LogLd("guard-failed", Acore::StringFormat("stalker={}", kGuardStalkerEntry));
            return;
        }
        olaf->CastSpell(olaf, SPELL_OLAFS_GUARD, true);
        olaf->CastSpell(olaf, SPELL_GUARD_RAISE_LOOK, true);
        _guardTurnAt = _fightMs + Tune::kGuardTurnEveryMs;
        _guardCheckAt = _fightMs + Tune::kGuardCheckMs;
        LogLd("guard", Acore::StringFormat("bearing={:.2f} covering={}", start.bearing, start.count));
    }

    void StopGuard()
    {
        if (_guard.Active())
            _guard.Stop(me);
        if (Creature* olaf = DwarfUnit(Dwarf::Olaf))
            olaf->RemoveAurasDueToSpell(SPELL_OLAFS_GUARD);
    }

    void UpdateGuard(uint32 diff)
    {
        if (!_guard.Active())
            return;
        _guard.Update(me, diff);
        bool const planted = _play.phase == PlayPhase::Running && _play.kind == Play::OverTheTop;
        if (_fightMs >= _guardTurnAt && !planted)
            TurnGuard("timer");
        if (_fightMs >= _guardCheckAt)
        {
            _guardCheckAt = _fightMs + Tune::kGuardCheckMs;
            KeepOlafBeside();
        }
    }

    // Every 8 s a 2 s step toward the most players within the cone's reach (KT-U BestCover; ties: the smaller turn).
    void TurnGuard(char const* why)
    {
        Creature* olaf = DwarfUnit(Dwarf::Olaf);
        if (!_guard.Active() || !olaf)
            return;
        _guardTurnAt = NextDue(_guardTurnAt, Tune::kGuardTurnEveryMs, _fightMs);
        std::vector<Vec2> const points = PlayerPoints();
        float const current = _guard.BearingOf(0);
        DungeonKit::CoverPick const pick = DungeonKit::BestCover(XY(olaf), points, Tune::kGuardDeg, Tune::kGuardYd,
            current);
        if (pick.count == 0 || AngleBetween(pick.bearing, current) < 0.02f)
        {
            LogLd("guard-hold", Acore::StringFormat("why={} covering={}", why, pick.count));
            return;
        }
        _guard.TurnTo(me, pick.bearing, Ms(Tune::kGuardTurnMs));
        olaf->CastSpell(olaf, SPELL_GUARD_RAISE_LOOK, true);
        ++_turns;
        LogLd("guard-turn", Acore::StringFormat("why={} from={:.2f} to={:.2f} covering={}", why, current, pick.bearing,
            pick.count));
    }

    // Olaf stays 5 yd beside the active dwarf: re-placed once he is 4 yd off that spot, never during a turn or a play
    // that uses him.
    void KeepOlafBeside()
    {
        Creature* olaf = DwarfUnit(Dwarf::Olaf);
        Creature* active = ActiveUnit();
        if (!olaf || !active || !IsOutBack(olaf) || PlayHolds(Dwarf::Olaf) || _guard.Clock().Stepping())
            return;
        std::optional<Position> const spot = GuardSpotNow(active);
        if (!spot || olaf->GetExactDist2d(spot->GetPositionX(), spot->GetPositionY()) <= Tune::kGuardReplaceYd)
            return;
        olaf->GetMotionMaster()->MovePoint(kPointGuard, *spot);
    }

    // The pulse (onSpotted, once per 2 s latch per player): 15% / 25%, the tank row on the tank (rule 17).
    void ShieldBash(Player* who)
    {
        Creature* olaf = DwarfUnit(Dwarf::Olaf);
        if (!olaf || !olaf->IsAlive() || !CountsAsPlayer(who))
            return;
        uint32 const amount = DungeonKit::RefFlatOn(me, who, Tune::kGuardBashPct(_heroic));
        olaf->CastSpell(who, SPELL_SHIELD_BASH, CastSpellExtraArgs(true).AddSpellBP0(int32(amount)));
        olaf->CastSpell(who, SPELL_SHIELDED_OFF, true);
        ++_bashes;
        LogLd("shield-bash", Acore::StringFormat("on={} amount={}", who->GetName(), amount));
    }

    // LD4: a player-controlled attacker inside the cone deals 75% less to the three (the judge's own rule, Covers).
    uint32 GuardCutFor(Unit* attacker, uint32 damage)
    {
        if (!damage || !attacker || !attacker->IsControlledByPlayer() || !_guard.Active())
            return damage;
        if (!_guard.Covers(me, attacker))
            return damage;
        return GuardCut(damage);
    }

    // ---- LD5-LD8 the heroic plays ------------------------------------------------------------------------------

    void RunPlay()
    {
        switch (_play.phase)
        {
            case PlayPhase::Idle:
                if (_heroic && _fightMs >= _playAt)
                    StartCall(false);
                break;
            case PlayPhase::Calling:
                // Rule 15: a call that ended with neither callback is lost (its play does not fire).
                if (_fightMs > _play.startedAt + Tune::kCallCastMs + Tune::kCallLostMs)
                    EndPlay("call-lost");
                break;
            case PlayPhase::Running:
                StepPlay();
                break;
        }
    }

    void StartCall(bool forced)
    {
        Creature* active = ActiveUnit();
        LostDwarfAI* activeAI = AIOf(active);
        if (!activeAI)
            return;
        PlayPick const pick = PlayFor(activeAI->Kind());
        Creature* caller = DwarfUnit(pick.caller);
        Creature* partner = nullptr;
        for (Dwarf d : kRotation)
            if (d != pick.caller && d != activeAI->Kind())
                partner = DwarfUnit(d);
        if (!IsOutBack(caller) || !IsOutBack(partner))
        {
            _playAt = _fightMs + Tune::kPlayRetryMs;
            return;
        }
        if (PlayUses(pick.play, Dwarf::Eric) && (_lap.pending || _lap.running))
        {
            _playAt = _fightMs + Tune::kPlayRetryMs / 2;    // Eric finishes his lap first
            return;
        }
        uint32 const spell = CallSpellOf(pick.play);
        caller->GetMotionMaster()->Clear(false);
        caller->StopMoving();
        SpellCastResult const result = caller->CastSpell(caller, spell, false);
        if (result != SPELL_CAST_OK)
        {
            _playAt = _fightMs + Tune::kPlayRetryMs;    // rule 15 (an Arcane lockout from an earlier kick)
            LogLd("call-refused", Acore::StringFormat("play={} result={}", NameOf(pick.play), uint32(result)));
            return;
        }
        AIOf(caller)->Talk(CallTextOf(pick.play));
        _play = PlayState{};
        _play.kind = pick.play;
        _play.caller = pick.caller;
        _play.phase = PlayPhase::Calling;
        _play.startedAt = _fightMs;
        if (!forced)
            _playAt = NextDue(_playAt, Tune::kPlayEveryMs, _fightMs);
        Mechanic::NoteNextCastIn(caller, spell, Ms(Tune::kPlayEveryMs));
        ++_plays;
        LogLd("call", Acore::StringFormat("n={} play={} caller={} active={} forced={}", _plays, NameOf(pick.play),
            NameOf(pick.caller), NameOf(activeAI->Kind()), forced ? 1 : 0));
    }

    void PlayCalled(Dwarf caller)
    {
        if (_play.phase != PlayPhase::Calling || caller != _play.caller)
            return;
        _play.phase = PlayPhase::Running;
        _play.startedAt = _fightMs;
        _play.step = 0;
        LogLd("play", Acore::StringFormat("play={} caller={}", NameOf(_play.kind), NameOf(caller)));
        switch (_play.kind)
        {
            case Play::OverTheTop:
                BeginOverTheTop();
                break;
            case Play::PinAndCharge:
                BeginPinAndCharge();
                break;
            case Play::ShieldBounce:
            {
                Creature* olaf = DwarfUnit(Dwarf::Olaf);
                Creature* eric = DwarfUnit(Dwarf::Eric);
                _play.wallBearing = olaf && eric ? DungeonKit::BearingTo(XY(olaf), XY(eric)) : 0.f;
                StepPlay();
                break;
            }
            default:
                EndPlay("none");
                break;
        }
    }

    void PlayKicked(Dwarf caller)
    {
        if (_play.phase != PlayPhase::Calling || caller != _play.caller)
            return;
        ++_kicked;
        if (Creature* c = DwarfUnit(caller))
        {
            c->CastSpell(c, SPELL_DAZED, true);
            if (LostDwarfAI* ai = AIOf(c))
                ai->Talk(DazedTextOf(caller));
        }
        EndPlay("kicked");
    }

    void EndPlay(char const* why)
    {
        LogLd("play-end", Acore::StringFormat("play={} why={} t={}", NameOf(_play.kind), why,
            _fightMs - std::min(_fightMs, _play.startedAt)));
        if (PlayUses(_play.kind, Dwarf::Eric))
            _lapAt = std::max(_lapAt, _fightMs + Tune::kLapsRetryMs);
        _play = PlayState{};
    }

    void StepPlay()
    {
        uint32 const t = _fightMs - _play.startedAt;
        switch (_play.kind)
        {
            case Play::ShieldBounce:
                while (_play.step < 2 * Tune::kBounceCount)
                {
                    uint32 const k = _play.step / 2;
                    bool const land = _play.step % 2 == 1;
                    if (t < (land ? BounceLandsAt(k) : BounceShownAt(k)))
                        break;
                    if (land)
                        LandBounce(k);
                    else
                        ShowBounce(k);
                    ++_play.step;
                }
                if (_play.step >= 2 * Tune::kBounceCount && t >= PlayLengthMs(Play::ShieldBounce))
                    EndPlay("done");
                break;
            case Play::OverTheTop:
                if (_fightMs >= _play.endAt)
                    EndPlay("done");
                break;
            case Play::PinAndCharge:
                StepPinAndCharge();
                break;
            default:
                EndPlay("none");
                break;
        }
    }

    // LD6: burst k shown on Olaf as Eric turns back from the wall (he reaches the shield as it lands).
    void ShowBounce(uint32 k)
    {
        Creature* olaf = DwarfUnit(Dwarf::Olaf);
        Creature* eric = DwarfUnit(Dwarf::Eric);
        if (!olaf || !olaf->IsAlive())
            return;
        MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(olaf), Tune::kBounceYd, Ms(Tune::kBounceWarnMs));
        ref.Damage(Tune::kBouncePct).TankDamage(Tune::kBouncePct).School(SPELL_SCHOOL_NORMAL)
            .Spell(SPELL_SHIELD_BOUNCE_HIT).Weakened().Within(_bounds).Tag(TAG_BOUNCE);
        Track(ref.Handle());
        if (eric && eric->IsAlive())
        {
            float const yd = std::max(0.f, eric->GetExactDist2d(olaf) - 1.5f);
            float const toOlaf = DungeonKit::BearingTo(XY(eric), XY(olaf));
            float const x = eric->GetPositionX() + std::cos(toOlaf) * yd;
            float const y = eric->GetPositionY() + std::sin(toOlaf) * yd;
            eric->CastSpell(eric, SPELL_HEADBUTT_CHARGE_LOOK, true);
            eric->GetMotionMaster()->MoveCharge(x, y, olaf->GetPositionZ(), SpeedFor(yd, Tune::kBounceWarnMs),
                kPointRun);
        }
        LogLd("shield-bounce", Acore::StringFormat("burst={} of {}", k + 1, Tune::kBounceCount));
    }

    // LD6: the burst lands (the registry hits); Eric bounces off the shield back toward a wall, the other way each
    // time.
    void LandBounce(uint32 k)
    {
        Creature* olaf = DwarfUnit(Dwarf::Olaf);
        Creature* eric = DwarfUnit(Dwarf::Eric);
        if (!olaf || !olaf->IsAlive())
            return;
        olaf->CastSpell(olaf, SPELL_SHIELD_BOUNCE_LOOK, true);
        if (!eric || !eric->IsAlive() || k + 1 >= Tune::kBounceCount)
            return;
        float bearing = _play.wallBearing + (k % 2 ? DungeonKit::kPi : 0.f);
        Position wall;
        float run = ProbeRun(olaf, bearing, Tune::kBounceWallYd, Tune::kLapsShortestYd, Tune::kLapsWallMarginYd, &wall);
        if (run < Tune::kLapsShortestYd)
        {
            bearing += DungeonKit::kPi;
            run = ProbeRun(olaf, bearing, Tune::kBounceWallYd, Tune::kLapsShortestYd, Tune::kLapsWallMarginYd, &wall);
        }
        if (run < Tune::kLapsShortestYd)
            return;     // nowhere to bounce to: he waits on the shield
        float const yd = eric->GetExactDist2d(wall.GetPositionX(), wall.GetPositionY());
        eric->GetMotionMaster()->MoveCharge(wall.GetPositionX(), wall.GetPositionY(), wall.GetPositionZ(),
            SpeedFor(yd, Tune::kBounceBackMs), kPointRun);
    }

    // LD7 (s7 #11 A): the shadow 5 yd behind Olaf, away from Baelog; the bots stack in it, the rest of the dish
    // takes 60%. The Guard turns to face Baelog (the planted shield) and holds until the volley lands.
    void BeginOverTheTop()
    {
        Creature* olaf = DwarfUnit(Dwarf::Olaf);
        if (!olaf || !olaf->IsAlive())
        {
            EndPlay("no-olaf");
            return;
        }
        Vec2 center = ShadowCenter(XY(olaf), XY(me));
        std::optional<float> z = FloorZ(olaf, center.x, center.y, olaf->GetPositionZ());
        if (!z || !_room.Contains(center, *z))
        {
            center = ShadowCenter(XY(olaf), XY(olaf));      // off the dish that way: toward the room's middle
            z = FloorZ(olaf, center.x, center.y, olaf->GetPositionZ());
        }
        Position const at(center.x, center.y, z.value_or(olaf->GetPositionZ()), 0.f);
        MechanicRef stack = Mechanic::Stack(me, BossMechanics::Anchor(at), Tune::kShadowYd, Ms(Tune::kOverTopWarnMs));
        stack.Within(_bounds).Tag(TAG_OVER_THE_TOP);
        Track(stack.Handle());
        MechanicRef hit = Mechanic::Donut(me, BossMechanics::Anchor(at), Tune::kShadowYd, Tune::kOverTopOuterYd,
            Ms(Tune::kOverTopWarnMs));
        hit.Damage(Tune::kOverTopPct).TankDamage(Tune::kOverTopPct).School(SPELL_SCHOOL_NORMAL)
            .Spell(SPELL_OVER_THE_TOP_HIT).Rider(SPELL_OVER_THE_TOP_LOOK).NoTelegraph().Within(_bounds)
            .Tag(TAG_OVER_THE_TOP_HIT);
        Track(hit.Handle());
        if (_guard.Active())
            _guard.TurnTo(me, DungeonKit::BearingTo(XY(olaf), XY(me)), Ms(Tune::kShieldTurnMs));
        olaf->CastSpell(olaf, SPELL_GUARD_RAISE_LOOK, true);
        _play.endAt = _fightMs + Tune::kOverTopWarnMs + 100;
        LogLd("over-the-top", Acore::StringFormat("shadow=({:.1f}, {:.1f}) olaf=({:.1f}, {:.1f})", center.x, center.y,
            olaf->GetPositionX(), olaf->GetPositionY()));
    }

    // LD8: Baelog pins a player (tank included) and the line from Eric to him is shown; everyone else in it is
    // eligible (the pinned player takes his own 30% as Eric arrives).
    void BeginPinAndCharge()
    {
        Creature* eric = DwarfUnit(Dwarf::Eric);
        std::vector<Player*> const players = FightPlayers();
        if (!eric || !eric->IsAlive() || players.empty())
        {
            EndPlay("no-target");
            return;
        }
        Player* target = players[urand(0, uint32(players.size() - 1))];
        me->CastSpell(target, SPELL_PIN, true);
        GuidSet others;
        for (Player* p : players)
            if (p != target)
                others.insert(p->GetGUID());
        if (!others.empty())
        {
            // Everyone but the pinned player is eligible (his own 30% lands as Eric arrives); alone, no line at all.
            BossMechanics::Eligibility eligible;
            eligible.carriers = others;
            MechanicRef ref = Mechanic::Line(me, BossMechanics::Anchor(eric->GetPosition()),
                BossMechanics::Anchor(target->GetPosition()), Tune::kChargeWidthYd, Ms(Tune::kChargeWarnMs));
            ref.Projectile(Tune::kChargeSpeed).ProjectileUnit(eric).Damage(Tune::kChargePct)
                .TankDamage(Tune::kChargePct).School(SPELL_SCHOOL_NORMAL).Spell(SPELL_CHARGE_HIT)
                .Rider(SPELL_HEADBUTT_IMPACT_LOOK).Eligible(eligible).Weakened().Within(_bounds).Tag(TAG_PIN_CHARGE);
            Track(ref.Handle());
        }
        _play.pinned = target->GetGUID();
        _play.pinnedAt = target->GetPosition();
        _play.runAt = _fightMs + Tune::kChargeWarnMs;
        LogLd("pin", Acore::StringFormat("on={} line={:.1f}yd", target->GetName(), eric->GetExactDist2d(target)));
    }

    void StepPinAndCharge()
    {
        Creature* eric = DwarfUnit(Dwarf::Eric);
        if (!eric || !eric->IsAlive())
        {
            EndPlay("no-eric");
            return;
        }
        if (!_play.ran && _fightMs >= _play.runAt)
        {
            float const yd = eric->GetExactDist2d(_play.pinnedAt.GetPositionX(), _play.pinnedAt.GetPositionY());
            eric->CastSpell(eric, SPELL_HEADBUTT_CHARGE_LOOK, true);
            eric->GetMotionMaster()->MoveCharge(_play.pinnedAt.GetPositionX(), _play.pinnedAt.GetPositionY(),
                _play.pinnedAt.GetPositionZ(), Tune::kChargeSpeed, kPointRun);
            _play.ran = true;
            _play.hitAt = _fightMs + RunMs(yd, Tune::kChargeSpeed);
            return;
        }
        if (!_play.ran || _fightMs < _play.hitAt)
            return;
        Player* pinned = ObjectAccessor::GetPlayer(*me, _play.pinned);
        if (CountsAsPlayer(pinned) && pinned->GetMap() == me->GetMap())
        {
            uint32 const amount = DungeonKit::RefFlatOn(me, pinned, Tune::kPinHitPct);
            eric->CastSpell(pinned, SPELL_PIN_HIT, CastSpellExtraArgs(true).AddSpellBP0(int32(amount)));
            LogLd("charge", Acore::StringFormat("pinned={} amount={}", pinned->GetName(), amount));
        }
        EndPlay("done");
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Members
    // ----------------------------------------------------------------------------------------------------------------

    // Every dwarf
    Dwarf const _dwarf;
    DungeonKit::ArenaGuard _arena;
    Arena const _room;
    BossMechanics::SpotBounds const _bounds;
    bool _fighting = false;
    bool _inWipe = false;
    bool _heroic = false;
    uint32 _kitMs = 0;
    uint32 _kitAt = 0;

    // Baelog's (the conductor)
    DungeonKit::SharedHealthPool _pool;
    DungeonKit::SwapRotation _swap;
    DungeonKit::TurningLights _guard;
    std::vector<MechanicHandle> _live;
    std::vector<VolleyLook> _looks;
    LapRun _lap;
    PlayState _play;
    bool _registered = false;
    bool _wiping = false;
    uint32 _fightMs = 0;
    uint32 _volleyAt = 0;
    uint32 _lapAt = 0;
    uint32 _guardTurnAt = 0;
    uint32 _guardCheckAt = 0;
    uint32 _playAt = 0;
    uint32 _volleys = 0;
    uint32 _laps = 0;
    uint32 _turns = 0;
    uint32 _bashes = 0;
    uint32 _plays = 0;
    uint32 _kicked = 0;
};

// Baelog 6906: the conductor (slot 1, the credit 548, the start gossip).
struct boss_baelog_rework : public LostDwarfAI
{
    explicit boss_baelog_rework(Creature* creature) : LostDwarfAI(creature, Dwarf::Baelog) { }

    void UpdateAI(uint32 diff) override
    {
        UldamanRework::NoAssist(me);    // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (!BeforeVictim(diff))
            return;
        if (!UpdateVictim())
            return;
        AfterVictim(diff);
    }
};

// Eric "The Swift" 6907.
struct boss_eric_rework : public LostDwarfAI
{
    explicit boss_eric_rework(Creature* creature) : LostDwarfAI(creature, Dwarf::Eric) { }

    void UpdateAI(uint32 diff) override
    {
        UldamanRework::NoAssist(me);    // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (!BeforeVictim(diff))
            return;
        if (!UpdateVictim())
            return;
        AfterVictim(diff);
    }
};

// Olaf 6908.
struct boss_olaf_rework : public LostDwarfAI
{
    explicit boss_olaf_rework(Creature* creature) : LostDwarfAI(creature, Dwarf::Olaf) { }

    void UpdateAI(uint32 diff) override
    {
        UldamanRework::NoAssist(me);    // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (!BeforeVictim(diff))
            return;
        if (!UpdateVictim())
            return;
        AfterVictim(diff);
    }
};

namespace
{
    LostDwarfAI* BaelogAI(ChatHandler* handler)
    {
        Creature* baelog = UldamanTest::FindBoss(handler, NPC_BAELOG);
        if (!baelog)
            return nullptr;
        LostDwarfAI* ai = LostDwarfAI::AIOf(baelog);
        if (!ai)
            handler->SendErrorMessage("Baelog does not run boss_baelog_rework.");
        return ai;
    }

    bool Fire(ChatHandler* handler, int32 action, char const* what)
    {
        LostDwarfAI* ai = BaelogAI(handler);
        if (!ai)
            return false;
        if (!ai->GetData(DATA_TEST_FIGHTING))
        {
            handler->SendErrorMessage("The Lost Dwarves are not fighting: `.dbtest uldaman dwarves start` first.");
            return false;
        }
        ai->DoAction(action);
        handler->PSendSysMessage("dwarves {}: fired. {}", what, ai->DescribeState());
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return UldamanTest::ShowBossInfo(handler, NPC_BAELOG, BOSS_LOST_DWARVES);
    }

    bool HandleState(ChatHandler* handler)
    {
        LostDwarfAI* ai = BaelogAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("dwarves: {}", ai->DescribeState());
        return true;
    }

    bool HandleStart(ChatHandler* handler)
    {
        LostDwarfAI* ai = BaelogAI(handler);
        Player* player = handler->GetSession() ? handler->GetSession()->GetPlayer() : nullptr;
        if (!ai || !player)
            return false;
        if (!ai->TestStart(player))
        {
            handler->SendErrorMessage("The Lost Dwarves refused to start (see the log: done, fighting, a dwarf dead "
                "or going home, or no player within 60 yd out of GM mode).");
            return false;
        }
        handler->PSendSysMessage("dwarves start: {}", ai->DescribeState());
        return true;
    }

    bool HandleSwap(ChatHandler* handler) { return Fire(handler, ACTION_TEST_SWAP, "swap"); }
    bool HandleVolley(ChatHandler* handler) { return Fire(handler, ACTION_TEST_VOLLEY, "volley"); }
    bool HandleLaps(ChatHandler* handler) { return Fire(handler, ACTION_TEST_LAPS, "laps"); }
    bool HandleTurn(ChatHandler* handler) { return Fire(handler, ACTION_TEST_TURN, "turn"); }
    bool HandlePlay(ChatHandler* handler) { return Fire(handler, ACTION_TEST_PLAY, "play"); }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",   HandleInfo,   SEC_GAMEMASTER, Console::No },
            { "state",  HandleState,  SEC_GAMEMASTER, Console::No },
            { "start",  HandleStart,  SEC_GAMEMASTER, Console::No },
            { "swap",   HandleSwap,   SEC_GAMEMASTER, Console::No },
            { "volley", HandleVolley, SEC_GAMEMASTER, Console::No },
            { "laps",   HandleLaps,   SEC_GAMEMASTER, Console::No },
            { "turn",   HandleTurn,   SEC_GAMEMASTER, Console::No },
            { "play",   HandlePlay,   SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_lost_dwarves_rework()
{
    RegisterDungeonReworkCreatureAI(boss_baelog_rework, UldamanRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(boss_eric_rework, UldamanRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(boss_olaf_rework, UldamanRework::kInstanceScriptName);
    UldamanTest::RegisterBoss("dwarves", TestCommands());
}
