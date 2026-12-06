/*
 * mod-dungeon-bosses, Zul'Gurub D4: High Priest Thekal (14509, boss_thekal_rework) with Zealot Lor'Khan (11347,
 * npc_zealot_lorkhan_rework) and Zealot Zath (11348, npc_zealot_zath_rework), on the raid boss frame
 * (DungeonKit::RaidBossAI: count, health per player, test knobs, pull / kill lines, the one end order). Build spec:
 * docs/dungeons/zul-gurub-rework.md "## High Priest Thekal" (TK1-TK21, rulings 81-98); HANDOFF section 3.7.4, section
 * 3.5 rules 1-40, section 7 #16 A; numbers in ThekalLogic.h; the hard mode's hooks in ThekalFight.h (D4H, Tigers).
 * Bound by apps/dbc-tools source/npcs/zul_gurub/thekal.py; texts in the D4 rev.
 *
 * Thekal's AI is the oath controller: it owns the three bodies' "lies dead" state, the Blessing's turns, every
 * registry mechanic (the encounter is his; the zealots are tracked units of it) and the tiger phase. The zealots' AIs
 * run their own kits (Lor'Khan's Smite and Great Heal; Zath's melee kit) and hand lethal hits, engages and their
 * casts' ends to him.
 *
 *   TK1   The Blood Oath: one that falls lies dead 10 s; if the other two are not dead by then it rises at half
 *         (H full) health and all three take a stack of Broken Oath (+10% damage, the rest of the fight). All three
 *         down together: Thekal rises as the tiger (3 s to stand, 6 s more to the form, the stock timing); the
 *         zealots die.
 *   TK2   Oathbound Fury on the living while one lies dead: +50% damage, 30% haste (H +10% a second).
 *   TK3   Blessing of Shirvallah every 15 s, in turn Thekal, Lor'Khan, Zath (a member lying dead passes the turn on):
 *         30% haste for 8 s (Magic: a purge takes the haste only) and the blessed move. TK10 (H) Shared Blood.
 *   TK4   Thekal: Bladestorm, a 10 yd zone on him for 8 s, 35% a second and healing halved, walking at random players
 *         at 70% speed (H grows 2 yd a second, walks at the farthest player at 30%, Rend stacks).
 *   TK5   Lor'Khan: Prayer of Healing, 8 s, 25% on all three behind a shield of 3,000 a player, H 3,500
 *         (interrupt immune while it holds). H: a Lightning Shield that discharges 15% to the raid at half and at
 *         the break, and his Smite hits 1 per 5 at once every 2 s while he prays.
 *   TK6   Zath: Shadowstrike, three rounds: he steps behind a random player (H 1 per 5, his shadows beside him) and a
 *         25 yd cone runs the way the player faces after 1.5 s, 70% (H 90%). A bot's cone is aimed off the raid.
 *   TK7   Lor'Khan: Smite at random players without a pause, 25% (no tank, no threat list: he stands and casts).
 *   TK8   Lor'Khan: Great Heal every 20 s, 4 s, 15% on the lowest of the three.
 *   TK9   Thekal: Mortal Cleave every 15 s (40% of the tank row, healing halved 5 s); Silence every 20 s (6 s, Magic).
 *         Zath: Sinister Strike, Gouge (2 s on his tank, no threat drop), Blind (2 s, a player in melee), Kick.
 *   TK11  Pounce every 15 s on a random player past 8 yd: 2 s, a circle of 8 yd, 40% and a 2 s knockdown.
 *   TK12  Force Punch every 18 s: 1.5 s, 10 yd around him, 30% and a 20 yd knockback.
 *   TK13  Roar of Shirvallah every 20 s: 15% (H 20%) to everyone fighting. Zulian Guardians, 1 per 5 every 30 s
 *         (20,000 flat) for the off tank. Frenzy every 30 s; Enrage at 20%. The tiger's Blessing every 45 s (H every
 *         15 s in turn, TK17: Lor'Khan's spirit prays on the tiger, Zath's spirit strikes): Bloodlust and three
 *         Pounces in a row.
 *   TK14  (H) Lacerate, 2% a 3 s a stack for the rest of the fight: from Pounce, the Guardians' leaps, Maul.
 *   TK15  (H) Each Guardian leaps at a random player's spot every 8 s: 1.5 s, 6 yd, 20% and a stack.
 *   TK16  (H) Maul every 20 s, a stack on his tank; the tanks trade at every second stack (a taunt swap event).
 *   TK21  The hard enrage at 7:30: +300% damage.
 *
 * Every mechanic logs one INFO line "zg thekal <mechanic> ..."; cycle lines carry his health percent (LS Z62).
 * `.dbtest zg thekal info|state|fire <kit>|fall <member>|tiger`.
 *
 * Mirrored stock code (AGENTS.md credit rule; HANDOFF rule 36): the "lies dead" state (unselectable, passive, the
 * dead stand state, damage held at 1 health), the 10 s revive, the tiger rise's 3 s / 6 s timing with Resurrection
 * Impact Visual 24171 and Thekal Transform 24169, and the zealots' engage hand-off follow
 * src/server/scripts/EasternKingdoms/ZulGurub/boss_thekal.cpp (boss_thekal, npc_zealot_lorkhan, npc_zealot_zath),
 * rewritten around one controller; its authors are listed in the D4 report.
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "ChatCommand.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitRaid.h"
#include "InstanceScript.h"
#include "Map.h"
#include "MechanicDescriptor.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Random.h"
#include "ScriptedCreature.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "ThekalFight.h"
#include "ThekalLogic.h"
#include "ZulGurubKit.h"
#include "ZulGurubRework.h"
#include "ZulGurubTestCommand.h"
#include <algorithm>
#include <cmath>
#include <optional>
#include <string>
#include <vector>

using namespace Acore::ChatCommands;
using namespace ZulGurubRework;
using namespace ZgThekal;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;

// -------------------------------------------------------------------------------------------------------------------
// The hard mode registry (ThekalFight.h)
// -------------------------------------------------------------------------------------------------------------------

namespace
{
    ThekalHardModeFactory& HardModeFactory()
    {
        static ThekalHardModeFactory factory;
        return factory;
    }

    ThekalIdleHook& IdleHook()
    {
        static ThekalIdleHook hook;
        return hook;
    }
}

namespace ZgThekal
{
    void RegisterThekalHardMode(ThekalHardModeFactory factory)
    {
        HardModeFactory() = std::move(factory);
    }

    void RegisterThekalIdleHook(ThekalIdleHook hook)
    {
        IdleHook() = std::move(hook);
    }

    bool HasThekalHardMode()
    {
        return bool(HardModeFactory());
    }

    std::unique_ptr<ThekalHardMode> CreateThekalHardMode(Creature* boss)
    {
        return HardModeFactory() ? HardModeFactory()(boss) : nullptr;
    }
}

// -------------------------------------------------------------------------------------------------------------------
// Helpers
// -------------------------------------------------------------------------------------------------------------------

namespace
{
    // The raid's loot (WP L-1): max(1, floor(held / 5)) distinct items of this pool at OnKill, the Normal pool or the
    // Heroic pool (reference_loot_template; apps/dbc-tools/source/items/zul_gurub_loot.py).
    uint32 constexpr kLootListNormal = 1700908;
    uint32 constexpr kLootListHeroic = 1700909;

    Milliseconds Ms(uint32 ms)
    {
        return Milliseconds(ms);
    }

    std::string Names(std::vector<Player*> const& players)
    {
        std::string out;
        for (Player const* p : players)
            out += (out.empty() ? "" : ",") + std::string(p->GetName());
        return out.empty() ? std::string("-") : out;
    }

    // `n` distinct entries of `from` in random order (fewer when `from` is short).
    std::vector<Player*> PickRandom(std::vector<Player*> from, uint32 n)
    {
        for (std::size_t i = from.size(); i > 1; --i)
            std::swap(from[i - 1], from[urand(0, uint32(i - 1))]);
        if (from.size() > n)
            from.resize(n);
        return from;
    }

    float Dist2d(float ax, float ay, float bx, float by)
    {
        return std::sqrt((ax - bx) * (ax - bx) + (ay - by) * (ay - by));
    }

    DungeonKit::Arena HallArena()
    {
        auto box = [](Spot const& lo, Spot const& hi)
        {
            return DungeonKit::ArenaRegion::Polygon({ { lo.x, lo.y }, { hi.x, lo.y }, { hi.x, hi.y }, { lo.x, hi.y } },
                lo.z, hi.z);
        };
        DungeonKit::Arena arena(box(kArenaHallMin, kArenaHallMax));
        arena.Add(box(kArenaCorridorMin, kArenaCorridorMax));
        return arena;
    }

    // The members' instance slots (stock data ids; the instance keeps them in ObjectData).
    uint32 constexpr kMemberData[MEMBER_COUNT] = { DATA_THEKAL, DATA_LORKHAN, DATA_ZATH };

    Member MemberOf(Creature const* c)
    {
        if (!c)
            return MEMBER_COUNT;
        switch (c->GetEntry())
        {
            case NPC_THEKAL: return MEMBER_THEKAL;
            case NPC_ZEALOT_LORKHAN: return MEMBER_LORKHAN;
            case NPC_ZEALOT_ZATH: return MEMBER_ZATH;
            default: return MEMBER_COUNT;
        }
    }

    // The live mechanic handles kept for the fight's end (Track).
    std::size_t constexpr kHandleCap = 128;

    bool IsHelperEntry(uint32 entry)
    {
        return entry == NPC_ZATH_SHADOW || entry == NPC_SHIRVALLAH_SPIRIT;
    }
}

struct boss_thekal_rework;

namespace
{
    boss_thekal_rework* ThekalAI(Creature* c);
    boss_thekal_rework* ControllerOf(WorldObject const* obj);
}

// -------------------------------------------------------------------------------------------------------------------
// The controller: High Priest Thekal
// -------------------------------------------------------------------------------------------------------------------

struct boss_thekal_rework : public DungeonKit::RaidBossAI, public ThekalFight
{
    explicit boss_thekal_rework(Creature* creature) : RaidBossAI(creature, kSlot, MakeSpec())
    {
        DungeonKit::ArenaGuardOptions options = DungeonKit::LeashPreset(std::string(kLogDungeon) + " thekal arena");
        _arena.Configure(HallArena(), options);
    }

    static DungeonKit::RaidBossSpec MakeSpec()
    {
        DungeonKit::RaidBossSpec spec;
        spec.dungeon = kLogDungeon;
        spec.key = kKey;
        spec.healthPerPlayer = Tune::kThekalHealth;
        spec.heroicHealthPerPlayer = Tune::kThekalHeroicHealth;
        // Stripped from every player on the map at the fight's end (rule 4).
        spec.fightAuras = { SPELL_BLADESTORM_WOUND, SPELL_REND, SPELL_MORTAL_CLEAVE, SPELL_SILENCE, SPELL_GOUGE,
            SPELL_BLIND, SPELL_SHADOWSTRIKE_MARK, SPELL_POUNCE_MARK, SPELL_POUNCE_KNOCKDOWN, SPELL_LACERATE };
        return spec;
    }

    // ================================================================================================================
    // ThekalFight (the hard mode's view, ThekalFight.h)
    // ================================================================================================================

    Creature* Thekal() override { return me; }

    Creature* Body(Member m) override
    {
        if (m == MEMBER_THEKAL)
            return me;
        if (m >= MEMBER_COUNT || !instance)
            return nullptr;
        return instance->GetCreature(kMemberData[m]);
    }

    bool Heroic() const override { return RaidBossAI::Heroic(); }
    ThekalHardMode* ActiveHardMode() override { return InFight() ? _hm.get() : nullptr; }
    uint32 FightMs() const override { return RaidBossAI::FightMs(); }
    uint32 Held() const override { return RaidBossAI::Held(); }
    uint32 Targets(uint32 perK) const override { return RaidBossAI::Targets(perK); }
    uint8 Phase() const override { return _f.phase; }
    OathBook const& Oath() const override { return _f.oath; }

    std::vector<Player*> FightPlayers() override
    {
        std::vector<Player*> out;
        if (!me->IsInWorld())
            return out;
        for (auto const& ref : me->GetMap()->GetPlayers())
        {
            Player* p = ref.GetSource();
            if (!p || !p->IsAlive() || p->IsGameMaster() || !p->IsInCombat())
                continue;
            if (Dist2d(p->GetPositionX(), p->GetPositionY(), kHallCenter.x, kHallCenter.y) > kPickRadiusYd)
                continue;
            out.push_back(p);
        }
        return out;
    }

    void SetBodyHealth(Creature* body, uint32 perPlayer, float pct) override
    {
        if (!body || !body->IsAlive() || !perPlayer)
            return;
        uint32 const scaled = DungeonKit::Raid::ScaledPerPlayer(perPlayer, HealthScalePct());
        uint32 const max = DungeonKit::RaidCount::ApplyHealth(body, DungeonKit::RaidCount::HealthFor(Held(), scaled));
        if (!max)
            return;
        float const clamped = std::clamp(pct, 0.f, 100.f);
        body->SetHealth(std::max<uint32>(1, uint32(double(max) * clamped / 100.0)));
    }

    void LayDown(Creature* body) override
    {
        if (!body)
            return;
        // A fall ends his Prayer as a fall, not a kick (the interrupt below would log it "kicked": R-PRI-B n1).
        if (_f.prayer.active && _f.prayer.caster == body->GetGUID())
            EndPrayer("fell");
        body->InterruptNonMeleeSpells(true);
        body->SetUnitFlag(UNIT_FLAG_NOT_SELECTABLE);
        body->SetReactState(REACT_PASSIVE);
        body->AttackStop();
        body->StopMoving();
        body->GetMotionMaster()->Clear();
        body->GetMotionMaster()->MoveIdle();
        body->SetStandState(UNIT_STAND_STATE_DEAD);
        body->RemoveAurasDueToSpell(SPELL_OATHBOUND_FURY);
        body->RemoveAurasDueToSpell(SPELL_BLESSING);
    }

    void StandUp(Creature* body, uint32 health) override
    {
        if (!body || !body->IsAlive())
            return;
        body->SetStandState(UNIT_STAND_STATE_STAND);
        body->RemoveUnitFlag(UNIT_FLAG_NOT_SELECTABLE);
        body->SetHealth(std::max<uint32>(1, std::min(health, body->GetMaxHealth())));
        // Lor'Khan has no threat list (ruling 82): he stays passive and rooted; the others fight on.
        if (body->GetEntry() == NPC_ZEALOT_LORKHAN)
            return;
        body->SetReactState(REACT_AGGRESSIVE);
        if (Unit* victim = body->SelectVictim())
            body->AI()->AttackStart(victim);
    }

    bool FireNow(Kit mechanic, Player* forced) override
    {
        if (!InFight())
            return false;
        uint32 const now = FightMs();
        bool const tiger = _f.phase == 3 && !_f.hmPhase2;
        switch (mechanic)
        {
            case Kit::Blessing:
                if (_f.phase != 1)
                    return false;
                return NextBlessing(now, "test");
            case Kit::Bladestorm:
                return _f.phase == 1 && !_f.oath.IsDown(MEMBER_THEKAL) && (StartBladestorm(now), true);
            case Kit::Prayer:
                return _f.phase == 1 && StartPrayer(Body(MEMBER_LORKHAN), false, now);
            case Kit::Shadowstrike:
                return _f.phase == 1 && StartStrike(Body(MEMBER_ZATH), false, now);
            case Kit::Smite:
                return _f.phase == 1 && CastSmite(forced);
            case Kit::GreatHeal:
                return _f.phase == 1 && CastGreatHeal();
            case Kit::Cleave:
                return _f.phase == 1 && Cleave();
            case Kit::Silence:
                return _f.phase == 1 && Silence(forced);
            case Kit::Pounce:
                return tiger && Pounce(forced, now);
            case Kit::ForcePunch:
                return tiger && ForcePunch(now);
            case Kit::Roar:
                return tiger && (Roar(), true);
            case Kit::Guardians:
                return tiger && (SummonGuardians(now), true);
            case Kit::Maul:
                return tiger && Heroic() && Maul();
            case Kit::SpiritLorkhan:
                return _f.phase == 3 && RaiseSpirit(MEMBER_LORKHAN, now);
            case Kit::SpiritZath:
                return _f.phase == 3 && RaiseSpirit(MEMBER_ZATH, now);
            default:
                return false;
        }
    }

    void Track(MechanicHandle handle) override
    {
        if (!handle)
            return;
        // The oldest handles resolved long ago (a leap or a cone lives 1.5-2 s): keep the newest only.
        if (_f.handles.size() >= kHandleCap)
            _f.handles.erase(_f.handles.begin(), _f.handles.begin() + kHandleCap / 2);
        _f.handles.push_back(handle);
    }

    void TrackSummon(Creature* summon) override
    {
        if (summon)
            _f.extraSummons.push_back(summon->GetGUID());
    }

    void RefreshDescriptor() override
    {
        Describe();
    }

    void Say(Creature* speaker, uint8 group, WorldObject const* target = nullptr) override
    {
        if (speaker && speaker->IsAIEnabled)
            speaker->AI()->Talk(group, target);
    }

    void FightLog(char const* mechanic, std::string const& detail = {}) override
    {
        RaidBossAI::Log(mechanic, detail);
    }

    // ================================================================================================================
    // Called by the zealots' AIs and the spirits
    // ================================================================================================================

    bool InPhaseOne() const { return InFight() && _f.phase == 1; }
    bool HardModePhaseTwo() const { return InFight() && _f.hmPhase2; }

    // A lethal hit on a member (Thekal's DamageTaken or a zealot's). Phase 1: the member lies dead instead (damage
    // held at 1 health).
    void MemberLethal(Member m, Creature* body, uint32& damage)
    {
        if (!InFight() || !body || m >= MEMBER_COUNT)
            return;
        if (_f.hmPhase2)
        {
            // The hard mode's tigers: its OnLethal decides (unhandled, the member dies).
            if (_hm)
                _hm->OnLethal(*this, m, body, damage);
            return;
        }
        if (_f.phase != 1)
        {
            damage = 0;     // the rise: nothing dies while he stands up
            return;
        }
        if (_f.oath.IsDown(m))
        {
            damage = 0;
            return;
        }
        damage = body->GetHealth() > 1 ? body->GetHealth() - 1 : 0;
        uint32 const now = FightMs();
        OathBook::FallResult const fall = _f.oath.Fall(m, now);
        if (!fall.accepted)
            return;
        LayDown(body);
        Say(body, m == MEMBER_THEKAL ? uint8(EMOTE_THEKAL_DIES) : uint8(EMOTE_ZEALOT_DIES));
        if (_f.blessed == int8(m))
            EndBlessedMove(m, "fell");
        LogCycle("fall", Acore::StringFormat("member={} down={} window_left={}s broken={}", kMemberKeys[m],
            3 - _f.oath.LivingCount(), Tune::kDownWindowMs / 1000, _f.oath.BrokenOaths()));
        if (fall.allDown)
        {
            AllDown(now);
            return;
        }
        if (fall.windowOpened)
            Log("fury", Acore::StringFormat("on pct={}", FuryDamagePct(Heroic(), 0)));
        UpdateFury(now);
    }

    bool MemberDown(Member m) const
    {
        return InFight() && _f.phase == 1 && _f.oath.IsDown(m);
    }

    // A member's AI is busy with its blessed move (Zath stepping and striking, Lor'Khan praying).
    bool MoveRunning(Member m) const
    {
        if (!InFight())
            return false;
        if (m == MEMBER_LORKHAN)
            return _f.prayer.active && _f.prayer.caster == _lorkhan;
        if (m == MEMBER_ZATH)
            return _f.strike.active && _f.strike.striker == _zath;
        return false;
    }

    // A zealot (or a spirit) finished or lost a cast (rule 21).
    void CasterSpellEnded(Creature* caster, SpellInfo const* spell, bool success)
    {
        if (!InFight() || !caster || !spell)
            return;
        if (spell->Id == SPELL_PRAYER_OF_HEALING && _f.prayer.active && _f.prayer.caster == caster->GetGUID())
            EndPrayer(success ? "cast" : "kicked");
        else if (spell->Id == SPELL_GREAT_HEAL)
            Log(success ? "great-heal" : "great-heal-kicked", Acore::StringFormat("caster={}", caster->GetName()));
    }

    // A zealot was pulled first: the three fight together.
    void ZealotEngaged(Unit* who)
    {
        if (InFight() || !me->IsAlive() || me->IsInEvadeMode() || !who)
            return;
        AttackStart(who);
    }

    // Lor'Khan's Great Heal: the lowest living member by percent (TK8).
    Creature* LowestMember()
    {
        Creature* best = nullptr;
        for (uint8 i = 0; i < MEMBER_COUNT; ++i)
        {
            Creature* body = Body(Member(i));
            if (!body || !body->IsAlive() || _f.oath.IsDown(Member(i)))
                continue;
            if (!best || body->GetHealthPct() < best->GetHealthPct())
                best = body;
        }
        return best;
    }

    // A random fight player for Lor'Khan's Smite (rule 14).
    Player* RandomFightPlayer()
    {
        std::vector<Player*> players = FightPlayers();
        if (players.empty())
            return nullptr;
        return players[urand(0, uint32(players.size() - 1))];
    }

    // ================================================================================================================
    // The frame's hooks
    // ================================================================================================================

    uint32 HealthPerPlayer() const override
    {
        if (HardMode())
            if (ThekalHardMode const* hm = EnsureHardMode())
                if (uint32 const v = hm->HealthPerPlayer(*this, MEMBER_THEKAL))
                    return v;
        return RaidBossAI::HealthPerPlayer();
    }

    bool IsHardModePull() const override
    {
        return ZulGurubKit::IsHardModePull(me, kSlot);
    }

    bool ZoneSummon(Creature* summon) const override
    {
        return summon && !IsHelperEntry(summon->GetEntry());
    }

    void OnReset() override
    {
        _f = Fight();
        _hm.reset();
        RestoreThekal();
        me->SetReactState(REACT_AGGRESSIVE);
        _arena.Reset();
    }

    void UpdateIdle(uint32 /*diff*/) override
    {
        if (IdleHook() && me->IsAlive() && !me->IsEngaged())
            IdleHook()(me);
    }

    void OnPull(Unit* who) override
    {
        _f = Fight();
        _f.oath.Reset();
        if (HardMode())
        {
            EnsureHardMode();
            if (!_hm)
                LOG_WARN("module.dungeonbosses", "zg thekal hard mode pull with no D4H factory: the plain heroic runs");
        }
        Creature* lorkhan = Body(MEMBER_LORKHAN);
        Creature* zath = Body(MEMBER_ZATH);
        _lorkhan = lorkhan ? lorkhan->GetGUID() : ObjectGuid::Empty;
        _zath = zath ? zath->GetGUID() : ObjectGuid::Empty;

        BossMechanics::EncounterOptions options;
        options.bossStateId = kSlot;
        Mechanic::BeginEncounter(me, options);
        for (Creature* z : { lorkhan, zath })
        {
            if (!z || !z->IsAlive())
                continue;
            if (z->IsInEvadeMode() || !z->IsInCombat())
                DoZoneInCombat(z);
            Mechanic::TrackUnit(me, z);
            SetBodyHealth(z, MemberHealth(MemberOf(z)), 100.f);
        }
        if (lorkhan && lorkhan->IsAlive())
        {
            // Ruling 82: no tank; he stands where he is and casts.
            lorkhan->SetReactState(REACT_PASSIVE);
            lorkhan->AttackStop();
            lorkhan->SetControlled(true, UNIT_STATE_ROOT);
        }

        uint32 const now = 0;
        _f.nextBlessingMs = Tune::kBlessingFirstMs;
        _f.nextCleaveMs = Tune::kCleaveFirstMs;
        _f.nextSilenceMs = Tune::kSilenceFirstMs;
        _f.nextGreatHealMs = Tune::kGreatHealFirstMs;
        _f.parkRenewMs = now + Tune::kParkRenewMs;
        Park();
        Describe();
        _arena.Engage(me);
        Talk(SAY_PULL);
        Log("oath", Acore::StringFormat("lorkhan={} zath={} health={}/{}/{} floor={}% level={}%",
            lorkhan ? 1 : 0, zath ? 1 : 0, me->GetMaxHealth(), lorkhan ? lorkhan->GetMaxHealth() : 0,
            zath ? zath->GetMaxHealth() : 0, Tune::kOathFloorPct, Tune::kOathLevelPct));
        if (_hm)
            _hm->OnEngage(*this);
        (void)who;
    }

    std::string PullDetail() const override
    {
        return Acore::StringFormat("hm-factory={}", HasThekalHardMode() ? 1 : 0);
    }

    std::string KillDetail() const override
    {
        return Acore::StringFormat("broken={} blessings={} storms={} prayers={} kicked={} strikes={} pounces={} "
            "punches={} roars={} guardians={} mauls={}", _f.oath.BrokenOaths(), _f.blessings, _f.storms, _f.prayers,
            _f.prayersKicked, _f.strikes, _f.pounces, _f.punches, _f.roars, _f.guardiansSummoned, _f.mauls);
    }

    void OnSummoned(Creature* summon) override
    {
        if (!summon)
            return;
        if (summon->GetEntry() == kEntryGuardian)
            _f.guardians.push_back({ summon->GetGUID(), FightMs() + Tune::kLeapFirstMs });
        if (_hm)
            _hm->OnSummoned(*this, summon);
    }

    void OnFightEnd(DungeonKit::Raid::FightEnd why) override
    {
        bool const died = why == DungeonKit::Raid::FightEnd::Kill;
        if (_hm)
            _hm->OnEnd(*this, died);
        for (MechanicHandle const& h : _f.handles)
            Mechanic::Cancel(me, h);
        for (MechanicHandle const& h : { _f.parkThekal, _f.parkZath, _f.storm.zone })
            if (h)
                Mechanic::Cancel(me, h);
        for (ObjectGuid const& g : _f.extraSummons)
            if (Creature* c = me->GetMap()->GetCreature(g))
                c->DespawnOrUnsummon();
        if (_f.prayer.active)
            if (Creature* caster = me->GetMap()->GetCreature(_f.prayer.caster))
                ShieldImmunities(caster, false);
        // The zealots: on a kill they stay dead (they died at the tiger's rise); on any other end they come back.
        for (Member m : { MEMBER_LORKHAN, MEMBER_ZATH })
        {
            Creature* z = Body(m);
            if (!z)
                continue;
            if (!z->IsAlive())
            {
                if (!died)
                    z->Respawn(true);
                continue;
            }
            CleanBody(z);
            z->SetControlled(false, UNIT_STATE_ROOT);
            z->SetReactState(REACT_AGGRESSIVE);
            if (!died && z->IsAIEnabled)
                z->AI()->EnterEvadeMode(EVADE_REASON_OTHER);
        }
        // On the kill the tiger's corpse keeps its form; any other end undoes everything.
        if (died)
            CleanBody(me);
        else
            RestoreThekal();
        _arena.Reset();
        Log("end", Acore::StringFormat("why={} phase={} broken={}", DungeonKit::Raid::FightEndName(why), _f.phase,
            _f.oath.BrokenOaths()));
        _f = Fight();
        _hm.reset();
    }

    void OnKill(Unit* /*killer*/) override
    {
        Talk(SAY_DEATH);
        // The stock death kills the zealots too (they already died at the rise unless the hard mode kept them).
        for (Member m : { MEMBER_LORKHAN, MEMBER_ZATH })
            if (Creature* z = Body(m))
                if (z->IsAlive() && !_f.hmPhase2)
                    Unit::Kill(z, z);
        AddLoot(Heroic() ? kLootListHeroic : kLootListNormal);  // rule 1: the one allowed loot add
    }

    void DamageTaken(Unit* attacker, uint32& damage, DamageEffectType type, SpellSchoolMask mask) override
    {
        if (InFight() && damage >= me->GetHealth() && !_f.hmPhase2 && _f.phase == 1)
            MemberLethal(MEMBER_THEKAL, me, damage);
        else if (InFight() && (_f.phase == 2 || (_f.phase == 1 && _f.oath.IsDown(MEMBER_THEKAL))))
            damage = 0;
        else if (InFight() && _f.hmPhase2 && damage >= me->GetHealth() && _hm)
            _hm->OnLethal(*this, MEMBER_THEKAL, me, damage);
        RaidBossAI::DamageTaken(attacker, damage, type, mask);
    }

    void UpdateFight(uint32 diff) override
    {
        if (!_arena.Update(me, diff))
            return;     // he left his hall: evading
        uint32 const now = FightMs();
        UpdateStorm(now);
        UpdatePrayer(now);
        UpdateStrike(now);
        UpdatePounces(now);
        if (_hm)
            _hm->OnUpdate(*this, diff);
        if (_f.phase == 2 || _f.oath.IsDown(MEMBER_THEKAL) || _f.storm.active)
            return;     // lying dead, standing up or spinning: no swing
        RaidBossAI::UpdateFight(diff);
    }

    void OnBeat() override
    {
        uint32 const now = FightMs();
        if (now >= _f.parkRenewMs)
        {
            Park();
            _f.parkRenewMs = now + Tune::kParkRenewMs;
        }
        // A hard mode pull runs D4H's own enrage at 7:00 (HmTune::kHardEnrageMs); D4's 7:30 one would recast it.
        if (!_hm && !_f.hardEnraged && now >= Tune::kHardEnrageMs)
            HardEnrage();
        if (_f.phase == 1)
            BeatPhaseOne(now);
        else if (_f.phase == 2)
            BeatRise(now);
        else if (!_f.hmPhase2)
            BeatTiger(now);
        if (_hm)
            _hm->OnBeat(*this);
    }

