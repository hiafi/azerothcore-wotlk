/*
 * mod-dungeon-bosses, Uldaman D4: the Obsidian Sentinel (7023), the first boss of section 2, normal and heroic. A
 * stock trash unit promoted to a boss (ruling 3; encounter 1114, OrderIndex 3000, bit 3, kill credit 7023: WP-H's
 * row). Build spec: docs/dungeons/uldaman-rework.md "## Obsidian Sentinel" (OS0-OS6, Build spec 1295), ruling 17;
 * handoff section 3.5 row D4, rules 1-47 and the kick and dispel table, sections 3.6, 3.8 (the cavern), 3.9 row 5,
 * section 7 #5 A, #9 A, #10 A, #15 A, #24 A, #25 A, #26 (c) and (d) A, section 10. Replaces SmartAI 7023 (Reflection
 * 9906, Splintered Obsidian 10072, Summon Obsidian Shard 10061; dropped by rev_obsidian_sentinel_uldaman.sql; every
 * spell is a new row in the slice, rule 16). Bound by apps/dbc-tools source/npcs/uldaman/obsidian_sentinel.py;
 * numbers in ObsidianSentinelLogic.h, health in UldamanRework.h Health; the texts in the rev.
 *
 *   OS1  Directive: at the pull and every 25 s (heroic 20 s), Destruction (red), Preservation (blue), Excavation
 *        (amber), with the glow and an emote. Each directive casts its three abilities once, in a random order, at
 *        +4, +11, +18 s (heroic +3, +9, +15), never the same one twice in a row across a switch (section 7 #26 (d)).
 *        Each cast registers its kind for the directive at its start (L44). Excavation's marks crumble at the switch
 *        to Destruction. A switch due while a bar runs waits for its end (at most 3 s); the cadence keeps.
 *   OS2  Obsidian Slam, a 3 s (heroic 2.5 s) Physical bar: Destruction a 15 yd circle on him; Preservation a donut 6
 *        to 20 yd; Excavation a 6 yd circle (Weakened), then Rubble (6 yd) where he stood.
 *   OS3  Splinter, a 2 s Physical bar; a Splintered stack each. Destruction: the farthest player's spot, a 6 yd circle
 *        for 2.5 s, then an Obsidian Shard 7209 stands up there and takes the tank first (section 7 #24 A).
 *        Preservation: a Reforging Shard 301225 beside him channels Reforge into him (its own script). Excavation: a
 *        random player's spot (tank included), 6 yd for 2.5 s (Weakened), then a 5 yd Pit.
 *   OS4  Glass Lance, a 2.5 s Physical bar at a random player (tank included). Destruction: a 5 yd line from him
 *        through the target to the cavern wall (section 7 #26 (c)). Excavation: a 4 yd line to the target (Weakened),
 *        then a Trench along it. Preservation: Reconstitute instead, a 3 s Arcane cast (the kick): missed, 8% / 12%
 *        of his health and Splintered cleared.
 *   OS5  Splintered: -5% damage done (melee by the aura, his registry hits by the script) and 10% smaller a stack, up
 *        to 3.
 *   OS6  Obsidian Mirrors (heroic): a line Glass Lance is relayed by every living shard (Obsidian or Reforging) to the
 *        player nearest it, the same kind and damage (a Trench under Excavation), registered at the Lance's start.
 *
 * Kicks (section 7 #9 A): Reconstitute is his only Arcane cast and his only kickable one; the three bars are Physical
 * with InterruptFlags 0; every hit and heal is a triggered spell. The Reforging Shard's channel (Nature) is its own
 * unit's kick. Nothing is dispelled (Splintered is his own aura, not purgeable).
 *
 * Every firing logs one INFO line "uldaman-build sentinel <mechanic> ..."; `.dbtest uldaman sentinel <mechanic>` fires
 * one (next, destruction, preservation, excavation, slam, splinter, lance) and `state` prints the clocks.
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "Map.h"
#include "MechanicDescriptor.h"
#include "ObjectAccessor.h"
#include "ObsidianSentinelLogic.h"
#include "Player.h"
#include "ScriptedCreature.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "UldamanKit.h"
#include "UldamanRework.h"
#include "UldamanTestCommand.h"
#include <algorithm>
#include <cmath>
#include <optional>
#include <string>
#include <vector>

using namespace Acore::ChatCommands;
using namespace UldamanRework;
using namespace UldamanSentinel;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;

namespace
{
    char const* const kKey = "sentinel";

    // Registered (with the shards' scripts) now that obsidian_sentinel.py binds 7023, 7209 and 301225 (F-1a m-4;
    // test_uldaman_npcs.py pins the pair).
    bool constexpr kBound = true;

    // The oldest transient handles (long resolved) are dropped past this; the lasting marks are held apart and
    // cancelled by name (the Lost Dwarves' cap, R-1-S1A n3).
    std::size_t constexpr kLiveHandleCap = 48;

    Milliseconds Ms(uint32 ms)
    {
        return Milliseconds(ms);
    }

    void LogOs(char const* mechanic, std::string const& detail = {})
    {
        DungeonKit::LogMechanic(kLogDungeon, kKey, mechanic, detail);
    }

    bool CountsAsPlayer(Player const* player)
    {
        return player && player->IsInWorld() && player->IsAlive() && !player->IsGameMaster();
    }

    uint32 GlowOf(Directive d)
    {
        switch (d)
        {
            case Directive::Destruction:
                return SPELL_DIRECTIVE_DESTRUCTION;
            case Directive::Preservation:
                return SPELL_DIRECTIVE_PRESERVATION;
            default:
                return SPELL_DIRECTIVE_EXCAVATION;
        }
    }

    uint8 EmoteOf(Directive d)
    {
        switch (d)
        {
            case Directive::Destruction:
                return EMOTE_DESTRUCTION;
            case Directive::Preservation:
                return EMOTE_PRESERVATION;
            default:
                return EMOTE_EXCAVATION;
        }
    }

    std::string Until(uint32 at, uint32 now)
    {
        return at > now ? std::to_string(at - now) : std::string("0");
    }

    bool IsShardEntry(uint32 entry)
    {
        return entry == NPC_OBSIDIAN_SHARD || entry == NPC_REFORGING_SHARD;
    }
}

// The Obsidian Sentinel 7023
struct boss_obsidian_sentinel_rework : public BossAI
{
    explicit boss_obsidian_sentinel_rework(Creature* creature)
        : BossAI(creature, BOSS_OBSIDIAN_SENTINEL), _arena(SentinelArena(), LeashOptions(kKey)), _room(SentinelArena()),
        _bounds(SentinelFloorBounds())
    {
    }

    void Reset() override
    {
        Cleanup("reset");
        _Reset();
    }

    void JustEngagedWith(Unit* who) override
    {
        BossAI::JustEngagedWith(who);
        if (!me->IsEngaged())
            return;     // BossAI evaded

        Cleanup("pull");    // a `.dbtest` mechanic out of combat may have left something behind
        _heroic = DungeonKit::IsHeroicMap(me);
        _engaged = true;

        Talk(SAY_AGGRO);
        OnBossPull(me, kKey);
        BossMechanics::EncounterOptions options;
        options.bossStateId = BOSS_OBSIDIAN_SENTINEL;
        Mechanic::BeginEncounter(me, options);
        Describe();
        _arena.Engage(me);
        _switchAt = 0;
        SwitchTo(Directive::Destruction, "pull", true);
        LogOs("engage", Acore::StringFormat("heroic={} who={}", _heroic ? 1 : 0, who ? who->GetName() : "-"));
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        LogOs("evade", Acore::StringFormat("reason={} directives={} casts={} shards={}", uint32(why), _directives,
            _casts, _shards.size()));
        Cleanup("evade");
        BossAI::EnterEvadeMode(why);
    }

    void JustDied(Unit* killer) override
    {
        Talk(SAY_DEATH);
        LogOs("death", Acore::StringFormat("killer={} directives={} casts={} reconstituted={} kicked={} shards={} "
            "mirrors={}", killer ? killer->GetName() : "-", _directives, _casts, _reconstituted, _kicked, _shardsMade,
            _mirrorsMade));
        BossAI::JustDied(killer);
        Cleanup("death");
    }

    // Shards join the fight (the Obsidian Shard takes the tank first: section 7 #24 A; both are encounter units for
    // the descriptor's caster-0 interrupt); the look stalkers stay passive.
    void JustSummoned(Creature* summon) override
    {
        summons.Summon(summon);
        if (!IsShardEntry(summon->GetEntry()))
        {
            summon->SetReactState(REACT_PASSIVE);
            return;
        }
        bool const obsidian = summon->GetEntry() == NPC_OBSIDIAN_SHARD;
        uint32 const health = obsidian ? Health::kObsidianShard(_heroic) : Health::kReforgingShard(_heroic);
        summon->SetMaxHealth(health);
        summon->SetHealth(health);
        _shards.push_back(summon->GetGUID());
        ++_shardsMade;
        Mechanic::TrackUnit(me, summon);
        if (!me->IsEngaged())
            return;
        DoZoneInCombat(summon);
        if (obsidian)
        {
            if (!summon->HasAura(SPELL_STOCK_SHARD_REFLECTION))
                summon->CastSpell(summon, SPELL_STOCK_SHARD_REFLECTION, true);
            if (Unit* tank = me->GetVictim())
            {
                summon->AddThreat(tank, 100.f);
                if (summon->IsAIEnabled)
                    summon->AI()->AttackStart(tank);
            }
        }
    }

    void SummonedCreatureDies(Creature* summon, Unit* killer) override
    {
        if (!summon || !IsShardEntry(summon->GetEntry()))
            return;
        LogOs("shard-died", Acore::StringFormat("entry={} killer={} live={}", summon->GetEntry(),
            killer ? killer->GetName() : "-", _shards.size()));
        // OS6: a shard killed during the Lance's bar relays nothing (its corpse stays 5 s and would still anchor it).
        ObjectGuid const dead = summon->GetGUID();
        DropMirrorsOf([dead](ObjectGuid const& shard) { return shard == dead; }, "died");
    }

    // The Reforging Shard reports how its channel ended (its own script decides its fate: ReforgingShardFate).
    void SetData(uint32 id, uint32 value) override
    {
        if (id != kDataReforgeEnded || !_engaged)
            return;
        ReforgeEnd const end = static_cast<ReforgeEnd>(value);
        if (end == ReforgeEnd::Kicked)
            ++_reforgeKicked;
        LogOs("reforge-ended", Acore::StringFormat("how={} fate={}", NameOf(end),
            ReforgingShardFate(_heroic) == ShardFate::Mirror ? "mirror" : "crumble"));
    }

    void OnSpellCast(SpellInfo const* spell) override
    {
        BossAI::OnSpellCast(spell);
        if (!spell || !_engaged || !_bar.active || spell->Id != _bar.spell)
            return;
        FinishBar();
    }

    // Reconstitute kicked is the reward. The three bars cannot be interrupted; if one fails anyway (a death, a
    // charm), its markers go (rule 15).
    void OnSpellFailed(SpellInfo const* spell) override
    {
        BossAI::OnSpellFailed(spell);
        if (!spell || !_engaged || !_bar.active || spell->Id != _bar.spell || !me->IsAlive())
            return;     // a death interrupts the bar before JustDied: no kick counted on the corpse
        if (spell->Id == SPELL_RECONSTITUTE)
        {
            ++_kicked;
            _lastFired = _bar.ability;
            ++_casts;
            LogOs("reconstitute-kicked", Acore::StringFormat("kicked={} splintered={}", _kicked, SplinteredStacks()));
        }
        else
            LogOs("bar-failed", Acore::StringFormat("ability={} directive={}", NameOf(_bar.ability),
                NameOf(_bar.directive)));
        EndBar(spell->Id != SPELL_RECONSTITUTE);
    }

    void DoAction(int32 action) override
    {
        if (!_engaged)
            return;
        switch (action)
        {
            case ACTION_TEST_NEXT:
                _forcedSwitch = NextDirective(_directive);
                break;
            case ACTION_TEST_DESTRUCTION:
                _forcedSwitch = Directive::Destruction;
                break;
            case ACTION_TEST_PRESERVATION:
                _forcedSwitch = Directive::Preservation;
                break;
            case ACTION_TEST_EXCAVATION:
                _forcedSwitch = Directive::Excavation;
                break;
            case ACTION_TEST_SLAM:
                _forcedAbility = Ability::Slam;
                break;
            case ACTION_TEST_SPLINTER:
                _forcedAbility = Ability::Splinter;
                break;
            case ACTION_TEST_LANCE:
                _forcedAbility = Ability::Lance;
                break;
            default:
                break;
        }
    }

    uint32 GetData(uint32 id) const override
    {
        switch (id)
        {
            case DATA_TEST_ENGAGED:
                return _engaged ? 1 : 0;
            case DATA_TEST_DIRECTIVE:
                return uint32(_directive);
            case DATA_TEST_CASTS:
                return _casts;
            case DATA_TEST_SHARDS:
                return uint32(_shards.size());
            case DATA_TEST_SPLINTERED:
                return SplinteredStacks();
            default:
                return 0;
        }
    }

    // `.dbtest uldaman sentinel state`.
    std::string DescribeState() const
    {
        std::string order;
        for (std::size_t i = 0; i < _order.size(); ++i)
            order += (i ? "," : "") + std::string(NameOf(_order[i])) + (i < _slot ? "*" : "");
        return Acore::StringFormat("engaged={} heroic={} now={} | directive={} switch in {} order={} next slot in {} "
            "bar={} | splintered={} shards={} marks={} pending={} | directives={} casts={} reconstituted={} kicked={} "
            "reforge-kicked={} shards-made={} mirrors={}", _engaged ? 1 : 0, _heroic ? 1 : 0, _now, NameOf(_directive),
            Until(_switchAt, _now), order, _slot < kAbilityCount ? Until(_slotAt, _now) : std::string("-"),
            _bar.active ? NameOf(_bar.ability) : "-", SplinteredStacks(), _shards.size(), _marks.size(),
            _impacts.size(), _directives, _casts, _reconstituted, _kicked, _reforgeKicked, _shardsMade, _mirrorsMade);
    }

    void UpdateAI(uint32 diff) override
    {
        UldamanRework::NoAssist(me);    // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (!UpdateVictim())
            return;
        if (!_arena.Update(me, diff))
            return;     // off his cavern, or nobody in it for 10 s: evading
        if (!_engaged)
            return;

        // The clock, the shards and the Splinter impacts move every tick, cast bar or not (L8).
        _now += diff;
        PruneShards();
        UpdateImpacts();
        CheckBar();
        if (_bar.active || me->HasUnitState(UNIT_STATE_CASTING))
            return;
        if (_forcedSwitch)
        {
            Directive const d = *_forcedSwitch;
            _forcedSwitch.reset();
            SwitchTo(d, "test", true);
            return;
        }
        if (_now >= _switchAt)
        {
            SwitchTo(NextDirective(_directive), "clock", false);
            return;
        }
        if (_forcedAbility)
        {
            Ability const a = *_forcedAbility;
            _forcedAbility.reset();
            if (StartAbility(a, true))
                return;
        }
        else if (_slot < kAbilityCount && _now >= _slotAt)
        {
            if (StartAbility(_order[_slot], false))
            {
                ++_slot;
                if (_slot < kAbilityCount)
                    _slotAt = std::max(_slotAt, _switchedAt + Tune::kSlotMs(_heroic)[_slot]);
                return;
            }
            _slotAt = _now + Tune::kRetryMs;    // rule 15: a refused bar is retried
        }
        DoMeleeAttackIfReady();
    }

private:
    // The bar in flight and what its end needs.
    struct Bar
    {
        bool active = false;
        Ability ability = Ability::Slam;
        Directive directive = Directive::Destruction;
        uint32 spell = 0;
        uint32 castMs = 0;
        uint32 startedAt = 0;
        bool forced = false;
        Position spot;                  // Slam: where he stood; Splinter / Lance: the target's spot at the start
        ObjectGuid target;              // Splinter / Lance: the player
        Position lineEnd;               // Lance: the line's far end (the wall, or the target)
        float bearing = 0.f;
        std::vector<MechanicHandle> handles;
        struct Mirror
        {
            ObjectGuid shard;
            Position to;                // the far end (the wall beyond the player, or the player's spot)
            MechanicHandle handle;      // its line: cancelled if the shard dies before the bar ends (OS6)
        };
        std::vector<Mirror> mirrors;
    };

    // A Splinter's 2.5 s impact: then the Destruction shard stands up, or the Excavation Pit opens.
    struct Impact
    {
        Position at;
        Directive directive;
        uint32 resolveAt;
    };

    // ---- picks ---------------------------------------------------------------------------------------------------

    // The players of the fight: alive, not GMs, in combat with him, in his cavern (rule 5: a corpse runner the combat
    // pulse pulled in is never picked or struck).
    std::vector<Player*> FightPlayers() const
    {
        std::vector<Player*> out;
        for (auto const& ref : me->GetMap()->GetPlayers())
        {
            Player* player = ref.GetSource();
            if (CountsAsPlayer(player) && me->IsInCombatWith(player)
                && _room.Contains(DungeonKit::PlaneOf(player), player->GetPositionZ()))
                out.push_back(player);
        }
        return out;
    }

    static std::vector<Vec2> PlanesOf(std::vector<Player*> const& players)
    {
        std::vector<Vec2> out;
        out.reserve(players.size());
        for (Player* p : players)
            out.push_back(DungeonKit::PlaneOf(p));
        return out;
    }

    // How far a line from `from` along `bearing` runs to the cavern's wall (section 7 #26 (c)): the engine's
    // collision probe, stopped a little short of what it met, and never past the cavern's box.
    float WallRun(WorldObject const* from, float bearing) const
    {
        float const x0 = from->GetPositionX();
        float const y0 = from->GetPositionY();
        float const z0 = from->GetPositionZ();
        float x = x0 + std::cos(bearing) * Tune::kLanceMaxYd;
        float y = y0 + std::sin(bearing) * Tune::kLanceMaxYd;
        float z = z0;
        from->GetMap()->CanReachPositionAndGetValidCoords(from, x, y, z, false, false);
        float dist = std::hypot(x - x0, y - y0);
        if (dist < Tune::kLanceMaxYd - 0.5f)
            dist = std::max(0.f, dist - Tune::kLanceWallMarginYd);
        dist = std::min(dist, RunInsideBox({ x0, y0 }, bearing, Tune::kLanceMaxYd, kSentinelRoom));
        return std::max(dist, Tune::kLanceMinYd);
    }

    static Position Along(Position const& from, float bearing, float yd)
    {
        return Position(from.GetPositionX() + std::cos(bearing) * yd, from.GetPositionY() + std::sin(bearing) * yd,
            from.GetPositionZ(), bearing);
    }

    // A floor point `yd` from him (the Reforging Shard's spot), on the first of eight bearings that keeps it on the
    // cavern's floor; his own spot at worst.
    Position BesideHim(float yd) const
    {
        float const start = frand(0.f, DungeonKit::kTwoPi);
        for (uint32 i = 0; i < 8; ++i)
        {
            float const bearing = start + DungeonKit::kTwoPi * float(i) / 8.f;
            float x = me->GetPositionX() + std::cos(bearing) * yd;
            float y = me->GetPositionY() + std::sin(bearing) * yd;
            float z = me->GetPositionZ();
            me->GetMap()->CanReachPositionAndGetValidCoords(me, x, y, z, false, false);
            if (std::hypot(x - me->GetPositionX(), y - me->GetPositionY()) < yd - 1.f)
                continue;
            float const floor = me->GetMapHeight(x, y, z + 2.f);
            if (floor <= INVALID_HEIGHT || !_room.Contains({ x, y }, floor))
                continue;
            return Position(x, y, floor, bearing + DungeonKit::kPi);
        }
        return me->GetPosition();
    }

    uint32 SplinteredStacks() const
    {
        return DungeonKit::Stacks(me, SPELL_SPLINTERED);
    }

    // OS5: every percent of his is scaled by Splintered (his registry hits ignore the caster's modifiers, rule 2).
    float Pct(float base) const
    {
        return base * SplinteredFactor(SplinteredStacks());
    }

    // ---- OS1 the directive ---------------------------------------------------------------------------------------

    // `restart`: the pull or a `.dbtest` switch starts the cadence over; the clock's own switch keeps it (rule 11).
    void SwitchTo(Directive next, char const* why, bool restart)
    {
        uint32 const dropped = _slot < kAbilityCount ? kAbilityCount - _slot : 0;
        if (MarksCrumbleOn(next))
            CrumbleMarks();
        me->RemoveAurasDueToSpell(GlowOf(_directive));
        _directive = next;
        me->CastSpell(me, GlowOf(next), true);
        Talk(EmoteOf(next));
        _order = PickOrder(_lastFired, urand(0, 0xFFFF));
        _slot = 0;
        _switchedAt = _now;
        _slotAt = _now + Tune::kSlotMs(_heroic)[0];
        uint32 const period = Tune::kDirectiveMs(_heroic);
        _switchAt = restart ? _now + period : NextDue(_switchAt, period, _now);
        ++_directives;
        if (next == Directive::Preservation)
            for (uint32 i = 0; i < kAbilityCount; ++i)
                if (_order[i] == Ability::Lance)
                    Mechanic::NoteNextCastIn(me, SPELL_RECONSTITUTE, Ms(Tune::kSlotMs(_heroic)[i]));
        LogOs("directive", Acore::StringFormat("count={} directive={} why={} order={},{},{} dropped={} next_in={}",
            _directives, NameOf(next), why, NameOf(_order[0]), NameOf(_order[1]), NameOf(_order[2]), dropped,
            _switchAt - _now));
    }

    // SP OS1: Excavation's Rubble, Pits and Trenches crumble at the switch to Destruction.
    void CrumbleMarks()
    {
        std::size_t const n = _marks.size();
        for (MechanicHandle const& h : _marks)
            Mechanic::Cancel(me, h);
        _marks.clear();
        for (ObjectGuid const& guid : _markLooks)
            if (Creature* look = me->GetMap()->GetCreature(guid))
                look->DespawnOrUnsummon();
        _markLooks.clear();
        if (n)
            LogOs("marks-crumble", Acore::StringFormat("marks={}", n));
    }

    // ---- the bars --------------------------------------------------------------------------------------------------

    bool StartAbility(Ability ability, bool forced)
    {
        switch (ability)
        {
            case Ability::Slam:
                return StartSlam(forced);
            case Ability::Splinter:
                return StartSplinter(forced);
            default:
                return _directive == Directive::Preservation ? StartReconstitute(forced) : StartLance(forced);
        }
    }

    // Casts `spell` on himself (not triggered: a lockout or silence refuses it, rule 15) and opens the bar.
    bool OpenBar(Ability ability, uint32 spell, uint32 castMs, bool forced)
    {
        SpellCastResult const result = me->CastSpell(me, spell, false);
        if (result != SPELL_CAST_OK)
        {
            LogOs("bar-refused", Acore::StringFormat("ability={} directive={} result={}", NameOf(ability),
                NameOf(_directive), uint32(result)));
            return false;
        }
        _bar = Bar();
        _bar.active = true;
        _bar.ability = ability;
        _bar.directive = _directive;
        _bar.spell = spell;
        _bar.castMs = castMs;
        _bar.startedAt = _now;
        _bar.forced = forced;
        return true;
    }

    // ---- OS2 Obsidian Slam -----------------------------------------------------------------------------------------

    bool StartSlam(bool forced)
    {
        uint32 const castMs = Tune::kSlamCastMs(_heroic);
        if (!OpenBar(Ability::Slam, _heroic ? SPELL_OBSIDIAN_SLAM_FAST : SPELL_OBSIDIAN_SLAM, castMs, forced))
            return false;
        _bar.spot = me->GetPosition();
        Directive const d = _bar.directive;
        if (d == Directive::Destruction)
        {
            float const pct = Pct(Tune::kSlamPct(_heroic));
            MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(me), Tune::kSlamOutYd, Ms(castMs));
            ref.Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_NATURE).Spell(SPELL_SLAM_HIT).Within(_bounds)
                .Tag(TAG_SLAM);
            TrackBar(ref.Handle());
        }
        else if (d == Directive::Preservation)
        {
            float const pct = Pct(Tune::kSlamPct(_heroic));
            MechanicRef ref = Mechanic::Donut(me, BossMechanics::Anchor(me), Tune::kSlamInInnerYd, Tune::kSlamInOuterYd,
                Ms(castMs));
            ref.Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_NATURE).Spell(SPELL_SLAM_HIT).Within(_bounds)
                .Tag(TAG_SLAM);
            TrackBar(ref.Handle());
        }
        else
        {
            float const pct = Pct(Tune::kSlamDigPct(_heroic));
            MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(me), Tune::kSlamDigYd, Ms(castMs));
            ref.Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_NATURE).Spell(SPELL_SLAM_HIT).Weakened()
                .Within(_bounds).Tag(TAG_EXCAVATION);
            TrackBar(ref.Handle());
        }
        LogOs("slam", Acore::StringFormat("directive={} cast={} at=({:.1f},{:.1f}) splintered={} forced={}",
            NameOf(d), castMs, _bar.spot.GetPositionX(), _bar.spot.GetPositionY(), SplinteredStacks(),
            forced ? 1 : 0));
        return true;
    }

    void FinishSlam()
    {
        if (_bar.directive == Directive::Preservation)
            me->CastSpell(me, SPELL_SLAM_SHOCKWAVE_LOOK, true);
        else if (_bar.directive == Directive::Excavation)
            AddMark(_bar.spot, Tune::kRubbleYd, SPELL_RUBBLE_HIT, SPELL_RUBBLE_LOOK, "rubble");
    }

    // ---- OS3 Splinter ----------------------------------------------------------------------------------------------

    bool StartSplinter(bool forced)
    {
        Directive const d = _directive;
        Player* target = nullptr;
        if (d != Directive::Preservation)
        {
            std::vector<Player*> const players = FightPlayers();
            if (!players.empty())
            {
                if (d == Directive::Destruction)
                {
                    // Section 7 #24 A: the farthest player (a rule, not an exclusion).
                    if (std::optional<std::size_t> i = FarthestIndex(DungeonKit::PlaneOf(me), PlanesOf(players)))
                        target = players[*i];
                }
                else
                    target = players[urand(0, uint32(players.size()) - 1)];     // tank included
            }
        }
        if (!OpenBar(Ability::Splinter, SPELL_SPLINTER, Tune::kSplinterCastMs, forced))
            return false;
        if (target)
        {
            _bar.target = target->GetGUID();
            _bar.spot = target->GetPosition();
        }
        if (d == Directive::Preservation)
            Talk(EMOTE_REFORGING_SHARD);
        LogOs("splinter", Acore::StringFormat("directive={} target={} dist={:.1f} forced={}", NameOf(d),
            target ? target->GetName() : "-", target ? me->GetExactDist2d(target) : 0.f, forced ? 1 : 0));
        return true;
    }

    void FinishSplinter()
    {
        uint32 const stacks = DungeonKit::AddStacks(me, SPELL_SPLINTERED, 1, me, kSplinteredMaxStacks);
        Directive const d = _bar.directive;
        if (d == Directive::Preservation)
        {
            Position const at = BesideHim(Tune::kReforgingShardBesideYd);
            if (!ShardCanSpawn(uint32(_shards.size())))
                ShardCeiling();
            else if (!me->SummonCreature(NPC_REFORGING_SHARD, at, TEMPSUMMON_CORPSE_TIMED_DESPAWN,
                Tune::kShardCorpseMs))
                LogOs("reforging-shard-refused", "the Reforging Shard did not summon");
            LogOs("reforging-shard", Acore::StringFormat("at=({:.1f},{:.1f}) splintered={}", at.GetPositionX(),
                at.GetPositionY(), stacks));
            return;
        }
        if (_bar.target.IsEmpty())
        {
            LogOs("splinter-empty", Acore::StringFormat("directive={} (nobody in the cavern)", NameOf(d)));
            return;
        }
        // The impact lands where the target stands now (the 2.5 s marker is the warning).
        Position at = _bar.spot;
        if (Player* target = ObjectAccessor::GetPlayer(*me, _bar.target))
            if (CountsAsPlayer(target) && _room.Contains(DungeonKit::PlaneOf(target), target->GetPositionZ()))
                at = target->GetPosition();
        bool const dig = d == Directive::Excavation;
        float const pct = Pct(dig ? Tune::kSplinterDigPct(_heroic) : Tune::kSplinterOutPct(_heroic));
        MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(at), Tune::kSplinterYd, Ms(Tune::kSplinterMarkMs));
        ref.Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_NATURE).Spell(SPELL_SPLINTER_HIT).Within(_bounds)
            .Tag(dig ? TAG_EXCAVATION : TAG_SPLINTER);
        if (dig)
            ref.Weakened();
        Track(ref.Handle());
        me->CastSpell(at.GetPositionX(), at.GetPositionY(), at.GetPositionZ(), SPELL_SPLINTER_THROW, true);
        _impacts.push_back({ at, d, _now + Tune::kSplinterMarkMs });
        LogOs("splinter-hurled", Acore::StringFormat("directive={} at=({:.1f},{:.1f}) pct={:.1f} splintered={}",
            NameOf(d), at.GetPositionX(), at.GetPositionY(), pct, stacks));
    }

    // The 2.5 s are up: the Destruction shard stands up, the Excavation shard burrows and leaves its Pit (not once
    // the directive has turned to Destruction: the marks crumbled).
    void UpdateImpacts()
    {
        for (auto it = _impacts.begin(); it != _impacts.end();)
        {
            if (_now < it->resolveAt)
            {
                ++it;
                continue;
            }
            Impact const impact = *it;
            it = _impacts.erase(it);
            if (impact.directive == Directive::Destruction)
            {
                if (!ShardCanSpawn(uint32(_shards.size())))
                    ShardCeiling();
                else if (!me->SummonCreature(NPC_OBSIDIAN_SHARD, impact.at, TEMPSUMMON_CORPSE_TIMED_DESPAWN,
                    Tune::kShardCorpseMs))
                    LogOs("obsidian-shard-refused", "the Obsidian Shard did not summon");
                else
                    LogOs("obsidian-shard", Acore::StringFormat("at=({:.1f},{:.1f}) live={}",
                        impact.at.GetPositionX(), impact.at.GetPositionY(), _shards.size()));
            }
            else if (_directive == Directive::Excavation)
            {
                if (Creature* look = AddMark(impact.at, Tune::kPitYd, SPELL_PIT_HIT, SPELL_PIT_LOOK, "pit"))
                    look->CastSpell(look, SPELL_BURROW_LOOK, true);
            }
            else
                LogOs("pit-skipped", "the directive turned before the shard burrowed");
        }
    }

    // ---- OS4 Glass Lance and Reconstitute ---------------------------------------------------------------------------

    bool StartLance(bool forced)
    {
        Directive const d = _directive;
        std::vector<Player*> const players = FightPlayers();
        if (players.empty())
            return false;
        Position const from = me->GetPosition();
        Player* target = nullptr;
        float bearing = 0.f;
        float wall = 0.f;
        uint32 tooShort = 0;            // Destruction: players with under 10 yd of floor behind them (never picked)
        if (d == Directive::Destruction)
        {
            // Section 7 #26 (c): to the wall; a target with less than 10 yd of floor behind it is swapped.
            std::vector<LanceCandidate> candidates;
            std::vector<float> bearings;
            for (Player* p : players)
            {
                float const b = me->GetAbsoluteAngle(p);
                bearings.push_back(b);
                candidates.push_back({ me->GetExactDist2d(p), WallRun(me, b) });
            }
            std::optional<std::size_t> pick = PickLanceTarget(candidates, Tune::kLanceMinBehindYd, urand(0, 0xFFFF));
            if (!pick)
                return false;
            tooShort = uint32(std::count_if(candidates.begin(), candidates.end(), [](LanceCandidate const& c)
            {
                return !LanceTargetOk(c, Tune::kLanceMinBehindYd);
            }));
            target = players[*pick];
            bearing = bearings[*pick];
            // Nobody had 10 yd behind them: the line still runs past its target (the probe can stop short of it).
            wall = std::max(candidates[*pick].wallYd, candidates[*pick].distYd + Tune::kLanceMinBehindYd / 2.f);
        }
        else
        {
            target = players[urand(0, uint32(players.size()) - 1)];     // tank included
            bearing = me->GetAbsoluteAngle(target);
        }

        if (!OpenBar(Ability::Lance, SPELL_GLASS_LANCE, Tune::kLanceCastMs, forced))
            return false;
        _bar.target = target->GetGUID();
        _bar.spot = from;
        _bar.bearing = bearing;
        bool const dig = d == Directive::Excavation;
        float const pct = Pct(dig ? Tune::kLanceDigPct(_heroic) : Tune::kLanceOutPct(_heroic));
        if (dig)
        {
            _bar.lineEnd = target->GetPosition();
            MechanicRef ref = Mechanic::Line(me, BossMechanics::Anchor(from), BossMechanics::Anchor(_bar.lineEnd),
                Tune::kLanceDigWidthYd, Ms(Tune::kLanceCastMs));
            ref.Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_ARCANE).Spell(SPELL_LANCE_HIT).Weakened()
                .Within(_bounds).Tag(TAG_EXCAVATION);
            TrackBar(ref.Handle());
        }
        else
        {
            _bar.lineEnd = Along(from, bearing, wall);
            Position anchor = from;
            anchor.SetOrientation(bearing);
            MechanicRef ref = Mechanic::Line(me, BossMechanics::Anchor(anchor), bearing, wall,
                Tune::kLanceOutWidthYd, Ms(Tune::kLanceCastMs));
            ref.Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_ARCANE).Spell(SPELL_LANCE_HIT).Within(_bounds)
                .Tag(TAG_LANCE);
            TrackBar(ref.Handle());
        }
        uint32 const mirrors = _heroic ? RegisterMirrors(players, dig, pct) : 0;
        LogOs("glass-lance", Acore::StringFormat("directive={} target={} dist={:.1f} wall={:.1f} too-short={} "
            "pct={:.1f} mirrors={} forced={}", NameOf(d), target->GetName(), me->GetExactDist2d(target), wall, tooShort,
            pct, mirrors, forced ? 1 : 0));
        return true;
    }

    // OS6 heroic: every living shard relays the line to the player nearest it, registered now with the Lance (L44):
    // anchored on the shard (it may walk), toward that player's spot now.
    uint32 RegisterMirrors(std::vector<Player*> const& players, bool dig, float pct)
    {
        std::vector<Vec2> const planes = PlanesOf(players);
        uint32 made = 0;
        for (ObjectGuid const& guid : _shards)
        {
            if (made >= Tune::kMirrorCeiling)
            {
                if (!_mirrorCeilingLogged)
                    LogOs("mirror-ceiling", Acore::StringFormat("live={} (rule 44: a safety net, not a design cap)",
                        _shards.size()));
                _mirrorCeilingLogged = true;
                break;
            }
            Creature* shard = me->GetMap()->GetCreature(guid);
            if (!shard || !shard->IsAlive())
                continue;
            std::optional<std::size_t> const i = NearestIndex(DungeonKit::PlaneOf(shard), planes);
            if (!i)
                break;
            Player* nearest = players[*i];
            float const bearing = shard->GetAbsoluteAngle(nearest);
            Bar::Mirror mirror{ guid, nearest->GetPosition(), MechanicHandle() };
            if (dig)
            {
                MechanicRef ref = Mechanic::Line(me, BossMechanics::Anchor(shard), BossMechanics::Anchor(mirror.to),
                    Tune::kLanceDigWidthYd, Ms(Tune::kLanceCastMs));
                ref.Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_ARCANE).Spell(SPELL_MIRROR_HIT).Weakened()
                    .Within(_bounds).Tag(TAG_MIRROR);
                mirror.handle = ref.Handle();
                TrackBar(ref.Handle());
            }
            else
            {
                float const wall = WallRun(shard, bearing);
                mirror.to = Along(shard->GetPosition(), bearing, wall);
                MechanicRef ref = Mechanic::Line(me, BossMechanics::Anchor(shard), bearing, wall,
                    Tune::kLanceOutWidthYd, Ms(Tune::kLanceCastMs));
                ref.Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_ARCANE).Spell(SPELL_MIRROR_HIT).Within(_bounds)
                    .Tag(TAG_MIRROR);
                mirror.handle = ref.Handle();
                TrackBar(ref.Handle());
            }
            _bar.mirrors.push_back(mirror);
            ++made;
            ++_mirrorsMade;
            LogOs("mirror", Acore::StringFormat("shard={} to={} dig={} pct={:.1f}", shard->GetEntry(),
                nearest->GetName(), dig ? 1 : 0, pct));
        }
        return made;
    }

    void FinishLance()
    {
        // The beam: a stalker at the far end channels the look at him (the chain draws between them).
        BeamFrom(_bar.lineEnd, me);
        bool const dig = _bar.directive == Directive::Excavation;
        if (dig)
            AddTrench(_bar.spot, _bar.lineEnd);
        for (Bar::Mirror const& mirror : _bar.mirrors)
        {
            Creature* shard = me->GetMap()->GetCreature(mirror.shard);
            if (!shard || !shard->IsAlive())
                continue;
            BeamFrom(mirror.to, shard);
            if (dig)
                AddTrench(shard->GetPosition(), mirror.to);
        }
    }

    void BeamFrom(Position const& end, Unit* to)
    {
        if (TempSummon* look = me->SummonCreature(NPC_SENTINEL_MARK, end, TEMPSUMMON_TIMED_DESPAWN,
            Tune::kLanceBeamMs + 500))
            look->CastSpell(to, SPELL_LANCE_BEAM, true);
    }

    bool StartReconstitute(bool forced)
    {
        if (!OpenBar(Ability::Lance, SPELL_RECONSTITUTE, Tune::kReconstituteCastMs, forced))
            return false;
        Talk(EMOTE_RECONSTITUTE);
        LogOs("reconstitute", Acore::StringFormat("splintered={} health={} forced={}", SplinteredStacks(),
            me->GetHealth(), forced ? 1 : 0));
        return true;
    }

    // OS4b missed: 8% / 12% of his health back and Splintered cleared (a lasting setback).
    void FinishReconstitute()
    {
        uint32 const heal = PctOf(me->GetMaxHealth(), Tune::kReconstitutePct(_heroic));
        uint32 const stacks = SplinteredStacks();
        CastSpellExtraArgs args(true);
        args.AddSpellBP0(int32(heal));
        me->CastSpell(me, SPELL_RECONSTITUTE_HEAL, args);
        me->RemoveAurasDueToSpell(SPELL_SPLINTERED);
        ++_reconstituted;
        LogOs("reconstituted", Acore::StringFormat("heal={} splintered-cleared={}", heal, stacks));
    }

    // ---- bar end ----------------------------------------------------------------------------------------------------

    void FinishBar()
    {
        Ability const ability = _bar.ability;
        if (_bar.spell == SPELL_RECONSTITUTE)
            FinishReconstitute();
        else if (ability == Ability::Slam)
            FinishSlam();
        else if (ability == Ability::Splinter)
            FinishSplinter();
        else
            FinishLance();
        _lastFired = ability;
        ++_casts;
        EndBar(false);
    }

    void EndBar(bool cancel)
    {
        if (cancel)
            for (MechanicHandle const& h : _bar.handles)
                Mechanic::Cancel(me, h);
        _bar = Bar();
    }

    // A bar gone with neither callback (LESSONS A.2 #5): its markers go, nothing lands.
    void CheckBar()
    {
        if (!_bar.active || me->FindCurrentSpellBySpellId(_bar.spell)
            || _now < _bar.startedAt + _bar.castMs + Tune::kBarLostGraceMs)
            return;
        LogOs("bar-lost", Acore::StringFormat("ability={} directive={}", NameOf(_bar.ability), NameOf(_bar.directive)));
        EndBar(true);
    }

    // ---- Excavation's marks -----------------------------------------------------------------------------------------

    // A lasting circle (Rubble 6 yd, the Pit 5 yd) and its look stalker, until the switch to Destruction.
    Creature* AddMark(Position const& at, float yd, uint32 hitSpell, uint32 lookSpell, char const* what)
    {
        float const pct = Pct(Tune::kMarkPctPerSec(_heroic));
        MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(at), yd, Ms(Tune::kMarkWarnMs));
        ref.Persistent(Ms(Tune::kMarkSafetyMs), Ms(Tune::kMarkTickMs)).Damage(pct).TankDamage(pct)
            .School(SPELL_SCHOOL_NATURE).Spell(hitSpell).Within(_bounds).Tag(TAG_MARKS);
        if (ref.Handle())
            _marks.push_back(ref.Handle());
        Creature* look = me->SummonCreature(NPC_SENTINEL_MARK, at, TEMPSUMMON_TIMED_DESPAWN, Tune::kMarkSafetyMs);
        if (look)
        {
            look->CastSpell(look, lookSpell, true);
            _markLooks.push_back(look->GetGUID());
        }
        LogOs(what, Acore::StringFormat("at=({:.1f},{:.1f}) yd={:.0f} pct={:.1f} marks={}", at.GetPositionX(),
            at.GetPositionY(), yd, pct, _marks.size()));
        return look;
    }

    // OS4c: the Trench along a line, until the switch to Destruction (the BM line marker is its look).
    void AddTrench(Position const& from, Position const& to)
    {
        float const pct = Pct(Tune::kMarkPctPerSec(_heroic));
        MechanicRef ref = Mechanic::Line(me, BossMechanics::Anchor(from), BossMechanics::Anchor(to),
            Tune::kLanceDigWidthYd, Ms(Tune::kMarkWarnMs));
        ref.Persistent(Ms(Tune::kMarkSafetyMs), Ms(Tune::kMarkTickMs)).Damage(pct).TankDamage(pct)
            .School(SPELL_SCHOOL_NATURE).Spell(SPELL_TRENCH_HIT).Within(_bounds).Tag(TAG_MARKS);
        if (ref.Handle())
            _marks.push_back(ref.Handle());
        LogOs("trench", Acore::StringFormat("from=({:.1f},{:.1f}) to=({:.1f},{:.1f}) pct={:.1f} marks={}",
            from.GetPositionX(), from.GetPositionY(), to.GetPositionX(), to.GetPositionY(), pct, _marks.size()));
    }

    // ---- shards -----------------------------------------------------------------------------------------------------

    void PruneShards()
    {
        // OS6 backstop: a mirror whose shard is gone or dead relays nothing, even if the death hook was missed.
        DropMirrorsOf([this](ObjectGuid const& guid)
        {
            Creature* shard = me->GetMap()->GetCreature(guid);
            return !shard || !shard->IsAlive();
        }, "pruned");
        _shards.erase(std::remove_if(_shards.begin(), _shards.end(), [this](ObjectGuid const& guid)
        {
            Creature* shard = me->GetMap()->GetCreature(guid);
            return !shard || !shard->IsAlive();
        }), _shards.end());
    }

    // OS6: a mirror's shard died during the Lance's bar: its line is cancelled and it leaves the bar, so the bar's end
    // draws no beam and lays no Trench from it (ObsidianSentinelLogic.h TakeMirrorsOf).
    template <typename Gone>
    void DropMirrorsOf(Gone gone, char const* why)
    {
        if (!_bar.active || _bar.mirrors.empty())
            return;
        for (Bar::Mirror const& mirror : TakeMirrorsOf(_bar.mirrors, gone))
        {
            Mechanic::Cancel(me, mirror.handle);
            LogOs("mirror-dropped", Acore::StringFormat("why={} left={}", why, _bar.mirrors.size()));
        }
    }

    void ShardCeiling()
    {
        if (!_shardCeilingLogged)
            LogOs("shard-ceiling", Acore::StringFormat("live={} (rule 44: a safety net, not a design cap)",
                _shards.size()));
        _shardCeilingLogged = true;
    }

    // ---- descriptor, bookkeeping, cleanup --------------------------------------------------------------------------

    // Boss data (SP "Boss data"; the kick and dispel table): Reconstitute and the Reforging Shard's Reforge are the
    // interrupts (caster 0: the heroic copies, LESSONS A.3 #1); the kill order is the Reforging Shard, the Obsidian
    // Shard, then him. Nothing is dispelled.
    void Describe()
    {
        uint32 const cycle = Tune::kDirectiveMs(_heroic) * kDirectiveCount;
        BossMechanics::Descriptor d;
        d.interrupts.emplace_back(0u, uint32(SPELL_RECONSTITUTE), Tune::kReconstituteKickPriority, Ms(cycle));
        d.interrupts.emplace_back(0u, uint32(SPELL_REFORGE), Tune::kReforgeKickPriority, Ms(cycle));
        d.targets.emplace_back(uint32(NPC_REFORGING_SHARD), Tune::kReforgingShardTargetPriority,
            BossMechanics::Who::Dps);
        d.targets.emplace_back(uint32(NPC_OBSIDIAN_SHARD), Tune::kObsidianShardTargetPriority,
            BossMechanics::Who::Dps);
        Mechanic::Describe(me, std::move(d));
    }

    void Track(MechanicHandle handle)
    {
        if (!handle)
            return;
        if (_live.size() >= kLiveHandleCap)
            _live.erase(_live.begin());
        _live.push_back(handle);
    }

    void TrackBar(MechanicHandle handle)
    {
        if (!handle)
            return;
        _bar.handles.push_back(handle);
        Track(handle);
    }

    // RB-1: everything of the pull, in one place: the registry handles (the bar's, the marks'), the shards and the
    // look stalkers (his summons), his glows and Splintered, the clocks and counters, the leash.
    void Cleanup(char const* why)
    {
        for (MechanicHandle const& handle : _live)
            Mechanic::Cancel(me, handle);
        _live.clear();
        for (MechanicHandle const& handle : _marks)
            Mechanic::Cancel(me, handle);
        _marks.clear();
        _markLooks.clear();
        _impacts.clear();
        _shards.clear();
        summons.DespawnAll();
        for (uint32 spell : { uint32(SPELL_DIRECTIVE_DESTRUCTION), uint32(SPELL_DIRECTIVE_PRESERVATION),
            uint32(SPELL_DIRECTIVE_EXCAVATION), uint32(SPELL_SPLINTERED) })
            me->RemoveAurasDueToSpell(spell);
        bool const was = _engaged;
        _bar = Bar();
        _engaged = false;
        _directive = Directive::Destruction;
        _order = kOrders[0];
        _lastFired.reset();
        _forcedSwitch.reset();
        _forcedAbility.reset();
        _slot = kAbilityCount;
        _now = 0;
        _switchAt = 0;
        _switchedAt = 0;
        _slotAt = 0;
        _directives = 0;
        _casts = 0;
        _reconstituted = 0;
        _kicked = 0;
        _reforgeKicked = 0;
        _shardsMade = 0;
        _mirrorsMade = 0;
        _shardCeilingLogged = false;
        _mirrorCeilingLogged = false;
        _arena.Reset();
        if (was)
            LogOs("cleanup", Acore::StringFormat("why={}", why));
    }

    DungeonKit::ArenaGuard _arena;
    Arena _room;
    BossMechanics::SpotBounds _bounds;
    Bar _bar;
    std::vector<MechanicHandle> _live;
    std::vector<MechanicHandle> _marks;
    std::vector<ObjectGuid> _markLooks;
    std::vector<Impact> _impacts;
    std::vector<ObjectGuid> _shards;
    Directive _directive = Directive::Destruction;
    Order _order = kOrders[0];
    std::optional<Ability> _lastFired;
    std::optional<Directive> _forcedSwitch;
    std::optional<Ability> _forcedAbility;
    uint32 _slot = kAbilityCount;
    uint32 _now = 0;            // the fight clock
    uint32 _switchAt = 0;
    uint32 _switchedAt = 0;
    uint32 _slotAt = 0;
    uint32 _directives = 0;
    uint32 _casts = 0;
    uint32 _reconstituted = 0;
    uint32 _kicked = 0;
    uint32 _reforgeKicked = 0;
    uint32 _shardsMade = 0;
    uint32 _mirrorsMade = 0;
    bool _heroic = false;
    bool _engaged = false;
    bool _shardCeilingLogged = false;
    bool _mirrorCeilingLogged = false;
};

// The Obsidian Shard 7209 (OS3a): stands up where the Destruction Splinter landed and fights, the tank first (the
// Sentinel starts it on his victim); keeps its stock Spell Reflection 9941 (20%). Heroic: a mirror while it lives
// (the Sentinel relays from it).
struct npc_uldaman_obsidian_shard : public ScriptedAI
{
    explicit npc_uldaman_obsidian_shard(Creature* creature) : ScriptedAI(creature) { }

    void UpdateAI(uint32 /*diff*/) override
    {
        UldamanRework::NoAssist(me);
        if (!UpdateVictim())
            return;
        DoMeleeAttackIfReady();
    }
};

