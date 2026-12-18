/*
 * mod-dungeon-bosses, Maraudon D9: Princess Theradras (12201), Pristine's end boss, normal (48) and heroic (60). Build
 * spec docs/dungeons/maraudon-rework.md "Princess Theradras" (S:1600-1883, Build spec 1832), decisions 35-37, ruling 8;
 * handoff sections 3.5 D9 digest, 3.6, 3.8 (NAVMESH 5.9), 3.9 (G1 row 9), 3.11 (P1 BarLatch, P2 floor filter, P6
 * Roamers, P9 FollowThenLand) and section 10 (#5, #7 B, #24 B). Bound by apps/dbc-tools
 * source/npcs/maraudon/princess_theradras.py (immunity 1980: her stock -326 less ROOT, so Zaetar's root lands; her
 * spells, the bonds 302092-302094, the Dust Devil 302095); numbers and rules in TheradrasLogic.h
 * (tests/mara_theradras_test.cpp). Her stock SmartAI rows 0-3 go in rev_princess_theradras_maraudon.sql (row 4, the
 * death summon of Zaetar's Spirit, stays: inert under the C++, the instance summons him at her DONE).
 *
 *   Bonds       three pillars 20 yd from Zaetar's Remains (GO 301600) at bearings 0, 120, 240 (Stone, Dust, Sight;
 *               section 10 #24 B), summoned by her AI (adopted when they already stand), chained to her (a channel
 *               cast again every 2 s when it dropped). Each holds a power while it stands. A Boulder landing within
 *               7.5 yd of a pillar cracks it: 2 cracks break one (heroic 3); on normal the last standing bond holds. A
 *               broken bond shows the stump; its power ends for good (a running storm stops now) and she gains a
 *               Grief stack. Her death leaves stumps for 60 s; a reset restores whole pillars.
 *   Boulder     from 8 s, every 12 s: 1 + broken bonds marks (at most 4, at most the players), the tank included, the
 *               crusted player never. The emote, a stone over the head and a 6 yd circle that follows the carrier for
 *               4 s (tag 1360, pct 0), then locks where they stand: the throw flies, the circle lands 1.5 s later:
 *               40% (heroic 80%) and a 2 s stun (the stand-in for Weakened), the carrier too; the crusted player is
 *               spared and freed. Every landing shakes 3% (heroic 6%) to everyone. The bots' drop spot: the bond the
 *               group wants (AssignCarriers: a bond a human cracked first, then Stone, Dust, Sight) and the crusted
 *               ally (DropSpotRule::PreferUnit, section 10 #7 B). A lock off its goal logs `boulder-off-bond` (1361).
 *   Stoneskin   Stone standing: damage taken -30% (heroic 40/55/70% by the broken bonds), reasserted every second.
 *   Dust Field  Dust standing: from 15 s, every 30 s: the 2 s bar, then 8 s rooted in a storm. Inside the inner
 *               circle (20 yd; heroic 20/30/40) 6% (heroic 12%) a second (a lasting registry circle on her, tag 1363)
 *               and a 10 yd throw every 2 s (cut to the platform's dry floor, rule 133); outside it 2% (heroic
 *               4/6/8%) a second.
 *   Gaze        Sight standing: from 16 s, every 20 s: the emote and the bar (2 s; heroic 2/1.5/1 s, the warning
 *               never under 1.5 s), then everyone within 40 yd facing her takes 30% (heroic 60/80/90%) and a 2 s fear
 *               (tag 1364). Held up to 3 s so it never ends in the 3 s before a Boulder lands.
 *   Grief       a stack a broken bond: +20% (heroic +25%) damage and attack speed (two at most on normal). Heroic:
 *               once all three are broken, one more every 10 s (RB-121 ceiling 40, logged).
 *   Unbound     heroic, a broken bond's power turns loose: Stone: from 10 s after the break, every 20 s, Stone Crust on
 *               a random player (half speed and haste, 15 s; a 3 yd Decoy ring, tag 1366); a Boulder landing on them
 *               frees them; else at 13 s a 10 yd circle on them shows (tag 1367: 30%, Weakened) and at 15 s they take
 *               80%. Dust: each Dust Field slot forms a dust devil 10 yd from her that roams the platform at 3 yd/s
 *               (a 5 yd circle: 20%, Weakened and a 10 yd throw, tag 1365; ceiling 12, logged). Sight: each Gaze
 *               slot the stump glows 2 s and gazes (60%, the fear; tag 1368).
 *
 * Every timer runs on the AI's own clock (TheradrasLogic.h NextBeat). Cleanup (a reset, an evade, her death) takes
 * back every shape, bar, aura, devil and crust; the bonds go whole again (her death: stumps). Every firing logs one
 * INFO line "maraudon-build theradras <mechanic> ..." (LogFiring); `.dbtest mara theradras <sub>` fires one or prints
 * the fight (state).
 *
 * Mirrored stock code (AGENTS.md credit rule): none. Her stock SmartAI's Thrash (8876, row 0) and her stock spell
 * cadences are kept as data; the Boulder, Dust Field and Repulsive Gaze are new spells in her slice.
 *
 *   slot      SLOT_THERADRAS (7); ScriptName boss_princess_theradras_rework
 *   numbers   MaraudonRework::Health::kTheradras (section 3.6); the hard mode's Health::kMother is D9H's (OnEngage)
 *   notes     her stock spawn 55342 is kept (section 10 #24 B; the S0 rev drops path 553420). The instance summons
 *             Zaetar's Spirit 12238 at her DONE: D9 never summons it. The hard mode is TheradrasFight.h's package
 *             (D9H): D9 calls its hooks and offers it the fight calls below.
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitBarLatch.h"
#include "DungeonKitFields.h"
#include "DungeonKitRingLogic.h"
#include "DungeonKitRoamers.h"
#include "InstanceScript.h"
#include "MaraudonRework.h"
#include "MaraudonShared.h"
#include "MaraudonTestCommand.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "ScriptedCreature.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "TheradrasFight.h"
#include "TheradrasLogic.h"
#include "ThreatManager.h"
#include <algorithm>
#include <array>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace Acore::ChatCommands;
using namespace MaraudonRework;
using namespace Theradras;
using Theradras::kKey;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;
using DungeonKit::IsHeroicMap;

namespace
{
    Milliseconds Ms(uint64 ms)
    {
        return Milliseconds(ms);
    }

    Vec2 PlaneAt(Position const& p)
    {
        return { p.GetPositionX(), p.GetPositionY() };
    }

    // A player the fight acts on: in the world, alive, not a game master.
    bool CountsAsPlayer(Player const* player)
    {
        return player && player->IsInWorld() && player->IsAlive() && !player->IsGameMaster();
    }

    bool IsOwnUnit(uint32 entry)
    {
        return entry == NPC_BOND_STONE || entry == NPC_BOND_DUST || entry == NPC_BOND_SIGHT || entry == NPC_DUST_DEVIL;
    }

    // The bars (rule 86, P1): none is kickable (the kick table: none for Theradras).
    constexpr DungeonKit::BarSpec kDustBar{ .spell = SPELL_DUST_FIELD, .tag = TAG_BAR_DUST, .name = "dust-field",
        .kickable = false };

    DungeonKit::BarSpec GazeBar(uint32 castMs)
    {
        return { .spell = GazeBarSpell(castMs), .tag = TAG_BAR_GAZE, .name = "gaze", .kickable = false };
    }

    std::optional<Bond> ParseBond(std::string const& name)
    {
        for (Bond b : kBondOrder)
            if (name == BondName(b))
                return b;
        return std::nullopt;
    }
}

struct boss_princess_theradras_rework : public BossAI, public TheradrasRework::TheradrasFight
{
    explicit boss_princess_theradras_rework(Creature* creature)
        : BossAI(creature, SLOT_THERADRAS), _arena(ArenaFor(SLOT_THERADRAS), LeashOptions(kKey)),
        _platform(PlatformArena()), _bounds(BoundsOf(_platform))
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
        {
            me->SetFullHealth();    // rule 47 (RB-71)
            ApplyThrash();
        }
    }

    void JustEngagedWith(Unit* who) override
    {
        BossAI::JustEngagedWith(who);
        if (!me->IsEngaged())
            return;     // BossAI evaded

        Cleanup();      // a `.dbtest` firing out of combat may have left something behind
        _fightMs = 0;
        _heroic = IsHeroicMap(me);
        _numbers = NumbersFor(_heroic);     // before the package's OnEngage (TheradrasFight.h Numbers)
        BossMechanics::EncounterOptions options;
        options.bossStateId = SLOT_THERADRAS;
        Mechanic::BeginEncounter(me, options);
        _arena.Engage(me);
        EnsureBonds();
        ConfigureDevils();
        ApplyThrash();
        _boulderDue = Tune::kBoulderFirstMs;
        _dustDue = Tune::kDustFirstMs;
        _gazeDue = Tune::kGazeFirstMs;
        _upkeepDue = 0;
        _engaged = true;
        Talk(YELL_AGGRO);
        // The hard mode (section 3.7): the instance decided at the slot's IN_PROGRESS (inside BossAI's engage).
        _hardMode = instance && instance->GetData(DATA_HARD_MODE_PULL) != 0;
        if (_hardMode)
        {
            _package = TheradrasRework::CreateMotherOfTheCentaur(*this);
            if (_package)
                _package->OnEngage(*this);
            else
                DungeonKit::LogMechanic(kLogDungeon, kKey, "mother", "no-package");
        }
        RefreshDescriptors();
        Upkeep();
        OnBossPull(me, kKey, _hardMode);
        Mechanic::NoteNextCastIn(me, SPELL_DUST_FIELD, Ms(_dustDue));
        Log("engage", Acore::StringFormat("by={} heroic={} hardmode={} players={} cracks_to_break={}",
            who ? who->GetName() : "none", _heroic ? 1 : 0, _hardMode ? 1 : 0, FightPlayers().size(),
            _numbers.cracksToBreak));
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
        LogFiring(me, kKey, "death", uint32(_fightMs), Acore::StringFormat("killer={} hardmode={} broken={} grief={} "
            "boulders={} marks={} cracks={} storms={} gazes={} crusts={} freed={} burst={} devils={} stump_gazes={}",
            killer ? killer->GetName() : "none", _hardMode ? 1 : 0, Theradras::BrokenCount(_bonds), GriefStacks(),
            _boulders, _marks, _cracks, _storms, _gazes, _crusts, _crustsFreed, _crustsBurst, _devilsMade,
            _stumpGazes));
        Cleanup(true);
        BossAI::JustDied(killer);
    }

    // The bonds and the devils are hers alone: BossAI's summon list would despawn them at its reset and death (the
    // stumps stand 60 s after her death) and pull them into combat.
    void JustSummoned(Creature* summon) override
    {
        if (summon && IsOwnUnit(summon->GetEntry()))
            return;
        BossAI::JustSummoned(summon);
    }

    void OnSpellCast(SpellInfo const* spell) override
    {
        BossAI::OnSpellCast(spell);
        if (auto r = _bars.OnSpellCast(me, spell))
            OnBarEnded(*r);
    }

    void OnSpellFailed(SpellInfo const* spell) override
    {
        BossAI::OnSpellFailed(spell);
        if (auto r = _bars.OnSpellFailed(me, spell))
            OnBarEnded(*r);
    }

    void UpdateAI(uint32 diff) override
    {
        MaraudonRework::NoAssist(me);       // rule 29, LESSONS L1: every tick, before UpdateVictim
        Housekeeping(diff);                 // the bonds and their chains, in and out of combat
        if (!UpdateVictim())
            return;
        _fightMs += diff;
        if (!_arena.Update(me, diff))
            return;     // off the arena, or nobody on it for 10 s: evading
        if (!_engaged)
            return;

        if (auto r = _bars.Check(me))       // every tick, before the gate (rule 86)
            OnBarEnded(*r);

        if (_fightMs >= _upkeepDue)
            Upkeep();
        UpdateStorm();
        UpdateGazeBar();
        UpdateCrust();
        _devils.Update(me, diff);
        if (_fightMs >= _boulderDue)
            BoulderBeat();
        if (_crustDue && _fightMs >= _crustDue)
            CrustBeat();
        if (_package)
            _package->OnUpdate(*this, diff);

        if (_bars.Busy(me))
            return;
        if (_fightMs >= _dustDue && !_gazeBarPending)
            DustBeat();
        if (!_bars.Busy(me) && _fightMs >= _gazeDue)
            GazeBeat(false);
        if (!_bars.Busy(me))
            DoMeleeAttackIfReady();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // TheradrasFight (TheradrasFight.h): what D9 offers the hard mode package
    // ----------------------------------------------------------------------------------------------------------------
    Creature* Boss() override { return me; }
    InstanceScript* Instance() override { return instance; }
    bool Heroic() const override { return DungeonKit::IsHeroicMap(me); }
    bool HardMode() const override { return _hardMode; }
    uint64 ClockMs() const override { return _fightMs; }
    DungeonKit::ArenaGuard* Guard() override { return &_arena; }
    bool Live() const { return me->IsAlive() && me->IsInCombat(); }

    Creature* Summon(uint32 entry, Position const& at, uint32 despawnMs, bool zoneInCombat) override
    {
        Creature* summon = me->SummonCreature(entry, at, despawnMs ? TEMPSUMMON_TIMED_DESPAWN
            : TEMPSUMMON_MANUAL_DESPAWN, despawnMs);
        if (!summon)
            return nullptr;
        _summons.Add(summon);
        if (zoneInCombat)
            summon->SetInCombatWithZone();
        return summon;
    }

    void Track(BossMechanics::MechanicHandle handle) override
    {
        if (handle)
            _handles.push_back(handle);
    }

    void Log(char const* mechanic, std::string const& detail) override
    {
        LogFiring(me, kKey, mechanic, uint32(_fightMs), detail);
    }

    // The players on her threat list the fight acts on (boss AoEs hit only in-combat enemies).
    std::vector<Player*> FightPlayers() override
    {
        std::vector<Player*> out;
        for (ThreatReference const* ref : me->GetThreatMgr().GetUnsortedThreatList())
        {
            Unit* unit = ref->GetVictim();
            Player* player = unit ? unit->ToPlayer() : nullptr;
            if (CountsAsPlayer(player) && player->IsInMap(me))
                out.push_back(player);
        }
        return out;
    }

    Theradras::Numbers& Numbers() override { return _numbers; }

    uint32 RefFlatOn(Unit const* target, float pct) override
    {
        return DungeonKit::RefFlatOn(me, target, pct);
    }

    void Say(uint8 group, WorldObject const* target) override
    {
        Talk(group, target);
    }

    Bonds const& BondStates() const override { return _bonds; }
    uint32 BrokenCount() const override { return Theradras::BrokenCount(_bonds); }

    uint32 GriefStacks() const override
    {
        return DungeonKit::Stacks(me, SPELL_GRIEF) + DungeonKit::Stacks(me, SPELL_GRIEF_HEROIC);
    }

    Creature* BondUnit(Bond bond) override
    {
        ObjectGuid const guid = _bondGuids[Index(bond)];
        return guid.IsEmpty() ? nullptr : ObjectAccessor::GetCreature(*me, guid);
    }

    void ShatterAll(char const* why) override
    {
        uint32 broke = 0;
        for (Bond b : kBondOrder)
            if (!_bonds[Index(b)].broken)
            {
                BreakBond(b, why, false);
                ++broke;
            }
        Log("shatter", Acore::StringFormat("why={} broke={} grief={}", why ? why : "-", broke, GriefStacks()));
    }

    void RefreshDescriptors() override
    {
        BossMechanics::Descriptor d;        // no kick, no dispel (the kick and dispel table: none for her)
        if (_package)
            _package->DescribeExtra(*this, d);
        Mechanic::Describe(me, d);
    }

    BossMechanics::SpotBounds Bounds() const override { return _bounds; }

    // ----------------------------------------------------------------------------------------------------------------
    // `.dbtest mara theradras` entry points (the numbers are the map's difficulty)
    // ----------------------------------------------------------------------------------------------------------------

    enum class TestMechanic : uint8
    {
        Boulder,
        Dust,
        Gaze,
        Crack,
        Break,
        Crust,
        Devil,
    };

    // An empty string when fired; otherwise why not. `who` is the GM's selected player (or the GM); `arg` a bond name
    // (stone, dust, sight; `break` also takes all).
    std::string TestFire(TestMechanic mechanic, Player* who, std::string const& arg)
    {
        if (!_engaged || !me->IsEngaged())
            return "Theradras must be in combat (the picks read her threat list, the mechanics her encounter).";
        switch (mechanic)
        {
            case TestMechanic::Boulder:
            {
                std::vector<Player*> carriers;
                if (CountsAsPlayer(who))
                    carriers.push_back(who);
                else
                    carriers = PickCarriers();
                if (carriers.empty())
                    return "Nobody to carry a Boulder.";
                ThrowBoulders(carriers, "gm");
                break;
            }
            case TestMechanic::Dust:
                if (_bars.Busy(me) || _gazeBarPending)
                    return "She is casting already.";
                DustBeat();
                break;
            case TestMechanic::Gaze:
                if (_bars.Busy(me) || _gazeBarPending)
                    return "She is casting already.";
                GazeBeat(true);
                break;
            case TestMechanic::Crack:
            {
                std::optional<Bond> const b = ParseBond(arg);
                if (!b)
                    return "Name a bond: stone, dust or sight.";
                if (!Crackable(_bonds, _numbers, *b))
                    return "That bond cannot be cracked now (broken, the last one on normal, or cracking is off).";
                Crack(*b, "gm");
                break;
            }
            case TestMechanic::Break:
            {
                if (arg == "all")
                {
                    ShatterAll("gm");
                    break;
                }
                std::optional<Bond> const b = ParseBond(arg);
                if (!b)
                    return "Name a bond: stone, dust, sight or all.";
                if (_bonds[Index(*b)].broken)
                    return "That bond is broken already.";
                BreakBond(*b, "gm", true);
                break;
            }
            case TestMechanic::Crust:
                if (!_numbers.unbound)
                    return "Stone Crust is heroic only (Unbound).";
                if (!_crusted.IsEmpty())
                    return "A crust is up already.";
                if (!CrustOn(CountsAsPlayer(who) ? who : RandomPlayer(me), "gm"))
                    return "Nobody to crust.";
                break;
            case TestMechanic::Devil:
                if (!_numbers.unbound)
                    return "Dust devils are heroic only (Unbound).";
                if (!SpawnDevil("gm"))
                    return "The devil was refused (the ceiling, or the summon).";
                break;
        }
        return {};
    }

    bool HeroicNumbers() const { return _heroic; }

    std::string TestState()
    {
        std::string bonds;
        for (Bond b : kBondOrder)
        {
            BondState const& s = _bonds[Index(b)];
            bonds += Acore::StringFormat(" {}={}/{}{}{}", BondName(b), s.cracks, _numbers.cracksToBreak,
                s.broken ? " broken" : "", BondUnit(b) ? "" : " (no unit)");
        }
        return Acore::StringFormat("t={}s heroic={} hardmode={} hp={:.1f} bonds:{} grief={} stoneskin={:.0f}% "
            "storm={} devils={} crust={} boulders={} cracks={} storms={} gazes={} next: boulder {} ms, dust {} ms, "
            "gaze {} ms, crust {} ms", _fightMs / 1000, _heroic ? 1 : 0, _hardMode ? 1 : 0, me->GetHealthPct(), bonds,
            GriefStacks(), _bonds[Index(Bond::Stone)].broken ? 0.f : StoneskinPct(_bonds, _numbers),
            _stormActive ? 1 : 0, _devils.Size(), _crusted.IsEmpty() ? 0 : 1, _boulders, _cracks, _storms, _gazes,
            Until(_boulderDue), Until(_dustDue), Until(_gazeDue), _crustDue ? Until(_crustDue) : 0);
    }

    static boss_princess_theradras_rework* AIOf(Unit* unit)
    {
        Creature* boss = unit ? unit->ToCreature() : nullptr;
        if (!boss || !boss->IsAIEnabled)
            return nullptr;
        return dynamic_cast<boss_princess_theradras_rework*>(boss->AI());
    }

private:
    struct Tracked
    {
        MechanicHandle handle;
        uint64 untilMs = 0;
    };

    void Note(char const* what, std::string const& detail = {}) const
    {
        LogFiring(me, kKey, what, uint32(_fightMs), detail);
    }

    uint64 Until(uint64 due) const
    {
        return due > _fightMs ? due - _fightMs : 0;
    }

    void Track(MechanicHandle handle, uint64 lifeMs)
    {
        if (!handle)
            return;
        std::erase_if(_live, [this](Tracked const& t) { return t.untilMs < _fightMs; });
        _live.push_back({ handle, _fightMs + lifeMs + 1000 });
    }

    template <typename Fn>
    std::function<void(BossMechanics::ResolveResult const&)> OnTheradras(Fn fn)
    {
        Map* map = me->GetMap();
        ObjectGuid const guid = me->GetGUID();
        return [map, guid, fn](BossMechanics::ResolveResult const& result)
        {
            Creature* boss = map ? map->GetCreature(guid) : nullptr;
            if (boss_princess_theradras_rework* ai = AIOf(boss))
                fn(*ai, result);
        };
    }

    // The dry platform's floor filter (rule 133): every throw landing and spawn spot.
    FloorFilter PlatformFilter() const
    {
        FloorFilter filter = FloorFilterFor(SLOT_THERADRAS, kRemains.z);
        filter.room = _platform;
        return filter;
    }

    static BossMechanics::Eligibility NotCrusted()
    {
        BossMechanics::Eligibility e;
        e.excludeAuras = { SPELL_STONE_CRUST };
        return e;
    }

    void ApplyThrash()
    {
        if (me->IsAlive() && !me->HasAura(SPELL_STOCK_THRASH))
            me->CastSpell(me, SPELL_STOCK_THRASH, true);
    }

    // `player` thrown up to `wantYd` from `from`, cut to the platform's dry floor (rule 133). False: no throw.
    bool Throw(Player* player, Vec2 from, float wantYd, char const* what)
    {
        if (!CountsAsPlayer(player))
            return false;
        FloorFilter const filter = PlatformFilter();
        float const yd = ThrowYd(from, DungeonKit::PlaneOf(player), wantYd, [this, &filter](Vec2 v)
        {
            return FloorAt(me, filter, v).has_value();
        });
        if (yd < 1.f)
        {
            Note("throw-held", Acore::StringFormat("what={} who={} (no dry floor that way)", what, player->GetName()));
            return false;
        }
        player->KnockbackFrom(from.x, from.y, DungeonKit::PushSpeedXY(yd, Tune::kKnockSpeedZ), Tune::kKnockSpeedZ);
        return true;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The bonds
    // ----------------------------------------------------------------------------------------------------------------

    void Housekeeping(uint32 diff)
    {
        _idleMs += diff;
        if (_idleMs < _chainDue)
            return;
        _chainDue = _idleMs + Tune::kChainRefreshMs;
        if (!me->IsAlive() || !me->IsInWorld())
            return;
        EnsureBonds();
        RefreshChains();
    }

    // Every bond's pillar stands: the one already known, one standing nearby (a reloaded AI adopts it), else a new one
    // at its spot on the floor (z from the floor filter; the Remains' z when the floor is not found).
    void EnsureBonds()
    {
        if (!me->IsAlive() || !me->IsInWorld())
            return;
        FloorFilter const filter = PlatformFilter();
        for (Bond b : kBondOrder)
        {
            Creature* unit = BondUnit(b);
            if (unit && unit->IsAlive())
                continue;
            unit = me->FindNearestCreature(BondEntry(b), 100.f, true);
            if (!unit)
            {
                Vec2 const spot = BondSpot(b);
                std::optional<Position> const floor = FloorAt(me, filter, spot);
                float const z = floor ? floor->GetPositionZ() : kRemains.z;
                float const o = DungeonKit::BearingTo(spot, kRemains.XY());
                unit = me->SummonCreature(BondEntry(b), Position(spot.x, spot.y, z, o), TEMPSUMMON_MANUAL_DESPAWN);
                if (!unit)
                {
                    Note("bond-refused", Acore::StringFormat("bond={} (the summon was refused)", BondName(b)));
                    continue;
                }
                Note("bond-spawn", Acore::StringFormat("bond={} at=({:.1f}, {:.1f}, {:.1f}) floor={}", BondName(b),
                    spot.x, spot.y, z, floor ? 1 : 0));
            }
            _bondGuids[Index(b)] = unit->GetGUID();
            ShowBond(unit, _bonds[Index(b)].broken);
        }
    }

    static void ShowBond(Creature* unit, bool broken)
    {
        if (!unit)
            return;
        uint32 const display = broken ? kVisualStumpDisplay : unit->GetNativeDisplayId();
        if (unit->GetDisplayId() != display)
            unit->SetDisplayId(display);
        if (broken)
            unit->InterruptNonMeleeSpells(true);
    }

    // A standing bond's chain to her: the channel, cast again whenever it is not running.
    void RefreshChains()
    {
        for (Bond b : kBondOrder)
        {
            if (_bonds[Index(b)].broken)
                continue;
            Creature* unit = BondUnit(b);
            if (!unit || !unit->IsAlive() || unit->GetCurrentSpell(CURRENT_CHANNELED_SPELL))
                continue;
            unit->CastSpell(me, SPELL_BOND_CHAIN, true);
        }
    }

    // A reset: every pillar whole, no cracks. Her death: stumps that stand 60 s.
    void RestoreBonds(bool died)
    {
        _bonds = {};
        if (!me->IsInWorld())
            return;
        for (Bond b : kBondOrder)
        {
            Creature* unit = BondUnit(b);
            if (!unit)
                continue;
            ShowBond(unit, died);
            if (died)
            {
                unit->DespawnOrUnsummon(Ms(Tune::kBondDespawnMs));
                _bondGuids[Index(b)].Clear();
            }
        }
        if (!died)
            _chainDue = _idleMs;    // the chains come back on the next tick
    }

    void Crack(Bond b, char const* why)
    {
        BondState& s = _bonds[Index(b)];
        ++s.cracks;
        ++_cracks;
        bool const breaks = s.cracks >= _numbers.cracksToBreak;
        Note("crack", Acore::StringFormat("bond={} cracks={}/{} why={} breaks={}", BondName(b), s.cracks,
            _numbers.cracksToBreak, why, breaks ? 1 : 0));
        if (breaks)
        {
            BreakBond(b, why, true);
            return;
        }
        if (Creature* unit = BondUnit(b))
            unit->CastSpell(unit, SPELL_BOND_BREAK, true);     // the crack's flash (the stump comes at the break)
    }

    // A bond breaks: its power ends for good, a Grief stack (Upkeep), heroic Unbound starts, the yell.
    void BreakBond(Bond b, char const* why, bool yell)
    {
        BondState& s = _bonds[Index(b)];
        if (s.broken)
            return;
        s.broken = true;
        s.brokenAtMs = std::max<uint64>(_fightMs, 1);
        if (Creature* unit = BondUnit(b))
        {
            ShowBond(unit, true);
            unit->CastSpell(unit, SPELL_BOND_BREAK, true);
        }
        switch (b)
        {
            case Bond::Stone:
                me->RemoveAurasDueToSpell(SPELL_STONESKIN);
                if (_numbers.unbound)
                    _crustDue = _fightMs + Tune::kCrustFirstMs;
                break;
            case Bond::Dust:
                StopStorm("bond-broken");
                break;
            case Bond::Sight:
                StopGaze("bond-broken");
                break;
        }
        uint32 const broken = Theradras::BrokenCount(_bonds);
        if (yell)
            Talk(broken == kBondCount && _heroic ? YELL_LAST_BOND : YELL_BOND_BREAKS);
        Upkeep();
        RefreshDescriptors();
        Note("bond-break", Acore::StringFormat("bond={} why={} broken={} grief={} unbound={} tag={}", BondName(b), why,
            broken, GriefStacks(), _numbers.unbound ? 1 : 0, uint32(TAG_GRIEF)));
    }

    // Rule 25, every second: Stoneskin at its column while Stone stands, Grief at its count (the heroic clock).
    void Upkeep()
    {
        _upkeepDue = _fightMs + Tune::kUpkeepMs;
        if (!me->IsAlive())
            return;
        if (!_bonds[Index(Bond::Stone)].broken)
        {
            int32 const bp0 = -int32(StoneskinPct(_bonds, _numbers));
            AuraEffect const* effect = me->GetAuraEffect(SPELL_STONESKIN, EFFECT_0);
            if (!effect || effect->GetAmount() != bp0)
            {
                me->RemoveAurasDueToSpell(SPELL_STONESKIN);
                me->CastCustomSpell(me, SPELL_STONESKIN, &bp0, nullptr, nullptr, true);
            }
        }
        else if (me->HasAura(SPELL_STONESKIN))
            me->RemoveAurasDueToSpell(SPELL_STONESKIN);

        uint32 const want = GriefAt(_bonds, _numbers, _fightMs);
        uint32 const spell = _numbers.griefPct > 20.f ? SPELL_GRIEF_HEROIC : SPELL_GRIEF;
        uint32 const other = spell == SPELL_GRIEF ? SPELL_GRIEF_HEROIC : SPELL_GRIEF;
        if (me->HasAura(other))
            me->RemoveAurasDueToSpell(other);
        uint32 const have = DungeonKit::Stacks(me, spell);
        if (have != want)
            DungeonKit::AddStacks(me, spell, int32(want) - int32(have), me, 0);
        if (want > Theradras::BrokenCount(_bonds) && want > have)
        {
            Note("grief-clock", Acore::StringFormat("stacks={} damage=+{:.0f}% tag={}", want,
                float(want) * _numbers.griefPct, uint32(TAG_GRIEF)));
            if (want >= _numbers.griefCeiling && !_griefCeilingLogged)
            {
                _griefCeilingLogged = true;
                Note("grief-ceiling", Acore::StringFormat("stacks={} (RB-121 ceiling; no more stacks)", want));
            }
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Boulder
    // ----------------------------------------------------------------------------------------------------------------

    std::vector<Player*> PickCarriers()
    {
        uint32 const marks = MarksPerBoulder(_bonds, uint32(FightPlayers().size()));
        if (!marks)
            return {};
        DungeonKit::PickRule rule = RandomPlayerRule();
        rule.nonTank = false;                               // rule 93: the tank included
        if (!_crusted.IsEmpty())
            rule.exclude.push_back(_crusted.GetRawValue()); // the crusted player waits for a Boulder, never carries
        return DungeonKit::PickPlayers(me, rule, marks);
    }

    void BoulderBeat()
    {
        std::vector<Player*> const carriers = PickCarriers();
        if (carriers.empty())
        {
            Note("boulder-none", "nobody to carry a Boulder (again in 1 s)");
            _boulderDue = _fightMs + Tune::kRetryMs;
            return;
        }
        _boulderDue = NextBeat(_boulderDue, _fightMs, Tune::kBoulderEveryMs);
        ThrowBoulders(carriers, "beat");
    }

    void ThrowBoulders(std::vector<Player*> const& carriers, char const* why)
    {
        uint32 const n = uint32(carriers.size());
        Player* crusted = _crusted.IsEmpty() ? nullptr : ObjectAccessor::GetPlayer(*me, _crusted);
        // The crusted ally takes the first carrier when there are two or more (BM-MA1 F87); one carrier gets both.
        bool const crustFirst = crusted && n >= 2;
        std::vector<std::optional<Bond>> goals = AssignCarriers(_bonds, _numbers, crustFirst ? n - 1 : n);
        if (crustFirst)
            goals.insert(goals.begin(), std::nullopt);
        std::string names;
        for (uint32 i = 0; i < n; ++i)
        {
            Player* carrier = carriers[i];
            bool const toCrust = crusted && (!crustFirst || i == 0);
            CarryBoulder(carrier, goals[i], toCrust ? crusted : nullptr);
            names += Acore::StringFormat(" {}->{}{}", carrier->GetName(), goals[i] ? BondName(*goals[i]) : "-",
                toCrust ? "+crust" : "");
        }
        ++_boulders;
        _marks += n;
        Note("boulder", Acore::StringFormat("why={} marks={} broken={} carriers:{}", why, n,
            Theradras::BrokenCount(_bonds), names));
    }

    void CarryBoulder(Player* carrier, std::optional<Bond> goal, Player* crusted)
    {
        Talk(EMOTE_BOULDER, carrier);
        me->CastSpell(carrier, SPELL_BOULDER_MARK, true);
        DungeonKit::ImpactSpec impact;
        impact.pct = 0.f;           // the carry is a job; the landing below is the hit
        impact.weakened = false;
        impact.tag = TAG_BOULDER;
        Map* map = me->GetMap();
        ObjectGuid const bossGuid = me->GetGUID();
        ObjectGuid const carrierGuid = carrier->GetGUID();
        MechanicRef mark = DungeonKit::FollowThenLand(me, carrier, Tune::kBoulderYd, Ms(Tune::kBoulderCarryMs), impact,
            [map, bossGuid, carrierGuid, goal](Creature* /*owner*/, Position const& spot,
                BossMechanics::ResolveResult const&)
            {
                Creature* boss = map ? map->GetCreature(bossGuid) : nullptr;
                if (boss_princess_theradras_rework* ai = AIOf(boss))
                    ai->BoulderLocked(spot, carrierGuid, goal);
            });
        if (!mark.IsValid())
        {
            Note("boulder-refused", Acore::StringFormat("carrier={} (the registry refused the mark)",
                carrier->GetName()));
            return;
        }
        BossMechanics::DropSpotRule rule;
        if (goal)
        {
            Creature* unit = BondUnit(*goal);
            Vec2 const foot = BondSpot(*goal);
            rule.Prefer(unit ? unit->GetPosition() : Position(foot.x, foot.y, kRemains.z), Tune::kBondPreferYd);
        }
        if (crusted)
            rule.PreferUnit(crusted->GetGUID(), Tune::kCrustPreferYd);
        rule.Within(Bounds());
        mark.DropSpot(rule).Eligible(NotCrusted()).Within(Bounds());
        Track(mark.Handle(), Tune::kBoulderCarryMs);
        _landings.push_back(_fightMs + Tune::kBoulderCarryMs + Tune::kBoulderFallMs);
    }

    // The mark locked where the carrier stands: the throw flies and the 6 yd circle lands 1.5 s later.
    void BoulderLocked(Position const& spot, ObjectGuid carrierGuid, std::optional<Bond> goal)
    {
        if (!_engaged)
            return;
        FloorFilter const filter = PlatformFilter();
        Position at = spot;
        if (std::optional<Position> cell = FloorAt(me, filter, PlaneAt(spot)))
            at = *cell;
        me->CastSpell(at.GetPositionX(), at.GetPositionY(), at.GetPositionZ(), SPELL_BOULDER_LOOK, true);

        float const pct = _numbers.boulderPct;
        MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(at), Tune::kBoulderYd, Ms(Tune::kBoulderFallMs));
        if (ref.IsValid())
        {
            // The stun rider stands in for Weakened (S:1646): no Weakened on top.
            ref.Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_NORMAL).Spell(SPELL_BOULDER_HIT)
                .Rider(SPELL_BOULDER_STUN).Eligible(NotCrusted()).Within(Bounds()).Tag(TAG_BOULDER);
            ref.OnResolve(OnTheradras([at](boss_princess_theradras_rework& ai,
                BossMechanics::ResolveResult const& result)
            {
                ai.BoulderLands(at, result);
            }));
            Track(ref.Handle(), Tune::kBoulderFallMs);
        }
        else
            Note("boulder-land-refused", "the registry refused the landing circle (no crack, no shake)");

        Player* carrier = ObjectAccessor::GetPlayer(*me, carrierGuid);
        float goalYd = -1.f;
        if (goal)
        {
            Creature* unit = BondUnit(*goal);
            Vec2 const foot = unit ? DungeonKit::PlaneOf(unit) : BondSpot(*goal);
            goalYd = DungeonKit::Distance(PlaneAt(at), foot);
            if (goalYd > Tune::kBoulderYd + Tune::kBondHitPadYd)
                Note("boulder-off-bond", Acore::StringFormat("tag={} carrier={} goal={} yd={:.1f}",
                    uint32(TAG_BOULDER_JUDGE), carrier ? carrier->GetName() : "gone", BondName(*goal), goalYd));
        }
        Note("boulder-lock", Acore::StringFormat("at=({:.1f}, {:.1f}, {:.1f}) carrier={} goal={} yd={:.1f}",
            at.GetPositionX(), at.GetPositionY(), at.GetPositionZ(), carrier ? carrier->GetName() : "gone",
            goal ? BondName(*goal) : "-", goalYd));
    }

    // The landing: every crackable bond inside is cracked, the crusted ally inside is freed, the shake on everyone.
    void BoulderLands(Position const& at, BossMechanics::ResolveResult const& result)
    {
        if (!_engaged)
            return;
        Vec2 const p = PlaneAt(at);
        std::string cracked;
        for (Bond b : kBondOrder)
        {
            if (!Crackable(_bonds, _numbers, b))
                continue;
            Creature* unit = BondUnit(b);
            Vec2 const foot = unit ? DungeonKit::PlaneOf(unit) : BondSpot(b);
            if (DungeonKit::Distance(p, foot) > Tune::kBoulderYd + Tune::kBondHitPadYd)
                continue;
            Crack(b, "boulder");
            cracked += Acore::StringFormat(" {}", BondName(b));
        }

        ObjectGuid freed;
        if (!_crusted.IsEmpty())
            if (Player* crusted = ObjectAccessor::GetPlayer(*me, _crusted))
                if (DungeonKit::Distance(p, DungeonKit::PlaneOf(crusted)) <= Tune::kBoulderYd)
                {
                    freed = _crusted;
                    FreeCrust("boulder");
                }

        uint32 shaken = 0;
        for (Player* player : FightPlayers())
        {
            if (player->GetGUID() == freed)
                continue;       // "does them no harm" (S:1709)
            int32 const amount = int32(RefFlatOn(player, _numbers.shakePct));
            if (amount <= 0)
                continue;
            me->CastCustomSpell(player, SPELL_SHAKE, &amount, nullptr, nullptr, true);
            ++shaken;
        }
        std::erase_if(_landings, [this](uint64 t) { return t <= _fightMs; });
        Note("boulder-land", Acore::StringFormat("hit={} cracked:{} freed={} shaken={} shake={:.0f}%",
            result.hits.size(), cracked.empty() ? std::string(" -") : cracked, freed.IsEmpty() ? 0 : 1, shaken,
            _numbers.shakePct));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Dust Field (and, unbound, the devils)
    // ----------------------------------------------------------------------------------------------------------------

    void DustBeat()
    {
        if (_bonds[Index(Bond::Dust)].broken)
        {
            _dustDue = NextBeat(_dustDue, _fightMs, Tune::kDustEveryMs);
            if (_numbers.unbound)
                SpawnDevil("beat");
            return;
        }
        if (_bars.Start(me, me, kDustBar) != DungeonKit::BarStart::Started)
        {
            _dustDue = _fightMs + DungeonKit::BarLatch::RetryMs(kDustBar);
            return;
        }
        _dustDue = NextBeat(_dustDue, _fightMs, Tune::kDustEveryMs);
        Mechanic::NoteNextCastIn(me, SPELL_DUST_FIELD, Ms(_dustDue - _fightMs));
        _storm = DustFor(_bonds, _numbers);
        _stormStartAt = _fightMs + Tune::kDustCastMs;
        MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(static_cast<Unit const*>(me)), _storm.innerYd,
            Ms(Tune::kDustCastMs));
        if (ref.IsValid())
        {
            ref.Persistent(Ms(Tune::kDustStormMs), Ms(Tune::kDustTickMs)).Damage(_storm.innerPct)
                .TankDamage(_storm.innerPct).School(SPELL_SCHOOL_NATURE).Spell(SPELL_DUST_STORM_HIT).Within(Bounds())
                .Tag(TAG_DUST_FIELD);
            _stormHandle = ref.Handle();
            Track(_stormHandle, Tune::kDustCastMs + Tune::kDustStormMs);
        }
        else
            Note("dust-refused", "the registry refused the inner storm (the outer pulse and the throws still run)");
        ++_storms;
        Note("dust-field", Acore::StringFormat("inner={:.0f}yd {:.0f}%/s outer={:.0f}%/s throw={:.0f}yd",
            _storm.innerYd, _storm.innerPct, _storm.outerPct, Tune::kDustKnockYd));
    }

    // The storm runs on its own clock from the bar's end (a lost bar only loses the look; the registry's inner circle
    // lands on the same clock).
    void UpdateStorm()
    {
        if (_stormStartAt && _fightMs >= _stormStartAt)
        {
            _stormStartAt = 0;
            _stormActive = true;
            _stormUntil = _fightMs + Tune::kDustStormMs;
            _stormTickDue = _fightMs + Tune::kDustTickMs;
            _stormKnockDue = _fightMs + Tune::kDustKnockEveryMs;
            me->CastSpell(me, SPELL_DUST_ROOT, true);
        }
        if (!_stormActive)
            return;
        if (_fightMs >= _stormUntil)
        {
            StopStorm("ended");
            return;
        }
        if (_fightMs >= _stormTickDue)
        {
            _stormTickDue = NextBeat(_stormTickDue, _fightMs, Tune::kDustTickMs);
            for (Player* player : FightPlayers())
            {
                if (me->GetExactDist2d(player) <= _storm.innerYd)
                    continue;       // inside: the registry's circle
                int32 const amount = int32(RefFlatOn(player, _storm.outerPct));
                if (amount > 0)
                    me->CastCustomSpell(player, SPELL_DUST_PULSE, &amount, nullptr, nullptr, true);
            }
        }
        if (_fightMs >= _stormKnockDue)
        {
            _stormKnockDue = NextBeat(_stormKnockDue, _fightMs, Tune::kDustKnockEveryMs);
            uint32 thrown = 0;
            Vec2 const center = DungeonKit::PlaneOf(me);
            for (Player* player : FightPlayers())
                if (me->GetExactDist2d(player) <= _storm.innerYd)
                    thrown += Throw(player, center, Tune::kDustKnockYd, "dust") ? 1 : 0;
            if (thrown)
                Note("dust-throw", Acore::StringFormat("thrown={}", thrown));
        }
    }

    void StopStorm(char const* why)
    {
        bool const running = _stormActive || _stormStartAt;
        if (_stormHandle)
            Mechanic::Cancel(me, _stormHandle);
        _stormHandle = {};
        _stormActive = false;
        _stormStartAt = 0;
        if (me->IsAlive())
        {
            me->RemoveAurasDueToSpell(SPELL_DUST_ROOT);
            if (me->FindCurrentSpellBySpellId(SPELL_DUST_FIELD))
                _bars.Cancel(me);
        }
        if (running)
            Note("dust-stop", why);
    }

    void ConfigureDevils()
    {
        DungeonKit::RoamSpec spec;
        spec.arena = &_platform;
        spec.speed = Tune::kDevilSpeed;
        spec.logPrefix = "maraudon-build theradras devils";
        _devils.Configure(std::move(spec));
    }

    // Heroic Dust unbound: a devil forms 10 yd from her and roams the platform for the fight (no cap: RB-121 ceiling).
    bool SpawnDevil(char const* why)
    {
        if (_devils.Size() >= _numbers.devilCeiling)
        {
            if (!_devilCeilingLogged)
            {
                _devilCeilingLogged = true;
                Note("devil-ceiling", Acore::StringFormat("devils={} (RB-121 ceiling; no more devils)",
                    _devils.Size()));
            }
            return false;
        }
        FloorFilter const filter = PlatformFilter();
        std::optional<Position> at = FloorAtBearing(me, filter, DungeonKit::PlaneOf(me), frand(0.f,
            DungeonKit::kTwoPi), Tune::kDevilSpawnYd);
        if (!at)
            at = me->GetPosition();
        Creature* devil = me->SummonCreature(NPC_DUST_DEVIL, *at, TEMPSUMMON_MANUAL_DESPAWN);
        if (!devil)
        {
            Note("devil-refused", "the summon was refused");
            return false;
        }
        _devilSet.Add(devil);
        devil->CastSpell(devil, SPELL_DEVIL_LOOK, true);
        DungeonKit::RoamJoin join;
        join.glow = false;
        _devils.Add(me, devil, join);

        Map* map = me->GetMap();
        ObjectGuid const bossGuid = me->GetGUID();
        ObjectGuid const devilGuid = devil->GetGUID();
        float const pct = _numbers.devilPct;
        MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(static_cast<Unit const*>(devil)),
            Tune::kDevilYd, Ms(Tune::kDevilWarnMs));
        if (ref.IsValid())
        {
            ref.Persistent(Ms(Tune::kFightLongMs), Ms(Tune::kDevilTickMs)).Damage(pct).TankDamage(pct)
                .School(SPELL_SCHOOL_NATURE).Spell(SPELL_DEVIL_HIT).Weakened().Within(Bounds()).Tag(TAG_DUST_DEVIL);
            ref.OnHit([map, bossGuid, devilGuid](Unit* hit)
            {
                Creature* boss = map ? map->GetCreature(bossGuid) : nullptr;
                Creature* d = map ? map->GetCreature(devilGuid) : nullptr;
                boss_princess_theradras_rework* ai = AIOf(boss);
                if (ai && d && hit)
                    ai->Throw(hit->ToPlayer(), DungeonKit::PlaneOf(d), Tune::kDevilKnockYd, "devil");
            });
            Track(ref.Handle(), Tune::kFightLongMs);
        }
        ++_devilsMade;
        Note("devil", Acore::StringFormat("why={} live={} at=({:.1f}, {:.1f}) pct={:.0f}", why, _devils.Size(),
            at->GetPositionX(), at->GetPositionY(), pct));
        return true;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Repulsive Gaze (and, unbound, the stump's)
    // ----------------------------------------------------------------------------------------------------------------

    // The Gaze slot: her Gaze while Sight stands, the stump's (heroic) once it is broken, nothing on normal. Held up to
    // 3 s so it never ends in the 3 s before a known Boulder landing (S:1690-1691).
    void GazeBeat(bool forced)
    {
        bool const broken = _bonds[Index(Bond::Sight)].broken;
        if (broken && !_numbers.unbound)
        {
            _gazeDue = NextBeat(_gazeDue, _fightMs, Tune::kGazeEveryMs);
            return;
        }
        uint32 const warn = broken ? Tune::kStumpGlowMs : GazeFor(_bonds, _numbers).warnMs;
        if (!forced && _gazeHeldMs < Tune::kGazeMaxDelayMs)
        {
            std::erase_if(_landings, [this](uint64 t) { return t <= _fightMs; });
            uint32 const hold = GazeDelayMs(_fightMs + warn, _landings, Tune::kGazeClearMs,
                Tune::kGazeMaxDelayMs - _gazeHeldMs);
            if (hold > 0)
            {
                if (!_gazeHeldMs)
                    _gazeBeatBase = _gazeDue;
                _gazeHeldMs += hold;
                _gazeDue = _fightMs + hold;
                Note("gaze-held", Acore::StringFormat("hold={} ms (a Boulder lands just after it)", hold));
                return;
            }
        }
        if (_gazeHeldMs >= Tune::kGazeMaxDelayMs)
            Note("gaze-hold-max", "held 3 s; it goes now");
        uint64 const base = _gazeHeldMs ? _gazeBeatBase : _gazeDue;
        _gazeHeldMs = 0;
        _gazeDue = NextBeat(base, _fightMs, Tune::kGazeEveryMs);
        if (broken)
            StumpGaze();
        else
            HerGaze();
    }

    void HerGaze()
    {
        GazeNumbers const g = GazeFor(_bonds, _numbers);
        Talk(EMOTE_GAZE);
        BossMechanics::GazeSpec spec(BossMechanics::Anchor(static_cast<Unit const*>(me)));
        spec.Range(Tune::kGazeRangeYd);
        MechanicRef ref = Mechanic::Gaze(me, spec, Ms(g.warnMs));
        if (ref.IsValid())
        {
            // No Weakened: the fear rider is the penalty (S:1661).
            ref.Damage(g.pct).TankDamage(g.pct).School(SPELL_SCHOOL_SHADOW).Spell(SPELL_GAZE_HIT)
                .Rider(SPELL_GAZE_FEAR).Within(Bounds()).Tag(TAG_GAZE);
            ref.OnResolve(OnTheradras([](boss_princess_theradras_rework& ai,
                BossMechanics::ResolveResult const& result)
            {
                ai.GazeLands(result, "gaze");
            }));
            _gazeHandle = ref.Handle();
            Track(_gazeHandle, g.warnMs);
        }
        else
            Note("gaze-refused", "the registry refused the Gaze");
        // The bar ends with the Gaze: for a 1 s cast it starts 0.5 s after the emote (the warning floor, rule 7).
        _gazeBarPending = true;
        _gazeBarAt = _fightMs + (g.warnMs - g.castMs);
        _gazeBarCastMs = g.castMs;
        ++_gazes;
        Note("gaze", Acore::StringFormat("cast={} warn={} pct={:.0f} column={}", g.castMs, g.warnMs, g.pct,
            Column(_bonds, _numbers, Bond::Sight)));
        UpdateGazeBar();
    }

    void UpdateGazeBar()
    {
        if (!_gazeBarPending || _fightMs < _gazeBarAt)
            return;
        _gazeBarPending = false;
        if (_bars.Start(me, me, GazeBar(_gazeBarCastMs)) != DungeonKit::BarStart::Started)
            Note("gaze-bar-refused", "the Gaze lands on the registry's clock");
    }

    void GazeLands(BossMechanics::ResolveResult const& result, char const* what)
    {
        if (me->IsAlive())
            me->CastSpell(me, SPELL_GAZE_LOOK, true);
        if (std::string_view(what) == "gaze")
            _gazeHandle = {};
        Note("gaze-lands", Acore::StringFormat("what={} hit={} looked_away={}", what, result.hits.size(),
            result.cleared.size()));
    }

    void StopGaze(char const* why)
    {
        bool const running = _gazeHandle || _gazeBarPending;
        if (_gazeHandle)
            Mechanic::Cancel(me, _gazeHandle);
        _gazeHandle = {};
        _gazeBarPending = false;
        if (me->IsAlive())
            for (uint32 cast : { 2000u, 1500u, 1000u })
                if (me->FindCurrentSpellBySpellId(GazeBarSpell(cast)))
                {
                    _bars.Cancel(me);
                    break;
                }
        if (running)
            Note("gaze-stop", why);
    }

    // Heroic Sight unbound: the stump glows 2 s and gazes; everyone within 40 yd of it looks away from it.
    void StumpGaze()
    {
        Creature* stump = BondUnit(Bond::Sight);
        if (!stump)
        {
            Note("stump-gaze-none", "the Sight stump is not there");
            return;
        }
        stump->CastSpell(stump, SPELL_STUMP_GLOW, true);
        Talk(EMOTE_STUMP);
        BossMechanics::GazeSpec spec(BossMechanics::Anchor(static_cast<Unit const*>(stump)));
        spec.Range(Tune::kGazeRangeYd);
        float const pct = _numbers.stumpGazePct;
        MechanicRef ref = Mechanic::Gaze(me, spec, Ms(Tune::kStumpGlowMs));
        if (ref.IsValid())
        {
            ref.Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_SHADOW).Spell(SPELL_STUMP_HIT)
                .Rider(SPELL_GAZE_FEAR).Within(Bounds()).Tag(TAG_STUMP_GAZE);
            ref.OnResolve(OnTheradras([](boss_princess_theradras_rework& ai,
                BossMechanics::ResolveResult const& result)
            {
                ai.GazeLands(result, "stump");
            }));
            Track(ref.Handle(), Tune::kStumpGlowMs);
        }
        ++_stumpGazes;
        Note("stump-gaze", Acore::StringFormat("pct={:.0f} tag={}", pct, uint32(TAG_STUMP_GAZE)));
    }

    void OnBarEnded(DungeonKit::BarResult const& r)
    {
        if (r.Landed() || r.end == DungeonKit::BarEnd::Died)
            return;
        // Neither bar carries the hit: the storm and the Gaze land on their own clocks.
        Note(r.tag == TAG_BAR_DUST ? "dust-bar-lost" : "gaze-bar-lost", Acore::StringFormat("end={}", uint32(r.end)));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Stone Crust (heroic Stone unbound)
    // ----------------------------------------------------------------------------------------------------------------

    void CrustBeat()
    {
        _crustDue = NextBeat(_crustDue, _fightMs, Tune::kCrustEveryMs);
        if (!_crusted.IsEmpty())
        {
            Note("crust-skipped", "a crust is still up");
            return;
        }
        if (!CrustOn(RandomPlayer(me), "beat"))
            Note("crust-none", "nobody to crust");
    }

    bool CrustOn(Player* target, char const* why)
    {
        if (!CountsAsPlayer(target))
            return false;
        me->CastSpell(target, SPELL_STONE_CRUST, true);
        Talk(EMOTE_CRUST, target);
        _crusted = target->GetGUID();
        _crustWarnAt = _fightMs + Tune::kCrustMs - Tune::kCrustBurstWarnMs;
        _crustBurstAt = _fightMs + Tune::kCrustMs;
        MechanicRef ring = Mechanic::Circle(me, BossMechanics::Anchor(static_cast<Unit const*>(target)),
            Tune::kCrustMarkYd, Ms(Tune::kCrustMs));
        if (ring.IsValid())
        {
            ring.Decoy().Tag(TAG_CRUST);    // drawn for the humans; the bots read the Boulder's PreferUnit
            _crustRing = ring.Handle();
            Track(_crustRing, Tune::kCrustMs);
        }
        ++_crusts;
        Note("crust", Acore::StringFormat("why={} who={} tag={}", why, target->GetName(), uint32(TAG_CRUST)));
        return true;
    }

    void UpdateCrust()
    {
        if (_crusted.IsEmpty())
            return;
        Player* target = ObjectAccessor::GetPlayer(*me, _crusted);
        // The aura (Tune::kCrustAuraMs) outlasts the burst clock and its grace, so it runs out here only if the burst
        // never came (RF-1 MA1); a kCrustMs aura would expire in the player update first and land nothing.
        if (!CountsAsPlayer(target) || !target->HasAura(SPELL_STONE_CRUST))
        {
            ClearCrust();
            Note("crust-gone", "the crusted player died, left or lost the crust");
            return;
        }
        if (_crustWarnAt && _fightMs >= _crustWarnAt)
        {
            _crustWarnAt = 0;
            float const pct = _numbers.crustSplashPct;
            MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(static_cast<Unit const*>(target)),
                Tune::kCrustSplashYd, Ms(Tune::kCrustBurstWarnMs));
            if (ref.IsValid())
            {
                // The crust stays on through the splash's resolve (its NotCrusted filter reads the aura then), and the
                // self hit and the aura removal run from its OnResolve, after the splash's filter (R-1-B M1).
                ObjectGuid const who = _crusted;
                ref.Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_NORMAL).Spell(SPELL_CRUST_HIT).Weakened()
                    .Eligible(NotCrusted()).Within(Bounds()).Tag(TAG_CRUST_BURST);
                ref.OnResolve(OnTheradras([who](boss_princess_theradras_rework& ai,
                    BossMechanics::ResolveResult const& /*result*/)
                {
                    if (ai._crusted == who)
                    {
                        ai._crustBurst = {};    // resolving now: nothing to cancel
                        ai.CrustBurst("splash");
                    }
                }));
                _crustBurst = ref.Handle();
                Track(_crustBurst, Tune::kCrustBurstWarnMs);
            }
            else
                Note("crust-splash-refused", "the registry refused the splash (the boss clock bursts alone)");
        }
        if (CrustBurstsOnClock(bool(_crustBurst), _fightMs, _crustBurstAt))
        {
            if (_crustBurst)
            {
                Mechanic::Cancel(me, _crustBurst);  // never resolve it after the aura is gone
                _crustBurst = {};
                Note("crust-splash-late", "the splash did not resolve in time (canceled)");
            }
            CrustBurst("clock");
        }
    }

    // The self hit: 80% to the crusted player, no Weakened (the splash's, S:1709); then the crust comes off.
    void CrustBurst(char const* why)
    {
        Player* target = ObjectAccessor::GetPlayer(*me, _crusted);
        if (!CountsAsPlayer(target))
        {
            ClearCrust();
            return;
        }
        DungeonKit::RegistryHitSpec spec;
        spec.pct = _numbers.crustSelfPct;
        spec.tankPct = _numbers.crustSelfPct;
        spec.school = SPELL_SCHOOL_NORMAL;
        spec.spellId = SPELL_CRUST_HIT;
        spec.weakened = false;      // Weakened is the splash's (S:1709)
        spec.tag = TAG_CRUST_BURST;
        GuidSet targets;
        targets.insert(_crusted);
        DungeonKit::RegistryHit(me, targets, spec);
        ++_crustsBurst;
        Note("crust-burst", Acore::StringFormat("why={} who={} self={:.0f}% splash={:.0f}%", why, target->GetName(),
            _numbers.crustSelfPct, _numbers.crustSplashPct));
        target->RemoveAurasDueToSpell(SPELL_STONE_CRUST);
        ClearCrust();
    }

    void FreeCrust(char const* why)
    {
        if (Player* target = ObjectAccessor::GetPlayer(*me, _crusted))
            target->RemoveAurasDueToSpell(SPELL_STONE_CRUST);
        ++_crustsFreed;
        Note("crust-freed", why);
        ClearCrust();
    }

    void ClearCrust()
    {
        if (_crustRing)
            Mechanic::Cancel(me, _crustRing);
        if (_crustBurst)
            Mechanic::Cancel(me, _crustBurst);
        _crustRing = {};
        _crustBurst = {};
        _crusted.Clear();
        _crustWarnAt = 0;
        _crustBurstAt = 0;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Cleanup
    // ----------------------------------------------------------------------------------------------------------------

    // RB-1: every shape, bar, aura, devil, crust and clock of a pull, in one place (reset, engage, evade, death). The
    // package's OnEnd first (TheradrasFight.h).
    void Cleanup(bool won = false)
    {
        if (_package)
        {
            _package->OnEnd(*this, won);
            _package.reset();
        }
        _hardMode = false;
        _engaged = false;
        _summons.DespawnAll(me);
        if (me->IsInWorld())
        {
            for (BossMechanics::MechanicHandle const& h : _handles)
                if (h)
                    Mechanic::Cancel(me, h);
            for (Tracked const& t : _live)
                Mechanic::Cancel(me, t.handle);
            _devils.DespawnAll(me);
            _devilSet.DespawnAll(me);
            for (auto const& ref : me->GetMap()->GetPlayers())
                if (Player* p = ref.GetSource())
                {
                    p->RemoveAurasDueToSpell(SPELL_BOULDER_MARK, me->GetGUID());
                    p->RemoveAurasDueToSpell(SPELL_STONE_CRUST, me->GetGUID());
                }
        }
        _handles.clear();
        _live.clear();
        _devilSet.Clear();
        _landings.clear();
        if (me->IsAlive())
            _bars.Cancel(me);
        _bars.Reset();
        for (uint32 spell : { uint32(SPELL_STONESKIN), uint32(SPELL_GRIEF), uint32(SPELL_GRIEF_HEROIC),
            uint32(SPELL_DUST_ROOT) })
            me->RemoveAurasDueToSpell(spell);
        _stormHandle = {};
        _stormActive = false;
        _stormStartAt = 0;
        _gazeHandle = {};
        _gazeBarPending = false;
        _crustRing = {};
        _crustBurst = {};
        _crusted.Clear();
        _crustWarnAt = 0;
        _crustBurstAt = 0;
        RestoreBonds(won);
        _numbers = NumbersFor(me->IsInWorld() && IsHeroicMap(me));
        _fightMs = 0;
        _boulderDue = 0;
        _dustDue = 0;
        _gazeDue = 0;
        _gazeHeldMs = 0;
        _gazeBeatBase = 0;
        _crustDue = 0;
        _upkeepDue = 0;
        _boulders = 0;
        _marks = 0;
        _cracks = 0;
        _storms = 0;
        _gazes = 0;
        _crusts = 0;
        _crustsFreed = 0;
        _crustsBurst = 0;
        _devilsMade = 0;
        _stumpGazes = 0;
        _griefCeilingLogged = false;
        _devilCeilingLogged = false;
        _arena.Reset();
    }

    DungeonKit::ArenaGuard _arena;
    DungeonKit::Arena _platform;                        // the dry floor round the Remains (rule 133)
    BossMechanics::SpotBounds _bounds;                  // its bot bounds (rule 14)
    DungeonKit::BarLatch _bars{ kLogDungeon, kKey };    // rule 86: Dust Field and the Gaze
    DungeonKit::Roamers _devils;                        // heroic Dust unbound (P6)
    MaraudonShared::SummonSet _devilSet;                // every devil of the pull (rule 116)
    std::unique_ptr<TheradrasRework::MotherOfTheCentaurPackage> _package;
    MaraudonShared::SummonSet _summons;                 // the package's units
    std::vector<BossMechanics::MechanicHandle> _handles;    // the package's shapes
    std::vector<Tracked> _live;                         // D9's shapes ended at cleanup
    std::vector<uint64> _landings;                      // the known Boulder landings (the Gaze's hold)
    std::array<ObjectGuid, kBondCount> _bondGuids{};
    Bonds _bonds{};
    Theradras::Numbers _numbers;
    DustNumbers _storm;                                 // the running storm's numbers (fixed at its bar)
    MechanicHandle _stormHandle;
    MechanicHandle _gazeHandle;
    MechanicHandle _crustRing;
    MechanicHandle _crustBurst;
    ObjectGuid _crusted;
    bool _hardMode = false;
    bool _heroic = false;
    bool _engaged = false;
    bool _stormActive = false;
    bool _gazeBarPending = false;
    bool _griefCeilingLogged = false;
    bool _devilCeilingLogged = false;
    uint64 _fightMs = 0;                                // ms since the pull: every timer of the fight
    uint64 _idleMs = 0;                                 // her own clock in and out of combat (the bonds' upkeep)
    uint64 _chainDue = 0;
    uint64 _boulderDue = 0;
    uint64 _dustDue = 0;
    uint64 _gazeDue = 0;
    uint64 _gazeBeatBase = 0;                           // a held Gaze's unheld beat (the next one counts from it)
    uint32 _gazeHeldMs = 0;
    uint64 _gazeBarAt = 0;
    uint32 _gazeBarCastMs = 0;
    uint64 _upkeepDue = 0;
    uint64 _stormStartAt = 0;
    uint64 _stormUntil = 0;
    uint64 _stormTickDue = 0;
    uint64 _stormKnockDue = 0;
    uint64 _crustDue = 0;                               // 0: no crust clock (Stone standing, or normal)
    uint64 _crustWarnAt = 0;
    uint64 _crustBurstAt = 0;
    uint32 _boulders = 0;
    uint32 _marks = 0;
    uint32 _cracks = 0;
    uint32 _storms = 0;
    uint32 _gazes = 0;
    uint32 _crusts = 0;
    uint32 _crustsFreed = 0;
    uint32 _crustsBurst = 0;
    uint32 _devilsMade = 0;
    uint32 _stumpGazes = 0;
};