private:
    // ================================================================================================================
    // State
    // ================================================================================================================

    struct StormRun
    {
        bool active = false;
        uint32 startMs = 0;
        uint32 nextMoveMs = 0;
        uint32 nextRetargetMs = 0;
        uint32 radiusStep = 0;
        ObjectGuid target;
        MechanicHandle zone;
    };

    struct PrayerRun
    {
        bool active = false;
        bool spirit = false;
        ObjectGuid caster;
        uint32 startMs = 0;
        uint32 shieldSpell = 0;
        uint32 shieldFull = 0;
        bool halfDone = false;
        bool broken = false;
        uint32 nextVolleyMs = 0;
    };

    struct StrikeRun
    {
        bool active = false;
        ObjectGuid striker;
        uint32 roundsLeft = 0;
        uint32 nextRoundMs = 0;
        uint32 endMs = 0;
    };

    struct PounceRun
    {
        ObjectGuid target;
        uint32 jumpAtMs = 0;
        bool jumped = false;
    };

    struct GuardianRun
    {
        ObjectGuid guid;
        uint32 nextLeapMs = 0;
    };

    struct Fight
    {
        OathBook oath;
        uint8 phase = 1;            // 1 the three, 2 the rise, 3 the tiger (or the hard mode's phase 2)
        bool hmPhase2 = false;
        // phase 1
        uint32 nextBlessingMs = 0;
        uint32 blessingTurn = 0;
        int8 blessed = -1;
        uint32 blessingEndMs = 0;
        uint32 nextCleaveMs = 0;
        uint32 nextSilenceMs = 0;
        uint32 nextGreatHealMs = 0;
        uint32 nextBalanceLogMs = 0;    // BR-TK: the "balance" log line
        bool furyOn = false;
        StormRun storm;
        PrayerRun prayer;
        StrikeRun strike;
        // the rise
        uint32 standAtMs = 0;
        uint32 formAtMs = 0;
        bool stood = false;
        // phase 3
        uint32 nextPounceMs = 0;
        uint32 chainLeft = 0;
        uint32 nextPunchMs = 0;
        uint32 nextRoarMs = 0;
        uint32 nextGuardiansMs = 0;
        uint32 nextFrenzyMs = 0;
        uint32 nextTigerTurnMs = 0;
        uint32 tigerTurn = 0;
        uint32 nextMaulMs = 0;
        bool enraged = false;
        bool hardEnraged = false;
        std::vector<PounceRun> pounceRuns;
        std::vector<GuardianRun> guardians;
        // bookkeeping
        std::vector<MechanicHandle> handles;
        std::vector<ObjectGuid> extraSummons;
        MechanicHandle parkThekal;
        MechanicHandle parkZath;
        uint32 parkRenewMs = 0;
        // counters (the kill line)
        uint32 blessings = 0;
        uint32 storms = 0;
        uint32 prayers = 0;
        uint32 prayersKicked = 0;
        uint32 strikes = 0;
        uint32 pounces = 0;
        uint32 punches = 0;
        uint32 roars = 0;
        uint32 guardiansSummoned = 0;
        uint32 mauls = 0;
        MaulHolderCount maulHolder;     // TK16 H: Mauls on the tank holding him (the trade's count)
    };

    ThekalHardMode const* EnsureHardMode() const
    {
        if (!_hm && HasThekalHardMode())
            _hm = CreateThekalHardMode(me);
        return _hm.get();
    }

    uint32 MemberHealth(Member m) const
    {
        if (HardMode() && _hm)
            if (uint32 const v = _hm->HealthPerPlayer(*this, m))
                return v;
        return ZgThekal::HealthPerPlayer(m, Heroic());
    }

    // Undo everything the fight put on Thekal (rule 4).
    void RestoreThekal()
    {
        CleanBody(me);
        me->RemoveAurasDueToSpell(SPELL_TIGER_FORM);
        me->RemoveAurasDueToSpell(SPELL_FRENZY);
        me->RemoveAurasDueToSpell(SPELL_ENRAGE);
        me->RemoveAurasDueToSpell(SPELL_BLADESTORM_STATE);
        me->DeMorph();
        me->LoadEquipment(1, true);
    }

    // The auras and flags of the oath on one body.
    void CleanBody(Creature* body)
    {
        if (!body)
            return;
        for (uint32 spell : { uint32(SPELL_BROKEN_OATH), uint32(SPELL_OATHBOUND_FURY), uint32(SPELL_BLESSING),
            uint32(SPELL_PRAYER_SHIELD), uint32(SPELL_LIGHTNING_SHIELD), uint32(SPELL_LOST_TO_THE_TIGER) })
            body->RemoveAurasDueToSpell(spell);
        ShieldImmunities(body, false);
        body->RemoveUnitFlag(UNIT_FLAG_NOT_SELECTABLE);
        if (body->IsAlive())
            body->SetStandState(UNIT_STAND_STATE_STAND);
    }

    // TK5: while the shield holds, the Prayer cannot be stopped (no kick, silence or stun).
    void ShieldImmunities(Creature* c, bool apply)
    {
        if (!c)
            return;
        c->ApplySpellImmune(0, IMMUNITY_EFFECT, SPELL_EFFECT_INTERRUPT_CAST, apply);
        c->ApplySpellImmune(0, IMMUNITY_MECHANIC, MECHANIC_INTERRUPT, apply);
        c->ApplySpellImmune(0, IMMUNITY_MECHANIC, MECHANIC_SILENCE, apply);
        c->ApplySpellImmune(0, IMMUNITY_MECHANIC, MECHANIC_STUN, apply);
    }

    // ================================================================================================================
    // Boss data (SPEC "Bots"): three groups with a health floor, Lor'Khan's casts, the purge and dispel lists, the
    // Guardians for the off tank, the Maul swap
    // ================================================================================================================

    void Describe()
    {
        BossMechanics::Descriptor d;
        Creature* lorkhan = Body(MEMBER_LORKHAN);
        Creature* zath = Body(MEMBER_ZATH);
        if (_f.phase == 1)
        {
            BossMechanics::KillTogetherSpec together;
            together.units = { me->GetGUID() };
            if (lorkhan)
                together.units.push_back(lorkhan->GetGUID());
            if (zath)
                together.units.push_back(zath->GetGUID());
            together.priority = Tune::kOathPriority;
            together.who = BossMechanics::Who::Dps;
            together.levelPct = Tune::kOathLevelPct;
            together.floorPct = Tune::kOathFloorPct;
            together.evenPct = Tune::kOathEvenPct;              // BR-TK
            together.levelHoldPct = Tune::kOathLevelHoldPct;
            Mechanic::AddKillTogether(d, together);
            BossMechanics::Condition const shieldUp = BossMechanics::Condition::AnyOf({
                BossMechanics::Condition::HasAura(SPELL_PRAYER_SHIELD),
                BossMechanics::Condition::HasAura(SPELL_LIGHTNING_SHIELD) });
            // The shield first while it is up (SPEC "Bots": kill order), then the kick. BR-F (R-BR m2): by guid, as
            // the group entry is (BM ranks a guid entry over an entry one, so by entry this one never applied); among
            // guid entries the higher priority wins, so a shielded Lor'Khan is the pick and the leveling resumes once
            // the shield is gone. The level backstop's ignore (15% under) still comes first.
            if (lorkhan)
                d.targets.push_back(BossMechanics::TargetEntry::ForUnit(lorkhan->GetGUID().GetRawValue(),
                    Tune::kShieldFirstPriority, BossMechanics::Who::Dps, shieldUp));
            d.interrupts.emplace_back(kEntryLorkhan, uint32(SPELL_PRAYER_OF_HEALING), uint8(3), Ms(0),
                BossMechanics::Condition::Not(shieldUp));
            d.interrupts.emplace_back(kEntryLorkhan, uint32(SPELL_GREAT_HEAL), uint8(2), Ms(Tune::kGreatHealEveryMs));
            // Smite is never kicked by the bots: a kick on it would hold the school lock over the next Great Heal.
            d.interrupts.emplace_back(kEntryLorkhan, uint32(SPELL_SMITE), uint8(0));
            d.dispels.emplace_back(uint32(SPELL_SILENCE), uint8(2));
            d.purges.emplace_back(0u, uint32(SPELL_BLESSING), uint8(2));
        }
        else
        {
            d.targets.emplace_back(kEntryGuardian, int8(1), BossMechanics::Who::Dps);
            d.targets.emplace_back(kEntryGuardian, int8(2), BossMechanics::Who::AssistTank);
            d.purges.emplace_back(0u, uint32(SPELL_BLESSING), uint8(2));
            d.purges.emplace_back(uint32(kEntry), uint32(SPELL_FRENZY), uint8(1));
            d.interrupts.emplace_back(uint32(NPC_SPIRIT_LORKHAN), uint32(SPELL_PRAYER_OF_HEALING), uint8(3));
            // TK16: events only (swapAtStacks 0); the swap fires from Maul at every second stack.
            if (Heroic())
                d.tauntSwaps.emplace_back(uint32(kEntry), uint32(SPELL_LACERATE), uint8(0));
        }
        d.phase = _f.phase;
        if (_hm)
            _hm->ConfigureDescriptor(*this, d);
        Mechanic::Describe(me, std::move(d));
        Mechanic::SetPhase(me, _f.phase);
    }

    // Section 7 #16 A: the bot tank holds Thekal at the east end (a wall behind for the Punch), Zath apart.
    void Park()
    {
        BossMechanics::Eligibility tankOnly;
        tankOnly.roles = BossMechanics::Role::Tank;
        if (_f.parkThekal)
            Mechanic::Cancel(me, _f.parkThekal);
        Position const east(kThekalTankSpot.x, kThekalTankSpot.y, kThekalTankSpot.z, 0.f);
        MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(east), kParkYd, Ms(Tune::kParkMs));
        ref.Park(me).NoTelegraph().Eligible(tankOnly).Tag(TAG_PARK);
        _f.parkThekal = ref.Handle();
        if (_f.parkZath)
            Mechanic::Cancel(me, _f.parkZath);
        _f.parkZath = {};
        Creature* zath = Body(MEMBER_ZATH);
        if (_f.phase == 1 && zath && zath->IsAlive())
        {
            Position const north(kZathTankSpot.x, kZathTankSpot.y, kZathTankSpot.z, 0.f);
            MechanicRef zref = Mechanic::Circle(me, BossMechanics::Anchor(north), kParkYd, Ms(Tune::kParkMs));
            zref.Park(zath).NoTelegraph().Eligible(tankOnly).Tag(TAG_PARK);
            _f.parkZath = zref.Handle();
        }
    }

    // ================================================================================================================
    // Phase 1: the three
    // ================================================================================================================

    void BeatPhaseOne(uint32 now)
    {
        // TK1: the risers.
        std::array<bool, MEMBER_COUNT> const due = _f.oath.DueRisers(now);
        for (uint8 i = 0; i < MEMBER_COUNT; ++i)
            if (due[i])
                Rise(Member(i), now);
        UpdateFury(now);
        if (now >= _f.nextBalanceLogMs)
        {
            _f.nextBalanceLogMs = NextDue(_f.nextBalanceLogMs, Tune::kBalanceLogEveryMs, now);
            LogBalance();
        }

        // TK3: the Blessing's end and turn.
        if (_f.blessed >= 0 && now >= _f.blessingEndMs)
            EndBlessing(now);
        if (now >= _f.nextBlessingMs)
        {
            _f.nextBlessingMs = NextDue(_f.nextBlessingMs, Tune::kBlessingEveryMs, now);
            NextBlessing(now, "beat");
        }

        // TK9: Thekal's own kit (not while he lies dead or spins).
        bool const thekalFree = !_f.oath.IsDown(MEMBER_THEKAL) && !_f.storm.active;
        if (now >= _f.nextCleaveMs && thekalFree && !me->HasUnitState(UNIT_STATE_CASTING))
        {
            _f.nextCleaveMs = NextDue(_f.nextCleaveMs, Tune::kCleaveEveryMs, now);
            Cleave();
        }
        if (now >= _f.nextSilenceMs && thekalFree)
        {
            _f.nextSilenceMs = NextDue(_f.nextSilenceMs, Tune::kSilenceEveryMs, now);
            Silence(nullptr);
        }
    }

    // BR-TK: the three bars as the bots level them (Mechanic::AddKillTogether): the healthiest standing member (where
    // the DPS should be), the spread and each member's health. Lying dead counts as down.
    void LogBalance()
    {
        std::array<float, MEMBER_COUNT> pcts{};
        std::array<bool, MEMBER_COUNT> up = _f.oath.Up();
        for (uint8 i = 0; i < MEMBER_COUNT; ++i)
        {
            Creature* body = Body(Member(i));
            pcts[i] = body ? body->GetHealthPct() : 0.f;
            up[i] = up[i] && body && body->IsAlive();
        }
        OathBalance const b = BalanceOf(pcts, up);
        auto down = [&up](Member m) { return up[m] ? "" : "(down)"; };
        // BR-F: shield=1 while Lor'Khan's shield is up (the bots' pick is then Lor'Khan, shield first, not target=).
        Creature* lorkhan = Body(MEMBER_LORKHAN);
        bool const shield = lorkhan
            && (lorkhan->HasAura(SPELL_PRAYER_SHIELD) || lorkhan->HasAura(SPELL_LIGHTNING_SHIELD));
        Log("balance", Acore::StringFormat("target={} spread={:.1f} thekal={:.1f}{} lorkhan={:.1f}{} zath={:.1f}{} "
            "shield={}", b.top < MEMBER_COUNT ? kMemberKeys[b.top] : "-", b.spread, pcts[MEMBER_THEKAL],
            down(MEMBER_THEKAL), pcts[MEMBER_LORKHAN], down(MEMBER_LORKHAN), pcts[MEMBER_ZATH], down(MEMBER_ZATH),
            shield ? 1 : 0));
    }

    // TK1: a broken oath.
    void Rise(Member m, uint32 now)
    {
        Creature* body = Body(m);
        uint32 const stacks = _f.oath.Rise(m);
        if (!body || !body->IsAlive())
            return;
        StandUp(body, RiseHealth(body->GetMaxHealth(), Heroic()));
        body->CastSpell(body, SPELL_RISE_IMPACT_VISUAL, true);
        for (uint8 i = 0; i < MEMBER_COUNT; ++i)
            if (Creature* other = Body(Member(i)))
                if (other->IsAlive())
                    other->CastSpell(other, SPELL_BROKEN_OATH, true);
        Say(body, m == MEMBER_THEKAL ? uint8(EMOTE_THEKAL_RISES) : uint8(EMOTE_ZEALOT_RISES));
        LogCycle("broken-oath", Acore::StringFormat("member={} stacks={} health={} time={}s", kMemberKeys[m], stacks,
            body->GetHealth(), now / 1000));
    }

    // TK2: Oathbound Fury on the living while one lies dead (rule 31: reasserted every second).
    void UpdateFury(uint32 now)
    {
        bool const on = _f.phase == 1 && _f.oath.AnyDown();
        int32 const pct = int32(FuryDamagePct(Heroic(), now - _f.oath.WindowOpenAt()));
        for (uint8 i = 0; i < MEMBER_COUNT; ++i)
        {
            Creature* body = Body(Member(i));
            if (!body || !body->IsAlive())
                continue;
            if (!on || _f.oath.IsDown(Member(i)))
            {
                body->RemoveAurasDueToSpell(SPELL_OATHBOUND_FURY);
                continue;
            }
            Aura* aura = body->GetAura(SPELL_OATHBOUND_FURY);
            if (!aura)
                aura = body->AddAura(SPELL_OATHBOUND_FURY, body);
            if (aura)
                if (AuraEffect* eff = aura->GetEffect(EFFECT_0))
                    if (eff->GetAmount() != pct)
                        eff->ChangeAmount(pct);
        }
        if (_f.furyOn && !on)
            Log("fury", "off");
        _f.furyOn = on;
    }

    // TK3: the next turn's member (a member lying dead passes it on).
    bool NextBlessing(uint32 now, char const* why)
    {
        if (_f.blessed >= 0)
            EndBlessing(now);
        Member const m = BlessingTarget(_f.blessingTurn++, _f.oath.Up());
        if (m == MEMBER_COUNT)
            return false;
        Creature* body = Body(m);
        if (!body || !body->IsAlive())
            return false;
        _f.blessed = int8(m);
        _f.blessingEndMs = now + Tune::kBlessingMs;
        ++_f.blessings;
        body->CastSpell(body, SPELL_BLESSING, true);
        Say(body, m == MEMBER_THEKAL ? uint8(EMOTE_THEKAL_BLESSED) : uint8(EMOTE_ZEALOT_BLESSED));
        if (Creature* spirit = me->SummonCreature(NPC_SHIRVALLAH_SPIRIT, body->GetPositionX(), body->GetPositionY(),
            body->GetPositionZ() + 2.f, body->GetOrientation(), TEMPSUMMON_TIMED_DESPAWN, 3000))
            spirit->CastSpell(spirit, SPELL_SPIRIT_ROAR, true);
        // TK10 (H) Shared Blood: the blessed one's bar to the highest living member's.
        std::string shared = "-";
        if (Heroic())
        {
            std::array<float, MEMBER_COUNT> pcts = { { 0.f, 0.f, 0.f } };
            for (uint8 i = 0; i < MEMBER_COUNT; ++i)
                if (Creature* b = Body(Member(i)))
                    pcts[i] = b->IsAlive() ? b->GetHealthPct() : 0.f;
            float const target = SharedBloodPct(pcts, _f.oath.Up(), m);
            if (target > body->GetHealthPct())
            {
                body->SetHealth(std::max<uint32>(1, uint32(double(body->GetMaxHealth()) * target / 100.0)));
                shared = Acore::StringFormat("{:.1f}->{:.1f}", pcts[m], target);
            }
        }
        LogCycle("blessing", Acore::StringFormat("member={} turn={} why={} shared={}", kMemberKeys[m],
            _f.blessingTurn, why, shared));
        switch (m)
        {
            case MEMBER_THEKAL: StartBladestorm(now); break;
            case MEMBER_LORKHAN: StartPrayer(body, false, now); break;
            case MEMBER_ZATH: StartStrike(body, false, now); break;
            default: break;
        }
        return true;
    }

    void EndBlessing(uint32 /*now*/)
    {
        if (_f.blessed < 0)
            return;
        Member const m = Member(_f.blessed);
        EndBlessedMove(m, "end");
        _f.blessed = -1;
    }

    // The blessed move ends with the Blessing, or early when its member falls.
    void EndBlessedMove(Member m, char const* why)
    {
        if (m == MEMBER_THEKAL && _f.storm.active)
            StopBladestorm(why);
        else if (m == MEMBER_ZATH && _f.strike.active && _f.strike.striker == _zath)
            EndStrike(why);
        else if (m == MEMBER_LORKHAN && _f.prayer.active && _f.prayer.caster == _lorkhan && std::string(why) == "fell")
            EndPrayer(why);
        if (Creature* body = Body(m))
            body->RemoveAurasDueToSpell(SPELL_BLESSING);
    }

    // ---- TK4 Bladestorm -------------------------------------------------------------------------------------------

    void StartBladestorm(uint32 now)
    {
        if (_f.storm.active)
            StopBladestorm("restart");
        _f.storm = StormRun();
        _f.storm.active = true;
        _f.storm.startMs = now;
        _f.storm.nextMoveMs = now;
        _f.storm.nextRetargetMs = now;
        ++_f.storms;
        me->InterruptNonMeleeSpells(false);
        me->SetReactState(REACT_PASSIVE);
        me->AttackStop();
        me->AddAura(SPELL_BLADESTORM_STATE, me);
        RegisterStormZone(now, Tune::kBladestormWarnMs);
        Log("bladestorm", Acore::StringFormat("radius={:.0f} walk={}% heroic={}", BladestormRadius(Heroic(), 0),
            BladestormWalkPct(Heroic()), Heroic() ? 1 : 0));
    }

    void RegisterStormZone(uint32 now, uint32 warnMs)
    {
        if (_f.storm.zone)
            Mechanic::Cancel(me, _f.storm.zone);
        uint32 const end = _f.storm.startMs + Tune::kBlessingMs;
        uint32 const left = end > now + warnMs ? end - now - warnMs : Tune::kBladestormTickMs;
        float const r = BladestormRadius(Heroic(), now - _f.storm.startMs);
        MechanicRef ref = Mechanic::Zone(me, BossMechanics::Shapes::Circle(BossMechanics::Anchor(me), r),
            Ms(warnMs));
        ref.Persistent(Ms(left), Ms(Tune::kBladestormTickMs)).Damage(Tune::kBladestormPct)
            .TankDamage(Tune::kBladestormPct).Spell(SPELL_BLADESTORM_HIT).Rider(SPELL_BLADESTORM_WOUND)
            .Color(BossMechanics::Color::Red).Tag(TAG_BLADESTORM);
        if (Heroic())
            ref.OnHit(OnThekalHit([](boss_thekal_rework& ai, Unit* hit)
            {
                ai.me->CastSpell(hit, SPELL_REND, true);
            }));
        _f.storm.zone = ref.Handle();
    }

    void UpdateStorm(uint32 now)
    {
        if (!_f.storm.active)
            return;
        if (now >= _f.storm.startMs + Tune::kBlessingMs || !me->IsAlive())
        {
            StopBladestorm("end");
            return;
        }
        // Heroic: the storm grows 2 yd a whole second (a new zone each step; the old one is cancelled, rule 23).
        if (Heroic())
        {
            uint32 const step = (now - _f.storm.startMs) / 1000;
            if (step != _f.storm.radiusStep && now >= _f.storm.startMs + Tune::kBladestormWarnMs)
            {
                _f.storm.radiusStep = step;
                RegisterStormZone(now, 0);
            }
        }
        if (now < _f.storm.nextMoveMs)
            return;
        _f.storm.nextMoveMs = now + 500;
        std::vector<Player*> players = FightPlayers();
        if (players.empty())
            return;
        Player* target = nullptr;
        if (Heroic())
        {
            // Ruling 90: at the farthest player, at 30% speed.
            float best = -1.f;
            for (Player* p : players)
                if (me->GetExactDist2d(p) > best)
                {
                    best = me->GetExactDist2d(p);
                    target = p;
                }
        }
        else
        {
            target = ObjectAccessor::GetPlayer(*me, _f.storm.target);
            if (!target || !target->IsAlive() || now >= _f.storm.nextRetargetMs)
            {
                target = players[urand(0, uint32(players.size() - 1))];
                _f.storm.nextRetargetMs = now + Tune::kBladestormRetargetMs;
            }
        }
        if (!target)
            return;
        _f.storm.target = target->GetGUID();
        float const speed = me->GetSpeed(MOVE_RUN) * float(BladestormWalkPct(Heroic())) / 100.f;
        me->GetMotionMaster()->MovePoint(0, target->GetPosition(), FORCED_MOVEMENT_NONE, speed);
    }

    void StopBladestorm(char const* why)
    {
        if (!_f.storm.active)
            return;
        if (_f.storm.zone)
            Mechanic::Cancel(me, _f.storm.zone);
        _f.storm = StormRun();
        me->RemoveAurasDueToSpell(SPELL_BLADESTORM_STATE);
        if (!_f.oath.IsDown(MEMBER_THEKAL) && _f.phase == 1)
        {
            me->SetReactState(REACT_AGGRESSIVE);
            if (Unit* victim = me->SelectVictim())
                AttackStart(victim);
        }
        LogCycle("bladestorm-end", Acore::StringFormat("why={}", why));
    }

    // ---- TK5 Prayer of Healing ------------------------------------------------------------------------------------

    bool StartPrayer(Creature* caster, bool spirit, uint32 now)
    {
        if (!caster || !caster->IsAlive() || _f.prayer.active)
            return false;
        _f.prayer = PrayerRun();
        _f.prayer.active = true;
        _f.prayer.spirit = spirit;
        _f.prayer.caster = caster->GetGUID();
        _f.prayer.startMs = now;
        _f.prayer.nextVolleyMs = now + Tune::kSmiteVolleyEveryMs;
        ++_f.prayers;
        caster->InterruptNonMeleeSpells(false);
        if (!spirit)
        {
            // The shield: 3,000 a player, H 3,500 (clamped held count, the test scale; GAP-1, rule 20 B).
            uint32 const perPlayer = DungeonKit::Raid::ScaledPerPlayer(PrayerShieldPerPlayer(Heroic()),
                HealthScalePct());
            int32 const amount = int32(DungeonKit::RaidCount::HealthFor(Held(), perPlayer));
            _f.prayer.shieldSpell = Heroic() ? uint32(SPELL_LIGHTNING_SHIELD) : uint32(SPELL_PRAYER_SHIELD);
            _f.prayer.shieldFull = uint32(amount);
            caster->CastCustomSpell(caster, _f.prayer.shieldSpell, &amount, nullptr, nullptr, true);
            ShieldImmunities(caster, true);
        }
        caster->CastSpell(caster, SPELL_PRAYER_OF_HEALING, false);
        LogCycle("prayer", Acore::StringFormat("caster={} shield={} heroic={}", caster->GetName(),
            _f.prayer.shieldFull, Heroic() ? 1 : 0));
        return true;
    }

    void UpdatePrayer(uint32 now)
    {
        if (!_f.prayer.active)
            return;
        Creature* caster = me->GetMap()->GetCreature(_f.prayer.caster);
        if (!caster || !caster->IsAlive())
        {
            EndPrayer("caster-gone");
            return;
        }
        if (_f.prayer.shieldSpell && !_f.prayer.broken)
        {
            Aura* shield = caster->GetAura(_f.prayer.shieldSpell);
            AuraEffect* eff = shield ? shield->GetEffect(EFFECT_0) : nullptr;
            uint32 const left = eff ? uint32(std::max(0, eff->GetAmount())) : 0;
            if (!shield || !left)
            {
                _f.prayer.broken = true;
                caster->RemoveAurasDueToSpell(_f.prayer.shieldSpell);
                ShieldImmunities(caster, false);
                if (Heroic())
                    Discharge(caster, "break");
                LogCycle("prayer-shield-broken", Acore::StringFormat("caster={}", caster->GetName()));
            }
            else if (Heroic() && !_f.prayer.halfDone && ShieldAtHalf(left, _f.prayer.shieldFull))
            {
                _f.prayer.halfDone = true;
                Discharge(caster, "half");
            }
        }
        // TK7 heroic: while he prays, Smite hits 1 per 5 at once every 2 s.
        if (Heroic() && now >= _f.prayer.nextVolleyMs)
        {
            _f.prayer.nextVolleyMs = NextDue(_f.prayer.nextVolleyMs, Tune::kSmiteVolleyEveryMs, now);
            std::vector<Player*> const hit = PickRandom(FightPlayers(), Targets(Tune::kSmiteVolleyPer));
            for (Player* p : hit)
                caster->CastSpell(p, SPELL_SMITE_VOLLEY, true);
            Log("smite-volley", Acore::StringFormat("n={} targets={}", hit.size(), Names(hit)));
        }
        // Rule 21: a cast that ended with neither callback (a stun with no interrupt event) is polled.
        if (now > _f.prayer.startMs + Tune::kPrayerCastMs + 1500 || (now > _f.prayer.startMs + 500
            && !caster->FindCurrentSpellBySpellId(SPELL_PRAYER_OF_HEALING)))
            EndPrayer("lost");
    }

    // TK5 heroic: the Lightning Shield's discharge, 15% to everyone fighting.
    void Discharge(Creature* caster, char const* why)
    {
        std::vector<Player*> const players = FightPlayers();
        for (Player* p : players)
            caster->CastSpell(p, SPELL_LIGHTNING_DISCHARGE, true);
        Log("discharge", Acore::StringFormat("why={} hit={}", why, players.size()));
    }

    void EndPrayer(char const* why)
    {
        if (!_f.prayer.active)
            return;
        PrayerRun const run = _f.prayer;
        _f.prayer = PrayerRun();
        Creature* caster = me->GetMap()->GetCreature(run.caster);
        bool const success = std::string(why) == "cast";
        if (caster)
        {
            if (run.shieldSpell)
                caster->RemoveAurasDueToSpell(run.shieldSpell);
            ShieldImmunities(caster, false);
            if (!success && caster->IsAlive())
                caster->InterruptSpell(CURRENT_GENERIC_SPELL, false);
        }
        if (std::string(why) == "kicked")
            ++_f.prayersKicked;
        uint32 healed = 0;
        if (success && caster)
        {
            // The living three (a spirit's Prayer: the tiger).
            std::vector<Creature*> targets;
            if (run.spirit)
                targets.push_back(me);
            else
                for (uint8 i = 0; i < MEMBER_COUNT; ++i)
                    if (Creature* b = Body(Member(i)))
                        if (b->IsAlive() && !_f.oath.IsDown(Member(i)))
                            targets.push_back(b);
            for (Creature* t : targets)
            {
                int32 const amount = int32(uint64(t->GetMaxHealth()) * Tune::kPrayerHealPct / 100);
                caster->CastCustomSpell(t, SPELL_PRAYER_HEAL, &amount, nullptr, nullptr, true);
                ++healed;
            }
        }
        LogCycle("prayer-end", Acore::StringFormat("why={} healed={} shield_broken={}", why, healed,
            run.broken ? 1 : 0));
    }

    // ---- TK6 Shadowstrike ------------------------------------------------------------------------------------------

    bool StartStrike(Creature* striker, bool spirit, uint32 now)
    {
        if (!striker || !striker->IsAlive() || _f.strike.active)
            return false;
        _f.strike = StrikeRun();
        _f.strike.active = true;
        _f.strike.striker = striker->GetGUID();
        _f.strike.roundsLeft = Tune::kShadowstrikeRounds;
        _f.strike.nextRoundMs = now;
        _f.strike.endMs = now + (Tune::kShadowstrikeRounds - 1) * Tune::kShadowstrikeRoundMs
            + Tune::kShadowstrikeWarnMs + 500;
        ++_f.strikes;
        if (!spirit)
        {
            striker->SetReactState(REACT_PASSIVE);
            striker->AttackStop();
        }
        Log("shadowstrike", Acore::StringFormat("striker={} rounds={} per_round={}", striker->GetName(),
            Tune::kShadowstrikeRounds, Heroic() ? Targets(Tune::kShadowstrikePerHeroic) : 1));
        return true;
    }

    void UpdateStrike(uint32 now)
    {
        if (!_f.strike.active)
            return;
        Creature* striker = me->GetMap()->GetCreature(_f.strike.striker);
        if (!striker || !striker->IsAlive())
        {
            EndStrike("striker-gone");
            return;
        }
        if (_f.strike.roundsLeft && now >= _f.strike.nextRoundMs)
        {
            --_f.strike.roundsLeft;
            _f.strike.nextRoundMs += Tune::kShadowstrikeRoundMs;
            StrikeRound(striker);
        }
        if (!_f.strike.roundsLeft && now >= _f.strike.endMs)
            EndStrike("end");
    }

    // The angle that turns a bot's cone off the raid: from the others' centroid through the bot.
    static float AwayFromRaid(Player const* target, std::vector<Player*> const& players)
    {
        float cx = 0.f;
        float cy = 0.f;
        uint32 n = 0;
        for (Player const* p : players)
            if (p != target)
            {
                cx += p->GetPositionX();
                cy += p->GetPositionY();
                ++n;
            }
        if (!n)
            return target->GetOrientation();
        cx /= float(n);
        cy /= float(n);
        float const dx = target->GetPositionX() - cx;
        float const dy = target->GetPositionY() - cy;
        if (dx * dx + dy * dy < 0.01f)
            return target->GetOrientation();
        return Position::NormalizeOrientation(std::atan2(dy, dx));
    }

    void StrikeRound(Creature* striker)
    {
        std::vector<Player*> const players = FightPlayers();
        uint32 const n = Heroic() ? Targets(Tune::kShadowstrikePerHeroic) : 1;
        std::vector<Player*> const struck = PickRandom(players, n);
        float const pct = ShadowstrikePct(Heroic());
        uint32 i = 0;
        for (Player* target : struck)
        {
            float const o = target->GetOrientation();
            float const bx = target->GetPositionX() - std::cos(o) * Tune::kShadowstepBehindYd;
            float const by = target->GetPositionY() - std::sin(o) * Tune::kShadowstepBehindYd;
            float const bz = target->GetPositionZ();
            Creature* unit = striker;
            if (i == 0)
                striker->NearTeleportTo(bx, by, bz, o);
            else
            {
                unit = me->SummonCreature(NPC_ZATH_SHADOW, bx, by, bz, o, TEMPSUMMON_TIMED_DESPAWN,
                    Tune::kShadowstrikeRoundMs);
                if (unit)
                    unit->AddAura(SPELL_SHADOW_FORM, unit);
            }
            if (unit)
            {
                unit->CastSpell(unit, SPELL_SHADOWSTEP, true);
                unit->SetFacingTo(o);
                unit->CastSpell(unit, SPELL_SHADOWSTRIKE_CAST, false);
            }
            me->AddAura(SPELL_SHADOWSTRIKE_MARK, target);
            // Ruling 94: the cone runs the way its target faces (a human turns it); a bot's is aimed off the raid.
            BossMechanics::ZoneSpec spec = BossMechanics::Shapes::Cone(BossMechanics::Anchor(target),
                Tune::kShadowstrikeConeDeg, Tune::kShadowstrikeYd);
            bool const bot = ZulGurubKit::IsBotPlayer(target);
            if (bot)
            {
                spec.anchor.followFacing = false;
                spec.anchor.point.SetOrientation(AwayFromRaid(target, players));
            }
            Track(Mechanic::Zone(me, spec, Ms(Tune::kShadowstrikeWarnMs)).Damage(pct).TankDamage(pct)
                .Spell(SPELL_SHADOWSTRIKE_HIT).Color(BossMechanics::Color::Red).Tag(TAG_SHADOWSTRIKE));
            ++i;
        }
        LogCycle("shadowstrike-round", Acore::StringFormat("left={} struck={} pct={:.0f}", _f.strike.roundsLeft,
            Names(struck), pct));
    }

    void EndStrike(char const* why)
    {
        if (!_f.strike.active)
            return;
        ObjectGuid const striker = _f.strike.striker;
        _f.strike = StrikeRun();
        if (striker == _zath)
            if (Creature* zath = me->GetMap()->GetCreature(striker))
                if (zath->IsAlive() && !_f.oath.IsDown(MEMBER_ZATH) && _f.phase == 1)
                {
                    zath->SetReactState(REACT_AGGRESSIVE);
                    if (Unit* victim = zath->SelectVictim())
                        zath->AI()->AttackStart(victim);
                }
        Log("shadowstrike-end", Acore::StringFormat("why={}", why));
    }

    // ---- TK9 Mortal Cleave, Silence; TK7, TK8 for the test command -------------------------------------------------

    bool Cleave()
    {
        Unit* victim = me->GetVictim();
        if (!victim)
            return false;
        me->CastSpell(victim, SPELL_MORTAL_CLEAVE, false);
        Log("cleave", Acore::StringFormat("target={}", victim->GetName()));
        return true;
    }

    bool Silence(Player* forced)
    {
        Player* target = forced ? forced : RandomFightPlayer();
        if (!target)
            return false;
        me->CastSpell(target, SPELL_SILENCE, true);
        Log("silence", Acore::StringFormat("target={}", target->GetName()));
        return true;
    }

    bool CastSmite(Player* forced)
    {
        Creature* lorkhan = Body(MEMBER_LORKHAN);
        Player* target = forced ? forced : RandomFightPlayer();
        if (!lorkhan || !lorkhan->IsAlive() || !target || _f.oath.IsDown(MEMBER_LORKHAN))
            return false;
        lorkhan->CastSpell(target, SPELL_SMITE, false);
        return true;
    }

    bool CastGreatHeal()
    {
        Creature* lorkhan = Body(MEMBER_LORKHAN);
        Creature* target = LowestMember();
        if (!lorkhan || !lorkhan->IsAlive() || !target || _f.oath.IsDown(MEMBER_LORKHAN))
            return false;
        int32 const amount = int32(uint64(target->GetMaxHealth()) * Tune::kGreatHealPct / 100);
        lorkhan->CastCustomSpell(target, SPELL_GREAT_HEAL, &amount, nullptr, nullptr, false);
        Log("great-heal-cast", Acore::StringFormat("target={} amount={}", target->GetName(), amount));
        return true;
    }

