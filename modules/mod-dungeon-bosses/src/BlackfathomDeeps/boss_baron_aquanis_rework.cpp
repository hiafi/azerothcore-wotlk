/*
 * mod-dungeon-bosses, Blackfathom Deeps D1: Baron Aquanis (12876), the first boss, "the jump puzzle is his fight"
 * (ruling 6). Build spec docs/dungeons/blackfathom-deeps-rework.md "Baron Aquanis" (S:117-301); handoff section 3.5
 * D1 digest, 3.6, 3.8, 3.9 row 1, section 7 #11, #16, #26, #27 and section 10. Filled from WP-S0's stub (the script
 * name, the slot, the arena guard, NoAssist, the pull and death lines); the pure half is BaronAquanisLogic.h.
 *
 *   slot      SLOT_BARON (4); ScriptName boss_baron_aquanis_rework (bound by
 *             source/npcs/blackfathom_deeps/baron_aquanis.py)
 *   numbers   BlackfathomDeepsRework::Health::kBaron (normal x2.0 on paladin 23 (his stock 24 rank 2 set to 23 rank 1);
 *             heroic per section 3.6)
 *   spells    kSpellsBaron 221000-221011 used; creature 301922 (the rock stalker, one per rock)
 *   body      hovering at his spawn over the first pool (the S0 rev, guid 3019580; the D1 rev's movement row keeps
 *             gravity off), scale 5 and a set combat reach of 15, rooted; he swings at the top threat in his reach and
 *             casts Frostbolt at his victim while nobody is in it
 *
 *   Swell       slots at 8 s, then every 15 s (heroic: 15 s less 1 s a slot, held at the technical floor of 3 s), every
 *               third slot a Surge instead. The rock most players stand on (a tie to the tank's rock) is marked for 3
 *               s (a registry Zone over BM-B1's island box, tags 900-902, the emote) and takes 30% (heroic 60%) Frost
 *               and Weakened; whoever is hit is washed into the water. The rock then floods (a telegraph-only lasting
 *               Zone, tag 907: anyone on it is washed off at no cost) for 10 s. Heroic: every rock but one floods; the
 *               dry rock is a neighbor of the group's rock, never the same rock twice running, cleared as the Swell is
 *               marked; the rest stay flooded until the next Swell lands.
 *   Spat Back   S0's water box: a body under the surface for 1.5 s is flung (MoveJump) to the nearest dry spot on a
 *               rock that is neither flooded nor about to be hit; pets go with their owners (rule 110; a pet left in
 *               the water lands by its owner). Heroic: each flung player takes a Waterlogged stack for the fight, 50%
 *               more Swell and Surge damage a stack (the script's surcharge hit on top of the registry's), no cap.
 *   Surge       a 6 s bar that must land (Physical, never Frost: a Frostbolt kick never locks it), a yell and an
 *               emote, a Stack on the calm rock (tag 903; never the group's rock, heroic the far end of the line), and
 *               Zones on every other rock (tag 906): 50% (heroic 150%) Frost, no Weakened, washed off. Every held
 *               flood lifts as the bar starts (R-1 ruling 1 A), so the way to the calm rock is never flooded.
 *   Frostbolt   a 3 s kickable bar (Frost) at a random player, the tank included: 25% (heroic 40%) and a 50% slow
 *               (Magic) for 4 s (heroic until dispelled). Normal: one after each Swell or Surge lands; heroic every 12
 *               s; the filler at his victim while nobody is in his reach.
 *
 * The arena (R-1 ruling 2 A): the rocks and the pool's water (BaronFightArena); with nobody in either for 10 s he
 * resets, so the shore round the pool is no place to fight him from.
 *
 * Boss data: the interrupt list (Frostbolt; the Surge bar do-not-kick) and the dispel list (both slows). The bots cross
 * the rocks by BM-B1's hop links whenever a solve puts their spot on another rock: every Swell Zone, flood, Surge Zone
 * and the Stack carry the rocks' bounds (InsideFirst), so an escape from a whole-rock shape lands on a neighbor. Every
 * timer runs on the AI's own clock (_fightMs); one beat at a time (rule 11). Every firing logs one INFO line
 * "blackfathom-deeps-build baron <mechanic> hp=<pct> t=<s> ..."; `.dbtest bfd baron info|state|swell|surge|fling|
 * frostbolt` fires one on demand. Mirrored stock code (AGENTS.md credit rule): none; the fling follows Grand Magus
 * Telestra's Gravity Well (MoveJump on a player) through S0's Fling.
 */

#include "ArenaGuard.h"
#include "BaronAquanisLogic.h"
#include "BlackfathomDeepsRework.h"
#include "BlackfathomDeepsShared.h"
#include "BlackfathomDeepsTestCommand.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitBarLatch.h"
#include "Map.h"
#include "MechanicDescriptor.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Random.h"
#include "ScriptedCreature.h"
#include "SpellInfo.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "ThreatManager.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

using namespace Acore::ChatCommands;
using namespace BlackfathomDeepsRework;
using namespace BaronAquanis;
using BaronAquanis::kKey;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;
using DungeonKit::IsHeroicMap;

namespace
{
    Milliseconds Ms(uint64 ms)
    {
        return Milliseconds(ms);
    }

    // The Surge bar: never kickable (InterruptFlags 0); a refusal or a lost cast retries in 1 s.
    DungeonKit::BarSpec const kSurgeBar{ .spell = SPELL_SURGE_BAR, .tag = BAR_SURGE, .name = "surge",
        .kickable = false, .retryMs = Tune::kRetryMs };
    // Frostbolt: the kickable bar (the reward on normal, expected on heroic).
    DungeonKit::BarSpec const kFrostboltBar{ .spell = SPELL_FROSTBOLT, .tag = BAR_FROSTBOLT, .name = "frostbolt",
        .kickable = true, .retryMs = Tune::kRetryMs };

    // A rock's whole shape: BM-B1's island box, drawn and judged as a line facing north (+x) from its south edge,
    // at the rock tops with a 3 yd height band (a swimmer under the surface is never inside).
    BossMechanics::ZoneSpec RockShape(std::uint8_t rock)
    {
        RockBox const& box = kRocks[rock].box;
        return BossMechanics::Shapes::LineFacing(Position(box.minX, box.MidY(), kBaronRockTopZ, 0.f), 0.f,
            box.Length(), box.Width());
    }