// The Reforging Shard 301225 (OS3b): beside the Sentinel, it does not attack; it channels Reforge into him (1% /
// 1.5% of his health a second, up to 15 s). Interrupted (a kick, its own Nature lockout) or done: normal crumbles,
// heroic stays standing as a mirror until killed (ReforgingShardFate).
struct npc_uldaman_reforging_shard : public ScriptedAI
{
    explicit npc_uldaman_reforging_shard(Creature* creature) : ScriptedAI(creature) { }

    void Reset() override
    {
        me->SetReactState(REACT_PASSIVE);
        me->SetCombatMovement(false);
        me->SetControlled(true, UNIT_STATE_ROOT);
    }

    void IsSummonedBy(WorldObject* summoner) override
    {
        _sentinel = summoner ? summoner->GetGUID() : ObjectGuid::Empty;
        _heroic = DungeonKit::IsHeroicMap(me);
        _phase = Phase::Starting;
        _nextTry = 0;
    }

    void AttackStart(Unit* /*who*/) override { }
    void MoveInLineOfSight(Unit* /*who*/) override { }
    void EnterEvadeMode(EvadeReason /*why*/) override { }    // the Sentinel's cleanup takes it

    void OnSpellFailed(SpellInfo const* spell) override
    {
        if (spell && spell->Id == SPELL_REFORGE && _phase == Phase::Channeling)
            End(ReforgeEnd::Kicked);
    }