// ---------------------------------------------------------------------------------------------------------------------
// The bonds (302092-302094): rooted pillars, never in combat. Her AI drives their chains, cracks and stumps.
// ---------------------------------------------------------------------------------------------------------------------

struct npc_mara_theradras_bond_rework : public ScriptedAI
{
    explicit npc_mara_theradras_bond_rework(Creature* creature) : ScriptedAI(creature)
    {
        me->SetCombatMovement(false);
    }

    void Reset() override
    {
        me->SetReactState(REACT_PASSIVE);
        me->SetControlled(true, UNIT_STATE_ROOT);
    }

    void AttackStart(Unit* /*who*/) override { }
    void MoveInLineOfSight(Unit* /*who*/) override { }

    void UpdateAI(uint32 /*diff*/) override
    {
        MaraudonRework::NoAssist(me);       // rule 29: every boss add, every tick (it never swings)
    }
};

// ---------------------------------------------------------------------------------------------------------------------
// The Dust Devil (302095, heroic): her Roamers walk it; its circle is hers.
// ---------------------------------------------------------------------------------------------------------------------

struct npc_mara_theradras_dust_devil_rework : public ScriptedAI
{
    explicit npc_mara_theradras_dust_devil_rework(Creature* creature) : ScriptedAI(creature) { }

