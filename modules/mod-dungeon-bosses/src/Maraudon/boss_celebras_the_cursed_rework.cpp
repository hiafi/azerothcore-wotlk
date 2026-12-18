/*
 * mod-dungeon-bosses, Maraudon D5: Celebras the Cursed (12225), "The Keeper Within". Build spec
 * docs/dungeons/maraudon-rework.md (Celebras the Cursed, S:870-1068, Build spec S:1025), handoff section 3.5 D5
 * digest; the pure half is CelebrasLogic.h (tests/mara_celebras_test.cpp).
 *
 *   slot      SLOT_CELEBRAS (3); ScriptName boss_celebras_the_cursed_rework (bound by
 *             source/npcs/maraudon/celebras_the_cursed.py, with the three add scripts below)
 *   numbers   MaraudonRework::Health::kCelebras (section 3.6); every other number is CelebrasLogic.h Tune
 *   spells    kSpellsCelebras 222550-222569 (of 222550-222619); creatures 302060-302061 (of 302060-302069)
 *   notes     Purple's end boss (ruling 1: LFG 272 moves here, WP-H); spawn 55104 on the island (room capped 60 yd);
 *             the instance summons Celebras the Redeemed 13716 at his DONE: D5 never summons it
 *
 * The fight. Every 20 s (first at 10 s) the Spirit of Celebras (302060, friendly) steps out 15 yd from him and
 * channels Tranquility 10 s: 3% a second to every player within 8 yd (the healer's circle). A finished channel burns
 * 8% off him (never the killing blow) and leaves him Lucid 5 s (no casts, 30% more damage taken). A spirit torn down
 * is 20% to everyone and a Cursed Vigor stack (10% more damage dealt, cap 5).
 *   Tear It Down: as it steps out, 3 Corrupt Forces of Nature (13743) rise 18 yd beyond it over a 120 degree arc and
 *     walk at it (3.5 yd/s), 500 a second each on it; they ignore players unless taunted; outliving the spirit they
 *     turn on the group. None rise past 6 alive. The three stock guards (55107-55109) are the first wave.
 *   Twisted Tranquility: 4 s in, he channels at the spirit 6 s: every 2 s 8% to everyone, a 50% slow and 1,500 off
 *     the spirit. A kick ends it.
 *   Entangling Roots (a 1.5 s bar as the treants rise; 6 s, Magic), Curse of Theradras (4% every 5 s), Wrath (a 2 s
 *     kickable bar on the tank every 3 s, 10%).
 *   Heroic: one 40,000 spirit pool for the fight (+6,000 a finished channel); the pool at 0 is the keeper lost (40% to
 *     everyone, Vigor every 10 s with no design cap, no more spirits). The Shade of the Curse (302061, 9,000) appears
 *     30 yd out on the far side as he starts Twisted Tranquility and channels a second one; stun, silence or kick it.
 *
 * Bots (Describe): the Shade first (ranged), the treants, then him; kick his Twisted Tranquility, then the Shade's,
 * Wrath spare; dispel the roots; the healer stands in the spirit's circle (a healer-only Stack, tag 1280).
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "CelebrasLogic.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitBarLatch.h"
#include "DungeonKitFields.h"
#include "DungeonKitFlex.h"
#include "InstanceScript.h"
#include "Map.h"
#include "MaraudonRework.h"
#include "MaraudonShared.h"
#include "MaraudonTestCommand.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "ScriptedCreature.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "ThreatManager.h"
#include <algorithm>
#include <array>
#include <optional>
#include <string>
#include <vector>

using namespace Acore::ChatCommands;
using namespace MaraudonRework;
using namespace Celebras;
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

    // The unit is channeling `spellId` now.
    bool Channeling(Unit const* unit, uint32 spellId)
    {
        Spell const* spell = unit ? unit->GetCurrentSpell(CURRENT_CHANNELED_SPELL) : nullptr;
        return spell && spell->GetSpellInfo() && spell->GetSpellInfo()->Id == spellId;
    }

    // The two channels (rule 86 does not cover channels: the script keeps their pulses). TRIGGERED_IGNORE_GCD makes
    // the cast triggered, so a kick's school lockout on Wrath never refuses the channel; the channel stays kickable
    // (Spell::EffectInterruptCast has no triggered check; the Lethtendris pattern).
    TriggerCastFlags constexpr kChannelCastFlags = TRIGGERED_IGNORE_GCD;

    // The two bars (rule 86): Wrath is the spare kick; the roots must land.
    constexpr DungeonKit::BarSpec kWrathBar{ .spell = SPELL_WRATH_BAR, .tag = TAG_WRATH, .name = "wrath",
        .kickable = true };
    constexpr DungeonKit::BarSpec kRootsBar{ .spell = SPELL_ROOTS_BAR, .tag = TAG_ROOTS, .name = "roots",
        .kickable = false };

    // The bots (SP "Bots"): the kill order and the kick order, higher first.
    int8 constexpr kKillShade = 3;
    int8 constexpr kKillTreant = 2;
    int8 constexpr kKillCelebras = 1;
    uint8 constexpr kKickTwisted = 3;
    uint8 constexpr kKickShade = 2;
    uint8 constexpr kKickWrath = 1;
    uint8 constexpr kDispelRoots = 2;

    enum CelebrasTexts : uint8
    {
        YELL_AGGRO = 0,             // "The grove is mine. He is mine."
        EMOTE_TWISTED = 1,          // "%s turns on his own spirit. Interrupt him!"
        SAY_LUCID = 2,              // "I... I see you. Strike now, while I hold it back."
        YELL_TORN = 3,              // "There. He is quiet again."
        EMOTE_KEEPER_LOST = 4,      // heroic: "The spirit of Celebras gutters out. The curse has him."
    };

    enum SpiritTexts : uint8
    {
        SAY_SPIRIT = 0,             // "I am still here. Hold them off me!"
    };

    enum CelebrasActions : int32
    {
        ACTION_SHADE_STOPPED = 1,   // the Shade's channel was kicked, stunned or silenced
        ACTION_SHADE_FINISHED = 2,  // the Shade's channel ran out (its third pulse)
        ACTION_TREANT_REACHED = 3,  // a treant reached the spirit (the drill's TAG_TREANT; live: a log line)
    };

    Creature* FindCelebras(Creature const* from)
    {
        if (!from)
            return nullptr;
        if (InstanceScript* instance = from->GetInstanceScript())
            if (ObjectGuid const guid = instance->GetGuidData(kGuidBossBase + SLOT_CELEBRAS))
                if (Creature* boss = from->GetMap()->GetCreature(guid))
                    return boss;
        return from->FindNearestCreature(kEntry, 120.f, true);
    }

    void TellCelebras(Creature const* from, int32 action)
    {
        Creature* boss = FindCelebras(from);
        if (boss && boss->IsAlive() && boss->IsAIEnabled)
            boss->AI()->DoAction(action);
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// Corrupt Force of Nature (13743): the guards fight as stock until the first spirit; every treant walks at its spirit,
// tears at it, and turns on the group once the spirit is gone.
// ---------------------------------------------------------------------------------------------------------------------

struct npc_corrupt_force_rework : public ScriptedAI
{
    explicit npc_corrupt_force_rework(Creature* creature) : ScriptedAI(creature) { }

    enum class Mode : uint8
    {
        Fight,      // a guard before the first spirit: a plain add
        Walk,       // at the spirit (players ignored unless taunted)
        Turned,     // the spirit is gone: on the group until killed
    };

    void Reset() override
    {
        if (_walker.Active())
            _walker.Stop(me);
        _mode = Mode::Fight;
        _spirit.Clear();
        _tearMs = 0;
        _reached = false;
        _taunted = false;
        me->SetReactState(REACT_AGGRESSIVE);
        if (me->IsAlive() && !me->IsEngaged())
            DungeonKit::Flex::SetHealth(me, Tune::kTreantHealth(IsHeroicMap(me)), true);
    }

    void JustEngagedWith(Unit* who) override
    {
        // A guard pulled first brings him (and he brings the other guards).
        Creature* boss = FindCelebras(me);
        if (boss && boss->IsAlive() && !boss->IsEngaged() && who)
            boss->EngageWithTarget(who);
    }

    void AttackStart(Unit* who) override
    {
        if (_mode == Mode::Walk)
            return;     // players are ignored on the way (a taunt is the exception: UpdateTaunt)
        ScriptedAI::AttackStart(who);
    }

    // His call as a spirit steps out: walk at it. A treant that already turned stays on the group (S:906).
    void GoForSpirit(Creature* spirit)
    {
        if (!spirit || !me->IsAlive() || _mode == Mode::Turned)
            return;
        _spirit = spirit->GetGUID();
        _mode = Mode::Walk;
        _tearMs = 0;
        _reached = false;
        me->SetReactState(REACT_PASSIVE);
        me->AttackStop();
        StartWalk(spirit);
    }

    bool Walking() const { return _mode == Mode::Walk; }

    void EnterEvadeMode(EvadeReason why) override
    {
        if (_walker.Active())
            _walker.Stop(me);
        _mode = Mode::Fight;
        me->SetReactState(REACT_AGGRESSIVE);
        ScriptedAI::EnterEvadeMode(why);
    }

    void JustDied(Unit* /*killer*/) override
    {
        if (_walker.Active())
            _walker.Stop(me);
    }

    void UpdateAI(uint32 diff) override
    {
        MaraudonRework::NoAssist(me);       // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (_mode != Mode::Walk)
        {
            if (!UpdateVictim())
                return;
            DoMeleeAttackIfReady();
            return;
        }

        Creature* spirit = Spirit();
        if (!spirit)
        {
            TurnOnGroup();
            return;
        }
        if (UpdateTaunt(spirit))
            return;
        if (_walker.Active())
        {
            _walker.Update(me, diff);
            return;
        }
        float const reach = Tune::kTreantReachYd + me->GetCombatReach() + spirit->GetCombatReach();
        if (me->GetExactDist2d(spirit) > reach + 1.f)
        {
            StartWalk(spirit);      // pushed off it (a knockback): back to it
            return;
        }
        if (!_reached)
        {
            _reached = true;
            TellCelebras(me, ACTION_TREANT_REACHED);
        }
        _tearMs += diff;
        if (_tearMs < Tune::kTearTickMs)
            return;
        _tearMs -= Tune::kTearTickMs;
        me->SetFacingToObject(spirit);
        me->HandleEmoteCommand(EMOTE_ONESHOT_ATTACK_UNARMED);
        // Rule 30: a scripted hit on a friendly unit; skipCombat keeps the spirit out of combat. May kill it (the
        // boss's SummonedCreatureDies: torn).
        Unit::DealDamage(me, spirit, Tune::kTearPerSec(IsHeroicMap(me)), nullptr, DIRECT_DAMAGE,
            SPELL_SCHOOL_MASK_NORMAL, nullptr, false, false, nullptr, true);
    }