    void OnChannelFinished(SpellInfo const* spell) override
    {
        if (spell && spell->Id == SPELL_REFORGE && _phase == Phase::Channeling)
            End(ReforgeEnd::Finished);
    }

    void UpdateAI(uint32 diff) override
    {
        UldamanRework::NoAssist(me);
        _now += diff;
        Creature* sentinel = Sentinel();
        switch (_phase)
        {
            case Phase::Starting:
                if (_now < _nextTry)
                    break;
                if (!sentinel)
                {
                    End(ReforgeEnd::Lost);
                    break;
                }
                me->StopMoving();
                if (me->CastSpell(sentinel, SPELL_REFORGE, false) == SPELL_CAST_OK)
                {
                    _phase = Phase::Channeling;
                    _channelAt = _now;
                    _tickAt = _now + Tune::kReforgeTickMs;
                    LogOs("reforge", Acore::StringFormat("heroic={} pct={:.1f}", _heroic ? 1 : 0,
                        Tune::kReforgePctPerSec(_heroic)));
                }
                else if (++_tries >= Tune::kReforgeStartRetries)
                    End(ReforgeEnd::Lost);
                else
                    _nextTry = _now + Tune::kRetryMs;   // rule 15
                break;
            case Phase::Channeling:
                if (!me->FindCurrentSpellBySpellId(SPELL_REFORGE)
                    && _now >= _channelAt + Tune::kReforgeMs + Tune::kBarLostGraceMs)
                {
                    End(ReforgeEnd::Lost);
                    break;
                }
                if (_now >= _tickAt && me->FindCurrentSpellBySpellId(SPELL_REFORGE))
                {
                    _tickAt += Tune::kReforgeTickMs;
                    Tick(sentinel);
                }
                break;
            default:
                break;
        }
    }

private:
    enum class Phase : uint8
    {
        Idle = 0,
        Starting = 1,
        Channeling = 2,
        Done = 3,       // a mirror (heroic) until killed
    };