public:
    // Lor'Khan's AI asks for the next Great Heal (TK8, every 20 s).
    bool GreatHealDue(uint32 now) const { return InPhaseOne() && now >= _f.nextGreatHealMs; }
    void GreatHealCast(uint32 now)
    {
        _f.nextGreatHealMs = NextDue(_f.nextGreatHealMs, Tune::kGreatHealEveryMs, now);
        CastGreatHeal();
    }

private:
    // ================================================================================================================
    // The rise to the tiger
    // ================================================================================================================

    void AllDown(uint32 now)
    {
        UpdateFury(now);
        for (uint8 i = 0; i < MEMBER_COUNT; ++i)
            if (Creature* b = Body(Member(i)))
                b->RemoveAurasDueToSpell(SPELL_OATHBOUND_FURY);
        if (_f.storm.active)
            StopBladestorm("all-down");
        if (_f.strike.active)
            EndStrike("all-down");
        if (_f.prayer.active)
            EndPrayer("all-down");
        _f.blessed = -1;
        if (_hm && _hm->OnAllDown(*this))
        {
            _f.phase = 3;
            _f.hmPhase2 = true;
            Describe();
            LogCycle("all-down", "hardmode=1");
            return;
        }
        _f.phase = 2;
        _f.standAtMs = now + Tune::kRiseStandMs;
        _f.formAtMs = _f.standAtMs + Tune::kRiseFormMs;
        for (Member m : { MEMBER_LORKHAN, MEMBER_ZATH })
            if (Creature* z = Body(m))
                if (z->IsAlive())
                {
                    z->SetControlled(false, UNIT_STATE_ROOT);
                    Unit::Kill(z, z);
                }
        if (_f.parkZath)
            Mechanic::Cancel(me, _f.parkZath);
        _f.parkZath = {};
        LogCycle("all-down", Acore::StringFormat("time={}s broken={}", now / 1000, _f.oath.BrokenOaths()));
    }

    void BeatRise(uint32 now)
    {
        if (!_f.stood && now >= _f.standAtMs)
        {
            _f.stood = true;
            me->SetStandState(UNIT_STAND_STATE_STAND);
            me->CastSpell(me, SPELL_RISE_IMPACT_VISUAL, true);
            Talk(SAY_TIGER);
        }
        if (now < _f.formAtMs)
            return;
        me->CastSpell(me, SPELL_TIGER_FORM, true);
        me->LoadEquipment(0, true);
        SetBodyHealth(me, TigerHealthPerPlayer(Heroic()), 100.f);
        me->RemoveUnitFlag(UNIT_FLAG_NOT_SELECTABLE);
        me->SetReactState(REACT_AGGRESSIVE);
        _f.phase = 3;
        _f.nextPounceMs = now + Tune::kPounceFirstMs;
        _f.nextPunchMs = now + Tune::kPunchFirstMs;
        _f.nextRoarMs = now + Tune::kRoarFirstMs;
        _f.nextGuardiansMs = now + Tune::kGuardiansFirstMs;
        _f.nextFrenzyMs = now + Tune::kFrenzyFirstMs;
        _f.nextTigerTurnMs = now + Tune::kTigerBlessingFirstMs;
        _f.nextMaulMs = now + Tune::kMaulFirstMs;
        Describe();
        Park();
        if (Unit* victim = me->SelectVictim())
            AttackStart(victim);
        LogCycle("tiger", Acore::StringFormat("time={}s health={} broken={}", now / 1000, me->GetMaxHealth(),
            _f.oath.BrokenOaths()));
    }

    // ================================================================================================================
    // Phase 2: the tiger
    // ================================================================================================================

    void BeatTiger(uint32 now)
    {
        if (!_f.enraged && me->HealthBelowPct(int32(Tune::kEnrageBelowPct)))
        {
            _f.enraged = true;
            me->CastSpell(me, SPELL_ENRAGE, true);
            LogCycle("enrage");
        }
        if (now >= _f.nextFrenzyMs)
        {
            _f.nextFrenzyMs = NextDue(_f.nextFrenzyMs, Tune::kFrenzyEveryMs, now);
            me->CastSpell(me, SPELL_FRENZY, true);
            LogCycle("frenzy");
        }
        if (now >= _f.nextTigerTurnMs)
        {
            _f.nextTigerTurnMs = NextDue(_f.nextTigerTurnMs, TigerBlessingEveryMs(Heroic()), now);
            TigerTurnNow(now);
        }
        if (now >= _f.nextRoarMs)
        {
            _f.nextRoarMs = NextDue(_f.nextRoarMs, Tune::kRoarEveryMs, now);
            Roar();
        }
        if (now >= _f.nextGuardiansMs)
        {
            _f.nextGuardiansMs = NextDue(_f.nextGuardiansMs, Tune::kGuardiansEveryMs, now);
            SummonGuardians(now);
        }
        bool const busy = me->HasUnitState(UNIT_STATE_CASTING);
        if (now >= _f.nextPunchMs && !busy)
        {
            _f.nextPunchMs = NextDue(_f.nextPunchMs, Tune::kPunchEveryMs, now);
            ForcePunch(now);
        }
        else if (now >= _f.nextPounceMs && !busy)
        {
            bool const chained = _f.chainLeft > 0;
            if (chained)
                --_f.chainLeft;
            _f.nextPounceMs = chained && _f.chainLeft ? now + Tune::kPounceChainGapMs
                : NextDue(_f.nextPounceMs, Tune::kPounceEveryMs, now);
            Pounce(nullptr, now);
        }
        if (Heroic())
        {
            if (now >= _f.nextMaulMs)
            {
                _f.nextMaulMs = NextDue(_f.nextMaulMs, Tune::kMaulEveryMs, now);
                Maul();
            }
            UpdateLeaps(now);
        }
    }

    // TK13 / TK17: the tiger's own Blessing (Bloodlust and three Pounces), or on heroic a zealot's spirit.
    void TigerTurnNow(uint32 now)
    {
        TigerTurn const turn = Heroic() ? TigerTurnFor(_f.tigerTurn) : TigerTurn::Tiger;
        ++_f.tigerTurn;
        ++_f.blessings;
        switch (turn)
        {
            case TigerTurn::Tiger:
                me->CastSpell(me, SPELL_BLESSING, true);
                Talk(EMOTE_THEKAL_BLESSED);
                _f.chainLeft = Tune::kPounceChain;
                _f.nextPounceMs = now;
                LogCycle("tiger-blessing", Acore::StringFormat("pounces={}", Tune::kPounceChain));
                break;
            case TigerTurn::SpiritLorkhan:
                RaiseSpirit(MEMBER_LORKHAN, now);
                break;
            case TigerTurn::SpiritZath:
                RaiseSpirit(MEMBER_ZATH, now);
                break;
        }
    }

    // TK17: a zealot's spirit rises for 8 s where he fell, with his blessed move.
    bool RaiseSpirit(Member m, uint32 now)
    {
        Creature* body = Body(m);
        Position at = body ? body->GetPosition() : me->GetPosition();
        uint32 const entry = m == MEMBER_LORKHAN ? uint32(NPC_SPIRIT_LORKHAN) : uint32(NPC_SPIRIT_ZATH);
        Creature* spirit = me->SummonCreature(entry, at, TEMPSUMMON_TIMED_DESPAWN, Tune::kSpiritMs + 1000);
        if (!spirit)
            return false;
        spirit->CastSpell(spirit, SPELL_SPIRIT_RISE, true);
        Say(spirit, EMOTE_SPIRIT_RISES);
        bool const ok = m == MEMBER_LORKHAN ? StartPrayer(spirit, true, now) : StartStrike(spirit, true, now);
        LogCycle("spirit", Acore::StringFormat("member={} move={}", kMemberKeys[m], ok ? 1 : 0));
        return ok;
    }

    // ---- TK11 Pounce ---------------------------------------------------------------------------------------------

    bool Pounce(Player* forced, uint32 now)
    {
        std::vector<Player*> const players = FightPlayers();
        Player* target = forced;
        if (!target)
        {
            std::vector<Player*> far;
            for (Player* p : players)
                if (me->GetExactDist2d(p) > Tune::kPounceMinRangeYd)
                    far.push_back(p);
            std::vector<Player*> const& from = far.empty() ? players : far;
            if (from.empty())
                return false;
            target = from[urand(0, uint32(from.size() - 1))];
        }
        if (!target)
            return false;
        ++_f.pounces;
        me->AddAura(SPELL_POUNCE_MARK, target);
        ObjectGuid const guid = target->GetGUID();
        MechanicRef ref = Mechanic::RunOut(me, target, Tune::kPounceYd, Ms(Tune::kPounceWarnMs));
        ref.Damage(Tune::kPouncePct).TankDamage(Tune::kPouncePct).Spell(SPELL_POUNCE_SPLASH)
            .Rider(SPELL_POUNCE_KNOCKDOWN).Color(BossMechanics::Color::Red).Tag(TAG_POUNCE);
        if (Heroic())
            ref.OnHit(OnThekalHit([](boss_thekal_rework& ai, Unit* hit)
            {
                ai.me->CastSpell(hit, SPELL_LACERATE, true);
            }));
        ref.OnResolve(OnThekalResolve([guid](boss_thekal_rework& ai, BossMechanics::ResolveResult const& r)
        {
            ai.PounceLands(guid, r);
        }));
        Track(ref.Handle());
        _f.pounceRuns.push_back({ guid, now + Tune::kPounceWarnMs - Tune::kPounceJumpLeadMs, false });
        LogCycle("pounce", Acore::StringFormat("target={} chain={}", target->GetName(), _f.chainLeft));
        return true;
    }

    void UpdatePounces(uint32 now)
    {
        for (auto it = _f.pounceRuns.begin(); it != _f.pounceRuns.end();)
        {
            if (!it->jumped && now >= it->jumpAtMs)
            {
                it->jumped = true;
                if (Player* p = ObjectAccessor::GetPlayer(*me, it->target))
                    if (p->IsAlive() && p->IsInMap(me))
                    {
                        float const d = me->GetExactDist2d(p);
                        float const speedXY = std::max(10.f, d * 1000.f / float(Tune::kPounceJumpLeadMs));
                        me->GetMotionMaster()->MoveJump(p->GetPositionX(), p->GetPositionY(), p->GetPositionZ(),
                            speedXY, Tune::kPounceJumpSpeedZ);
                    }
                it = _f.pounceRuns.erase(it);
            }
            else
                ++it;
        }
    }

