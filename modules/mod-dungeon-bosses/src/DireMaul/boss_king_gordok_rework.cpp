/*
 * mod-dungeon-bosses, Dire Maul D15: King Gordok (11501) with Cho'Rush the Observer (14324), "The Tag Team" (hub
 * rulings 92-100, 108, 110, 111, 116). Build spec docs/dungeons/dire-maul-3-north.md "King Gordok" (KG1-KG13, HM2-HM5,
 * HM9, Build spec 1640-1710) and the favor frame (north doc 45-84); handoff section 3.5 D15 digest, 3.6, 3.7, 3.8,
 * section 7 #8, #17, #26 and section 10. Bound by apps/dbc-tools source/npcs/dire_maul/king_gordok.py (SmartAI off on
 * both; this WP's rev drops the King's nine SmartAI rows, Cho'Rush's twenty-one and his three action lists). Pure
 * rules: GordokLogic.h. The hard mode package's hooks: GordokFight.h (D15H, gordok_hard_mode.cpp, Da Court).
 *
 *   KG1  Teamwork: the King's Energy bar, 0 to 100 (mirrored as SPELL_TEAMWORK stacks). +20 for each finished move of
 *        either ogre (his Charge and Stomp, each set-up cast Cho'Rush finishes); nothing for a stopped cast; frozen in
 *        a tag team and while Cho'Rush is knocked out. At 100: the tag team of Cho'Rush's form (heroic: his pair).
 *   KG2  Berserker Charge at 6 s, then every 20 s: a 2 s mark on a random player (the tank included), the 6 yd lane him
 *        to the mark (the mark spared, the bots aim it off the group), he charges to the mark. 50% / 70%.
 *   KG3  War Stomp at 16 s, then every 20 s: a 3 s bar, 10 yd on him. 60% / 80%.
 *   KG4  Mortal Strike (stock 15708) on the tank, 5-7 s, then every 9-14 s.
 *   KG5-KG7 Cho'Rush's set-up casts, one every 7 s, 2 s and kickable, at a random player: Lightning Totem (a totem at
 *        their feet zapping the nearest player for 10% / 15% every 3 s), Flamestrike (6 yd, 50% / 70%, then a patch
 *        burning 20% / 30% a second), Shadow Word: Pain (15% / 20% every 3 s, Magic). Heroic: the pair's two forms in
 *        turn (KG11).
 *   KG8-KG10 the tag team: both yell, the boss emote, a 4 s bar, then 5 beats 2.5 s apart (heroic 6, +1 each time, 2 s
 *        apart, the pair's two sequences interwoven), a player a beat in turn, 60% / 80% a beat, one hit a player a
 *        beat (SPELL_BEAT_STRUCK rider and exclusion). Thunder Stomp: he leaps at the player, 10 yd where they stood;
 *        every totem carries 8 yd on each stomp beat, then jumps beside a random player (its next circle shows at
 *        once). Burning Path: the lane through the player 20 yd on, he charges it; a 6 yd Flamestrike under every
 *        player (1.5 s); the patches go off (10 yd) on alternate path beats. No One Spared: the lane to the player and
 *        a 10 yd Cleave cone behind them (the player spared), he charges, Rend on the player (4% / 6% a second, 10 s;
 *        heroic doubled on a Pained player); a Pained player bursts 8 yd (30% / 50%). The pieces are used up at the
 *        end; the bar empties; Cho'Rush turns to his next form (heroic: the next pair).
 *   KG12 Bloodlust: a tag team that hit anyone: Cho'Rush casts it on the King (30% / 50% attack speed, 15 s, Magic).
 *   KG13 Knocked out: Cho'Rush at zero is down 15 s (no casts, the bar frozen), then up at full health; the King +20% /
 *        +25% damage a knock-out for the rest of the fight.
 *   Death (stock results kept): Cho'Rush's surrender line, friendly (faction 35) and seated at home; Mizzle summoned;
 *   the instance writes data 3 = 3, Cho'Rush's credit (row 367), and on Da Court slot 17 and the tribute chest.
 *   The hard mode pull (GordokFight.h): 460,000, Cho'Rush the judge, the King's rotation at HM values, his gained
 *   moves.
 *
 * Every hit he deals is multiplied by KingDamageMult (the anger, and Kreeg's Sloshed stacks 218023: D11's request).
 * Every firing logs one INFO line "dire-maul-build gordok <mechanic> ... hp=<pct> t=<s>"; `.dbtest diremaul gordok
 * info|state|charge|stomp|setup|tagteam|knockout|triple|aftershock|whirl|leap|gain` fires one on demand.
 *
 * Cooldown API sites: none (every timer is the fight's own clock).
 * Mirrored code (AGENTS.md credit rule): none from another core; the stock fight was SmartAI rows (11501 rows 0-8,
 * 14324 rows 0-21) whose death results are kept. Structure after this build's D9 (boss_immolthar_rework.cpp) and D10.
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DireMaulKit.h"
#include "DireMaulRework.h"
#include "DireMaulTestCommand.h"
#include "DungeonKit.h"
#include "DungeonKitRaidUnits.h"
#include "GordokFight.h"
#include "GordokLogic.h"
#include "InstanceScript.h"
#include "Map.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Random.h"
#include "ScriptedCreature.h"
#include "Spell.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "ThreatManager.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <optional>
#include <random>
#include <string>
#include <vector>

using namespace Acore::ChatCommands;
using namespace DireMaulRework;
using namespace DireMaulGordok;
using BossMechanics::Anchor;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;

namespace
{
    char constexpr kKey[] = "gordok";
    uint8 constexpr kSchoolPhysical = 0;    // SPELL_SCHOOL_NORMAL
    uint8 constexpr kSchoolFire = 2;
    uint8 constexpr kSchoolNature = 3;
    uint8 constexpr kSchoolShadow = 5;
    uint8 constexpr kSchoolArcane = 6;
    float constexpr kJumpSpeedXY = 25.f;
    float constexpr kJumpSpeedZ = 10.f;
    float constexpr kChargeSpeed = 42.f;
    float constexpr kLaneStartSlackYd = 2.f;     // farther than this from a lane's start at its charge: set back
    uint32 constexpr kStandStateSit = 1;    // UNIT_STAND_STATE_SIT (stock row 20: Set Bytes1 1)
    uint32 constexpr kOogFactionCheckMs = 5000;
    uint32 constexpr kLookStalkerMs = 3000;
    float constexpr kMizzleSearchYd = 150.f;    // his summon spot to the throne end of his path: about 115 yd

    Milliseconds Ms(uint64 ms)
    {
        return Milliseconds(ms);
    }

    bool CountsAsPlayer(Player const* player)
    {
        return player && player->IsInWorld() && player->IsAlive() && !player->IsGameMaster();
    }

    std::mt19937& Rng()
    {
        static thread_local std::mt19937 rng{ std::random_device{}() };
        return rng;
    }

    std::size_t RandIndex(std::size_t n)
    {
        return n ? std::uniform_int_distribution<std::size_t>(0, n - 1)(Rng()) : 0;
    }

    float RandRange(float lo, float hi)
    {
        return std::uniform_real_distribution<float>(lo, hi)(Rng());
    }

    // The vmap floor under (x, y) near `nearZ` (rule 51), else `nearZ`.
    float GroundZ(WorldObject const* o, float x, float y, float nearZ)
    {
        if (!o || !o->GetMap())
            return nearZ;
        float const z = o->GetMap()->GetHeight(o->GetPhaseMask(), x, y, nearZ + 3.f, true, 8.f);
        return z > INVALID_HEIGHT + 1.f && std::fabs(z - nearZ) <= 8.f ? z : nearZ;
    }

    Position Spot(WorldObject const* o, Vec2 p, float nearZ, float o2 = 0.f)
    {
        return Position(p.x, p.y, GroundZ(o, p.x, p.y, nearZ), o2);
    }

    void SetCreatureHealth(Creature* creature, uint32 health)
    {
        if (!creature || !health || !creature->IsAlive())
            return;
        creature->SetCreateHealth(health);
        creature->SetStatFlatModifier(UNIT_MOD_HEALTH, BASE_VALUE, static_cast<float>(health));
        creature->UpdateMaxHealth();
        creature->SetHealth(creature->GetMaxHealth());
    }

    DungeonKit::Arena HallArena()
    {
        return DungeonKit::Arena(DungeonKit::ArenaRegion::Circle(kHallCenter, kHallRadiusYd, kHallZMin, kHallZMax));
    }

    GordokHardModeFactory& Factory()
    {
        static GordokHardModeFactory factory;
        return factory;
    }

    // One hit a player a beat (KG8-KG11): every beat shape rides the marker and skips its bearers.
    BossMechanics::Eligibility BeatEligible(std::vector<uint32> extra = {})
    {
        BossMechanics::Eligibility e;
        e.excludeAuras = { SPELL_BEAT_STRUCK };
        for (uint32 a : extra)
            e.excludeAuras.push_back(a);
        return e;
    }
}

BossMechanics::SpotBounds DireMaulGordok::GordokFloorBounds()
{
    BossMechanics::SpotBounds bounds;
    bounds.Circle(Position(kHallCenter.x, kHallCenter.y, kHallFloorZ, 0.f), kHallRadiusYd - 1.f, kHallZMin, kHallZMax);
    return bounds;
}

BossMechanics::SpotBounds DireMaulGordok::GordokCircleBounds()
{
    BossMechanics::SpotBounds bounds;
    bounds.Circle(Position(kCircleCenter.x, kCircleCenter.y, kCircleZ, 0.f), kCircleBotBoundYd, kHallZMin, kHallZMax);
    return bounds;
}

// ---------------------------------------------------------------------------------------------------------------------
// Lightning Totem (301730): rooted, never swings; the King zaps for it, jumps it and despawns it.
// ---------------------------------------------------------------------------------------------------------------------
struct npc_dm_gordok_lightning_totem : public ScriptedAI
{
    explicit npc_dm_gordok_lightning_totem(Creature* creature) : ScriptedAI(creature) { }

    void Reset() override
    {
        me->SetReactState(REACT_PASSIVE);
        me->SetControlled(true, UNIT_STATE_ROOT);
    }

    void AttackStart(Unit* /*who*/) override { }
    void MoveInLineOfSight(Unit* /*who*/) override { }
    void EnterEvadeMode(EvadeReason /*why*/) override { }

    void UpdateAI(uint32 /*diff*/) override
    {
        DireMaulRework::NoAssist(me);   // rule 29: every boss add, every tick
    }
};

struct boss_king_gordok_rework : public BossAI, public GordokFight
{
private:
    // A Charge lane (KG2, HM2, HM3): registered at `registerAt`, fired at `fireAt`.
    struct ChargeRec
    {
        ObjectGuid target;
        uint64 registerAt = 0;
        uint64 fireAt = 0;
        bool registered = false;
        bool fromRotation = false;
        uint32 tag = TAG_CHARGE;
        MechanicHandle lane;
        Position spot;
    };