    Creature* Sentinel() const
    {
        Creature* sentinel = _sentinel.IsEmpty() ? nullptr : me->GetMap()->GetCreature(_sentinel);
        return sentinel && sentinel->IsAlive() ? sentinel : nullptr;
    }

    // One second of Reforge: a percent of his health, as a heal from the shard (HealBySpell: the shard is
    // channelling, so no second cast of its own).
    void Tick(Creature* sentinel)
    {
        if (!sentinel)
            return;
        uint32 const amount = PctOf(sentinel->GetMaxHealth(), Tune::kReforgePctPerSec(_heroic));
        SpellInfo const* info = sSpellMgr->GetSpellInfo(SPELL_REFORGE_HEAL);
        HealInfo heal(me, sentinel, amount, info, SPELL_SCHOOL_MASK_NATURE);
        me->HealBySpell(heal);
        _healed += amount;
    }

    void End(ReforgeEnd how)
    {
        if (_phase == Phase::Done)
            return;
        _phase = Phase::Done;
        if (me->FindCurrentSpellBySpellId(SPELL_REFORGE))
            me->InterruptNonMeleeSpells(false);
        ShardFate const fate = ReforgingShardFate(_heroic);
        LogOs("reforge-end", Acore::StringFormat("how={} healed={} ms={} fate={}", NameOf(how), _healed,
            _now - _channelAt, fate == ShardFate::Mirror ? "mirror" : "crumble"));
        if (Creature* sentinel = Sentinel())
            if (sentinel->IsAIEnabled)
                sentinel->AI()->SetData(kDataReforgeEnded, uint32(how));
        if (fate == ShardFate::Crumble && me->IsAlive())
            me->KillSelf();
    }

