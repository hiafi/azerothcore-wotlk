/*
 * mod-dungeon-bosses, Zul'Gurub D1: High Priestess Jeklik (14517, ScriptName boss_jeklik_rework; HANDOFF section
 * 3.7.1; SPEC docs/dungeons/zul-gurub-rework.md "## High Priestess Jeklik", JK1-JK13, rulings 15-30). The raid boss
 * frame (DungeonKit::RaidBossAI) owns the count, health per player, the test knobs, the pull and kill lines and the one
 * end order; this file runs her fight. Every number is JeklikLogic.h's.
 *
 *   JK1  Wings of Vengeance   she flies from her ledge to the ground spot (section 7 #24 A) at the pull; then 45 s on
 *                             the ground as the priestess and 25 s (H 35 s) in the air as the bat, repeating. Not
 *                             attackable in the air; she lands on the tank she left and keeps her threat. +300%
 *                             damage at 6:00 on the cycle's clock (the hard enrage).
 *   JK2  Deafening Shriek     each takeoff: a 2.5 s bar (the Quiet window for the bots); at its end everyone fighting
 *                             her takes 30% (H 40%) and whoever is casting or channeling is silenced 6 s
 *   JK3  Dive                 a 10 by 60 yd lane through a random player, marked 3 s, 60% (H 90%) and a 2 s
 *                             knockdown; 3 a run, one more each run, 7 s (H 5 s) apart unless the run needs them
 *                             tighter (designer question 1); heroic: two crossing lanes, Hir'eek's shade flies the
 *                             second
 *   JK4  Sonic Boom           1 s after each Dive, 10% (H 20%) to everyone fighting her
 *   JK5  Liquid Fire          2 riders per 10 players plus one more each run; each bombs a random player's spot every
 *                             4 s in the air (a 2 s ring, 30%, then a 6 yd fire 45 s at 20% a second, through one
 *                             ZoneSet, section 7 #3 A); 1 per 10 stays and bombs every 8 s on the ground (H: all of
 *                             them); the fire burns bats 25% a second; at most 150 patches burn at once (GAP-1)
 *   JK6  Bat pack             each Shriek: 1 per 2 players, 6,000 each (H 8,000), on random players until tanked; a
 *                             bat alive when she lands flies to her and is eaten (1% heal each)
 *   JK7  Great Heal           12 and 32 s into the ground: a 4 s cast, 5%, Holy, kickable
 *   JK8  Mind Flay            5 and 27 s: a 6 s channel on a random player within 40 yd, 15% a second, a slow, Shadow,
 *                             kickable
 *   JK9  Shadow Word: Pain    3, 18 and 33 s: 2 per 5 players, Magic, 30% over 18 s
 *   JK10 Psychic Scream       22 s: a 2 s bar, a 10 yd Circle on her, 4 s fear (Magic)
 *   JK11 Blood Leech          8, 23 and 38 s on her tank: 40% of tank health, heals her 1%, Drained -25% healing
 *                             taken a stack (30 s); the bots swap at two
 *   JK12 Burning Wake (H)     every Dive lane burns 15 s at 20% a second (a second ZoneSet of circles along it)
 *   JK13 Snatch (H)           after the last Dive: a random player rooted under her low hover with a blood chain
 *                             (section 7 #27 A), 12% a second to them, 0.5% a second to her, up to 10 s; she drops
 *                             them after taking 1.5% of her health; attackable while she feeds
 *
 * The kick lockout (rule 20): the kickable casts are Holy (Great Heal) and Shadow (Mind Flay); the must-land bars
 * (Shriek, Scream) are cast with TRIGGERED_IGNORE_GCD, which skips the school lockout (Spell::CheckCast, the world
 * bosses' section 3.2.10), and Pain and Blood Leech are triggered instants.
 *
 * The hard mode (D1H, The low flight) fights on this AI through JeklikFight.h.
 *
 * `.dbtest zg jeklik <info|state|shriek|land|dive|bomb|bats|pain|flay|heal|scream|leech|snatch|frenzy>`.
 *
 * Mirrored stock code (AGENTS.md credit rule, rule 36): src/server/scripts/EasternKingdoms/ZulGurub/boss_jeklik.cpp
 * (AzerothCore; git log authors Yehonal, Kitzunu, Kargatum, Nefertumm, Maelthyr, Francesco Borzi, KJack,
 * Winfidonarleyan, Ragelezz, killerwife, IntelligentQuantum, Grimdhex, EricksOliveira, Andrew): the ledger's rider
 * spawn point and its loop path 147500 re-issued whenever the rider stops (npc_batrider's boss mode), the Green
 * Channeling idle aura on her ledge and her yells; rewritten against the raid frame, nothing copied verbatim.
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "ChatCommand.h"
#include "Containers.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitRaid.h"
#include "JeklikFight.h"
#include "JeklikLogic.h"
#include "Map.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Random.h"
#include "ScriptedCreature.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "ThreatManager.h"
#include "ZulGurubDrillTags.h"
#include "ZulGurubKit.h"
#include "ZulGurubRework.h"
#include "ZulGurubTestCommand.h"
#include <algorithm>
#include <cmath>
#include <deque>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <vector>

using namespace Acore::ChatCommands;
using namespace ZulGurubRework;
using namespace ZgJeklik;
using BossMechanics::MechanicHandle;

// The live tags are the drill's (LESSONS Z18: one table both sides read).
static_assert(kTagShriek == BossMechanics::Drill::kZgTagShriek, "drill tag JK2");
static_assert(kTagLiquidFire == BossMechanics::Drill::kZgTagLiquidFire, "drill tag JK5");
static_assert(kTagBurningWake == BossMechanics::Drill::kZgTagBurningWake, "drill tag JK12");
static_assert(kTagDive >= BossMechanics::Drill::kZgFirstJeklikTag
    && kTagScream < BossMechanics::Drill::kZgFirstVenoxisTag, "JK tags inside the Jeklik block");

namespace
{
    uint32 constexpr kNever = std::numeric_limits<uint32>::max();
    // The raid's loot (WP L-1): max(1, floor(held / 5)) distinct items of this pool at OnKill, the Normal pool or the
    // Heroic pool (reference_loot_template; apps/dbc-tools/source/items/zul_gurub_loot.py).
    uint32 constexpr kLootListNormal = 1700902;
    uint32 constexpr kLootListHeroic = 1700903;
    // The must-land bars (the Shriek, the Scream) skip the school lockout of a kicked Flay or Great Heal (rule 20).
    TriggerCastFlags constexpr kBarCastFlags = TRIGGERED_IGNORE_GCD;
    // Stock idle look on her ledge (creature_addon of guid 49199).
    uint32 constexpr SPELL_GREEN_CHANNELING = 13540;

    enum Points : uint32
    {
        POINT_INTRO = 1,
        POINT_INTRO_LAND,
        POINT_TAKEOFF,
        POINT_DIVE_START,
        POINT_DIVE_END,
        POINT_HOVER,
        POINT_LAND,
        POINT_SNATCH,
    };

    float constexpr kTwoPi = 2.f * DungeonKit::kPi;

    Milliseconds Ms(uint32 ms)
    {
        return Milliseconds(ms);
    }

    Point2 P2(WorldObject const* o)
    {
        return { o->GetPositionX(), o->GetPositionY() };
    }

    // The floor under (x, y), searched from above `refZ`; `refZ` when nothing is found.
    float FloorZ(WorldObject const* o, float x, float y, float refZ)
    {
        float const z = o->GetMap()->GetHeight(o->GetPhaseMask(), x, y, refZ + 8.f, true, 40.f);
        return z > INVALID_HEIGHT ? z : refZ;
    }

    Position GroundSpot()
    {
        return Position(kJeklikGroundSpot.x, kJeklikGroundSpot.y, kJeklikGroundSpot.z, kJeklikGroundSpot.o);
    }

    // The players' auras of the fight, stripped from every player on the map at its end (the frame, rule 4).
    std::vector<uint32> const kPlayerAuras{ SPELL_DEAFENED, SPELL_DIVE_KNOCKDOWN, SPELL_SHADOW_WORD_PAIN,
        SPELL_SCREAM_FEAR, SPELL_DRAINED, SPELL_SNATCH_HOLD, SPELL_MIND_FLAY };

    DungeonKit::RaidBossSpec JeklikSpec()
    {
        DungeonKit::RaidBossSpec spec;
        spec.dungeon = kLogDungeon;
        spec.key = kKey;
        spec.healthPerPlayer = kHealthPerPlayer;
        spec.heroicHealthPerPlayer = kHeroicHealthPerPlayer;
        spec.fightAuras = kPlayerAuras;
        return spec;
    }

    DungeonKit::ArenaGuard MakeArena()
    {
        DungeonKit::LeashSpec leash;
        leash.bossGraceMs = Tune::kLeashGraceMs;
        leash.noTargetInsideMs = Tune::kLeashNoTargetMs;
        leash.switchToInside = true;
        DungeonKit::Arena arena(DungeonKit::ArenaRegion::Circle({ kJeklikGroundSpot.x, kJeklikGroundSpot.y },
            Tune::kArenaRadiusYd, Tune::kArenaZMin, Tune::kArenaZMax));
        return DungeonKit::ArenaGuard(arena, DungeonKit::LeashPreset("zg jeklik arena", leash));
    }

    // One Dive in flight (JK3, JK4, JK12): the lanes, the shade, the strike and the boom.
    struct DiveState
    {
        Lane lane;
        float z = 0.f;
        std::optional<Lane> cross;
        float crossZ = 0.f;
        bool wake = false;
        ObjectGuid shade;
        uint32 strikeAt = 0;
        uint32 boomAt = 0;
        bool struck = false;
    };

    struct RiderState
    {
        ObjectGuid guid;
        uint32 nextBombAt = 0;
    };

    struct BatState
    {
        ObjectGuid guid;
        bool called = false;
        uint32 calledAt = 0;
    };

    // A fire's look, summoned when its bomb lands (or now, for a wake).
    struct PendingLook
    {
        Position at;
        uint32 dueAt = 0;
        uint32 lifeMs = 0;      // 0: until the fight ends
        uint32 spell = 0;
        uint32 patch = 0;       // the Liquid Fire patch it shows (FirePatch::id; 0: a wake look)
    };

    // A burning Liquid Fire patch (GAP-1, ruling 2): its circle and its look go out together.
    struct FirePatch
    {
        uint32 id = 0;
        uint32 circle = 0;      // the fire set's circle id (0: the set refused it)
        uint32 endsAt = 0;      // the fight clock it burns out at (0: never)
        ObjectGuid look;        // empty until the look lands (2 s after the bomb)
    };

    // Everything one pull owns (RB-1: reset as one value at the pull and in OnFightEnd; nothing is saved, RB-2).
    struct FightState
    {
        uint32 clock = 0;
        Stage stage = Stage::Idle;
        uint32 stageAt = 0;
        uint32 cycleStart = kNever;         // her first landing
        uint32 run = 0;

        // the intro and the landings
        uint32 introBy = kNever;
        uint32 introRelaunches = 0;         // BR-VJ: the intro flight launched again after something replaced it
        MechanicHandle landGather;          // BR-VJ (normal): the gather on her landing spot, open until she lands
        bool landGatherDone = false;        // this run's gather has opened
        uint32 landBy = kNever;
        ObjectGuid tank;                    // her victim at the takeoff: she lands on it

        // the ground kit
        std::size_t beat = 0;
        std::deque<GroundCast> slotQueue;
        bool slotCasting = false;
        uint32 slotSpell = 0;

        // the Shriek
        uint32 shriekEndAt = kNever;
        bool shriekPack = true;
        bool shriekTakeoff = true;

        // the air
        uint32 airStart = 0;
        DivePlan plan;
        uint32 nextDive = 0;
        std::vector<DiveState> dives;
        bool snatchDone = false;
        std::optional<Position> pendingMove;    // a lane start she flies to once the strike before has passed
        uint32 moveFreeAt = 0;

        // the Snatch
        ObjectGuid snatchTarget;
        uint32 snatchStart = 0;
        uint32 snatchUntil = 0;
        uint64 snatchTaken = 0;
        SnatchRules snatchRules;
        Stage afterSnatch = Stage::Air;

        // the bombing run, the pack, the fire
        std::vector<RiderState> riders;
        uint32 riderPaceMs = 0;             // 0: the stage's pace
        std::vector<BatState> bats;
        std::deque<ObjectGuid> looks;
        std::vector<PendingLook> pendingLooks;
        MechanicHandle fireSet;
        MechanicHandle wakeSet;
        std::optional<uint32> fireLifeMs;   // the hard mode's (0: forever)
        uint32 patches = 0;
        std::deque<FirePatch> firePatches;  // the burning patches, oldest first
        uint32 nextPatchId = 1;
        uint32 maxFirePatches = Tune::kMaxFirePatches;
        uint32 burnedOut = 0;               // patches put out early by the cap

        // the hard enrage and the hard mode
        bool frenzy = false;
        bool hmThresholdDone = false;
        float hmThresholdPct = 0.f;
        bool frozen = false;
        bool batForm = false;
        float healPct = 0.f;                // the Blood Feast cast in progress
        std::vector<MechanicHandle> tracked;
        std::vector<ObjectGuid> trackedSummons;

        // counts (the kill line, `.dbtest zg jeklik state`)
        uint32 shrieks = 0;
        uint32 deafened = 0;
        uint32 divesFlown = 0;
        uint32 booms = 0;
        uint32 bombs = 0;
        uint32 batsSummoned = 0;
        uint32 landGathers = 0;
        uint32 batsEaten = 0;
        uint32 batBurns = 0;
        uint32 pains = 0;
        uint32 flays = 0;
        uint32 heals = 0;
        uint32 screams = 0;
        uint32 leeches = 0;
        uint32 snatches = 0;
        uint32 skipped = 0;
        uint32 kicked = 0;
    };
}

char const* ZgJeklik::StageName(Stage stage)
{
    switch (stage)
    {
        case Stage::Idle:
            return "idle";
        case Stage::Intro:
            return "intro";
        case Stage::Ground:
            return "ground";
        case Stage::Shriek:
            return "shriek";
        case Stage::Air:
            return "air";
        case Stage::Snatch:
            return "snatch";
        case Stage::Landing:
            return "landing";
        case Stage::HardMode:
            return "hardmode";
    }
    return "?";
}

namespace
{
    JeklikHardModeFactory& HardModeFactory()
    {
        static JeklikHardModeFactory factory;
        return factory;
    }
}

void ZgJeklik::RegisterJeklikHardMode(JeklikHardModeFactory factory)
{
    HardModeFactory() = std::move(factory);
}

bool ZgJeklik::HasJeklikHardMode()
{
    return static_cast<bool>(HardModeFactory());
}

std::unique_ptr<JeklikHardMode> ZgJeklik::CreateJeklikHardMode(Creature* boss)
{
    JeklikHardModeFactory const& factory = HardModeFactory();
    return factory ? factory(boss) : nullptr;
}

// High Priestess Jeklik 14517
struct boss_jeklik_rework : public DungeonKit::RaidBossAI, public JeklikFight
{
    explicit boss_jeklik_rework(Creature* creature) : RaidBossAI(creature, kSlot, JeklikSpec()), _arena(MakeArena())
    {
    }

    static boss_jeklik_rework* Of(Unit* unit)
    {
        Creature* c = unit ? unit->ToCreature() : nullptr;
        if (!c || c->GetEntry() != kEntry || !c->IsAIEnabled)
            return nullptr;
        return dynamic_cast<boss_jeklik_rework*>(c->AI());
    }

    // Df-8, rule 32: the offering latched by the instance at this pull (heroic only; the frame ANDs it with heroic).
    bool IsHardModePull() const override
    {
        return ZulGurubKit::IsHardModePull(me, kSlot);
    }

    uint32 HealthPerPlayer() const override
    {
        if (HardMode() && HasJeklikHardMode())
            return kHardModeHealthPerPlayer;
        return RaidBossAI::HealthPerPlayer();
    }

    // ---- the spell scripts' numbers -------------------------------------------------------------------------------

    // A percent hit of hers (the reference row, the tank row on her tank; rule 2).
    float HitPctFor(uint32 spellId) const
    {
        switch (spellId)
        {
            case SPELL_SHRIEK_HIT:
                return Frenzied(Pct(Heroic(), Tune::kShriekPct, Tune::kHeroicShriekPct), _f.frenzy);
            case SPELL_SONIC_BOOM:
                return Frenzied(Pct(Heroic(), Tune::kSonicBoomPct, Tune::kHeroicSonicBoomPct), _f.frenzy);
            case SPELL_BLOOD_LEECH:
                return Frenzied(Tune::kLeechTankPct, _f.frenzy);
            default:
                return 0.f;
        }
    }

    // A periodic tick of hers (Pain, Flay, the Snatch).
    float TickPctFor(uint32 spellId) const
    {
        switch (spellId)
        {
            case SPELL_SHADOW_WORD_PAIN:
                return Frenzied(Tune::kPainTickPct, _f.frenzy);
            case SPELL_MIND_FLAY:
                return Frenzied(Tune::kFlayPct, _f.frenzy);
            case SPELL_SNATCH_HOLD:
                return Frenzied(Tune::kSnatchPct, _f.frenzy);
            default:
                return 0.f;
        }
    }

    // Her percent heals.
    float HealPctFor(uint32 spellId) const
    {
        if (spellId == SPELL_GREAT_HEAL)
            return Tune::kGreatHealPct;
        if (spellId == SPELL_BLOOD_FEAST)
            return _f.healPct;
        return 0.f;
    }

    // ---- JeklikFight (D1H's view) ---------------------------------------------------------------------------------

    Creature* Jeklik() override { return me; }
    bool Heroic() const override { return RaidBossAI::Heroic(); }
    uint32 Clamped() const override { return RaidBossAI::Clamped(); }
    uint32 Targets(uint32 perK) const override { return RaidBossAI::Targets(perK); }
    uint32 FightMs() const override { return _f.clock; }
    uint32 CycleMs() const override { return _f.cycleStart == kNever ? 0 : _f.clock - _f.cycleStart; }
    Stage CurrentStage() const override { return _f.stage; }
    uint32 Run() const override { return _f.run; }

    std::vector<Player*> FightPlayers() override
    {
        std::vector<Player*> out;
        Position const spot = GroundSpot();
        for (auto const& ref : me->GetMap()->GetPlayers())
        {
            Player* p = ref.GetSource();
            if (!p || !p->IsAlive() || p->IsGameMaster() || !p->IsInWorld())
                continue;
            if (p->GetExactDist2d(spot.GetPositionX(), spot.GetPositionY()) > Tune::kRoomRadiusYd)
                continue;
            if (p->GetPositionZ() < Tune::kArenaZMin || p->GetPositionZ() > Tune::kArenaZMax)
                continue;
            if (p->GetGUID() == _f.snatchTarget)
                continue;   // rule 14: a held player is the Snatch's alone
            out.push_back(p);
        }
        return out;
    }

    bool InMechanic() const override
    {
        return _f.stage == Stage::Shriek || _f.stage == Stage::Snatch || !_f.dives.empty();
    }

    bool TakeOver(char const* why) override
    {
        if (!InFight() || InMechanic())
            return false;
        _f.stage = Stage::HardMode;
        _f.stageAt = _f.clock;
        _f.slotQueue.clear();
        me->InterruptNonMeleeSpells(false);
        LogCycle("takeover", Acore::StringFormat("why={} run={} riders={} patches={}", why, _f.run,
            _f.riders.size(), LiveFirePatches()));
        RefreshDescriptor();
        return true;
    }

    void SetBatForm(bool attackable) override
    {
        _f.batForm = true;
        me->SetDisplayId(kDisplayBatForm);
        me->SetCanFly(true);
        me->SetDisableGravity(true);
        me->AttackStop();
        me->SetReactState(REACT_PASSIVE);
        SetAttackable(attackable);
    }

    void ClearThreatAndFreeze() override
    {
        if (!_f.frozen)
        {
            _f.frozen = true;
            me->ApplySpellImmune(0, IMMUNITY_EFFECT, SPELL_EFFECT_ATTACK_ME, true);
            me->ApplySpellImmune(0, IMMUNITY_STATE, SPELL_AURA_MOD_TAUNT, true);
            Log("freeze");
        }
        me->GetThreatMgr().ResetAllThreat();
    }

    void HoverAt(Position const& point) override
    {
        _f.pendingMove.reset();
        me->GetMotionMaster()->Clear();
        me->GetMotionMaster()->MovePoint(POINT_HOVER, point.GetPositionX(), point.GetPositionY(),
            point.GetPositionZ(), FORCED_MOVEMENT_NONE, Tune::kRepositionSpeed, 0.f, false);
    }

    bool Shriek(bool pack) override
    {
        // After TakeOver only: the cycle's own Shriek is a takeoff.
        if (!InFight() || InMechanic() || _f.stage != Stage::HardMode)
            return false;
        StartShriek(pack, false);
        return true;
    }

    bool Dive(Lane const& lane, bool shade, bool wake) override
    {
        if (!InFight() || _f.stage == Stage::Shriek || _f.stage == Stage::Snatch)
            return false;
        float const z = FloorZ(me, lane.from.x, lane.from.y, me->GetPositionZ());
        std::optional<Lane> cross;
        if (shade)
            cross = CrossLaneFor(lane, z);
        StartDive(lane, z, cross, wake, false);
        return true;
    }

    bool Snatch(Player* target, SnatchRules const& rules) override
    {
        if (!InFight() || !target || InMechanic())
            return false;
        return StartSnatch(target, rules, _f.stage);
    }

    bool Snatching() const override { return _f.stage == Stage::Snatch; }

    uint32 Riders() const override { return uint32(_f.riders.size()); }

    void SetRiders(uint32 count) override
    {
        if (count > _f.riders.size())
            EnsureRiders(count, RiderPace());
        else
            ReleaseRiders(count);
    }

    void SetRiderPaceMs(uint32 ms) override
    {
        _f.riderPaceMs = ms;
        Log("rider-pace", Acore::StringFormat("ms={}", ms));
    }

    void SetFireLifeMs(uint32 ms) override
    {
        _f.fireLifeMs = ms;
        Log("fire-life", Acore::StringFormat("ms={}", ms));
    }

    void SetMaxFirePatches(uint32 cap) override
    {
        _f.maxFirePatches = std::max<uint32>(cap, 1);
        Log("fire-cap", Acore::StringFormat("patches={}", _f.maxFirePatches));
    }

    uint32 LiveFirePatches() const override
    {
        uint32 n = 0;
        for (FirePatch const& f : _f.firePatches)
            if (!f.endsAt || f.endsAt > _f.clock)
                ++n;
        return n;
    }

    void Track(MechanicHandle handle) override
    {
        if (handle)
            _f.tracked.push_back(handle);
    }

    void TrackSummon(Creature* summon) override
    {
        if (summon)
            _f.trackedSummons.push_back(summon->GetGUID());
    }

    void RefreshDescriptor() override
    {
        Mechanic::Describe(me, MakeDescriptor());
    }

    void Say(uint8 group, WorldObject const* target = nullptr) override
    {
        Talk(group, target);
    }

    void Log(char const* mechanic, std::string const& detail = {}) override
    {
        RaidBossAI::Log(mechanic, detail);
    }

    void LogCycle(char const* mechanic, std::string const& detail = {}) override
    {
        RaidBossAI::LogCycle(mechanic, detail);
    }

    // ---- engine hooks the frame leaves open ----------------------------------------------------------------------

    void DamageTaken(Unit* attacker, uint32& damage, DamageEffectType type, SpellSchoolMask mask) override
    {
        BossAI::DamageTaken(attacker, damage, type, mask);
        if (!InFight())
            return;
        if (_f.stage == Stage::Snatch && _f.snatchRules.damageTakenPct != 100.f)
            damage = uint32(double(damage) * double(_f.snatchRules.damageTakenPct) / 100.0);
        if (_hm)
            _hm->OnDamageTaken(*this, attacker, damage);
        if (_f.stage == Stage::Snatch)
            _f.snatchTaken += damage;
    }

    void MovementInform(uint32 type, uint32 id) override
    {
        if (type != POINT_MOTION_TYPE && type != EFFECT_MOTION_TYPE)
            return;
        if (id >= kHardModePointBase)
        {
            if (_hm)
                _hm->OnMovementInform(*this, type, id);
            return;
        }
        if (!InFight())
            return;
        if (id == POINT_INTRO && _f.stage == Stage::Intro)
            me->GetMotionMaster()->MoveLand(POINT_INTRO_LAND, FloorPos(GroundSpot()), Tune::kLandSpeed);
        else if (id == POINT_INTRO_LAND && _f.stage == Stage::Intro)
            BeginGround("intro");
        else if (id == POINT_LAND && _f.stage == Stage::Landing)
            BeginGround("landed");
    }

    void JustReachedHome() override
    {
        BossAI::JustReachedHome();
        RestOnLedge();
    }

    void OnSpellFailed(SpellInfo const* spell) override
    {
        if (!spell || !InFight())
            return;
        // Rule 21: a kicked cast started nothing (its effect never landed); the slot opens for the next.
        if (spell->Id == SPELL_GREAT_HEAL || spell->Id == SPELL_MIND_FLAY)
        {
            ++_f.kicked;
            LogCycle(spell->Id == SPELL_GREAT_HEAL ? "great-heal" : "flay", "stopped");
        }
        if (_f.slotCasting && spell->Id == _f.slotSpell)
            _f.slotCasting = false;
    }

    void OnSpellCast(SpellInfo const* spell) override
    {
        if (!spell || !InFight())
            return;
        if (_f.slotCasting && spell->Id == _f.slotSpell && spell->Id != SPELL_MIND_FLAY)
            _f.slotCasting = false;
        if (spell->Id == SPELL_GREAT_HEAL)
            LogCycle("great-heal", Acore::StringFormat("landed pct={:.0f}", Tune::kGreatHealPct));
    }

    // ---- `.dbtest zg jeklik ...` -----------------------------------------------------------------------------------

    bool TestShriek()
    {
        if (!InFight() || _f.stage != Stage::Ground)
            return false;
        me->InterruptNonMeleeSpells(false);
        StartShriek(true, true);
        return true;
    }

    bool TestLand()
    {
        if (!InFight() || (_f.stage != Stage::Air))
            return false;
        _f.dives.clear();
        _f.nextDive = _f.plan.count;
        _f.snatchDone = true;
        Land();
        return true;
    }

    bool TestDive()
    {
        if (!InFight() || _f.stage != Stage::Air)
            return false;
        return CycleDive(true);
    }

    bool TestBomb()
    {
        if (!InFight() || _f.riders.empty())
            return false;
        for (RiderState& r : _f.riders)
            r.nextBombAt = _f.clock;
        return true;
    }

    bool TestBats()
    {
        if (!InFight())
            return false;
        SummonPack();
        return true;
    }

    bool TestGround(GroundCast cast)
    {
        if (!InFight() || _f.stage != Stage::Ground)
            return false;
        if (UsesCastSlot(cast))
            _f.slotQueue.push_front(cast);
        else
            FireInstant(cast);
        return true;
    }

    bool TestSnatch()
    {
        if (!InFight() || !Heroic() || _f.stage != Stage::Air)
            return false;
        std::vector<Player*> pool = FightPlayers();
        if (pool.empty())
            return false;
        SnatchRules rules;
        return StartSnatch(Acore::Containers::SelectRandomContainerElement(pool), rules, Stage::Air);
    }

    bool TestFrenzy()
    {
        if (!InFight() || _f.frenzy)
            return false;
        Frenzy();
        return true;
    }

    void PrintState(ChatHandler* handler)
    {
        uint32 const now = _f.clock;
        handler->PSendSysMessage("jeklik: {} | stage {} for {}s, cycle {}s, run {}, frenzy {}, heroic {}, hardmode {}",
            StateLine(), StageName(_f.stage), (now - _f.stageAt) / 1000, CycleMs() / 1000, _f.run, _f.frenzy ? 1 : 0,
            Heroic() ? 1 : 0, HardMode() ? 1 : 0);
        handler->PSendSysMessage("jeklik: dives {}/{} (spacing {}ms, pending {}), riders {} (pace {}ms), bats {}, "
            "fire patches {} (looks {}), snatch {}", _f.nextDive, _f.plan.count, _f.plan.spacingMs, _f.dives.size(),
            _f.riders.size(), RiderPace(), _f.bats.size(), LiveFirePatches(), _f.looks.size(),
            _f.snatchTarget.IsEmpty() ? "-" : _f.snatchTarget.ToString());
        handler->PSendSysMessage("jeklik: shrieks {} deafened {} dives {} booms {} bombs {} bats {}/{} eaten {} burned "
            "{} pains {} flays {} heals {} screams {} leeches {} snatches {} skipped {} kicked {}", _f.shrieks,
            _f.deafened, _f.divesFlown, _f.booms, _f.bombs, _f.batsSummoned, _f.bats.size(), _f.batsEaten,
            _f.batBurns, _f.pains, _f.flays, _f.heals, _f.screams, _f.leeches, _f.snatches, _f.skipped, _f.kicked);
    }

protected:
    void OnReset() override
    {
        me->SetReactState(REACT_PASSIVE);   // stock: she waits on her ledge until attacked
        me->SetCombatMovement(true);
        if (me->GetExactDist(&me->GetHomePosition()) < 5.f)
            RestOnLedge();
    }

    void OnPull(Unit* /*who*/) override
    {
        _f = FightState{};
        _arena.Reset();
        Talk(SAY_AGGRO);
        me->RemoveAurasDueToSpell(SPELL_GREEN_CHANNELING);
        me->ClearEmoteState();

        if (HardMode())
        {
            _hm = CreateJeklikHardMode(me);
            if (!_hm)
                Log("hardmode", "WARN no D1H factory registered: the plain heroic runs");
        }
        _f.hmThresholdPct = _hm ? _hm->ThresholdPct(*this) : 0.f;

        RefreshDescriptor();
        // JK5 the lasting fire and JK12 the wake: one ZoneSet each (section 7 #3 A), live until the encounter ends.
        // BR-VJ ruling 4: the fire is Crossable (both difficulties): bots keep out of it, but a melee or ring route
        // with no clean way may walk through it (BossMechanics.Bots.Route.CrossLastingMs) instead of stranding.
        _f.fireSet = Mechanic::ZoneSet(me, BossMechanics::ZoneSets::Spec().Tick(Ms(Tune::kFireTickMs)).ZTolerance(8.f))
            .Damage(Tune::kFirePct).TankDamage(Tune::kFirePct).School(SPELL_SCHOOL_FIRE).Spell(SPELL_FIRE_BURN)
            .Color(BossMechanics::Color::Orange).Tag(kTagLiquidFire).Crossable();
        if (Heroic())
            _f.wakeSet = Mechanic::ZoneSet(me, BossMechanics::ZoneSets::Spec().Tick(Ms(Tune::kFireTickMs))
                .ZTolerance(8.f)).Damage(Tune::kWakePct).TankDamage(Tune::kWakePct).School(SPELL_SCHOOL_FIRE)
                .Spell(SPELL_WAKE_BURN).Color(BossMechanics::Color::Orange).Tag(kTagBurningWake);

        // JK1: up from the ledge, to the ground spot.
        SetStage(Stage::Intro);
        SetBatForm(false);
        FlyIntro("pull");

        if (_hm)
            _hm->OnEngage(*this);
        Log("plan", Acore::StringFormat("ground={}s air={}s riders={}+run bats={} pain={} fire={} wake={} "
            "fire_life={}s fire_crossable=1 land_gather={}", Tune::kGroundMs / 1000, AirMs(Heroic()) / 1000,
            Targets(Tune::kRidersPerK), Targets(Tune::kBatsPerK), PainTargets(Targets(5)), _f.fireSet ? 1 : 0,
            _f.wakeSet ? 1 : 0, FireLife() / 1000, Heroic() ? 0 : 1));
    }

    std::string PullDetail() const override
    {
        return Acore::StringFormat("riders={} bats={} pain={}", RaidBossAI::Targets(Tune::kRidersPerK),
            RaidBossAI::Targets(Tune::kBatsPerK), PainTargets(RaidBossAI::Targets(5)));
    }

    std::string KillDetail() const override
    {
        return Acore::StringFormat("runs={} dives={} shrieks={} deafened={} bombs={} bats_eaten={} snatches={} "
            "frenzy={} kicked={}", _f.run, _f.divesFlown, _f.shrieks, _f.deafened, _f.bombs, _f.batsEaten,
            _f.snatches, _f.frenzy ? 1 : 0, _f.kicked);
    }

    void OnKill(Unit* /*killer*/) override
    {
        Talk(SAY_DEATH);
        AddLoot(Heroic() ? kLootListHeroic : kLootListNormal);  // rule 1: the one allowed loot add
    }

    bool ZoneSummon(Creature* summon) const override
    {
        // Only the pack fights; riders, the shade and the fire looks are kit helpers (KT-R risk note).
        return summon && summon->GetEntry() == NPC_JEKLIK_BAT;
    }

    void OnSummoned(Creature* summon) override
    {
        if (summon && summon->GetEntry() == NPC_JEKLIK_BAT)
            ApplyAddHealth(summon, BatHealth(Heroic()));
    }

    void OnFightEnd(DungeonKit::Raid::FightEnd why) override
    {
        bool const died = why == DungeonKit::Raid::FightEnd::Kill;
        EndSnatch("end", true);
        if (_hm)
            _hm->OnEnd(*this, died);
        for (MechanicHandle const& h : _f.tracked)
            Mechanic::Cancel(me, h);
        if (_f.fireSet)
            Mechanic::Cancel(me, _f.fireSet);
        if (_f.wakeSet)
            Mechanic::Cancel(me, _f.wakeSet);
        for (ObjectGuid const& g : _f.trackedSummons)
            if (Creature* c = ObjectAccessor::GetCreature(*me, g))
                c->DespawnOrUnsummon();
        me->RemoveAurasDueToSpell(SPELL_FRENZY);
        me->RemoveAurasDueToSpell(SPELL_SNATCH_CHAIN);
        if (_f.frozen)
        {
            me->ApplySpellImmune(0, IMMUNITY_EFFECT, SPELL_EFFECT_ATTACK_ME, false);
            me->ApplySpellImmune(0, IMMUNITY_STATE, SPELL_AURA_MOD_TAUNT, false);
        }
        SetAttackable(true);
        LogCycle("end", Acore::StringFormat("stage={} run={} dives={} shrieks={} bombs={} fire_out={} bats={} "
            "eaten={} snatches={} frenzy={} died={}", StageName(_f.stage), _f.run, _f.divesFlown, _f.shrieks,
            _f.bombs, _f.burnedOut, _f.batsSummoned, _f.batsEaten, _f.snatches, _f.frenzy ? 1 : 0, died ? 1 : 0));
        if (died)
        {
            // The corpse falls to the floor in her own shape.
            me->SetCanFly(false);
            me->SetDisableGravity(false);
            me->SetDisplayId(me->GetNativeDisplayId());
        }
        else
        {
            // RB-1, Df-7: the evade flies her home to the ledge (not on the mesh; no despawn and respawn).
            me->SetDisplayId(kDisplayBatForm);
            me->SetCanFly(true);
            me->SetDisableGravity(true);
        }
        _hm.reset();
        _f = FightState{};
        _arena.Reset();
    }

    void OnBeat() override
    {
        uint32 const now = _f.clock;
        // JK1 the hard enrage, on the cycle's clock.
        if (!_f.frenzy && _f.cycleStart != kNever && now - _f.cycleStart >= Tune::kHardEnrageMs)
            Frenzy();
        BurnBats();
        PruneLooks();
        if (_f.stage == Stage::Snatch && _f.snatchRules.heal)
            Heal(Tune::kSnatchHealPct, "snatch");
        if (_f.frozen)
            me->GetThreatMgr().ResetAllThreat();
        if (_hm)
            _hm->OnBeat(*this);
    }

    void UpdateFight(uint32 diff) override
    {
        _f.clock += diff;
        uint32 const now = _f.clock;

        if (_hm && !_f.hmThresholdDone && _f.stage != Stage::Intro && me->HealthBelowPct(int32(_f.hmThresholdPct)))
        {
            _f.hmThresholdDone = true;
            LogCycle("threshold", Acore::StringFormat("pct={:.0f}", _f.hmThresholdPct));
            _hm->OnThreshold(*this);
        }

        switch (_f.stage)
        {
            case Stage::Intro:
                // BR-VJ: the intro is an effect spline (the flight, then the landing); anything else on her motion
                // master replaced it. Fly again from where she is (twice at most), and say what it was.
                if (now < _f.introBy && _f.introRelaunches < 2
                    && me->GetMotionMaster()->GetCurrentMovementGeneratorType() != EFFECT_MOTION_TYPE)
                {
                    ++_f.introRelaunches;
                    LogCycle("intro", Acore::StringFormat("replaced motion={} relaunch={} at=({:.1f}, {:.1f}, {:.1f})",
                        uint32(me->GetMotionMaster()->GetCurrentMovementGeneratorType()), _f.introRelaunches,
                        me->GetPositionX(), me->GetPositionY(), me->GetPositionZ()));
                    FlyIntro("relaunch");
                }
                if (now >= _f.introBy)
                {
                    Position const spot = FloorPos(GroundSpot());
                    me->NearTeleportTo(spot.GetPositionX(), spot.GetPositionY(), spot.GetPositionZ(),
                        me->GetOrientation());
                    BeginGround("intro-timeout");
                }
                break;
            case Stage::Ground:
                if (!_arena.Update(me, diff))
                    return;     // dragged off the bowl: evading
                UpdateGround(now);
                break;
            case Stage::Shriek:
                if (now >= _f.shriekEndAt)
                    ResolveShriek();
                break;
            case Stage::Air:
                UpdateAir(now);
                break;
            case Stage::Snatch:
                UpdateSnatch(now);
                break;
            case Stage::Landing:
                if (now >= _f.landBy)
                {
                    Position const spot = LandingSpot();
                    me->NearTeleportTo(spot.GetPositionX(), spot.GetPositionY(), spot.GetPositionZ(),
                        me->GetOrientation());
                    BeginGround("land-timeout");
                }
                break;
            default:
                break;
        }

        UpdateDives(now);
        UpdateRiders(now);
        UpdateBats(now);
        UpdateLooks(now);

        if (_hm)
            _hm->OnUpdate(*this, diff);

        if (_f.stage == Stage::Ground && !me->HasUnitState(UNIT_STATE_CASTING))
            DoMeleeAttackIfReady();
    }