    void Reset() override
    {
        me->SetReactState(REACT_PASSIVE);
    }

    void AttackStart(Unit* /*who*/) override { }
    void MoveInLineOfSight(Unit* /*who*/) override { }

    void UpdateAI(uint32 /*diff*/) override
    {
        MaraudonRework::NoAssist(me);       // rule 29
    }
};

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest mara theradras <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    boss_princess_theradras_rework* FindTheradrasAI(ChatHandler* handler)
    {
        Creature* boss = MaraudonTest::FindBoss(handler, Theradras::kEntry);
        if (!boss)
            return nullptr;
        auto* ai = boss->IsAIEnabled ? dynamic_cast<boss_princess_theradras_rework*>(boss->AI()) : nullptr;
        if (!ai)
            handler->SendErrorMessage("{}", "Theradras is not running boss_princess_theradras_rework (check "
                "ScriptName).");
        return ai;
    }

    bool Fire(ChatHandler* handler, boss_princess_theradras_rework::TestMechanic mechanic, char const* what,
        std::string const& arg = {})
    {
        boss_princess_theradras_rework* ai = FindTheradrasAI(handler);
        if (!ai)
            return false;
        Player* who = handler->GetSession() ? handler->getSelectedPlayerOrSelf() : nullptr;
        std::string const error = ai->TestFire(mechanic, who, arg);
        if (!error.empty())
        {
            handler->SendErrorMessage("{}", error);
            return false;
        }
        handler->PSendSysMessage("Theradras: {} fired ({}).", what, ai->HeroicNumbers() ? "heroic numbers"
            : "normal numbers");
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return MaraudonTest::ShowBossInfo(handler, Theradras::kEntry, SLOT_THERADRAS);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_princess_theradras_rework* ai = FindTheradrasAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("Theradras: {}", ai->TestState());
        return true;
    }

    bool HandleBoulder(ChatHandler* handler)
    {
        return Fire(handler, boss_princess_theradras_rework::TestMechanic::Boulder,
            "Boulder (the selected player carries it; none selected: the beat's picks)");
    }

    bool HandleDust(ChatHandler* handler)
    {
        return Fire(handler, boss_princess_theradras_rework::TestMechanic::Dust,
            "Dust Field (the bar and the storm; Dust broken on heroic: a devil)");
    }

    bool HandleGaze(ChatHandler* handler)
    {
        return Fire(handler, boss_princess_theradras_rework::TestMechanic::Gaze,
            "Repulsive Gaze (Sight broken on heroic: the stump's)");
    }

    bool HandleCrack(ChatHandler* handler, std::string bond)
    {
        return Fire(handler, boss_princess_theradras_rework::TestMechanic::Crack, "a crack", bond);
    }

    bool HandleBreak(ChatHandler* handler, std::string bond)
    {
        return Fire(handler, boss_princess_theradras_rework::TestMechanic::Break, "a break", bond);
    }

    bool HandleCrust(ChatHandler* handler)
    {
        return Fire(handler, boss_princess_theradras_rework::TestMechanic::Crust,
            "Stone Crust (on the selected player)");
    }

    bool HandleDevil(ChatHandler* handler)
    {
        return Fire(handler, boss_princess_theradras_rework::TestMechanic::Devil, "a dust devil");
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",    HandleInfo,    SEC_GAMEMASTER, Console::No },
            { "state",   HandleState,   SEC_GAMEMASTER, Console::No },
            { "boulder", HandleBoulder, SEC_GAMEMASTER, Console::No },
            { "dust",    HandleDust,    SEC_GAMEMASTER, Console::No },
            { "gaze",    HandleGaze,    SEC_GAMEMASTER, Console::No },
            { "crack",   HandleCrack,   SEC_GAMEMASTER, Console::No },
            { "break",   HandleBreak,   SEC_GAMEMASTER, Console::No },
            { "crust",   HandleCrust,   SEC_GAMEMASTER, Console::No },
            { "devil",   HandleDevil,   SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

// TheradrasFight.h's registry (D9 keeps it; D9H registers its factory).
namespace TheradrasRework
{
    namespace
    {
        MotherOfTheCentaurFactory& Factory()
        {
            static MotherOfTheCentaurFactory factory;
            return factory;
        }
    }

    void RegisterMotherOfTheCentaur(MotherOfTheCentaurFactory factory)
    {
        Factory() = std::move(factory);
    }

    std::unique_ptr<MotherOfTheCentaurPackage> CreateMotherOfTheCentaur(TheradrasFight& fight)
    {
        return Factory() ? Factory()(fight) : nullptr;
    }

    bool MotherOfTheCentaurRegistered()
    {
        return static_cast<bool>(Factory());
    }

    TheradrasFight* FindTheradrasFight(Map* map)
    {
        if (!map || map->GetId() != kMapMaraudon)
            return nullptr;
        InstanceMap* instanceMap = map->ToInstanceMap();
        InstanceScript* script = instanceMap ? instanceMap->GetInstanceScript() : nullptr;
        Creature* boss = script ? script->GetCreature(kGuidBossBase + SLOT_THERADRAS) : nullptr;
        if (!boss || !boss->IsAIEnabled)
            return nullptr;
        auto* ai = dynamic_cast<boss_princess_theradras_rework*>(boss->AI());
        return ai && ai->Live() ? ai : nullptr;
    }
}

void AddSC_boss_princess_theradras_rework()
{
    RegisterDungeonReworkCreatureAI(boss_princess_theradras_rework, MaraudonRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_mara_theradras_bond_rework, MaraudonRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_mara_theradras_dust_devil_rework, MaraudonRework::kInstanceScriptName);
    MaraudonTest::RegisterBoss(kKey, TestCommands());
}
