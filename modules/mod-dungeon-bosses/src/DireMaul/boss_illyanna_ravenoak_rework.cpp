/*
 * mod-dungeon-bosses, Dire Maul D6: Illyanna Ravenoak (11488) with Ferra (14308), "the huntress and her bear". Build
 * spec docs/dungeons/dire-maul-2-west.md "Illyanna Ravenoak" (IR1-IR11, Build spec 370-431); handoff section 3.5 D6
 * digest, 3.6, 3.8 (NAVMESH West 2), 3.9 row 6, section 7 #12, #31 (a), #33 and section 10. Bound by apps/dbc-tools
 * source/npcs/dire_maul/illyanna_ravenoak.py (SmartAI off: the D6 rev drops her rows 0-4 and Ferra's rows 0-1, her
 * patrol and Ferra's follower row; adds the three trap objects 301503-301505 and the stalker 301665). Pure rules:
 * IllyannaLogic.h.
 *
 *   IR1 every 8 s (heroic 6 s, Grief half that) she throws a trap within 8 yd of a random player (the tank too); it
 *       arms in 2 s; its 3 yd trigger stays until a player springs it. Every third throw lands at her feet while a
 *       player is in melee. Normal keeps 8 (the oldest goes); heroic keeps them all (a technical ceiling of 48).
 *   IR2 Immolation Trap: 5 yd, 50% / 70% Fire and a 15 s burn (5% / 8% a 3 s tick, Magic).
 *   IR3 Freezing Trap: 5 yd, 30% / 50% Frost, then a 2 s freeze and a 50% slow (a tick later, K21).
 *   IR4 heroic Explosive Trap: 8 yd, 70% Fire and a 12 yd push away from it (a landing on the floor).
 *   IR5 Sic 'Em every 16 s: yell line 1, Concussive Shot on a random player (the tank too) marks the spot; Ferra (her
 *       tank marked: after a 15 yd leap back) shows a 4 yd lane to the spot and 5 yd past it (clipped at the wall),
 *       charges 2.5 s later: 60% / 90% Physical and a 1 s knockdown to everyone in it.
 *   IR6 an armed trap Ferra walks or charges over springs on her: Immolation and Explosive burn her (4% of her
 *       health), Freezing holds her 4 s (emote line 0). It never blasts the players (designer question Q1).
 *   IR7 Volley every 20 s: a 2 s bar (not kickable), an 8 yd rain at a random player's spot for 6 s, 20% / 30%
 *       Arcane a second.
 *   IR8 Shoot (stock) on her target every 2 s; Multi-Shot every 8 s on her target and 2 more, 15% / 20% Arcane; Ferra
 *       Mauls (stock) her tank.
 *   IR9 Ferra down: Grief (yell line 2): traps twice as fast and a Multi-Shot on everyone every 3 s, 10% / 15% harder
 *       each time.
 *   IR10 Illyanna down: Ferra is Unleashed (emote line 1): +50% / +75% damage, +30% attack speed, a charge every 8 s
 *       at a random player (a 1.5 s lane, 50% / 70%, the knockdown); no more traps.
 *   IR11 heroic Die Together: the first to fall lies as a body; the survivor still up 18 s later raises it at 50%
 *       (yell line 3) and heals to full, no cap; the survivor down inside the window ends the fight.
 *
 * One brain: Illyanna owns every mechanic and the bond; Ferra's AI only fights and does what she is told (a leap, a
 * charge, a hold). Illyanna never truly dies while Ferra stands: her lethal hit is held as a body (HeldBody) and her
 * AI keeps running Ferra's Unleashed kit from the floor. The final kill is a player's (encounter credit 347 comes from
 * her kill). Boss data: Ferra first (priority 1, DPS); dispel Concussive Shot and the burn; heroic below 35% both are
 * leveled and evened (Mechanic::AddKillTogether, F42). Every firing logs one INFO line "dire-maul-build illyanna
 * <mechanic> ... hp=<pct> t=<s>"; `.dbtest diremaul illyanna info|state|trap|sicem|volley|multi|fall|ferrafall|raise`
 * fires one on demand.
 *
 * Mirrored stock code (AGENTS.md credit rule): none (the stock fight was seven SmartAI rows).
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DireMaulKit.h"
#include "DireMaulRework.h"
#include "DireMaulTestCommand.h"
#include "DungeonKit.h"
#include "DungeonKitBodies.h"
#include "DungeonKitFields.h"
#include "DungeonKitMines.h"
#include "GameObject.h"
#include "IllyannaLogic.h"
#include "InstanceScript.h"
#include "Map.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "ScriptedCreature.h"
#include "SpellInfo.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "ThreatManager.h"
#include <algorithm>
#include <map>
#include <memory>
#include <string>
#include <vector>

using namespace Acore::ChatCommands;
using namespace DireMaulRework;
using namespace DireMaulIllyanna;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;
using DungeonKit::IsHeroicMap;

namespace
{
    char constexpr kKey[] = "illyanna";
    char constexpr kFerraKey[] = "ferra";
    uint32 constexpr kStalkerLifeMs = 9000;

    Milliseconds Ms(uint64 ms)
    {
        return Milliseconds(ms);
    }

    bool CountsAsPlayer(Player const* player)
    {
        return player && player->IsInWorld() && player->IsAlive() && !player->IsGameMaster();
    }

    Position PosOf(Vec2 p, float z, float o = 0.f)
    {
        return Position(p.x, p.y, z, o);
    }

    Vec2 XY(Position const& p)
    {
        return { p.GetPositionX(), p.GetPositionY() };
    }

    Creature* FindFerra(Creature* from)
    {
        if (!from)
            return nullptr;
        if (InstanceScript* instance = from->GetInstanceScript())
            if (ObjectGuid const guid = instance->GetGuidData(kGuidFerra))
                if (Creature* ferra = from->GetMap()->GetCreature(guid))
                    return ferra;
        if (Creature* ferra = from->FindNearestCreature(NPC_FERRA, 250.f, true))
            return ferra;
        return from->FindNearestCreature(NPC_FERRA, 250.f, false);
    }

    Creature* FindIllyanna(Creature* from)
    {
        if (!from)
            return nullptr;
        if (InstanceScript* instance = from->GetInstanceScript())
            if (ObjectGuid const guid = instance->GetGuidData(kGuidBossBase + BOSS_ILLYANNA))
                if (Creature* boss = from->GetMap()->GetCreature(guid))
                    return boss;
        return from->FindNearestCreature(NPC_ILLYANNA, 250.f, true);
    }

    // The player behind a hit (a pet's or totem's owner).
    ObjectGuid PlayerBehind(Unit* attacker)
    {
        if (!attacker)
            return ObjectGuid::Empty;
        if (Player* player = attacker->GetCharmerOrOwnerPlayerOrPlayerItself())
            return player->GetGUID();
        return ObjectGuid::Empty;
    }

    // Illyanna stands (alive and not lying as a body); defined after her AI.
    bool IllyannaUp(Creature* from);
    void IllyannaEvade(Creature* from);
}

// ---------------------------------------------------------------------------------------------------------------------
// Ferra: fights her tank (Maul), and does what Illyanna's brain tells her: a leap, a charge, a hold. Heroic: her
// lethal hit is held as a body while Illyanna stands (IR11).
// ---------------------------------------------------------------------------------------------------------------------
struct npc_ferra_rework : public ScriptedAI
{
    enum class Mode : uint8
    {
        Free,       // fights
        Scripted,   // passive: a leap, a lane's wait, a charge
        Held,       // a Freezing Trap holds her (IR6)
    };

    explicit npc_ferra_rework(Creature* creature)
        : ScriptedAI(creature), _arena(GalleryArena(), LeashOptions(kFerraKey)), _body(BodySpec())
    {
    }

    static DungeonKit::HeldBodySpec BodySpec()
    {
        DungeonKit::HeldBodySpec spec;
        spec.holds = Tune::kHeldBodyHolds;
        spec.revivePct = Tune::kRaisePct;
        spec.dungeon = kLogDungeon;
        spec.boss = kFerraKey;
        return spec;
    }

    void Reset() override
    {
        _body.Reset(me);
        ReleaseHold();
        _mode = Mode::Free;
        _modeMs = 0;
        _charging = false;
        _maulDue = 0;
        _clockMs = 0;
        _lastHitter.Clear();
        me->SetReactState(REACT_AGGRESSIVE);
        me->RemoveAurasDueToSpell(SPELL_UNLEASHED);
        me->RemoveAurasDueToSpell(SPELL_FERRA_FROZEN);
        me->RemoveAurasDueToSpell(SPELL_FERRA_BURN);
        _arena.Reset();
        if (me->IsAlive())
            me->SetFullHealth();
    }

    void JustEngagedWith(Unit* who) override
    {
        _arena.Engage(me);
        _maulDue = _clockMs + Tune::kMaulFirstMs;
        // Attacked first: Illyanna joins (her pull engages Ferra back).
        if (Creature* boss = FindIllyanna(me))
            if (boss->IsAlive() && !boss->IsEngaged() && who)
                boss->EngageWithTarget(who);
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        if (_evading)
            return;
        _evading = true;
        _body.Reset(me);
        ReleaseHold();
        _mode = Mode::Free;
        _charging = false;
        me->SetReactState(REACT_AGGRESSIVE);
        _arena.Reset();
        ScriptedAI::EnterEvadeMode(why);
        if (me->IsAlive())
            me->SetFullHealth();
        IllyannaEvade(me);      // one wipe resets both halves
        _evading = false;
    }

    void DamageTaken(Unit* attacker, uint32& damage, DamageEffectType, SpellSchoolMask) override
    {
        if (ObjectGuid const player = PlayerBehind(attacker))
            _lastHitter = player;
        // IR11: a heroic fall is held while Illyanna stands; a body takes nothing. Normal: a real death.
        if (_body.Fallen() || (IsHeroicMap(me) && IllyannaUp(me)))
            _body.Intercept(me, damage);
    }

    void MovementInform(uint32 type, uint32 id) override
    {
        if ((type == POINT_MOTION_TYPE || type == EFFECT_MOTION_TYPE) && id == EVENT_CHARGE)
            _charging = false;
    }

    void UpdateAI(uint32 diff) override
    {
        DireMaulRework::NoAssist(me);   // rule 29, LESSONS L1: every tick, before UpdateVictim
        _body.Update(me, diff);
        if (_body.Fallen())
            return;                     // a body never fights (and never calls UpdateVictim)
        _clockMs += diff;
        UpdateMode(diff);
        if (!UpdateVictim())
            return;
        if (!_arena.Update(me, diff))
            return;
        if (_mode != Mode::Free)
            return;
        if (_clockMs >= _maulDue && me->GetVictim() && me->IsWithinMeleeRange(me->GetVictim()))
        {
            if (me->CastSpell(me->GetVictim(), SPELL_MAUL, false) == SPELL_CAST_OK)
                _maulDue = _clockMs + urand(Tune::kMaulMinMs, Tune::kMaulMaxMs);
            else
                _maulDue = _clockMs + Tune::kRetryMs;
        }
        DoMeleeAttackIfReady();
    }

    // ---- what the brain tells her ----

    // Passive, still, facing `face` (a leap or a lane's wait).
    void Script()
    {
        if (_mode == Mode::Held)
            return;
        _mode = Mode::Scripted;
        _modeMs = 0;
        me->SetReactState(REACT_PASSIVE);
        me->AttackStop();
        me->StopMoving();
        me->GetMotionMaster()->Clear();
        me->GetMotionMaster()->MoveIdle();
    }

    void Leap(Position const& dest)
    {
        Script();
        DungeonKit::JumpTo(me, dest, Tune::kLeapSpeedXY, Tune::kLeapSpeedZ);
    }

    void Face(Position const& at)
    {
        me->SetFacingTo(me->GetAngle(&at));
    }

    void Charge(Position const& dest)
    {
        if (_mode == Mode::Held)
            return;
        _mode = Mode::Scripted;
        _charging = true;
        _chargeLeftMs = uint32(me->GetExactDist2d(dest) / Tune::kChargeSpeed * 1000.f) + 800;
        me->CastSpell(me, SPELL_CHARGE_LOOK, true);
        me->GetMotionMaster()->MoveCharge(dest.GetPositionX(), dest.GetPositionY(), dest.GetPositionZ(),
            Tune::kChargeSpeed, EVENT_CHARGE);
    }

    bool Charging() const { return _charging; }

    // The scripted move is over: she fights again.
    void Free()
    {
        if (_mode != Mode::Scripted)
            return;
        _mode = Mode::Free;
        _charging = false;
        me->SetReactState(REACT_AGGRESSIVE);
    }

    // IR6: a Freezing Trap holds her.
    void Hold(uint32 ms)
    {
        _mode = Mode::Held;
        _modeMs = ms;
        _charging = false;
        me->SetReactState(REACT_PASSIVE);
        me->AttackStop();
        me->StopMoving();
        me->GetMotionMaster()->Clear();
        me->SetControlled(true, UNIT_STATE_ROOT);
        me->CastSpell(me, SPELL_FERRA_FROZEN, true);
    }

    Mode GetMode() const { return _mode; }
    bool Fallen() const { return _body.Fallen(); }
    // IR11 Raise: she stands fighting. The body restores the react state she fell with, which is PASSIVE after a fall
    // in a leap, lane wait, charge or Freezing Trap (R-1-W M2), so whatever move she fell in ends here.
    bool Revive(float pct)
    {
        if (!_body.Revive(me, pct))
            return false;
        ReleaseHold();
        _mode = Mode::Free;
        _modeMs = 0;
        _charging = false;
        me->SetReactState(REACT_AGGRESSIVE);
        return true;
    }
    bool Finish(Unit* killer) { return _body.Finish(me, killer); }
    ObjectGuid LastHitter() const { return _lastHitter; }

private:
    void UpdateMode(uint32 diff)
    {
        if (_mode == Mode::Held)
        {
            if (diff >= _modeMs)
            {
                ReleaseHold();
                _mode = Mode::Free;
                me->SetReactState(REACT_AGGRESSIVE);
            }
            else
                _modeMs -= diff;
        }
        if (_charging)
        {
            if (diff >= _chargeLeftMs)
                _charging = false;      // rule 15: a charge that never informs ends anyway
            else
                _chargeLeftMs -= diff;
        }
    }

    void ReleaseHold()
    {
        if (me->HasUnitState(UNIT_STATE_ROOT))
            me->SetControlled(false, UNIT_STATE_ROOT);
        me->RemoveAurasDueToSpell(SPELL_FERRA_FROZEN);
    }

    DungeonKit::ArenaGuard _arena;
    DungeonKit::HeldBody _body;
    Mode _mode = Mode::Free;
    uint32 _modeMs = 0;
    uint32 _chargeLeftMs = 0;
    uint64 _clockMs = 0;
    uint64 _maulDue = 0;
    ObjectGuid _lastHitter;
    bool _charging = false;
    bool _evading = false;
};

namespace
{
    npc_ferra_rework* FerraAI(Creature* ferra)
    {
        return ferra && ferra->IsAIEnabled ? dynamic_cast<npc_ferra_rework*>(ferra->AI()) : nullptr;
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// Illyanna: the brain
// ---------------------------------------------------------------------------------------------------------------------
struct boss_illyanna_ravenoak_rework : public BossAI
{
    // A trap's blast reported by the mines (from their Update, never a registry callback).
    struct Blast
    {
        uint32 id = 0;
        Position at;
        GuidSet hit;
        bool tripped = false;
    };

    struct Trap
    {
        TrapKind kind = TrapKind::Immolation;
        ObjectGuid object;
    };

    // A control effect a tick after the hit (K21).
    struct Pending
    {
        ObjectGuid guid;
        uint32 spell = 0;
        uint64 dueMs = 0;
    };

    // Sic 'Em (IR5) and Unleashed's charge (IR10).
    enum class Lane : uint8
    {
        None,
        Leap,       // Ferra leaps back from her marked tank
        Warn,       // the lane shows; she waits
        Charge,     // she runs it
    };

    explicit boss_illyanna_ravenoak_rework(Creature* creature)
        : BossAI(creature, BOSS_ILLYANNA), _arena(GalleryArena(), LeashOptions(kKey)), _floor(GalleryArena()),
          _bounds(BoundsOf(GalleryBotArena())), _body(BodySpec())
    {
    }

    static DungeonKit::HeldBodySpec BodySpec()
    {
        DungeonKit::HeldBodySpec spec;
        spec.holds = Tune::kHeldBodyHolds;
        spec.revivePct = Tune::kRaisePct;
        spec.dungeon = kLogDungeon;
        spec.boss = kKey;
        return spec;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Encounter
    // ----------------------------------------------------------------------------------------------------------------

    void Reset() override
    {
        _Reset();
        Cleanup();
        _body.Reset(me);
        me->SetCombatMovement(false);   // a hunter: she shoots from where she stands
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
        RestoreFerra();
    }

    void AttackStart(Unit* who) override
    {
        AttackStartNoMove(who);
    }

    void JustEngagedWith(Unit* who) override
    {
        BossAI::JustEngagedWith(who);
        if (!me->IsEngaged())
            return;     // BossAI evaded

        Cleanup();      // a `.dbtest` firing out of combat may have left something behind
        _heroic = IsHeroicMap(me);
        BossMechanics::EncounterOptions options;
        options.bossStateId = BOSS_ILLYANNA;
        Mechanic::BeginEncounter(me, options);
        _balanced = false;
        Describe();
        _arena.Engage(me);
        _bond.Start(_heroic);
        _trapDue = Tune::kTrapFirstMs;
        _sicEmDue = Tune::kSicEmFirstMs;
        _volleyDue = Tune::kVolleyFirstMs;
        _multiDue = Tune::kMultiFirstMs;

        if (Creature* ferra = FindFerra(me))
            if (ferra->IsAlive() && who)
                ferra->EngageWithTarget(who);
        Talk(YELL_AGGRO);
        OnBossPull(me, kKey);
        Log("pull", Acore::StringFormat("heroic={} ferra={}", _heroic ? 1 : 0, FerraUp() ? "up" : "missing"));
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        if (_evading)
            return;
        _evading = true;
        Cleanup();
        _body.Reset(me);
        BossAI::EnterEvadeMode(why);
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
        RestoreFerra();
        _evading = false;
    }

    void DamageTaken(Unit* attacker, uint32& damage, DamageEffectType, SpellSchoolMask) override
    {
        if (ObjectGuid const player = PlayerBehind(attacker))
            _lastHitter = player;
        // IR9-IR11: her lethal hit is held while Ferra stands (normal once: Unleashed; heroic each time). With Ferra
        // down it is a real death. A body takes nothing.
        if (_body.Fallen() || (_bond.Phase() != BondPhase::Idle && FerraUp()))
            _body.Intercept(me, damage);
    }

    void JustDied(Unit* killer) override
    {
        Talk(YELL_DEATH);
        Log("death", Acore::StringFormat("phase={} falls={} raises={} traps={} sprung-on-ferra={} sic-em={} killer={}",
            BondPhaseName(_bond.Phase()), _bond.Falls(), _bond.Raises(), _throws, _ferraSprung, _sicEms,
            killer ? killer->GetName() : "none"));
        // Her death ends the bond: a fallen Ferra is finished, a standing one goes with her.
        if (Creature* ferra = FindFerra(me))
        {
            if (ferra->IsAlive())
            {
                if (npc_ferra_rework* ai = FerraAI(ferra); ai && ai->Fallen())
                    ai->Finish(killer);
                else
                    Unit::Kill(killer ? killer : ferra, ferra);
            }
        }
        Cleanup();
        BossAI::JustDied(killer);
    }

    void OnSpellCast(SpellInfo const* spell) override
    {
        if (spell && spell->Id == SPELL_VOLLEY && _volleyBar)
        {
            _volleyBar = false;
            StartRain();
        }
    }

    void OnSpellFailed(SpellInfo const* spell) override
    {
        if (spell && spell->Id == SPELL_VOLLEY && _volleyBar)
        {
            _volleyBar = false;
            CancelVolley("the bar was stopped");
        }
    }

    void UpdateAI(uint32 diff) override
    {
        DireMaulRework::NoAssist(me);   // rule 29, LESSONS L1: every tick, before UpdateVictim
        _body.Update(me, diff);
        if (_body.Fallen())
        {
            // IR10: from the floor she still runs Ferra's Unleashed kit and the bond (never UpdateVictim: Ferra's
            // own AI sees a wipe and evades both).
            if (!me->IsInCombat())
                return;
            _clockMs += diff;
            Brain(diff);
            return;
        }
        if (!UpdateVictim())
            return;
        _clockMs += diff;
        if (!_arena.Update(me, diff))
            return;     // off the gallery, or nobody on it for 10 s: evading
        Brain(diff);
        if (_body.Fallen() || me->IsInEvadeMode() || !me->IsAlive())
            return;
        UpdateKit();
        if (me->HasUnitState(UNIT_STATE_CASTING))
            return;
        UpdateShoot();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The brain: the bond, the traps on the floor, the lanes, the queued effects (any phase, standing or fallen)
    // ----------------------------------------------------------------------------------------------------------------

    void Brain(uint32 diff)
    {
        WatchBond();
        if (_bond.Phase() == BondPhase::Over || _bond.Phase() == BondPhase::Idle)
            return;
        _mines.Update(me, diff);
        DrainBlasts();
        UpdateFerraOnTraps();
        UpdateLane();
        UpdatePending();
        UpdateRain();
        UpdateGrief();
        UpdateUnleashed();
        Reassert(diff);
    }

    void WatchBond()
    {
        bool const ferraDown = !FerraUp();
        bool const selfDown = _body.Fallen();
        if (ferraDown != _ferraDown)
        {
            _ferraDown = ferraDown;
            if (ferraDown)
                OnDown(Half::Ferra);
        }
        if (selfDown != _selfDown)
        {
            _selfDown = selfDown;
            if (selfDown)
                OnDown(Half::Illyanna);
        }
        if (std::optional<Half> const raise = _bond.RaiseDue(_clockMs))
            Raise(*raise);
    }

    void OnDown(Half half)
    {
        std::optional<BondPhase> const phase = _bond.WentDown(half, _clockMs);
        if (!phase)
            return;
        Log(half == Half::Ferra ? "ferra-down" : "illyanna-down", Acore::StringFormat("phase={} window={}",
            BondPhaseName(*phase), _heroic ? Acore::StringFormat("{}s", Tune::kWindowMs / 1000) : "none"));
        switch (*phase)
        {
            case BondPhase::Grief:
                StartGrief();
                break;
            case BondPhase::Unleashed:
                StartUnleashed();
                break;
            case BondPhase::Over:
                EndFight();
                break;
            default:
                break;
        }
    }

    // IR9
    void StartGrief()
    {
        AbortLane("ferra is down");
        _griefN = 0;
        _griefDue = _clockMs + Tune::kGriefMultiEveryMs;
        _trapDue = std::min(_trapDue, _clockMs + ThrowEveryMs(_heroic, true));
        me->CastSpell(me, SPELL_GRIEF, true);
        Talk(YELL_GRIEF);
        Describe();
    }

    // IR10
    void StartUnleashed()
    {
        AbortLane("illyanna is down");
        CancelVolley("illyanna is down");
        _volleyBar = false;
        me->InterruptNonMeleeSpells(false);
        _unleashedDue = _clockMs + Tune::kUnleashedFirstMs;
        if (Creature* ferra = FindFerra(me))
        {
            SetUnleashed(ferra, true);
            if (ferra->IsAIEnabled)
                ferra->AI()->Talk(EMOTE_UNLEASHED);
        }
        Describe();
    }

    // IR11 heroic: the survivor stood the window.
    void Raise(Half half)
    {
        Creature* ferra = FindFerra(me);
        npc_ferra_rework* ferraAI = FerraAI(ferra);
        if (!ferra || !ferraAI)
            return;
        if (half == Half::Ferra)
        {
            if (!ferraAI->Revive(Tune::kRaisePct))
                return;
            me->SetFullHealth();
            me->RemoveAurasDueToSpell(SPELL_GRIEF);
            me->CastSpell(ferra, SPELL_RAISE_LOOK, true);
            for (Player* player : FightPlayers())
                ferra->EngageWithTarget(player);
        }
        else
        {
            if (!_body.Revive(me, Tune::kRaisePct))
                return;
            ferra->SetFullHealth();
            SetUnleashed(ferra, false);
            ferra->CastSpell(me, SPELL_RAISE_LOOK, true);
            AbortLane("illyanna stands");
            _trapDue = _clockMs + Tune::kTrapFirstMs;
            _sicEmDue = _clockMs + Tune::kSicEmFirstMs;
            _volleyDue = _clockMs + Tune::kVolleyFirstMs;
            _multiDue = _clockMs + Tune::kMultiFirstMs;
        }
        _bond.Raised();
        _ferraDown = !FerraUp();
        _selfDown = _body.Fallen();
        Talk(YELL_RAISE);
        Describe();
        Log("raise", Acore::StringFormat("half={} n={} at={:.0f}%", half == Half::Ferra ? "ferra" : "illyanna",
            _bond.Raises(), Tune::kRaisePct));
    }

    // Both down: the fallen one is finished by a player, so the kill (and encounter credit 347) is theirs.
    void EndFight()
    {
        Unit* killer = Killer();
        Log("over", Acore::StringFormat("killer={}", killer ? killer->GetName() : "none"));
        if (_body.Fallen())
        {
            _body.Finish(me, killer);   // her JustDied: BossAI::JustDied writes DONE
            return;
        }
        Creature* ferra = FindFerra(me);
        if (npc_ferra_rework* ai = FerraAI(ferra); ai && ai->Fallen())
            ai->Finish(killer);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Her kit (standing only)
    // ----------------------------------------------------------------------------------------------------------------

    void UpdateKit()
    {
        bool const grief = _bond.Phase() == BondPhase::Grief;
        if (_clockMs >= _trapDue)
        {
            _trapDue = NextDue(_trapDue, ThrowEveryMs(_heroic, grief), _clockMs);
            ThrowTrap(nullptr);
        }
        if (!grief && _bond.Phase() == BondPhase::Together && _lane == Lane::None && _clockMs >= _sicEmDue)
        {
            _sicEmDue = NextDue(_sicEmDue, Tune::kSicEmEveryMs, _clockMs);
            StartSicEm(nullptr);
        }
        if (!grief && _clockMs >= _multiDue)
        {
            _multiDue = NextDue(_multiDue, Tune::kMultiEveryMs, _clockMs);
            MultiShot();
        }
        if (_clockMs >= _volleyDue && !me->HasUnitState(UNIT_STATE_CASTING))
        {
            if (StartVolley(nullptr))
                _volleyDue = NextDue(_volleyDue, Tune::kVolleyEveryMs, _clockMs);
            else
                _volleyDue = _clockMs + Tune::kRetryMs;
        }
    }

    // IR8 Shoot (stock) on her target, 5 to 30 yd; in melee she swings; out of range she closes in.
    void UpdateShoot()
    {
        Unit* victim = me->GetVictim();
        if (!victim)
            return;
        float const dist = me->GetExactDist2d(victim);
        if (dist > Tune::kShootMaxYd)
        {
            if (!me->isMoving())
                me->GetMotionMaster()->MoveChase(victim, Tune::kShootMaxYd - 5.f);
            return;
        }
        if (me->isMoving() && me->GetMotionMaster()->GetCurrentMovementGeneratorType() == CHASE_MOTION_TYPE)
        {
            me->StopMoving();
            me->GetMotionMaster()->Clear();
            me->GetMotionMaster()->MoveIdle();
        }
        if (me->IsWithinMeleeRange(victim))
        {
            DoMeleeAttackIfReady();
            return;
        }
        if (dist >= Tune::kShootMinYd && _clockMs >= _shootDue)
        {
            me->SetFacingToObject(victim);
            me->CastSpell(victim, SPELL_SHOOT, false);
            _shootDue = _clockMs + Tune::kShootEveryMs;
        }
    }

    // IR1
    void ThrowTrap(Player* forced)
    {
        TrapKind const kind = TrapKindOf(urand(0, 999), _heroic);
        ++_throws;
        std::vector<TrapPoint> const live = LivePoints();
        bool const inMelee = PlayerInMelee();
        std::optional<Vec2> spot;
        bool feet = false;
        if (!forced && ThrowAtFeet(_throws, inMelee))
        {
            for (uint32 i = 0; i < Tune::kTrapSpotTries && !spot; ++i)
            {
                Vec2 const p = DungeonKit::Advance(DungeonKit::PlaneOf(me), frand(0.f, 2.f * DungeonKit::kPi),
                    frand(0.f, Tune::kFeetYd));
                if (TrapSpotOk(p, live))
                    spot = p;
            }
            feet = spot.has_value();
        }
        Player* target = forced;
        if (!spot)
        {
            if (!target)
                target = PickFight(ObjectGuid::Empty);
            if (!target)
                return;
            Vec2 const at = DungeonKit::PlaneOf(target);
            for (uint32 i = 0; i < Tune::kTrapSpotTries && !spot; ++i)
            {
                Vec2 const p = DungeonKit::Advance(at, frand(0.f, 2.f * DungeonKit::kPi),
                    frand(Tune::kTrapThrowMinYd, Tune::kTrapThrowMaxYd));
                if (TrapSpotOk(p, live))
                    spot = p;
            }
        }
        if (!spot)
        {
            Log("trap-no-spot", Acore::StringFormat("target={} live={}", target ? target->GetName() : "-",
                live.size()));
            return;
        }
        // The cap (normal: the oldest goes); heroic only the technical ceiling.
        uint32 const cap = TrapCap(_heroic);
        while (_mines.Count() >= cap)
        {
            std::vector<uint32> ids = _mines.Ids();
            if (ids.empty())
                break;
            uint32 const oldest = *std::min_element(ids.begin(), ids.end());
            DropTrap(oldest);
            if (_heroic && !_ceilingLogged)
            {
                _ceilingLogged = true;
                Log("trap-ceiling", Acore::StringFormat("live={} (rule 48: technical)", cap));
            }
        }
        Position const at = PosOf(*spot, kFloorZ);
        _mines.Configure(MineSpec(kind));
        uint32 const id = _mines.Add(me, at);
        if (!id)
        {
            Log("trap-refused", TrapKindName(kind));
            return;
        }
        Trap trap;
        trap.kind = kind;
        if (GameObject* go = me->SummonGameObject(TrapObjectOf(kind), at.GetPositionX(), at.GetPositionY(),
            at.GetPositionZ(), frand(0.f, 2.f * DungeonKit::kPi), 0.f, 0.f, 0.f, 0.f, Tune::kTrapObjectLifeSec))
            trap.object = go->GetGUID();
        _traps[id] = trap;
        me->SetFacingTo(me->GetAngle(&at));
        me->CastSpell(me, SPELL_THROW_TRAP, true);
        Log("trap", Acore::StringFormat("n={} kind={} at={:.1f},{:.1f} feet={} target={} live={}", _throws,
            TrapKindName(kind), spot->x, spot->y, feet ? 1 : 0, target ? target->GetName() : "-", _mines.Count()));
    }

    DungeonKit::TwoRingMineSpec MineSpec(TrapKind kind)
    {
        DungeonKit::TwoRingMineSpec spec;
        spec.triggerYd = Tune::kTrapTriggerYd;
        spec.blastYd = BlastYdOf(kind);
        spec.arm = Ms(Tune::kTrapArmMs);
        spec.grace = Ms(Tune::kTrapGraceMs);
        spec.life = Ms(0);              // until sprung or removed
        spec.pct = BlastPctOf(kind, _heroic);
        spec.tankPct = spec.pct;
        spec.school = kind == TrapKind::Freezing ? SPELL_SCHOOL_FROST : SPELL_SCHOOL_FIRE;
        spec.spellId = HitSpellOf(kind);
        spec.weakened = true;
        spec.drawBlast = true;
        spec.blastHotOnDetonate = true; // the drawn burst ring is a Decoy: bots avoid the trigger only
        spec.tag = kTagTrap;
        spec.blastTag = kTagTrapBurst;
        spec.dungeon = kLogDungeon;
        spec.boss = kKey;
        spec.name = TrapKindName(kind);
        spec.configureTrigger = [bounds = _bounds](MechanicRef& ref) { ref.Within(bounds); };
        std::weak_ptr<std::vector<Blast>> queue = _blasts;
        spec.onBlast = [queue](Creature*, uint32 id, Position const& at, GuidSet const& hit, bool tripped)
        {
            if (std::shared_ptr<std::vector<Blast>> q = queue.lock())
                q->push_back(Blast{ id, at, hit, tripped });
        };
        return spec;
    }

    // The mines' blasts: the object goes, the kind's after-effect lands (IR2-IR4).
    void DrainBlasts()
    {
        if (_blasts->empty())
            return;
        std::vector<Blast> blasts;
        blasts.swap(*_blasts);
        for (Blast const& blast : blasts)
        {
            auto it = _traps.find(blast.id);
            if (it == _traps.end())
                continue;
            TrapKind const kind = it->second.kind;
            RemoveObject(it->second.object);
            _traps.erase(it);
            ++_sprung;
            for (ObjectGuid const& guid : blast.hit)
            {
                Player* player = PlayerOf(guid);
                if (!player)
                    continue;
                switch (kind)
                {
                    case TrapKind::Immolation:
                        me->CastCustomSpell(SPELL_IMMOLATION_DOT, SPELLVALUE_BASE_POINT0,
                            int32(DungeonKit::RefFlatOn(me, player, Tune::kImmolationDotPct(_heroic))), player,
                            TRIGGERED_FULL_MASK);
                        break;
                    case TrapKind::Freezing:
                        _pending.push_back({ guid, SPELL_FREEZE, _clockMs + Tune::kControlDelayMs });
                        _pending.push_back({ guid, SPELL_FREEZE_SLOW, _clockMs + Tune::kControlDelayMs });
                        break;
                    case TrapKind::Explosive:
                        Push(player, blast.at);
                        break;
                }
            }
            if (kind == TrapKind::Explosive)
                Look(blast.at, SPELL_EXPLOSION_LOOK);
            Log("trap-sprung", Acore::StringFormat("kind={} hit={} tripped={} live={}", TrapKindName(kind),
                blast.hit.size(), blast.tripped ? 1 : 0, _mines.Count()));
        }
    }

    // IR4: 12 yd away from the trap, the landing on the floor (shortened, or none in a corner).
    void Push(Player* player, Position const& trap)
    {
        std::optional<Vec2> const land = PushSpot(XY(trap), DungeonKit::PlaneOf(player),
            Tune::kExplosivePushYd, frand(0.f, 2.f * DungeonKit::kPi));
        if (!land)
            return;
        DungeonKit::JumpTo(player, PosOf(*land, player->GetPositionZ()), Tune::kPushSpeedXY, Tune::kPushSpeedZ);
    }

    // IR6: an armed trap under Ferra's path since the last tick springs on her.
    void UpdateFerraOnTraps()
    {
        Creature* ferra = FindFerra(me);
        npc_ferra_rework* ai = FerraAI(ferra);
        if (!ferra || !ai || !ferra->IsAlive() || ai->Fallen())
        {
            _ferraLast.reset();
            return;
        }
        Vec2 const now = DungeonKit::PlaneOf(ferra);
        Vec2 const from = _ferraLast.value_or(now);
        _ferraLast = now;
        std::vector<uint32> ids;
        std::vector<TrapPoint> points;
        for (uint32 id : _mines.Ids())
        {
            std::optional<Position> const at = _mines.PositionOf(id);
            if (!at)
                continue;
            ids.push_back(id);
            points.push_back({ XY(*at), _mines.Armed(id) });
        }
        for (std::size_t i : TrapsOnPath(points, from, now))
            SpringOnFerra(ferra, ai, ids[i]);
    }

    void SpringOnFerra(Creature* ferra, npc_ferra_rework* ai, uint32 id)
    {
        auto it = _traps.find(id);
        TrapKind const kind = it != _traps.end() ? it->second.kind : TrapKind::Immolation;
        DropTrap(id);
        ++_ferraSprung;
        if (kind == TrapKind::Freezing)
        {
            bool const inLane = _lane != Lane::None;
            ai->Hold(Tune::kSpringHoldMs);
            if (inLane)
                AbortLane("ferra frozen");
        }
        else
        {
            uint32 const burn = std::min<uint32>(uint32(ferra->CountPctFromMaxHealth(Tune::kSpringBurnPct)),
                ferra->GetHealth() > 1 ? ferra->GetHealth() - 1 : 0);
            if (burn)
                Unit::DealDamage(me, ferra, burn, nullptr, DIRECT_DAMAGE, SPELL_SCHOOL_MASK_FIRE, nullptr, false);
            ferra->CastSpell(ferra, SPELL_FERRA_BURN, true);
            if (kind == TrapKind::Explosive)
                Look(ferra->GetPosition(), SPELL_EXPLOSION_LOOK);
        }
        ferra->AI()->Talk(EMOTE_TRAPPED);
        Log("trap-on-ferra", Acore::StringFormat("n={} kind={} ferra={:.1f}%", _ferraSprung, TrapKindName(kind),
            ferra->GetHealthPct()));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // IR5 Sic 'Em, IR10 Unleashed's charge
    // ----------------------------------------------------------------------------------------------------------------

    bool StartSicEm(Player* forced)
    {
        Creature* ferra = FindFerra(me);
        npc_ferra_rework* ai = FerraAI(ferra);
        if (!ferra || !ai || !FerraUp() || ai->GetMode() == npc_ferra_rework::Mode::Held)
            return false;
        Player* mark = forced ? forced : PickFight(ObjectGuid::Empty);
        if (!mark)
            return false;
        ++_sicEms;
        Talk(YELL_SIC_EM, mark);
        me->CastSpell(mark, SPELL_CONCUSSIVE, true);
        return StartLane(ferra, ai, mark, false);
    }

    void UpdateUnleashed()
    {
        if (_bond.Phase() != BondPhase::Unleashed || _lane != Lane::None || _clockMs < _unleashedDue)
            return;
        _unleashedDue = NextDue(_unleashedDue, Tune::kUnleashedEveryMs, _clockMs);
        Creature* ferra = FindFerra(me);
        npc_ferra_rework* ai = FerraAI(ferra);
        if (!ferra || !ai || !FerraUp() || ai->GetMode() == npc_ferra_rework::Mode::Held)
            return;
        Player* mark = PickFerraFight(ferra);
        if (mark)
            StartLane(ferra, ai, mark, true);
    }

    bool StartLane(Creature* ferra, npc_ferra_rework* ai, Player* mark, bool unleashed)
    {
        _laneUnleashed = unleashed;
        _laneMark = PosOf(DungeonKit::PlaneOf(mark), mark->GetPositionZ());
        _laneMarkName = mark->GetName();
        bool const tank = ferra->GetVictim() == mark;
        if (tank)
        {
            if (std::optional<Vec2> const land = LeapSpot(DungeonKit::PlaneOf(ferra), DungeonKit::PlaneOf(mark)))
            {
                ai->Leap(PosOf(*land, kFloorZ));
                _lane = Lane::Leap;
                _laneAt = _clockMs + Tune::kLeapMs;
                Log(unleashed ? "unleashed-leap" : "sic-em-leap", Acore::StringFormat("mark={} (her tank)",
                    _laneMarkName));
                return true;
            }
        }
        ai->Script();
        return ShowLane(ferra, ai);
    }

    bool ShowLane(Creature* ferra, npc_ferra_rework* ai)
    {
        uint32 const warn = _laneUnleashed ? Tune::kUnleashedLaneMs : Tune::kSicEmLaneMs;
        float const pct = _laneUnleashed ? Tune::kUnleashedPct(_heroic) : Tune::kSicEmPct(_heroic);
        Vec2 const from = DungeonKit::PlaneOf(ferra);
        Vec2 const end = LaneEnd(from, XY(_laneMark));
        DungeonKit::LineStrikeSpec spec;
        spec.width = Tune::kLaneWidthYd;
        spec.overrun = 0.f;             // LaneEnd already carried it 5 yd past the mark, clipped at the wall
        spec.warn = Ms(warn);
        spec.pct = pct;
        spec.tankPct = pct;
        spec.school = SPELL_SCHOOL_NORMAL;
        spec.spellId = _laneUnleashed ? SPELL_UNLEASHED_HIT : SPELL_SIC_EM_HIT;
        spec.weakened = true;
        spec.tag = _laneUnleashed ? kTagCharge : kTagSicEm;
        std::weak_ptr<std::vector<ObjectGuid>> queue = _knocked;
        spec.onHit = [queue](Unit* hit)
        {
            if (std::shared_ptr<std::vector<ObjectGuid>> q = queue.lock(); q && hit)
                q->push_back(hit->GetGUID());
        };
        Position const endAt = PosOf(end, kFloorZ);
        DungeonKit::LineStrikeResult const result = DungeonKit::LineStrike(me, ferra->GetPosition(), endAt, spec);
        if (!result.handle)
        {
            Log("lane-refused", _laneMarkName);
            _lane = Lane::None;
            ai->Free();
            return false;
        }
        _laneHandle = result.handle;
        _laneEnd = endAt;
        _lane = Lane::Warn;
        _laneAt = _clockMs + warn;
        ai->Face(endAt);
        Log(_laneUnleashed ? "unleashed-lane" : "sic-em", Acore::StringFormat("mark={} length={:.1f} pct={:.0f} "
            "warn={}ms", _laneMarkName, DungeonKit::Distance(from, end), pct, warn));
        return true;
    }

    void UpdateLane()
    {
        if (_lane == Lane::None)
            return;
        Creature* ferra = FindFerra(me);
        npc_ferra_rework* ai = FerraAI(ferra);
        if (!ferra || !ai || !FerraUp())
        {
            AbortLane("ferra is gone");
            return;
        }
        if (ai->GetMode() == npc_ferra_rework::Mode::Held)
        {
            AbortLane("ferra is held");
            return;
        }
        switch (_lane)
        {
            case Lane::Leap:
                if (_clockMs >= _laneAt)
                    ShowLane(ferra, ai);
                break;
            case Lane::Warn:
                if (_clockMs >= _laneAt)
                {
                    _lane = Lane::Charge;
                    _laneHandle = MechanicHandle();     // resolved now: the hit is the registry's
                    ai->Charge(_laneEnd);
                }
                break;
            case Lane::Charge:
                if (!ai->Charging())
                {
                    _lane = Lane::None;
                    ai->Free();
                }
                break;
            default:
                break;
        }
    }

    void AbortLane(char const* why)
    {
        if (_lane == Lane::None)
            return;
        if (_lane == Lane::Warn && _laneHandle)
            Mechanic::Cancel(me, _laneHandle);
        _laneHandle = MechanicHandle();
        _lane = Lane::None;
        if (npc_ferra_rework* ai = FerraAI(FindFerra(me)))
            ai->Free();
        Log("lane-stopped", why);
    }

    // The knockdown a tick after the lane's hit (K21), from Ferra while she stands.
    void UpdatePending()
    {
        for (ObjectGuid const& guid : *_knocked)
            _pending.push_back({ guid, SPELL_KNOCKDOWN, _clockMs + Tune::kControlDelayMs });
        _knocked->clear();
        if (_pending.empty())
            return;
        std::vector<Pending> later;
        for (Pending const& p : _pending)
        {
            if (_clockMs < p.dueMs)
            {
                later.push_back(p);
                continue;
            }
            if (Player* player = PlayerOf(p.guid))
                me->CastSpell(player, p.spell, true);
        }
        _pending.swap(later);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // IR7 Volley, IR8 Multi-Shot, IR9 Grief's barrage
    // ----------------------------------------------------------------------------------------------------------------

    bool StartVolley(Player* forced)
    {
        Player* target = forced ? forced : PickFight(ObjectGuid::Empty);
        if (!target)
            return false;
        Position const at = PosOf(DungeonKit::PlaneOf(target), target->GetPositionZ());
        if (me->CastSpell(target, SPELL_VOLLEY, false) != SPELL_CAST_OK)
        {
            Log("volley-refused", target->GetName());
            return false;
        }
        float const pct = Tune::kVolleyPct(_heroic);
        MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(at), Tune::kVolleyYd, Ms(Tune::kVolleyCastMs));
        ref.Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_ARCANE).Spell(SPELL_VOLLEY_HIT)
            .Persistent(Ms(Tune::kVolleyMs), Ms(Tune::kVolleyTickMs)).Within(_bounds).Tag(kTagVolley);
        _volleyHandle = ref.Handle();
        Track(_volleyHandle);
        _volleyBar = true;
        _volleyAt = at;
        _volleyLandAt = _clockMs + Tune::kVolleyCastMs;
        Log("volley", Acore::StringFormat("target={} pct={:.0f} circle={}", target->GetName(), pct,
            _volleyHandle ? 1 : 0));
        return true;
    }

    void CancelVolley(char const* why)
    {
        if (!_volleyHandle || _clockMs >= _volleyLandAt)
            return;
        Mechanic::Cancel(me, _volleyHandle);
        _volleyHandle = MechanicHandle();
        Log("volley-stopped", why);
    }

    void StartRain()
    {
        _rainUntil = _clockMs + Tune::kVolleyMs;
        _rainNext = _clockMs;
        if (TempSummon* stalker = me->SummonCreature(NPC_GALLERY_STALKER, _volleyAt, TEMPSUMMON_TIMED_DESPAWN,
            Tune::kVolleyMs + 1500))
            _rainStalker = stalker->GetGUID();
    }

    void UpdateRain()
    {
        if (!_rainUntil)
            return;
        if (_clockMs >= _rainUntil)
        {
            _rainUntil = 0;
            _rainStalker.Clear();
            return;
        }
        if (_clockMs < _rainNext)
            return;
        _rainNext += Tune::kVolleyTickMs;
        if (Creature* stalker = _rainStalker ? me->GetMap()->GetCreature(_rainStalker) : nullptr)
            stalker->CastSpell(stalker, SPELL_VOLLEY_LOOK, true);
    }

    void MultiShot()
    {
        GuidSet targets;
        if (Unit* victim = me->GetVictim())
            if (Player* tank = victim->ToPlayer(); CountsAsPlayer(tank))
                targets.insert(tank->GetGUID());
        DungeonKit::PickRule rule;
        rule.nonTank = true;
        rule.tankIfAlone = true;
        DungeonKit::ExcludeGuids(rule, targets);
        ExcludeOffFloor(me, rule);
        for (Player* player : DungeonKit::PickPlayers(me, rule, Tune::kMultiTargets - uint32(targets.size())))
            targets.insert(player->GetGUID());
        if (targets.empty())
            return;
        float const pct = Tune::kMultiPct(_heroic);
        Hit(targets, pct, SPELL_SCHOOL_ARCANE, SPELL_MULTI_SHOT_HIT);
        Log("multi-shot", Acore::StringFormat("hit={} pct={:.0f}", targets.size(), pct));
    }

    void UpdateGrief()
    {
        if (_bond.Phase() != BondPhase::Grief || _body.Fallen() || _clockMs < _griefDue)
            return;
        _griefDue = NextDue(_griefDue, Tune::kGriefMultiEveryMs, _clockMs);
        GuidSet all;
        for (Player* player : FightPlayers())
            all.insert(player->GetGUID());
        if (all.empty())
            return;
        float const pct = GriefMultiPct(_heroic, _griefN);
        if (GriefCeilingHit(_heroic, _griefN) && !_griefCeilingLogged)
        {
            _griefCeilingLogged = true;
            Log("grief-ceiling", Acore::StringFormat("pct={:.0f} (rule 48: technical)", pct));
        }
        Hit(all, pct, SPELL_SCHOOL_ARCANE, SPELL_MULTI_SHOT_HIT);
        Log("grief-barrage", Acore::StringFormat("n={} hit={} pct={:.1f}", _griefN, all.size(), pct));
        ++_griefN;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Upkeep (rule 25), boss data
    // ----------------------------------------------------------------------------------------------------------------

    void SetUnleashed(Creature* ferra, bool on)
    {
        if (!on)
        {
            ferra->RemoveAurasDueToSpell(SPELL_UNLEASHED);
            return;
        }
        CustomSpellValues values;
        values.AddSpellMod(SPELLVALUE_BASE_POINT0, Tune::kUnleashedDamagePct(_heroic));
        values.AddSpellMod(SPELLVALUE_BASE_POINT1, Tune::kUnleashedHastePct);
        ferra->CastCustomSpell(SPELL_UNLEASHED, values, ferra, TRIGGERED_FULL_MASK);
    }

    void Reassert(uint32 diff)
    {
        _reassertMs += diff;
        if (_reassertMs < Tune::kReassertMs)
            return;
        _reassertMs = 0;
        Creature* ferra = FindFerra(me);
        if (_bond.Phase() == BondPhase::Unleashed && ferra && FerraUp() && !ferra->HasAura(SPELL_UNLEASHED))
            SetUnleashed(ferra, true);
        if (_bond.Phase() == BondPhase::Grief && !_body.Fallen() && !me->HasAura(SPELL_GRIEF))
            me->CastSpell(me, SPELL_GRIEF, true);
        // F42: heroic below 35% both are leveled and evened.
        bool const due = BalanceDue(_heroic, _bond.Phase() == BondPhase::Together, me->GetHealthPct(),
            ferra ? ferra->GetHealthPct() : 100.f);
        if (due != _balanced)
        {
            _balanced = due;
            Describe();
            Log("balance", due ? "on" : "off");
        }
    }

    void Describe()
    {
        BossMechanics::Descriptor d;
        d.dispels.emplace_back(SPELL_CONCUSSIVE, 1);
        d.dispels.emplace_back(SPELL_IMMOLATION_DOT, 1);
        Creature* ferra = FindFerra(me);
        if (_balanced && ferra)
        {
            BossMechanics::KillTogetherSpec spec;
            spec.units = { me->GetGUID(), ferra->GetGUID() };
            spec.priority = Tune::kFerraPriority;
            spec.who = BossMechanics::Who::Dps;
            spec.levelPct = Tune::kBalanceLevelPct;
            spec.floorPct = 0.f;
            spec.evenPct = Tune::kBalanceEvenPct;
            spec.levelHoldPct = Tune::kBalanceLevelHoldPct;
            Mechanic::AddKillTogether(d, spec);
        }
        else
            d.targets.emplace_back(NPC_FERRA, Tune::kFerraPriority, BossMechanics::Who::Dps);
        Mechanic::Describe(me, std::move(d));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // `.dbtest diremaul illyanna`
    // ----------------------------------------------------------------------------------------------------------------

    enum class TestMechanic : uint8
    {
        Trap,
        SicEm,
        Volley,
        Multi,
        Fall,
        FerraFall,
        Raise,
    };

    std::string TestFire(TestMechanic mechanic, Player* who)
    {
        if (!me->IsEngaged() || _bond.Phase() == BondPhase::Idle)
            return "Illyanna must be in combat (the picks read her threat list).";
        Player* forced = CountsAsPlayer(who) ? who : nullptr;
        switch (mechanic)
        {
            case TestMechanic::Trap:
                if (_body.Fallen())
                    return "She is down (Unleashed): no traps.";
                ThrowTrap(forced);
                break;
            case TestMechanic::SicEm:
                if (_lane != Lane::None)
                    return "Ferra is in a lane already.";
                if (_bond.Phase() != BondPhase::Together)
                    return "Sic 'Em needs both standing.";
                if (!StartSicEm(forced))
                    return "Refused (Ferra is down or held, or no target).";
                break;
            case TestMechanic::Volley:
                if (_body.Fallen() || me->HasUnitState(UNIT_STATE_CASTING))
                    return "She is down or casting.";
                if (!StartVolley(forced))
                    return "The bar was refused.";
                break;
            case TestMechanic::Multi:
                if (_body.Fallen())
                    return "She is down.";
                MultiShot();
                break;
            case TestMechanic::Fall:
            {
                if (_body.Fallen())
                    return "She is down already.";
                if (!FerraUp())
                    return "Ferra is down: that would be her real death.";
                uint32 damage = me->GetHealth();
                _body.Intercept(me, damage);
                break;
            }
            case TestMechanic::FerraFall:
            {
                Creature* ferra = FindFerra(me);
                if (!ferra || !FerraUp())
                    return "Ferra is not standing.";
                Unit::DealDamage(who ? static_cast<Unit*>(who) : me, ferra, ferra->GetHealth(), nullptr,
                    DIRECT_DAMAGE, SPELL_SCHOOL_MASK_NORMAL, nullptr, false);
                break;
            }
            case TestMechanic::Raise:
                if (!_heroic)
                    return "No raise on normal.";
                if (!_bond.Split())
                    return "Nobody is down.";
                Raise(_bond.Down());
                break;
        }
        return {};
    }

    bool HeroicNumbers() const { return _heroic; }

    std::string TestState() const
    {
        return Acore::StringFormat("t={}s heroic={} hp={:.1f} phase={} falls={} raises={} window-left={}s traps={} "
            "armed={} thrown={} sprung={} on-ferra={} sic-em={} lane={} grief-n={} balanced={}", _clockMs / 1000,
            _heroic ? 1 : 0, me->GetHealthPct(), BondPhaseName(_bond.Phase()), _bond.Falls(), _bond.Raises(),
            _bond.Split() && _bond.WindowEndsMs() > _clockMs ? (_bond.WindowEndsMs() - _clockMs) / 1000 : 0,
            _mines.Count(), _mines.ArmedCount(), _throws, _sprung, _ferraSprung, _sicEms, uint32(_lane), _griefN,
            _balanced ? 1 : 0);
    }

    // Called by Ferra's evade: one wipe resets both.
    void EvadeFromFerra()
    {
        if (_evading || !me->IsAlive())
            return;
        if (me->IsEngaged() || _body.Fallen() || _bond.Phase() != BondPhase::Idle)
            EnterEvadeMode(EVADE_REASON_OTHER);
    }

    bool Up() const { return me->IsAlive() && !_body.Fallen(); }

private:
    void Log(char const* what, std::string const& detail) const
    {
        DungeonKit::LogMechanic(kLogDungeon, kKey, what, Acore::StringFormat("{} hp={:.1f} t={}", detail,
            me->GetHealthPct(), _clockMs / 1000));
    }

    bool FerraUp()
    {
        Creature* ferra = FindFerra(me);
        if (!ferra || !ferra->IsAlive())
            return false;
        npc_ferra_rework* ai = FerraAI(ferra);
        return !ai || !ai->Fallen();
    }

    Unit* Killer()
    {
        Creature* ferra = FindFerra(me);
        if (npc_ferra_rework* ai = FerraAI(ferra))
            if (Player* player = PlayerOf(ai->LastHitter()))
                return player;
        if (Player* player = PlayerOf(_lastHitter))
            return player;
        std::vector<Player*> const players = FightPlayers();
        return players.empty() ? nullptr : players.front();
    }

    Player* PlayerOf(ObjectGuid guid) const
    {
        Player* player = guid ? ObjectAccessor::GetPlayer(*me, guid) : nullptr;
        return CountsAsPlayer(player) && player->IsInMap(me) ? player : nullptr;
    }

    std::vector<Player*> FightPlayers() const
    {
        std::vector<Player*> out;
        for (ThreatReference const* ref : me->GetThreatMgr().GetUnsortedThreatList())
        {
            Unit* unit = ref->GetVictim();
            Player* player = unit ? unit->ToPlayer() : nullptr;
            if (CountsAsPlayer(player) && player->IsInMap(me)
                && _floor.Contains(DungeonKit::PlaneOf(player), player->GetPositionZ()))
                out.push_back(player);
        }
        return out;
    }

    // Rule 5: a random pick is a player on the gallery floor (FightPlayers' polygon and z band). Everyone on `owner`'s
    // threat list off it (the stairs, the hall below) is excluded, so no mark, trap or shot aims off the floor
    // (R-1-W m4).
    void ExcludeOffFloor(Creature* owner, DungeonKit::PickRule& rule) const
    {
        if (!owner)
            return;
        for (ThreatReference const* ref : owner->GetThreatMgr().GetUnsortedThreatList())
        {
            Unit* unit = ref->GetVictim();
            if (unit && !_floor.Contains(DungeonKit::PlaneOf(unit), unit->GetPositionZ()))
                rule.exclude.push_back(unit->GetGUID().GetRawValue());
        }
    }

    // Rule 46: the tank is a fair pick.
    Player* PickFight(ObjectGuid avoid) const
    {
        DungeonKit::PickRule rule;
        rule.nonTank = false;
        ExcludeOffFloor(me, rule);
        DungeonKit::PickRule anyone = rule;
        if (avoid)
            rule.exclude.push_back(avoid.GetRawValue());
        Creature* self = me;
        if (Player* player = DungeonKit::PickPlayer(self, rule))
            return player;
        return DungeonKit::PickPlayer(self, anyone);
    }

    // Unleashed: a random player of the fight, read from Ferra's threat list (Illyanna's lies on the floor).
    Player* PickFerraFight(Creature* ferra) const
    {
        DungeonKit::PickRule rule;
        rule.nonTank = false;
        ExcludeOffFloor(ferra, rule);
        if (Player* player = DungeonKit::PickPlayer(ferra, rule))
            return player;
        std::vector<Player*> const players = FightPlayers();
        return players.empty() ? nullptr : players[urand(0, uint32(players.size() - 1))];
    }

    bool PlayerInMelee() const
    {
        for (Player* player : FightPlayers())
            if (me->GetExactDist2d(player) <= Tune::kMeleeYd)
                return true;
        return false;
    }

    std::vector<TrapPoint> LivePoints() const
    {
        std::vector<TrapPoint> out;
        for (uint32 id : _mines.Ids())
            if (std::optional<Position> const at = _mines.PositionOf(id))
                out.push_back({ XY(*at), _mines.Armed(id) });
        return out;
    }

    void DropTrap(uint32 id)
    {
        _mines.Remove(me, id);
        auto it = _traps.find(id);
        if (it == _traps.end())
            return;
        RemoveObject(it->second.object);
        _traps.erase(it);
    }

    void RemoveObject(ObjectGuid guid)
    {
        if (GameObject* go = guid ? me->GetMap()->GetGameObject(guid) : nullptr)
            go->Delete();
    }

    void Look(Position const& at, uint32 spell)
    {
        if (TempSummon* stalker = me->SummonCreature(NPC_GALLERY_STALKER, at, TEMPSUMMON_TIMED_DESPAWN,
            kStalkerLifeMs))
            stalker->CastSpell(stalker, spell, true);
    }

    void Hit(GuidSet const& targets, float pct, uint8 school, uint32 spell)
    {
        DungeonKit::RegistryHitSpec spec;
        spec.pct = pct;
        spec.tankPct = pct;
        spec.school = school;
        spec.spellId = spell;
        spec.weakened = false;
        spec.tag = kTagHit;
        Track(DungeonKit::RegistryHit(me, targets, spec));
    }

    void Track(MechanicHandle handle)
    {
        if (!handle)
            return;
        _live.push_back(handle);
        if (_live.size() > 64)      // the oldest hits resolved long ago
            _live.erase(_live.begin(), _live.begin() + 32);
    }

    void RestoreFerra()
    {
        Creature* ferra = FindFerra(me);
        if (!ferra)
            return;
        if (!ferra->IsAlive())
        {
            // R-1-W m6 (designer question 1, default): she returns for the next pull, but a copy respawned after a
            // death carries no loot, so a wipe never lets her be looted twice. Respawn keeps the loot mode.
            ferra->Respawn(true);
            ferra->SetLootMode(0);
            Log("ferra-respawn", "loot=none (died this lockout)");
        }
        else if (ferra->IsEngaged() && ferra->IsAIEnabled)
            ferra->AI()->EnterEvadeMode();
        else if (ferra->IsAIEnabled)
            ferra->AI()->Reset();
        if (ferra->IsAlive())
        {
            ferra->SetFullHealth();
            ferra->RemoveAurasDueToSpell(SPELL_UNLEASHED);
        }
    }

    void Cleanup()
    {
        for (MechanicHandle const& handle : _live)
            Mechanic::Cancel(me, handle);
        _live.clear();
        if (_laneHandle)
            Mechanic::Cancel(me, _laneHandle);
        _laneHandle = MechanicHandle();
        _volleyHandle = MechanicHandle();
        _mines.Clear(me);
        for (auto const& [id, trap] : _traps)
            RemoveObject(trap.object);
        _traps.clear();
        _blasts->clear();
        _knocked->clear();
        _pending.clear();
        _arena.Reset();
        me->RemoveAurasDueToSpell(SPELL_GRIEF);
        if (instance)
            for (uint32 spell : { uint32(SPELL_IMMOLATION_DOT), uint32(SPELL_FREEZE_SLOW), uint32(SPELL_CONCUSSIVE) })
                instance->DoRemoveAurasDueToSpellOnPlayers(spell);
        if (Creature* ferra = FindFerra(me))
            if (npc_ferra_rework* ai = FerraAI(ferra))
                ai->Free();
        _bond.Stop();
        _lane = Lane::None;
        _ferraLast.reset();
        _lastHitter.Clear();
        _rainStalker.Clear();
        _clockMs = 0;
        _trapDue = 0;
        _sicEmDue = 0;
        _volleyDue = 0;
        _multiDue = 0;
        _shootDue = 0;
        _griefDue = 0;
        _unleashedDue = 0;
        _laneAt = 0;
        _volleyLandAt = 0;
        _rainUntil = 0;
        _rainNext = 0;
        _reassertMs = 0;
        _throws = 0;
        _sprung = 0;
        _ferraSprung = 0;
        _sicEms = 0;
        _griefN = 0;
        _volleyBar = false;
        _balanced = false;
        _ferraDown = false;
        _selfDown = false;
        _ceilingLogged = false;
        _griefCeilingLogged = false;
    }

    DungeonKit::ArenaGuard _arena;
    DungeonKit::Arena _floor;
    BossMechanics::SpotBounds _bounds;
    DungeonKit::HeldBody _body;
    DungeonKit::TwoRingMines _mines;
    Bond _bond;
    std::map<uint32, Trap> _traps;
    std::shared_ptr<std::vector<Blast>> _blasts = std::make_shared<std::vector<Blast>>();
    std::shared_ptr<std::vector<ObjectGuid>> _knocked = std::make_shared<std::vector<ObjectGuid>>();
    std::vector<Pending> _pending;
    std::vector<MechanicHandle> _live;
    MechanicHandle _laneHandle;
    MechanicHandle _volleyHandle;
    Lane _lane = Lane::None;
    Position _laneMark;
    Position _laneEnd;
    std::string _laneMarkName;
    bool _laneUnleashed = false;
    Position _volleyAt;
    ObjectGuid _rainStalker;
    ObjectGuid _lastHitter;
    std::optional<Vec2> _ferraLast;
    uint64 _clockMs = 0;
    uint64 _trapDue = 0;
    uint64 _sicEmDue = 0;
    uint64 _volleyDue = 0;
    uint64 _multiDue = 0;
    uint64 _shootDue = 0;
    uint64 _griefDue = 0;
    uint64 _unleashedDue = 0;
    uint64 _laneAt = 0;
    uint64 _volleyLandAt = 0;
    uint64 _rainUntil = 0;
    uint64 _rainNext = 0;
    uint32 _reassertMs = 0;
    uint32 _throws = 0;
    uint32 _sprung = 0;
    uint32 _ferraSprung = 0;
    uint32 _sicEms = 0;
    uint32 _griefN = 0;
    bool _heroic = false;
    bool _volleyBar = false;
    bool _balanced = false;
    bool _ferraDown = false;
    bool _selfDown = false;
    bool _evading = false;
    bool _ceilingLogged = false;
    bool _griefCeilingLogged = false;
};

namespace
{
    boss_illyanna_ravenoak_rework* IllyannaAI(Creature* boss)
    {
        return boss && boss->IsAIEnabled ? dynamic_cast<boss_illyanna_ravenoak_rework*>(boss->AI()) : nullptr;
    }

    bool IllyannaUp(Creature* from)
    {
        Creature* boss = FindIllyanna(from);
        if (!boss || !boss->IsAlive())
            return false;
        boss_illyanna_ravenoak_rework* ai = IllyannaAI(boss);
        return !ai || ai->Up();
    }

    void IllyannaEvade(Creature* from)
    {
        if (boss_illyanna_ravenoak_rework* ai = IllyannaAI(FindIllyanna(from)))
            ai->EvadeFromFerra();
    }

    boss_illyanna_ravenoak_rework* FindIllyannaAI(ChatHandler* handler)
    {
        Creature* boss = DireMaulTest::FindBoss(handler, NPC_ILLYANNA);
        if (!boss)
            return nullptr;
        boss_illyanna_ravenoak_rework* ai = IllyannaAI(boss);
        if (!ai)
            handler->SendErrorMessage("{}",
                "Illyanna is not running boss_illyanna_ravenoak_rework (check the ScriptName).");
        return ai;
    }

    bool Fire(ChatHandler* handler, boss_illyanna_ravenoak_rework::TestMechanic mechanic, char const* what)
    {
        boss_illyanna_ravenoak_rework* ai = FindIllyannaAI(handler);
        if (!ai)
            return false;
        Player* who = handler->GetSession() ? handler->getSelectedPlayerOrSelf() : nullptr;
        std::string const error = ai->TestFire(mechanic, who);
        if (!error.empty())
        {
            handler->SendErrorMessage("{}", error);
            return false;
        }
        handler->PSendSysMessage("Illyanna: {} fired ({}).", what, ai->HeroicNumbers() ? "heroic numbers"
            : "normal numbers");
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return DireMaulTest::ShowBossInfo(handler, NPC_ILLYANNA, BOSS_ILLYANNA);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_illyanna_ravenoak_rework* ai = FindIllyannaAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("Illyanna: {}", ai->TestState());
        return true;
    }

    bool HandleTrap(ChatHandler* handler)
    {
        return Fire(handler, boss_illyanna_ravenoak_rework::TestMechanic::Trap,
            "a trap (IR1-IR4: thrown near the selected player, else a random one; a random kind)");
    }

    bool HandleSicEm(ChatHandler* handler)
    {
        return Fire(handler, boss_illyanna_ravenoak_rework::TestMechanic::SicEm,
            "Sic 'Em (IR5: the selected player marked, else a random one)");
    }

    bool HandleVolley(ChatHandler* handler)
    {
        return Fire(handler, boss_illyanna_ravenoak_rework::TestMechanic::Volley,
            "Volley (IR7: the 2 s bar, the 8 yd rain at the selected player's spot)");
    }

    bool HandleMulti(ChatHandler* handler)
    {
        return Fire(handler, boss_illyanna_ravenoak_rework::TestMechanic::Multi,
            "Multi-Shot (IR8: her target and 2 more)");
    }

    bool HandleFall(ChatHandler* handler)
    {
        return Fire(handler, boss_illyanna_ravenoak_rework::TestMechanic::Fall,
            "her fall (IR10: Ferra Unleashed; heroic: the 18 s window)");
    }

    bool HandleFerraFall(ChatHandler* handler)
    {
        return Fire(handler, boss_illyanna_ravenoak_rework::TestMechanic::FerraFall,
            "Ferra's fall (IR9: Grief; normal: her real death)");
    }

    bool HandleRaise(ChatHandler* handler)
    {
        return Fire(handler, boss_illyanna_ravenoak_rework::TestMechanic::Raise,
            "the raise (IR11 heroic: the window ends now)");
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",      HandleInfo,      SEC_GAMEMASTER, Console::No },
            { "state",     HandleState,     SEC_GAMEMASTER, Console::No },
            { "trap",      HandleTrap,      SEC_GAMEMASTER, Console::No },
            { "sicem",     HandleSicEm,     SEC_GAMEMASTER, Console::No },
            { "volley",    HandleVolley,    SEC_GAMEMASTER, Console::No },
            { "multi",     HandleMulti,     SEC_GAMEMASTER, Console::No },
            { "fall",      HandleFall,      SEC_GAMEMASTER, Console::No },
            { "ferrafall", HandleFerraFall, SEC_GAMEMASTER, Console::No },
            { "raise",     HandleRaise,     SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_illyanna_ravenoak_rework()
{
    RegisterDungeonReworkCreatureAI(boss_illyanna_ravenoak_rework, DireMaulRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_ferra_rework, DireMaulRework::kInstanceScriptName);
    DireMaulTest::RegisterBoss("illyanna", TestCommands());
}
