/*
 * mod-dungeon-bosses, Razorfen Kraul D2: Death Speaker Jargba (4428), "Fight Yourself" (normal) and "No Body Is Yours"
 * (heroic). Build spec docs/dungeons/razorfen-kraul-rework.md "Death Speaker Jargba" (S:246-411); HANDOFF s3.5 D2;
 * pure rules and numbers JargbaLogic.h (tests/razorfen_kraul_jargba_test.cpp); spells, the Stolen Body row and the
 * binding apps/dbc-tools source/npcs/razorfen_kraul/death_speaker_jargba.py; texts rev_death_speaker_jargba_
 * razorfen_kraul.sql.
 *
 * The fight:
 *   - Dominate Mind (a copy of 14515, rule 84): a 2 s must-land bar at a random player who still has a body (tank and
 *     healer included), first at 10 s, then every 30 s (heroic 20 s); from 50% it takes two bodies. The yell at the
 *     cast, a boss emote per body.
 *   - The Stolen Body (301882, npc_rfk_stolen_body) is summoned at the player; the player casts Clone Me! 45204 on it
 *     (triggered, s7 #10 A); if the clone does not take, the script sets the player's native display (logged
 *     `clone-fallback`). The red mark on it, LethalGuard (it cannot die), taunt works, the swing about 8% of the tank
 *     row. The player stays in control as a spirit: Out of Body, double damage and healing, not dispellable.
 *   - The kit by role (the BM role provider; melee or ranged for the damage dealers): Borrowed Might (a 90 degree,
 *     8 yd Frontal from the body, its own target takes a tank hit), Borrowed Mending (a 2.5 s kickable bar: a heal on
 *     him, two per hold on normal), Borrowed Fury (an 8 yd circle on the body, rooted while it spins), Borrowed Aim
 *     (5 yd at a random player's feet); 3 s after the body steps out, then every 6 s (heroic Mending every 10 s).
 *   - Shared wounds: half of the body's damage taken goes to its owner, capped at 50% of the reference row a hold
 *     (heroic all of it, no cap); the tank's damage never passes (s10 R-1-A Q1 B).
 *   - Break the Hold (F26, the ledger is this file's): the spirit's damage to him plus its effective healing on
 *     players since the hold began (healing in full, R2 A; the heal side through the UnitScript below) reaches 900
 *     (heroic 21,500; s10 R1 A, RF-1 Q1 A): "No! Be still!", he reels (+25% damage taken, 5 s), the body collapses
 *     and lies 6 s for Reclaim (an owner-only Soak; the owner within reach takes Whole Again, 10 s). A normal hold
 *     not broken ends at 15 s with nothing; heroic holds never end.
 *   - The Dead Listen: 3% (heroic 5%) of the reference row to everyone every 3 s while a body is out.
 *   - Heroic, the fifth body: when no living player still has a body he yells, and 3 s later every spirit dies.
 *   - Shadow Bolt (a copy of 9613): a 3 s must-land bar at his victim between his other casts.
 *   - s7 #35 A: an owner who dies or leaves: the body collapses, no Reclaim. A wipe, an evade or his death despawn
 *     every body and strip every spirit.
 *
 * Bars run on the kit's latch (rule 86): his for Dominate Mind and Shadow Bolt, each body's for its kit. The bodies
 * live in a RazorfenKraulKit::SummonSet (W15, rule 87). Registry tags are G1's drill row 3 numbers (JargbaLogic.h).
 * Mirrored stock code (AGENTS.md credit rule): none.
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitBarLatch.h"
#include "InstanceScript.h"
#include "JargbaLogic.h"
#include "Map.h"
#include "MechanicDescriptor.h"
#include "MechanicProviders.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "RazorfenKraulKit.h"
#include "RazorfenKraulRework.h"
#include "RazorfenKraulTestCommand.h"
#include "ScriptedCreature.h"
#include "SpellInfo.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "UnitScript.h"
#include <algorithm>
#include <string>
#include <vector>

using namespace Acore::ChatCommands;
using namespace RazorfenKraulRework;
using namespace RazorfenKraulJargba;

namespace
{
    char constexpr kKey[] = "jargba";

    Milliseconds Ms(uint32 ms)
    {
        return Milliseconds(ms);
    }

    DungeonKit::BarSpec const kDominateBar{ .spell = SPELL_DOMINATE_MIND, .tag = BAR_DOMINATE,
        .name = "dominate-mind", .kickable = false, .retryMs = Tune::kDominateRetryMs };
    DungeonKit::BarSpec const kBoltBar{ .spell = SPELL_SHADOW_BOLT, .tag = BAR_BOLT, .name = "shadow-bolt",
        .kickable = false, .retryMs = 1000 };
    DungeonKit::BarSpec const kMightBar{ .spell = SPELL_MIGHT, .tag = BAR_MIGHT, .name = "borrowed-might",
        .kickable = false, .retryMs = Tune::kKitRetryMs };
    DungeonKit::BarSpec const kMendingBar{ .spell = SPELL_MENDING, .tag = BAR_MENDING, .name = "borrowed-mending",
        .kickable = true, .retryMs = Tune::kKitRetryMs };
    DungeonKit::BarSpec const kFuryBar{ .spell = SPELL_FURY, .tag = BAR_FURY, .name = "borrowed-fury",
        .kickable = false, .retryMs = Tune::kKitRetryMs };
    DungeonKit::BarSpec const kAimBar{ .spell = SPELL_AIM, .tag = BAR_AIM, .name = "borrowed-aim",
        .kickable = false, .retryMs = Tune::kKitRetryMs };

    DungeonKit::BarSpec const& KitBar(Kit kit)
    {
        switch (kit)
        {
            case Kit::Might:
                return kMightBar;
            case Kit::Mending:
                return kMendingBar;
            case Kit::Fury:
                return kFuryBar;
            case Kit::Aim:
                return kAimBar;
        }
        return kMightBar;
    }

    bool CountsAsPlayer(Player const* p)
    {
        return p && p->IsInWorld() && p->IsAlive() && !p->IsGameMaster();
    }

    int32 Amount(uint32 value)
    {
        return int32(std::max<uint32>(1, value));
    }
}

// What the Stolen Body and the heal ledger hand to Jargba's AI.
struct JargbaHost
{
    virtual ~JargbaHost() = default;
    virtual void BodyWounded(Creature* body, Unit* attacker, uint32 damage) = 0;
    virtual void BodyBarEnded(Creature* body, DungeonKit::BarResult const& r) = 0;
    virtual void SpiritHealed(Player* spirit, uint32 amount) = 0;
};

// ---------------------------------------------------------------------------------------------------------------------
// The Stolen Body (301882): inert until Jargba arms it (the `.dbtest kraul body` probe summons the same entry from a
// GM). Armed: it cannot die, it fights Jargba's group, swings for a percent of the reference row and casts its kit bar
// on its own latch when Jargba asks; its wounds and bar results go to Jargba.
// ---------------------------------------------------------------------------------------------------------------------

struct npc_rfk_stolen_body : public ScriptedAI
{
    explicit npc_rfk_stolen_body(Creature* creature) : ScriptedAI(creature), _bars{ kLogDungeon, "jargba-body" }
    {
        me->SetReactState(REACT_PASSIVE);
    }

    void Reset() override
    {
        if (!_armed)
            me->SetReactState(REACT_PASSIVE);
    }

    void Arm(Creature* jargba, Player* owner, Unit* victim)
    {
        _jargba = jargba->GetGUID();
        _owner = owner->GetGUID();
        _armed = true;
        _guard.Arm();
        me->SetReactState(REACT_AGGRESSIVE);
        DoZoneInCombat(me);
        if (victim && victim->IsAlive())
        {
            me->GetThreatMgr().AddThreat(victim, 1000.f, nullptr, true, true);
            AttackStart(victim);
        }
    }

    bool Armed() const { return _armed; }
    bool Fallen() const { return _fallen; }

    DungeonKit::BarStart StartBar(DungeonKit::BarSpec const& spec, bool root)
    {
        if (!_armed || _fallen)
            return DungeonKit::BarStart::Refused;
        if (root)
        {
            me->StopMoving();
            me->SetControlled(true, UNIT_STATE_ROOT);
            _rooted = true;
        }
        DungeonKit::BarStart const started = _bars.Start(me, nullptr, spec);
        if (started != DungeonKit::BarStart::Started)
            Unroot();
        return started;
    }

    // Broken (or its owner gone): it lies where it stands, out of the fight.
    void Collapse()
    {
        if (_fallen)
            return;
        _fallen = true;
        _bars.Cancel(me);
        Unroot();
        me->AttackStop();
        me->StopMoving();
        me->SetReactState(REACT_PASSIVE);
        me->SetControlled(true, UNIT_STATE_ROOT);
        me->SetUnitFlag(UNIT_FLAG_NON_ATTACKABLE);
        me->SetImmuneToPC(true);
        me->SetStandState(UNIT_STAND_STATE_DEAD);
    }

    void AttackStart(Unit* who) override
    {
        if (_armed && !_fallen)
            ScriptedAI::AttackStart(who);
    }

    void MoveInLineOfSight(Unit* /*who*/) override { }

    void EnterEvadeMode(EvadeReason why) override
    {
        if (_armed)
            return;     // Jargba's cleanup despawns it; an empty threat list never sends it home
        ScriptedAI::EnterEvadeMode(why);
    }

    void DamageTaken(Unit* attacker, uint32& damage, DamageEffectType /*type*/, SpellSchoolMask /*mask*/) override
    {
        if (!_armed)
            return;
        if (_fallen)
        {
            damage = 0;
            return;
        }
        uint32 const dealt = damage;
        _guard.Intercept(me, damage);   // it cannot die
        if (JargbaHost* host = Host())
            host->BodyWounded(me, attacker, dealt);
    }

    void OnSpellCast(SpellInfo const* spell) override
    {
        ScriptedAI::OnSpellCast(spell);
        if (auto r = _bars.OnSpellCast(me, spell))
            Ended(*r);
    }

    void OnSpellFailed(SpellInfo const* spell) override
    {
        ScriptedAI::OnSpellFailed(spell);
        if (auto r = _bars.OnSpellFailed(me, spell))
            Ended(*r);
    }

    void UpdateAI(uint32 /*diff*/) override
    {
        RazorfenKraulRework::NoAssist(me);     // rule 29: every boss add, every tick, before UpdateVictim
        if (!_armed || _fallen)
            return;
        if (auto r = _bars.Check(me))
            Ended(*r);
        if (!UpdateVictim())
            return;
        if (_bars.Busy(me))
            return;
        Unit* victim = me->GetVictim();
        if (!victim || !me->isAttackReady() || !me->IsWithinMeleeRange(victim))
            return;
        Creature* jargba = ObjectAccessor::GetCreature(*me, _jargba);
        Unit* owner = jargba ? static_cast<Unit*>(jargba) : static_cast<Unit*>(me);
        int32 const bp = Amount(DungeonKit::RefFlatOn(owner, victim, float(Tune::kStrikeHundredths) / 100.f));
        me->HandleEmoteCommand(EMOTE_ONESHOT_ATTACK1H);
        me->CastCustomSpell(victim, SPELL_STOLEN_STRIKE, &bp, nullptr, nullptr, true);
        me->resetAttackTimer();
    }