    // The bots' hard bounds while a mechanic of his is live: the three rocks (BM-B1's islands, their z band), inside
    // first, so an escape from a whole-rock shape is a spot on another rock (the hop links carry them there).
    BossMechanics::SpotBounds RockBounds()
    {
        BossMechanics::SpotBounds bounds;
        for (RockDef const& def : kRocks)
            bounds.Rect(def.box.minX, def.box.minY, def.box.maxX, def.box.maxY, Tune::kRockZMin, Tune::kRockZMax);
        bounds.InsideFirst();
        return bounds;
    }

    // S0's leash with the fight's own arena (R-1-A M-2): the rocks and the pool's water count as inside, the shore
    // does not, so nobody left on a rock or in the pool for 10 s resets him (the spec's reset rule). He hovers off
    // every rock and above the water, so his own leash keeps S0's whole box. No victim switch (RF-1 RF-m1): a hop, a
    // Spat Back flight or a wash arc crosses air outside every region, and he is rooted and never chases, so a tank in
    // the air keeps his aggro; the nobody-inside reset is unaffected.
    DungeonKit::ArenaGuardOptions BaronLeash()
    {
        DungeonKit::ArenaGuardOptions options = LeashOptions(kKey);
        options.bossLeashArena = ArenaFor(SLOT_BARON);
        options.switchWhenVictimOff = false;
        return options;
    }

    BlackfathomDeepsShared::WaterBox PoolBox()
    {
        // BaronArena()'s plane (the pool floor comp 43 with a yard of margin), under the surface down to the floor.
        return BlackfathomDeepsShared::WaterBox::Polygon({ { -364.f, -40.f }, { -270.f, -40.f }, { -270.f, 77.f },
            { -364.f, 77.f } }, kFirstPoolSurfaceZ, Tune::kPoolFloorZ, Tune::kSpatUnderYd);
    }

    std::uint8_t RockOf(Unit const* unit)
    {
        if (!unit)
            return ROCK_NONE;
        return RockAt(unit->GetPositionX(), unit->GetPositionY(), unit->GetPositionZ());
    }

    char const* RockName(std::uint8_t rock)
    {
        return ValidRock(rock) ? kRocks[rock].name : "none";
    }
}

struct boss_baron_aquanis_rework : public BossAI
{
private:
    enum class Beat : uint8
    {
        Idle,
        SwellWarn,      // a Swell's 3 s warning
        SurgeBar,       // the Surge's 6 s bar
    };

    enum class BoltKind : uint8
    {
        None,
        Cycle,          // normal: the cycle's bolt; heroic: the 12 s cadence
        Filler,         // nobody in his reach
        Test,
    };

    struct FloodState
    {
        bool on = false;
        uint64 untilMs = 0;             // 0: until lifted (heroic)
        MechanicHandle handle;
    };