public:
    // The marked player's own 40% and knockdown (the RunOut's circle took the others).
    void PounceLands(ObjectGuid guid, BossMechanics::ResolveResult const& r)
    {
        Player* p = ObjectAccessor::GetPlayer(*me, guid);
        bool const present = p && p->IsAlive() && p->IsInMap(me);
        if (present)
        {
            me->CastSpell(p, SPELL_POUNCE_HIT, true);
            me->CastSpell(p, SPELL_POUNCE_KNOCKDOWN, true);
            if (Heroic())
                me->CastSpell(p, SPELL_LACERATE, true);
            p->RemoveAurasDueToSpell(SPELL_POUNCE_MARK);
        }
        Log("pounce-land", Acore::StringFormat("target_hit={} others={}", present ? 1 : 0, r.hits.size()));
    }

private:
    // ---- TK12 Force Punch ----------------------------------------------------------------------------------------

    bool ForcePunch(uint32 /*now*/)
    {
        ++_f.punches;
        me->CastSpell(me, SPELL_FORCE_PUNCH_CAST, false);
        MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(me), Tune::kPunchYd, Ms(Tune::kPunchCastMs));
        ref.Damage(Tune::kPunchPct).TankDamage(Tune::kPunchPct).Spell(SPELL_FORCE_PUNCH_HIT)
            .Color(BossMechanics::Color::Red).Tag(TAG_FORCE_PUNCH);
        ref.OnHit(OnThekalHit([](boss_thekal_rework& ai, Unit* hit)
        {
            ai.me->CastSpell(hit, SPELL_FORCE_PUNCH_KNOCKBACK, true);
        }));
        Track(ref.Handle());
        LogCycle("force-punch");
        return true;
    }

    // ---- TK13 Roar, Guardians --------------------------------------------------------------------------------------

    void Roar()
    {
        ++_f.roars;
        std::vector<Player*> const players = FightPlayers();
        Talk(EMOTE_ROAR);
        for (Player* p : players)
            me->CastSpell(p, SPELL_ROAR, true);
        LogCycle("roar", Acore::StringFormat("hit={} pct={:.0f}", players.size(),
            Heroic() ? Tune::kRoarPctHeroic : Tune::kRoarPct));
    }

    // Rule 17: an arriving add takes the assist tank first (a tank who is not on Thekal), else the nearest player.
    Player* AssistTankFor(Creature* add)
    {
        Unit const* main = me->GetVictim();
        Player* best = nullptr;
        Player* nearest = nullptr;
        for (Player* p : FightPlayers())
        {
            if (!nearest || add->GetExactDist(p) < add->GetExactDist(nearest))
                nearest = p;
            if (p == main || !p->HasTankSpec())
                continue;
            if (!best || add->GetExactDist(p) < add->GetExactDist(best))
                best = p;
        }
        return best ? best : nearest;
    }

    void SummonGuardians(uint32 /*now*/)
    {
        uint32 const n = Targets(Tune::kGuardiansPer);
        uint32 made = 0;
        for (uint32 i = 0; i < n; ++i)
        {
            float const a = float(i) * 2.f * float(M_PI) / float(std::max<uint32>(1, n));
            float const x = me->GetPositionX() + std::cos(a) * Tune::kGuardianSpawnYd;
            float const y = me->GetPositionY() + std::sin(a) * Tune::kGuardianSpawnYd;
            float z = me->GetMapHeight(x, y, me->GetPositionZ() + 4.f);
            if (z <= INVALID_HEIGHT)
                z = me->GetPositionZ();
            Creature* g = me->SummonCreature(kEntryGuardian, x, y, z, a, TEMPSUMMON_CORPSE_TIMED_DESPAWN,
                Tune::kGuardianCorpseMs);
            if (!g)
                continue;
            ApplyAddHealth(g, Tune::kGuardianHealth);
            if (Player* t = AssistTankFor(g))
            {
                g->GetThreatMgr().AddThreat(t, 1000.f);
                g->AI()->AttackStart(t);
            }
            ++made;
        }
        _f.guardiansSummoned += made;
        LogCycle("guardians", Acore::StringFormat("n={} made={} health={}", n, made,
            DungeonKit::Raid::ScaledPerPlayer(Tune::kGuardianHealth, HealthScalePct())));
    }

    // TK15 (H): each Guardian leaps at a random player's spot every 8 s.
    void UpdateLeaps(uint32 now)
    {
        for (auto it = _f.guardians.begin(); it != _f.guardians.end();)
        {
            Creature* g = me->GetMap()->GetCreature(it->guid);
            if (!g || !g->IsAlive())
            {
                it = _f.guardians.erase(it);
                continue;
            }
            if (now >= it->nextLeapMs && !g->HasUnitState(UNIT_STATE_JUMPING))
            {
                it->nextLeapMs = NextDue(it->nextLeapMs, Tune::kLeapEveryMs, now);
                if (Player* p = RandomFightPlayer())
                {
                    Position const spot = p->GetPosition();
                    Track(Mechanic::Circle(me, BossMechanics::Anchor(spot), Tune::kLeapYd, Ms(Tune::kLeapWarnMs))
                        .Damage(Tune::kLeapPct).TankDamage(Tune::kLeapPct).Spell(SPELL_GUARDIAN_LEAP_HIT)
                        .Color(BossMechanics::Color::Red).Tag(TAG_GUARDIAN_LEAP)
                        .OnHit(OnThekalHit([](boss_thekal_rework& ai, Unit* hit)
                        {
                            ai.me->CastSpell(hit, SPELL_LACERATE, true);
                        })));
                    float const d = g->GetExactDist2d(spot.GetPositionX(), spot.GetPositionY());
                    float const speedXY = std::max(8.f, d * 1000.f / float(Tune::kLeapWarnMs));
                    g->GetMotionMaster()->MoveJump(spot, speedXY, Tune::kLeapJumpSpeedZ);
                    Log("guardian-leap", Acore::StringFormat("guardian={} target={}", g->GetGUID().GetCounter(),
                        p->GetName()));
                }
            }
            ++it;
        }
    }

    // TK16 (H): a Lacerate stack on his tank; at every second stack the other tank takes him.
    bool Maul()
    {
        Unit* victim = me->GetVictim();
        if (!victim)
            return false;
        ++_f.mauls;
        me->CastSpell(victim, SPELL_MAUL, true);
        me->CastSpell(victim, SPELL_LACERATE, true);
        Aura const* lacerate = victim->GetAura(SPELL_LACERATE, me->GetGUID());
        uint32 const stacks = lacerate ? lacerate->GetStackAmount() : 0;
        bool swap = false;
        bool const due = _f.maulHolder.Maul(victim->GetGUID().GetRawValue());
        if (due)
            swap = Mechanic::TauntSwapNow(me);
        LogCycle("maul", Acore::StringFormat("tank={} stacks={} due={} swap={}", victim->GetName(), stacks,
            due ? 1 : 0, swap ? 1 : 0));
        return true;
    }

    // ---- TK21 the hard enrage --------------------------------------------------------------------------------------

    void HardEnrage()
    {
        _f.hardEnraged = true;
        for (uint8 i = 0; i < MEMBER_COUNT; ++i)
            if (Creature* b = Body(Member(i)))
                if (b->IsAlive())
                    b->CastSpell(b, SPELL_LOST_TO_THE_TIGER, true);
        Talk(EMOTE_LOST_TO_THE_TIGER);
        LogCycle("hard-enrage", Acore::StringFormat("time={}s phase={}", FightMs() / 1000, _f.phase));
    }

    // ================================================================================================================
    // Registry callbacks: they capture the map and his guid only (a lambda the registry keeps never holds a Unit*)
    // ================================================================================================================

    template <typename Fn>
    std::function<void(BossMechanics::ResolveResult const&)> OnThekalResolve(Fn fn)
    {
        Map* map = me->GetMap();
        ObjectGuid const guid = me->GetGUID();
        return [map, guid, fn](BossMechanics::ResolveResult const& result)
        {
            if (boss_thekal_rework* ai = map ? ThekalAI(map->GetCreature(guid)) : nullptr)
                fn(*ai, result);
        };
    }

    template <typename Fn>
    std::function<void(Unit*)> OnThekalHit(Fn fn)
    {
        Map* map = me->GetMap();
        ObjectGuid const guid = me->GetGUID();
        return [map, guid, fn](Unit* hit)
        {
            if (!hit)
                return;
            if (boss_thekal_rework* ai = map ? ThekalAI(map->GetCreature(guid)) : nullptr)
                if (ai->InFight())
                    fn(*ai, hit);
        };
    }