private:
    Creature* Spirit() const
    {
        Creature* spirit = _spirit ? ObjectAccessor::GetCreature(*me, _spirit) : nullptr;
        return spirit && spirit->IsAlive() && spirit->IsInWorld() ? spirit : nullptr;
    }

    void StartWalk(Creature* spirit)
    {
        MaraudonShared::WalkSpec spec;
        spec.speed = Tune::kTreantSpeed;
        spec.honorSlows = true;
        spec.reach = Tune::kTreantReachYd;
        spec.combatMovementOff = true;
        spec.stuckMs = 0;           // a blocked treant keeps trying: the walk re-aims every 500 ms
        spec.onTargetGone = [](Creature* walker)
        {
            if (auto* ai = dynamic_cast<npc_corrupt_force_rework*>(walker->AI()))
                ai->TurnOnGroup();
        };
        _walker.Start(me, spirit, spec);
    }

    // A taunt on the way (S:905): the taunter is fought while the taunt holds, then back to the spirit.
    bool UpdateTaunt(Creature* spirit)
    {
        Unit* taunter = nullptr;
        Unit::AuraEffectList const& taunts = me->GetAuraEffectsByType(SPELL_AURA_MOD_TAUNT);
        for (auto it = taunts.rbegin(); it != taunts.rend() && !taunter; ++it)
            if (Unit* caster = (*it)->GetCaster(); caster && caster->IsAlive() && me->IsValidAttackTarget(caster))
                taunter = caster;
        if (taunter)
        {
            if (_walker.Active())
                _walker.Stop(me);
            if (me->GetVictim() != taunter)
            {
                me->SetReactState(REACT_AGGRESSIVE);
                ScriptedAI::AttackStart(taunter);
            }
            _taunted = true;
            DoMeleeAttackIfReady();
            return true;
        }
        if (_taunted)
        {
            _taunted = false;
            me->AttackStop();
            me->SetReactState(REACT_PASSIVE);
            StartWalk(spirit);
            return true;
        }
        return false;
    }

    // The spirit is gone (finished or torn): on the group until killed (S:906). His victim first (the tank), else the
    // nearest player.
    void TurnOnGroup()
    {
        if (_mode == Mode::Turned || !me->IsAlive())
            return;
        if (_walker.Active())
            _walker.Stop(me);
        _mode = Mode::Turned;
        _spirit.Clear();
        me->SetReactState(REACT_AGGRESSIVE);
        Unit* target = nullptr;
        if (Creature* boss = FindCelebras(me); boss && boss->IsAlive())
            target = boss->GetVictim();
        if (!target || !target->IsAlive())
            target = me->SelectNearestPlayer(60.f);
        if (!target)
            return;
        me->GetThreatMgr().AddThreat(target, 1.f);
        ScriptedAI::AttackStart(target);
    }

    MaraudonShared::Walker _walker;
    Mode _mode = Mode::Fight;
    ObjectGuid _spirit;
    uint32 _tearMs = 0;
    bool _reached = false;
    bool _taunted = false;
};

// ---------------------------------------------------------------------------------------------------------------------
// Spirit of Celebras (302060): friendly, never fights; Celebras drives its heal and its health.
// ---------------------------------------------------------------------------------------------------------------------

struct npc_spirit_of_celebras_rework : public ScriptedAI
{
    explicit npc_spirit_of_celebras_rework(Creature* creature) : ScriptedAI(creature) { }

    void Reset() override
    {
        me->SetReactState(REACT_PASSIVE);
        me->SetRegeneratingHealth(false);
    }