private:
    // ---- small helpers --------------------------------------------------------------------------------------------

    void SetStage(Stage stage)
    {
        _f.stage = stage;
        _f.stageAt = _f.clock;
    }

    void SetAttackable(bool attackable)
    {
        if (attackable)
            me->RemoveUnitFlag(UNIT_FLAG_NOT_SELECTABLE | UNIT_FLAG_NON_ATTACKABLE);
        else
            me->SetUnitFlag(UNIT_FLAG_NOT_SELECTABLE | UNIT_FLAG_NON_ATTACKABLE);
    }

    Position FloorPos(Position const& p) const
    {
        return Position(p.GetPositionX(), p.GetPositionY(), FloorZ(me, p.GetPositionX(), p.GetPositionY(),
            p.GetPositionZ()), p.GetOrientation());
    }

    uint32 RiderPace() const
    {
        if (_f.riderPaceMs)
            return _f.riderPaceMs;
        return (_f.stage == Stage::Air || _f.stage == Stage::Shriek || _f.stage == Stage::Snatch)
            ? Tune::kBombEveryAirMs : Tune::kBombEveryGroundMs;
    }

    uint32 FireLife() const
    {
        if (_f.fireLifeMs)
            return *_f.fireLifeMs;
        uint32 const life = FireLifeFor(Heroic());     // BR-VJ: 20 s normal, 45 s heroic
        return _hm ? _hm->FireLifeMs(*this, life) : life;
    }

    uint32 WakeLife() const
    {
        return _hm ? _hm->WakeLifeMs(*this, Tune::kWakeMs) : Tune::kWakeMs;
    }

    std::vector<Player*> Pick(uint32 count, GuidSet const& exclude = GuidSet())
    {
        std::vector<Player*> pool;
        for (Player* p : FightPlayers())
            if (!exclude.count(p->GetGUID()))
                pool.push_back(p);
        if (pool.size() > count)
            Acore::Containers::RandomResize(pool, count);
        return pool;
    }

    void Heal(float pct, char const* why)
    {
        _f.healPct = pct;
        me->CastSpell(me, SPELL_BLOOD_FEAST, true);
        _f.healPct = 0.f;
        LogCycle("heal", Acore::StringFormat("why={} pct={:.1f}", why, pct));
    }

    void RestOnLedge()
    {
        if (me->IsInCombat() || !me->IsAlive())
            return;
        me->SetCanFly(false);
        me->SetDisableGravity(false);
        me->SetDisplayId(me->GetNativeDisplayId());
        SetAttackable(true);
        if (!me->HasAura(SPELL_GREEN_CHANNELING))
            me->CastSpell(me, SPELL_GREEN_CHANNELING, true);
    }

    BossMechanics::Descriptor MakeDescriptor()
    {
        BossMechanics::Descriptor d;
        // JK7, JK8: the interrupt list (Great Heal first).
        d.interrupts.emplace_back(kEntry, SPELL_GREAT_HEAL, 3);
        d.interrupts.emplace_back(kEntry, SPELL_MIND_FLAY, 2);
        // JK10's fear, then JK9's Pain (low priority: healed through).
        d.dispels.emplace_back(SPELL_SCREAM_FEAR, 2);
        d.dispels.emplace_back(SPELL_SHADOW_WORD_PAIN, 1);
        // JK11: the tanks trade at two Drained.
        d.tauntSwaps.emplace_back(kEntry, SPELL_DRAINED, uint8(Tune::kDrainedSwapStacks));
        // JK6: bats first, the off tank picks them up.
        d.targets.emplace_back(NPC_JEKLIK_BAT, 2, BossMechanics::Who::Dps);
        d.targets.emplace_back(NPC_JEKLIK_BAT, 2, BossMechanics::Who::AssistTank);
        // JK13: her over the bats while she holds a player.
        if (_f.stage == Stage::Snatch)
            d.targets.emplace_back(kEntry, 4, BossMechanics::Who::Dps);
        if (_hm)
            _hm->ConfigureDescriptor(*this, d);
        return d;
    }

    // ---- JK1 the cycle ---------------------------------------------------------------------------------------------

    // BR-VJ ruling 3: the intro flight is a straight effect spline (MoveTakeoff, no navmesh path). The point move it
    // replaces always asks the navmesh for a path (PointMovementGenerator launches MoveTo with generatePath on, its
    // own flag aside), and her ledge is an island the bowl does not join (NAVMESH 1), so the flight could end on the
    // ledge or stall to the 25 s backstop (run tr-20261206-122154-2: "ground why=intro-timeout"). The ledge channel
    // goes first: a cast holds a move.
    void FlyIntro(char const* why)
    {
        me->InterruptNonMeleeSpells(false);
        Position const spot = FloorPos(GroundSpot());
        Position const over(spot.GetPositionX(), spot.GetPositionY(), spot.GetPositionZ() + Tune::kIntroHoverYd,
            spot.GetOrientation());
        float const dist = me->GetExactDist(&over);
        me->GetMotionMaster()->Clear();
        me->GetMotionMaster()->MoveTakeoff(POINT_INTRO, over, Tune::kIntroSpeedYdPerSec, true);
        if (_f.introBy == kNever)
            _f.introBy = _f.clock + IntroTimeoutFor(dist);
        LogCycle("intro", Acore::StringFormat("fly why={} dist={:.1f} expect={}ms by={}ms", why, dist,
            IntroFlightMs(dist), _f.introBy - _f.stageAt));
    }

    void BeginGround(char const* why)
    {
        bool const first = _f.cycleStart == kNever;
        if (first)
            LogCycle("intro", Acore::StringFormat("landed why={} ms={} relaunches={}", why, _f.clock - _f.stageAt,
                _f.introRelaunches));
        CloseLandGather();
        if (first)
            _f.cycleStart = _f.clock;
        SetStage(Stage::Ground);
        _f.landBy = kNever;
        _f.introBy = kNever;
        _f.beat = 0;
        _f.slotQueue.clear();
        _f.slotCasting = false;
        _f.batForm = false;
        me->GetMotionMaster()->Clear();
        me->SetCanFly(false);
        me->SetDisableGravity(false);
        me->SetDisplayId(me->GetNativeDisplayId());
        SetAttackable(true);
        me->SetReactState(REACT_AGGRESSIVE);
        Unit* tank = _f.tank.IsEmpty() ? nullptr : ObjectAccessor::GetUnit(*me, _f.tank);
        if (!tank || !tank->IsAlive() || !me->IsValidAttackTarget(tank))
            tank = SelectTarget(SelectTargetMethod::MaxThreat, 0);
        if (tank)
            AttackStart(tank);
        // Ruling 22: 1 per 10 riders stay (heroic: all, at half pace).
        if (!_f.riders.empty())
        {
            uint32 const keep = GroundRiders(Targets(Tune::kGroundRidersPerK), uint32(_f.riders.size()), Heroic());
            ReleaseRiders(keep);
            Restagger(RiderPace());
        }
        CallBats();
        if (_f.frenzy && !me->HasAura(SPELL_FRENZY))
            me->AddAura(SPELL_FRENZY, me);
        LogCycle("ground", Acore::StringFormat("why={} first={} run={} cycle={}s riders={} tank={}", why,
            first ? 1 : 0, _f.run, CycleMs() / 1000, _f.riders.size(), tank ? tank->GetName() : "-"));
    }

    void UpdateGround(uint32 now)
    {
        uint32 const in = now - _f.stageAt;
        // The due beats: instants now, slot casts to the queue.
        while (_f.beat < kGroundBeats.size() && kGroundBeats[_f.beat].atMs <= in)
        {
            GroundCast const cast = kGroundBeats[_f.beat].cast;
            ++_f.beat;
            if (UsesCastSlot(cast))
                _f.slotQueue.push_back(cast);
            else
                FireInstant(cast);
        }
        // The slot: one cast at a time (rule 23); a cast that would run into the Shriek is skipped.
        if (_f.slotCasting && !me->HasUnitState(UNIT_STATE_CASTING))
            _f.slotCasting = false;
        if (!_f.slotCasting && !_f.slotQueue.empty() && !me->HasUnitState(UNIT_STATE_CASTING))
        {
            GroundCast const cast = _f.slotQueue.front();
            _f.slotQueue.pop_front();
            if (!CastStillFits(in, cast))
            {
                ++_f.skipped;
                LogCycle(GroundCastName(cast), Acore::StringFormat("skipped in={}ms", in));
            }
            else
                StartSlotCast(cast);
        }
        if (in >= Tune::kGroundMs)
        {
            if (me->HasUnitState(UNIT_STATE_CASTING))
                me->InterruptNonMeleeSpells(false);
            StartShriek(true, true);
        }
    }

    void FireInstant(GroundCast cast)
    {
        if (cast == GroundCast::Pain)
            CastPain();
        else if (cast == GroundCast::Leech)
            CastLeech();
    }

    void StartSlotCast(GroundCast cast)
    {
        switch (cast)
        {
            case GroundCast::Flay:
                CastFlay();
                break;
            case GroundCast::GreatHeal:
                CastGreatHeal();
                break;
            case GroundCast::Scream:
                CastScream();
                break;
            default:
                break;
        }
    }

    // JK9
    void CastPain()
    {
        GuidSet carriers;
        for (Player* p : FightPlayers())
            if (p->HasAura(SPELL_SHADOW_WORD_PAIN, me->GetGUID()))
                carriers.insert(p->GetGUID());
        uint32 const count = PainTargets(Targets(5));
        std::string names;
        for (Player* p : Pick(count, carriers))
        {
            me->CastSpell(p, SPELL_SHADOW_WORD_PAIN, true);
            names += (names.empty() ? "" : ",") + p->GetName();
        }
        ++_f.pains;
        LogCycle("pain", Acore::StringFormat("count={} targets={}", count, names));
    }

    // JK11
    void CastLeech()
    {
        Unit* tank = me->GetVictim();
        Player* player = tank ? tank->ToPlayer() : nullptr;
        if (!player || !player->IsAlive())
        {
            LogCycle("leech", "no tank");
            return;
        }
        me->CastSpell(player, SPELL_BLOOD_LEECH, true);
        Aura* drained = player->GetAura(SPELL_DRAINED, me->GetGUID());
        uint32 const stacks = std::min<uint32>((drained ? drained->GetStackAmount() : 0) + 1, Tune::kDrainedMaxStacks);
        if (!drained)
            drained = me->AddAura(SPELL_DRAINED, player);
        if (drained)
        {
            drained->SetStackAmount(uint8(stacks));
            drained->RefreshDuration();
        }
        Heal(Tune::kLeechHealPct, "leech");
        ++_f.leeches;
        LogCycle("leech", Acore::StringFormat("tank={} drained={} pct={:.0f}", player->GetName(), stacks,
            HitPctFor(SPELL_BLOOD_LEECH)));
    }

    // JK8
    void CastFlay()
    {
        // JK8 "a random player": her tank included (rule 13 names no exemption; R-PRI-A m5).
        std::vector<Player*> pool;
        for (Player* p : FightPlayers())
            if (me->GetExactDist2d(p) <= Tune::kFlayRangeYd && me->IsWithinLOSInMap(p))
                pool.push_back(p);
        if (pool.empty())
        {
            LogCycle("flay", "no target");
            return;
        }
        Player* target = Acore::Containers::SelectRandomContainerElement(pool);
        // RB-12: the channel's flags (0x08: a kick) also stop it on movement, so she stands first.
        me->StopMoving();
        SpellCastResult const result = me->CastSpell(target, SPELL_MIND_FLAY, false);
        if (result != SPELL_CAST_OK)
        {
            ++_f.skipped;
            LogCycle("flay", Acore::StringFormat("refused result={}", uint32(result)));
            return;
        }
        _f.slotCasting = true;
        _f.slotSpell = SPELL_MIND_FLAY;
        ++_f.flays;
        LogCycle("flay", Acore::StringFormat("target={} pct={:.0f}", target->GetName(), TickPctFor(SPELL_MIND_FLAY)));
    }

    // JK7
    void CastGreatHeal()
    {
        me->StopMoving();
        SpellCastResult const result = me->CastSpell(me, SPELL_GREAT_HEAL, false);
        if (result != SPELL_CAST_OK)
        {
            ++_f.skipped;
            LogCycle("great-heal", Acore::StringFormat("refused result={}", uint32(result)));
            return;
        }
        Talk(EMOTE_GREAT_HEAL);
        _f.slotCasting = true;
        _f.slotSpell = SPELL_GREAT_HEAL;
        ++_f.heals;
        LogCycle("great-heal", "cast");
    }

    // JK10
    void CastScream()
    {
        SpellCastResult const result = me->CastSpell(me, SPELL_SCREAM_BAR, kBarCastFlags);
        if (result != SPELL_CAST_OK)
        {
            ++_f.skipped;
            LogCycle("scream", Acore::StringFormat("refused result={}", uint32(result)));
            return;
        }
        Mechanic::Circle(me, me, Tune::kScreamRadiusYd, Ms(Tune::kScreamCastMs)).Rider(SPELL_SCREAM_FEAR)
            .School(SPELL_SCHOOL_SHADOW).Color(BossMechanics::Color::Purple).Tag(kTagScream);
        _f.slotCasting = true;
        _f.slotSpell = SPELL_SCREAM_BAR;
        ++_f.screams;
        LogCycle("scream", Acore::StringFormat("radius={:.0f}", Tune::kScreamRadiusYd));
    }

    // ---- JK2 Deafening Shriek and the takeoff ---------------------------------------------------------------------

    void StartShriek(bool pack, bool takeoff)
    {
        Unit* victim = me->GetVictim();
        if (takeoff)
            _f.tank = victim ? victim->GetGUID() : ObjectGuid::Empty;
        _f.slotQueue.clear();
        _f.slotCasting = false;
        _f.shriekPack = pack;
        _f.shriekTakeoff = takeoff;
        Stage const previous = _f.stage;
        SetStage(Stage::Shriek);
        if (takeoff)
        {
            _f.airStart = _f.clock;
            ++_f.run;
            _f.plan = PlanDives(_f.run, Heroic());
            _f.nextDive = 0;
            _f.snatchDone = !Heroic();
            me->AttackStop();
            me->SetReactState(REACT_PASSIVE);
            Talk(SAY_BOMBING_RUN);
        }
        if (me->CastSpell(me, SPELL_SHRIEK_BAR, kBarCastFlags) != SPELL_CAST_OK)
            LogCycle("shriek", "bar refused (the hit still lands)");
        Talk(EMOTE_SHRIEK);
        Mechanic::Quiet(me, GuidSet(), Ms(0), Ms(Tune::kShriekCastMs)).Tag(kTagShriek);
        _f.shriekEndAt = _f.clock + Tune::kShriekCastMs;
        ++_f.shrieks;
        LogCycle("shriek", Acore::StringFormat("n={} takeoff={} pack={} from={} run={} dives={} spacing={}ms",
            _f.shrieks, takeoff ? 1 : 0, pack ? 1 : 0, StageName(previous), _f.run, _f.plan.count,
            _f.plan.spacingMs));
    }

    void ResolveShriek()
    {
        _f.shriekEndAt = kNever;
        uint32 silenced = 0;
        uint32 hit = 0;
        for (Player* p : FightPlayers())
        {
            // Casting or channeling when it ends: silenced (instants are safe; ruling 15).
            if (p->IsNonMeleeSpellCast(false, false, true))
            {
                me->CastSpell(p, SPELL_DEAFENED, true);
                ++silenced;
            }
            me->CastSpell(p, SPELL_SHRIEK_HIT, true);
            ++hit;
        }
        _f.deafened += silenced;
        LogCycle("shriek", Acore::StringFormat("resolve hit={} deafened={} pct={:.0f}", hit, silenced,
            HitPctFor(SPELL_SHRIEK_HIT)));
        if (_f.shriekPack)
            SummonPack();
        if (_f.shriekTakeoff)
            TakeOff();
        else
            SetStage(Stage::HardMode);
    }

    void TakeOff()
    {
        SetStage(Stage::Air);
        _f.landGatherDone = false;
        SetBatForm(false);
        me->GetMotionMaster()->Clear();
        me->GetMotionMaster()->MoveTakeoff(POINT_TAKEOFF, me->GetPositionX(), me->GetPositionY(),
            me->GetPositionZ() + Tune::kHoverHeightYd);
        // JK5: 2 per 10 riders plus one more each run (ruling 24); the ones that stayed are reused.
        uint32 const riders = AirRiders(Targets(Tune::kRidersPerK), _f.run);
        EnsureRiders(riders, Tune::kBombEveryAirMs);
        Restagger(Tune::kBombEveryAirMs);
        LogCycle("takeoff", Acore::StringFormat("run={} riders={} dives={} first_strike={}ms spacing={}ms", _f.run,
            riders, _f.plan.count, _f.plan.firstStrikeMs, _f.plan.spacingMs));
    }

    // ---- JK3, JK4, JK12 the Dives ---------------------------------------------------------------------------------

    void UpdateAir(uint32 now)
    {
        uint32 const in = now - _f.airStart;
        if (_f.nextDive < _f.plan.count && in >= _f.plan.MarkAt(_f.nextDive))
        {
            if (!CycleDive(_f.nextDive == 0))
                LogCycle("dive", "no target");
            ++_f.nextDive;
        }
        // JK13 (H): after the last Dive's Sonic Boom, the run's rest is Snatch's.
        uint32 const airEnd = _f.airStart + AirMs(Heroic());
        if (!_f.snatchDone && _f.nextDive >= _f.plan.count && _f.dives.empty()
            && in >= _f.plan.LastStrike() + Tune::kSonicBoomDelayMs + Tune::kSnatchAfterDiveMs)
        {
            _f.snatchDone = true;
            if (airEnd > now + 2000)
            {
                std::vector<Player*> pool = FightPlayers();
                if (!pool.empty())
                {
                    SnatchRules rules;
                    rules.maxMs = std::min(Tune::kSnatchMaxMs, airEnd - now);
                    StartSnatch(Acore::Containers::SelectRandomContainerElement(pool), rules, Stage::Air);
                    return;
                }
            }
        }
        // BR-VJ ruling 3 (normal): the raid gathers on her landing spot for the run's last seconds.
        if (!Heroic() && !_f.landGatherDone && _f.nextDive >= _f.plan.count && _f.dives.empty())
        {
            uint32 const lastBoom = _f.plan.count ? _f.plan.LastStrike() + Tune::kSonicBoomDelayMs : 0;
            if (in >= LandGatherAt(AirMs(false), lastBoom))
                OpenLandGather(airEnd > now ? airEnd - now : 0);
        }
        if (now >= airEnd && _f.nextDive >= _f.plan.count && _f.dives.empty())
            Land();
    }

    // BR-VJ ruling 3 (normal only): a Stack on the tank she lands on (LandingSpot), no hit and no failure, open from
    // the run's last seconds until she lands (BeginGround cancels it). The bots gather on it, so the melee stand at
    // her landing spot instead of wherever the Dives and bombs left them; its get-in circle shows humans the spot.
    void OpenLandGather(uint32 leftMs)
    {
        _f.landGatherDone = true;
        Unit* tank = LandingTank();
        if (!tank)
        {
            LogCycle("land-gather", Acore::StringFormat("open run={} skipped=no-tank", _f.run));
            return;
        }
        uint32 const windowMs = leftMs + Tune::kLandGatherLandMs;
        _f.landGather = Mechanic::Stack(me, tank, Tune::kLandGatherYd, Ms(windowMs)).Tag(kTagLandGather);
        Track(_f.landGather);
        ++_f.landGathers;
        LogCycle("land-gather", Acore::StringFormat("open run={} on={} at=({:.1f}, {:.1f}) r={:.0f} left={}ms "
            "window={}ms", _f.run, tank->GetName(), tank->GetPositionX(), tank->GetPositionY(), Tune::kLandGatherYd,
            leftMs, windowMs));
    }

    // At the landing: how many of the raid stand within the gather's radius of her, then the gather goes.
    void CloseLandGather()
    {
        if (!_f.landGather)
            return;
        uint32 inside = 0;
        uint32 players = 0;
        for (Player* p : FightPlayers())
        {
            ++players;
            if (p->GetExactDist2d(me) <= Tune::kLandGatherYd)
                ++inside;
        }
        Mechanic::Cancel(me, _f.landGather);
        _f.landGather = MechanicHandle();
        LogCycle("land-gather", Acore::StringFormat("close run={} inside={} of={} r={:.0f}", _f.run, inside, players,
            Tune::kLandGatherYd));
    }

    // The cycle's Dive: a lane through a random player (H: and the crossing lane through another).
    bool CycleDive(bool emote)
    {
        std::vector<Player*> pick = Pick(1);
        if (pick.empty())
            return false;
        Player* target = pick.front();
        float const bearing = float(rand_norm()) * kTwoPi;
        Lane const lane = LaneThrough(P2(target), bearing, Tune::kDiveLengthYd);
        float const z = target->GetPositionZ();
        std::optional<Lane> cross;
        if (Heroic())
        {
            GuidSet exclude{ target->GetGUID() };
            std::vector<Player*> second = Pick(1, exclude);
            Player* other = second.empty() ? target : second.front();
            cross = LaneThrough(P2(other), CrossingBearing(bearing, float(rand_norm()) * 2.f - 1.f),
                Tune::kDiveLengthYd);
        }
        StartDive(lane, z, cross, Heroic(), emote);
        return true;
    }

    std::optional<Lane> CrossLaneFor(Lane const& lane, float /*z*/)
    {
        std::vector<Player*> pick = Pick(1);
        if (pick.empty())
            return std::nullopt;
        return LaneThrough(P2(pick.front()), CrossingBearing(lane.bearing, float(rand_norm()) * 2.f - 1.f),
            LaneLength(lane));
    }

    MechanicHandle DiveLine(Lane const& lane, float z, float pct)
    {
        Position const from(lane.from.x, lane.from.y, z);
        Position const to(lane.to.x, lane.to.y, z);
        return Mechanic::Line(me, from, to, Tune::kDiveWidthYd, Ms(Tune::kDiveWarnMs)).Damage(pct).TankDamage(pct)
            .School(SPELL_SCHOOL_NORMAL).Spell(SPELL_DIVE_HIT).Rider(SPELL_DIVE_KNOCKDOWN).Weakened()
            .ZTolerance(10.f).Color(BossMechanics::Color::Red).Tag(kTagDive);
    }

    void StartDive(Lane const& lane, float z, std::optional<Lane> const& cross, bool wake, bool emote)
    {
        float const pct = Frenzied(Pct(Heroic(), Tune::kDivePct, Tune::kHeroicDivePct), _f.frenzy);
        DiveState d;
        d.lane = lane;
        d.z = z;
        d.cross = cross;
        d.wake = wake;
        d.strikeAt = _f.clock + Tune::kDiveWarnMs;
        d.boomAt = d.strikeAt + Tune::kSonicBoomDelayMs;
        Track(DiveLine(lane, z, pct));
        if (cross)
        {
            d.crossZ = FloorZ(me, cross->from.x, cross->from.y, z);
            Track(DiveLine(*cross, d.crossZ, pct));
            if (Creature* shade = me->SummonCreature(NPC_HIREEK_SHADE, Position(cross->from.x, cross->from.y,
                d.crossZ + Tune::kDiveHeightYd, cross->bearing), TEMPSUMMON_TIMED_DESPAWN,
                Tune::kDiveWarnMs + 4000))
            {
                shade->SetCanFly(true);
                shade->SetDisableGravity(true);
                d.shade = shade->GetGUID();
            }
        }
        // She flies to the lane's start once the strike before has passed (the marker is the tell meanwhile).
        _f.pendingMove = Position(lane.from.x, lane.from.y, z + Tune::kDiveHeightYd, lane.bearing);
        _f.dives.push_back(d);
        if (emote)
            Talk(EMOTE_DIVE);
        LogCycle("dive", Acore::StringFormat("mark n={} run={} cross={} wake={} pct={:.0f} from=({:.1f}, {:.1f}) "
            "to=({:.1f}, {:.1f})", _f.divesFlown + uint32(_f.dives.size()), _f.run, cross ? 1 : 0, wake ? 1 : 0, pct,
            lane.from.x, lane.from.y, lane.to.x, lane.to.y));
    }

    void UpdateDives(uint32 now)
    {
        if (_f.pendingMove && now >= _f.moveFreeAt && _f.stage != Stage::Snatch)
        {
            Position const p = *_f.pendingMove;
            _f.pendingMove.reset();
            me->GetMotionMaster()->Clear();
            me->GetMotionMaster()->MovePoint(POINT_DIVE_START, p.GetPositionX(), p.GetPositionY(),
                p.GetPositionZ(), FORCED_MOVEMENT_NONE, Tune::kRepositionSpeed, p.GetOrientation(), false);
        }
        for (auto it = _f.dives.begin(); it != _f.dives.end();)
        {
            if (!it->struck && now >= it->strikeAt)
                StrikeDive(*it);
            if (it->struck && now >= it->boomAt)
            {
                SonicBoom();
                it = _f.dives.erase(it);
                if (_f.dives.empty() && !_f.pendingMove && _f.stage == Stage::Air)
                    me->GetMotionMaster()->MovePoint(POINT_HOVER, me->GetPositionX(), me->GetPositionY(),
                        me->GetPositionZ() + Tune::kHoverHeightYd, FORCED_MOVEMENT_NONE, Tune::kRepositionSpeed, 0.f,
                        false);
                continue;
            }
            ++it;
        }
    }

    void StrikeDive(DiveState& d)
    {
        d.struck = true;
        ++_f.divesFlown;
        float const flyMs = 1000.f * LaneLength(d.lane) / Tune::kDiveSpeed;
        _f.moveFreeAt = _f.clock + uint32(flyMs);
        me->GetMotionMaster()->Clear();
        me->NearTeleportTo(d.lane.from.x, d.lane.from.y, d.z + Tune::kDiveHeightYd, d.lane.bearing);
        me->GetMotionMaster()->MovePoint(POINT_DIVE_END, d.lane.to.x, d.lane.to.y, d.z + Tune::kDiveHeightYd,
            FORCED_MOVEMENT_NONE, Tune::kDiveSpeed, d.lane.bearing, false);
        me->CastSpell(me, SPELL_DIVE_TRAIL, true);
        if (d.cross && !d.shade.IsEmpty())
            if (Creature* shade = ObjectAccessor::GetCreature(*me, d.shade))
            {
                shade->CastSpell(shade, SPELL_DIVE_TRAIL, true);
                shade->GetMotionMaster()->MovePoint(POINT_DIVE_END, d.cross->to.x, d.cross->to.y,
                    d.crossZ + Tune::kDiveHeightYd, FORCED_MOVEMENT_NONE, Tune::kDiveSpeed, d.cross->bearing, false);
            }
        uint32 circles = 0;
        if (d.wake)
        {
            circles += Wake(d.lane, d.z);
            if (d.cross)
                circles += Wake(*d.cross, d.crossZ);
        }
        LogCycle("dive", Acore::StringFormat("strike n={} wake_circles={}", _f.divesFlown, circles));
        if (_hm)
            _hm->OnDiveStruck(*this, d.lane);
    }

    // JK12: the lane burns (circles along it in the wake set, looks every 15 yd).
    uint32 Wake(Lane const& lane, float z)
    {
        if (!_f.wakeSet)
            return 0;
        uint32 const life = WakeLife();
        uint32 n = 0;
        for (Point2 const& p : PointsAlong(lane, Tune::kWakeSpacingYd))
        {
            Position const at(p.x, p.y, FloorZ(me, p.x, p.y, z));
            if (Mechanic::ZoneSetAdd(me, _f.wakeSet, at, Tune::kWakeRadiusYd, Ms(0), Ms(life)))
                ++n;
        }
        for (Point2 const& p : PointsAlong(lane, Tune::kWakeLookSpacingYd))
            _f.pendingLooks.push_back({ Position(p.x, p.y, FloorZ(me, p.x, p.y, z)), _f.clock, life,
                SPELL_WAKE_LOOK });
        return n;
    }

    void SonicBoom()
    {
        uint32 hit = 0;
        for (Player* p : FightPlayers())
        {
            me->CastSpell(p, SPELL_SONIC_BOOM, true);
            ++hit;
        }
        ++_f.booms;
        LogCycle("sonic-boom", Acore::StringFormat("hit={} pct={:.0f}", hit, HitPctFor(SPELL_SONIC_BOOM)));
    }

    // ---- JK13 Snatch ----------------------------------------------------------------------------------------------

    bool StartSnatch(Player* target, SnatchRules const& rules, Stage after)
    {
        if (!target || !target->IsAlive())
            return false;
        _f.afterSnatch = after == Stage::Snatch ? Stage::Air : after;
        _f.snatchTarget = target->GetGUID();
        _f.snatchStart = _f.clock;
        _f.snatchUntil = _f.clock + rules.maxMs;
        _f.snatchTaken = 0;
        _f.snatchRules = rules;
        _f.pendingMove.reset();
        SetStage(Stage::Snatch);
        ++_f.snatches;
        SetAttackable(true);
        me->GetMotionMaster()->Clear();
        me->GetMotionMaster()->MovePoint(POINT_SNATCH, target->GetPositionX(), target->GetPositionY(),
            target->GetPositionZ() + Tune::kSnatchHoverYd, FORCED_MOVEMENT_NONE, Tune::kRepositionSpeed, 0.f, false);
        me->CastSpell(target, SPELL_SNATCH_HOLD, true);
        me->CastSpell(target, SPELL_SNATCH_CHAIN, true);
        Talk(EMOTE_SNATCH, target);
        RefreshDescriptor();
        LogCycle("snatch", Acore::StringFormat("start n={} player={} max={}ms drop={:.1f}% taken_x={:.0f}%",
            _f.snatches, target->GetName(), rules.maxMs, rules.dropPct, rules.damageTakenPct));
        return true;
    }

    void UpdateSnatch(uint32 now)
    {
        Player* target = ObjectAccessor::GetPlayer(*me, _f.snatchTarget);
        if (!target || !target->IsAlive() || !target->IsInWorld())
            EndSnatch("dead");
        else if (SnatchDrops(_f.snatchTaken, me->GetMaxHealth(), _f.snatchRules.dropPct))
            EndSnatch("dropped");
        else if (now >= _f.snatchUntil)
            EndSnatch("time");
    }

    void EndSnatch(char const* why, bool ending = false)
    {
        if (_f.snatchTarget.IsEmpty())
            return;
        if (Player* target = ObjectAccessor::GetPlayer(*me, _f.snatchTarget))
            target->RemoveAurasDueToSpell(SPELL_SNATCH_HOLD, me->GetGUID());
        me->InterruptNonMeleeSpells(true);
        me->RemoveAurasDueToSpell(SPELL_SNATCH_CHAIN);
        uint32 const held = _f.clock - _f.snatchStart;
        uint64 const taken = _f.snatchTaken;
        _f.snatchTarget.Clear();
        _f.snatchTaken = 0;
        if (_f.stage == Stage::Snatch && !ending)
        {
            SetStage(_f.afterSnatch);
            if (_f.afterSnatch == Stage::Air)
            {
                SetAttackable(false);
                me->GetMotionMaster()->MovePoint(POINT_HOVER, me->GetPositionX(), me->GetPositionY(),
                    me->GetPositionZ() + Tune::kHoverHeightYd, FORCED_MOVEMENT_NONE, Tune::kRepositionSpeed, 0.f,
                    false);
            }
            RefreshDescriptor();
        }
        LogCycle("snatch", Acore::StringFormat("end why={} held={}ms taken={}", why, held, taken));
        if (_hm && !ending)
            _hm->OnSnatchEnd(*this, why);
    }

    // ---- landing -------------------------------------------------------------------------------------------------

    // The tank she lands on: her victim at the takeoff, else the top of her threat list (kept for the landing).
    Unit* LandingTank()
    {
        Unit* tank = _f.tank.IsEmpty() ? nullptr : ObjectAccessor::GetUnit(*me, _f.tank);
        if (!tank || !tank->IsAlive() || tank->GetExactDist2d(kJeklikGroundSpot.x, kJeklikGroundSpot.y)
            > Tune::kRoomRadiusYd)
        {
            tank = SelectTarget(SelectTargetMethod::MaxThreat, 0);
            _f.tank = tank ? tank->GetGUID() : ObjectGuid::Empty;
        }
        return tank;
    }

    Position LandingSpot()
    {
        Unit* tank = LandingTank();
        if (!tank)
            return FloorPos(GroundSpot());
        return Position(tank->GetPositionX(), tank->GetPositionY(), tank->GetPositionZ(), tank->GetOrientation());
    }

    void Land()
    {
        SetStage(Stage::Landing);
        _f.pendingMove.reset();
        Position const at = LandingSpot();
        me->GetMotionMaster()->Clear();
        me->GetMotionMaster()->MoveLand(POINT_LAND, at, Tune::kLandSpeed);
        _f.landBy = _f.clock + Tune::kLandTimeoutMs;
        CallBats();
        LogCycle("land", Acore::StringFormat("run={} at=({:.1f}, {:.1f})", _f.run, at.GetPositionX(),
            at.GetPositionY()));
    }

    // ---- JK1 the frenzy ------------------------------------------------------------------------------------------

    void Frenzy()
    {
        _f.frenzy = true;
        me->AddAura(SPELL_FRENZY, me);
        Talk(EMOTE_FRENZY);
        LogCycle("frenzy", Acore::StringFormat("cycle={}s x{:.0f}", CycleMs() / 1000, Tune::kFrenzyFactor));
    }

    // ---- JK5 the bombing run --------------------------------------------------------------------------------------

    void EnsureRiders(uint32 count, uint32 pace)
    {
        // Riders that left the map (or never stood) are forgotten first.
        _f.riders.erase(std::remove_if(_f.riders.begin(), _f.riders.end(), [this](RiderState const& r)
        {
            Creature* c = ObjectAccessor::GetCreature(*me, r.guid);
            return !c || !c->IsAlive();
        }), _f.riders.end());
        uint32 added = 0;
        while (_f.riders.size() < count)
        {
            Position const at(kRiderSpawn.x, kRiderSpawn.y, kRiderSpawn.z, kRiderSpawn.o);
            Creature* rider = me->SummonCreature(NPC_JEKLIK_RIDER, at, TEMPSUMMON_MANUAL_DESPAWN);
            if (!rider)
                break;
            _f.riders.push_back({ rider->GetGUID(), _f.clock + pace });
            ++added;
        }
        if (added)
            LogCycle("riders", Acore::StringFormat("joined={} total={}", added, _f.riders.size()));
    }

    void ReleaseRiders(uint32 keep)
    {
        uint32 released = 0;
        while (_f.riders.size() > keep)
        {
            if (Creature* c = ObjectAccessor::GetCreature(*me, _f.riders.back().guid))
                SendRiderHome(c);
            _f.riders.pop_back();
            ++released;
        }
        if (released)
            LogCycle("riders", Acore::StringFormat("left={} total={}", released, _f.riders.size()));
    }

    static void SendRiderHome(Creature* rider);

    // The riders bomb in turn, not together.
    void Restagger(uint32 pace)
    {
        uint32 const n = uint32(_f.riders.size());
        for (uint32 i = 0; i < n; ++i)
            _f.riders[i].nextBombAt = _f.clock + 1000 + (n ? i * pace / n : 0);
    }

    void UpdateRiders(uint32 now)
    {
        uint32 const pace = RiderPace();
        for (RiderState& r : _f.riders)
        {
            if (now < r.nextBombAt)
                continue;
            r.nextBombAt = now + pace;
            if (Creature* rider = ObjectAccessor::GetCreature(*me, r.guid))
                Bomb(rider);
        }
    }

    // A rider bombs a random player's spot: a 2 s ring, 30% where it lands, then the lasting fire (JK5).
    void Bomb(Creature* rider)
    {
        std::vector<Player*> pick = Pick(1);
        if (pick.empty())
            return;
        Player* target = pick.front();
        Position const at(target->GetPositionX(), target->GetPositionY(), target->GetPositionZ());
        rider->CastSpell(at.GetPositionX(), at.GetPositionY(), at.GetPositionZ(), SPELL_THROW_FIRE, true);
        Mechanic::Circle(me, at, Tune::kFireRadiusYd, Ms(Tune::kBombWarnMs)).Damage(Tune::kBombImpactPct)
            .TankDamage(Tune::kBombImpactPct).School(SPELL_SCHOOL_FIRE).Spell(SPELL_BOMB_IMPACT).Weakened()
            .NoTelegraph().ZTolerance(8.f).Tag(kTagLiquidFire);
        uint32 const life = FireLife();
        // GAP-1 (ruling 2): at most maxFirePatches burn; the oldest go out first, circle and look together, so every
        // burning patch keeps its look and its ring.
        PruneFirePatches();
        for (uint32 n = FirePatchesToBurn(uint32(_f.firePatches.size()), _f.maxFirePatches); n; --n)
            BurnOutOldest();
        FirePatch patch;
        patch.id = _f.nextPatchId++;
        if (_f.fireSet)
            patch.circle = Mechanic::ZoneSetAdd(me, _f.fireSet, at, Tune::kFireRadiusYd, Ms(Tune::kBombWarnMs),
                Ms(life));
        patch.endsAt = life ? _f.clock + Tune::kBombWarnMs + life : 0;
        _f.firePatches.push_back(patch);
        _f.pendingLooks.push_back({ at, _f.clock + Tune::kBombWarnMs, life, SPELL_FIRE_LOOK, patch.id });
        ++_f.bombs;
        ++_f.patches;
        LogCycle("bomb", Acore::StringFormat("n={} player={} life={}ms live={} cap={} out={}", _f.bombs,
            target->GetName(), life, LiveFirePatches(), _f.maxFirePatches, _f.burnedOut));
    }

    // Forgets the patches whose life has run out (their circle and look end on their own).
    void PruneFirePatches()
    {
        _f.firePatches.erase(std::remove_if(_f.firePatches.begin(), _f.firePatches.end(), [this](FirePatch const& f)
        {
            return f.endsAt && f.endsAt <= _f.clock;
        }), _f.firePatches.end());
    }

    // The oldest burning patch goes out now: its circle leaves the set, its look despawns (or never comes).
    void BurnOutOldest()
    {
        if (_f.firePatches.empty())
            return;
        FirePatch const old = _f.firePatches.front();
        _f.firePatches.pop_front();
        if (old.circle && _f.fireSet)
            Mechanic::ZoneSetRemove(me, _f.fireSet, old.circle);
        if (!old.look.IsEmpty())
        {
            if (Creature* look = ObjectAccessor::GetCreature(*me, old.look))
                look->DespawnOrUnsummon();
            _f.looks.erase(std::remove(_f.looks.begin(), _f.looks.end(), old.look), _f.looks.end());
        }
        _f.pendingLooks.erase(std::remove_if(_f.pendingLooks.begin(), _f.pendingLooks.end(),
            [&old](PendingLook const& p) { return p.patch == old.id; }), _f.pendingLooks.end());
        ++_f.burnedOut;
    }

    FirePatch* FindPatch(uint32 id)
    {
        for (FirePatch& f : _f.firePatches)
            if (f.id == id)
                return &f;
        return nullptr;
    }

    void UpdateLooks(uint32 now)
    {
        for (auto it = _f.pendingLooks.begin(); it != _f.pendingLooks.end();)
        {
            if (now < it->dueAt)
            {
                ++it;
                continue;
            }
            FirePatch* patch = it->patch ? FindPatch(it->patch) : nullptr;
            if (it->patch && !patch)
            {
                // Its patch went out before the look landed.
                it = _f.pendingLooks.erase(it);
                continue;
            }
            TempSummonType const type = it->lifeMs ? TEMPSUMMON_TIMED_DESPAWN : TEMPSUMMON_MANUAL_DESPAWN;
            if (Creature* look = me->SummonCreature(NPC_LIQUID_FIRE, it->at, type, it->lifeMs))
            {
                look->CastSpell(look, it->spell, true);
                _f.looks.push_back(look->GetGUID());
                if (patch)
                    patch->look = look->GetGUID();
                // The look budget: the oldest look goes (its circle keeps burning).
                while (_f.looks.size() > Tune::kMaxFireLooks)
                {
                    if (Creature* old = ObjectAccessor::GetCreature(*me, _f.looks.front()))
                        old->DespawnOrUnsummon();
                    _f.looks.pop_front();
                }
            }
            it = _f.pendingLooks.erase(it);
        }
    }

    void PruneLooks()
    {
        _f.looks.erase(std::remove_if(_f.looks.begin(), _f.looks.end(), [this](ObjectGuid const& g)
        {
            return !ObjectAccessor::GetCreature(*me, g);
        }), _f.looks.end());
    }

    // ---- JK6 the bat pack ----------------------------------------------------------------------------------------

    void SummonPack()
    {
        uint32 const count = Targets(Tune::kBatsPerK);
        std::vector<Player*> players = FightPlayers();
        uint32 summoned = 0;
        float const herFloor = FloorZ(me, me->GetPositionX(), me->GetPositionY(), me->GetPositionZ());
        for (uint32 i = 0; i < count; ++i)
        {
            float const a = kTwoPi * float(i) / float(std::max<uint32>(count, 1));
            float x = me->GetPositionX() + Tune::kBatSpawnRingYd * std::cos(a);
            float y = me->GetPositionY() + Tune::kBatSpawnRingYd * std::sin(a);
            float const floor = me->GetMap()->GetHeight(me->GetPhaseMask(), x, y, herFloor + 8.f, true, 40.f);
            if (floor <= INVALID_HEIGHT || std::fabs(floor - herFloor) > Tune::kBatRingFloorDzYd)
            {
                x = me->GetPositionX();     // no floor there, or the hill: over her
                y = me->GetPositionY();
            }
            float const z = FloorZ(me, x, y, me->GetPositionZ()) + Tune::kBatSpawnHeightYd;
            Creature* bat = me->SummonCreature(NPC_JEKLIK_BAT, Position(x, y, z, a), TEMPSUMMON_CORPSE_TIMED_DESPAWN,
                5000);
            if (!bat)
                continue;
            _f.bats.push_back({ bat->GetGUID(), false, 0 });
            ++summoned;
            // Random players until a tank picks them up.
            if (!players.empty())
            {
                Player* target = Acore::Containers::SelectRandomContainerElement(players);
                bat->GetThreatMgr().AddThreat(target, 100.f);
                if (bat->IsAIEnabled)
                    bat->AI()->AttackStart(target);
            }
        }
        _f.batsSummoned += summoned;
        LogCycle("bats", Acore::StringFormat("summoned={} count={} health={}", summoned, count, BatHealth(Heroic())));
    }

    // She lands: every bat alive flies to her to be eaten.
    void CallBats()
    {
        uint32 called = 0;
        for (BatState& b : _f.bats)
        {
            Creature* bat = ObjectAccessor::GetCreature(*me, b.guid);
            if (!bat || !bat->IsAlive() || b.called)
                continue;
            b.called = true;
            b.calledAt = _f.clock;
            bat->AttackStop();
            bat->SetReactState(REACT_PASSIVE);
            bat->GetMotionMaster()->Clear();
            bat->GetMotionMaster()->MovePoint(0, me->GetPositionX(), me->GetPositionY(), me->GetPositionZ() + 2.f,
                FORCED_MOVEMENT_NONE, 0.f, 0.f, false);
            ++called;
        }
        if (called)
            LogCycle("bats", Acore::StringFormat("called={}", called));
    }

    void UpdateBats(uint32 now)
    {
        uint32 eaten = 0;
        for (auto it = _f.bats.begin(); it != _f.bats.end();)
        {
            Creature* bat = ObjectAccessor::GetCreature(*me, it->guid);
            if (!bat || !bat->IsAlive())
            {
                it = _f.bats.erase(it);
                continue;
            }
            if (it->called && (bat->GetExactDist(me) <= Tune::kBatEatYd || now >= it->calledAt
                + Tune::kBatEatTimeoutMs))
            {
                bat->DespawnOrUnsummon();
                ++eaten;
                it = _f.bats.erase(it);
                continue;
            }
            ++it;
        }
        if (eaten)
        {
            _f.batsEaten += eaten;
            me->CastSpell(me, SPELL_BAT_EATEN, true);
            Heal(Tune::kBatHealPct * float(eaten), "bats");
            LogCycle("bats", Acore::StringFormat("eaten={} pct={:.0f}", eaten, Tune::kBatHealPct * float(eaten)));
        }
    }

    // JK5: the fire (and the wake) burn bats 25% of their health a second.
    void BurnBats()
    {
        for (BatState const& b : _f.bats)
        {
            Creature* bat = ObjectAccessor::GetCreature(*me, b.guid);
            if (!bat || !bat->IsAlive())
                continue;
            bool const burning = (_f.fireSet && Mechanic::ContainsPoint(me, _f.fireSet, *bat))
                || (_f.wakeSet && Mechanic::ContainsPoint(me, _f.wakeSet, *bat));
            if (!burning)
                continue;
            me->CastSpell(bat, SPELL_BAT_BURN, true);
            ++_f.batBurns;
        }
    }

    FightState _f;
    std::unique_ptr<JeklikHardMode> _hm;
    DungeonKit::ArenaGuard _arena;
};