public:
    // `.dbtest zg thekal state`.
    std::string TestState() const
    {
        uint32 const now = FightMs();
        std::string members;
        for (uint8 i = 0; i < MEMBER_COUNT; ++i)
            members += Acore::StringFormat(" {}={}", kMemberKeys[i], _f.oath.IsDown(Member(i))
                ? Acore::StringFormat("down({}s)", _f.oath.LeftMs(Member(i), now) / 1000) : std::string("up"));
        return Acore::StringFormat("{} phase={} hm2={}{} broken={} blessed={} next_blessing={}s storm={} prayer={} "
            "strike={} guardians={} hard_enrage={}", StateLine(), _f.phase, _f.hmPhase2 ? 1 : 0, members,
            _f.oath.BrokenOaths(), _f.blessed >= 0 ? kMemberKeys[_f.blessed] : "-",
            _f.nextBlessingMs > now ? (_f.nextBlessingMs - now) / 1000 : 0, _f.storm.active ? 1 : 0,
            _f.prayer.active ? 1 : 0, _f.strike.active ? 1 : 0, _f.guardians.size(), _f.hardEnraged ? 1 : 0);
    }

    // `.dbtest zg thekal fall <member>`: the member falls now (the lethal path).
    bool TestFall(Member m)
    {
        Creature* body = Body(m);
        if (!InPhaseOne() || !body || !body->IsAlive() || _f.oath.IsDown(m))
            return false;
        uint32 damage = body->GetHealth();
        MemberLethal(m, body, damage);
        if (damage)
            body->SetHealth(std::max<uint32>(1, body->GetHealth() - std::min(damage, body->GetHealth() - 1)));
        return true;
    }

    // `.dbtest zg thekal tiger`: all three lie dead now.
    bool TestTiger()
    {
        if (!InPhaseOne())
            return false;
        for (uint8 i = 0; i < MEMBER_COUNT; ++i)
            if (!_f.oath.IsDown(Member(i)))
                TestFall(Member(i));
        return _f.phase != 1;
    }