    ObjectGuid _sentinel;
    Phase _phase = Phase::Idle;
    uint32 _now = 0;
    uint32 _nextTry = 0;
    uint32 _channelAt = 0;
    uint32 _tickAt = 0;
    uint32 _tries = 0;
    uint32 _healed = 0;
    bool _heroic = false;
};

namespace
{
    boss_obsidian_sentinel_rework* SentinelAI(ChatHandler* handler)
    {
        Creature* boss = UldamanTest::FindBoss(handler, NPC_OBSIDIAN_SENTINEL);
        if (!boss)
            return nullptr;
        auto* ai = boss->IsAIEnabled ? dynamic_cast<boss_obsidian_sentinel_rework*>(boss->AI()) : nullptr;
        if (!ai)
            handler->SendErrorMessage("The Obsidian Sentinel does not run boss_obsidian_sentinel_rework.");
        return ai;
    }

    bool Fire(ChatHandler* handler, int32 action, char const* what)
    {
        boss_obsidian_sentinel_rework* ai = SentinelAI(handler);
        if (!ai)
            return false;
        if (!ai->GetData(DATA_TEST_ENGAGED))
        {
            handler->SendErrorMessage("The Obsidian Sentinel is not in combat: pull him first.");
            return false;
        }
        ai->DoAction(action);
        handler->PSendSysMessage("sentinel {}: fired. {}", what, ai->DescribeState());
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return UldamanTest::ShowBossInfo(handler, NPC_OBSIDIAN_SENTINEL, BOSS_OBSIDIAN_SENTINEL);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_obsidian_sentinel_rework* ai = SentinelAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("sentinel: {}", ai->DescribeState());
        return true;
    }