// Gurubashi Bat Rider 301400: flies the stock loop over the bowl (npc_batrider's boss mode), never fights; the boss
// times its bombs. Released, it flies to the ledge and despawns.
struct npc_zg_jeklik_rider : public ScriptedAI
{
    explicit npc_zg_jeklik_rider(Creature* creature) : ScriptedAI(creature) { }

    void Reset() override
    {
        me->SetReactState(REACT_PASSIVE);
        me->SetCanFly(true);
        me->SetDisableGravity(true);
        me->SetSpeed(MOVE_WALK, 5.0f);
        me->SetSpeed(MOVE_RUN, 2.0f);
        me->SetSpeed(MOVE_FLIGHT, 2.0f);
    }

    void AttackStart(Unit* /*who*/) override { }
    void MoveInLineOfSight(Unit* /*who*/) override { }

    void Leave()
    {
        _leaving = true;
        me->GetMotionMaster()->Clear();
        me->GetMotionMaster()->MovePoint(1, kRiderSpawn.x, kRiderSpawn.y, kRiderSpawn.z, FORCED_MOVEMENT_NONE, 0.f,
            0.f, false);
        me->DespawnOrUnsummon(Ms(Tune::kRiderLeaveMs));
    }

    void UpdateAI(uint32 diff) override
    {
        if (_leaving)
            return;
        _checkMs += diff;
        if (_checkMs < 1000)
            return;
        _checkMs = 0;
        // The stock rider re-issues its loop whenever it stops (boss_jeklik.cpp npc_batrider::UpdateAI).
        if (!me->isMoving())
            me->GetMotionMaster()->MovePath(kRiderPath);
    }

private:
    bool _leaving = false;
    uint32 _checkMs = 0;
};