private:
    DungeonKit::ArenaGuard _arena;
    Fight _f;
    mutable std::unique_ptr<ThekalHardMode> _hm;
    ObjectGuid _lorkhan;
    ObjectGuid _zath;
};

namespace
{
    boss_thekal_rework* ThekalAI(Creature* c)
    {
        if (!c || c->GetEntry() != NPC_THEKAL || !c->IsAIEnabled)
            return nullptr;
        return dynamic_cast<boss_thekal_rework*>(c->AI());
    }

    boss_thekal_rework* ControllerOf(WorldObject const* obj)
    {
        InstanceScript* instance = obj ? ZulGurubKit::ZgInstance(obj) : nullptr;
        return instance ? ThekalAI(instance->GetCreature(DATA_THEKAL)) : nullptr;
    }
}

// -------------------------------------------------------------------------------------------------------------------
// The zealots
// -------------------------------------------------------------------------------------------------------------------

struct npc_zealot_rework_base : public ScriptedAI
{
    npc_zealot_rework_base(Creature* creature, Member member) : ScriptedAI(creature), _member(member) { }

    void Reset() override
    {
        _ms = 0;
        me->SetControlled(false, UNIT_STATE_ROOT);
        me->RemoveUnitFlag(UNIT_FLAG_NOT_SELECTABLE);
        me->SetStandState(UNIT_STAND_STATE_STAND);
        me->SetReactState(REACT_AGGRESSIVE);
        // Thekal is done: a zealot that respawns later stays out of the way (the stock fight left none behind).
        if (InstanceScript* instance = ZulGurubKit::ZgInstance(me))
            if (instance->GetBossState(DATA_THEKAL) == DONE)
                me->DespawnOrUnsummon();
    }