    // A Stomp's or a leap's landing look (and the bar's Teamwork).
    struct StompRec
    {
        bool active = false;
        uint64 landAt = 0;
        bool fromRotation = false;
    };

    struct WhirlRec
    {
        bool active = false;
        Position at;
        float base = 0.f;
        uint32 step = 0;
        uint64 nextAt = 0;              // the next step's registration (the last one's resolve: the end)
        std::vector<MechanicHandle> cones;  // the latest step's cones (the only ones not yet resolved)
    };

    struct SetUpRec
    {
        bool active = false;
        uint32 spell = 0;
        Form form = Form::Shaman;
        ObjectGuid target;
        Position spot;
        MechanicHandle circle;
        uint64 startedAt = 0;
        bool done = false;              // his OnSpellCast (finished)
        bool stopped = false;           // his OnSpellFailed (kicked, stunned, silenced)
    };

    struct TotemRec
    {
        ObjectGuid guid;
        uint64 zapDue = 0;
        MechanicHandle next;            // its circle for the next stomp beat
    };

    struct PatchRec
    {
        ObjectGuid stalker;
        Position at;
        MechanicHandle zone;
    };

    struct BeatRec
    {
        bool active = false;
        uint32 beat = 0;
        Form form = Form::Shaman;
        ObjectGuid target;
        Position spot;
        Position end;
        Position from;                  // where the lane was drawn from (No One Spared, Burning Path)
        bool pained = false;
        bool bursts = false;
        uint64 resolveAt = 0;
        uint64 flameAt = 0;             // Burning Path: the Flamestrikes under everyone
        bool flamesDone = true;
    };