void boss_jeklik_rework::SendRiderHome(Creature* rider)
{
    if (rider && rider->IsAIEnabled)
        if (auto* ai = dynamic_cast<npc_zg_jeklik_rider*>(rider->AI()))
        {
            ai->Leave();
            return;
        }
    if (rider)
        rider->DespawnOrUnsummon();
}

// Bloodseeker Bat 301401 (the pack): a plain melee add; called, it flies to her and does nothing else.
struct npc_zg_jeklik_bat : public ScriptedAI
{
    explicit npc_zg_jeklik_bat(Creature* creature) : ScriptedAI(creature) { }

    void Reset() override
    {
        me->SetCanFly(true);
        me->SetDisableGravity(true);
    }

    void UpdateAI(uint32 /*diff*/) override
    {
        if (me->HasReactState(REACT_PASSIVE))
            return;     // called home: the boss eats it
        if (!UpdateVictim())
            return;
        DoMeleeAttackIfReady();
    }
};

// Her percent hits (the Shriek, the Sonic Boom, Blood Leech: the reference row, the tank row on her tank; rule 2), and
// the fire's burn on a bat (25% of the bat's own maximum health).
class spell_zg_jeklik_percent_hit : public SpellScript
{
    PrepareSpellScript(spell_zg_jeklik_percent_hit);