private:
    void Unroot()
    {
        if (_rooted && !_fallen)
            me->SetControlled(false, UNIT_STATE_ROOT);
        _rooted = false;
    }

    void Ended(DungeonKit::BarResult const& r)
    {
        Unroot();
        if (JargbaHost* host = Host())
            host->BodyBarEnded(me, r);
    }

    JargbaHost* Host() const
    {
        Creature* jargba = _armed ? ObjectAccessor::GetCreature(*me, _jargba) : nullptr;
        if (!jargba || !jargba->IsAIEnabled || !jargba->AI())
            return nullptr;
        return dynamic_cast<JargbaHost*>(jargba->AI());
    }

    DungeonKit::BarLatch _bars;
    DungeonKit::LethalGuard _guard;
    ObjectGuid _jargba;
    ObjectGuid _owner;
    bool _armed = false;
    bool _fallen = false;
    bool _rooted = false;
};

// ---------------------------------------------------------------------------------------------------------------------
// Death Speaker Jargba
// ---------------------------------------------------------------------------------------------------------------------

struct boss_death_speaker_jargba_rework : public BossAI, public JargbaHost
{
    explicit boss_death_speaker_jargba_rework(Creature* creature)
        : BossAI(creature, BOSS_JARGBA), _arena(JargbaArena(), LeashOptions(kKey)), _room(JargbaArena()),
        _bars{ kLogDungeon, kKey }
    {
    }