    void IsSummonedBy(WorldObject* /*summoner*/) override
    {
        me->SetReactState(REACT_PASSIVE);
        me->SetRegeneratingHealth(false);
        DoCastSelf(SPELL_SPIRIT_LOOK, true);
    }

    void AttackStart(Unit* /*who*/) override { }
    void MoveInLineOfSight(Unit* /*who*/) override { }
    void UpdateAI(uint32 /*diff*/) override { }
};

// ---------------------------------------------------------------------------------------------------------------------
// Shade of the Curse (302061, heroic): stands where it appears and channels a second Twisted Tranquility at the spirit.
// ---------------------------------------------------------------------------------------------------------------------

struct npc_shade_of_the_curse_rework : public ScriptedAI
{
    explicit npc_shade_of_the_curse_rework(Creature* creature) : ScriptedAI(creature) { }

    void Reset() override
    {
        me->SetReactState(REACT_PASSIVE);
        me->SetCombatMovement(false);
    }

    void IsSummonedBy(WorldObject* /*summoner*/) override
    {
        me->SetReactState(REACT_PASSIVE);
        me->SetCombatMovement(false);
        DungeonKit::Flex::SetHealth(me, Tune::kShadeHealth, true);
        DoCastSelf(SPELL_SHADE_LOOK, true);
        DoZoneInCombat();
    }

    // Its channel at the spirit (the boss's call). False: refused.
    bool Channel(Creature* spirit)
    {
        if (!spirit)
            return false;
        me->SetFacingToObject(spirit);
        return me->CastSpell(spirit, SPELL_SHADE_TWISTED, kChannelCastFlags) == SPELL_CAST_OK;
    }

    void AttackStart(Unit* /*who*/) override { }

    void OnSpellFailed(SpellInfo const* spell) override
    {
        ScriptedAI::OnSpellFailed(spell);
        if (spell && spell->Id == SPELL_SHADE_TWISTED)
            TellCelebras(me, ACTION_SHADE_STOPPED);
    }

    void OnChannelFinished(SpellInfo const* spell) override
    {
        ScriptedAI::OnChannelFinished(spell);
        if (spell && spell->Id == SPELL_SHADE_TWISTED)
            TellCelebras(me, ACTION_SHADE_FINISHED);
    }

    void UpdateAI(uint32 /*diff*/) override
    {
        MaraudonRework::NoAssist(me);       // rule 29: every tick
    }
};

// ---------------------------------------------------------------------------------------------------------------------
// Celebras the Cursed
// ---------------------------------------------------------------------------------------------------------------------

struct boss_celebras_the_cursed_rework : public BossAI
{
    explicit boss_celebras_the_cursed_rework(Creature* creature)
        : BossAI(creature, SLOT_CELEBRAS), _arena(ArenaFor(SLOT_CELEBRAS), LeashOptions(kKey)),
        _bounds(FloorBounds(SLOT_CELEBRAS))
    {
    }