    bool HandleNext(ChatHandler* handler) { return Fire(handler, ACTION_TEST_NEXT, "next"); }
    bool HandleDestruction(ChatHandler* handler) { return Fire(handler, ACTION_TEST_DESTRUCTION, "destruction"); }
    bool HandlePreservation(ChatHandler* handler) { return Fire(handler, ACTION_TEST_PRESERVATION, "preservation"); }
    bool HandleExcavation(ChatHandler* handler) { return Fire(handler, ACTION_TEST_EXCAVATION, "excavation"); }
    bool HandleSlam(ChatHandler* handler) { return Fire(handler, ACTION_TEST_SLAM, "slam"); }
    bool HandleSplinter(ChatHandler* handler) { return Fire(handler, ACTION_TEST_SPLINTER, "splinter"); }
    bool HandleLance(ChatHandler* handler) { return Fire(handler, ACTION_TEST_LANCE, "lance"); }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",         HandleInfo,         SEC_GAMEMASTER, Console::No },
            { "state",        HandleState,        SEC_GAMEMASTER, Console::No },
            { "next",         HandleNext,         SEC_GAMEMASTER, Console::No },
            { "destruction",  HandleDestruction,  SEC_GAMEMASTER, Console::No },
            { "preservation", HandlePreservation, SEC_GAMEMASTER, Console::No },
            { "excavation",   HandleExcavation,   SEC_GAMEMASTER, Console::No },
            { "slam",         HandleSlam,         SEC_GAMEMASTER, Console::No },
            { "splinter",     HandleSplinter,     SEC_GAMEMASTER, Console::No },
            { "lance",        HandleLance,        SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_obsidian_sentinel_rework()
{
    if (kBound)
    {
        RegisterDungeonReworkCreatureAI(boss_obsidian_sentinel_rework, UldamanRework::kInstanceScriptName);
        RegisterDungeonReworkCreatureAI(npc_uldaman_obsidian_shard, UldamanRework::kInstanceScriptName);
        RegisterDungeonReworkCreatureAI(npc_uldaman_reforging_shard, UldamanRework::kInstanceScriptName);
    }
    UldamanTest::RegisterBoss("sentinel", TestCommands());
}