    void SetDamage(SpellEffIndex /*effIndex*/)
    {
        Unit* caster = GetCaster();
        Unit* target = GetHitUnit();
        if (!caster || !target)
        {
            SetEffectValue(0);
            return;
        }
        uint32 const id = GetSpellInfo()->Id;
        if (id == SPELL_BAT_BURN)
        {
            SetEffectValue(int32(PctOf(target->GetMaxHealth(), Tune::kBatBurnPctOfBat)));
            return;
        }
        boss_jeklik_rework* ai = boss_jeklik_rework::Of(caster);
        SetEffectValue(ai ? int32(DungeonKit::RefFlatOn(caster, target, ai->HitPctFor(id))) : 0);
    }

    void Register() override
    {
        OnEffectLaunchTarget += SpellEffectFn(spell_zg_jeklik_percent_hit::SetDamage, EFFECT_0,
            SPELL_EFFECT_SCHOOL_DAMAGE);
    }
};

// Her percent heals (Great Heal 5%, Blood Feast: the Leech's 1%, the eaten bats', the Snatch's 0.5%).
class spell_zg_jeklik_percent_heal : public SpellScript
{
    PrepareSpellScript(spell_zg_jeklik_percent_heal);

    void SetHeal(SpellEffIndex /*effIndex*/)
    {
        Unit* caster = GetCaster();
        boss_jeklik_rework* ai = boss_jeklik_rework::Of(caster);
        SetHitHeal(ai ? int32(PctOf(caster->GetMaxHealth(), ai->HealPctFor(GetSpellInfo()->Id))) : 0);
    }