    void JustEngagedWith(Unit* who) override
    {
        _ms = 0;
        OnEngage();
        if (boss_thekal_rework* c = ControllerOf(me))
            c->ZealotEngaged(who);
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        // The controller ends the fight for all three (its OnFightEnd evades the zealots after the fight closed).
        if (boss_thekal_rework* c = ControllerOf(me))
            if (c->InFight())
                return;
        ScriptedAI::EnterEvadeMode(why);
    }

    void DamageTaken(Unit* /*attacker*/, uint32& damage, DamageEffectType /*type*/, SpellSchoolMask /*mask*/) override
    {
        boss_thekal_rework* c = ControllerOf(me);
        if (!c || !c->InFight())
            return;
        if (c->MemberDown(_member))
        {
            damage = 0;
            return;
        }
        if (damage >= me->GetHealth())
            c->MemberLethal(_member, me, damage);
    }

    void OnSpellCast(SpellInfo const* spell) override
    {
        if (boss_thekal_rework* c = ControllerOf(me))
            c->CasterSpellEnded(me, spell, true);
    }

    void OnSpellFailed(SpellInfo const* spell) override
    {
        if (boss_thekal_rework* c = ControllerOf(me))
            c->CasterSpellEnded(me, spell, false);
    }

    void UpdateAI(uint32 diff) override
    {
        if (!UpdateVictim())
            return;
        boss_thekal_rework* c = ControllerOf(me);
        if (!c || !c->InFight() || c->HardModePhaseTwo())
        {
            // No controller fight (a GM pull of a lone zealot) or the hard mode's tigers (D4H drives their kits):
            // plain melee.
            DoMeleeAttackIfReady();
            return;
        }
        if (c->MemberDown(_member) || c->Phase() != 1)
            return;
        _ms += diff;
        FightUpdate(*c, diff);
    }

protected:
    virtual void OnEngage() { }
    virtual void FightUpdate(boss_thekal_rework& c, uint32 diff) = 0;

