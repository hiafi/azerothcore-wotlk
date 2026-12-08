/*
 * mod-dungeon-bosses, Dire Maul D9: Immol'thar (11496), "The Unchained" (hub rulings 51-59, 62). Build spec
 * docs/dungeons/dire-maul-2-west.md "Immol'thar" (IM1-IM11, Build spec 1064-1129); handoff section 3.5 D9 digest, 3.6,
 * 3.7, 3.8 (his basin, NAVMESH West 5), section 7 #9 (the Summoners never despawn), #22 A (the pylons at 14 yd),
 * section 10. Bound by apps/dbc-tools source/npcs/dire_maul/immolthar.py (SmartAI off; this WP's rev drops his nine
 * SmartAI rows and the Summoners' four). Pure rules: ImmoltharLogic.h. The hard mode package's hooks:
 * ImmoltharFight.h (D9H, immolthar_hard_mode.cpp, Chain Him Yourselves).
 *
 *   IM1  The Five Chains (normal and heroic): five Binding Pylons (301506 lit, 301507 dark, 301508 shattered) 14 yd
 *        from him, a trigger (301680) on each channeling the chain beam into him. While any chain holds he is rooted.
 *        A chain breaks as his health passes 90 / 75 / 60 / 45 / 30% and frees one part: the Eyes, the Bite, the
 *        Portals, the Trample, Frenzy. The Summoners behind it (its sector of the ring) die.
 *   IM2  Chain Snap: a 3 s strain (his bar, the chain glows, his emote), then the 6 yd lane from him to the pylon,
 *        60% / 70% / 70%. A Snap delays the Portal and the Trample by 4 s.
 *   IM3  Eye of Immol'thar (301681, 5,000 / 5,000 / 6,000) every 20 s, 15 yd from him (heroic and hard mode: the count
 *        of them within 5 yd of each other); each gazes at a player (the tank included) until it dies: Withering Gaze,
 *        40% slower movement, 50% slower casts, 4% a second rising 4% every 3 s (heroic and hard mode 6% and 6%).
 *   IM4  Infected Bite every 20 s on the tank: 10 s, 30% more physical damage taken and 9% every 2 s (heroic 40% and
 *        12%, +10% and +3% a count past one). A Disease dispel ends it.
 *   IM5  Portal of Immol'thar every 20 s: a 6 yd circle under the count of players (the tank included), 2 s warning,
 *        50% / 70% / 80% Shadow; anyone caught is thrown up and lands at his feet.
 *   IM6  Trample 4 s after each Portal beat: a 3 s bar, the count of stomps 2 s apart, 10 yd and 3 yd wider each,
 *        60% / 80% / 90%.
 *   IM7  Frenzy: 25% damage and 40% attack speed (heroic and hard mode 30% and 50%, +10% and +10% a count past one),
 *        larger. Its chain is the last: he is loose.
 *   IM8  The counts: heroic +1 to every loose part at each later chain, then every 20 s once loose; the hard mode
 *        every 17 s from the pull (the package sets 10 s after No One Left).
 *   IM11 No one in reach (normal and heroic, while any chain holds): no player in his melee reach, a 30% pulse to
 *        everyone every 2 s.
 *   The hard mode pull (D9's): the pylons dark, no chain, every part at 1, growth every 17 s, the Summoner's yell.
 *   IM9, IM10 and the supply are the package's (ForgeChain, KillSummoners, SetPylonState, SetGrowthPeriod).
 *
 * Boss data: the kill order (the Eyes, then him), the dispel list (Infected Bite, optional), the Summoners ignored.
 * Every firing logs one INFO line "dire-maul-build immolthar <mechanic> ... hp=<pct> t=<s>";
 * `.dbtest diremaul immolthar info|state|snap|eye|bite|portal|trample|grow|pulse` fires one on demand.
 *
 * Cooldown API sites: none (every timer is the fight's own clock).
 * Mirrored stock code (AGENTS.md credit rule): none (the stock fight was nine SmartAI rows).
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "CreatureTextMgr.h"
#include "DireMaulKit.h"
#include "DireMaulRework.h"
#include "DireMaulTestCommand.h"
#include "DungeonKit.h"
#include "DungeonKitFields.h"
#include "GameObject.h"
#include "ImmoltharFight.h"
#include "InstanceScript.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "ScriptedCreature.h"
#include "SpellAuras.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "ThreatManager.h"
#include <algorithm>
#include <array>
#include <list>
#include <memory>
#include <optional>
#include <random>
#include <string>
#include <vector>

using namespace Acore::ChatCommands;
using namespace DireMaulRework;
using namespace DireMaulImmolthar;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;

namespace
{
    char constexpr kKey[] = "immolthar";
    uint8 constexpr kSchoolPhysical = 0;    // SPELL_SCHOOL_NORMAL
    uint8 constexpr kSchoolShadow = 5;      // SPELL_SCHOOL_SHADOW
    float constexpr kSummonerSearchYd = 130.f;      // the ring is 82 to 84 yd from him
    float constexpr kTriggerHeightYd = 2.f;         // the beam leaves the pylon this far above the floor
    uint32 constexpr kPylonRespawnSecs = DAY;       // a placed object's life (the instance's pods use the same)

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

    float Rand01()
    {
        return std::uniform_real_distribution<float>(0.f, 1.f)(Rng()) * 0.999999f;
    }

    // The vmap floor under (x, y) inside his basin's z band (rule 51), else the DB floor.
    float FloorZ(WorldObject const* o, Vec2 p)
    {
        if (!o || !o->GetMap())
            return kFloorZ;
        float const z = o->GetMap()->GetHeight(o->GetPhaseMask(), p.x, p.y, kFloorZ + 3.f, true, 6.f);
        return z >= kBasinZMin && z <= kBasinZMax ? z : kFloorZ;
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

    std::string CountsText(Counts const& c)
    {
        return Acore::StringFormat("{}/{}/{}/{}/{}", c[0], c[1], c[2], c[3], c[4]);
    }

    ImmoltharHardModeFactory& Factory()
    {
        static ImmoltharHardModeFactory factory;
        return factory;
    }
}

BossMechanics::SpotBounds DireMaulImmolthar::ImmoltharFloorBounds()
{
    BossMechanics::SpotBounds bounds;
    std::vector<Position> points;
    points.reserve(kBasin.size());
    for (Vec2 const& v : kBasin)
        points.emplace_back(v.x, v.y, kFloorZ);
    bounds.Polygon(std::move(points), kBasinZMin, kBasinZMax);
    return bounds;
}

// ---------------------------------------------------------------------------------------------------------------------
// Eye of Immol'thar (301681): rooted, never attacks; Immol'thar drives its gaze and despawns it.
// ---------------------------------------------------------------------------------------------------------------------
struct npc_dm_eye_of_immolthar : public ScriptedAI
{
    explicit npc_dm_eye_of_immolthar(Creature* creature) : ScriptedAI(creature) { }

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

// ---------------------------------------------------------------------------------------------------------------------
// Highborne Summoner (stock 11466, 18 on the ring): unattackable scenery. Their stock attack on him is gone (the rev
// drops their SmartAI); Immol'thar kills them as the chains go and stands them back up at the encounter's end.
// ---------------------------------------------------------------------------------------------------------------------
struct npc_dm_highborne_summoner : public ScriptedAI
{
    explicit npc_dm_highborne_summoner(Creature* creature) : ScriptedAI(creature) { }

    void Reset() override
    {
        me->SetReactState(REACT_PASSIVE);
    }

    void AttackStart(Unit* /*who*/) override { }
    void MoveInLineOfSight(Unit* /*who*/) override { }
    void EnterEvadeMode(EvadeReason /*why*/) override { }

    void UpdateAI(uint32 /*diff*/) override
    {
        DireMaulRework::NoAssist(me);   // rule 29
    }
};

struct boss_immolthar_rework : public BossAI, public ImmoltharFight
{
private:
    struct ChainRec
    {
        bool on = false;
        bool forged = false;            // IM9 (the package's ForgeChain); false: an IM1 chain of the pull
        uint64 holdUntil = 0;           // forged: the strain starts then
        uint32 returnCount = 1;         // forged: the part's count after the snap
        std::string by;
    };

    struct StrainRec
    {
        bool active = false;
        uint32 pylon = 0;
        uint64 snapAt = 0;
        MechanicHandle lane;
    };

    struct EyeRec
    {
        ObjectGuid guid;
        ObjectGuid target;
        uint64 gazeStart = 0;
        uint64 nextTick = 0;
    };