    struct TagTeamRec
    {
        bool active = false;
        uint32 index = 0;
        uint32 beats = 0;
        uint32 next = 0;                // the next beat to register
        uint32 pathBeats = 0;
        Form form = Form::Shaman;       // normal: the form; heroic: the pair's first
        uint32 pair = 0;
        uint64 start = 0;
        std::vector<ObjectGuid> order;
        MechanicHandle spread;
        BeatRec pending;
    };

public:
    explicit boss_king_gordok_rework(Creature* creature)
        : BossAI(creature, BOSS_GORDOK), _arena(HallArena(), LeashOptions(kKey)),
          _beatHits(std::make_shared<std::vector<ObjectGuid>>())
    {
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Encounter
    // ----------------------------------------------------------------------------------------------------------------

    void Reset() override
    {
        _Reset();
        Cleanup(false);
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustEngagedWith(Unit* who) override
    {
        BossAI::JustEngagedWith(who);   // _JustEngagedWith(who) inside (upstream #27693)
        if (!me->IsEngaged())
            return;     // BossAI evaded

        Cleanup(false);     // a `.dbtest` firing out of combat may have left something behind
        _heroic = DungeonKit::IsHeroicMap(me);
        _hardMode = _heroic && IsHardModePull(instance, SECTION_NORTH);
        _tier = TierFor(_heroic, _hardMode);
        SetCreatureHealth(me, Tune::kKingHealth(_tier));
        _bounds = _hardMode ? GordokCircleBounds() : GordokFloorBounds();
        BossMechanics::EncounterOptions options;
        options.bossStateId = BOSS_GORDOK;
        Mechanic::BeginEncounter(me, options);
        _arena.Engage(me);
        _engaged = true;

        _moveDue = Tune::kFirstMoveMs;
        _strikeDue = urand(Tune::kStrikeFirstMinMs, Tune::kStrikeFirstMaxMs);
        if (_hardMode)
            StartJudge();
        else
            StartTagTeamFight();

        if (_hardMode)
        {
            _hm = CreateGordokHardMode(*this);
            if (!_hm)
                Log("hardmode-missing", GordokHardModeRegistered() ? "the package opted out"
                    : "no package registered");
        }
        if (_hm)
        {
            _hm->OnEngage(*this);
            _hmLatch.Arm(_hm->HealthThresholds());
        }
        Describe();
        Talk(SAY_KING_AGGRO);
        if (_hardMode)
            ChoRushSay(YELL_CHORUSH_COURT);
        OnBossPull(me, kKey, _hardMode);
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        Cleanup(false);
        BossAI::EnterEvadeMode(why);
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustDied(Unit* killer) override
    {
        Log("death", Acore::StringFormat("tier={} tag-teams={} knockouts={} setups={} kicked={} charges={} stomps={} "
            "bloodlusts={} gained={} killer={}", TierName(_tier), _tagTeams, _knockouts, _setUps, _kicked, _charges,
            _stomps, _bloodlusts, _gained, killer ? killer->GetName() : "none"));
        Cleanup(true);
        BossAI::JustDied(killer);   // slot 14 DONE: the instance writes data 3 = 3, the credit, slot 17 and the chests
        // Stock row 7 (type 8, manual despawn): Mizzle the Crafty, outside the summon list so nothing despawns him.
        _mizzle = true;
        me->SummonCreature(NPC_MIZZLE, kMizzleX, kMizzleY, kMizzleZ, kMizzleO, TEMPSUMMON_MANUAL_DESPAWN);
        _mizzle = false;
    }

    void JustSummoned(Creature* summon) override
    {
        if (_mizzle || summon->GetEntry() == NPC_MIZZLE)
            return;
        summons.Summon(summon);
        if (!_quietSummon && me->IsEngaged() && summon->GetEntry() == NPC_LIGHTNING_TOTEM)
            DoZoneInCombat(summon);
    }

    void SummonedCreatureDies(Creature* summon, Unit* /*killer*/) override
    {
        if (summon->GetEntry() != NPC_LIGHTNING_TOTEM)
            return;
        for (auto it = _totems.begin(); it != _totems.end(); ++it)
            if (it->guid == summon->GetGUID())
            {
                if (it->next)
                    Mechanic::Cancel(me, it->next);    // a dead totem is a circle that never comes
                _totems.erase(it);
                ++_totemsKilled;
                Log("totem-killed", Acore::StringFormat("left={}", _totems.size()));
                break;
            }
        summons.Despawn(summon);
    }

    void DamageTaken(Unit* attacker, uint32& damage, DamageEffectType type, SpellSchoolMask mask) override
    {
        BossAI::DamageTaken(attacker, damage, type, mask);
        if (!_targetable)
            damage = 0;     // ruling 110: nothing reaches him in a round (a DoT already on him included)
    }

    void UpdateAI(uint32 diff) override
    {
        DireMaulRework::NoAssist(me);   // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (!me->IsEngaged())
            return;
        if (!UpdateVictim())
            return;
        _now += diff;
        if (!_arena.Update(me, diff))
            return;     // off his hall, or nobody in it for 10 s: evading

        UpdateCharges();
        UpdateStomp();
        UpdateWhirl();
        if (!_hardMode)
        {
            UpdateKnockout();
            UpdateSetUp();
            UpdateTotems();
            UpdateTagTeam();
        }
        UpdateRotation();
        UpdateStrike();
        if (_bar.Active())
            _bar.Reassert(me);
        if (_hm)
            _hm->OnUpdate(*this, diff);
        if (_hm)
            for (float t : _hmLatch.Crossed(me->GetHealthPct()))
                _hm->OnHealthPct(*this, t);
        if (!_meleeOn || me->HasUnitState(UNIT_STATE_CASTING) || _whirl.active)
            return;
        DoMeleeAttackIfReady();
    }

    bool Engaged() const { return _engaged; }

    // ----------------------------------------------------------------------------------------------------------------
    // GordokFight (GordokFight.h)
    // ----------------------------------------------------------------------------------------------------------------

    Creature* Boss() override { return me; }
    InstanceScript* Instance() override { return instance; }
    bool Heroic() const override { return _heroic; }
    bool HardMode() const override { return _hardMode; }
    Tier FightTier() const override { return _tier; }
    uint64 ClockMs() const override { return _now; }

    std::vector<Player*> FightPlayers() override
    {
        std::vector<Player*> out;
        for (auto const& ref : me->GetMap()->GetPlayers())
        {
            Player* player = ref.GetSource();
            if (CountsAsPlayer(player) && InHall(DungeonKit::PlaneOf(player), player->GetPositionZ()))
                out.push_back(player);
        }
        return out;
    }

    Creature* ChoRush() override
    {
        if (!instance)
            return nullptr;
        Creature* c = me->GetMap()->GetCreature(instance->GetGuidData(kGuidChoRush));
        return c && c->IsInWorld() ? c : nullptr;
    }

    bool ChoRushSay(uint8 group, WorldObject const* target = nullptr) override
    {
        Creature* cho = ChoRush();
        if (!cho || !cho->IsAIEnabled)
            return false;
        cho->AI()->Talk(group, target);
        return true;
    }

    Position CircleCenter() const override
    {
        return Position(kCircleCenter.x, kCircleCenter.y, GroundZ(me, kCircleCenter.x, kCircleCenter.y, kCircleZ), 0.f);
    }

    float CircleRadius() const override { return kCircleRadiusYd; }

    uint32 KingMove(uint32 move, std::vector<ObjectGuid> const& targets = {}) override
    {
        return RunMove(move, targets, false);
    }

    bool GainMove(uint32 move, bool quiet = false) override
    {
        if (!Gainable(move) || Gained(move))
            return false;
        _gainedBits |= MoveBit(KingMoveId(move));
        ++_gained;
        if (!quiet)
            Talk(YELL_KING_LEARN);
        Log("gain", Acore::StringFormat("move={} gained={}", kKingMoveNames[move], _gained));
        return true;
    }

    bool Gained(uint32 move) const override
    {
        return move < KING_MOVE_COUNT && (_gainedBits & MoveBit(KingMoveId(move)));
    }

    void HoldKing(bool hold) override
    {
        if (_held == hold)
            return;
        _held = hold;
        // R-1-GK M-1: a Royal Whirl outlasts the round's 5 s call (6.5 s); the hold ends it so it never runs into
        // the round (rooted under the beat-1 leap, cones on top of the round's beats).
        if (hold && _whirl.active)
            EndWhirl("hold");
        if (!hold && _moveDue < _now + Tune::kResumeAfterHoldMs)
            _moveDue = _now + Tune::kResumeAfterHoldMs;
        Log("hold", hold ? "on" : "off");
    }

    bool KingHeld() const override { return _held; }

    void SetMortalStrike(bool on) override
    {
        if (_strikeOn == on)
            return;
        _strikeOn = on;
        if (on && _strikeDue < _now)
            _strikeDue = _now + urand(Tune::kStrikeFirstMinMs, Tune::kStrikeFirstMaxMs);
    }

    void SetMelee(bool on) override { _meleeOn = on; }

    void SetKingTargetable(bool targetable) override
    {
        if (_targetable == targetable)
            return;
        _targetable = targetable;
        if (targetable)
            me->RemoveUnitFlag(UnitFlags(UNIT_FLAG_NOT_SELECTABLE | UNIT_FLAG_NON_ATTACKABLE));
        else
            me->SetUnitFlag(UnitFlags(UNIT_FLAG_NOT_SELECTABLE | UNIT_FLAG_NON_ATTACKABLE));
        Log("targetable", targetable ? "1" : "0");
    }

    bool KingTargetable() const override { return _targetable; }

    void SetExtraDamagePct(float pct) override
    {
        _extraPct = std::clamp(pct, 0.f, float(Tune::kAngerCeilingPct));
        ApplyAnger();
    }

    float KingDamageMult() const override
    {
        return DireMaulGordok::KingDamageMult(AngerPct(_knockouts, _heroic, _extraPct),
            me->GetAuraCount(kSlosheds));
    }

    Creature* Summon(uint32 entry, Position const& at, uint32 despawnMs = 0) override
    {
        if (!_engaged)
            return nullptr;
        _quietSummon = true;
        Creature* c = despawnMs ? me->SummonCreature(entry, at, TEMPSUMMON_TIMED_DESPAWN, despawnMs)
            : me->SummonCreature(entry, at, TEMPSUMMON_MANUAL_DESPAWN);
        _quietSummon = false;
        return c;
    }

    void Track(MechanicHandle handle) override
    {
        if (handle)
            _tracked.push_back(handle);
    }

    void RefreshDescriptors() override
    {
        Describe();
    }

    uint32 RefFlatOn(Unit const* target, float pct) override
    {
        return DungeonKit::RefFlatOn(me, target, pct);
    }

    void Say(uint8 group, WorldObject const* target = nullptr) override
    {
        Talk(group, target);
    }

    void Log(char const* mechanic, std::string const& detail = {}) override
    {
        DungeonKit::LogMechanic(kLogDungeon, kKey, mechanic, Acore::StringFormat("{}{}hp={:.1f} t={}", detail,
            detail.empty() ? "" : " ", me->GetHealthPct(), _now / 1000));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Cho'Rush (his helper AI forwards here)
    // ----------------------------------------------------------------------------------------------------------------

    // He was pulled first: the King joins.
    void ChoRushEngaged(Unit* who)
    {
        if (!me->IsAlive() || me->IsEngaged() || !who)
            return;
        AttackStart(who);
    }

    void ChoRushDamaged(Creature* cho, uint32& damage)
    {
        if (!_engaged)
        {
            // R-1-GK N-1: before the King's engage has run (the knock-out guard arms at the tag team's start) he never
            // dies: a lethal blow leaves him at 1 health.
            if (damage >= cho->GetHealth())
                damage = cho->GetHealth() > 1 ? cho->GetHealth() - 1 : 0;
            return;
        }
        if (_hardMode)
        {
            damage = 0;
            return;
        }
        if (_koActive)
        {
            damage = 0;     // KG13: down is down
            return;
        }
        _koGuard.Intercept(cho, damage, [this]() { _koPending = true; });
    }

    // Inside his spell's own processing: only noted here, handled on the King's next tick.
    void ChoRushCastDone(SpellInfo const* spell)
    {
        if (_setUp.active && spell && spell->Id == _setUp.spell)
            _setUp.done = true;
    }

    void ChoRushCastStopped(SpellInfo const* spell)
    {
        if (_setUp.active && spell && spell->Id == _setUp.spell && !_setUp.done)
            _setUp.stopped = true;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // `.dbtest diremaul gordok` entry points
    // ----------------------------------------------------------------------------------------------------------------

    enum class TestMechanic : uint8
    {
        Charge,
        Stomp,
        SetUp,
        TagTeam,
        Knockout,
        Triple,
        Aftershock,
        Whirl,
        Leap,
        Gain,
    };

    std::string TestFire(TestMechanic mechanic)
    {
        if (!me->IsEngaged() || !_engaged)
            return "King Gordok must be in combat (the picks read the fight's players).";
        switch (mechanic)
        {
            case TestMechanic::Charge:
                return RunMove(KING_MOVE_CHARGE, {}, false) ? std::string() : "The Charge was refused.";
            case TestMechanic::Stomp:
                return RunMove(KING_MOVE_STOMP, {}, false) ? std::string() : "War Stomp was refused (casting?).";
            case TestMechanic::SetUp:
                if (_hardMode)
                    return "No set-up casts on a hard mode pull.";
                if (_setUp.active)
                    return "A set-up cast is running.";
                return StartSetUp() ? std::string() : "The set-up cast was refused.";
            case TestMechanic::TagTeam:
                if (_hardMode)
                    return "No tag team on a hard mode pull.";
                if (_tag.active)
                    return "A tag team is running.";
                return StartTagTeam() ? std::string() : "No tag team (nobody in the hall).";
            case TestMechanic::Knockout:
                if (_hardMode)
                    return "Cho'Rush is the judge on a hard mode pull.";
                if (_koActive)
                    return "Cho'Rush is down already.";
                _koPending = true;
                return {};
            case TestMechanic::Triple:
                return RunMove(KING_MOVE_TRIPLE_CHARGE, {}, false) ? std::string() : "Triple Charge was refused.";
            case TestMechanic::Aftershock:
                return RunMove(KING_MOVE_AFTERSHOCK, {}, false) ? std::string() : "Aftershock was refused.";
            case TestMechanic::Whirl:
                return RunMove(KING_MOVE_ROYAL_WHIRL, {}, false) ? std::string() : "Royal Whirl was refused.";
            case TestMechanic::Leap:
                return RunMove(KING_MOVE_LEAP_STOMP, {}, false) ? std::string() : "The leap was refused.";
            case TestMechanic::Gain:
                for (uint32 m : { uint32(KING_MOVE_TRIPLE_CHARGE), uint32(KING_MOVE_AFTERSHOCK),
                    uint32(KING_MOVE_ROYAL_WHIRL) })
                    if (GainMove(m, false))
                        return {};
                return "Every move is gained.";
        }
        return {};
    }

    std::string TestState() const
    {
        return Acore::StringFormat("t={}s tier={} hp={:.1f} teamwork={} form={} pair={} tag={} beat={}/{} "
            "tag-teams={} totems={} patches={} ko={} knockouts={} anger={:.0f}% mult={:.2f} held={} strike={} melee={} "
            "targetable={} gained={} next-move={}s{}", _now / 1000, TierName(_tier), me->GetHealthPct(),
            _bar.Active() ? _bar.Value() : 0, kFormNames[Index(_form)], _pair, _tag.active ? 1 : 0, _tag.next,
            _tag.beats, _tagTeams, _totems.size(), _patches.size(), _koActive ? 1 : 0, _knockouts,
            AngerPct(_knockouts, _heroic, _extraPct), KingDamageMult(), _held ? 1 : 0, _strikeOn ? 1 : 0,
            _meleeOn ? 1 : 0, _targetable ? 1 : 0, _gainedBits, _moveDue > _now ? (_moveDue - _now) / 1000 : 0,
            _hm ? " hm=" + _hm->Describe() : std::string());
    }

    bool HeroicNumbers() const { return _heroic; }

private:
    static uint32 constexpr kSlosheds = 218023;     // DireMaulKreeg::SPELL_SLOSHED (KreegLogic.h; D11's request)

    float Pct(float base) const
    {
        return base * KingDamageMult();
    }

    MechanicRef& Hit(MechanicRef& ref, float pct, uint8 school, uint32 spell)
    {
        return ref.Damage(pct).TankDamage(pct).School(school).Spell(spell);
    }

    // A beat's shape: the hit, the one-hit rule, the Bloodlust count.
    MechanicRef& Beat(MechanicRef& ref, float pct, uint8 school, uint32 spell, std::vector<uint32> extraExclude = {})
    {
        std::shared_ptr<std::vector<ObjectGuid>> hits = _beatHits;
        Hit(ref, pct, school, spell).Rider(SPELL_BEAT_STRUCK).Eligible(BeatEligible(std::move(extraExclude)))
            .OnHit([hits](Unit* hit)
            {
                if (hit && hit->IsPlayer())
                    hits->push_back(hit->GetGUID());
            });
        return ref.Within(_bounds);
    }

    Player* RandomPlayer(std::vector<ObjectGuid> const& avoid = {})
    {
        std::vector<Player*> players = FightPlayers();
        std::vector<Player*> pool;
        for (Player* p : players)
            if (std::find(avoid.begin(), avoid.end(), p->GetGUID()) == avoid.end())
                pool.push_back(p);
        if (pool.empty())
            pool = players;
        return pool.empty() ? nullptr : pool[RandIndex(pool.size())];
    }

    Player* PlayerOf(ObjectGuid guid)
    {
        Player* p = guid ? ObjectAccessor::GetPlayer(*me, guid) : nullptr;
        return CountsAsPlayer(p) && p->GetMap() == me->GetMap() ? p : nullptr;
    }

    void AddTeamwork(char const* why)
    {
        if (_hardMode || !_bar.Active() || _tag.active || _koActive)
            return;
        auto const step = _bar.Add(me, int32(Tune::kTeamworkPerMove));
        Log("teamwork", Acore::StringFormat("value={} why={}", step.value, why));
        if (step.value >= Tune::kTeamworkMax)
            _tagDue = true;     // started on the next set-up tick (UpdateSetUp), outside any spell's processing
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The pull's two shapes: Cho'Rush helping (N, H) or judging (HM)
    // ----------------------------------------------------------------------------------------------------------------

    void StartTagTeamFight()
    {
        DungeonKit::MeterSpec spec;
        spec.power = POWER_ENERGY;
        spec.max = Tune::kTeamworkMax;
        spec.mirrorAura = SPELL_TEAMWORK;
        _bar.Begin(me, spec);
        _setUpDue = Tune::kSetUpFirstMs;
        _form = FormAt(uint32(RandIndex(kFormCount)));
        _pair = uint32(RandIndex(kFormCount));
        _pairCasts = 0;
        _koGuard.Arm();
        if (Creature* cho = ChoRush())
        {
            if (!cho->IsAlive())
                cho->Respawn();
            SetCreatureHealth(cho, Tune::kChoRushHealth(_heroic));
            ShowForm(_heroic ? PairAt(_pair).first : _form);
            if (!cho->IsEngaged())
                DoZoneInCombat(cho);
        }
        Log("cho-rush", Acore::StringFormat("helping form={} pair={}", kFormNames[Index(_form)], _pair));
    }

    void StartJudge()
    {
        Creature* cho = ChoRush();
        if (!cho)
        {
            Log("judge-missing");
            return;
        }
        if (!cho->IsAlive())
            cho->Respawn();
        cho->CombatStop(true);
        cho->GetThreatMgr().ClearAllThreat();
        cho->SetReactState(REACT_PASSIVE);
        cho->SetUnitFlag(UnitFlags(UNIT_FLAG_NOT_SELECTABLE | UNIT_FLAG_NON_ATTACKABLE));
        cho->SetControlled(false, UNIT_STATE_ROOT);
        Position const judge = Spot(cho, kJudgeSpot, kCircleZ, cho->GetAngle(kCircleCenter.x, kCircleCenter.y));
        cho->GetMotionMaster()->MovePoint(0, judge);
        _judge = true;
        Log("cho-rush", Acore::StringFormat("judge at {:.1f} {:.1f}", judge.GetPositionX(), judge.GetPositionY()));
    }

    void ShowForm(Form f)
    {
        Creature* cho = ChoRush();
        if (!cho)
            return;
        if (cho->GetDisplayId() != kFormDisplays[Index(f)])
            cho->SetDisplayId(kFormDisplays[Index(f)]);
        cho->LoadEquipment(int8(kFormEquipment[Index(f)]), true);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The King's moves (KG2, KG3, HM2-HM5, HM9)
    // ----------------------------------------------------------------------------------------------------------------

    void UpdateRotation()
    {
        if (_held || _tag.active || _now < _moveDue)
            return;
        KingMoveId const move = RotationMove(_rotStep, _gainedBits);
        if (!RunMove(move, {}, true))
        {
            _moveDue = _now + Tune::kMoveRetryMs;
            return;
        }
        ++_rotStep;
        _moveDue = _now + Tune::kKingMoveGapMs;
    }

    uint32 RunMove(uint32 move, std::vector<ObjectGuid> const& targets, bool fromRotation)
    {
        if (!_engaged || move >= KING_MOVE_COUNT)
            return 0;
        uint32 ms = 0;
        switch (KingMoveId(move))
        {
            case KING_MOVE_CHARGE:
                ms = StartCharges(targets, 1, fromRotation);
                break;
            case KING_MOVE_TRIPLE_CHARGE:
                ms = StartCharges(targets, Tune::kTripleLanes, fromRotation);
                break;
            case KING_MOVE_STOMP:
                ms = StartStomp(fromRotation);
                break;
            case KING_MOVE_AFTERSHOCK:
                ms = Aftershock(Tune::kAftershockDelayMs);
                break;
            case KING_MOVE_ROYAL_WHIRL:
                ms = StartWhirl();
                break;
            case KING_MOVE_LEAP_STOMP:
                ms = LeapStomp(targets.empty() ? ObjectGuid::Empty : targets.front());
                break;
            case KING_MOVE_STOMP_LOOK:
                me->CastSpell(me, SPELL_STOMP_LOOK, true);
                ms = Tune::kLookMs;
                break;
            default:
                break;
        }
        if (ms && _hm)
            _hm->OnKingMove(*this, move, fromRotation);
        return ms;
    }

    // KG2 / HM2 / HM3: `count` marks 1 s apart (the given targets first, then random, no player twice while enough).
    uint32 StartCharges(std::vector<ObjectGuid> const& targets, uint32 count, bool fromRotation)
    {
        std::vector<ObjectGuid> picked;
        for (ObjectGuid const& g : targets)
            if (picked.size() < count && PlayerOf(g))
                picked.push_back(g);
        while (picked.size() < count)
        {
            Player* p = RandomPlayer(picked);
            if (!p)
                break;
            picked.push_back(p->GetGUID());
        }
        if (picked.empty())
            return 0;
        uint32 const tag = count > 1 || _hardMode ? TAG_TRIPLE_CHARGE : TAG_CHARGE;
        for (uint32 i = 0; i < picked.size(); ++i)
        {
            ChargeRec rec;
            rec.target = picked[i];
            rec.registerAt = _now + i * Tune::kTripleGapMs;
            rec.fireAt = rec.registerAt + Tune::kChargeMarkMs;
            rec.fromRotation = fromRotation && i == 0;
            rec.tag = tag;
            _chargeQueue.push_back(rec);
        }
        UpdateCharges();
        return Tune::kChargeMarkMs + uint32(picked.size() - 1) * Tune::kTripleGapMs;
    }

    void UpdateCharges()
    {
        for (ChargeRec& rec : _chargeQueue)
        {
            if (!rec.registered && _now >= rec.registerAt)
                MarkCharge(rec);
            if (rec.registered && _now >= rec.fireAt)
                FireCharge(rec);
        }
        _chargeQueue.erase(std::remove_if(_chargeQueue.begin(), _chargeQueue.end(),
            [this](ChargeRec const& r) { return r.registered && _now >= r.fireAt; }), _chargeQueue.end());
    }

    void MarkCharge(ChargeRec& rec)
    {
        rec.registered = true;
        Player* target = PlayerOf(rec.target);
        if (!target)
        {
            rec.fireAt = 0;
            return;
        }
        me->CastSpell(target, SPELL_CHARGE_MARK, true);
        BossMechanics::Eligibility others;
        others.excludeAuras = { SPELL_CHARGE_MARK };
        MechanicRef lane = Mechanic::Line(me, Anchor(me), Anchor(target), Tune::kChargeWidthYd,
            Ms(Tune::kChargeMarkMs));
        Hit(lane, Pct(Tune::kChargePct(_tier)), kSchoolPhysical, SPELL_CHARGE_HIT).Eligible(others)
            .DropSpot(BossMechanics::DropSpotRule().AimOff()).Within(_bounds).Tag(rec.tag);
        rec.lane = lane.Handle();
        Track(rec.lane);
        Log("charge-mark", Acore::StringFormat("target={} tag={} pct={:.0f}", target->GetName(), rec.tag,
            Pct(Tune::kChargePct(_tier))));
    }

    void FireCharge(ChargeRec const& rec)
    {
        Player* target = PlayerOf(rec.target);
        if (!target)
            return;
        target->RemoveAurasDueToSpell(SPELL_CHARGE_MARK, me->GetGUID());
        ChargeTo(target->GetPosition());
        ++_charges;
        if (rec.fromRotation)
            AddTeamwork("charge");
    }

    void ChargeTo(Position const& at)
    {
        me->CastSpell(me, SPELL_CHARGE_LOOK, true);
        float const d = me->GetExactDist2d(at.GetPositionX(), at.GetPositionY());
        if (d < 1.5f)
            return;
        float const stop = std::min(1.5f, d);
        float const ang = me->GetAngle(at.GetPositionX(), at.GetPositionY());
        float const x = me->GetPositionX() + std::cos(ang) * (d - stop);
        float const y = me->GetPositionY() + std::sin(ang) * (d - stop);
        me->GetMotionMaster()->MoveCharge(x, y, GroundZ(me, x, y, at.GetPositionZ()), kChargeSpeed);
    }

    // R-1-GK N-2: a lane's charge starts where the lane was drawn; he melee-chased during the warning, so he is set
    // back on the lane's start first when he strayed.
    void ChargeFrom(Position const& from, Position const& at)
    {
        if (me->GetExactDist2d(from.GetPositionX(), from.GetPositionY()) > kLaneStartSlackYd)
            me->NearTeleportTo(from.GetPositionX(), from.GetPositionY(), from.GetPositionZ(),
                me->GetAngle(at.GetPositionX(), at.GetPositionY()));
        ChargeTo(at);
    }

    // KG3 / HM2: the bar, 10 yd on him; Aftershock with it once gained.
    uint32 StartStomp(bool fromRotation)
    {
        if (me->HasUnitState(UNIT_STATE_CASTING) || _whirl.active || _stomp.active)
            return 0;
        if (me->CastSpell(me, SPELL_STOMP_BAR, false) != SPELL_CAST_OK)
        {
            Log("stomp-bar-refused");
            return 0;
        }
        MechanicRef ref = Mechanic::Circle(me, Anchor(me), Tune::kStompRadiusYd, Ms(Tune::kStompCastMs));
        Hit(ref, Pct(Tune::kStompPct(_tier)), kSchoolPhysical, SPELL_STOMP_HIT).Within(_bounds)
            .Tag(_hardMode ? TAG_KING_LEAP : TAG_WAR_STOMP);
        Track(ref.Handle());
        _stomp.active = true;
        _stomp.landAt = _now + Tune::kStompCastMs;
        _stomp.fromRotation = fromRotation;
        ++_stomps;
        uint32 ms = Tune::kStompCastMs;
        if (Gained(KING_MOVE_AFTERSHOCK))
            ms = Tune::kStompCastMs + Aftershock(Tune::kStompCastMs + Tune::kAftershockDelayMs);
        Log("stomp", Acore::StringFormat("pct={:.0f} aftershock={}", Pct(Tune::kStompPct(_tier)),
            Gained(KING_MOVE_AFTERSHOCK) ? 1 : 0));
        return ms;
    }

    void UpdateStomp()
    {
        if (!_stomp.active || _now < _stomp.landAt)
            return;
        _stomp.active = false;
        me->CastSpell(me, SPELL_STOMP_LOOK, true);
        if (_stomp.fromRotation)
            AddTeamwork("stomp");
    }

    // HM4: the donut on his spot, shown now, resolving after `warnMs`. Returns its delay past the Stomp (2 s).
    uint32 Aftershock(uint32 warnMs)
    {
        Position const at = me->GetPosition();
        MechanicRef ref = Mechanic::Donut(me, Anchor(at), Tune::kAftershockInnerYd, Tune::kAftershockOuterYd,
            Ms(warnMs));
        Hit(ref, Pct(Tune::kHardModeBeatPct), kSchoolPhysical, SPELL_AFTERSHOCK_HIT).Within(_bounds)
            .Tag(TAG_AFTERSHOCK);
        Track(ref.Handle());
        Log("aftershock", Acore::StringFormat("warn={}", warnMs));
        return Tune::kAftershockDelayMs;
    }

    // HM5: the bar and the first four cones, then a turn every 1.5 s; he stands still.
    uint32 StartWhirl()
    {
        if (me->HasUnitState(UNIT_STATE_CASTING) || _whirl.active || _stomp.active)
            return 0;
        if (me->CastSpell(me, SPELL_WHIRL_BAR, false) != SPELL_CAST_OK)
        {
            Log("whirl-bar-refused");
            return 0;
        }
        _whirl.active = true;
        _whirl.at = me->GetPosition();
        _whirl.base = me->GetOrientation();
        _whirl.step = 0;
        me->SetControlled(true, UNIT_STATE_ROOT);
        WhirlStep(Tune::kWhirlCastMs);
        _whirl.nextAt = _now + Tune::kWhirlCastMs;
        Log("royal-whirl", Acore::StringFormat("steps={} pct={:.0f}", Tune::kWhirlSteps, Pct(Tune::kHardModeBeatPct)));
        return RoyalWhirlMs();
    }

    void WhirlStep(uint32 warnMs)
    {
        _whirl.cones.clear();
        for (uint32 c = 0; c < Tune::kWhirlCones; ++c)
        {
            Position apex = _whirl.at;
            apex.SetOrientation(WhirlFacing(_whirl.base, _whirl.step, c));
            MechanicRef ref = Mechanic::Zone(me, BossMechanics::Shapes::Cone(Anchor(apex), Tune::kWhirlConeDeg,
                Tune::kWhirlLengthYd), Ms(warnMs));
            Hit(ref, Pct(Tune::kHardModeBeatPct), kSchoolPhysical, SPELL_WHIRL_HIT).Within(_bounds)
                .Tag(TAG_ROYAL_WHIRL);
            Track(ref.Handle());
            if (ref.Handle())
                _whirl.cones.push_back(ref.Handle());
        }
    }

    // Ends a running Royal Whirl now: its bar stopped, its unresolved cones canceled, his root released.
    void EndWhirl(char const* why)
    {
        if (!_whirl.active)
            return;
        if (Spell* bar = me->GetCurrentSpell(CURRENT_GENERIC_SPELL))
            if (bar->GetSpellInfo()->Id == SPELL_WHIRL_BAR)
                me->InterruptSpell(CURRENT_GENERIC_SPELL, false);
        for (MechanicHandle const& handle : _whirl.cones)
            Mechanic::Cancel(me, handle);
        uint32 const step = _whirl.step;
        _whirl = WhirlRec();
        me->SetControlled(false, UNIT_STATE_ROOT);
        Log("royal-whirl-ended", Acore::StringFormat("why={} step={}", why, step));
    }

    void UpdateWhirl()
    {
        if (!_whirl.active || _now < _whirl.nextAt)
            return;
        ++_whirl.step;
        if (_whirl.step >= Tune::kWhirlSteps)
        {
            _whirl.active = false;
            me->SetControlled(false, UNIT_STATE_ROOT);
            return;
        }
        WhirlStep(Tune::kWhirlStepMs);
        _whirl.nextAt = _now + Tune::kWhirlStepMs;
    }

    // HM9 (and KG8's leap): he leaps to the player's spot now; 10 yd there.
    uint32 LeapStomp(ObjectGuid wanted)
    {
        if (_whirl.active)      // rooted mid-Whirl: no jump (R-1-GK M-1; the hold ends a Whirl, this is the guard)
        {
            Log("leap-refused", "whirl");
            return 0;
        }
        Player* target = PlayerOf(wanted);
        if (!target)
            target = RandomPlayer();
        if (!target)
            return 0;
        Position const spot = target->GetPosition();
        LeapTo(spot);
        MechanicRef ref = Mechanic::Circle(me, Anchor(spot), Tune::kLeapRadiusYd, Ms(Tune::kLeapWarnMs));
        Hit(ref, Pct(Tune::kHardModeBeatPct), kSchoolPhysical, SPELL_STOMP_HIT).Within(_bounds).Tag(TAG_KING_LEAP);
        Track(ref.Handle());
        _stomp.active = true;
        _stomp.landAt = _now + Tune::kLeapWarnMs;
        _stomp.fromRotation = false;
        Log("leap", Acore::StringFormat("target={}", target->GetName()));
        return Tune::kLeapWarnMs;
    }

    void LeapTo(Position const& spot)
    {
        me->CastSpell(me, SPELL_LEAP_LOOK, true);
        me->GetMotionMaster()->MoveJump(spot, kJumpSpeedXY, kJumpSpeedZ);
    }

    // KG4 / HM2: Mortal Strike on the tank.
    void UpdateStrike()
    {
        if (!_strikeOn || _now < _strikeDue || me->HasUnitState(UNIT_STATE_CASTING))
            return;
        Unit* victim = me->GetVictim();
        if (!victim || !me->IsWithinMeleeRange(victim))
        {
            _strikeDue = _now + Tune::kMoveRetryMs;
            return;
        }
        if (me->CastSpell(victim, SPELL_MORTAL_STRIKE_STOCK, false) == SPELL_CAST_OK)
            _strikeDue = _now + urand(Tune::kStrikeMinMs, Tune::kStrikeMaxMs);
        else
            _strikeDue = _now + Tune::kMoveRetryMs;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Cho'Rush's set-up casts and their pieces (KG5-KG7)
    // ----------------------------------------------------------------------------------------------------------------

    void UpdateSetUp()
    {
        if (_setUp.active)
        {
            if (_setUp.done)
                FinishSetUp();
            else if (_setUp.stopped)
                StopSetUp("stopped");
            else if (_now > _setUp.startedAt + Tune::kSetUpCastMs + Tune::kSetUpRetryMs)
            {
                Creature* cho = ChoRush();
                if (!cho || !cho->HasUnitState(UNIT_STATE_CASTING))
                    StopSetUp("lost");  // neither finished nor stopped (he left the world): nothing placed
            }
        }
        if (_tagDue && !_tag.active)
        {
            _tagDue = false;
            StartTagTeam();
        }
        if (_setUp.active || _tag.active || _koActive || _now < _setUpDue)
            return;
        if (!StartSetUp())
            _setUpDue = _now + Tune::kSetUpRetryMs;
    }

    bool StartSetUp()
    {
        Creature* cho = ChoRush();
        if (!cho || !cho->IsAlive() || cho->HasUnitState(UNIT_STATE_CASTING))
            return false;
        Player* target = RandomPlayer();
        if (!target)
            return false;
        Form const form = SetUpForm(_heroic, _form, _pair, _pairCasts);
        ShowForm(form);
        uint32 const spell = kFormSetUps[Index(form)];
        SpellCastResult const result = cho->CastSpell(target, spell, false);
        if (result != SPELL_CAST_OK)
        {
            Log("setup-refused", Acore::StringFormat("form={} result={}", kFormNames[Index(form)], uint32(result)));
            return false;
        }
        _setUp = SetUpRec();
        _setUp.active = true;
        _setUp.spell = spell;
        _setUp.form = form;
        _setUp.target = target->GetGUID();
        _setUp.spot = target->GetPosition();
        _setUp.startedAt = _now;
        if (form == Form::Mage)
        {
            MechanicRef ref = Mechanic::Circle(me, Anchor(_setUp.spot), Tune::kFlamestrikeRadiusYd,
                Ms(Tune::kSetUpCastMs));
            Hit(ref, Tune::kFlamestrikePct(_heroic), kSchoolFire, SPELL_FLAMESTRIKE_HIT).Within(_bounds)
                .Tag(TAG_FLAMESTRIKE);
            _setUp.circle = ref.Handle();
            Track(_setUp.circle);
        }
        ++_pairCasts;
        ++_setUps;
        _setUpDue = _now + Tune::kSetUpGapMs;
        Log("setup", Acore::StringFormat("form={} target={}", kFormNames[Index(form)], target->GetName()));
        return true;
    }

    void StopSetUp(char const* why)
    {
        if (_setUp.circle)
            Mechanic::Cancel(me, _setUp.circle);
        ++_kicked;
        Log("setup-stopped", Acore::StringFormat("form={} why={}", kFormNames[Index(_setUp.form)], why));
        _setUp = SetUpRec();
    }

    void FinishSetUp()
    {
        SetUpRec const rec = _setUp;
        _setUp = SetUpRec();
        switch (rec.form)
        {
            case Form::Shaman:
                PlaceTotem(rec.spot);
                break;
            case Form::Mage:
                PlacePatch(rec.spot);
                break;
            case Form::Priest:
                if (Player* target = PlayerOf(rec.target))
                    if (Creature* cho = ChoRush())
                        cho->CastSpell(target, SPELL_PAIN, true);
                break;
        }
        Log("setup-done", Acore::StringFormat("form={}", kFormNames[Index(rec.form)]));
        AddTeamwork("setup");
    }

    void PlaceTotem(Position const& at)
    {
        if (_totems.size() >= Tune::kTotemCeiling)
        {
            if (Creature* old = ObjectAccessor::GetCreature(*me, _totems.front().guid))
                old->DespawnOrUnsummon();
            if (_totems.front().next)
                Mechanic::Cancel(me, _totems.front().next);
            _totems.erase(_totems.begin());
            Log("totem-ceiling");
        }
        Creature* totem = me->SummonCreature(NPC_LIGHTNING_TOTEM, at, TEMPSUMMON_MANUAL_DESPAWN);
        if (!totem)
            return;
        SetCreatureHealth(totem, Tune::kTotemHealth(_heroic));
        totem->CastSpell(totem, SPELL_TOTEM_LAND_LOOK, true);
        TotemRec rec;
        rec.guid = totem->GetGUID();
        rec.zapDue = _now + Tune::kTotemZapMs;
        _totems.push_back(rec);
    }

    void PlacePatch(Position const& at)
    {
        if (_patches.size() >= Tune::kPatchCeiling)
        {
            RemovePatch(_patches.front());
            _patches.erase(_patches.begin());
            Log("patch-ceiling");
        }
        PatchRec rec;
        rec.at = at;
        _quietSummon = true;
        if (Creature* stalker = me->SummonCreature(NPC_FLAME_PATCH, at, TEMPSUMMON_MANUAL_DESPAWN))
        {
            stalker->SetReactState(REACT_PASSIVE);
            stalker->CastSpell(stalker, SPELL_FLAMESTRIKE_LOOK, true);
            stalker->CastSpell(stalker, SPELL_PATCH_LOOK, true);
            rec.stalker = stalker->GetGUID();
        }
        _quietSummon = false;
        MechanicRef ref = Mechanic::Circle(me, Anchor(at), Tune::kFlamestrikeRadiusYd,
            Ms(DireMaulRework::kWarningFloorMs));
        Hit(ref, Tune::kPatchPct(_heroic), kSchoolFire, SPELL_PATCH_BURN)
            .Persistent(Ms(Tune::kPatchLifeMs), Ms(Tune::kPatchTickMs)).Within(_bounds).Tag(TAG_FLAME_PATCH);
        rec.zone = ref.Handle();
        Track(rec.zone);
        _patches.push_back(rec);
    }

    void RemovePatch(PatchRec const& rec)
    {
        if (rec.zone)
            Mechanic::Cancel(me, rec.zone);
        if (Creature* stalker = ObjectAccessor::GetCreature(*me, rec.stalker))
            stalker->DespawnOrUnsummon();
    }

    // KG5: each totem zaps the nearest player every 3 s.
    void UpdateTotems()
    {
        for (TotemRec& rec : _totems)
        {
            if (_now < rec.zapDue)
                continue;
            rec.zapDue = _now + Tune::kTotemZapMs;
            Creature* totem = ObjectAccessor::GetCreature(*me, rec.guid);
            if (!totem || !totem->IsAlive())
                continue;
            Player* nearest = nullptr;
            float best = Tune::kTotemZapRangeYd;
            for (Player* p : FightPlayers())
            {
                float const d = totem->GetDistance(p);
                if (d <= best)
                {
                    best = d;
                    nearest = p;
                }
            }
            if (!nearest)
                continue;
            int32 const amount = int32(DungeonKit::RefFlatOn(totem, nearest, Tune::kTotemZapPct(_heroic)));
            totem->CastCustomSpell(nearest, SPELL_TOTEM_ZAP, &amount, nullptr, nullptr, true);
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The knock-out (KG13)
    // ----------------------------------------------------------------------------------------------------------------

    void UpdateKnockout()
    {
        Creature* cho = ChoRush();
        if (_koPending)
        {
            _koPending = false;
            if (!cho || _koActive)
                return;
            _koActive = true;
            _koEnd = _now + Tune::kKnockoutMs;
            if (_setUp.active)
            {
                cho->InterruptNonMeleeSpells(false);
                if (_setUp.active)
                    StopSetUp("knocked-out");
            }
            cho->CastSpell(cho, SPELL_KNOCKOUT, true);
            ++_knockouts;
            ApplyAnger();
            Talk(YELL_KING_GET_UP);
            Log("knockout", Acore::StringFormat("n={} anger={:.0f}%", _knockouts,
                AngerPct(_knockouts, _heroic, _extraPct)));
            return;
        }
        if (_koActive && _now >= _koEnd)
        {
            _koActive = false;
            _koGuard.Reset();
            if (cho)
            {
                cho->RemoveAurasDueToSpell(SPELL_KNOCKOUT);
                cho->SetFullHealth();
            }
            if (_setUpDue < _now + Tune::kSetUpRetryMs)
                _setUpDue = _now + Tune::kSetUpRetryMs;
            Log("knockout-up");
        }
    }

    void ApplyAnger()
    {
        float const pct = AngerPct(_knockouts, _heroic, _extraPct);
        me->RemoveAurasDueToSpell(SPELL_ANGER);
        if (pct <= 0.f)
            return;
        me->CastCustomSpell(SPELL_ANGER, SPELLVALUE_BASE_POINT0, int32(std::lround(pct)), me, true);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The tag team (KG8-KG12)
    // ----------------------------------------------------------------------------------------------------------------

    Form TagForm(uint32 beat) const
    {
        return BeatForm(_heroic, _tag.form, _tag.pair, beat);
    }

    uint64 BeatResolve(uint32 beat) const
    {
        return _tag.start + Tune::kTagWarnMs + uint64(beat + 1) * Tune::kBeatIntervalMs(_heroic);
    }

    bool StartTagTeam()
    {
        std::vector<Player*> players = FightPlayers();
        if (players.empty())
        {
            _bar.Set(me, 0);
            return false;
        }
        _tag = TagTeamRec();
        _tag.active = true;
        _tag.index = _tagTeams;
        _tag.beats = BeatCount(_heroic, _tagTeams);
        _tag.form = _heroic ? PairAt(_pair).first : _form;
        _tag.pair = _pair;
        _tag.start = _now;
        std::size_t const rotate = RandIndex(players.size());
        for (std::size_t i : BeatOrder(players.size(), rotate))
            _tag.order.push_back(players[i]->GetGUID());
        _beatHits->clear();
        if (_tag.beats >= Tune::kBeatCeiling)
            Log("beat-ceiling", Acore::StringFormat("beats={}", _tag.beats));

        // Both yell (KG8-KG10 Lines; heroic: the first sequence's), the emote, the 4 s bar.
        Form const first = _tag.form;
        if (ChoRushYellsFirst(first))
        {
            ChoRushSay(kChoRushTagYells[Index(first)]);
            Talk(kKingTagYells[Index(first)]);
        }
        else
        {
            Talk(kKingTagYells[Index(first)]);
            ChoRushSay(kChoRushTagYells[Index(first)]);
        }
        Talk(EMOTE_KING_TAG_TEAM);
        if (!me->HasUnitState(UNIT_STATE_CASTING))
            me->CastSpell(me, kFormTagBars[Index(first)], false);

        // F73: nobody behind anybody for the whole tag team (a judge, no damage).
        MechanicRef spread = Mechanic::Spread(me, Tune::kTagSpreadYd, Ms(Tune::kTagWarnMs));
        spread.Persistent(Ms(TagTeamMs(_heroic, _tag.beats)), Ms(500)).NoTelegraph().Within(_bounds)
            .Tag(TAG_TAG_SPREAD);
        _tag.spread = spread.Handle();
        Track(_tag.spread);

        // KG8: the totems' circles for the first stomp beat show at once.
        for (uint32 b = 0; b < _tag.beats; ++b)
            if (TagForm(b) == Form::Shaman)
            {
                for (TotemRec& t : _totems)
                    TotemCircle(t, b);
                break;
            }
        Log("tag-team", Acore::StringFormat("n={} form={}{} beats={} interval={} players={} totems={} patches={}",
            _tagTeams + 1, kTagTeamNames[Index(first)], _heroic ? std::string("+")
            + kTagTeamNames[Index(PairAt(_pair).second)] : std::string(), _tag.beats, Tune::kBeatIntervalMs(_heroic),
            players.size(), _totems.size(), _patches.size()));
        return true;
    }

    void TotemCircle(TotemRec& t, uint32 beat)
    {
        Creature* totem = ObjectAccessor::GetCreature(*me, t.guid);
        if (!totem || !totem->IsAlive())
            return;
        uint64 const at = BeatResolve(beat);
        uint32 const warn = uint32(std::max<uint64>(at > _now ? at - _now : 0, DireMaulRework::kWarningFloorMs));
        MechanicRef ref = Mechanic::Circle(me, Anchor(totem->GetPosition()), Tune::kTotemRadiusYd, Ms(warn));
        Beat(ref, Tune::kBeatPct(_heroic), kSchoolNature, SPELL_TOTEM_HIT).Tag(TAG_TOTEM);
        t.next = ref.Handle();
        Track(t.next);
    }

    void UpdateTagTeam()
    {
        if (!_tag.active)
            return;
        BeatRec& p = _tag.pending;
        if (p.active && !p.flamesDone && _now >= p.flameAt)
            PathFlames();
        if (p.active && _now >= p.resolveAt)
            BeatAction();
        if (!_tag.pending.active && _tag.next < _tag.beats
            && _now + Tune::kBeatIntervalMs(_heroic) >= BeatResolve(_tag.next))
            RegisterBeat(_tag.next++);
        if (!_tag.pending.active && _tag.next >= _tag.beats)
            EndTagTeam();
    }

    Player* BeatPlayer(uint32 beat)
    {
        std::size_t const n = _tag.order.size();
        for (std::size_t k = 0; k < n; ++k)
            if (Player* p = PlayerOf(_tag.order[(beat + k) % n]))
                return p;
        return RandomPlayer();
    }

    void RegisterBeat(uint32 beat)
    {
        Player* target = BeatPlayer(beat);
        if (!target)
            return;
        BeatRec& p = _tag.pending;
        p = BeatRec();
        p.active = true;
        p.beat = beat;
        p.form = TagForm(beat);
        p.target = target->GetGUID();
        p.spot = target->GetPosition();
        p.resolveAt = BeatResolve(beat);
        uint32 const warn = uint32(std::max<uint64>(p.resolveAt - std::min(p.resolveAt, _now),
            DireMaulRework::kWarningFloorMs));
        float const pct = Pct(Tune::kBeatPct(_heroic));
        Position const from = me->GetPosition();
        p.from = from;
        switch (p.form)
        {
            case Form::Shaman:
            {
                LeapTo(p.spot);
                MechanicRef ref = Mechanic::Circle(me, Anchor(p.spot), Tune::kThunderRadiusYd, Ms(warn));
                Beat(ref, pct, kSchoolPhysical, SPELL_STOMP_HIT).Tag(TAG_THUNDER_STOMP);
                Track(ref.Handle());
                break;
            }
            case Form::Mage:
            {
                Vec2 const end2 = LaneEnd(DungeonKit::PlaneOf(me), DungeonKit::PlaneOf(target), Tune::kPathPastYd);
                p.end = Spot(me, end2, p.spot.GetPositionZ());
                MechanicRef ref = Mechanic::Line(me, Anchor(from), Anchor(p.end), Tune::kPathWidthYd, Ms(warn));
                Beat(ref, pct, kSchoolPhysical, SPELL_CHARGE_HIT).Tag(TAG_BURNING_PATH);
                Track(ref.Handle());
                p.bursts = PatchesBurst(_tag.pathBeats++);
                if (p.bursts)
                    for (PatchRec const& patch : _patches)
                    {
                        MechanicRef burst = Mechanic::Circle(me, Anchor(patch.at), Tune::kExplosionRadiusYd, Ms(warn));
                        Beat(burst, Tune::kBeatPct(_heroic), kSchoolArcane, SPELL_EXPLOSION_HIT).Tag(TAG_PATCH_BURST);
                        Track(burst.Handle());
                    }
                p.flamesDone = _koActive;   // Cho'Rush's spam: not while he is down
                p.flameAt = p.resolveAt - Tune::kPathFlameWarnMs;
                break;
            }
            case Form::Priest:
            {
                target->CastSpell(target, SPELL_SPARE_MARK, true);
                MechanicRef lane = Mechanic::Line(me, Anchor(from), Anchor(p.spot), Tune::kSpareWidthYd, Ms(warn));
                Beat(lane, pct, kSchoolPhysical, SPELL_CHARGE_HIT, { SPELL_SPARE_MARK }).Tag(TAG_SPARE_CHARGE);
                Track(lane.Handle());
                Position apex = p.spot;
                apex.SetOrientation(me->GetAngle(p.spot.GetPositionX(), p.spot.GetPositionY()));
                MechanicRef cone = Mechanic::Zone(me, BossMechanics::Shapes::Cone(Anchor(apex),
                    Tune::kCleaveAngleDeg, Tune::kCleaveLengthYd), Ms(warn));
                Beat(cone, pct, kSchoolPhysical, SPELL_CLEAVE_HIT, { SPELL_SPARE_MARK }).Tag(TAG_SPARE_CLEAVE);
                Track(cone.Handle());
                p.pained = target->HasAura(SPELL_PAIN);
                if (p.pained)
                {
                    MechanicRef burst = Mechanic::RunOut(me, target, Tune::kPainBurstRadiusYd, Ms(warn));
                    Beat(burst, Tune::kPainBurstPct(_heroic), kSchoolShadow, SPELL_PAIN_BURST_HIT)
                        .Tag(TAG_PAIN_BURST);
                    Track(burst.Handle());
                }
                break;
            }
        }
        Log("beat", Acore::StringFormat("n={}/{} form={} target={} pained={} bursts={}", beat + 1, _tag.beats,
            kFormNames[Index(p.form)], target->GetName(), p.pained ? 1 : 0, p.bursts ? 1 : 0));
    }

    // KG9: a Flamestrike under every player, 1.5 s before the beat lands (Cho'Rush's spam).
    void PathFlames()
    {
        BeatRec& p = _tag.pending;
        p.flamesDone = true;
        if (_koActive)
            return;
        uint32 const warn = uint32(std::max<uint64>(p.resolveAt - std::min(p.resolveAt, _now),
            DireMaulRework::kWarningFloorMs));
        for (Player* player : FightPlayers())
        {
            Position const at = player->GetPosition();
            MechanicRef ref = Mechanic::Circle(me, Anchor(at), Tune::kPathFlameRadiusYd, Ms(warn));
            Beat(ref, Tune::kBeatPct(_heroic), kSchoolFire, SPELL_FLAMESTRIKE_HIT).Tag(TAG_PATH_FLAME);
            Track(ref.Handle());
            _quietSummon = true;
            if (Creature* look = me->SummonCreature(NPC_LOOK_STALKER, at, TEMPSUMMON_TIMED_DESPAWN, kLookStalkerMs))
                _flameLooks.push_back(look->GetGUID());
            _quietSummon = false;
        }
    }

    void BeatAction()
    {
        BeatRec const p = _tag.pending;
        _tag.pending.active = false;
        Player* target = PlayerOf(p.target);
        switch (p.form)
        {
            case Form::Shaman:
            {
                me->CastSpell(me, SPELL_STOMP_LOOK, true);
                // Every totem jumps beside a random player; its next circle shows at once (the next stomp beat).
                std::optional<uint32> nextStomp;
                for (uint32 b = p.beat + 1; b < _tag.beats; ++b)
                    if (TagForm(b) == Form::Shaman)
                    {
                        nextStomp = b;
                        break;
                    }
                for (TotemRec& t : _totems)
                {
                    t.next = MechanicHandle();
                    Creature* totem = ObjectAccessor::GetCreature(*me, t.guid);
                    Player* beside = RandomPlayer();
                    if (!totem || !totem->IsAlive() || !beside)
                        continue;
                    float const ang = RandRange(0.f, 2.f * float(M_PI));
                    float const r = RandRange(Tune::kTotemJumpMinYd, Tune::kTotemJumpMaxYd);
                    Vec2 const to{ beside->GetPositionX() + std::cos(ang) * r,
                        beside->GetPositionY() + std::sin(ang) * r };
                    Position const land = Spot(totem, to, beside->GetPositionZ());
                    totem->NearTeleportTo(land.GetPositionX(), land.GetPositionY(), land.GetPositionZ(),
                        totem->GetOrientation());
                    totem->CastSpell(totem, SPELL_TOTEM_LAND_LOOK, true);
                    if (nextStomp)
                        TotemCircle(t, *nextStomp);
                }
                break;
            }
            case Form::Mage:
                ChargeFrom(p.from, p.end);
                if (p.bursts)
                    for (PatchRec const& patch : _patches)
                        if (Creature* stalker = ObjectAccessor::GetCreature(*me, patch.stalker))
                            stalker->CastSpell(stalker, SPELL_EXPLOSION_LOOK, true);
                for (ObjectGuid const& g : _flameLooks)
                    if (Creature* look = ObjectAccessor::GetCreature(*me, g))
                        look->CastSpell(look, SPELL_FLAMESTRIKE_LOOK, true);
                _flameLooks.clear();
                break;
            case Form::Priest:
                ChargeFrom(p.from, p.spot);
                if (target)
                {
                    target->RemoveAurasDueToSpell(SPELL_SPARE_MARK);
                    me->CastSpell(target, SPELL_REND, true);
                    if (_heroic && p.pained)
                        me->CastSpell(target, SPELL_REND, true);    // doubled: the second stack
                    if (p.pained)
                        target->RemoveAurasDueToSpell(SPELL_PAIN);  // used
                }
                break;
        }
    }

    // The pieces are used up, the bar empties, Cho'Rush turns; Bloodlust if a beat hit anyone.
    void EndTagTeam()
    {
        _tag.active = false;
        if (_tag.spread)
            Mechanic::Cancel(me, _tag.spread);
        for (TotemRec const& t : _totems)
        {
            if (t.next)
                Mechanic::Cancel(me, t.next);
            if (Creature* totem = ObjectAccessor::GetCreature(*me, t.guid))
                totem->DespawnOrUnsummon();
        }
        _totems.clear();
        for (PatchRec const& patch : _patches)
            RemovePatch(patch);
        _patches.clear();
        if (instance)
            instance->DoRemoveAurasDueToSpellOnPlayers(SPELL_PAIN);
        uint32 const hits = uint32(_beatHits->size());
        _beatHits->clear();
        ++_tagTeams;
        _bar.Set(me, 0);
        if (_heroic)
            ++_pair;
        else
            _form = NextForm(_form);
        _pairCasts = 0;
        ShowForm(_heroic ? PairAt(_pair).first : _form);
        if (_moveDue < _now + Tune::kResumeAfterHoldMs)
            _moveDue = _now + Tune::kResumeAfterHoldMs;
        _setUpDue = _now + Tune::kSetUpGapMs;
        Creature* cho = ChoRush();
        bool lust = false;
        if (hits && cho && cho->IsAlive() && !_koActive)
        {
            int32 const pct = Tune::kBloodlustPct(_heroic);
            lust = cho->CastCustomSpell(SPELL_BLOODLUST, SPELLVALUE_BASE_POINT0, pct, me, true) == SPELL_CAST_OK;
            if (lust)
            {
                ++_bloodlusts;
                ChoRushSay(YELL_CHORUSH_LONG_LIVE);
            }
        }
        Log("tag-team-end", Acore::StringFormat("n={} hits={} bloodlust={} next-form={}", _tagTeams, hits,
            lust ? 1 : 0, kFormNames[Index(_heroic ? PairAt(_pair).first : _form)]));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Boss data (spec "Bots", "Boss data")
    // ----------------------------------------------------------------------------------------------------------------

    void Describe()
    {
        BossMechanics::Descriptor d;
        d.targets.emplace_back(NPC_LIGHTNING_TOTEM, 2, BossMechanics::Who::Dps);
        d.targets.emplace_back(NPC_GORDOK, 1, BossMechanics::Who::Dps);
        if (!_hardMode)
        {
            for (uint32 spell : kFormSetUps)
                d.interrupts.emplace_back(NPC_CHORUSH, spell, 1);
            d.dispels.emplace_back(SPELL_PAIN, 1);              // rewarded, never required
            d.purges.emplace_back(NPC_GORDOK, SPELL_BLOODLUST, 1);
        }
        d.ignores.emplace_back(NPC_CHORUSH);                    // never knocked out by the bots (spec "Bots")
        if (_hm)
            _hm->DescribeExtra(*this, d);
        Mechanic::Describe(me, std::move(d));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // RB-1: every aura, shape, unit, flag, latch and clock of a pull, in one place. OnEnd first, the fight still whole.
    // ----------------------------------------------------------------------------------------------------------------

    void Cleanup(bool won)
    {
        if (_hm)
        {
            _hm->OnEnd(*this, won);
            _hm.reset();
        }
        for (MechanicHandle const& handle : _tracked)
            Mechanic::Cancel(me, handle);
        _tracked.clear();
        if (_engaged)
            Mechanic::EndEncounter(me);
        summons.DespawnAll();
        if (me->HasUnitState(UNIT_STATE_CASTING))
            me->InterruptNonMeleeSpells(false);
        me->SetControlled(false, UNIT_STATE_ROOT);
        me->RemoveUnitFlag(UnitFlags(UNIT_FLAG_NOT_SELECTABLE | UNIT_FLAG_NON_ATTACKABLE));
        for (uint32 spell : { uint32(SPELL_ANGER), uint32(SPELL_BLOODLUST), uint32(SPELL_TEAMWORK) })
            me->RemoveAurasDueToSpell(spell);
        if (_bar.Active())
            _bar.End(me);
        if (instance)
            for (uint32 spell : { uint32(SPELL_PAIN), uint32(SPELL_REND), uint32(SPELL_CHARGE_MARK),
                uint32(SPELL_SPARE_MARK) })
                instance->DoRemoveAurasDueToSpellOnPlayers(spell);
        RestoreChoRush(won);
        _arena.Reset();
        _chargeQueue.clear();
        _stomp = StompRec();
        _whirl = WhirlRec();
        _setUp = SetUpRec();
        _totems.clear();
        _patches.clear();
        _flameLooks.clear();
        _tag = TagTeamRec();
        _beatHits->clear();
        _hmLatch.Clear();
        _bounds = {};
        _koGuard.Disarm();
        _engaged = false;
        _heroic = false;
        _hardMode = false;
        _judge = false;
        _tier = Tier::Normal;
        _now = 0;
        _moveDue = 0;
        _rotStep = 0;
        _held = false;
        _gainedBits = 0;
        _strikeOn = true;
        _strikeDue = 0;
        _meleeOn = true;
        _targetable = true;
        _extraPct = 0.f;
        _form = Form::Shaman;
        _pair = 0;
        _pairCasts = 0;
        _setUpDue = 0;
        _koActive = false;
        _koPending = false;
        _tagDue = false;
        _koEnd = 0;
        _knockouts = 0;
        _tagTeams = 0;
        _setUps = 0;
        _kicked = 0;
        _charges = 0;
        _stomps = 0;
        _bloodlusts = 0;
        _gained = 0;
        _totemsKilled = 0;
    }

    // A wipe: Cho'Rush up and home, hostile again. A kill: the stock surrender (line, friendly, home, seated).
    void RestoreChoRush(bool won)
    {
        Creature* cho = ChoRush();
        if (!cho)
            return;
        cho->RemoveAurasDueToSpell(SPELL_KNOCKOUT);
        cho->RemoveUnitFlag(UnitFlags(UNIT_FLAG_NOT_SELECTABLE | UNIT_FLAG_NON_ATTACKABLE));
        if (cho->HasUnitState(UNIT_STATE_CASTING))
            cho->InterruptNonMeleeSpells(false);
        if (!cho->IsAlive())
        {
            if (!won)
                cho->Respawn();
            return;
        }
        cho->DeMorph();     // R-1-GK N-4: his own look and weapons again, not his last tag-team form's
        cho->LoadEquipment(cho->GetOriginalEquipmentId(), true);
        if (won)
        {
            if (cho->IsAIEnabled)
                cho->AI()->Talk(SAY_CHORUSH_KING_DEAD);
            cho->SetFaction(FACTION_FRIENDLY_CHORUSH);
        }
        else if (!_engaged && !_judge)
            return;     // nothing of a pull to undo (the first Reset)
        cho->CombatStop(true);
        cho->GetThreatMgr().ClearAllThreat();
        cho->SetFullHealth();
        cho->SetReactState(REACT_PASSIVE);
        cho->GetMotionMaster()->MoveTargetedHome();     // his AI's JustReachedHome seats him after a kill
    }

    static uint32 constexpr FACTION_FRIENDLY_CHORUSH = 35;  // stock row 16 (faction 35 on his surrender)

    DungeonKit::ArenaGuard _arena;
    std::shared_ptr<std::vector<ObjectGuid>> _beatHits;     // players a beat shape hit (KG12's Bloodlust)
    std::unique_ptr<GordokHardMode> _hm;
    ThresholdLatch _hmLatch;
    BossMechanics::SpotBounds _bounds;
    std::vector<MechanicHandle> _tracked;
    DungeonKit::PowerMeter _bar;
    DungeonKit::LethalGuard _koGuard;
    std::vector<ChargeRec> _chargeQueue;
    StompRec _stomp;
    WhirlRec _whirl;
    SetUpRec _setUp;
    std::vector<TotemRec> _totems;
    std::vector<PatchRec> _patches;
    std::vector<ObjectGuid> _flameLooks;
    TagTeamRec _tag;
    Tier _tier = Tier::Normal;
    uint64 _now = 0;                    // ms since the pull: every timer of the fight
    uint64 _moveDue = 0;
    uint32 _rotStep = 0;
    bool _held = false;
    uint32 _gainedBits = 0;
    bool _strikeOn = true;
    uint64 _strikeDue = 0;
    bool _meleeOn = true;
    bool _targetable = true;
    float _extraPct = 0.f;
    Form _form = Form::Shaman;
    uint32 _pair = 0;
    uint32 _pairCasts = 0;
    uint64 _setUpDue = 0;
    bool _koActive = false;
    bool _koPending = false;
    bool _tagDue = false;
    uint64 _koEnd = 0;
    uint32 _knockouts = 0;
    uint32 _tagTeams = 0;
    uint32 _setUps = 0;
    uint32 _kicked = 0;
    uint32 _charges = 0;
    uint32 _stomps = 0;
    uint32 _bloodlusts = 0;
    uint32 _gained = 0;
    uint32 _totemsKilled = 0;
    bool _engaged = false;
    bool _heroic = false;
    bool _hardMode = false;
    bool _judge = false;
    bool _quietSummon = false;
    bool _mizzle = false;
};

namespace
{
    boss_king_gordok_rework* KingAI(Creature const* from)
    {
        InstanceScript* instance = DireMaulInstance(from);
        if (!instance)
            return nullptr;
        Creature* king = from->GetMap()->GetCreature(instance->GetGuidData(kGuidBossBase + BOSS_GORDOK));
        return king && king->IsAIEnabled ? dynamic_cast<boss_king_gordok_rework*>(king->AI()) : nullptr;
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// Cho'Rush the Observer (14324): stands at his spot, never swings; the King drives his casts. Kicks and his health
// running out go to the King. After the King's death (also after a restart) he is friendly and sits (stock rows 15-20).
// ---------------------------------------------------------------------------------------------------------------------
struct npc_dm_chorush_the_observer : public ScriptedAI
{
    explicit npc_dm_chorush_the_observer(Creature* creature) : ScriptedAI(creature) { }

    void Reset() override
    {
        me->SetReactState(REACT_PASSIVE);     // AttackStart does nothing: he never chases or swings
        _factionCheckMs = 0;
        ApplyKingDead();
    }

    void AttackStart(Unit* /*who*/) override { }
    void MoveInLineOfSight(Unit* /*who*/) override { }

    void JustEngagedWith(Unit* who) override
    {
        if (boss_king_gordok_rework* king = KingAI(me))
            king->ChoRushEngaged(who);
    }

    void DamageTaken(Unit* /*attacker*/, uint32& damage, DamageEffectType /*type*/, SpellSchoolMask /*mask*/) override
    {
        if (boss_king_gordok_rework* king = KingAI(me))
            king->ChoRushDamaged(me, damage);
    }

    void OnSpellCast(SpellInfo const* spell) override
    {
        if (boss_king_gordok_rework* king = KingAI(me))
            king->ChoRushCastDone(spell);
    }

    void OnSpellFailed(SpellInfo const* spell) override
    {
        if (boss_king_gordok_rework* king = KingAI(me))
            king->ChoRushCastStopped(spell);
    }

    void JustReachedHome() override
    {
        ApplyKingDead();
    }

    void UpdateAI(uint32 diff) override
    {
        DireMaulRework::NoAssist(me);   // rule 29
        if (!me->IsEngaged())
        {
            if (_factionCheckMs > diff)
            {
                _factionCheckMs -= diff;
                return;
            }
            _factionCheckMs = kOogFactionCheckMs;
            ApplyKingDead();
            return;
        }
        UpdateVictim();
    }

private:
    // Stock rows 15-20 (and 19's out-of-combat recheck): the King dead, he is friendly, gossips and sits at home.
    void ApplyKingDead()
    {
        if (SlotState(DireMaulInstance(me), BOSS_GORDOK) != DONE || me->IsEngaged())
            return;
        if (me->GetFaction() != 35)
            me->SetFaction(35);
        // R-1-GK N-3: the King's JustDied summons Mizzle (stock row 7); after a restart or a reload with the King DONE
        // nobody would. Once per helper life: no Mizzle in the hall, he is summoned at the stock spot (his own path and
        // gossip, King of the Gordok 22799, run as on the kill).
        if (!_mizzleChecked)
        {
            _mizzleChecked = true;
            if (!me->FindNearestCreature(NPC_MIZZLE, kMizzleSearchYd, true))
                me->SummonCreature(NPC_MIZZLE, kMizzleX, kMizzleY, kMizzleZ, kMizzleO, TEMPSUMMON_MANUAL_DESPAWN);
        }
        if (me->GetExactDist2d(me->GetHomePosition().GetPositionX(), me->GetHomePosition().GetPositionY()) < 2.f
            && me->getStandState() != kStandStateSit)
            me->SetStandState(kStandStateSit);
    }

    uint32 _factionCheckMs = 0;
    bool _mizzleChecked = false;
};

// ---------------------------------------------------------------------------------------------------------------------
// The hard mode package's registry (GordokFight.h)
// ---------------------------------------------------------------------------------------------------------------------

void DireMaulGordok::RegisterGordokHardMode(GordokHardModeFactory factory)
{
    Factory() = std::move(factory);
}

std::unique_ptr<GordokHardMode> DireMaulGordok::CreateGordokHardMode(GordokFight& fight)
{
    return Factory() ? Factory()(fight) : nullptr;
}

bool DireMaulGordok::GordokHardModeRegistered()
{
    return bool(Factory());
}

GordokFight* DireMaulGordok::FindGordokFight(Map* map)
{
    InstanceMap* instanceMap = map ? map->ToInstanceMap() : nullptr;
    InstanceScript* instance = instanceMap ? instanceMap->GetInstanceScript() : nullptr;
    if (!instance)
        return nullptr;
    Creature* boss = map->GetCreature(instance->GetGuidData(kGuidBossBase + BOSS_GORDOK));
    auto* ai = boss && boss->IsAIEnabled ? dynamic_cast<boss_king_gordok_rework*>(boss->AI()) : nullptr;
    return ai && ai->Engaged() ? ai : nullptr;
}

namespace
{
    boss_king_gordok_rework* FindGordokAI(ChatHandler* handler)
    {
        Creature* boss = DireMaulTest::FindBoss(handler, NPC_GORDOK);
        if (!boss)
            return nullptr;
        auto* ai = boss->IsAIEnabled ? dynamic_cast<boss_king_gordok_rework*>(boss->AI()) : nullptr;
        if (!ai)
            handler->SendErrorMessage("{}",
                "King Gordok is not running boss_king_gordok_rework (check the ScriptName).");
        return ai;
    }

    bool Fire(ChatHandler* handler, boss_king_gordok_rework::TestMechanic mechanic, char const* what)
    {
        boss_king_gordok_rework* ai = FindGordokAI(handler);
        if (!ai)
            return false;
        std::string const error = ai->TestFire(mechanic);
        if (!error.empty())
        {
            handler->SendErrorMessage("{}", error);
            return false;
        }
        handler->PSendSysMessage("King Gordok: {} fired ({}).", what, ai->HeroicNumbers() ? "heroic numbers"
            : "normal numbers");
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return DireMaulTest::ShowBossInfo(handler, NPC_GORDOK, BOSS_GORDOK);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_king_gordok_rework* ai = FindGordokAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("King Gordok: {}", ai->TestState());
        return true;
    }

    bool HandleCharge(ChatHandler* handler)
    {
        return Fire(handler, boss_king_gordok_rework::TestMechanic::Charge,
            "Berserker Charge (KG2: a 2 s mark, then the 6 yd lane)");
    }

    bool HandleStomp(ChatHandler* handler)
    {
        return Fire(handler, boss_king_gordok_rework::TestMechanic::Stomp, "War Stomp (KG3: 3 s bar, 10 yd)");
    }

    bool HandleSetUp(ChatHandler* handler)
    {
        return Fire(handler, boss_king_gordok_rework::TestMechanic::SetUp,
            "a set-up cast (KG5-KG7: Cho'Rush's form decides)");
    }

    bool HandleTagTeam(ChatHandler* handler)
    {
        return Fire(handler, boss_king_gordok_rework::TestMechanic::TagTeam,
            "the tag team of Cho'Rush's form (KG8-KG11)");
    }

    bool HandleKnockout(ChatHandler* handler)
    {
        return Fire(handler, boss_king_gordok_rework::TestMechanic::Knockout,
            "Cho'Rush knocked out (KG13: 15 s, the King angrier)");
    }

    bool HandleTriple(ChatHandler* handler)
    {
        return Fire(handler, boss_king_gordok_rework::TestMechanic::Triple, "Triple Charge (HM3)");
    }

    bool HandleAftershock(ChatHandler* handler)
    {
        return Fire(handler, boss_king_gordok_rework::TestMechanic::Aftershock, "Aftershock (HM4: 10-35 yd)");
    }

    bool HandleWhirl(ChatHandler* handler)
    {
        return Fire(handler, boss_king_gordok_rework::TestMechanic::Whirl, "Royal Whirl (HM5)");
    }

    bool HandleLeap(ChatHandler* handler)
    {
        return Fire(handler, boss_king_gordok_rework::TestMechanic::Leap, "the leap Stomp (HM9: 10 yd)");
    }

    bool HandleGain(ChatHandler* handler)
    {
        return Fire(handler, boss_king_gordok_rework::TestMechanic::Gain, "the next gained move (HM3-HM5)");
    }

    ChatCommandTable const& GordokTestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",       HandleInfo,       SEC_GAMEMASTER, Console::No },
            { "state",      HandleState,      SEC_GAMEMASTER, Console::No },
            { "charge",     HandleCharge,     SEC_GAMEMASTER, Console::No },
            { "stomp",      HandleStomp,      SEC_GAMEMASTER, Console::No },
            { "setup",      HandleSetUp,      SEC_GAMEMASTER, Console::No },
            { "tagteam",    HandleTagTeam,    SEC_GAMEMASTER, Console::No },
            { "knockout",   HandleKnockout,   SEC_GAMEMASTER, Console::No },
            { "triple",     HandleTriple,     SEC_GAMEMASTER, Console::No },
            { "aftershock", HandleAftershock, SEC_GAMEMASTER, Console::No },
            { "whirl",      HandleWhirl,      SEC_GAMEMASTER, Console::No },
            { "leap",       HandleLeap,       SEC_GAMEMASTER, Console::No },
            { "gain",       HandleGain,       SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_king_gordok_rework()
{
    RegisterDungeonReworkCreatureAI(boss_king_gordok_rework, DireMaulRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_dm_chorush_the_observer, DireMaulRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_dm_gordok_lightning_totem, DireMaulRework::kInstanceScriptName);
    DireMaulTest::RegisterBoss("gordok", GordokTestCommands());
}