    void Register() override
    {
        OnEffectHitTarget += SpellEffectFn(spell_zg_jeklik_percent_heal::SetHeal, EFFECT_0, SPELL_EFFECT_HEAL);
    }
};

// Her ticks (Shadow Word: Pain 5%, Mind Flay 15% a second, the Snatch's 12% a second), set when the aura is made.
class spell_zg_jeklik_periodic : public AuraScript
{
    PrepareAuraScript(spell_zg_jeklik_periodic);

    void CalcAmount(AuraEffect const* /*aurEff*/, int32& amount, bool& canBeRecalculated)
    {
        canBeRecalculated = false;
        Unit* caster = GetCaster();
        Unit* target = GetUnitOwner();
        boss_jeklik_rework* ai = boss_jeklik_rework::Of(caster);
        amount = (ai && target) ? int32(DungeonKit::RefFlatOn(caster, target, ai->TickPctFor(GetId()))) : 0;
    }

    void Register() override
    {
        DoEffectCalcAmount += AuraEffectCalcAmountFn(spell_zg_jeklik_periodic::CalcAmount, EFFECT_0,
            SPELL_AURA_PERIODIC_DAMAGE);
    }
};

namespace
{
    boss_jeklik_rework* FindJeklik(ChatHandler* handler)
    {
        Creature* boss = ZgTest::FindBoss(handler, kEntry);
        if (!boss)
            return nullptr;
        boss_jeklik_rework* ai = boss->IsAIEnabled ? dynamic_cast<boss_jeklik_rework*>(boss->AI()) : nullptr;
        if (!ai)
            handler->SendErrorMessage("{}", "Jeklik is not running boss_jeklik_rework (check the ScriptName).");
        return ai;
    }

