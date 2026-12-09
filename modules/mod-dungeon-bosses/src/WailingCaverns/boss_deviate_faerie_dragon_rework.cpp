/*
 * mod-dungeon-bosses, Wailing Caverns D6: the Deviate Faerie Dragon (5912), the 15% rare, "Phase Shift". Build spec
 * docs/dungeons/wailing-caverns-rework.md "Deviate Faerie Dragon (rare)" (FD1, FD2; S:1203-1258); handoff section
 * 3.5 D6 digest, 3.6, 3.8, section 7 #15 A and #21 A, section 10. A shallow boss (ruling 4): two mechanics, a plain
 * tank and spank between them. Replaces SmartAI 5912 (its one row, the 85% despawn at AI init, is dropped by WP-S0's
 * rev): the roll is the instance's (DATA_RARE_ROLL, rolled once per instance and saved); his Reset() and respawn read
 * it and send him away when it is absent, and the instance's watch backs that up. He never rolls. Bound by
 * apps/dbc-tools source/npcs/wailing_caverns/deviate_faerie_dragon.py. Pure rules: DeviateFaerieDragonLogic.h.
 *
 *   FD1 Phase Shift   at 10 s, then every 15 s (heroic 10 s) from the last one's start: he vanishes (unselectable,
 *                     unattackable, hidden, his threat kept) and a 6 yd circle marks where he returns, a floor-
 *                     validated uniform pick within 25 yd of where he stood (rule 82: the whole circle on floor, the
 *                     room's polygon and z band, his own floor height; the NAVMESH disc is 52% floor). Two seconds
 *                     later he appears there with a burst: 20% (heroic 50%) and Weakened to everyone in the circle,
 *                     the tank included.
 *   FD2 Dream Mist    as soon as he has reappeared he turns to a random player (the tank included; not the last one
 *                     while anyone else stands) and breathes: a 2 s bar, a 60 degree cone 25 yd long fixed at his
 *                     spot, 30% (heroic 60%) and Weakened to everyone inside. Heroic: the mist hangs in the cone 5 s,
 *                     20% a second (Weakened once a player), a fog look in the cone's middle. Then he goes back to the
 *                     tank (the next update's UpdateVictim chases).
 *
 * Boss data: no kill order, interrupt list or dispel list; the registry's Zone (circle) and Zone (cone) are the bots'.
 * Every timer runs on the AI's own clock; one beat at a time (rule 11). No text lines (the spec has none). Every firing
 * logs one INFO line "wailing-caverns-build dragon <mechanic> ... hp=<pct> t=<s>"; `.dbtest wailing dragon
 * info|state|shift|mist` fires one on demand. Mirrored stock code (AGENTS.md credit rule): none; the vanish follows
 * this repo's Deadmines Pilot VanCleef (flags and visibility), the roll hold the Stockade's Bruegal.
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DeviateFaerieDragonLogic.h"
#include "DungeonKit.h"
#include "DungeonKitFields.h"
#include "InstanceScript.h"
#include "Map.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Random.h"
#include "ScriptedCreature.h"
#include "SpellInfo.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "ThreatManager.h"
#include "WailingCavernsKit.h"
#include "WailingCavernsRework.h"
#include "WailingCavernsTestCommand.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include <optional>
#include <string>
#include <vector>

using namespace Acore::ChatCommands;
using namespace WailingCavernsRework;
using namespace WailingCavernsDragon;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;
using DungeonKit::IsHeroicMap;
using DungeonKit::Vec2;

namespace
{
    char constexpr kKey[] = "dragon";

    Milliseconds Ms(uint64 ms)
    {
        return Milliseconds(ms);
    }
}

struct boss_deviate_faerie_dragon_rework : public BossAI
{
    explicit boss_deviate_faerie_dragon_rework(Creature* creature)
        : BossAI(creature, BOSS_FAERIE_DRAGON), _arena(FaerieDragonArena(), LeashOptions(kKey))
    {
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Encounter
    // ----------------------------------------------------------------------------------------------------------------

    void Reset() override
    {
        _Reset();
        Cleanup();
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
        HoldAbsentRoll();           // after _Reset: its KillAllEvents cancels a despawn queued before it (K53)
    }

    // The saved roll is the instance's (s7 #15 A): an absent one keeps him away until his slot is DONE. The instance
    // despawns him at his create (a queued event _Reset cancels on his first update) and its watch backs this up; this
    // queues it again from Reset(), which also runs when he respawns (CreatureAI::JustRespawned calls Reset).
    void HoldAbsentRoll()
    {
        if (!instance || !me->IsInWorld())
            return;
        if (!DespawnForRoll(instance->GetData(DATA_RARE_ROLL), SlotState(instance, BOSS_FAERIE_DRAGON), me->IsAlive(),
            me->IsInCombat()))
            return;
        DungeonKit::LogMechanic(kLogDungeon, kKey, "roll", "absent (despawned at reset)");
        me->DespawnOrUnsummon(Milliseconds(kRareDespawnDelayMs));
    }

    void JustEngagedWith(Unit* who) override
    {
        BossAI::JustEngagedWith(who);
        if (!me->IsEngaged())
            return;     // BossAI evaded

        Cleanup();      // a `.dbtest` firing out of combat may have left something behind
        _heroic = IsHeroicMap(me);
        BossMechanics::EncounterOptions options;
        options.bossStateId = BOSS_FAERIE_DRAGON;
        Mechanic::BeginEncounter(me, options);
        _arena.Engage(me);
        MeasureFloor();
        _clock.Arm(_clockMs);
        OnBossPull(me, kKey);
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        Cleanup();
        BossAI::EnterEvadeMode(why);
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustDied(Unit* killer) override
    {
        Log("death", Acore::StringFormat("shifts={} mists={} lingers={} fallbacks={} killer={}", _shifts, _mists,
            _lingers, _fallbacks, killer ? killer->GetName() : "none"));
        Cleanup();      // a corpse is visible and selectable
        BossAI::JustDied(killer);
    }

    // A hit while he is away or breathing must not start a chase (the engine's AttackStart in Unit::Attack would).
    void AttackStart(Unit* who) override
    {
        if (_clock.Busy())
            return;
        BossAI::AttackStart(who);
    }

    // FD2's bar was stopped (it is not kickable, but a stun-like state or a death can end it): its cone goes with it.
    void OnSpellFailed(SpellInfo const* spell) override
    {
        if (!spell || spell->Id != SPELL_DREAM_MIST_CAST || _clock.stage != Stage::Windup)
            return;
        Log("mist-stopped", "the bar ended early: the cone is cancelled");
        if (_mist)
            Mechanic::Cancel(me, _mist);
        _mist = MechanicHandle();
        ReleaseToMelee();
    }

    void UpdateAI(uint32 diff) override
    {
        WailingCavernsRework::NoAssist(me);     // rule 29, LESSONS L1: every tick, before UpdateVictim
        _clockMs += diff;
        // Away or breathing: his own stage runs before any victim work (VanCleef's vanish pattern); the threat is kept.
        switch (_clock.stage)
        {
            case Stage::Vanished:
                if (_clock.ReappearDue(_clockMs))
                    Reappear();
                return;
            case Stage::Turning:
                StartWindup();
                return;
            case Stage::Windup:
                if (_clock.WindupDone(_clockMs))
                    ReleaseToMelee();
                return;
            case Stage::Idle:
                break;
        }
        if (!UpdateVictim())
            return;
        if (!_arena.Update(me, diff))
            return;     // off his arena, or nobody on it for 10 s: evading
        DrainLinger();
        if (_clock.ShiftDue(_clockMs))
        {
            StartShift();
            return;
        }
        if (me->HasUnitState(UNIT_STATE_CASTING))
            return;
        DoMeleeAttackIfReady();
    }

    void JustSummoned(Creature* summon) override
    {
        // Not BossAI's: the fog's stalker is no fighter and must not be zoned into the fight.
        summons.Summon(summon);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // FD1 Phase Shift
    // ----------------------------------------------------------------------------------------------------------------

    // The floor under him and the height he keeps over it (a flier's hover, none for a walker): measured at the pull.
    void MeasureFloor()
    {
        float const z = me->GetPositionZ();
        float const h = me->GetMapHeight(me->GetPositionX(), me->GetPositionY(), z + Tune::kProbeUpYd);
        bool const floor = h > INVALID_HEIGHT + 1.f && std::fabs(h - z) <= Tune::kFloorBandYd + Tune::kHoverMaxYd;
        _floorZ = floor ? h : z;
        _hover = floor ? HoverOver(z, h) : 0.f;
    }

    // The floor at `p` on his floor: his height band, the room's hull and its z band (rule 82).
    std::optional<float> FloorAt(Vec2 p) const
    {
        float const h = me->GetMapHeight(p.x, p.y, _floorZ + Tune::kProbeUpYd);
        if (h <= INVALID_HEIGHT + 1.f || std::fabs(h - _floorZ) > Tune::kFloorBandYd)
            return std::nullopt;
        if (!_arena.GetArena().Contains(p, h))
            return std::nullopt;
        return h;
    }

    // Where he comes back: the pure uniform pick, each candidate also tried against the navmesh from where he stands
    // (Map::CanReachPositionAndGetValidCoords, as the kit's PickFloorSpot's `reachable`), at most kReachTries picks;
    // then where he stands, which is floor by construction and inside the 25 yd. That fallback is logged (rule 82).
    Position PickShiftSpot()
    {
        Vec2 const from = DungeonKit::PlaneOf(me);
        std::vector<Vec2> const fixed{ from };
        auto rand01 = [] { return frand(0.f, 1.f); };
        auto floor = [this](Vec2 p) { return FloorAt(p); };
        for (uint32 attempt = 0; attempt < Tune::kReachTries; ++attempt)
        {
            std::optional<DungeonKit::FloorSpot> const spot = PickReappear(from, rand01, floor, fixed);
            if (!spot)
                break;
            if (IsFallbackSpot(from, spot->p))
                break;      // nothing else had room: the fixed spot came back
            float x = spot->p.x;
            float y = spot->p.y;
            float z = spot->z;
            if (me->GetMap()->CanReachPositionAndGetValidCoords(me, x, y, z)
                && DungeonKit::Distance(spot->p, Vec2{ x, y }) <= 1.f && std::fabs(z - spot->z) <= Tune::kFloorBandYd)
                return Position(spot->p.x, spot->p.y, spot->z, 0.f);
            ++_unreachable;
        }
        return FallbackSpot("no floor with room found within the 25 yd");
    }

    // Where he stands (his floor, no hover): the shift lands on him.
    Position FallbackSpot(char const* why)
    {
        ++_fallbacks;
        Position const out(me->GetPositionX(), me->GetPositionY(), _floorZ, 0.f);
        Log("fallback", Acore::StringFormat("{} -> ({:.1f}, {:.1f}, {:.1f})", why, out.GetPositionX(),
            out.GetPositionY(), out.GetPositionZ()));
        return out;
    }

    // He vanishes now and the circle is marked where he returns. `forced`: a `.dbtest` spot (nullptr: picked).
    void StartShift()
    {
        Position const spot = PickShiftSpot();
        float const pct = Tune::kShiftPct(_heroic);
        MechanicRef circle = Mechanic::Circle(me, spot, Tune::kShiftRadiusYd, Ms(Tune::kShiftWarnMs));
        circle.Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_ARCANE).Spell(SPELL_PHASE_SHIFT_HIT).Weakened()
            .Within(FloorBounds(BOSS_FAERIE_DRAGON)).Tag(TAG_PHASE_SHIFT);
        _shiftCircle = circle.Handle();
        _shiftSpot = spot;
        me->CastSpell(me, SPELL_PHASE_SHIFT, true);     // the blink out
        Vanish();
        _clock.BeginShift(_clockMs, _heroic);
        ++_shifts;
        Log("shift", Acore::StringFormat("n={} to=({:.1f}, {:.1f}, {:.1f}) from=({:.1f}, {:.1f}) away={:.1f}yd "
            "pct={:.0f} circle={}", _shifts, spot.GetPositionX(), spot.GetPositionY(), spot.GetPositionZ(),
            me->GetPositionX(), me->GetPositionY(), me->GetExactDist2d(&spot), pct, _shiftCircle ? 1 : 0));
    }

    // Untargetable for the 2 s, threat kept (VanCleef's vanish; script state, not a stun aura: his immunity set
    // strips those, rule 15 item 7).
    void Vanish()
    {
        me->InterruptNonMeleeSpells(false);
        me->AttackStop();
        me->StopMoving();
        me->GetMotionMaster()->Clear();
        me->GetMotionMaster()->MoveIdle();
        me->SetUnitFlag(UnitFlags(UNIT_FLAG_NOT_SELECTABLE | UNIT_FLAG_NON_ATTACKABLE));
        me->SetVisible(false);
        _vanished = true;
    }

    // Undo only what Vanish did.
    void EndVanish()
    {
        if (!_vanished)
            return;
        _vanished = false;
        me->RemoveUnitFlag(UnitFlags(UNIT_FLAG_NOT_SELECTABLE | UNIT_FLAG_NON_ATTACKABLE));
        me->SetVisible(true);
    }

    // The 2 s are up: he is at the circle, with the burst (the circle's hit is the registry's, at the same moment).
    void Reappear()
    {
        Position const at(_shiftSpot.GetPositionX(), _shiftSpot.GetPositionY(), _shiftSpot.GetPositionZ() + _hover,
            me->GetOrientation());
        me->NearTeleportTo(at.GetPositionX(), at.GetPositionY(), at.GetPositionZ(), at.GetOrientation());
        EndVanish();
        me->CastSpell(me, SPELL_PHASE_SHIFT, true);     // the blink in
        _clock.Reappeared();
        _shiftCircle = MechanicHandle();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // FD2 Dream Mist
    // ----------------------------------------------------------------------------------------------------------------

    // A random player of the fight (the tank included), not the last one aimed at while anyone else qualifies.
    Player* PickBreathTarget() const
    {
        DungeonKit::PickRule rule = RandomPlayerRule();
        if (_lastTarget)
            rule.exclude.push_back(_lastTarget.GetRawValue());
        Creature* self = me;
        if (Player* player = DungeonKit::PickPlayer(self, rule))
            return player;
        return DungeonKit::PickPlayer(self, RandomPlayerRule());
    }

    // The tick after he reappeared (rule 11: no facing in the tick of a move): face a player and start the bar and
    // the cone. A refused bar tries again in 1 s (rule 15), at most kGiveUpMs; nobody to aim at skips the breath.
    void StartWindup()
    {
        if (_mistFirstTryMs == 0)
            _mistFirstTryMs = _clockMs;
        if (_clockMs < _mistNextTryMs)
            return;
        Player* target = PickBreathTarget();
        if (!target)
        {
            Log("mist-skipped", "nobody to aim at");
            ReleaseToMelee();
            return;
        }
        me->StopMoving();
        me->SetFacingToObject(target);
        float const facing = me->GetAbsoluteAngle(target);
        SpellCastResult const result = me->CastSpell(me, SPELL_DREAM_MIST_CAST, false);
        if (result != SPELL_CAST_OK)
        {
            Log("mist-refused", Acore::StringFormat("result={}", uint32(result)));
            if (_clockMs >= _mistFirstTryMs + Tune::kGiveUpMs)
            {
                Log("mist-skipped", "the bar was refused for 3 s");
                ReleaseToMelee();
                return;
            }
            _mistNextTryMs = _clockMs + Tune::kRetryMs;
            return;
        }
        Position const apex(me->GetPositionX(), me->GetPositionY(), me->GetPositionZ() - _hover, facing);
        float const pct = Tune::kMistPct(_heroic);
        BossMechanics::ZoneSpec const shape = BossMechanics::Shapes::Cone(BossMechanics::Anchor(apex),
            Tune::kMistAngleDeg, Tune::kMistLengthYd);
        MechanicRef cone = Mechanic::Zone(me, shape, Ms(Tune::kMistWarnMs));
        cone.Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_NATURE).Spell(SPELL_DREAM_MIST_HIT).Weakened()
            .Within(FloorBounds(BOSS_FAERIE_DRAGON)).Tag(TAG_DREAM_MIST)
            .OnResolve(OnDragon([](boss_deviate_faerie_dragon_rework& ai, BossMechanics::ResolveResult const& result)
            {
                ai.MistLands(result);
            }));
        _mist = cone.Handle();
        _mistApex = apex;
        _lastTarget = target->GetGUID();
        _mistFirstTryMs = 0;
        _mistNextTryMs = 0;
        _clock.BeginWindup(_clockMs);
        ++_mists;
        Log("mist", Acore::StringFormat("n={} target={} tank={} facing={:.2f} pct={:.0f} cone={}", _mists,
            target->GetName(), IsTankOf(target) ? 1 : 0, facing, pct, _mist ? 1 : 0));
    }

    // The unit his threat list last picked: the tank, even while he is away (no victim then).
    bool IsTankOf(Player const* player) const
    {
        Unit const* top = me->GetThreatMgr().GetLastVictim();
        return top && top == player;
    }

    // The registry resolved the cone (its callback: queue, never register here, rule 11). Heroic: the mist stays.
    void MistLands(BossMechanics::ResolveResult const& result)
    {
        _mist = MechanicHandle();
        if (result.fizzled)
            return;
        Log("mist-lands", Acore::StringFormat("hits={}", result.hits.size()));
        if (_heroic)
            _lingerPending = true;
    }

    // Heroic: the mist hangs in the cone 5 s at 20% a second, the same marked ground; a fog look in its middle.
    void DrainLinger()
    {
        if (!_lingerPending)
            return;
        _lingerPending = false;
        if (!me->IsAlive())
            return;
        BossMechanics::ZoneSpec const shape = BossMechanics::Shapes::Cone(BossMechanics::Anchor(_mistApex),
            Tune::kMistAngleDeg, Tune::kMistLengthYd);
        MechanicRef hang = Mechanic::Zone(me, shape, Ms(Tune::kLingerTickMs));
        hang.Persistent(Ms(Tune::kLingerMs), Ms(Tune::kLingerTickMs)).Damage(Tune::kLingerPct)
            .TankDamage(Tune::kLingerPct).School(SPELL_SCHOOL_NATURE).Spell(SPELL_DREAM_MIST_HIT)
            .WeakenedOncePerPlayer().Within(FloorBounds(BOSS_FAERIE_DRAGON)).Tag(TAG_DREAM_MIST_HANG).NoFillTimer();
        Track(hang.Handle());
        Vec2 const mid = ConeMiddle(Vec2{ _mistApex.GetPositionX(), _mistApex.GetPositionY() },
            _mistApex.GetOrientation());
        if (TempSummon* fog = me->SummonCreature(NPC_DREAM_MIST_STALKER, mid.x, mid.y, _mistApex.GetPositionZ(),
            _mistApex.GetOrientation(), TEMPSUMMON_TIMED_DESPAWN, Tune::kFogLifeMs))
            fog->CastSpell(fog, SPELL_DREAM_MIST_FOG, true);
        ++_lingers;
        Log("mist-hangs", Acore::StringFormat("ticks={} pct={:.0f} each", Tune::kLingerTicks, Tune::kLingerPct));
    }

    // Back to the tank: the next update's UpdateVictim chases.
    void ReleaseToMelee()
    {
        _clock.Release();
        _mist = MechanicHandle();
        _mistFirstTryMs = 0;
        _mistNextTryMs = 0;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // `.dbtest wailing dragon` entry points
    // ----------------------------------------------------------------------------------------------------------------

    enum class TestMechanic : uint8
    {
        Shift,
        Mist,
    };

    std::string TestFire(TestMechanic mechanic)
    {
        if (!me->IsEngaged())
            return "The dragon must be in combat (the picks read his threat list).";
        if (_clock.Busy())
            return "He is mid shift or mid breath already.";
        switch (mechanic)
        {
            case TestMechanic::Shift:
                StartShift();
                break;
            case TestMechanic::Mist:
                _clock.Reappeared();    // as if he had just come back: the breath starts on the spot
                StartWindup();
                break;
        }
        return {};
    }

    bool HeroicNumbers() const { return _heroic; }

    std::string TestState() const
    {
        return Acore::StringFormat("t={}s heroic={} hp={:.1f} stage={} shifts={} mists={} lingers={} fallbacks={} "
            "unreachable={} next-shift={}s floor={:.2f} hover={:.2f}", _clockMs / 1000, _heroic ? 1 : 0,
            me->GetHealthPct(), uint32(_clock.stage), _shifts, _mists, _lingers, _fallbacks, _unreachable,
            _clock.shiftDue > _clockMs ? (_clock.shiftDue - _clockMs) / 1000 : 0, _floorZ, _hover);
    }

private:
    void Log(char const* what, std::string const& detail) const
    {
        DungeonKit::LogMechanic(kLogDungeon, kKey, what, Acore::StringFormat("{} hp={:.1f} t={}", detail,
            me->GetHealthPct(), _clockMs / 1000));
    }

    // Runs `fn(ai, result)` on this boss when the registry calls back, if he is still there. Captures the map and the
    // guid only (a lambda the registry keeps must not hold a Unit*).
    template <typename Fn>
    std::function<void(BossMechanics::ResolveResult const&)> OnDragon(Fn fn)
    {
        Map* map = me->GetMap();
        ObjectGuid const guid = me->GetGUID();
        return [map, guid, fn](BossMechanics::ResolveResult const& result)
        {
            if (boss_deviate_faerie_dragon_rework* ai = From(map, guid))
                fn(*ai, result);
        };
    }

    static boss_deviate_faerie_dragon_rework* From(Map* map, ObjectGuid guid)
    {
        if (!map)
            return nullptr;
        Creature* boss = map->GetCreature(guid);
        if (!boss || !boss->IsAIEnabled)
            return nullptr;
        return dynamic_cast<boss_deviate_faerie_dragon_rework*>(boss->AI());
    }

    void Track(MechanicHandle handle)
    {
        if (!handle)
            return;
        _live.push_back(handle);
        if (_live.size() > 32)      // the oldest ones lapsed long ago
            _live.erase(_live.begin(), _live.begin() + 16);
    }

    // RB-1: every flag, shape, unit, latch and clock of a pull, in one place (reset, evade, death, a new pull).
    void Cleanup()
    {
        for (MechanicHandle const& handle : { _shiftCircle, _mist })
            if (handle)
                Mechanic::Cancel(me, handle);
        for (MechanicHandle const& handle : _live)
            Mechanic::Cancel(me, handle);
        _live.clear();
        _shiftCircle = MechanicHandle();
        _mist = MechanicHandle();
        EndVanish();
        summons.DespawnAll();
        _clock.Disarm();
        _clockMs = 0;
        _mistFirstTryMs = 0;
        _mistNextTryMs = 0;
        _lingerPending = false;
        _lastTarget.Clear();
        _shifts = 0;
        _mists = 0;
        _lingers = 0;
        _fallbacks = 0;
        _unreachable = 0;
        _arena.Reset();
    }

    DungeonKit::ArenaGuard _arena;
    Clock _clock;
    MechanicHandle _shiftCircle;
    MechanicHandle _mist;
    std::vector<MechanicHandle> _live;
    Position _shiftSpot;
    Position _mistApex;
    ObjectGuid _lastTarget;
    uint64 _clockMs = 0;            // ms since the pull: every timer of the fight
    uint64 _mistFirstTryMs = 0;
    uint64 _mistNextTryMs = 0;
    float _floorZ = 0.f;
    float _hover = 0.f;
    uint32 _shifts = 0;
    uint32 _mists = 0;
    uint32 _lingers = 0;
    uint32 _fallbacks = 0;
    uint32 _unreachable = 0;
    bool _heroic = false;
    bool _vanished = false;
    bool _lingerPending = false;
};

namespace
{
    boss_deviate_faerie_dragon_rework* FindDragonAI(ChatHandler* handler)
    {
        Creature* boss = WailingCavernsTest::FindBoss(handler, NPC_FAERIE_DRAGON);
        if (!boss)
            return nullptr;
        auto* ai = boss->IsAIEnabled ? dynamic_cast<boss_deviate_faerie_dragon_rework*>(boss->AI()) : nullptr;
        if (!ai)
            handler->SendErrorMessage("{}", "The dragon is not running boss_deviate_faerie_dragon_rework (check the "
                "ScriptName, or `.dbtest wailing spawn dragon`).");
        return ai;
    }

    bool Fire(ChatHandler* handler, boss_deviate_faerie_dragon_rework::TestMechanic mechanic, char const* what)
    {
        boss_deviate_faerie_dragon_rework* ai = FindDragonAI(handler);
        if (!ai)
            return false;
        std::string const error = ai->TestFire(mechanic);
        if (!error.empty())
        {
            handler->SendErrorMessage("{}", error);
            return false;
        }
        handler->PSendSysMessage("Dragon: {} fired ({}).", what, ai->HeroicNumbers() ? "heroic numbers"
            : "normal numbers");
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return WailingCavernsTest::ShowBossInfo(handler, NPC_FAERIE_DRAGON, BOSS_FAERIE_DRAGON);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_deviate_faerie_dragon_rework* ai = FindDragonAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("Dragon: {}", ai->TestState());
        return true;
    }

    bool HandleShift(ChatHandler* handler)
    {
        return Fire(handler, boss_deviate_faerie_dragon_rework::TestMechanic::Shift,
            "Phase Shift (FD1: he vanishes, a 6 yd circle marks his return 2 s later; the breath follows)");
    }

    bool HandleMist(ChatHandler* handler)
    {
        return Fire(handler, boss_deviate_faerie_dragon_rework::TestMechanic::Mist,
            "Dream Mist (FD2: a random player, a 2 s bar and a 60 degree cone; heroic: it hangs 5 s)");
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",  HandleInfo,  SEC_GAMEMASTER, Console::No },
            { "state", HandleState, SEC_GAMEMASTER, Console::No },
            { "shift", HandleShift, SEC_GAMEMASTER, Console::No },
            { "mist",  HandleMist,  SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_deviate_faerie_dragon_rework()
{
    RegisterDungeonReworkCreatureAI(boss_deviate_faerie_dragon_rework, WailingCavernsRework::kInstanceScriptName);
    WailingCavernsTest::RegisterBoss("dragon", TestCommands());
}