    struct HitRec
    {
        ObjectGuid guid;
        float basePct = 0.f;            // > 0: a Swell or Surge hit (the heroic surcharge); 0: the flood
        bool wash = false;
    };

public:
    explicit boss_baron_aquanis_rework(Creature* creature)
        : BossAI(creature, SLOT_BARON), _arena(BaronFightArena(), BaronLeash()), _bars(kLogDungeon, kKey),
          _water(PoolBox(), Tune::kSpatGraceMs, true)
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
        HoldBody("reset");
    }

    void JustEngagedWith(Unit* who) override
    {
        BossAI::JustEngagedWith(who);
        if (!me->IsEngaged())
            return;     // BossAI evaded

        Cleanup();      // a `.dbtest` firing out of combat may have left something behind
        _fightMs = 0;
        _heroic = IsHeroicMap(me);
        BossMechanics::EncounterOptions options;
        options.bossStateId = SLOT_BARON;
        Mechanic::BeginEncounter(me, options);
        _arena.Engage(me);
        HoldBody("pull");
        SummonStalkers();
        Describe();
        _nextSlotMs = Tune::kFirstSlotMs;
        _boltDueMs = _heroic ? Tune::kHeroicFrostboltFirstMs : 0;
        Talk(TEXT_AGGRO);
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
        Talk(TEXT_DEATH);
        LogFiring(me, kKey, "death", uint32(_fightMs), Acore::StringFormat("swells={} surges={} bolts={} kicks={} "
            "flings={} washes={} killer={}", _swells, _surges, _bolts, _bars.Kicks(), _flings, _washes,
            killer ? killer->GetName() : "none"));
        _bars.Reset();      // dead: nothing to interrupt
        Cleanup();
        BossAI::JustDied(killer);
    }

    // The stalkers are scenery: never zoned into the fight (BossAI::JustSummoned would); the SummonSet keeps them.
    void JustSummoned(Creature* /*summon*/) override
    {
    }

    void SummonedCreatureDespawn(Creature* summon) override
    {
        if (summon)
            _stalkers.Remove(summon->GetGUID());
    }

    void OnSpellCast(SpellInfo const* spell) override
    {
        BossAI::OnSpellCast(spell);
        if (std::optional<DungeonKit::BarResult> const r = _bars.OnSpellCast(me, spell))
            OnBarEnded(*r);
    }

    void OnSpellFailed(SpellInfo const* spell) override
    {
        BossAI::OnSpellFailed(spell);
        if (std::optional<DungeonKit::BarResult> const r = _bars.OnSpellFailed(me, spell))
            OnBarEnded(*r);
    }

    void UpdateAI(uint32 diff) override
    {
        BlackfathomDeepsRework::NoAssist(me);      // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (!UpdateVictim())
            return;
        _fightMs += diff;
        if (!_arena.Update(me, diff))
            return;     // off the arena, or nobody on it for 10 s: evading
        if (std::optional<DungeonKit::BarResult> const r = _bars.Check(me))    // W14, rule 86: every tick
            OnBarEnded(*r);

        StepBody(diff);
        DrainHits();
        StepFloods();
        StepSpat(diff);
        StepSwell();
        StepSlots();
        StepFrostbolt();
        StepMelee();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The body (ruling 8): scale 5, combat reach 15, rooted, hovering
    // ----------------------------------------------------------------------------------------------------------------

    // Gravity off, the root, the scale and the reach, re-asserted when something undid them (an evade clears unit
    // states; Creature::SetObjectScale rewrites the reach to the model's x scale). `why` logs every time.
    void HoldBody(char const* why)
    {
        if (!me->IsAlive())
            return;
        std::string fixed;
        if (std::abs(me->GetObjectScale() - Tune::kScale) > 0.01f)
        {
            me->SetObjectScale(Tune::kScale);
            fixed += " scale";
        }
        if (std::abs(me->GetCombatReach() - Tune::kCombatReach) > 0.01f)
        {
            me->SetFloatValue(UNIT_FIELD_COMBATREACH, Tune::kCombatReach);
            fixed += " reach";
        }
        if (!me->HasUnitMovementFlag(MOVEMENTFLAG_DISABLE_GRAVITY))
        {
            me->SetDisableGravity(true);
            fixed += " gravity";
        }
        if (!me->HasUnitState(UNIT_STATE_ROOT))
        {
            me->SetControlled(true, UNIT_STATE_ROOT);
            fixed += " root";
        }
        if (me->IsCombatMovementAllowed())
        {
            me->SetCombatMovement(false);
            fixed += " chase";
        }
        if (why || !fixed.empty())
            DungeonKit::LogMechanic(kLogDungeon, kKey, "body", Acore::StringFormat("why={} fixed={} scale={:.2f} "
                "reach={:.2f} z={:.2f}", why ? why : "tick", fixed.empty() ? " none" : fixed, me->GetObjectScale(),
                me->GetCombatReach(), me->GetPositionZ()));
    }

    void StepBody(uint32 diff)
    {
        if (_bodyCheckMs > diff)
        {
            _bodyCheckMs -= diff;
            return;
        }
        _bodyCheckMs = Tune::kBodyCheckMs;
        HoldBody(nullptr);
    }

    void SummonStalkers()
    {
        for (std::uint8_t r = 0; r < ROCK_COUNT; ++r)
        {
            Point3 const& c = kRocks[r].center;
            TempSummon* stalker = me->SummonCreature(NPC_ROCK_STALKER, Position(c.x, c.y, c.z, 0.f),
                TEMPSUMMON_MANUAL_DESPAWN);
            if (!stalker)
            {
                Log("stalker-failed", Acore::StringFormat("rock={}", RockName(r)));
                continue;
            }
            stalker->SetReactState(REACT_PASSIVE);
            _stalkers.Add(stalker);
            _rockStalker[r] = stalker->GetGUID();
        }
    }

    // A look aura on a rock's stalker on or off.
    void RockLook(std::uint8_t rock, uint32 spell, bool on)
    {
        if (!ValidRock(rock))
            return;
        Creature* stalker = me->GetMap() ? me->GetMap()->GetCreature(_rockStalker[rock]) : nullptr;
        if (!stalker)
            return;
        if (on && !stalker->HasAura(spell))
            stalker->CastSpell(stalker, spell, true);
        else if (!on)
            stalker->RemoveAurasDueToSpell(spell);
    }

    // A flooded rock: its stalker shows the water disc over the rock and the flood wave; dry again, the invisible
    // stalker it was.
    void FloodLook(std::uint8_t rock, bool on)
    {
        RockLook(rock, SPELL_FLOOD_LOOK, on);
        Creature* stalker = ValidRock(rock) && me->GetMap() ? me->GetMap()->GetCreature(_rockStalker[rock]) : nullptr;
        if (!stalker)
            return;
        if (on)
        {
            stalker->SetDisplayId(kFloodDiscDisplay);
            stalker->SetObjectScale(kFloodDiscRadiusYd[rock] / kFloodDiscUnitRadiusYd);
            return;
        }
        stalker->SetDisplayId(stalker->GetNativeDisplayId());
        stalker->SetObjectScale(1.f);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The slots: Swell and Surge
    // ----------------------------------------------------------------------------------------------------------------

    void StepSlots()
    {
        if (_surgeOwed && _beat == Beat::Idle && _fightMs >= _surgeRetryAt)
        {
            StartSurge();
            return;
        }
        if (_fightMs < _nextSlotMs || _beat != Beat::Idle || _surgeOwed)
            return;
        uint32 const slot = _slot++;
        uint32 const gap = GapMs(_heroic, slot);
        _nextSlotMs += gap;
        if (GapAtFloor(_heroic, slot) && !_floorLogged)
        {
            _floorLogged = true;
            Log("gap-floor", Acore::StringFormat("slot={} design={}ms held at {}ms (the technical floor)", slot,
                DesignGapMs(_heroic, slot), gap));
        }
        if (KindOfSlot(slot) == SlotKind::Surge)
        {
            _surgeOwed = true;
            _surgeRetryAt = 0;
            StartSurge();
            return;
        }
        StartSwell(slot, gap);
    }

    // Who stands on which rock now (live players), and the tank's rock.
    std::array<std::uint32_t, ROCK_COUNT> CountRocks() const
    {
        std::array<std::uint32_t, ROCK_COUNT> counts{};
        for (Player* p : LivePlayers())
            if (std::uint8_t const r = RockOf(p); ValidRock(r))
                ++counts[r];
        return counts;
    }

    std::uint8_t GroupRock() const
    {
        return MostPopulated(CountRocks(), RockOf(me->GetVictim()));
    }

    void StartSwell(uint32 slot, uint32 gap)
    {
        std::uint8_t group = GroupRock();
        if (!ValidRock(group))
            group = NearestRockTo(me->GetVictim());
        std::uint8_t const dry = _heroic ? HeroicDryRock(group, _lastDry, frand(0.f, 1.f)) : std::uint8_t(ROCK_NONE);
        _swellRocks = SwellRocks(_heroic, group, dry);
        _swellDry = dry;
        if (_heroic)
            Lift(dry, "dry");      // the next dry rock clears as the Swell is marked
        float const pct = Tune::kSwellPct(_heroic);
        for (std::uint8_t r = 0; r < ROCK_COUNT; ++r)
        {
            if (!_swellRocks[r])
                continue;
            MechanicRef zone = Mechanic::Zone(me, RockShape(r), Ms(Tune::kSwellWarnMs));
            zone.Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_FROST).Spell(SPELL_SWELL_HIT).Weakened()
                .ZTolerance(Tune::kRockZToleranceYd).Within(RockBounds()).Tag(kRocks[r].swellTag)
                .OnResolve(OnBaron([pct](boss_baron_aquanis_rework& ai, BossMechanics::ResolveResult const& result)
                {
                    ai.QueueHits(result.hits, pct, true);
                }));
            _swellHits[r] = zone.Handle();
        }
        _beat = Beat::SwellWarn;
        _beatEndMs = _fightMs + Tune::kSwellWarnMs;
        ++_swells;
        Talk(TEXT_SWELL);
        Log("swell", Acore::StringFormat("n={} slot={} group={} dry={} hit={}{}{} pct={:.0f} next-gap={}ms", _swells,
            slot, RockName(group), RockName(dry), _swellRocks[0] ? "R" : "-", _swellRocks[1] ? "S" : "-",
            _swellRocks[2] ? "B" : "-", pct, gap));
    }

    // The Swell lands: its rocks flood (normal 10 s, heroic until the next Swell lands).
    void StepSwell()
    {
        if (_beat != Beat::SwellWarn || _fightMs < _beatEndMs)
            return;
        _beat = Beat::Idle;
        _swellHits.fill(MechanicHandle());     // resolved by the registry at the same time
        for (std::uint8_t r = 0; r < ROCK_COUNT; ++r)
            if (_swellRocks[r])
                Flood(r);
        if (_heroic)
            _lastDry = _swellDry;
        OweCycleBolt();
        Log("swell-landed", Acore::StringFormat("flooded={}{}{}", _flood[0].on ? "R" : "-", _flood[1].on ? "S" : "-",
            _flood[2].on ? "B" : "-"));
    }

    void Flood(std::uint8_t rock)
    {
        if (!ValidRock(rock))
            return;
        FloodState& f = _flood[rock];
        uint32 const lasts = Tune::kFloodMs(_heroic);
        if (f.on && f.handle && !lasts)
            return;     // heroic: already flooded, it holds
        if (f.handle)
            Mechanic::Cancel(me, f.handle);
        MechanicRef zone = Mechanic::Zone(me, RockShape(rock), Ms(Tune::kFloodTickMs));
        zone.Persistent(Ms(lasts ? lasts : Tune::kFloodFightLongMs), Ms(Tune::kFloodTickMs))
            .ZTolerance(Tune::kRockZToleranceYd).Within(RockBounds()).Color(BossMechanics::Color::Yellow)
            .Tag(TAG_FLOOD).OnResolve(OnBaron([](boss_baron_aquanis_rework& ai,
                BossMechanics::ResolveResult const& result)
            {
                ai.QueueHits(result.hits, 0.f, true);
            }));
        f.handle = zone.Handle();
        f.on = true;
        f.untilMs = lasts ? _fightMs + lasts : 0;
        FloodLook(rock, true);
    }

    void Lift(std::uint8_t rock, char const* why)
    {
        if (!ValidRock(rock) || !_flood[rock].on)
            return;
        FloodState& f = _flood[rock];
        if (f.handle)
            Mechanic::Cancel(me, f.handle);
        f = FloodState();
        FloodLook(rock, false);
        Log("flood-lifted", Acore::StringFormat("rock={} why={}", RockName(rock), why));
    }

    void StepFloods()
    {
        for (std::uint8_t r = 0; r < ROCK_COUNT; ++r)
            if (_flood[r].on && _flood[r].untilMs && _fightMs >= _flood[r].untilMs)
                Lift(r, "time");
    }

    // The bar, the Stack on the calm rock and the Zones on the others, all registered as the bar starts: the 6 s
    // warning is the bar.
    void StartSurge()
    {
        if (_bars.Busy(me))
        {
            _surgeRetryAt = _fightMs + Tune::kRetryMs / 4;      // a Frostbolt bar: the Surge waits for it (rule 11)
            return;
        }
        DungeonKit::BarStart const started = _bars.Start(me, me, kSurgeBar);
        if (started != DungeonKit::BarStart::Started)
        {
            _surgeRetryAt = _fightMs + _bars.RetryMs(kSurgeBar);
            Log("surge-wait", Acore::StringFormat("start={}", int(started)));
            return;
        }
        std::uint8_t const group = GroupRock();
        _calm = CalmRock(_heroic, group, frand(0.f, 1.f));
        // R-1-A M-1: every held flood lifts for the bar (the calm rock's and any rock on the way to it).
        std::array<bool, ROCK_COUNT> const held = FloodsDuringSurge(FloodedRocks(), _calm);
        for (std::uint8_t r = 0; r < ROCK_COUNT; ++r)
            if (!held[r])
                Lift(r, r == _calm ? "calm" : "surge");
        MechanicRef stack = Mechanic::Stack(me, RockShape(_calm), Ms(Tune::kSurgeBarMs));
        stack.ZTolerance(Tune::kRockZToleranceYd).Within(RockBounds()).Color(BossMechanics::Color::Blue)
            .Tag(TAG_SURGE);
        _surgeStack = stack.Handle();
        float const pct = Tune::kSurgePct(_heroic);
        for (std::uint8_t r = 0; r < ROCK_COUNT; ++r)
        {
            if (r == _calm)
                continue;
            MechanicRef zone = Mechanic::Zone(me, RockShape(r), Ms(Tune::kSurgeBarMs));
            zone.Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_FROST).Spell(SPELL_SURGE_HIT)
                .ZTolerance(Tune::kRockZToleranceYd).Within(RockBounds()).Tag(TAG_SURGE_HIT)
                .OnResolve(OnBaron([pct](boss_baron_aquanis_rework& ai, BossMechanics::ResolveResult const& result)
                {
                    ai.QueueHits(result.hits, pct, true);
                }));
            _surgeHits[r] = zone.Handle();
        }
        RockLook(_calm, SPELL_CALM_LOOK, true);
        _beat = Beat::SurgeBar;
        ++_surges;
        Talk(TEXT_SURGE_YELL);
        Talk(TEXT_SURGE_EMOTE);
        Log("surge", Acore::StringFormat("n={} group={} calm={} pct={:.0f} bar={}ms", _surges, RockName(group),
            RockName(_calm), pct, Tune::kSurgeBarMs));
    }

    void EndSurge(bool landed, uint32 retryMs)
    {
        RockLook(_calm, SPELL_CALM_LOOK, false);
        _beat = Beat::Idle;
        if (landed)
        {
            _surgeOwed = false;
            _surgeStack = MechanicHandle();
            _surgeHits.fill(MechanicHandle());
            if (_heroic)
                _lastDry = _calm;       // the group stands there now: the next Swell moves it
            OweCycleBolt();
            Log("surge-landed", Acore::StringFormat("calm={}", RockName(_calm)));
            return;
        }
        // A bar that did not land: nothing resolves; the Surge is tried again.
        CancelSurgeMechanics();
        _surgeRetryAt = _fightMs + (retryMs ? retryMs : Tune::kRetryMs);
        Log("surge-failed", Acore::StringFormat("retry={}ms", retryMs));
    }

    void CancelSurgeMechanics()
    {
        if (_surgeStack)
            Mechanic::Cancel(me, _surgeStack);
        _surgeStack = MechanicHandle();
        for (MechanicHandle& h : _surgeHits)
        {
            if (h)
                Mechanic::Cancel(me, h);
            h = MechanicHandle();
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The hits and the wash (inside the registry's callbacks: queue only, rule 11)
    // ----------------------------------------------------------------------------------------------------------------

    void QueueHits(std::vector<ObjectGuid> const& hits, float basePct, bool wash)
    {
        for (ObjectGuid const& guid : hits)
            _hits.push_back({ guid, basePct, wash });
    }

    void DrainHits()
    {
        if (_hits.empty())
            return;
        std::vector<HitRec> hits;
        hits.swap(_hits);
        for (HitRec const& h : hits)
        {
            Player* player = ObjectAccessor::GetPlayer(*me, h.guid);
            if (!player || !player->IsAlive())
                continue;
            if (h.basePct > 0.f)
                Surcharge(player, h.basePct);
            if (h.wash)
                Wash(player, h.basePct > 0.f ? "hit" : "flood");
        }
    }

    // Heroic: the Waterlogged stacks' share on top of the registry's base hit.
    void Surcharge(Player* player, float basePct)
    {
        uint32 const stacks = DungeonKit::Stacks(player, SPELL_WATERLOGGED);
        if (!stacks)
            return;
        float const pct = WaterloggedSurchargePct(basePct, stacks);
        uint32 const damage = DungeonKit::RefFlatOn(me, player, pct);
        me->CastCustomSpell(SPELL_WATERLOGGED_HIT, SPELLVALUE_BASE_POINT0, static_cast<int32>(damage), player, true);
        Log("waterlogged-hit", Acore::StringFormat("player={} stacks={} base={:.0f} extra={:.0f} damage={}",
            player->GetName(), stacks, basePct, pct, damage));
    }

    // Into the water off the rock the player stands on (no damage; Spat Back brings him back).
    void Wash(Player* player, char const* why)
    {
        std::uint8_t const rock = RockOf(player);
        if (!ValidRock(rock))
            return;     // already off it
        uint64& at = _washedAt[player->GetGUID().GetRawValue()];
        if (at && _fightMs < at + Tune::kWashRepeatMs)
            return;
        Point3 const spot = WashPoint(rock, player->GetPositionX(), player->GetPositionY());
        // The pet lands 2 yd back toward the rock, not 2 yd further out toward the shore lip (RF-1 RF-n1).
        if (!BlackfathomDeepsShared::Fling(player, spot, Tune::kWashSpeedXY, Tune::kWashSpeedZ,
                BlackfathomDeepsShared::PetSide::Back))
            return;
        at = _fightMs;
        ++_washes;
        Log("wash", Acore::StringFormat("player={} rock={} why={} to=({:.1f}, {:.1f})", player->GetName(),
            RockName(rock), why, spot.x, spot.y));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Spat Back
    // ----------------------------------------------------------------------------------------------------------------

    void StepSpat(uint32 diff)
    {
        std::vector<BlackfathomDeepsShared::InWaterBody> const bodies = _water.Update(me, diff);
        if (bodies.empty())
            return;
        std::vector<Point3> const spots = DrySpotsOf(FlingRocks(FloodedRocks(), PendingRocks()));
        std::vector<Point3> taken;
        for (BlackfathomDeepsShared::InWaterBody const& body : bodies)
        {
            if (body.dwellMs < Tune::kSpatDwellMs)
                continue;
            Unit* unit = ObjectAccessor::GetUnit(*me, body.guid);
            if (unit)
                SpatBack(unit, spots, taken, "dwell");
        }
    }

    // Flings `unit` to the nearest free dry spot (a pet: the one nearest its owner when he stands on a rock).
    bool SpatBack(Unit* unit, std::vector<Point3> const& spots, std::vector<Point3>& taken, char const* why)
    {
        if (!unit || !unit->IsAlive())
            return false;
        uint64& at = _flungAt[unit->GetGUID().GetRawValue()];
        if (at && _fightMs < at + Tune::kFlingRepeatMs)
            return false;
        Player* player = unit->ToPlayer();
        std::optional<Point3> landed;
        if (player)
            landed = BlackfathomDeepsShared::FlingToDrySpot(unit, spots, 0.f, 1000.f, taken, Tune::kFlingSpacingYd,
                Tune::kFlingSpeedXY, Tune::kFlingSpeedZ);
        else
        {
            Unit const* owner = unit->GetCharmerOrOwnerPlayerOrPlayerItself();
            Unit const* from = owner && ValidRock(RockOf(owner)) ? owner : unit;
            landed = BlackfathomDeepsShared::PickDrySpot(spots, Point3{ from->GetPositionX(), from->GetPositionY(),
                from->GetPositionZ(), 0.f }, 0.f, 1000.f, taken, Tune::kFlingSpacingYd);
            if (landed && BlackfathomDeepsShared::Fling(unit, *landed, Tune::kFlingSpeedXY, Tune::kFlingSpeedZ))
                taken.push_back(*landed);
            else
                landed.reset();
        }
        if (!landed)
        {
            Log("spat-failed", Acore::StringFormat("unit={} why={} spots={}", unit->GetName(), why, spots.size()));
            return false;
        }
        at = _fightMs;
        _water.Reset(unit->GetGUID());
        unit->CastSpell(unit, SPELL_SPAT_BACK, true);
        ++_flings;
        uint32 stacks = 0;
        if (_heroic && player)
            stacks = AddWaterlogged(player);
        Log("spat", Acore::StringFormat("n={} unit={} why={} rock={} to=({:.1f}, {:.1f}) waterlogged={}", _flings,
            unit->GetName(), why, RockName(RockAt(landed->x, landed->y, landed->z)), landed->x, landed->y, stacks));
        return true;
    }

    uint32 AddWaterlogged(Player* player)
    {
        uint32 const have = DungeonKit::Stacks(player, SPELL_WATERLOGGED);
        uint32 const want = WaterloggedAfter(have);
        if (want == have)
        {
            if (!_ceilingLogged)
                Log("waterlogged-ceiling", Acore::StringFormat("player={} held at {} stacks (the aura counter)",
                    player->GetName(), have));
            _ceilingLogged = true;
            return have;
        }
        return DungeonKit::AddStacks(player, SPELL_WATERLOGGED, int32(want) - int32(have), me,
            Tune::kWaterloggedCeiling);
    }

    std::array<bool, ROCK_COUNT> FloodedRocks() const
    {
        std::array<bool, ROCK_COUNT> flooded{};
        for (std::uint8_t r = 0; r < ROCK_COUNT; ++r)
            flooded[r] = _flood[r].on;
        return flooded;
    }

    // The rocks about to be hit: a marked Swell's, or every rock but the calm one under the Surge bar.
    std::array<bool, ROCK_COUNT> PendingRocks() const
    {
        std::array<bool, ROCK_COUNT> pending{};
        if (_beat == Beat::SwellWarn)
            return _swellRocks;
        if (_beat == Beat::SurgeBar)
            for (std::uint8_t r = 0; r < ROCK_COUNT; ++r)
                pending[r] = r != _calm;
        return pending;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Frostbolt
    // ----------------------------------------------------------------------------------------------------------------

    void OweCycleBolt()
    {
        if (!_heroic)
            _boltOwedAt = _fightMs + Tune::kAfterLandingMs;
    }

    // Rule 11 (no starving): a bolt never starts during the Surge bar, or when a Surge would have to wait for it.
    bool CanStartBolt() const
    {
        if (_bars.Busy(me) || _beat == Beat::SurgeBar || me->HasUnitState(UNIT_STATE_CASTING))
            return false;
        bool const surgeNext = _surgeOwed || KindOfSlot(_slot) == SlotKind::Surge;
        return !(surgeNext && _nextSlotMs <= _fightMs + Tune::kFrostboltCastMs + Tune::kRetryMs / 2);
    }

    void StepFrostbolt()
    {
        if (_fightMs < _boltRetryAt || !CanStartBolt())
            return;
        if (_heroic && _boltDueMs && _fightMs >= _boltDueMs)
        {
            if (StartBolt(RandomPlayer(me, Tune::kFrostboltRangeYd), BoltKind::Cycle))
                _boltDueMs += Tune::kHeroicFrostboltEveryMs;
            return;
        }
        if (!_heroic && _boltOwedAt && _fightMs >= _boltOwedAt)
        {
            if (StartBolt(RandomPlayer(me, Tune::kFrostboltRangeYd), BoltKind::Cycle))
                _boltOwedAt = 0;
            return;
        }
        // The filler: nobody in his reach, so he casts at his victim.
        Unit* victim = me->GetVictim();
        if (victim && _fightMs >= _fillerAt && !me->IsWithinMeleeRange(victim) && !TopThreatInReach())
            StartBolt(victim, BoltKind::Filler);
    }

    // A bolt that did not start (nobody in range, the Frost school locked by a kick, a refusal) waits a second.
    bool StartBolt(Unit* target, BoltKind kind)
    {
        if (!target)
        {
            _boltRetryAt = _fightMs + Tune::kRetryMs;
            return false;
        }
        DungeonKit::BarStart const started = _bars.Start(me, target, kFrostboltBar);
        if (started != DungeonKit::BarStart::Started)
        {
            _boltRetryAt = _fightMs + _bars.RetryMs(kFrostboltBar);
            Log("frostbolt-wait", Acore::StringFormat("start={} kind={}", int(started),
                kind == BoltKind::Filler ? "filler" : "cycle"));
            return false;
        }
        _boltKind = kind;
        ++_bolts;
        Log("frostbolt", Acore::StringFormat("n={} target={} kind={} bar={}ms", _bolts, target->GetName(),
            kind == BoltKind::Filler ? "filler" : "cycle", Tune::kFrostboltCastMs));
        return true;
    }

    // The bar landed: the hit and the slow on its target.
    void LandBolt(ObjectGuid guid)
    {
        Unit* target = ObjectAccessor::GetUnit(*me, guid);
        if (!target || !target->IsAlive())
            return;
        float const pct = Tune::kFrostboltPct(_heroic);
        uint32 const damage = DungeonKit::RefFlatOn(me, target, pct);
        me->CastCustomSpell(SPELL_FROSTBOLT_HIT, SPELLVALUE_BASE_POINT0, static_cast<int32>(damage), target, true);
        me->CastSpell(target, _heroic ? SPELL_FROSTBOLT_SLOW_HEROIC : SPELL_FROSTBOLT_SLOW, true);
        Log("frostbolt-landed", Acore::StringFormat("target={} pct={:.0f} damage={} slow={}", target->GetName(), pct,
            damage, _heroic ? "until-dispelled" : "4s"));
    }

    // A bar ended (W14: landed, kicked, interrupted or lost).
    void OnBarEnded(DungeonKit::BarResult const& r)
    {
        if (r.tag == BAR_SURGE)
        {
            if (_beat == Beat::SurgeBar)
                EndSurge(r.Landed(), r.retryMs);
            return;
        }
        if (r.tag != BAR_FROSTBOLT)
            return;
        BoltKind const kind = _boltKind;
        _boltKind = BoltKind::None;
        if (kind == BoltKind::Filler)
            _fillerAt = _fightMs + Tune::kFillerGapMs;
        if (r.Landed())
        {
            LandBolt(ObjectGuid(r.target));
            return;
        }
        if (r.CountsAsKick())
        {
            Log("frostbolt-kicked", Acore::StringFormat("kicks={} kind={}", _bars.Kicks(),
                kind == BoltKind::Filler ? "filler" : "cycle"));
            return;
        }
        // Lost (the target died, a refusal): a normal cycle bolt is tried again; heroic keeps its cadence.
        if (kind == BoltKind::Cycle && !_heroic)
            _boltOwedAt = _fightMs + (r.retryMs ? r.retryMs : Tune::kRetryMs);
        Log("frostbolt-lost", Acore::StringFormat("end={} retry={}ms", int(r.end), r.retryMs));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Melee: his victim when in reach, else the top threat in reach (the spec's "swing on the top threat in reach")
    // ----------------------------------------------------------------------------------------------------------------

    Unit* TopThreatInReach() const
    {
        for (ThreatReference const* ref : me->GetThreatMgr().GetSortedThreatList())
        {
            Unit* unit = ref->IsAvailable() ? ref->GetVictim() : nullptr;
            if (unit && unit->IsAlive() && me->IsWithinMeleeRange(unit))
                return unit;
        }
        return nullptr;
    }

    void StepMelee()
    {
        if (_bars.Busy(me) || me->HasUnitState(UNIT_STATE_CASTING))
            return;
        Unit* victim = me->GetVictim();
        if (victim && me->IsWithinMeleeRange(victim))
        {
            DoMeleeAttackIfReady();
            return;
        }
        if (!me->isAttackReady())
            return;
        if (Unit* target = TopThreatInReach())
        {
            me->SetFacingToObject(target);
            me->AttackerStateUpdate(target);
            me->resetAttackTimer();
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Boss data
    // ----------------------------------------------------------------------------------------------------------------

    void Describe()
    {
        BossMechanics::Descriptor d;
        // Frostbolt is the kick (a reward on normal, expected on heroic); the Surge bar must land (do-not-kick).
        d.interrupts.emplace_back(NPC_BARON, SPELL_FROSTBOLT, Tune::kKickPriority(_heroic),
            Ms(_heroic ? Tune::kHeroicFrostboltEveryMs : Tune::kGapMs));
        d.interrupts.emplace_back(NPC_BARON, SPELL_SURGE_BAR, uint8(0));
        // The slow is the dispel: a slowed player cannot clear a gap (BM-B1 refuses a slowed bot's hop). Heroic's
        // lasts until dispelled: urgent.
        d.dispels.emplace_back(SPELL_FROSTBOLT_SLOW, Tune::kDispelPriority.normal);
        d.dispels.emplace_back(SPELL_FROSTBOLT_SLOW_HEROIC, Tune::kDispelPriority.heroic, true);
        Mechanic::Describe(me, std::move(d));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // `.dbtest bfd baron` entry points
    // ----------------------------------------------------------------------------------------------------------------

    enum class TestMechanic : uint8
    {
        Swell,
        Surge,
        Frostbolt,
    };

    std::string TestFire(TestMechanic mechanic)
    {
        if (!me->IsEngaged())
            return "Baron Aquanis must be in combat (the picks read the rocks and his threat list).";
        if (_beat != Beat::Idle || _bars.Busy(me))
            return "He is mid Swell, Surge bar or Frostbolt already.";
        switch (mechanic)
        {
            case TestMechanic::Swell:
                StartSwell(_slot, GapMs(_heroic, _slot));
                break;
            case TestMechanic::Surge:
                _surgeOwed = true;
                _surgeRetryAt = 0;
                StartSurge();
                break;
            case TestMechanic::Frostbolt:
                if (!StartBolt(RandomPlayer(me, Tune::kFrostboltRangeYd), BoltKind::Test))
                    return "The Frostbolt did not start (no player in range, or a locked school).";
                break;
        }
        return {};
    }

    std::string TestFling(Player* player)
    {
        if (!player)
            return "No player.";
        std::vector<Point3> taken;
        std::vector<Point3> const spots = DrySpotsOf(FlingRocks(FloodedRocks(), PendingRocks()));
        _flungAt.erase(player->GetGUID().GetRawValue());
        if (!SpatBack(player, spots, taken, "gm"))
            return "No dry spot was free.";
        return {};
    }

    bool HeroicNumbers() const { return _heroic; }

    std::string TestState() const
    {
        std::array<std::uint32_t, ROCK_COUNT> const counts = CountRocks();
        return Acore::StringFormat("t={}s heroic={} hp={:.1f} beat={} slot={} next-slot={}s ({}) surge-owed={} "
            "flooded={}{}{} last-dry={} calm={} players R/S/B={}/{}/{} swells={} surges={} bolts={} kicks={} "
            "flings={} washes={} scale={:.2f} reach={:.2f}", _fightMs / 1000, _heroic ? 1 : 0, me->GetHealthPct(),
            uint32(_beat), _slot, _nextSlotMs > _fightMs ? (_nextSlotMs - _fightMs) / 1000 : 0,
            KindOfSlot(_slot) == SlotKind::Surge ? "surge" : "swell", _surgeOwed ? 1 : 0, _flood[0].on ? "R" : "-",
            _flood[1].on ? "S" : "-", _flood[2].on ? "B" : "-", RockName(_lastDry), RockName(_calm), counts[0],
            counts[1], counts[2], _swells, _surges, _bolts, _bars.Kicks(), _flings, _washes, me->GetObjectScale(),
            me->GetCombatReach());
    }

private:
    void Log(char const* what, std::string const& detail) const
    {
        LogFiring(me, kKey, what, uint32(_fightMs), detail);
    }

    std::vector<Player*> LivePlayers() const
    {
        std::vector<Player*> players;
        if (!me->GetMap())
            return players;
        for (auto const& ref : me->GetMap()->GetPlayers())
            if (Player* p = ref.GetSource())
                if (p->IsAlive() && p->IsInWorld() && !p->IsGameMaster())
                    players.push_back(p);
        return players;
    }

    // The rock whose center is nearest `unit` (a Swell with nobody on a rock still floods one).
    std::uint8_t NearestRockTo(Unit const* unit) const
    {
        Unit const* from = unit ? unit : me;
        std::uint8_t best = ROCK_RIDGE;
        float bestD = -1.f;
        for (std::uint8_t r = 0; r < ROCK_COUNT; ++r)
        {
            float const d = from->GetExactDist2d(kRocks[r].center.x, kRocks[r].center.y);
            if (bestD < 0.f || d < bestD)
            {
                best = r;
                bestD = d;
            }
        }
        return best;
    }

    // Runs `fn(ai, result)` on this boss when the registry calls back, if he is still there. Captures the map and the
    // guid only (a lambda the registry keeps must not hold a Unit*).
    template <typename Fn>
    std::function<void(BossMechanics::ResolveResult const&)> OnBaron(Fn fn)
    {
        Map* map = me->GetMap();
        ObjectGuid const guid = me->GetGUID();
        return [map, guid, fn](BossMechanics::ResolveResult const& result)
        {
            if (boss_baron_aquanis_rework* ai = From(map, guid))
                fn(*ai, result);
        };
    }

    static boss_baron_aquanis_rework* From(Map* map, ObjectGuid guid)
    {
        if (!map)
            return nullptr;
        Creature* boss = map->GetCreature(guid);
        if (!boss || !boss->IsAIEnabled)
            return nullptr;
        return dynamic_cast<boss_baron_aquanis_rework*>(boss->AI());
    }

    // RB-1: every flag, aura, mover, latch, handle and clock of a pull, in one place (reset, evade, death, a new pull).
    void Cleanup()
    {
        _bars.Cancel(me);
        for (MechanicHandle& h : _swellHits)
        {
            if (h)
                Mechanic::Cancel(me, h);
            h = MechanicHandle();
        }
        CancelSurgeMechanics();
        for (std::uint8_t r = 0; r < ROCK_COUNT; ++r)
        {
            if (_flood[r].handle)
                Mechanic::Cancel(me, _flood[r].handle);
            _flood[r] = FloodState();
        }
        _stalkers.DespawnAll(me);
        _rockStalker.fill(ObjectGuid::Empty);
        // The fight's auras on the players: Waterlogged and the heroic slow (both last until removed).
        for (Player* p : LivePlayers())
        {
            p->RemoveAurasDueToSpell(SPELL_WATERLOGGED);
            p->RemoveAurasDueToSpell(SPELL_FROSTBOLT_SLOW_HEROIC);
        }
        _water.Clear();
        _hits.clear();
        _flungAt.clear();
        _washedAt.clear();
        _swellRocks.fill(false);
        _beat = Beat::Idle;
        _beatEndMs = 0;
        _slot = 0;
        _nextSlotMs = Tune::kFirstSlotMs;
        _surgeOwed = false;
        _surgeRetryAt = 0;
        _calm = ROCK_NONE;
        _swellDry = ROCK_NONE;
        _lastDry = ROCK_NONE;
        _boltKind = BoltKind::None;
        _boltDueMs = 0;
        _boltOwedAt = 0;
        _fillerAt = 0;
        _boltRetryAt = 0;
        _bodyCheckMs = 0;
        _floorLogged = false;
        _ceilingLogged = false;
        _swells = 0;
        _surges = 0;
        _bolts = 0;
        _flings = 0;
        _washes = 0;
        _arena.Reset();
    }

    DungeonKit::ArenaGuard _arena;
    DungeonKit::BarLatch _bars;
    BlackfathomDeepsShared::WaterBoxWatch _water;
    BlackfathomDeepsShared::SummonSet _stalkers;
    std::array<ObjectGuid, ROCK_COUNT> _rockStalker{};
    std::array<MechanicHandle, ROCK_COUNT> _swellHits{};
    std::array<MechanicHandle, ROCK_COUNT> _surgeHits{};
    std::array<FloodState, ROCK_COUNT> _flood{};
    std::array<bool, ROCK_COUNT> _swellRocks{};
    MechanicHandle _surgeStack;
    std::vector<HitRec> _hits;                              // the registry's hits, drained next tick
    std::unordered_map<uint64, uint64> _flungAt;            // raw guid -> _fightMs of its last fling
    std::unordered_map<uint64, uint64> _washedAt;           // raw guid -> _fightMs of its last wash
    Beat _beat = Beat::Idle;
    BoltKind _boltKind = BoltKind::None;
    uint64 _fightMs = 0;                    // ms since the pull: every timer of the fight
    uint64 _beatEndMs = 0;
    uint64 _nextSlotMs = Tune::kFirstSlotMs;
    uint64 _surgeRetryAt = 0;
    uint64 _boltDueMs = 0;                  // heroic: the next 12 s bolt
    uint64 _boltOwedAt = 0;                 // normal: the cycle's bolt (0: none owed)
    uint64 _fillerAt = 0;
    uint64 _boltRetryAt = 0;
    uint32 _slot = 0;                       // the next slot's index
    uint32 _bodyCheckMs = 0;
    uint32 _swells = 0;
    uint32 _surges = 0;
    uint32 _bolts = 0;
    uint32 _flings = 0;
    uint32 _washes = 0;
    std::uint8_t _calm = ROCK_NONE;
    std::uint8_t _swellDry = ROCK_NONE;
    std::uint8_t _lastDry = ROCK_NONE;
    bool _heroic = false;
    bool _surgeOwed = false;
    bool _floorLogged = false;
    bool _ceilingLogged = false;
};

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest bfd baron <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    boss_baron_aquanis_rework* FindBaronAI(ChatHandler* handler)
    {
        Creature* boss = BlackfathomDeepsTest::FindBoss(handler, NPC_BARON);
        if (!boss)
            return nullptr;
        auto* ai = boss->IsAIEnabled ? dynamic_cast<boss_baron_aquanis_rework*>(boss->AI()) : nullptr;
        if (!ai)
            handler->SendErrorMessage("{}", "Baron Aquanis is not running boss_baron_aquanis_rework (check the "
                "ScriptName, or `.dbtest bfd spawn baron`).");
        return ai;
    }

    bool Fire(ChatHandler* handler, boss_baron_aquanis_rework::TestMechanic mechanic, char const* what)
    {
        boss_baron_aquanis_rework* ai = FindBaronAI(handler);
        if (!ai)
            return false;
        std::string const error = ai->TestFire(mechanic);
        if (!error.empty())
        {
            handler->SendErrorMessage("{}", error);
            return false;
        }
        handler->PSendSysMessage("Baron Aquanis: {} fired ({}).", what, ai->HeroicNumbers() ? "heroic numbers"
            : "normal numbers");
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return BlackfathomDeepsTest::ShowBossInfo(handler, NPC_BARON, SLOT_BARON);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_baron_aquanis_rework* ai = FindBaronAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("Baron Aquanis: {}", ai->TestState());
        return true;
    }

    bool HandleSwell(ChatHandler* handler)
    {
        return Fire(handler, boss_baron_aquanis_rework::TestMechanic::Swell,
            "Swell (3 s on the group's rock, 30%; heroic every rock but one neighbor, 60%; then the flood)");
    }

    bool HandleSurge(ChatHandler* handler)
    {
        return Fire(handler, boss_baron_aquanis_rework::TestMechanic::Surge,
            "Surge (a 6 s bar, the Stack on the calm rock, 50% on every other rock; heroic 150%)");
    }

    bool HandleFrostbolt(ChatHandler* handler)
    {
        return Fire(handler, boss_baron_aquanis_rework::TestMechanic::Frostbolt,
            "Frostbolt (a 3 s kickable bar at a random player, 25% and a 4 s slow; heroic 40%, slowed until "
            "dispelled)");
    }

    bool HandleFling(ChatHandler* handler)
    {
        boss_baron_aquanis_rework* ai = FindBaronAI(handler);
        if (!ai)
            return false;
        Player* gm = handler->GetSession() ? handler->GetSession()->GetPlayer() : nullptr;
        std::string const error = ai->TestFling(gm);
        if (!error.empty())
        {
            handler->SendErrorMessage("{}", error);
            return false;
        }
        handler->PSendSysMessage("Baron Aquanis: Spat Back flung you to the nearest free dry spot ({}).",
            ai->HeroicNumbers() ? "heroic: a Waterlogged stack" : "normal: no stack");
        return true;
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",      HandleInfo,      SEC_GAMEMASTER, Console::No },
            { "state",     HandleState,     SEC_GAMEMASTER, Console::No },
            { "swell",     HandleSwell,     SEC_GAMEMASTER, Console::No },
            { "surge",     HandleSurge,     SEC_GAMEMASTER, Console::No },
            { "fling",     HandleFling,     SEC_GAMEMASTER, Console::No },
            { "frostbolt", HandleFrostbolt, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_baron_aquanis_rework()
{
    RegisterDungeonReworkCreatureAI(boss_baron_aquanis_rework, BlackfathomDeepsRework::kInstanceScriptName);
    BlackfathomDeepsTest::RegisterBoss(kKey, TestCommands());
}