    template <class Fn>
    bool Mech(ChatHandler* handler, char const* what, Fn&& fn)
    {
        boss_jeklik_rework* ai = FindJeklik(handler);
        if (!ai)
            return false;
        if (fn(ai))
            handler->PSendSysMessage("jeklik: {} now", what);
        else
            handler->PSendSysMessage("jeklik: {} refused (not in a fight, or the wrong stage for it)", what);
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return ZgTest::ShowBossInfo(handler, kEntry, kSlot);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_jeklik_rework* ai = FindJeklik(handler);
        if (!ai)
            return false;
        ai->PrintState(handler);
        return true;
    }

    bool HandleShriek(ChatHandler* h)
    {
        return Mech(h, "shriek", [](boss_jeklik_rework* a) { return a->TestShriek(); });
    }
    bool HandleLand(ChatHandler* h)
    {
        return Mech(h, "land", [](boss_jeklik_rework* a) { return a->TestLand(); });
    }
    bool HandleDive(ChatHandler* h)
    {
        return Mech(h, "dive", [](boss_jeklik_rework* a) { return a->TestDive(); });
    }
    bool HandleBomb(ChatHandler* h)
    {
        return Mech(h, "bomb", [](boss_jeklik_rework* a) { return a->TestBomb(); });
    }
    bool HandleBats(ChatHandler* h)
    {
        return Mech(h, "bats", [](boss_jeklik_rework* a) { return a->TestBats(); });
    }
    bool HandleSnatch(ChatHandler* h)
    {
        return Mech(h, "snatch", [](boss_jeklik_rework* a) { return a->TestSnatch(); });
    }
    bool HandleFrenzy(ChatHandler* h)
    {
        return Mech(h, "frenzy", [](boss_jeklik_rework* a) { return a->TestFrenzy(); });
    }
    bool HandlePain(ChatHandler* h)
    {
        return Mech(h, "pain", [](boss_jeklik_rework* a) { return a->TestGround(GroundCast::Pain); });
    }
    bool HandleFlay(ChatHandler* h)
    {
        return Mech(h, "flay", [](boss_jeklik_rework* a) { return a->TestGround(GroundCast::Flay); });
    }
    bool HandleHeal(ChatHandler* h)
    {
        return Mech(h, "heal", [](boss_jeklik_rework* a) { return a->TestGround(GroundCast::GreatHeal); });
    }
    bool HandleScream(ChatHandler* h)
    {
        return Mech(h, "scream", [](boss_jeklik_rework* a) { return a->TestGround(GroundCast::Scream); });
    }
    bool HandleLeech(ChatHandler* h)
    {
        return Mech(h, "leech", [](boss_jeklik_rework* a) { return a->TestGround(GroundCast::Leech); });
    }