    Member _member;
    uint32 _ms = 0;     // since the engage, on this AI's clock
};

// Zealot Lor'Khan (ruling 82): no tank, no threat list; he stands and casts Smite at random players without a pause,
// Great Heal every 20 s on the lowest of the three; the Prayer is the controller's (his blessed move).
struct npc_zealot_lorkhan_rework : public npc_zealot_rework_base
{
    explicit npc_zealot_lorkhan_rework(Creature* creature) : npc_zealot_rework_base(creature, MEMBER_LORKHAN) { }

    void OnEngage() override
    {
        _nextCastMs = 1000;
    }

    void FightUpdate(boss_thekal_rework& c, uint32 /*diff*/) override
    {
        if (me->HasUnitState(UNIT_STATE_CASTING) || c.MoveRunning(MEMBER_LORKHAN) || _ms < _nextCastMs)
            return;
        if (me->HasUnitState(UNIT_STATE_STUNNED) || me->HasUnitFlag(UNIT_FLAG_SILENCED))
            return;
        uint32 const now = c.FightMs();
        if (c.GreatHealDue(now))
        {
            c.GreatHealCast(now);
            _nextCastMs = _ms + 4000 + Tune::kSmiteGapMs;
            return;
        }
        if (Player* target = c.RandomFightPlayer())
            me->CastSpell(target, SPELL_SMITE, false);
        _nextCastMs = _ms + 2000 + Tune::kSmiteGapMs;
    }

private:
    uint32 _nextCastMs = 0;
};

// Zealot Zath: tanked; Sinister Strike, Gouge (2 s, no threat drop, ruling 16), Blind (2 s, ruling 15), Kick on his
// tank while it casts, Sweeping Strikes. Shadowstrike is the controller's (his blessed move).
struct npc_zealot_zath_rework : public npc_zealot_rework_base
{
    explicit npc_zealot_zath_rework(Creature* creature) : npc_zealot_rework_base(creature, MEMBER_ZATH) { }

    void OnEngage() override
    {
        _nextSinister = Tune::kSinisterFirstMs;
        _nextGouge = Tune::kGougeFirstMs;
        _nextBlind = Tune::kBlindFirstMs;
        _nextKick = Tune::kKickCheckMs;
        _nextSweeping = Tune::kSweepingFirstMs;
    }

    void FightUpdate(boss_thekal_rework& c, uint32 /*diff*/) override
    {
        if (c.MoveRunning(MEMBER_ZATH))
            return;
        Unit* victim = me->GetVictim();
        if (!victim || me->HasUnitState(UNIT_STATE_CASTING))
            return;
        if (_ms >= _nextKick)
        {
            _nextKick = _ms + Tune::kKickCheckMs;
            if (victim->IsNonMeleeSpellCast(false) && me->IsWithinMeleeRange(victim) && _ms >= _kickReadyMs)
            {
                me->CastSpell(victim, SPELL_KICK, false);
                _kickReadyMs = _ms + Tune::kKickEveryMs;
            }
        }
        if (_ms >= _nextSinister)
        {
            _nextSinister = _ms + Tune::kSinisterEveryMs;
            me->CastSpell(victim, SPELL_SINISTER_STRIKE, false);
        }
        if (_ms >= _nextGouge)
        {
            _nextGouge = _ms + Tune::kGougeEveryMs;
            me->CastSpell(victim, SPELL_GOUGE, false);
        }
        if (_ms >= _nextBlind)
        {
            _nextBlind = _ms + Tune::kBlindEveryMs;
            std::vector<Player*> melee;
            for (Player* p : c.FightPlayers())
                if (p != victim && me->GetExactDist2d(p) <= Tune::kBlindMeleeYd)
                    melee.push_back(p);
            if (!melee.empty())
                me->CastSpell(melee[urand(0, uint32(melee.size() - 1))], SPELL_BLIND, false);
        }
        if (_ms >= _nextSweeping)
        {
            _nextSweeping = _ms + Tune::kSweepingEveryMs;
            me->CastSpell(me, SPELL_SWEEPING_STRIKES, true);
        }
        DoMeleeAttackIfReady();
    }

private:
    uint32 _nextSinister = 0;
    uint32 _nextGouge = 0;
    uint32 _nextBlind = 0;
    uint32 _nextKick = 0;
    uint32 _kickReadyMs = 0;
    uint32 _nextSweeping = 0;
};

// TK17: the zealots' spirits (heroic tiger phase; Thekal's for D4H). They take no damage, never swing, and cast their
// blessed move for the controller; kicks reach them.
struct npc_thekal_spirit_rework : public ScriptedAI
{
    explicit npc_thekal_spirit_rework(Creature* creature) : ScriptedAI(creature) { }

    void Reset() override
    {
        me->SetReactState(REACT_PASSIVE);
    }

    void DamageTaken(Unit* /*attacker*/, uint32& damage, DamageEffectType /*type*/, SpellSchoolMask /*mask*/) override
    {
        damage = 0;
    }

    void OnSpellCast(SpellInfo const* spell) override
    {
        if (boss_thekal_rework* c = ControllerOf(me))
            c->CasterSpellEnded(me, spell, true);
    }

    void OnSpellFailed(SpellInfo const* spell) override
    {
        if (boss_thekal_rework* c = ControllerOf(me))
            c->CasterSpellEnded(me, spell, false);
    }

    void UpdateAI(uint32 /*diff*/) override { }
};

// The helpers (Zath's shadows, the Blessing's tiger spirit): looks only.
struct npc_thekal_helper_rework : public ScriptedAI
{
    explicit npc_thekal_helper_rework(Creature* creature) : ScriptedAI(creature) { }

    void Reset() override
    {
        me->SetReactState(REACT_PASSIVE);
    }

    void UpdateAI(uint32 /*diff*/) override { }
};

// -------------------------------------------------------------------------------------------------------------------
// `.dbtest zg thekal ...`
// -------------------------------------------------------------------------------------------------------------------

namespace
{
    boss_thekal_rework* FindThekalAI(ChatHandler* handler)
    {
        Creature* boss = ZgTest::FindBoss(handler, kEntry);
        if (!boss)
            return nullptr;
        boss_thekal_rework* ai = ThekalAI(boss);
        if (!ai)
            handler->SendErrorMessage("{}", "Thekal is not running boss_thekal_rework (check the ScriptName).");
        return ai;
    }

    std::optional<Member> MemberByName(std::string const& name)
    {
        for (uint8 i = 0; i < MEMBER_COUNT; ++i)
            if (name == kMemberKeys[i])
                return Member(i);
        return std::nullopt;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return ZgTest::ShowBossInfo(handler, kEntry, kSlot);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_thekal_rework* ai = FindThekalAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("Thekal: {}", ai->TestState());
        return true;
    }

    // `fire <kit>`: one of the kit now, on the selected player when it takes one.
    bool HandleFire(ChatHandler* handler, std::string kit)
    {
        boss_thekal_rework* ai = FindThekalAI(handler);
        if (!ai)
            return false;
        for (uint8 i = 0; i < uint8(Kit::Count); ++i)
        {
            if (kit != kKitNames[i])
                continue;
            Player* who = handler->GetSession() ? handler->getSelectedPlayer() : nullptr;
            if (!ai->FireNow(Kit(i), who))
            {
                handler->SendErrorMessage("Thekal: {} refused (out of the fight, the wrong phase or nobody to "
                    "target).", kit);
                return false;
            }
            handler->PSendSysMessage("Thekal: {} fired ({} numbers).", kit, ai->Heroic() ? "heroic" : "normal");
            return true;
        }
        std::string names;
        for (char const* n : kKitNames)
            names += std::string(names.empty() ? "" : ", ") + n;
        handler->SendErrorMessage("Thekal: unknown kit '{}' ({}).", kit, names);
        return false;
    }

    // `fall <thekal|lorkhan|zath>`: that member falls now (TK1).
    bool HandleFall(ChatHandler* handler, std::string member)
    {
        boss_thekal_rework* ai = FindThekalAI(handler);
        if (!ai)
            return false;
        std::optional<Member> const m = MemberByName(member);
        if (!m || !ai->TestFall(*m))
        {
            handler->SendErrorMessage("Thekal: fall {} refused (thekal, lorkhan or zath; phase 1, alive, standing).",
                member);
            return false;
        }
        handler->PSendSysMessage("Thekal: {} falls.", member);
        return true;
    }

    // `tiger`: all three fall now (the rise to the tiger, or the hard mode's phase 2).
    bool HandleTiger(ChatHandler* handler)
    {
        boss_thekal_rework* ai = FindThekalAI(handler);
        if (!ai)
            return false;
        if (!ai->TestTiger())
        {
            handler->SendErrorMessage("{}", "Thekal: tiger refused (phase 1 only).");
            return false;
        }
        handler->PSendSysMessage("{}", "Thekal: all three fall.");
        return true;
    }

    ChatCommandTable const& ThekalTestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",  HandleInfo,  SEC_GAMEMASTER, Console::No },
            { "state", HandleState, SEC_GAMEMASTER, Console::No },
            { "fire",  HandleFire,  SEC_GAMEMASTER, Console::No },
            { "fall",  HandleFall,  SEC_GAMEMASTER, Console::No },
            { "tiger", HandleTiger, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_thekal_rework()
{
    RegisterDungeonReworkCreatureAI(boss_thekal_rework, ZulGurubRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_zealot_lorkhan_rework, ZulGurubRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_zealot_zath_rework, ZulGurubRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_thekal_spirit_rework, ZulGurubRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_thekal_helper_rework, ZulGurubRework::kInstanceScriptName);
    ZgTest::RegisterBoss(kKey, ThekalTestCommands());
}