    enum class TestMechanic : uint8
    {
        Spirit,
        Twisted,
        Roots,
        Torn,
        Vigor,
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Encounter
    // ----------------------------------------------------------------------------------------------------------------
    void Reset() override
    {
        _Reset();
        Cleanup();
        RespawnGuards();
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustEngagedWith(Unit* who) override
    {
        BossAI::JustEngagedWith(who);
        if (!me->IsEngaged())
            return;     // BossAI evaded

        _heroic = IsHeroicMap(me);
        Cleanup();      // a `.dbtest` firing out of combat may have left something behind
        _fightMs = 0;
        _spiritAt = Tune::kSpiritFirstMs;
        _curseAt = Tune::kCurseFirstMs;
        _wrathAt = Tune::kWrathFirstMs;
        BossMechanics::EncounterOptions options;
        options.bossStateId = SLOT_CELEBRAS;
        Mechanic::BeginEncounter(me, options);
        _arena.Engage(me);
        Describe();
        uint32 guards = 0;
        for (Creature* guard : Guards())
        {
            Mechanic::TrackUnit(me, guard);
            if (!guard->IsEngaged() && who)
                guard->EngageWithTarget(who);
            ++guards;
        }
        Talk(YELL_AGGRO);
        OnBossPull(me, kKey);
        Log("pull", Acore::StringFormat("heroic={} guards={} players={}", _heroic ? 1 : 0, guards,
            FightPlayers().size()));
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        Cleanup();
        for (Creature* guard : Guards())
            if (guard->IsEngaged() && guard->IsAIEnabled)
                guard->AI()->EnterEvadeMode(why);
        BossAI::EnterEvadeMode(why);
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustDied(Unit* killer) override
    {
        LogFiring(me, kKey, "death", uint32(_fightMs), Acore::StringFormat("spirits={} finished={} torn={} lost={} "
            "twisted={} stopped={} pulses={} shades={} shade-stopped={} shade-pulses={} risen={} reached={} roots={} "
            "wraths={} wrath-kicks={} curses={} vigor={} killer={}", _spirits, _finished, _torn, _keeper.lost ? 1 : 0,
            _twisted, _twistedStopped, _pulses, _shades, _shadeStopped, _shadePulses, _risen, _reachedCount, _roots,
            _wraths, _bars.Kicks(), _curses, _vigor, killer ? killer->GetName() : "none"));
        Cleanup();
        BossAI::JustDied(killer);
    }

    void JustSummoned(Creature* summon) override
    {
        switch (summon->GetEntry())
        {
            case NPC_SPIRIT_OF_CELEBRAS:
                return;     // friendly: never zoned into combat; DespawnSpirit and Cleanup remove it
            case NPC_CORRUPT_FORCE:
                _treants.Add(summon);
                Mechanic::TrackUnit(me, summon);
                break;
            case NPC_SHADE_OF_THE_CURSE:
                Mechanic::TrackUnit(me, summon);
                break;
            default:
                break;
        }
        BossAI::JustSummoned(summon);
    }

    void SummonedCreatureDespawn(Creature* summon) override
    {
        ObjectGuid const guid = summon->GetGUID();
        _treants.Remove(guid);
        if (guid == _shade)
            EndShade("despawned", false);
        BossAI::SummonedCreatureDespawn(summon);
    }

    void SummonedCreatureDies(Creature* summon, Unit* killer) override
    {
        if (summon->GetGUID() == _spirit)
            SpiritDied(summon, killer);
        else if (summon->GetGUID() == _shade)
        {
            ++_shadeStopped;
            EndShade("killed", false);
        }
    }

    void DoAction(int32 action) override
    {
        if (!me->IsEngaged())
            return;
        switch (action)
        {
            case ACTION_SHADE_STOPPED:
                if (_shadeRun.active)
                {
                    ++_shadeStopped;
                    EndShade("stopped", true);
                }
                break;
            case ACTION_SHADE_FINISHED:
                if (_shadeRun.active)
                {
                    FinishRun(true);
                    EndShade("finished", true);
                }
                break;
            case ACTION_TREANT_REACHED:
            {
                ++_reachedCount;
                Creature* spirit = Spirit();
                Log("treant-reached", Acore::StringFormat("n={} spirit-hp={}", _reachedCount,
                    spirit ? spirit->GetHealth() : 0));
                break;
            }
            default:
                break;
        }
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
        if (spell && spell->Id == SPELL_TWISTED && _body.active)
        {
            _body.active = false;
            ++_twistedStopped;
            Creature* spirit = Spirit();
            Log("twisted-stopped", Acore::StringFormat("pulses={} spirit-hp={}", _body.pulses,
                spirit ? spirit->GetHealth() : 0));
        }
    }

    void OnChannelFinished(SpellInfo const* spell) override
    {
        BossAI::OnChannelFinished(spell);
        if (spell && spell->Id == SPELL_TWISTED && _body.active)
            FinishRun(false);
    }

    void UpdateAI(uint32 diff) override
    {
        MaraudonRework::NoAssist(me);       // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (auto r = _bars.Check(me))       // rule 86: every tick, before any gate
            OnBarEnded(*r);
        if (!UpdateVictim())
            return;
        _fightMs += diff;
        if (!_arena.Update(me, diff))
            return;     // off the arena, or nobody on it for 10 s: evading

        UpdateChannels();
        UpdateSpirit();
        UpdateVigor();
        if (_fightMs >= _curseAt)
        {
            _curseAt += Tune::kCurseEveryMs;
            Curse();
        }
        if (_fightMs >= _spiritAt)
        {
            _spiritAt += Tune::kSpiritEveryMs;
            StepOut("timer");
        }
        if (_twistedAt && _fightMs >= *_twistedAt)
            StartTwisted();

        if (_fightMs < _lucidUntil)
            return;     // Lucid: he casts nothing and stands (S:925)
        if (_body.active || Channeling(me, SPELL_TWISTED) || _bars.Busy(me))
            return;
        if (_rootsDue && _fightMs >= _rootsRetryAt)
            StartRoots();
        if (!_bars.Busy(me) && _fightMs >= _wrathAt)
            StartWrath();
        if (!_bars.Busy(me))
            DoMeleeAttackIfReady();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // `.dbtest mara celebras`
    // ----------------------------------------------------------------------------------------------------------------
    std::string TestFire(TestMechanic mechanic)
    {
        if (!me->IsEngaged())
            return "Celebras is not in combat: pull him first.";
        switch (mechanic)
        {
            case TestMechanic::Spirit:
                if (Spirit())
                    return "a spirit is already out.";
                if (_heroic && _keeper.lost)
                    return "the keeper is lost (heroic): no more spirits.";
                return StepOut("test") ? "" : "no spirit: no floor spot.";
            case TestMechanic::Twisted:
                if (!Spirit())
                    return "no spirit out: fire `spirit` first.";
                if (_body.active)
                    return "Twisted Tranquility is already channeling.";
                _twistedAt = _fightMs;
                return "";
            case TestMechanic::Roots:
                _rootsDue = true;
                _rootsRetryAt = 0;
                return "";
            case TestMechanic::Torn:
            {
                Creature* spirit = Spirit();
                if (!spirit)
                    return "no spirit out: fire `spirit` first.";
                Unit::DealDamage(me, spirit, spirit->GetHealth(), nullptr, DIRECT_DAMAGE, SPELL_SCHOOL_MASK_NATURE,
                    nullptr, false, false, nullptr, true);
                return "";
            }
            case TestMechanic::Vigor:
                AddVigor("test");
                return "";
        }
        return "unknown mechanic.";
    }

    std::string TestState() const
    {
        Creature* spirit = Spirit();
        return Acore::StringFormat("t={}s heroic={} spirit={} (hp {}) pool={} lost={} body={} (pulses {}) shade={} "
            "(pulses {}) lucid={} vigor={} treants alive={} walking={} spirits={} finished={} torn={} twisted={} "
            "stopped={} risen={} reached={} roots={} wraths={} curses={} next spirit={}s curse={}s wrath={}s",
            _fightMs / 1000, _heroic ? 1 : 0, spirit ? 1 : 0, spirit ? spirit->GetHealth() : 0, _keeper.pool,
            _keeper.lost ? 1 : 0, _body.active ? 1 : 0, _body.pulses, _shadeRun.active ? 1 : 0, _shadeRun.pulses,
            _fightMs < _lucidUntil ? 1 : 0, _vigor, AliveTreants(), WalkingTreants(), _spirits, _finished, _torn,
            _twisted, _twistedStopped, _risen, _reachedCount, _roots, _wraths, _curses, _spiritAt / 1000,
            _curseAt / 1000, _wrathAt / 1000);
    }

private:
    struct ChannelRun
    {
        bool active = false;
        uint64 startMs = 0;
        uint32 pulses = 0;
    };

    void Log(char const* what, std::string const& detail) const
    {
        LogFiring(me, kKey, what, uint32(_fightMs), detail);
    }

    void Track(MechanicHandle handle)
    {
        if (handle)
            _live.push_back(handle);
    }

    // The players on his threat list the fight acts on (boss AoEs hit only in-combat enemies).
    std::vector<Player*> FightPlayers() const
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

    GuidSet FightGuids() const
    {
        GuidSet out;
        for (Player* p : FightPlayers())
            out.insert(p->GetGUID());
        return out;
    }

    Creature* Spirit() const
    {
        Creature* spirit = _spirit ? ObjectAccessor::GetCreature(*me, _spirit) : nullptr;
        return spirit && spirit->IsAlive() && spirit->IsInWorld() ? spirit : nullptr;
    }

    Creature* Shade() const
    {
        Creature* shade = _shade ? ObjectAccessor::GetCreature(*me, _shade) : nullptr;
        return shade && shade->IsAlive() && shade->IsInWorld() ? shade : nullptr;
    }

    // The stock guards (55107-55109) in the world, alive.
    std::vector<Creature*> Guards() const
    {
        std::vector<Creature*> out;
        auto const& store = me->GetMap()->GetCreatureBySpawnIdStore();
        for (uint32 spawnId : kGuardSpawnIds)
        {
            auto const range = store.equal_range(spawnId);
            for (auto it = range.first; it != range.second; ++it)
            {
                Creature* guard = it->second;
                if (guard && guard->IsAlive() && guard->IsInWorld() && guard->GetEntry() == NPC_CORRUPT_FORCE)
                    out.push_back(guard);
            }
        }
        return out;
    }

    // A wipe brings the guards back (a dead guard's corpse respawns; one already removed is forced).
    void RespawnGuards()
    {
        Map* map = me->GetMap();
        if (!map)
            return;
        for (uint32 spawnId : kGuardSpawnIds)
        {
            bool found = false;
            auto const range = map->GetCreatureBySpawnIdStore().equal_range(spawnId);
            for (auto it = range.first; it != range.second; ++it)
            {
                found = true;
                if (it->second && !it->second->IsAlive())
                    it->second->Respawn(true);
            }
            if (!found && map->GetCreatureRespawnTime(spawnId))
                map->ForceCreatureRespawn(spawnId);
        }
    }

    npc_corrupt_force_rework* TreantAI(Creature* treant) const
    {
        return treant && treant->IsAIEnabled ? dynamic_cast<npc_corrupt_force_rework*>(treant->AI()) : nullptr;
    }

    // Every live treant counts toward the cap: the risen ones and the guards.
    uint32 AliveTreants() const
    {
        return _treants.CountAlive(me) + uint32(Guards().size());
    }

    uint32 WalkingTreants() const
    {
        uint32 n = 0;
        for (Creature* t : _treants.Alive(me))
            if (npc_corrupt_force_rework* ai = TreantAI(t); ai && ai->Walking())
                ++n;
        for (Creature* g : Guards())
            if (npc_corrupt_force_rework* ai = TreantAI(g); ai && ai->Walking())
                ++n;
        return n;
    }

    // The bots: the Shade (ranged), the treants, then him; kick his channel, then the Shade's, Wrath spare; dispel
    // the roots; heroic: stun the Shade.
    void Describe()
    {
        BossMechanics::Descriptor d;
        if (_heroic)
            d.targets.emplace_back(NPC_SHADE_OF_THE_CURSE, kKillShade, BossMechanics::Who::Ranged);
        d.targets.emplace_back(NPC_CORRUPT_FORCE, kKillTreant, BossMechanics::Who::Dps);
        d.targets.emplace_back(kEntry, kKillCelebras, BossMechanics::Who::Dps);
        d.interrupts.emplace_back(kEntry, SPELL_TWISTED, kKickTwisted, Ms(Tune::kSpiritEveryMs));
        if (_heroic)
            d.interrupts.emplace_back(NPC_SHADE_OF_THE_CURSE, SPELL_SHADE_TWISTED, kKickShade,
                Ms(Tune::kSpiritEveryMs));
        d.interrupts.emplace_back(kEntry, SPELL_WRATH_BAR, kKickWrath, Ms(Tune::kWrathEveryMs));
        d.dispels.emplace_back(uint32(SPELL_ROOTS), kDispelRoots);
        if (_heroic)
            d.controls.push_back(BossMechanics::ControlEntry::Kinds(NPC_SHADE_OF_THE_CURSE,
                uint8(BossMechanics::ControlBit(BossMechanics::ControlKind::Stun)), BossMechanics::kControlFull));
        Mechanic::Describe(me, std::move(d));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The Keeper Within
    // ----------------------------------------------------------------------------------------------------------------

    // 15 yd from him on the floor (a random bearing; the floor filter slides a wet or walled point inward).
    std::optional<Position> SpiritSpot(float& bearing) const
    {
        FloorFilter const filter = FloorFilterFor(SLOT_CELEBRAS, me->GetPositionZ());
        Vec2 const center = PlaneAt(me->GetPosition());
        for (uint32 i = 0; i < Tune::kSpiritTries; ++i)
        {
            float const b = frand(0.f, DungeonKit::kTwoPi);
            std::optional<Position> at = FloorAtBearing(me, filter, center, b, Tune::kSpiritDistYd);
            if (!at || at->GetExactDist2d(me) < Tune::kSpiritDistYd * 0.5f)
                continue;   // no floor, or slid most of the way back in: another bearing
            bearing = b;
            return at;
        }
        // The fallback: toward the island's centroid (floor on every bearing, NM 5.5).
        bearing = DungeonKit::BearingTo(center, kCelebrasIsland.XY());
        return FloorAtBearing(me, filter, center, bearing, Tune::kSpiritDistYd);
    }

    bool StepOut(char const* why)
    {
        if (_heroic && _keeper.lost)
            return false;
        if (Spirit())
            DespawnSpirit();
        float bearing = 0.f;
        std::optional<Position> spot = SpiritSpot(bearing);
        if (!spot)
        {
            Log("spirit-no-spot", why);
            return false;
        }
        spot->SetOrientation(DungeonKit::BearingTo(PlaneAt(*spot), PlaneAt(me->GetPosition())));
        Creature* spirit = me->SummonCreature(NPC_SPIRIT_OF_CELEBRAS, *spot, TEMPSUMMON_MANUAL_DESPAWN);
        if (!spirit)
        {
            Log("spirit-refused", why);
            return false;
        }
        _spirit = spirit->GetGUID();
        _spiritBearing = bearing;
        _spiritSpot = *spot;
        _spiritUntil = _fightMs + Tune::kSpiritChannelMs;
        _healAt = _fightMs + Tune::kHealTickMs;
        ++_spirits;
        DungeonKit::Flex::SetHealth(spirit, _keeper.MaxHealth(), true);
        if (_heroic)
            spirit->SetHealth(std::max<uint32>(1, std::min(_keeper.StepOutHealth(), spirit->GetMaxHealth())));
        spirit->CastSpell(spirit, SPELL_TRANQUILITY, true);
        if (spirit->IsAIEnabled)
            spirit->AI()->Talk(SAY_SPIRIT);
        me->CastSpell(me, SPELL_STEP_OUT, true);

        // The healer's circle (section 10 #26 A: the healer bot only).
        EndKeeperStack();
        MechanicRef ref = Mechanic::Stack(me, BossMechanics::Anchor(*spot), Tune::kHealCircleYd,
            Ms(Tune::kHealCircleWarnMs));
        if (ref.IsValid())
        {
            BossMechanics::Eligibility healer;
            healer.roles = BossMechanics::Role::Healer;
            healer.playersOnly = true;
            ref.Eligible(healer).Persistent(Ms(Tune::kSpiritChannelMs), Ms(Tune::kHealTickMs)).Within(_bounds)
                .Tag(TAG_KEEPER);
            _keeperStack = ref.Handle();
        }

        Wave(spirit);
        _twistedAt = _fightMs + Tune::kTwistedLeadMs;
        _rootsDue = true;
        _rootsRetryAt = 0;
        Log("spirit", Acore::StringFormat("n={} why={} at=({:.1f},{:.1f}) bearing={:.2f} hp={} treants={} walking={}",
            _spirits, why, spot->GetPositionX(), spot->GetPositionY(), bearing, spirit->GetHealth(), AliveTreants(),
            WalkingTreants()));
        return true;
    }

    // Tear It Down (S:898-908): wave 1 is the living guards (no top-up); later waves rise to the cap.
    void Wave(Creature* spirit)
    {
        if (_wave++ == 0)
        {
            uint32 sent = 0;
            for (Creature* guard : Guards())
                if (npc_corrupt_force_rework* ai = TreantAI(guard))
                {
                    ai->GoForSpirit(spirit);
                    ++sent;
                }
            Log("wave", Acore::StringFormat("n=1 guards={}", sent));
            return;
        }
        uint32 const count = RiseCount(AliveTreants());
        std::array<float, Tune::kTreantsPerWave> const bearings = RiseBearings(_spiritBearing);
        // The middle one first: a short wave keeps the straight-out bearing.
        std::array<uint32, Tune::kTreantsPerWave> const order{ { 1, 0, 2 } };
        FloorFilter const filter = FloorFilterFor(SLOT_CELEBRAS, me->GetPositionZ());
        Vec2 const from = PlaneAt(_spiritSpot);
        uint32 risen = 0;
        for (uint32 i = 0; i < count && i < order.size(); ++i)
        {
            std::optional<Position> at = FloorAtBearing(me, filter, from, bearings[order[i]], Tune::kTreantRiseYd);
            if (!at)
                continue;
            at->SetOrientation(DungeonKit::BearingTo(PlaneAt(*at), from));
            Creature* treant = me->SummonCreature(NPC_CORRUPT_FORCE, *at, TEMPSUMMON_CORPSE_TIMED_DESPAWN,
                Tune::kTreantCorpseMs);
            if (!treant)
                continue;
            DungeonKit::Flex::SetHealth(treant, Tune::kTreantHealth(_heroic), true);
            treant->CastSpell(treant, SPELL_RISE, true);
            if (npc_corrupt_force_rework* ai = TreantAI(treant))
                ai->GoForSpirit(spirit);
            ++risen;
        }
        _risen += risen;
        Log("wave", Acore::StringFormat("n={} risen={} wanted={} alive={}", _wave, risen, count, AliveTreants()));
    }

    // Tranquility's heal ticks, and the finish at the channel's end.
    void UpdateSpirit()
    {
        Creature* spirit = Spirit();
        if (!spirit)
            return;
        while (_fightMs >= _healAt && _healAt <= _spiritUntil)
        {
            _healAt += Tune::kHealTickMs;
            for (Player* p : FightPlayers())
                if (p->GetExactDist(spirit) <= Tune::kHealCircleYd)
                    spirit->CastSpell(p, SPELL_TRANQUILITY_HEAL, true);
        }
        if (_fightMs < _spiritUntil)
            return;
        // His channel's last pulse lands with its end (OnChannelFinished): wait for it, a moment at most.
        if (_body.active && _fightMs < _spiritUntil + Tune::kChannelLostGraceMs)
            return;
        FinishSpirit(spirit);
    }

    // A finished channel (S:924-926): 8% off him, Lucid, heroic banks the pool.
    void FinishSpirit(Creature* spirit)
    {
        StopBody("spirit-done");
        EndShade("spirit-done", true);
        _twistedAt.reset();
        uint32 const left = spirit->GetHealth();
        uint32 const burn = BurnAmount(me->GetMaxHealth(), me->GetHealth());
        if (burn)
            me->ModifyHealth(-int32(burn));
        me->CastSpell(me, SPELL_BURN, true);
        me->CastSpell(me, SPELL_LUCID, true);
        _lucidUntil = _fightMs + Tune::kLucidMs;
        _keeper.Finished(left);
        ++_finished;
        Talk(SAY_LUCID);
        Log("spirit-finished", Acore::StringFormat("n={} left={} burn={} pool={} boss-hp={:.1f}%", _finished, left,
            burn, _keeper.pool, me->GetHealthPct()));
        DespawnSpirit();
    }

    // A spirit torn down (normal: 20% and a Vigor stack) or the keeper lost (heroic: 40%, Vigor every 10 s, no more
    // spirits).
    void SpiritDied(Creature* spirit, Unit* killer)
    {
        _spirit.Clear();
        EndKeeperStack();
        spirit->DespawnOrUnsummon(Milliseconds(2000));
        StopBody("spirit-died");
        EndShade("spirit-died", true);
        _twistedAt.reset();
        ++_torn;
        DungeonKit::RegistryHitSpec spec;
        spec.pct = Tune::kTornPct(_heroic);
        spec.tankPct = spec.pct;
        spec.school = SPELL_SCHOOL_SHADOW;
        spec.spellId = SPELL_TORN_HIT;
        spec.weakened = false;
        spec.tag = TAG_TORN;
        Track(DungeonKit::RegistryHit(me, FightGuids(), spec));
        if (_heroic)
        {
            _keeper.Died();
            _vigorLostAt = _fightMs + Tune::kVigorLostEveryMs;
            Talk(EMOTE_KEEPER_LOST);
        }
        else
            Talk(YELL_TORN);
        AddVigor(_heroic ? "keeper-lost" : "torn");
        Log(_heroic ? "keeper-lost" : "spirit-torn", Acore::StringFormat("n={} killer={} pct={:.0f} vigor={}", _torn,
            killer ? killer->GetName() : "none", spec.pct, _vigor));
    }

    void DespawnSpirit()
    {
        EndKeeperStack();
        if (Creature* spirit = _spirit ? ObjectAccessor::GetCreature(*me, _spirit) : nullptr)
            spirit->DespawnOrUnsummon();
        _spirit.Clear();
    }

    void EndKeeperStack()
    {
        if (_keeperStack)
            Mechanic::Cancel(me, _keeperStack);
        _keeperStack = MechanicHandle();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Twisted Tranquility (and the heroic Shade)
    // ----------------------------------------------------------------------------------------------------------------
    void StartTwisted()
    {
        Creature* spirit = Spirit();
        if (!spirit || _body.active || _fightMs + Tune::kTwistedPulseMs > _spiritUntil)
        {
            _twistedAt.reset();     // no spirit, or too late for a pulse
            return;
        }
        if (_bars.Busy(me))
            _bars.Cancel(me);       // his own stop: never a kick
        if (me->HasUnitState(UNIT_STATE_CASTING))
            me->InterruptNonMeleeSpells(false);
        SpellCastResult const result = me->CastSpell(spirit, SPELL_TWISTED, kChannelCastFlags);
        if (result != SPELL_CAST_OK)
        {
            Log("twisted-refused", Acore::StringFormat("result={}", uint32(result)));
            _twistedAt = _fightMs + Tune::kTwistedRetryMs;
            return;
        }
        _twistedAt.reset();
        _body = { true, _fightMs, 0 };
        ++_twisted;
        Talk(EMOTE_TWISTED);
        if (_heroic)
            SpawnShade(spirit);
        Log("twisted", Acore::StringFormat("n={} spirit-hp={} vigor={}", _twisted, spirit->GetHealth(), _vigor));
    }

    // Heroic (S:1003-1010): 30 yd from him on the far side from the spirit.
    void SpawnShade(Creature* spirit)
    {
        EndShade("replaced", true);
        FloorFilter const filter = FloorFilterFor(SLOT_CELEBRAS, me->GetPositionZ());
        Vec2 const center = PlaneAt(me->GetPosition());
        std::optional<Position> at = FloorAtBearing(me, filter, center, ShadeBearing(_spiritBearing),
            Tune::kShadeDistYd);
        if (!at)
        {
            Log("shade-no-spot", "");
            return;
        }
        at->SetOrientation(DungeonKit::BearingTo(PlaneAt(*at), PlaneAt(spirit->GetPosition())));
        Creature* shade = me->SummonCreature(NPC_SHADE_OF_THE_CURSE, *at, TEMPSUMMON_CORPSE_TIMED_DESPAWN, 5000);
        if (!shade)
            return;
        _shade = shade->GetGUID();
        ++_shades;
        auto* ai = shade->IsAIEnabled ? dynamic_cast<npc_shade_of_the_curse_rework*>(shade->AI()) : nullptr;
        if (!ai || !ai->Channel(spirit))
        {
            Log("shade-refused", "");
            _shade.Clear();
            shade->DespawnOrUnsummon();
            return;
        }
        _shadeRun = { true, _fightMs, 0 };
        Log("shade", Acore::StringFormat("n={} at=({:.1f},{:.1f})", _shades, at->GetPositionX(), at->GetPositionY()));
    }

    // The pulses by the clock (the third lands with the channel's end), and a channel gone with no hook.
    void UpdateChannels()
    {
        if (_body.active)
        {
            uint32 const due = PulsesDueByTimer(_fightMs - _body.startMs);
            while (_body.active && _body.pulses < due)
                Pulse(false);
            if (_body.active && !Channeling(me, SPELL_TWISTED)
                && _fightMs - _body.startMs >= Tune::kChannelLostGraceMs)
            {
                _body.active = false;
                Log("twisted-lost", Acore::StringFormat("pulses={}", _body.pulses));
            }
        }
        if (_shadeRun.active)
        {
            uint32 const due = PulsesDueByTimer(_fightMs - _shadeRun.startMs);
            while (_shadeRun.active && _shadeRun.pulses < due)
                Pulse(true);
            if (_shadeRun.active && !Channeling(Shade(), SPELL_SHADE_TWISTED)
                && _fightMs - _shadeRun.startMs >= Tune::kChannelLostGraceMs)
            {
                ++_shadeStopped;
                EndShade("lost", true);
            }
        }
    }

    // A channel that ran its course: the pulses still owed (the third), the run closed first (a pulse that kills the
    // spirit must not cut a channel already finishing).
    void FinishRun(bool shade)
    {
        ChannelRun& run = shade ? _shadeRun : _body;
        uint32 const owed = Tune::kTwistedPulses - std::min(run.pulses, Tune::kTwistedPulses);
        run.active = false;
        for (uint32 i = 0; i < owed; ++i)
            Pulse(shade);
    }

    // A pulse: the percent on everyone (his scaled by Cursed Vigor, the Shade's not), the slow, the bite on the spirit.
    void Pulse(bool shade)
    {
        ChannelRun& run = shade ? _shadeRun : _body;
        ++run.pulses;
        float const pct = Tune::kTwistedPct(_heroic) * (shade ? 1.f : VigorFactor(_vigor));
        DungeonKit::RegistryHitSpec spec;
        spec.pct = pct;
        spec.tankPct = pct;
        spec.school = SPELL_SCHOOL_NATURE;
        spec.spellId = SPELL_TWISTED_HIT;
        spec.weakened = false;
        spec.rider = SPELL_TWISTED_SLOW;
        spec.tag = shade ? TAG_SHADE_TWISTED : TAG_TWISTED;
        Track(DungeonKit::RegistryHit(me, FightGuids(), spec));
        if (shade)
            ++_shadePulses;
        else
            ++_pulses;
        if (Creature* spirit = Spirit())
            Unit::DealDamage(me, spirit, Tune::kTwistedSpirit(_heroic), nullptr, DIRECT_DAMAGE,
                SPELL_SCHOOL_MASK_NATURE, nullptr, false, false, nullptr, true);     // may kill it: SpiritDied
    }

    // His own stop (the spirit is done or dead): never a kick.
    void StopBody(char const* why)
    {
        if (!_body.active)
            return;
        _body.active = false;
        if (Channeling(me, SPELL_TWISTED))
            me->InterruptSpell(CURRENT_CHANNELED_SPELL);
        Log("twisted-cut", Acore::StringFormat("why={} pulses={}", why, _body.pulses));
    }

    // The Shade goes back into him (S:1009): its channel over (any way) or its death.
    void EndShade(char const* why, bool despawn)
    {
        bool const wasActive = _shadeRun.active;
        _shadeRun.active = false;
        Creature* shade = _shade ? ObjectAccessor::GetCreature(*me, _shade) : nullptr;
        _shade.Clear();
        if (shade && despawn && shade->IsAlive())
        {
            if (Channeling(shade, SPELL_SHADE_TWISTED))
                shade->InterruptSpell(CURRENT_CHANNELED_SPELL);     // the run is closed: its hook changes nothing
            shade->DespawnOrUnsummon();
        }
        if (wasActive || shade)
            Log("shade-end", Acore::StringFormat("why={} pulses={}", why, _shadeRun.pulses));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Cursed Vigor
    // ----------------------------------------------------------------------------------------------------------------
    uint32 VigorSpell() const { return _heroic ? SPELL_VIGOR_H : SPELL_VIGOR; }

    void AddVigor(char const* why)
    {
        bool const uncapped = _heroic && _keeper.lost;
        uint32 const next = VigorNext(_vigor, uncapped);
        if (next == _vigor)
        {
            if (uncapped && !_ceilingLogged)
            {
                _ceilingLogged = true;
                Log("vigor-ceiling", Acore::StringFormat("stacks={} (RB-121 technical ceiling)", _vigor));
            }
            return;
        }
        _vigor = next;
        ApplyVigor();
        Log("vigor", Acore::StringFormat("why={} stacks={}", why, _vigor));
    }

    // Rule 25: the stacks are reasserted every second (a purge, a lost aura).
    void ApplyVigor()
    {
        if (!_vigor)
            return;
        Aura* aura = me->GetAura(VigorSpell());
        if (!aura)
            aura = me->AddAura(VigorSpell(), me);
        if (aura && aura->GetStackAmount() != _vigor)
            aura->SetStackAmount(uint8(std::min<uint32>(_vigor, 255)));
    }

    void UpdateVigor()
    {
        if (_heroic && _keeper.lost && _fightMs >= _vigorLostAt)
        {
            _vigorLostAt += Tune::kVigorLostEveryMs;
            AddVigor("keeper-lost");
        }
        if (_fightMs >= _vigorCheckAt)
        {
            _vigorCheckAt = _fightMs + Tune::kVigorReassertMs;
            ApplyVigor();
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Curse, roots, Wrath
    // ----------------------------------------------------------------------------------------------------------------
    void Curse()
    {
        ++_curses;
        DungeonKit::RegistryHitSpec spec;
        spec.pct = Tune::kCursePct(_heroic) * VigorFactor(_vigor);
        spec.tankPct = spec.pct;
        spec.school = SPELL_SCHOOL_SHADOW;
        spec.spellId = SPELL_CURSE_HIT;
        spec.weakened = false;
        spec.tag = TAG_WRATH;
        Track(DungeonKit::RegistryHit(me, FightGuids(), spec));
    }

    // A random player, the tank included (rule 93), never one already rooted.
    void StartRoots()
    {
        DungeonKit::PickRule rule = RandomPlayerRule();
        for (Player* p : FightPlayers())
            if (p->HasAura(SPELL_ROOTS))
                rule.exclude.push_back(p->GetGUID().GetRawValue());
        std::vector<Player*> const picks = DungeonKit::PickPlayers(me, rule, 1);
        if (picks.empty())
        {
            _rootsDue = false;
            return;
        }
        if (_bars.Start(me, picks.front(), kRootsBar) == DungeonKit::BarStart::Started)
            _rootsDue = false;
        else
            _rootsRetryAt = _fightMs + DungeonKit::BarLatch::RetryMs(kRootsBar);
    }

    void StartWrath()
    {
        Unit* victim = me->GetVictim();
        if (!victim)
            return;
        if (_bars.Start(me, victim, kWrathBar) == DungeonKit::BarStart::Started)
            _wrathAt = _fightMs + Tune::kWrathEveryMs;
        else
            _wrathAt = _fightMs + DungeonKit::BarLatch::RetryMs(kWrathBar);
    }

    void OnBarEnded(DungeonKit::BarResult const& r)
    {
        Unit* target = r.target ? ObjectAccessor::GetUnit(*me, ObjectGuid(r.target)) : nullptr;
        if (r.spell == SPELL_ROOTS_BAR)
        {
            if (r.Landed() && target && target->IsAlive())
            {
                me->CastSpell(target, SPELL_ROOTS, true);
                ++_roots;
                Log("roots", Acore::StringFormat("target={}", target->GetName()));
            }
            else if (!r.Landed() && me->IsEngaged())
            {
                _rootsDue = true;       // a must-land bar: again
                _rootsRetryAt = _fightMs + (r.retryMs ? r.retryMs : DungeonKit::BarLatch::RetryMs(kRootsBar));
            }
            return;
        }
        if (r.spell != SPELL_WRATH_BAR || !r.Landed() || !target || !target->IsAlive())
            return;
        ++_wraths;
        DungeonKit::RegistryHitSpec spec;
        spec.pct = Tune::kWrathPct(_heroic) * VigorFactor(_vigor);
        spec.tankPct = spec.pct;
        spec.school = SPELL_SCHOOL_NATURE;
        spec.spellId = SPELL_WRATH_HIT;
        spec.weakened = false;
        spec.tag = TAG_WRATH;
        Track(DungeonKit::RegistryHit(me, GuidSet{ target->GetGUID() }, spec));
    }

    // RB-1: every aura, shape, unit, latch and clock of a pull, in one place (reset, evade, death, a new pull).
    void Cleanup()
    {
        if (me->IsAlive())
            _bars.Cancel(me);
        _bars.Reset();
        StopBody("cleanup");
        EndShade("cleanup", true);
        DespawnSpirit();
        for (MechanicHandle const& handle : _live)
            Mechanic::Cancel(me, handle);
        _live.clear();
        _treants.DespawnAll(me);
        me->RemoveAurasDueToSpell(SPELL_VIGOR);
        me->RemoveAurasDueToSpell(SPELL_VIGOR_H);
        me->RemoveAurasDueToSpell(SPELL_LUCID);
        _body = {};
        _shadeRun = {};
        _twistedAt.reset();
        _rootsDue = false;
        _rootsRetryAt = 0;
        _lucidUntil = 0;
        _vigor = 0;
        _vigorLostAt = 0;
        _vigorCheckAt = 0;
        _ceilingLogged = false;
        _wave = 0;
        _keeper = Keeper::For(_heroic);
        _spirits = _finished = _torn = _twisted = _twistedStopped = _pulses = 0;
        _shades = _shadeStopped = _shadePulses = _risen = _reachedCount = _roots = _wraths = _curses = 0;
        _arena.Reset();
    }

    DungeonKit::ArenaGuard _arena;
    BossMechanics::SpotBounds _bounds;
    DungeonKit::BarLatch _bars{ kLogDungeon, kKey };
    MaraudonShared::SummonSet _treants;
    std::vector<MechanicHandle> _live;
    MechanicHandle _keeperStack;
    uint64 _fightMs = 0;                    // ms since the pull: every timer of the fight
    bool _heroic = false;
    Keeper _keeper;

    ObjectGuid _spirit;
    Position _spiritSpot;
    float _spiritBearing = 0.f;
    uint64 _spiritAt = 0;
    uint64 _spiritUntil = 0;
    uint64 _healAt = 0;
    uint32 _wave = 0;

    ChannelRun _body;
    ChannelRun _shadeRun;
    ObjectGuid _shade;
    std::optional<uint64> _twistedAt;

    uint64 _lucidUntil = 0;
    uint32 _vigor = 0;
    uint64 _vigorLostAt = 0;
    uint64 _vigorCheckAt = 0;
    bool _ceilingLogged = false;

    uint64 _curseAt = 0;
    uint64 _wrathAt = 0;
    bool _rootsDue = false;
    uint64 _rootsRetryAt = 0;

    uint32 _spirits = 0;
    uint32 _finished = 0;
    uint32 _torn = 0;
    uint32 _twisted = 0;
    uint32 _twistedStopped = 0;
    uint32 _pulses = 0;
    uint32 _shades = 0;
    uint32 _shadeStopped = 0;
    uint32 _shadePulses = 0;
    uint32 _risen = 0;
    uint32 _reachedCount = 0;
    uint32 _roots = 0;
    uint32 _wraths = 0;
    uint32 _curses = 0;
};

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest mara celebras <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    boss_celebras_the_cursed_rework* CelebrasAI(ChatHandler* handler)
    {
        Creature* boss = MaraudonTest::FindBoss(handler, Celebras::kEntry);
        if (!boss)
            return nullptr;
        auto* ai = boss->IsAIEnabled ? dynamic_cast<boss_celebras_the_cursed_rework*>(boss->AI()) : nullptr;
        if (!ai)
            handler->SendSysMessage("Celebras is not running boss_celebras_the_cursed_rework.");
        return ai;
    }

    bool Fire(ChatHandler* handler, boss_celebras_the_cursed_rework::TestMechanic mechanic, char const* name)
    {
        boss_celebras_the_cursed_rework* ai = CelebrasAI(handler);
        if (!ai)
            return false;
        std::string const error = ai->TestFire(mechanic);
        if (!error.empty())
        {
            handler->SendSysMessage(error);
            return false;
        }
        handler->PSendSysMessage("Celebras: {} fired. {}", name, ai->TestState());
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return MaraudonTest::ShowBossInfo(handler, Celebras::kEntry, SLOT_CELEBRAS);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_celebras_the_cursed_rework* ai = CelebrasAI(handler);
        if (!ai)
            return false;
        handler->SendSysMessage(ai->TestState());
        return true;
    }

    bool HandleSpirit(ChatHandler* handler)
    {
        return Fire(handler, boss_celebras_the_cursed_rework::TestMechanic::Spirit, "spirit");
    }

    bool HandleTwisted(ChatHandler* handler)
    {
        return Fire(handler, boss_celebras_the_cursed_rework::TestMechanic::Twisted, "twisted");
    }

    bool HandleRoots(ChatHandler* handler)
    {
        return Fire(handler, boss_celebras_the_cursed_rework::TestMechanic::Roots, "roots");
    }

    bool HandleTorn(ChatHandler* handler)
    {
        return Fire(handler, boss_celebras_the_cursed_rework::TestMechanic::Torn, "torn");
    }

    bool HandleVigor(ChatHandler* handler)
    {
        return Fire(handler, boss_celebras_the_cursed_rework::TestMechanic::Vigor, "vigor");
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info", HandleInfo, SEC_GAMEMASTER, Console::No },
            { "state", HandleState, SEC_GAMEMASTER, Console::No },
            { "spirit", HandleSpirit, SEC_GAMEMASTER, Console::No },
            { "twisted", HandleTwisted, SEC_GAMEMASTER, Console::No },
            { "roots", HandleRoots, SEC_GAMEMASTER, Console::No },
            { "torn", HandleTorn, SEC_GAMEMASTER, Console::No },
            { "vigor", HandleVigor, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_celebras_the_cursed_rework()
{
    RegisterDungeonReworkCreatureAI(boss_celebras_the_cursed_rework, MaraudonRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_corrupt_force_rework, MaraudonRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_spirit_of_celebras_rework, MaraudonRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_shade_of_the_curse_rework, MaraudonRework::kInstanceScriptName);
    MaraudonTest::RegisterBoss(kKey, TestCommands());
}