    ChatCommandTable const& JeklikTestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",   HandleInfo,   SEC_GAMEMASTER, Console::No },
            { "state",  HandleState,  SEC_GAMEMASTER, Console::No },
            { "shriek", HandleShriek, SEC_GAMEMASTER, Console::No },
            { "land",   HandleLand,   SEC_GAMEMASTER, Console::No },
            { "dive",   HandleDive,   SEC_GAMEMASTER, Console::No },
            { "bomb",   HandleBomb,   SEC_GAMEMASTER, Console::No },
            { "bats",   HandleBats,   SEC_GAMEMASTER, Console::No },
            { "pain",   HandlePain,   SEC_GAMEMASTER, Console::No },
            { "flay",   HandleFlay,   SEC_GAMEMASTER, Console::No },
            { "heal",   HandleHeal,   SEC_GAMEMASTER, Console::No },
            { "scream", HandleScream, SEC_GAMEMASTER, Console::No },
            { "leech",  HandleLeech,  SEC_GAMEMASTER, Console::No },
            { "snatch", HandleSnatch, SEC_GAMEMASTER, Console::No },
            { "frenzy", HandleFrenzy, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_jeklik_rework()
{
    RegisterDungeonReworkCreatureAI(boss_jeklik_rework, ZulGurubRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_zg_jeklik_rider, ZulGurubRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_zg_jeklik_bat, ZulGurubRework::kInstanceScriptName);
    RegisterSpellScript(spell_zg_jeklik_percent_hit);
    RegisterSpellScript(spell_zg_jeklik_percent_heal);
    RegisterSpellScript(spell_zg_jeklik_periodic);
    ZgTest::RegisterBoss(kKey, JeklikTestCommands());
}