    void Reset() override
    {
        Cleanup("reset");
        _Reset();
        _arena.Reset();
        _bars.Reset();
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustEngagedWith(Unit* who) override
    {
        BossAI::JustEngagedWith(who);
        if (!me->IsEngaged())
            return;     // BossAI evaded
        BossMechanics::EncounterOptions options;
        options.bossStateId = BOSS_JARGBA;
        Mechanic::BeginEncounter(me, options);
        _arena.Engage(me);
        OnBossPull(me, kKey);
        _heroic = DungeonKit::IsHeroicMap(me);
        _now = 0;
        _dominateAt = Tune::kDominateFirstMs;
        _boltAt = Tune::kBoltFirstMs;
        _listenAt = 0;
        _spiritAt = 0;
        _fifthAt = 0;
        Describe();
        Talk(TEXT_AGGRO);
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        Cleanup("evade");
        _bars.Cancel(me);
        _arena.Reset();
        BossAI::EnterEvadeMode(why);
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustDied(Unit* killer) override
    {
        Talk(TEXT_DEATH);
        Cleanup("death");
        _bars.Reset();
        _arena.Reset();
        DungeonKit::LogMechanic(kLogDungeon, kKey, "death", Acore::StringFormat("killer={} t={}",
            killer ? killer->GetName() : "none", _now / 1000));
        BossAI::JustDied(killer);
    }

    void JustSummoned(Creature* summon) override
    {
        if (summon->GetEntry() == NPC_BODY)
        {
            _bodies.Add(summon);
            Mechanic::TrackUnit(me, summon);
            return;     // never BossAI's zone-in: Steal arms it
        }
        BossAI::JustSummoned(summon);
    }

    void SummonedCreatureDespawn(Creature* summon) override
    {
        if (summon->GetEntry() == NPC_BODY)
            _bodies.Remove(summon->GetGUID());
        BossAI::SummonedCreatureDespawn(summon);
    }

    // F26, the damage side: the spirit's damage to him (its pets' and totems' count as its own).
    void DamageTaken(Unit* attacker, uint32& damage, DamageEffectType type, SpellSchoolMask mask) override
    {
        BossAI::DamageTaken(attacker, damage, type, mask);
        Player* spirit = attacker ? attacker->GetCharmerOrOwnerPlayerOrPlayerItself() : nullptr;
        if (Hold* h = spirit ? HoldOf(spirit->GetGUID()) : nullptr; h && h->state == HoldState::Active)
            h->ledger.AddDamage(damage);
    }

    // F26, the healing side (rfk_jargba_heal_ledger): effective healing on a player by a spirit.
    void SpiritHealed(Player* spirit, uint32 amount) override
    {
        if (Hold* h = HoldOf(spirit->GetGUID()); h && h->state == HoldState::Active)
            h->ledger.AddHealing(amount);
    }

    // Shared wounds: half of what the body takes (heroic all of it), capped per hold; never the tank's (s10 R-1-A Q1
    // B: the tank picks the bodies up, its pets' damage counts as its own).
    void BodyWounded(Creature* body, Unit* attacker, uint32 damage) override
    {
        Hold* h = HoldOfBody(body->GetGUID());
        if (!h || h->state != HoldState::Active || !damage)
            return;
        Player* from = attacker ? attacker->GetCharmerOrOwnerPlayerOrPlayerItself() : nullptr;
        // R1 A: a chosen hit only (the attacker's victim, or a player's selected target, is the body; a pet reads its
        // own victim), never splash aimed at Jargba.
        bool const chose = attacker && (attacker->GetVictim() == body ||
            (attacker->IsPlayer() && attacker->ToPlayer()->GetTarget() == body->GetGUID()));
        if (!WoundsPass(from && BossMechanics::GetRoleProvider().Get(me, from) == BossMechanics::Role::Tank, chose))
            return;
        uint32 const share = WoundShare(damage, _heroic, h->woundsPassed, h->woundCap);
        h->woundsPassed += share;
        h->woundsPending += share;
    }

    void BodyBarEnded(Creature* body, DungeonKit::BarResult const& r) override
    {
        Hold* h = HoldOfBody(body->GetGUID());
        if (!h)
            return;
        h->kitBusy = false;
        if (!r.Landed())
        {
            CancelShape(*h);
            if (r.CountsAsKick())
                Log("mending-kicked", Acore::StringFormat("body={} owner={}", body->GetGUID().GetCounter(),
                    h->ownerName));
            else if (h->state == HoldState::Active)
            {
                h->nextKitAt = _now + std::max<uint32>(r.retryMs, Tune::kKitRetryMs);
                Log("kit-retry", Acore::StringFormat("kit={} end={}", KitName(h->kit), uint32(r.end)));
            }
            return;
        }
        h->shape = {};      // the registry resolves it on its own clock
        if (h->state != HoldState::Active)
            return;
        switch (h->kit)
        {
            case Kit::Might:
                if (Unit* victim = body->GetVictim())
                {
                    int32 const bp = Amount(DungeonKit::RefFlatOn(me, victim,
                        float(Tune::kMightTankHitHundredths(_heroic)) / 100.f));
                    body->CastCustomSpell(victim, SPELL_MIGHT_TANK_HIT, &bp, nullptr, nullptr, true);
                }
                Log("might", Acore::StringFormat("owner={}", h->ownerName));
                break;
            case Kit::Mending:
            {
                if (!MendingAllowed(h->mendings, _heroic))
                    break;
                ++h->mendings;
                int32 const bp = Amount(uint32(me->CountPctFromMaxHealth(int32(Tune::kMendingHealPct(_heroic)))));
                me->CastCustomSpell(me, SPELL_MENDING_HEAL, &bp, nullptr, nullptr, true);
                Log("mending-landed", Acore::StringFormat("owner={} heal={} n={}", h->ownerName, bp, h->mendings));
                break;
            }
            case Kit::Fury:
                Log("fury", Acore::StringFormat("owner={}", h->ownerName));
                break;
            case Kit::Aim:
                Log("aim", Acore::StringFormat("owner={}", h->ownerName));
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
    }

    void UpdateAI(uint32 diff) override
    {
        RazorfenKraulRework::NoAssist(me);     // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (!UpdateVictim())
            return;
        if (!_arena.Update(me, diff))
            return;     // off his arena, or nobody on it for 10 s: evading
        _now += diff;
        if (auto r = _bars.Check(me))       // every tick, before the gate (rule 86)
            OnBarEnded(*r);

        UpdateHolds();
        UpdateListen();
        UpdateFifth();

        if (_bars.Busy(me))
            return;
        if (_now >= _dominateAt)
            StartDominate();
        else if (_now >= _boltAt)
            StartBolt();
        if (!_bars.Busy(me))
            DoMeleeAttackIfReady();
    }

    // ---- `.dbtest kraul jargba` ----------------------------------------------------------------------------------

    std::string TestState() const
    {
        std::string out = Acore::StringFormat("heroic={} t={} holds={} bodies={} dominate-in={} bolt-in={} fifth={}",
            _heroic ? 1 : 0, _now / 1000, _holds.size(), _bodies.Size(), _dominateAt > _now ? _dominateAt - _now : 0,
            _boltAt > _now ? _boltAt - _now : 0, _fifthAt ? 1 : 0);
        for (Hold const& h : _holds)
            out += Acore::StringFormat(" | {} kit={} state={} ledger={}/{} wounds={}/{} mendings={}", h.ownerName,
                KitName(h.kit), uint32(h.state), h.ledger.Credit(_heroic), Tune::kBreakAt(_heroic), h.woundsPassed,
                h.woundCap, h.mendings);
        return out;
    }

    bool TestSteal(Player* player)
    {
        if (!me->IsInCombat() || !CountsAsPlayer(player) || HoldOf(player->GetGUID()))
            return false;
        return Steal(player);
    }

    bool TestBreak()
    {
        for (Hold& h : _holds)
            if (h.state == HoldState::Active)
            {
                Break(h);
                return true;
            }
        return false;
    }

    uint32 TestKit()
    {
        uint32 n = 0;
        for (Hold& h : _holds)
            if (h.state == HoldState::Active && !h.kitBusy)
            {
                h.nextKitAt = _now;
                ++n;
            }
        return n;
    }

    void TestListen() { Listen(); }

    void TestFifth()
    {
        if (!_fifthAt)
            SpeakFifth();
    }

private:
    struct Hold
    {
        ObjectGuid owner;
        ObjectGuid body;
        std::string ownerName;
        Kit kit = Kit::Might;
        HoldState state = HoldState::Active;
        uint32 startAt = 0;
        uint32 nextKitAt = 0;
        uint32 endAt = 0;               // Fallen / Collapsed: the body goes
        uint32 mendings = 0;
        uint32 woundsPassed = 0;
        uint32 woundsPending = 0;
        uint32 woundCap = 0;            // 0: no cap (heroic)
        bool kitBusy = false;
        HoldLedger ledger;
        BossMechanics::MechanicHandle shape;
        BossMechanics::MechanicHandle reclaim;
    };

    void Log(char const* mechanic, std::string const& detail = {})
    {
        DungeonKit::LogMechanic(kLogDungeon, kKey, mechanic, Acore::StringFormat("hp={} t={}{}{}",
            uint32(me->GetHealthPct()), _now / 1000, detail.empty() ? "" : " ", detail));
    }

    Hold* HoldOf(ObjectGuid owner)
    {
        for (Hold& h : _holds)
            if (h.owner == owner && h.state != HoldState::Done)
                return &h;
        return nullptr;
    }

    Hold* HoldOfBody(ObjectGuid body)
    {
        for (Hold& h : _holds)
            if (h.body == body && h.state != HoldState::Done)
                return &h;
        return nullptr;
    }

    Creature* BodyOf(Hold const& h) const
    {
        return ObjectAccessor::GetCreature(*me, h.body);
    }

    static npc_rfk_stolen_body* BodyAI(Creature* body)
    {
        if (!body || !body->IsAIEnabled || !body->AI())
            return nullptr;
        return dynamic_cast<npc_rfk_stolen_body*>(body->AI());
    }

    Player* OwnerOf(Hold const& h) const
    {
        Player* p = ObjectAccessor::GetPlayer(me->GetMap(), h.owner);
        return p && p->IsInWorld() && p->GetMap() == me->GetMap() ? p : nullptr;
    }

    std::vector<Player*> LivingPlayers() const
    {
        std::vector<Player*> out;
        for (auto const& ref : me->GetMap()->GetPlayers())
        {
            Player* p = ref.GetSource();
            if (CountsAsPlayer(p) && me->IsWithinDist(p, Tune::kListenRangeYd))
                out.push_back(p);
        }
        return out;
    }

    void Describe()
    {
        using BossMechanics::IgnoreEntry;
        using BossMechanics::InterruptEntry;
        using BossMechanics::TargetEntry;
        using BossMechanics::Who;
        BossMechanics::Descriptor d;
        // The kick table: Borrowed Mending is the one kick (a reward on normal, expected on heroic); Dominate Mind,
        // Shadow Bolt and the body kits must land (do-not-kick).
        d.interrupts.emplace_back(NPC_BODY, SPELL_MENDING, uint8(_heroic ? 2 : 1),
            Ms(KitEveryMs(Kit::Mending, _heroic)));
        for (uint32 spell : { uint32(SPELL_DOMINATE_MIND), uint32(SPELL_SHADOW_BOLT) })
            d.interrupts.emplace_back(NPC_JARGBA, spell, uint8(0));
        for (uint32 spell : { uint32(SPELL_MIGHT), uint32(SPELL_FURY), uint32(SPELL_AIM) })
            d.interrupts.emplace_back(NPC_BODY, spell, uint8(0));
        // The digest: DPS leave the bodies alone; the tank picks each one up (designer question 2: rule 34). R-1-A M1,
        // RF-1 MJ-1: KicksOk keeps the body's listed casts (Borrowed Mending) kickable by the DPS (the bodies are stun
        // immune), while every other pass (targets, attackers, AoE counts, pet recall) keeps the ignore, so no swing,
        // pet or splash reaches the shared wounds; the 3.3.5 kicks deal no damage.
        d.ignores.push_back(IgnoreEntry(NPC_BODY).For(Who::Dps).KicksOk());
        // CLEAR1 (2026-12-12): only bodies not yet on his victim (TankPicksUpBody), so the tank's own Might body,
        // armed on the tank, never pins it off Jargba. Guids only in the lambda (MechanicDescriptor.h, Custom).
        ObjectGuid const jargbaGuid = me->GetGUID();
        d.targets.emplace_back(NPC_BODY, int8(2), Who::Tank,
            BossMechanics::Condition::Custom([jargbaGuid](Unit const* body)
            {
                if (!body || !body->IsInWorld())
                    return false;
                Creature const* jargba = body->GetMap()->GetCreature(jargbaGuid);
                Unit const* tank = jargba ? jargba->GetVictim() : nullptr;
                return TankPicksUpBody(tank && body->GetVictim() == tank);
            }));
        Mechanic::Describe(me, std::move(d));
    }

    // ---- Dominate Mind and the bodies ---------------------------------------------------------------------------

    // Rule 5: a random pick stands on his floor (the arena's box and z band: never the west ledge's drop below).
    DungeonKit::PickRule FloorRule() const
    {
        DungeonKit::PickRule rule = RandomPlayerRule(Tune::kDominateRangeYd);
        for (auto const& ref : me->GetMap()->GetPlayers())
            if (Player* p = ref.GetSource())
                if (!_room.Contains(DungeonKit::Vec2{ p->GetPositionX(), p->GetPositionY() }, p->GetPositionZ()))
                    rule.exclude.push_back(p->GetGUID().GetRawValue());
        return rule;
    }

    DungeonKit::PickRule FreeBodyRule() const
    {
        DungeonKit::PickRule rule = FloorRule();
        for (Hold const& h : _holds)
            if (h.state != HoldState::Done)
                rule.exclude.push_back(h.owner.GetRawValue());
        return rule;
    }

    void StartDominate()
    {
        Player* target = DungeonKit::PickPlayer(me, FreeBodyRule());
        if (!target)
        {
            _dominateAt = _now + Tune::kDominateRetryMs;   // nobody has a body left (heroic: the fifth body comes)
            return;
        }
        DungeonKit::BarStart const started = _bars.Start(me, target, kDominateBar);
        if (started != DungeonKit::BarStart::Started)
        {
            _dominateAt = _now + _bars.RetryMs(kDominateBar);
            return;
        }
        _dominateAt = _now + Tune::kDominateEveryMs(_heroic);
        Talk(TEXT_DOMINATE);
        Log("dominate-cast", Acore::StringFormat("target={}", target->GetName()));
    }

    void StartBolt()
    {
        Unit* victim = me->GetVictim();
        if (!victim || _bars.Start(me, victim, kBoltBar) != DungeonKit::BarStart::Started)
        {
            _boltAt = _now + _bars.RetryMs(kBoltBar);
            return;
        }
        _boltAt = _now + Tune::kBoltEveryMs;
    }

    void OnBarEnded(DungeonKit::BarResult const& r)
    {
        if (r.tag == BAR_DOMINATE)
        {
            if (!r.Landed())
            {
                _dominateAt = _now + std::max<uint32>(r.retryMs, Tune::kDominateRetryMs);
                Log("dominate-lost", Acore::StringFormat("end={}", uint32(r.end)));
                return;
            }
            uint32 const count = BodiesFor(uint32(me->GetHealthPct()));
            uint32 taken = 0;
            Player* first = ObjectAccessor::GetPlayer(me->GetMap(), ObjectGuid(r.target));
            if (CountsAsPlayer(first) && !HoldOf(first->GetGUID()) && Steal(first))
                ++taken;
            while (taken < count)
            {
                Player* next = DungeonKit::PickPlayer(me, FreeBodyRule());
                if (!next || !Steal(next))
                    break;
                ++taken;
            }
            Log("dominate", Acore::StringFormat("bodies={} wanted={}", taken, count));
            return;
        }
        if (r.tag == BAR_BOLT && r.Landed())
        {
            Unit* victim = ObjectAccessor::GetUnit(*me, ObjectGuid(r.target));
            if (victim && victim->IsAlive())
            {
                int32 const bp = Amount(DungeonKit::RefFlatOn(me, victim,
                    float(Tune::kBoltHundredths(_heroic)) / 100.f));
                me->CastCustomSpell(victim, SPELL_SHADOW_BOLT_HIT, &bp, nullptr, nullptr, true);
            }
        }
        else if (r.tag == BAR_BOLT)
            _boltAt = std::min(_boltAt, _now + std::max<uint32>(r.retryMs, 1000));
    }

    bool Steal(Player* player)
    {
        TempSummon* body = me->SummonCreature(NPC_BODY, player->GetPosition(), TEMPSUMMON_MANUAL_DESPAWN);
        npc_rfk_stolen_body* ai = BodyAI(body);
        if (!body || !ai)
        {
            if (body)
                body->DespawnOrUnsummon();
            Log("steal-failed", Acore::StringFormat("target={}", player->GetName()));
            return false;
        }
        body->SetLevel(me->GetLevel());
        body->SetMaxHealth(std::max<uint32>(1, player->GetMaxHealth()));
        body->SetFullHealth();
        // s7 #10 A: the player casts Clone Me! on the body (triggered); the fallback is the player's native display.
        bool cloned = false;
        uint32 result = 0;
        if (!Tune::kCloneFallbackOnly)
        {
            result = uint32(player->CastSpell(body, SPELL_CLONE_ME, true));
            cloned = result == uint32(SPELL_CAST_OK) && body->HasAura(SPELL_CLONE_ME);
        }
        if (!cloned)
        {
            body->SetDisplayId(player->GetNativeDisplayId());
            Log("clone-fallback", Acore::StringFormat("target={} result={}", player->GetName(), result));
        }
        body->CastSpell(body, SPELL_BODY_MARK, true);
        body->CastSpell(body, SPELL_STEP_OUT, true);

        BossMechanics::Role const role = BossMechanics::GetRoleProvider().Get(me, player);
        Hold h;
        h.owner = player->GetGUID();
        h.body = body->GetGUID();
        h.ownerName = player->GetName();
        h.kit = KitFor(role == BossMechanics::Role::Tank, role == BossMechanics::Role::Healer,
            BossMechanics::IsMeleeDamageDealer(player));
        h.startAt = _now;
        h.nextKitAt = _now + Tune::kKitFirstMs;
        uint32 const capPct = Tune::kWoundCapPct(_heroic);
        h.woundCap = capPct ? std::max<uint32>(1, DungeonKit::RefFlatOn(me, player, float(capPct))) : 0;
        _holds.push_back(h);

        me->CastSpell(player, SPELL_OUT_OF_BODY, true);
        Talk(TEXT_TAKES, player);
        ai->Arm(me, player, me->GetVictim());
        if (_listenAt <= _now)
            _listenAt = _now + Tune::kListenEveryMs;
        Log("steal", Acore::StringFormat("target={} kit={} cloned={} bodies={}", player->GetName(), KitName(h.kit),
            cloned ? 1 : 0, _bodies.Size()));
        return true;
    }

    // ---- the holds ------------------------------------------------------------------------------------------------

    void UpdateHolds()
    {
        bool const refresh = _now >= _spiritAt;
        if (refresh)
            _spiritAt = _now + Tune::kSpiritRefreshMs;
        for (Hold& h : _holds)
        {
            Player* owner = OwnerOf(h);
            Creature* body = BodyOf(h);
            bool const ownerHere = owner && owner->IsAlive();
            if (h.state == HoldState::Active || h.state == HoldState::Fallen)
            {
                if (!body || !body->IsAlive())
                {
                    Finish(h, owner, "body-gone");
                    continue;
                }
                if (!ownerHere)
                {
                    // s7 #35 A: the owner died or left: the body falls, no Reclaim.
                    CancelShape(h);
                    if (h.reclaim)
                        Mechanic::Cancel(me, h.reclaim);
                    h.reclaim = {};
                    if (npc_rfk_stolen_body* ai = BodyAI(body))
                        ai->Collapse();
                    if (owner)
                        owner->RemoveAurasDueToSpell(SPELL_OUT_OF_BODY);
                    h.state = HoldState::Collapsed;
                    h.endAt = _now + Tune::kCollapseMs;
                    Log("owner-gone", Acore::StringFormat("owner={}", h.ownerName));
                    continue;
                }
            }
            switch (h.state)
            {
                case HoldState::Active:
                    UpdateActive(h, owner, body, refresh);
                    break;
                case HoldState::Fallen:
                    if (owner->GetExactDist2d(body) <= Tune::kReclaimReachYd)
                    {
                        owner->CastSpell(owner, SPELL_WHOLE_AGAIN, true);
                        Log("reclaim", Acore::StringFormat("owner={}", h.ownerName));
                        Finish(h, owner, nullptr);
                    }
                    else if (_now >= h.endAt)
                    {
                        Log("reclaim-missed", Acore::StringFormat("owner={}", h.ownerName));
                        Finish(h, owner, nullptr);
                    }
                    break;
                case HoldState::Collapsed:
                    if (_now >= h.endAt)
                        Finish(h, owner, nullptr);
                    break;
                case HoldState::Done:
                    break;
            }
        }
        _holds.erase(std::remove_if(_holds.begin(), _holds.end(),
            [](Hold const& h) { return h.state == HoldState::Done; }), _holds.end());
    }

    void UpdateActive(Hold& h, Player* owner, Creature* body, bool refresh)
    {
        if (h.woundsPending)
        {
            int32 const bp = Amount(h.woundsPending);
            h.woundsPending = 0;
            body->CastCustomSpell(owner, SPELL_SHARED_WOUNDS, &bp, nullptr, nullptr, true);
            if (!owner->IsAlive())
                return;     // the next tick collapses the body
        }
        if (h.ledger.Broken(_heroic))
        {
            Break(h);
            return;
        }
        if (HoldExpired(_now - h.startAt, _heroic))
        {
            Log("hold-expired", Acore::StringFormat("owner={} ledger={}", h.ownerName, h.ledger.Credit(_heroic)));
            owner->RemoveAurasDueToSpell(SPELL_OUT_OF_BODY);
            Finish(h, owner, nullptr);
            return;
        }
        if (refresh)
            me->CastSpell(owner, SPELL_OUT_OF_BODY, true);     // a 4 s aura kept up (rule 25)
        if (!h.kitBusy && _now >= h.nextKitAt)
            StartKit(h, body);
    }

    void StartKit(Hold& h, Creature* body)
    {
        npc_rfk_stolen_body* ai = BodyAI(body);
        if (!ai)
            return;
        if (h.kit == Kit::Mending && !MendingAllowed(h.mendings, _heroic))
        {
            h.nextKitAt = _now + KitEveryMs(h.kit, _heroic);
            return;
        }
        Position aimAt;
        if (h.kit == Kit::Aim)
        {
            Player* mark = DungeonKit::PickPlayer(me, FloorRule());
            if (!mark)
            {
                h.nextKitAt = _now + Tune::kKitRetryMs;
                return;
            }
            aimAt = mark->GetPosition();
        }
        if (ai->StartBar(KitBar(h.kit), h.kit == Kit::Fury) != DungeonKit::BarStart::Started)
        {
            h.nextKitAt = _now + Tune::kKitRetryMs;
            return;
        }
        h.kitBusy = true;
        h.nextKitAt = _now + KitEveryMs(h.kit, _heroic);
        BossMechanics::SpotBounds const bounds = FloorBounds(BOSS_JARGBA);
        switch (h.kit)
        {
            case Kit::Might:
            {
                float const pct = Tune::kMightPct(_heroic);
                BossMechanics::MechanicRef ref = Mechanic::Cone(me, body, Tune::kMightConeDeg, Tune::kMightConeYd,
                    Ms(Tune::kKitCastMs), BossMechanics::TankExempt::Yes);
                ref.Damage(pct).TankDamage(pct).Weakened().Spell(SPELL_MIGHT_HIT).Within(bounds).Tag(TAG_MIGHT);
                h.shape = ref.Handle();
                break;
            }
            case Kit::Fury:
            {
                float const pct = Tune::kFuryPct(_heroic);
                BossMechanics::MechanicRef ref = Mechanic::Circle(me, body, Tune::kFuryYd, Ms(Tune::kKitCastMs));
                ref.Damage(pct).TankDamage(pct).Weakened().Spell(SPELL_FURY_HIT).Within(bounds).Tag(TAG_FURY);
                h.shape = ref.Handle();
                break;
            }
            case Kit::Aim:
            {
                float const pct = Tune::kAimPct(_heroic);
                BossMechanics::MechanicRef ref = Mechanic::Circle(me, aimAt, Tune::kAimYd, Ms(Tune::kKitCastMs));
                ref.Damage(pct).TankDamage(pct).Weakened().Spell(SPELL_AIM_HIT).Within(bounds).Tag(TAG_AIM);
                h.shape = ref.Handle();
                break;
            }
            case Kit::Mending:
                break;      // the interrupt list, no shape
        }
        Log("kit", Acore::StringFormat("owner={} kit={}", h.ownerName, KitName(h.kit)));
    }

    void CancelShape(Hold& h)
    {
        if (h.shape)
            Mechanic::Cancel(me, h.shape);
        h.shape = {};
    }

    // Break the Hold: the yell, the reel, the spirit ends, the body falls and lies there for Reclaim.
    void Break(Hold& h)
    {
        Player* owner = OwnerOf(h);
        Creature* body = BodyOf(h);
        CancelShape(h);
        Talk(TEXT_BROKEN);
        DoCastSelf(SPELL_REEL, true);
        if (owner)
            owner->RemoveAurasDueToSpell(SPELL_OUT_OF_BODY);
        if (npc_rfk_stolen_body* ai = BodyAI(body))
            ai->Collapse();
        h.state = HoldState::Fallen;
        h.endAt = _now + Tune::kReclaimMs;
        h.kitBusy = false;
        Log("break", Acore::StringFormat("owner={} damage={} healing={} credit={} held={}", h.ownerName,
            h.ledger.damage, h.ledger.healing, h.ledger.Credit(_heroic), (_now - h.startAt) / 1000));
        if (!body)
            return;
        BossMechanics::Eligibility only;
        only.carriers.insert(h.owner);
        only.playersOnly = true;
        BossMechanics::MechanicRef ref = Mechanic::Soak(me, body, Tune::kReclaimYd, 1, Ms(Tune::kReclaimMs));
        ref.Eligible(only).MissedSoak(BossMechanics::MissedSoakMode::Never).Color(BossMechanics::Color::Blue)
            .Within(FloorBounds(BOSS_JARGBA)).Tag(TAG_RECLAIM);
        // Rule 88 (R-1-A m4): the body may lie in another body's Fury or Aim circle; default skip (ReclaimEntered).
        if (Tune::kReclaimMustMeet)
            ref.MustMeet();
        h.reclaim = ref.Handle();
    }

    void Finish(Hold& h, Player* owner, char const* why)
    {
        CancelShape(h);
        if (h.reclaim)
            Mechanic::Cancel(me, h.reclaim);
        h.reclaim = {};
        if (owner && h.state == HoldState::Active)
            owner->RemoveAurasDueToSpell(SPELL_OUT_OF_BODY);
        if (Creature* body = BodyOf(h))
        {
            _bodies.Remove(h.body);
            body->DespawnOrUnsummon();
        }
        if (why)
            Log(why, Acore::StringFormat("owner={}", h.ownerName));
        h.state = HoldState::Done;
    }

    bool AnyActive() const
    {
        for (Hold const& h : _holds)
            if (h.state == HoldState::Active)
                return true;
        return false;
    }

    // ---- The Dead Listen and the fifth body ------------------------------------------------------------------------

    void UpdateListen()
    {
        if (!AnyActive())
        {
            _listenAt = 0;
            return;
        }
        if (!_listenAt)
            _listenAt = _now + Tune::kListenEveryMs;
        if (_now < _listenAt)
            return;
        _listenAt = _now + Tune::kListenEveryMs;
        Listen();
    }

    void Listen()
    {
        uint32 n = 0;
        float const pct = float(Tune::kListenHundredths(_heroic)) / 100.f;
        for (Player* p : LivingPlayers())
        {
            int32 const bp = Amount(DungeonKit::RefFlatOn(me, p, pct));
            me->CastCustomSpell(p, SPELL_DEAD_LISTEN, &bp, nullptr, nullptr, true);
            ++n;
        }
        Log("listen", Acore::StringFormat("players={}", n));
    }

    std::pair<uint32, uint32> BodyCount()
    {
        uint32 alive = 0;
        uint32 withBody = 0;
        for (Player* p : LivingPlayers())
        {
            ++alive;
            if (!HoldOf(p->GetGUID()))
                ++withBody;
        }
        return { alive, withBody };
    }

    void SpeakFifth()
    {
        Talk(TEXT_FIFTH);
        DoCastSelf(SPELL_FIFTH_BODY_LOOK, true);
        _fifthAt = _now + Tune::kFifthDelayMs;
        Log("fifth-body-yell");
    }

    void UpdateFifth()
    {
        if (!_heroic && !_fifthAt)
            return;
        auto const [alive, withBody] = BodyCount();
        bool const none = NoBodyLeft(alive, withBody);
        if (!_fifthAt)
        {
            if (none)
                SpeakFifth();
            return;
        }
        if (_now < _fifthAt)
            return;
        _fifthAt = 0;
        if (!none)
        {
            Log("fifth-body-averted", Acore::StringFormat("with-body={}", withBody));
            return;
        }
        uint32 killed = 0;
        for (Hold& h : _holds)
            if (h.state == HoldState::Active)
                if (Player* owner = OwnerOf(h); owner && owner->IsAlive())
                {
                    me->CastSpell(owner, SPELL_FIFTH_BODY, true);
                    ++killed;
                }
        Log("fifth-body", Acore::StringFormat("spirits={}", killed));
    }

    // ---- cleanup ---------------------------------------------------------------------------------------------------

    // A reset, an evade or his death: every body goes (W15: the set swaps first), every spirit is stripped.
    void Cleanup(char const* why)
    {
        uint32 const holds = uint32(_holds.size());
        _holds.clear();
        _bodies.DespawnAll(me);
        for (auto const& ref : me->GetMap()->GetPlayers())
            if (Player* p = ref.GetSource())
                p->RemoveAurasDueToSpell(SPELL_OUT_OF_BODY);
        _fifthAt = 0;
        _listenAt = 0;
        if (holds)
            DungeonKit::LogMechanic(kLogDungeon, kKey, "cleanup", Acore::StringFormat("why={} holds={}", why, holds));
    }

    DungeonKit::ArenaGuard _arena;
    Arena const _room;
    DungeonKit::BarLatch _bars;
    RazorfenKraulKit::SummonSet _bodies;
    std::vector<Hold> _holds;
    bool _heroic = false;
    uint32 _now = 0;
    uint32 _dominateAt = 0;
    uint32 _boltAt = 0;
    uint32 _listenAt = 0;
    uint32 _spiritAt = 0;
    uint32 _fifthAt = 0;
};

// ---------------------------------------------------------------------------------------------------------------------
// F26, the heal side of Break the Hold: effective healing a spirit (or its pet) does on a player in Razorfen Kraul is
// handed to Jargba's AI while he fights. Map 47 is checked first, so the hook costs one compare elsewhere.
// ---------------------------------------------------------------------------------------------------------------------

class rfk_jargba_heal_ledger : public UnitScript
{
public:
    rfk_jargba_heal_ledger() : UnitScript("rfk_jargba_heal_ledger", true, { UNITHOOK_ON_HEAL }) { }

    void OnHeal(Unit* healer, Unit* receiver, uint32& gain) override
    {
        if (!gain || !healer || !receiver || healer->GetMapId() != kMapRazorfenKraul)
            return;
        if (!receiver->GetCharmerOrOwnerPlayerOrPlayerItself())
            return;     // healing on a player or a player's pet only
        Player* spirit = healer->GetCharmerOrOwnerPlayerOrPlayerItself();
        InstanceScript* instance = spirit ? KraulInstance(healer) : nullptr;
        Creature* jargba = instance ? instance->GetCreature(kGuidBossBase + BOSS_JARGBA) : nullptr;
        if (!jargba || !jargba->IsAlive() || !jargba->IsInCombat() || !jargba->IsAIEnabled || !jargba->AI())
            return;
        if (JargbaHost* host = dynamic_cast<JargbaHost*>(jargba->AI()))
            host->SpiritHealed(spirit, gain);
    }
};

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest kraul jargba <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    boss_death_speaker_jargba_rework* JargbaAI(ChatHandler* handler)
    {
        Creature* boss = RazorfenKraulTest::FindBoss(handler, NPC_JARGBA);
        auto* ai = boss && boss->IsAIEnabled ? dynamic_cast<boss_death_speaker_jargba_rework*>(boss->AI()) : nullptr;
        if (boss && !ai)
            handler->SendErrorMessage("Death Speaker Jargba runs another AI.");
        return ai;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return RazorfenKraulTest::ShowBossInfo(handler, NPC_JARGBA, BOSS_JARGBA);
    }

    bool HandleState(ChatHandler* handler)
    {
        auto* ai = JargbaAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("{}", ai->TestState());
        return true;
    }

    // Steals the selected player's body (else the GM's) now; he must be in combat.
    bool HandleSteal(ChatHandler* handler)
    {
        auto* ai = JargbaAI(handler);
        if (!ai)
            return false;
        Player* target = handler->getSelectedPlayerOrSelf();
        if (!ai->TestSteal(target))
        {
            handler->SendErrorMessage("No steal: pull him first; the target must be alive, not a GM, with a body.");
            return false;
        }
        handler->PSendSysMessage("Stole {}'s body.", target->GetName());
        return true;
    }

    bool HandleBreak(ChatHandler* handler)
    {
        auto* ai = JargbaAI(handler);
        if (!ai)
            return false;
        if (!ai->TestBreak())
        {
            handler->SendErrorMessage("No active hold to break.");
            return false;
        }
        handler->PSendSysMessage("Broke the first active hold.");
        return true;
    }

    bool HandleKit(ChatHandler* handler)
    {
        auto* ai = JargbaAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("{} bodies move on the next tick.", ai->TestKit());
        return true;
    }

    bool HandleListen(ChatHandler* handler)
    {
        auto* ai = JargbaAI(handler);
        if (!ai)
            return false;
        ai->TestListen();
        handler->PSendSysMessage("The Dead Listen: one pulse.");
        return true;
    }

    bool HandleFifth(ChatHandler* handler)
    {
        auto* ai = JargbaAI(handler);
        if (!ai)
            return false;
        ai->TestFifth();
        handler->PSendSysMessage("The fifth body's yell; the kill follows in 3 s only if nobody has a body.");
        return true;
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info", HandleInfo, SEC_GAMEMASTER, Console::No },
            { "state", HandleState, SEC_GAMEMASTER, Console::No },
            { "steal", HandleSteal, SEC_GAMEMASTER, Console::No },
            { "break", HandleBreak, SEC_GAMEMASTER, Console::No },
            { "kit", HandleKit, SEC_GAMEMASTER, Console::No },
            { "listen", HandleListen, SEC_GAMEMASTER, Console::No },
            { "fifth", HandleFifth, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_death_speaker_jargba_rework()
{
    RegisterDungeonReworkCreatureAI(boss_death_speaker_jargba_rework, RazorfenKraulRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_rfk_stolen_body, RazorfenKraulRework::kInstanceScriptName);
    new rfk_jargba_heal_ledger();
    RazorfenKraulTest::RegisterBoss("jargba", TestCommands());
}