    struct SummonerRec
    {
        ObjectGuid guid;
        uint32 sector = 0;
        Vec2 at;
    };

public:
    explicit boss_immolthar_rework(Creature* creature)
        : BossAI(creature, BOSS_IMMOLTHAR), _arena(ImmoltharArena(), LeashOptions(kKey)),
          _throws(std::make_shared<std::vector<ObjectGuid>>())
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
        BossAI::JustEngagedWith(who);
        if (!me->IsEngaged())
            return;     // BossAI evaded

        Cleanup(false);     // a `.dbtest` firing out of combat may have left something behind
        _heroic = DungeonKit::IsHeroicMap(me);
        _hardMode = _heroic && IsHardModePull(instance, SECTION_WEST);
        _tier = TierFor(_heroic, _hardMode);
        SetCreatureHealth(me, Tune::kBossHealth(_tier));
        _bounds = ImmoltharFloorBounds();
        BossMechanics::EncounterOptions options;
        options.bossStateId = BOSS_IMMOLTHAR;
        Mechanic::BeginEncounter(me, options);
        _arena.Engage(me);
        _engaged = true;

        CollectSummoners();
        if (_hardMode)
            StartHardModePull();
        else
            StartBound();

        if (_hardMode)
        {
            _hm = CreateImmoltharHardMode(*this);
            if (!_hm)
                Log("hardmode-missing", ImmoltharHardModeRegistered() ? "the package opted out"
                    : "no package registered");
        }
        if (_hm)
        {
            _hm->OnEngage(*this);
            _hmLatch.Arm(_hm->HealthThresholds());
        }
        Describe();
        SummonerSay(_hardMode ? YELL_SUMMONER_HM_PULL : YELL_SUMMONER_PULL);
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
        Log("death", Acore::StringFormat("tier={} counts={} snaps={} eyes={} eyes-killed={} bites={} portals={} "
            "thrown={} tramples={} stomps={} pulses={} growth={} summoners-killed={} killer={}", TierName(_tier),
            CountsText(_counts), _snaps, _eyesOpened, _eyesKilled, _bites, _portals, _thrown, _tramples, _stomps,
            _pulses, _growthSteps, _summonersKilled, killer ? killer->GetName() : "none"));
        Cleanup(true);
        BossAI::JustDied(killer);   // slot 8 DONE: the instance writes the hard mode kill slot inside it
    }

    // The pylon triggers are scenery (never in `summons`, never in combat); the Eyes join the fight; the package's
    // units (Summon) are despawned with the rest but never zoned in.
    void JustSummoned(Creature* summon) override
    {
        if (summon->GetEntry() == NPC_PYLON_TRIGGER)
        {
            summon->SetReactState(REACT_PASSIVE);
            return;
        }
        summons.Summon(summon);
        if (!_quietSummon && me->IsEngaged() && summon->GetEntry() == NPC_EYE)
            DoZoneInCombat(summon);
    }

    void UpdateAI(uint32 diff) override
    {
        DireMaulRework::NoAssist(me);   // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (!me->IsEngaged())
        {
            UpdateIdle(diff);
            return;
        }
        if (!UpdateVictim())
            return;
        _clockMs += diff;
        if (!_arena.Update(me, diff))
            return;     // off his basin, or nobody in it for 10 s: evading
        if (!UpdateLeash(diff))
            return;

        HandleThrows();
        UpdateBeams(diff);
        UpdateChains();
        UpdateGrowth();
        UpdateEyes();
        UpdateBite();
        UpdatePortal();
        UpdateTrample();
        UpdateFrenzy(diff);
        UpdatePulse();
        if (_hm)
            _hm->OnUpdate(*this, diff);
        UpdateHealthMarks();
        if (me->HasUnitState(UNIT_STATE_CASTING))
            return;
        DoMeleeAttackIfReady();
    }

    bool Engaged() const { return _engaged; }

    // ----------------------------------------------------------------------------------------------------------------
    // ImmoltharFight (ImmoltharFight.h)
    // ----------------------------------------------------------------------------------------------------------------

    Creature* Boss() override { return me; }
    InstanceScript* Instance() override { return instance; }
    bool Heroic() const override { return _heroic; }
    bool HardMode() const override { return _hardMode; }
    Tier FightTier() const override { return _tier; }
    uint64 ClockMs() const override { return _clockMs; }

    std::vector<Player*> FightPlayers() override
    {
        std::vector<Player*> out;
        for (auto const& ref : me->GetMap()->GetPlayers())
        {
            Player* player = ref.GetSource();
            if (CountsAsPlayer(player) && InBasinBand(DungeonKit::PlaneOf(player), player->GetPositionZ()))
                out.push_back(player);
        }
        return out;
    }

    std::vector<ObjectGuid> Pylons() const override
    {
        return std::vector<ObjectGuid>(_pylonGo.begin(), _pylonGo.end());
    }

    GameObject* Pylon(uint32 index) override
    {
        return index < kPartCount ? ObjectAccessor::GetGameObject(*me, _pylonGo[index]) : nullptr;
    }

    uint32 PylonState(uint32 index) const override
    {
        return index < kPartCount ? uint32(_pylonState[index]) : uint32(PylonStatus::None);
    }

    bool SetPylonState(uint32 index, PylonStatus state) override
    {
        if (index >= kPartCount || state == PylonStatus::Lit)
            return false;
        if (_chains[index].on)
            EndChainQuietly(index);
        SetPylonObject(index, state);
        Log("pylon", Acore::StringFormat("n={} state={}", index, PylonStatusName(state)));
        return true;
    }

    Position PylonSpot(uint32 index) const override
    {
        Vec2 const p = DireMaulImmolthar::PylonSpot(index);
        return Position(p.x, p.y, FloorZ(me, p));
    }

    uint32 ChainCount() const override
    {
        return uint32(std::count_if(_chains.begin(), _chains.end(), [](ChainRec const& c) { return c.on; }));
    }

    std::vector<Position> ChainAnchors() const override
    {
        std::vector<Position> out;
        for (uint32 i = 0; i < kPartCount; ++i)
            if (_chains[i].on)
                out.push_back(PylonSpot(i));
        return out;
    }

    bool ChainOn(uint32 pylon) const override
    {
        return pylon < kPartCount && _chains[pylon].on;
    }

    bool Straining() const override
    {
        return _strain.active;
    }

    bool ForgeChain(uint32 pylon, Player* by, uint32 holdMs, uint32 returnCount) override
    {
        if (!_engaged || pylon >= kPartCount || _chains[pylon].on || _pylonState[pylon] != PylonStatus::Dark)
            return false;
        ChainRec& c = _chains[pylon];
        c.on = true;
        c.forged = true;
        c.holdUntil = _clockMs + std::max(holdMs, Tune::kStrainMs);
        c.returnCount = std::min(returnCount, Tune::kCountCeiling);
        c.by = by ? by->GetName() : "-";
        SetPartCount(PartOfPylon(pylon), 0);
        SetPylonObject(pylon, PylonStatus::Lit);
        ApplyRoot();
        KeepBeam(pylon);
        ++_forged;
        Log("forge", Acore::StringFormat("pylon={} part={} by={} hold={}s chains={}", pylon,
            PartName(PartOfPylon(pylon)), c.by, holdMs / 1000, ChainCount()));
        if (_hm)
            _hm->OnChain(*this, pylon, true);
        return true;
    }

    void HoldChains(bool hold) override
    {
        if (_chainsHeld == hold)
            return;
        _chainsHeld = hold;
        // A held forged chain keeps its time: the hold resumes where it was.
        if (hold)
            _heldAt = _clockMs;
        else
            for (ChainRec& c : _chains)
                if (c.on && c.forged)
                    c.holdUntil += _clockMs - _heldAt;
        Log("chains-held", hold ? "1" : "0");
    }

    uint32 PartCount(Part part) const override
    {
        return _counts[PylonOfPart(part)];
    }

    void SetPartCount(Part part, uint32 count) override
    {
        uint32 const i = PylonOfPart(part);
        uint32 const was = _counts[i];
        _counts[i] = std::min(count, Tune::kCountCeiling);
        if (_counts[i])
            StartPartClock(part);
        if (part == Part::Rage)
            ApplyFrenzy();
        if (was != _counts[i])
            Log("count", Acore::StringFormat("part={} {}->{} counts={}", PartName(part), was, _counts[i],
                CountsText(_counts)));
    }

    void SetGrowthPeriod(uint32 ms) override
    {
        _growthPeriod = ms;
        _growthDue = ms ? _clockMs + ms : 0;
        Log("growth-period", Acore::StringFormat("ms={}", ms));
    }

    uint32 GrowthPeriod() const override
    {
        return _growthPeriod;
    }

    std::vector<ObjectGuid> Summoners() const override
    {
        std::vector<ObjectGuid> out;
        for (SummonerRec const& s : _summoners)
            if (Creature* c = ObjectAccessor::GetCreature(*me, s.guid))
                if (c->IsAlive())
                    out.push_back(s.guid);
        return out;
    }

    uint32 KillSummoners(uint32 n, uint32 nearPylon) override
    {
        Vec2 const pylon = DireMaulImmolthar::PylonSpot(nearPylon);
        std::vector<std::pair<float, Creature*>> living;
        for (SummonerRec const& s : _summoners)
        {
            Creature* c = ObjectAccessor::GetCreature(*me, s.guid);
            if (!c || !c->IsAlive())
                continue;
            // Its sector first (a sector's members sort below every other), then the nearest to the pylon.
            float const d = DungeonKit::Distance(s.at, pylon) + (s.sector == nearPylon % kPartCount ? 0.f : 1000.f);
            living.emplace_back(d, c);
        }
        std::sort(living.begin(), living.end(), [](auto const& a, auto const& b) { return a.first < b.first; });
        uint32 killed = 0;
        for (auto const& [d, c] : living)
        {
            if (killed >= n)
                break;
            Unit::Kill(me, c, false);
            ++killed;
        }
        _summonersKilled += killed;
        if (killed)
            Log("summoners", Acore::StringFormat("killed={} near={} left={}", killed, nearPylon,
                uint32(Summoners().size())));
        return killed;
    }

    bool SummonerSay(uint8 group) override
    {
        Creature* best = nullptr;
        float bestDist = 1e9f;
        for (SummonerRec const& s : _summoners)
        {
            Creature* c = ObjectAccessor::GetCreature(*me, s.guid);
            if (!c || !c->IsAlive())
                continue;
            float const d = DungeonKit::Distance(s.at, Center());
            if (d < bestDist)
            {
                bestDist = d;
                best = c;
            }
        }
        if (!best)
            return false;
        sCreatureTextMgr->SendChat(best, group);
        return true;
    }

    std::vector<ObjectGuid> Eyes() const override
    {
        std::vector<ObjectGuid> out;
        for (EyeRec const& e : _eyes)
            out.push_back(e.guid);
        return out;
    }

    Creature* Summon(uint32 entry, Position const& at, uint32 despawnMs) override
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

    void Say(uint8 group, WorldObject const* target) override
    {
        Talk(group, target);
    }

    void BossEmote(std::string const& text) override
    {
        me->TextEmote(text, nullptr, true);
    }

    void Log(char const* mechanic, std::string const& detail) override
    {
        DungeonKit::LogMechanic(kLogDungeon, kKey, mechanic, Acore::StringFormat("{}{}hp={:.1f} t={}", detail,
            detail.empty() ? "" : " ", me->GetHealthPct(), _clockMs / 1000));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The pylons, their triggers and the beams (IM1)
    // ----------------------------------------------------------------------------------------------------------------

    // Out of combat: the five pylons lit, a chain from each into him (the look the group walks in on).
    void UpdateIdle(uint32 diff)
    {
        if (!me->IsAlive() || !me->IsInWorld())
            return;
        if (_idleMs > diff)
        {
            _idleMs -= diff;
            return;
        }
        _idleMs = Tune::kBeamRecastMs;
        for (uint32 i = 0; i < kPartCount; ++i)
        {
            if (_pylonState[i] == PylonStatus::None || !Pylon(i))
                SetPylonObject(i, PylonStatus::Lit);
            KeepBeam(i);
        }
    }

    // Swaps pylon `i`'s object to `state` in place (a new object, so a new guid).
    void SetPylonObject(uint32 i, PylonStatus state)
    {
        if (i >= kPartCount)
            return;
        GameObject* current = Pylon(i);
        if (current && _pylonState[i] == state)
            return;
        if (current)
            current->DespawnOrUnsummon();
        _pylonGo[i] = ObjectGuid::Empty;
        _pylonState[i] = state;
        if (state == PylonStatus::None)
            return;
        Vec2 const at = DireMaulImmolthar::PylonSpot(i);
        float const o = DungeonKit::BearingTo(at, Center());
        if (GameObject* go = me->GetMap()->SummonGameObject(PylonEntry(state), at.x, at.y, FloorZ(me, at), o, 0.f,
            0.f, std::sin(o / 2.f), std::cos(o / 2.f), kPylonRespawnSecs))
            _pylonGo[i] = go->GetGUID();
        else if (!_pylonMissingLogged)
        {
            _pylonMissingLogged = true;
            Log("pylon-missing", Acore::StringFormat("entry={} (no gameobject_template?)", PylonEntry(state)));
        }
    }

    Creature* Trigger(uint32 i)
    {
        if (i >= kPartCount)
            return nullptr;
        Creature* t = ObjectAccessor::GetCreature(*me, _trigger[i]);
        if (t && t->IsAlive())
            return t;
        Vec2 const at = DireMaulImmolthar::PylonSpot(i);
        t = me->SummonCreature(NPC_PYLON_TRIGGER, Position(at.x, at.y, FloorZ(me, at) + kTriggerHeightYd,
            DungeonKit::BearingTo(at, Center())), TEMPSUMMON_MANUAL_DESPAWN);
        _trigger[i] = t ? t->GetGUID() : ObjectGuid::Empty;
        return t;
    }

    bool BeamWanted(uint32 i) const
    {
        if (!_engaged)
            return _pylonState[i] == PylonStatus::Lit;
        return _chains[i].on && !(_strain.active && _strain.pylon == i);
    }

    // Keeps pylon `i`'s chain beam on him while it should run (recast when lost), off otherwise.
    void KeepBeam(uint32 i)
    {
        if (BeamWanted(i))
        {
            Creature* t = Trigger(i);
            if (t && !t->FindCurrentSpellBySpellId(SPELL_CHAIN_BEAM))
                t->CastSpell(me, SPELL_CHAIN_BEAM, true);
        }
        else if (Creature* t = ObjectAccessor::GetCreature(*me, _trigger[i]))
        {
            if (t->FindCurrentSpellBySpellId(SPELL_CHAIN_BEAM))
                t->InterruptNonMeleeSpells(false);
        }
    }

    void UpdateBeams(uint32 diff)
    {
        if (_beamMs > diff)
        {
            _beamMs -= diff;
            return;
        }
        _beamMs = Tune::kBeamRecastMs;
        for (uint32 i = 0; i < kPartCount; ++i)
            KeepBeam(i);
    }

    void StopBeams(bool despawn)
    {
        for (ObjectGuid& guid : _trigger)
        {
            Creature* t = ObjectAccessor::GetCreature(*me, guid);
            if (!t)
                continue;
            t->InterruptNonMeleeSpells(false);
            if (despawn)
            {
                t->DespawnOrUnsummon();
                guid = ObjectGuid::Empty;
            }
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The pulls
    // ----------------------------------------------------------------------------------------------------------------

    // Normal and heroic: five chains on him, every part held (IM1).
    void StartBound()
    {
        for (uint32 i = 0; i < kPartCount; ++i)
        {
            SetPylonObject(i, PylonStatus::Lit);
            _chains[i] = ChainRec();
            _chains[i].on = true;
            KeepBeam(i);
        }
        _counts = Counts{};
        ApplyRoot();
        _pulseDue = Tune::kPulseEveryMs;
        Log("bound", Acore::StringFormat("tier={} chains={}", TierName(_tier), ChainCount()));
    }

    // The hard mode: the pylons dark, no chain, every part loose at 1, growth every 17 s (IM8).
    void StartHardModePull()
    {
        for (uint32 i = 0; i < kPartCount; ++i)
        {
            _chains[i] = ChainRec();
            SetPylonObject(i, PylonStatus::Dark);
            KeepBeam(i);
        }
        _counts = HardModePullCounts();
        for (uint32 i = 0; i < kPartCount; ++i)
            StartPartClock(PartOfPylon(i));
        _partDue[PylonOfPart(Part::Maw)] = Tune::kHmFirstBiteMs;
        _partDue[PylonOfPart(Part::Sight)] = Tune::kHmFirstEyeMs;
        _portalDue = Tune::kHmFirstPortalMs;
        ApplyRoot();
        ApplyFrenzy();
        _growthPeriod = Tune::kHardModeGrowthMs;
        _growthDue = Tune::kHardModeGrowthMs;
        Log("hardmode-pull", Acore::StringFormat("counts={} growth={}s summoners={}", CountsText(_counts),
            _growthPeriod / 1000, uint32(Summoners().size())));
    }

    // The 18 Summoners on the ring (a dead one from an earlier pull stands back up first).
    void CollectSummoners()
    {
        _summoners.clear();
        std::list<Creature*> found;
        me->GetCreatureListWithEntryInGrid(found, NPC_HIGHBORNE_SUMMONER, kSummonerSearchYd);
        for (Creature* c : found)
        {
            if (!c->IsAlive())
                c->Respawn(true);
            Vec2 const at = DungeonKit::PlaneOf(c);
            _summoners.push_back({ c->GetGUID(), SectorOf(at), at });
        }
        std::sort(_summoners.begin(), _summoners.end(),
            [](SummonerRec const& a, SummonerRec const& b) { return a.guid < b.guid; });
        if (_summoners.size() != 18)
            Log("summoners-found", Acore::StringFormat("n={} (18 expected)", _summoners.size()));
    }

    void RestoreSummoners()
    {
        for (SummonerRec const& s : _summoners)
            if (Creature* c = ObjectAccessor::GetCreature(*me, s.guid))
                if (!c->IsAlive())
                    c->Respawn(true);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // IM1 / IM2 the chains, the strain and the snap
    // ----------------------------------------------------------------------------------------------------------------

    // Rooted where he stands while any chain is on him.
    void ApplyRoot()
    {
        bool const held = ChainCount() > 0;
        if (held != me->HasUnitState(UNIT_STATE_ROOT))
            me->SetControlled(held, UNIT_STATE_ROOT);
        if (held)
            me->StopMoving();
    }

    void UpdateHealthMarks()
    {
        float const pct = me->GetHealthPct();
        if (!_hardMode && !_chainsHeld && !_strain.active)
            if (std::optional<uint32> const next = NextChainCrossed(pct, _broken))
            {
                if (_chains[*next].on)
                    StartStrain(*next);
                else
                    ++_broken;  // the package ended it (SetPylonState): nothing left to break
            }
        if (_hm)
            for (float t : _hmLatch.Crossed(pct))
                _hm->OnHealthPct(*this, t);
    }

    void UpdateChains()
    {
        if (_strain.active && _clockMs >= _strain.snapAt)
            Snap();
        if (_strain.active || _chainsHeld)
            return;
        for (uint32 i = 0; i < kPartCount; ++i)
            if (_chains[i].on && _chains[i].forged && _clockMs >= _chains[i].holdUntil)
            {
                StartStrain(i);
                return;
            }
    }

    void StartStrain(uint32 pylon)
    {
        _strain.active = true;
        _strain.pylon = pylon;
        _strain.snapAt = _clockMs + Tune::kStrainMs;
        _lastStrainStart = _clockMs;
        _strainSeen = true;
        me->StopMoving();
        SpellCastResult const bar = me->CastSpell(me, SPELL_STRAIN, false);
        if (Creature* t = Trigger(pylon))
        {
            t->InterruptNonMeleeSpells(false);
            t->CastSpell(me, SPELL_CHAIN_HEAT, true);
        }
        Talk(StrainEmote(PartOfPylon(pylon)));
        float const pct = Tune::kSnapPct(_tier);
        Lane const lane = SnapLane(DungeonKit::PlaneOf(me), pylon);
        MechanicRef ref = Mechanic::Line(me, BossMechanics::Anchor(Position(lane.from.x, lane.from.y,
            FloorZ(me, lane.from))), BossMechanics::Anchor(Position(lane.to.x, lane.to.y, FloorZ(me, lane.to))),
            Tune::kSnapWidthYd, Ms(Tune::kStrainMs));
        ref.Damage(pct).TankDamage(pct).School(kSchoolPhysical).Spell(SPELL_SNAP_HIT)
            .Color(BossMechanics::Color::Red).Within(_bounds).Tag(kTagChainSnap);
        _strain.lane = ref.Handle();
        _portalDue = SnapDelayed(_portalDue);
        _trampleDue = SnapDelayed(_trampleDue);
        Log("strain", Acore::StringFormat("pylon={} part={} forged={} pct={:.0f} lane={:.1f} bar={}", pylon,
            PartName(PartOfPylon(pylon)), _chains[pylon].forged ? 1 : 0, pct,
            DungeonKit::Distance(lane.from, lane.to), uint32(bar)));
    }

    // The lane has hit (the registry resolves it at the same moment): the chain is gone.
    void Snap()
    {
        uint32 const p = _strain.pylon;
        _strain = StrainRec();
        ChainRec const chain = _chains[p];
        _chains[p] = ChainRec();
        if (Creature* t = ObjectAccessor::GetCreature(*me, _trigger[p]))
        {
            t->InterruptNonMeleeSpells(false);
            t->CastSpell(t, SPELL_SNAP_LOOK, true);
        }
        SetPylonObject(p, PylonStatus::Dark);
        ApplyRoot();
        ++_snaps;
        Part const part = PartOfPylon(p);
        uint32 died = 0;
        if (!chain.forged)
        {
            ++_broken;
            // The last chain: the yell comes first, while a Summoner still stands to say it (the snap kills this
            // sector's, and by now the others are gone; R-1-W m3).
            bool const loose = !ChainCount();
            if (loose)
                SummonerSay(YELL_SUMMONER_LOOSE);
            died = KillSector(p);
            if (_heroic)
            {
                HeroicChainStep(_counts, p);
                for (uint32 i = 0; i < kPartCount; ++i)
                    if (_counts[i])
                        StartPartClock(PartOfPylon(i));
                ApplyFrenzy();
            }
            else
                SetPartCount(part, 1);
            if (loose)
            {
                _looseAt = _clockMs;
                if (_heroic)
                    SetGrowthPeriod(Tune::kHeroicLooseGrowthMs);
            }
        }
        else
            SetPartCount(part, chain.returnCount);
        Log("snap", Acore::StringFormat("pylon={} part={} forged={} summoners-died={} chains={} counts={}", p,
            PartName(part), chain.forged ? 1 : 0, died, ChainCount(), CountsText(_counts)));
        if (_hm)
            _hm->OnChain(*this, p, false);
    }

    // SetPylonState under a chain: the chain ends with no strain, no snap and no OnChain; its part comes back.
    void EndChainQuietly(uint32 p)
    {
        ChainRec const chain = _chains[p];
        if (_strain.active && _strain.pylon == p)
        {
            if (_strain.lane)
                Mechanic::Cancel(me, _strain.lane);
            _strain = StrainRec();
            if (me->FindCurrentSpellBySpellId(SPELL_STRAIN))
                me->InterruptNonMeleeSpells(false);
        }
        _chains[p] = ChainRec();
        if (Creature* t = ObjectAccessor::GetCreature(*me, _trigger[p]))
            t->InterruptNonMeleeSpells(false);
        ApplyRoot();
        if (chain.forged)
            SetPartCount(PartOfPylon(p), chain.returnCount);
        Log("chain-ended", Acore::StringFormat("pylon={} forged={}", p, chain.forged ? 1 : 0));
    }

    // Normal and heroic: the Summoners behind a broken chain (its sector of the ring) die.
    uint32 KillSector(uint32 pylon)
    {
        uint32 killed = 0;
        for (SummonerRec const& s : _summoners)
        {
            if (s.sector != pylon)
                continue;
            Creature* c = ObjectAccessor::GetCreature(*me, s.guid);
            if (!c || !c->IsAlive())
                continue;
            Unit::Kill(me, c, false);
            ++killed;
        }
        _summonersKilled += killed;
        return killed;
    }

    uint64 SnapDelayed(uint64 due) const
    {
        return _strainSeen ? DelayedBySnap(due, _lastStrainStart) : due;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // IM8 the counts and the part clocks
    // ----------------------------------------------------------------------------------------------------------------

    // A part's 20 s clock starts the first time it is loose (its first beat at once); the Portal's clock also
    // carries the Trample, so either of those two starts it.
    void StartPartClock(Part part)
    {
        uint32 const i = PylonOfPart(part);
        if (_clockOn[i])
            return;
        _clockOn[i] = true;
        if (part == Part::Gate || part == Part::Limbs)
        {
            if (!_portalClockOn)
            {
                _portalClockOn = true;
                _portalDue = SnapDelayed(_clockMs);
            }
            return;
        }
        _partDue[i] = _clockMs;
    }

    void UpdateGrowth()
    {
        if (_heroic && !_hardMode && _looseAt && !_enrageLogged && _clockMs >= _looseAt + Tune::kHeroicEnrageMarkMs)
        {
            _enrageLogged = true;
            Log("enrage", Acore::StringFormat("counts={} (40 s loose: the counts are his enrage)",
                CountsText(_counts)));
        }
        if (!_growthPeriod || !_growthDue || _clockMs < _growthDue)
            return;
        _growthDue = NextDue(_growthDue, _growthPeriod, _clockMs);
        uint32 const rose = Grow(_counts);
        if (!rose)
            return;
        ++_growthSteps;
        ApplyFrenzy();
        if (!_ceilingLogged && std::any_of(_counts.begin(), _counts.end(),
            [](uint32 n) { return n >= Tune::kCountCeiling; }))
        {
            _ceilingLogged = true;
            Log("count-ceiling", Acore::StringFormat("count={} (rule 48: technical ceiling)", Tune::kCountCeiling));
        }
        Log("growth", Acore::StringFormat("n={} rose={} counts={}", _growthSteps, rose, CountsText(_counts)));
        if (_hm)
            _hm->OnGrowth(*this);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // IM3 the Eyes and Withering Gaze
    // ----------------------------------------------------------------------------------------------------------------

    void UpdateEyes()
    {
        for (auto it = _eyes.begin(); it != _eyes.end();)
        {
            Creature* eye = ObjectAccessor::GetCreature(*me, it->guid);
            if (!eye || !eye->IsAlive())
            {
                if (eye)
                    eye->DespawnOrUnsummon(Milliseconds(2000));
                ++_eyesKilled;
                it = _eyes.erase(it);
                continue;
            }
            Gaze(eye, *it);
            ++it;
        }
        uint32 const i = PylonOfPart(Part::Sight);
        if (!_counts[i] || !_clockOn[i] || _clockMs < _partDue[i])
            return;
        _partDue[i] = NextDue(_partDue[i], Tune::kEyeEveryMs, _clockMs);
        OpenEyes();
    }

    bool OpenEyes()
    {
        std::vector<Player*> players = FightPlayers();
        if (players.empty())
            return false;
        uint32 want = EyesPerCast(_tier, _counts[PylonOfPart(Part::Sight)]);
        if (_eyes.size() + want > Tune::kLiveEyesCeiling)
        {
            want = _eyes.size() < Tune::kLiveEyesCeiling ? Tune::kLiveEyesCeiling - uint32(_eyes.size()) : 0;
            if (!_eyeCeilingLogged)
            {
                _eyeCeilingLogged = true;
                Log("eye-ceiling", Acore::StringFormat("live={} (rule 48: technical ceiling)", _eyes.size()));
            }
        }
        if (!want)
            return false;
        std::shuffle(players.begin(), players.end(), Rng());
        std::vector<Vec2> const spots = EyeSpots(DungeonKit::PlaneOf(me), Rand01() * DungeonKit::kTwoPi, want);
        std::vector<Position> at;
        for (Vec2 const& s : spots)
            at.emplace_back(s.x, s.y, FloorZ(me, s), DungeonKit::BearingTo(s, DungeonKit::PlaneOf(me)));
        DungeonKit::WaveSpec spec;
        spec.entry = NPC_EYE;
        spec.health = Tune::kEyeHealth(_tier);
        spec.type = TEMPSUMMON_MANUAL_DESPAWN;
        spec.passive = true;
        std::vector<Creature*> const made = DungeonKit::SummonWave(me, spec, at, summons);
        std::string who;
        for (std::size_t n = 0; n < made.size(); ++n)
        {
            Creature* eye = made[n];
            eye->SetControlled(true, UNIT_STATE_ROOT);
            Player* target = players[n % players.size()];     // more Eyes than players: they wrap (question 4)
            EyeRec rec{ eye->GetGUID(), target->GetGUID(), _clockMs, _clockMs + Tune::kGazeTickMs };
            eye->CastSpell(target, SPELL_GAZE, true);
            _eyes.push_back(rec);
            who += Acore::StringFormat("{}{}", who.empty() ? "" : ",", target->GetName());
        }
        _eyesOpened += uint32(made.size());
        ++_eyeCasts;
        Log("eyes", Acore::StringFormat("n={} eyes={} of {} live={} on={}", _eyeCasts, made.size(), want,
            _eyes.size(), who));
        return !made.empty();
    }

    // The gaze on its player: the channel kept up, a tick a second rising every 3 s. A dead or gone player: the Eye
    // turns to another (one no other Eye watches when there is one) and its gaze starts over.
    void Gaze(Creature* eye, EyeRec& rec)
    {
        Player* target = ObjectAccessor::GetPlayer(*me, rec.target);
        if (!CountsAsPlayer(target) || !InBasinBand(DungeonKit::PlaneOf(target), target->GetPositionZ()))
        {
            target = NewGazeTarget(rec.guid);
            if (!target)
                return;
            rec.target = target->GetGUID();
            rec.gazeStart = _clockMs;
            rec.nextTick = _clockMs + Tune::kGazeTickMs;
            eye->InterruptNonMeleeSpells(false);
        }
        if (!eye->FindCurrentSpellBySpellId(SPELL_GAZE))
            eye->CastSpell(target, SPELL_GAZE, true);
        if (_clockMs < rec.nextTick)
            return;
        rec.nextTick += Tune::kGazeTickMs;
        int32 const amount = int32(std::max<uint32>(1u, RefFlatOn(target, GazePct(_tier, _clockMs - rec.gazeStart))));
        eye->CastCustomSpell(target, SPELL_GAZE_TICK, &amount, nullptr, nullptr, true);
    }

    Player* NewGazeTarget(ObjectGuid self)
    {
        std::vector<Player*> players = FightPlayers();
        if (players.empty())
            return nullptr;
        std::vector<Player*> free;
        for (Player* p : players)
            if (std::none_of(_eyes.begin(), _eyes.end(),
                [p, self](EyeRec const& e) { return e.guid != self && e.target == p->GetGUID(); }))
                free.push_back(p);
        std::vector<Player*> const& from = free.empty() ? players : free;
        return from[std::min<std::size_t>(from.size() - 1, std::size_t(Rand01() * float(from.size())))];
    }

    // ----------------------------------------------------------------------------------------------------------------
    // IM4 Infected Bite
    // ----------------------------------------------------------------------------------------------------------------

    void UpdateBite()
    {
        if (!_biteTarget.IsEmpty())
        {
            Unit* target = ObjectAccessor::GetUnit(*me, _biteTarget);
            if (!target || !target->IsAlive() || !target->HasAura(SPELL_BITE, me->GetGUID()))
            {
                if (target && target->IsAlive() && _clockMs < _biteEnd)
                    Log("bite-dispelled", Acore::StringFormat("on={} left={}s", target->GetName(),
                        (_biteEnd - _clockMs) / 1000));
                _biteTarget = ObjectGuid::Empty;
            }
            else if (_clockMs >= _biteTick)
            {
                _biteTick += Tune::kBiteTickMs;
                int32 const amount = int32(std::max<uint32>(1u, RefFlatOn(target, BiteTickPct(_tier, _biteCount))));
                me->CastCustomSpell(target, SPELL_BITE_TICK, &amount, nullptr, nullptr, true);
            }
        }
        uint32 const i = PylonOfPart(Part::Maw);
        if (!_counts[i] || !_clockOn[i] || _clockMs < _partDue[i])
            return;
        _partDue[i] = NextDue(_partDue[i], Tune::kBiteEveryMs, _clockMs);
        Bite();
    }

    bool Bite()
    {
        Unit* tank = me->GetVictim();
        if (!tank)
            return false;
        _biteCount = _counts[PylonOfPart(Part::Maw)];
        int32 const taken = int32(BiteTakenPct(_tier, _biteCount));
        me->CastCustomSpell(tank, SPELL_BITE, &taken, nullptr, nullptr, true);
        if (!tank->HasAura(SPELL_BITE, me->GetGUID()))
        {
            Log("bite-missed", Acore::StringFormat("on={}", tank->GetName()));
            return false;
        }
        _biteTarget = tank->GetGUID();
        _biteTick = _clockMs + Tune::kBiteTickMs;
        _biteEnd = _clockMs + Tune::kBiteMs;
        ++_bites;
        Log("bite", Acore::StringFormat("n={} on={} count={} taken={}% tick={:.0f}%", _bites, tank->GetName(),
            _biteCount, taken, BiteTickPct(_tier, _biteCount)));
        return true;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // IM5 the Portals and IM6 the Trample
    // ----------------------------------------------------------------------------------------------------------------

    // The Portal's beat: the Portals when the Gate is loose, and the Trample 4 s later when the Limbs are.
    void UpdatePortal()
    {
        if (!_portalClockOn || _clockMs < _portalDue)
            return;
        _portalDue = NextDue(_portalDue, Tune::kPortalEveryMs, _clockMs);
        if (_counts[PylonOfPart(Part::Gate)])
            OpenPortals();
        if (_counts[PylonOfPart(Part::Limbs)] && !_trampleDue)
            _trampleDue = _clockMs + Tune::kTrampleAfterPortalMs;
    }

    bool OpenPortals()
    {
        std::vector<Player*> const players = FightPlayers();
        uint32 const n = PortalsPerCast(_tier, _counts[PylonOfPart(Part::Gate)], uint32(players.size()));
        if (!n)
            return false;
        DungeonKit::PickRule rule;
        rule.nonTank = false;   // the tank included
        ExcludeOffFloor(rule);
        std::vector<Player*> const targets = DungeonKit::PickPlayers(me, rule, n);
        if (targets.empty())
            return false;
        float const pct = Tune::kPortalPct(_tier);
        std::shared_ptr<std::vector<ObjectGuid>> throws = _throws;
        std::string who;
        for (Player* p : targets)
        {
            MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(p->GetPosition()), Tune::kPortalRadiusYd,
                Ms(Tune::kPortalWarnMs));
            ref.Damage(pct).TankDamage(pct).School(kSchoolShadow).Spell(SPELL_PORTAL_HIT)
                .Color(BossMechanics::Color::Purple).Within(_bounds).Tag(kTagPortal)
                .OnHit([throws](Unit* hit)
                {
                    if (hit && hit->IsPlayer())
                        throws->push_back(hit->GetGUID());  // RB-64: the throw runs in his next UpdateAI
                });
            Track(ref.Handle());
            who += Acore::StringFormat("{}{}{}", who.empty() ? "" : ",", p->GetName(),
                p == me->GetVictim() ? "(tank)" : "");
        }
        ++_portals;
        Log("portal", Acore::StringFormat("n={} portals={} pct={:.0f} on={}", _portals, targets.size(), pct, who));
        return true;
    }

    // Anyone a Portal caught is thrown up over him and lands at his feet (rule 44: on his floor).
    void HandleThrows()
    {
        if (_throws->empty())
            return;
        std::vector<ObjectGuid> const throws = std::move(*_throws);
        _throws->clear();
        Vec2 const boss = DungeonKit::PlaneOf(me);
        for (ObjectGuid const& guid : throws)
        {
            Player* player = ObjectAccessor::GetPlayer(*me, guid);
            if (!CountsAsPlayer(player) || !player->IsInMap(me))
                continue;
            Vec2 const from = DungeonKit::PlaneOf(player);
            Vec2 const land = PortalLanding(boss, from);
            Throw const t = ThrowFor(DungeonKit::Distance(from, land));
            player->CastSpell(player, SPELL_PORTAL_LOOK, true);
            DungeonKit::JumpTo(player, Position(land.x, land.y, FloorZ(me, land), DungeonKit::BearingTo(land, boss)),
                t.speedXY, t.speedZ);
            ++_thrown;
            Log("portal-throw", Acore::StringFormat("player={} to=({:.1f}, {:.1f}) flight={:.2f}s", player->GetName(),
                land.x, land.y, t.flightS));
        }
    }

    void UpdateTrample()
    {
        for (auto it = _stompAt.begin(); it != _stompAt.end();)
        {
            if (_clockMs >= *it)
            {
                me->CastSpell(me, SPELL_TRAMPLE_LOOK, true);
                it = _stompAt.erase(it);
                continue;
            }
            ++it;
        }
        if (!_trampleDue || _clockMs < _trampleDue || _clockMs < _trampleRetryAt)
            return;
        if (!_counts[PylonOfPart(Part::Limbs)])
        {
            _trampleDue = 0;    // the Limbs were bound meanwhile (the hard mode)
            return;
        }
        if (me->HasUnitState(UNIT_STATE_CASTING))
        {
            _trampleRetryAt = _clockMs + Tune::kRetryMs;    // the strain bar: rule 15
            return;
        }
        StartTrample();
    }

    bool StartTrample()
    {
        me->StopMoving();
        SpellCastResult const result = me->CastSpell(me, SPELL_TRAMPLE_CAST, false);
        if (result != SPELL_CAST_OK)
        {
            _trampleRetryAt = _clockMs + Tune::kRetryMs;    // rule 15
            Log("trample-refused", Acore::StringFormat("result={}", uint32(result)));
            return false;
        }
        _trampleDue = 0;
        ++_tramples;
        uint32 const stomps = StompsPerTrample(_tier, _counts[PylonOfPart(Part::Limbs)]);
        float const pct = Tune::kTramplePct(_tier);
        for (uint32 i = 0; i < stomps; ++i)
        {
            MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(me), StompRadius(i), Ms(StompLandMs(i)));
            ref.Damage(pct).TankDamage(pct).School(kSchoolPhysical).Spell(SPELL_TRAMPLE_HIT)
                .Color(BossMechanics::Color::Red).Within(_bounds).Tag(kTagTrample);
            Track(ref.Handle());
            _stompAt.push_back(_clockMs + StompLandMs(i));
        }
        _stomps += stomps;
        if (stomps >= Tune::kStompCeiling && !_stompCeilingLogged)
        {
            _stompCeilingLogged = true;
            Log("stomp-ceiling", Acore::StringFormat("stomps={} (rule 48: technical ceiling)", stomps));
        }
        Log("trample", Acore::StringFormat("n={} stomps={} last={:.0f}yd pct={:.0f}", _tramples, stomps,
            StompRadius(stomps ? stomps - 1 : 0), pct));
        return true;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // IM7 Frenzy (rule 25: reasserted every second)
    // ----------------------------------------------------------------------------------------------------------------

    void UpdateFrenzy(uint32 diff)
    {
        if (_frenzyMs > diff)
        {
            _frenzyMs -= diff;
            return;
        }
        _frenzyMs = Tune::kReassertMs;
        ApplyFrenzy();
    }

    void ApplyFrenzy()
    {
        uint32 const count = _counts[PylonOfPart(Part::Rage)];
        if (!count || !_engaged)
        {
            if (me->HasAura(SPELL_FRENZY))
                me->RemoveAurasDueToSpell(SPELL_FRENZY);
            _frenzyCount = 0;
            return;
        }
        if (me->HasAura(SPELL_FRENZY) && _frenzyCount == count)
            return;
        me->RemoveAurasDueToSpell(SPELL_FRENZY);
        int32 const damage = int32(FrenzyDamagePct(_tier, count));
        int32 const haste = int32(FrenzyHastePct(_tier, count));
        me->CastCustomSpell(me, SPELL_FRENZY, &damage, &haste, nullptr, true);
        if (!_frenzyCount)
            Talk(EMOTE_FRENZY);
        if (_frenzyCount != count)
            Log("frenzy", Acore::StringFormat("count={} damage={}% haste={}%", count, damage, haste));
        _frenzyCount = count;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // IM11 no one in reach (normal and heroic, while any chain holds)
    // ----------------------------------------------------------------------------------------------------------------

    void UpdatePulse()
    {
        if (_hardMode || !ChainCount() || _clockMs < _pulseDue)
            return;
        _pulseDue = NextDue(_pulseDue, Tune::kPulseEveryMs, _clockMs);
        std::vector<Player*> const players = FightPlayers();
        bool const inReach = std::any_of(players.begin(), players.end(),
            [this](Player* p) { return me->IsWithinMeleeRange(p); });
        if (inReach)
        {
            _pulseStreak = 0;
            return;
        }
        Pulse(players);
    }

    void Pulse(std::vector<Player*> const& players)
    {
        GuidSet targets;
        for (Player* p : players)
            if (p->IsInCombat())
                targets.insert(p->GetGUID());   // in-combat enemies only (the AoE rule)
        if (targets.empty())
            return;
        DungeonKit::RegistryHitSpec spec;
        spec.pct = Tune::kPulsePct;
        spec.tankPct = Tune::kPulsePct;
        spec.school = kSchoolShadow;
        spec.spellId = SPELL_PULSE_HIT;
        spec.weakened = false;
        spec.tag = kTagPulse;
        Track(DungeonKit::RegistryHit(me, targets, spec));
        me->CastSpell(me, SPELL_PULSE_LOOK, true);
        ++_pulses;
        if (!_pulseStreak++)
            Log("pulse", Acore::StringFormat("n={} hit={} pct={:.0f} (no one in reach)", _pulses, targets.size(),
                Tune::kPulsePct));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The loose leash (NAVMESH West 5: within 60 yd of the center)
    // ----------------------------------------------------------------------------------------------------------------

    bool UpdateLeash(uint32 diff)
    {
        float const d = DungeonKit::Distance(DungeonKit::PlaneOf(me), Center());
        if (d <= kLooseLeashYd)
        {
            _leashOutMs = 0;
            return true;
        }
        _leashOutMs += diff;
        if (_leashOutMs < Tune::kLooseLeashGraceMs)
            return true;
        Log("leash", Acore::StringFormat("from-center={:.1f}", d));
        EnterEvadeMode(EVADE_REASON_BOUNDARY);
        return false;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Boss data (spec "Bots", "Boss data")
    // ----------------------------------------------------------------------------------------------------------------

    void Describe()
    {
        BossMechanics::Descriptor d;
        d.targets.emplace_back(NPC_EYE, 3, BossMechanics::Who::Dps);
        d.targets.emplace_back(NPC_IMMOLTHAR, 1, BossMechanics::Who::Dps);
        d.dispels.emplace_back(SPELL_BITE, 1);      // optional: it ends by itself
        d.ignores.emplace_back(NPC_HIGHBORNE_SUMMONER);
        if (_hm)
            _hm->DescribeExtra(*this, d);
        Mechanic::Describe(me, std::move(d));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // `.dbtest diremaul immolthar` entry points
    // ----------------------------------------------------------------------------------------------------------------

    enum class TestMechanic : uint8
    {
        Snap,
        Eye,
        Bite,
        Portal,
        Trample,
        Grow,
        Pulse,
    };

    std::string TestFire(TestMechanic mechanic)
    {
        if (!me->IsEngaged() || !_engaged)
            return "Immol'thar must be in combat (the picks read the fight's players).";
        switch (mechanic)
        {
            case TestMechanic::Snap:
            {
                if (_strain.active)
                    return "A chain is straining already.";
                for (uint32 i = 0; i < kPartCount; ++i)
                    if (_chains[i].on && (_chains[i].forged || i == _broken))
                    {
                        StartStrain(i);
                        return {};
                    }
                return "No chain on him to snap.";
            }
            case TestMechanic::Eye:
                if (!_counts[PylonOfPart(Part::Sight)])
                    SetPartCount(Part::Sight, 1);
                if (!OpenEyes())
                    return "No Eye (nobody in his basin, or the live ceiling).";
                break;
            case TestMechanic::Bite:
                if (!_counts[PylonOfPart(Part::Maw)])
                    SetPartCount(Part::Maw, 1);
                if (!Bite())
                    return "No Bite (no victim, or the aura did not land).";
                break;
            case TestMechanic::Portal:
                if (!_counts[PylonOfPart(Part::Gate)])
                    SetPartCount(Part::Gate, 1);
                if (!OpenPortals())
                    return "No Portal (nobody on his floor).";
                break;
            case TestMechanic::Trample:
                if (me->HasUnitState(UNIT_STATE_CASTING))
                    return "He is casting.";
                if (!_counts[PylonOfPart(Part::Limbs)])
                    SetPartCount(Part::Limbs, 1);
                if (!StartTrample())
                    return "The Trample bar was refused.";
                break;
            case TestMechanic::Grow:
                if (!Grow(_counts))
                    return "No part is loose.";
                ++_growthSteps;
                ApplyFrenzy();
                Log("growth", Acore::StringFormat("n={} (test) counts={}", _growthSteps, CountsText(_counts)));
                if (_hm)
                    _hm->OnGrowth(*this);
                break;
            case TestMechanic::Pulse:
                Pulse(FightPlayers());
                break;
        }
        return {};
    }

    std::string TestState() const
    {
        std::string pylons;
        for (uint32 i = 0; i < kPartCount; ++i)
            pylons += Acore::StringFormat("{}{}{}", i ? "," : "", PylonStatusName(_pylonState[i]),
                _chains[i].on ? (_chains[i].forged ? "+forged" : "+chain") : "");
        return Acore::StringFormat("t={}s tier={} hp={:.1f} chains={} broken={} straining={} counts={} pylons={} "
            "growth={}ms eyes={} summoners={} snaps={} bites={} portals={} tramples={} pulses={} next-portal={}s{}",
            _clockMs / 1000, TierName(_tier), me->GetHealthPct(), ChainCount(), _broken, _strain.active ? 1 : 0,
            CountsText(_counts), pylons, _growthPeriod, _eyes.size(), uint32(Summoners().size()), _snaps, _bites,
            _portals, _tramples, _pulses, _portalDue > _clockMs ? (_portalDue - _clockMs) / 1000 : 0,
            _hm ? " hm=" + _hm->Describe() : std::string());
    }

    bool HeroicNumbers() const { return _heroic; }

private:
    // Rule 5: players off his floor (the Summoners' ring above) are never picked.
    void ExcludeOffFloor(DungeonKit::PickRule& rule) const
    {
        for (ThreatReference const* ref : me->GetThreatMgr().GetUnsortedThreatList())
        {
            Unit* unit = ref->GetVictim();
            if (unit && !InBasinBand(DungeonKit::PlaneOf(unit), unit->GetPositionZ()))
                rule.exclude.push_back(unit->GetGUID().GetRawValue());
        }
    }

    // RB-1: every aura, shape, unit, object, latch and clock of a pull, in one place (reset, evade, death, a new pull).
    // OnEnd first, with the fight still whole.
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
        if (_strain.lane)
            Mechanic::Cancel(me, _strain.lane);
        if (_engaged)
            Mechanic::EndEncounter(me);
        for (EyeRec const& e : _eyes)
            if (Creature* c = ObjectAccessor::GetCreature(*me, e.guid))
                c->DespawnOrUnsummon();
        summons.DespawnAll();
        if (me->HasUnitState(UNIT_STATE_CASTING))
            me->InterruptNonMeleeSpells(false);
        me->SetControlled(false, UNIT_STATE_ROOT);
        me->RemoveAurasDueToSpell(SPELL_FRENZY);
        if (instance)
            for (uint32 spell : { uint32(SPELL_BITE), uint32(SPELL_GAZE) })
                instance->DoRemoveAurasDueToSpellOnPlayers(spell);
        RestoreSummoners();
        // Won: the chains fall and the pylons go dark for good. Otherwise the idle look comes back (lit, chained).
        StopBeams(won);
        for (uint32 i = 0; i < kPartCount; ++i)
            if (won || _pylonState[i] != PylonStatus::None)
                SetPylonObject(i, won ? PylonStatus::Dark : PylonStatus::Lit);
        _throws->clear();
        _eyes.clear();
        _summoners.clear();
        _stompAt.clear();
        _chains = {};
        _strain = StrainRec();
        _counts = Counts{};
        _clockOn = {};
        _partDue = {};
        _hmLatch.Clear();
        _bounds = {};
        _engaged = false;
        _heroic = false;
        _hardMode = false;
        _tier = Tier::Normal;
        _clockMs = 0;
        _broken = 0;
        _chainsHeld = false;
        _heldAt = 0;
        _lastStrainStart = 0;
        _strainSeen = false;
        _growthPeriod = 0;
        _growthDue = 0;
        _looseAt = 0;
        _enrageLogged = false;
        _portalClockOn = false;
        _portalDue = 0;
        _trampleDue = 0;
        _trampleRetryAt = 0;
        _biteTarget = ObjectGuid::Empty;
        _biteTick = 0;
        _biteEnd = 0;
        _biteCount = 0;
        _pulseDue = 0;
        _pulseStreak = 0;
        _frenzyCount = 0;
        _frenzyMs = 0;
        _beamMs = 0;
        _idleMs = 0;
        _leashOutMs = 0;
        _snaps = 0;
        _forged = 0;
        _eyeCasts = 0;
        _eyesOpened = 0;
        _eyesKilled = 0;
        _bites = 0;
        _portals = 0;
        _thrown = 0;
        _tramples = 0;
        _stomps = 0;
        _pulses = 0;
        _growthSteps = 0;
        _summonersKilled = 0;
        _ceilingLogged = false;
        _eyeCeilingLogged = false;
        _stompCeilingLogged = false;
        _arena.Reset();
    }

    DungeonKit::ArenaGuard _arena;
    std::shared_ptr<std::vector<ObjectGuid>> _throws;   // players a Portal caught, thrown next tick
    std::unique_ptr<ImmoltharHardMode> _hm;
    ThresholdLatch _hmLatch;
    BossMechanics::SpotBounds _bounds;
    std::vector<MechanicHandle> _tracked;
    std::array<ObjectGuid, kPartCount> _pylonGo{};
    std::array<PylonStatus, kPartCount> _pylonState{ { PylonStatus::None, PylonStatus::None, PylonStatus::None,
        PylonStatus::None, PylonStatus::None } };
    std::array<ObjectGuid, kPartCount> _trigger{};
    std::array<ChainRec, kPartCount> _chains{};
    StrainRec _strain;
    Counts _counts{};
    std::array<bool, kPartCount> _clockOn{};       // the part's 20 s clock runs (it was loose once)
    std::array<uint64, kPartCount> _partDue{};     // Sight and Maw (the Gate and Limbs ride _portalDue)
    std::vector<EyeRec> _eyes;
    std::vector<SummonerRec> _summoners;
    std::vector<uint64> _stompAt;
    Tier _tier = Tier::Normal;
    uint64 _clockMs = 0;                            // ms since the pull: every timer of the fight
    uint32 _broken = 0;                             // IM1 chains broken by his health marks
    bool _chainsHeld = false;
    uint64 _heldAt = 0;
    uint64 _lastStrainStart = 0;
    bool _strainSeen = false;
    uint32 _growthPeriod = 0;
    uint64 _growthDue = 0;
    uint64 _looseAt = 0;
    bool _enrageLogged = false;
    bool _portalClockOn = false;
    uint64 _portalDue = 0;
    uint64 _trampleDue = 0;
    uint64 _trampleRetryAt = 0;
    ObjectGuid _biteTarget;
    uint64 _biteTick = 0;
    uint64 _biteEnd = 0;
    uint32 _biteCount = 0;
    uint64 _pulseDue = 0;
    uint32 _pulseStreak = 0;
    uint32 _frenzyCount = 0;
    uint32 _frenzyMs = 0;
    uint32 _beamMs = 0;
    uint32 _idleMs = 0;
    uint32 _leashOutMs = 0;
    uint32 _snaps = 0;
    uint32 _forged = 0;
    uint32 _eyeCasts = 0;
    uint32 _eyesOpened = 0;
    uint32 _eyesKilled = 0;
    uint32 _bites = 0;
    uint32 _portals = 0;
    uint32 _thrown = 0;
    uint32 _tramples = 0;
    uint32 _stomps = 0;
    uint32 _pulses = 0;
    uint32 _growthSteps = 0;
    uint32 _summonersKilled = 0;
    bool _engaged = false;
    bool _heroic = false;
    bool _hardMode = false;
    bool _quietSummon = false;
    bool _ceilingLogged = false;
    bool _eyeCeilingLogged = false;
    bool _stompCeilingLogged = false;
    bool _pylonMissingLogged = false;
};

// ---------------------------------------------------------------------------------------------------------------------
// The hard mode package's registry (ImmoltharFight.h)
// ---------------------------------------------------------------------------------------------------------------------

void DireMaulImmolthar::RegisterImmoltharHardMode(ImmoltharHardModeFactory factory)
{
    Factory() = std::move(factory);
}

std::unique_ptr<ImmoltharHardMode> DireMaulImmolthar::CreateImmoltharHardMode(ImmoltharFight& fight)
{
    return Factory() ? Factory()(fight) : nullptr;
}

bool DireMaulImmolthar::ImmoltharHardModeRegistered()
{
    return bool(Factory());
}

ImmoltharFight* DireMaulImmolthar::FindImmoltharFight(Map* map)
{
    InstanceMap* instanceMap = map ? map->ToInstanceMap() : nullptr;
    InstanceScript* instance = instanceMap ? instanceMap->GetInstanceScript() : nullptr;
    if (!instance)
        return nullptr;
    Creature* boss = map->GetCreature(instance->GetGuidData(kGuidBossBase + BOSS_IMMOLTHAR));
    auto* ai = boss && boss->IsAIEnabled ? dynamic_cast<boss_immolthar_rework*>(boss->AI()) : nullptr;
    return ai && ai->Engaged() ? ai : nullptr;
}

namespace
{
    boss_immolthar_rework* FindImmoltharAI(ChatHandler* handler)
    {
        Creature* boss = DireMaulTest::FindBoss(handler, NPC_IMMOLTHAR);
        if (!boss)
            return nullptr;
        auto* ai = boss->IsAIEnabled ? dynamic_cast<boss_immolthar_rework*>(boss->AI()) : nullptr;
        if (!ai)
            handler->SendErrorMessage("{}", "Immol'thar is not running boss_immolthar_rework (check the ScriptName).");
        return ai;
    }

    bool Fire(ChatHandler* handler, boss_immolthar_rework::TestMechanic mechanic, char const* what)
    {
        boss_immolthar_rework* ai = FindImmoltharAI(handler);
        if (!ai)
            return false;
        std::string const error = ai->TestFire(mechanic);
        if (!error.empty())
        {
            handler->SendErrorMessage("{}", error);
            return false;
        }
        handler->PSendSysMessage("Immol'thar: {} fired ({}).", what, ai->HeroicNumbers() ? "heroic numbers"
            : "normal numbers");
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return DireMaulTest::ShowBossInfo(handler, NPC_IMMOLTHAR, BOSS_IMMOLTHAR);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_immolthar_rework* ai = FindImmoltharAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("Immol'thar: {}", ai->TestState());
        return true;
    }

    bool HandleSnap(ChatHandler* handler)
    {
        return Fire(handler, boss_immolthar_rework::TestMechanic::Snap,
            "Chain Snap (IM2: the next chain strains 3 s, then its 6 yd lane)");
    }

    bool HandleEye(ChatHandler* handler)
    {
        return Fire(handler, boss_immolthar_rework::TestMechanic::Eye,
            "Eye of Immol'thar (IM3: the count of Eyes 15 yd out, each gazing at a player)");
    }

    bool HandleBite(ChatHandler* handler)
    {
        return Fire(handler, boss_immolthar_rework::TestMechanic::Bite,
            "Infected Bite (IM4: 10 s on the tank)");
    }

    bool HandlePortal(ChatHandler* handler)
    {
        return Fire(handler, boss_immolthar_rework::TestMechanic::Portal,
            "Portal of Immol'thar (IM5: 6 yd under the count of players; the caught thrown to his feet)");
    }

    bool HandleTrample(ChatHandler* handler)
    {
        return Fire(handler, boss_immolthar_rework::TestMechanic::Trample,
            "Trample (IM6: 3 s bar, the count of stomps 2 s apart, 10 yd and 3 yd wider each)");
    }

    bool HandleGrow(ChatHandler* handler)
    {
        return Fire(handler, boss_immolthar_rework::TestMechanic::Grow,
            "growth (IM8: every loose part +1 now)");
    }

    bool HandlePulse(ChatHandler* handler)
    {
        return Fire(handler, boss_immolthar_rework::TestMechanic::Pulse,
            "no-reach pulse (IM11: 30% to everyone)");
    }

    ChatCommandTable const& ImmoltharTestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",    HandleInfo,    SEC_GAMEMASTER, Console::No },
            { "state",   HandleState,   SEC_GAMEMASTER, Console::No },
            { "snap",    HandleSnap,    SEC_GAMEMASTER, Console::No },
            { "eye",     HandleEye,     SEC_GAMEMASTER, Console::No },
            { "bite",    HandleBite,    SEC_GAMEMASTER, Console::No },
            { "portal",  HandlePortal,  SEC_GAMEMASTER, Console::No },
            { "trample", HandleTrample, SEC_GAMEMASTER, Console::No },
            { "grow",    HandleGrow,    SEC_GAMEMASTER, Console::No },
            { "pulse",   HandlePulse,   SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_immolthar_rework()
{
    RegisterDungeonReworkCreatureAI(boss_immolthar_rework, DireMaulRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_dm_eye_of_immolthar, DireMaulRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_dm_highborne_summoner, DireMaulRework::kInstanceScriptName);
    DireMaulTest::RegisterBoss("immolthar", ImmoltharTestCommands());
}
