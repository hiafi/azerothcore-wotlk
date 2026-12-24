/*
 * mod-dungeon-bosses, Molten Core D1: Lucifron and the bound party (docs/dungeons/molten-core-lucifron-rework.md;
 * HANDOFF 3.2, 3.6, 3.7). McRaidBossAI (MoltenCoreKit.h) does the health per player, the pull, evade and kill lines,
 * the reset, the carried brands and the embers; the numbers and pure rules are LucifronLogic.h.
 *
 * Lucifron's AI runs the whole fight on one clock (FightMs): the curses, the Shadow Shock, the waves and the captives'
 * abilities. The captives' own AI (npc_mcore_lucifron_captive) only swings, and hands lethal hits and the priest's cast
 * to him. They stand in the room before the pull, kneeling, and are his summons: every end of a fight but the kill
 * takes them away and the idle update puts them back; at the kill they are free and leave.
 *
 *   N1  curse round   every 20 s, 1 per 4 players (heroic 1 per 3), each one random curse they do not carry
 *   N2  the party     sent at 0:30 and every 60 s; at 1 health they kneel until the next wave; one still standing then
 *                     is full again and hits 25% harder
 *   N3  Shadow Shock  every 5 s, 8% to the whole raid
 *   N4  Elements on a tank: the bots swap (the descriptor's taunt swap)
 *   H3 to H7          the captives look for their curse's bearer first
 *
 * Elements counts hits through a UnitScript damage hook that only queues; the stacks are added in the next update.
 * Every percent is RefFlat with Lucifron as the owner, whoever deals it. Mirrored stock code: none.
 */

#include "Chat.h"
#include "ChatCommand.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitRaid.h"
#include "DungeonKitRaidCount.h"
#include "LucifronLogic.h"
#include "Map.h"
#include "MechanicDescriptor.h"
#include "MoltenCoreKit.h"
#include "MoltenCoreRework.h"
#include "MoltenCoreTestCommand.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Random.h"
#include "ScriptedCreature.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "UnitScript.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <mutex>
#include <string>
#include <vector>

using namespace Acore::ChatCommands;

struct boss_lucifron_rework;

namespace
{
    using namespace McLucifron;
    using BossMechanics::MechanicHandle;

    constexpr uint8 kSchoolFire = 2;
    constexpr uint32 kIdlePollMs = 1000;
    constexpr uint32 kHealSlackMs = 1500;       // a Heal with no answer this long past its cast is lost
    constexpr uint32 kFreedMs = 8000;           // the freed captives stand this long, then leave
    constexpr float kPickupThreat = 1000.f;
    constexpr float kPlayerRadiusYd = 100.f;

    // Stock weapons, for the look only.
    constexpr uint32 kWeapons[KIND_COUNT][2] = { { 2520, 2446 }, { 1933, 0 }, { 2524, 0 }, { 2207, 2207 } };

    Milliseconds Ms(uint32 ms)
    {
        return Milliseconds(ms);
    }

    uint32 Rand(uint32 n)
    {
        return n ? urand(0, n - 1) : 0;
    }

    boss_lucifron_rework* LucifronAI(Creature* c);
    boss_lucifron_rework* MasterOf(Creature* captive);

    bool BearsElements(Unit const* u)
    {
        return u->HasAura(SPELL_CURSE_OF_ELEMENTS) || u->HasAura(SPELL_CURSE_OF_ELEMENTS_TANK);
    }

    // The hits taken by the bearers of Elements, by instance: map threads write it, his update empties it.
    struct HitBook
    {
        std::mutex lock;
        std::map<uint64, HitQueue> byMap;
    };

    HitBook& Hits()
    {
        static HitBook book;
        return book;
    }

    std::map<uint64, uint32> TakeHits(Map const* map)
    {
        HitBook& book = Hits();
        std::lock_guard<std::mutex> guard(book.lock);
        auto const it = book.byMap.find(DungeonKit::RaidTest::KeyOf(map));
        if (it == book.byMap.end())
            return {};

        std::map<uint64, uint32> out = it->second.Take();
        book.byMap.erase(it);
        return out;
    }

    // Every damaging hit on a bearer (melee, spells and ticks): a queue entry and nothing else (rule 11).
    class mcore_lucifron_elements_hook : public UnitScript
    {
    public:
        mcore_lucifron_elements_hook() : UnitScript("mcore_lucifron_elements_hook", true, { UNITHOOK_ON_DAMAGE }) { }

        void OnDamage(Unit* attacker, Unit* victim, uint32& damage) override
        {
            if (!damage || !victim || !victim->IsPlayer() || attacker == victim
                || victim->GetMapId() != kMapMoltenCore || !BearsElements(victim))
                return;

            HitBook& book = Hits();
            std::lock_guard<std::mutex> guard(book.lock);
            book.byMap[DungeonKit::RaidTest::KeyOf(victim->GetMap())].Note(victim->GetGUID().GetRawValue());
        }
    };
}

// ---------------------------------------------------------------------------------------------------------------------
// Lucifron
// ---------------------------------------------------------------------------------------------------------------------

struct boss_lucifron_rework : public MoltenCoreKit::McRaidBossAI
{
    explicit boss_lucifron_rework(Creature* creature) : McRaidBossAI(creature, kSlot)
    {
        _arena.Configure(LucifronArena(), LeashOptions(kBossKeys[kSlot]));
    }

    // ---- the captives' AI ----

    bool IsOut(Kind k) const
    {
        return InFight() && k < KIND_COUNT && _f.party[k].out;
    }

    // Only an open hunt lets the rogue swing.
    bool RogueSwings() const { return _f.hunt.step == HuntStep::Chasing; }

    void CaptiveDamaged(Kind k, Creature* body, Unit* attacker, uint32& damage)
    {
        if (!IsOut(k) || _f.party[k].guid != body->GetGUID())
        {
            damage = 0;
            return;
        }
        _hold[k].Intercept(body, attacker, damage, [this, k] { _f.party[k].fallen = true; });
    }

    // The priest's Heal ended: applied in the next update, never inside the spell's own call.
    void HealEnded(bool success)
    {
        if (InFight() && _f.heal.casting)
            _f.heal.end = success ? HealEnd::Cast : HealEnd::Kicked;
    }

protected:
    // ================================================================================================================
    // The frame's hooks
    // ================================================================================================================

    std::vector<uint32> MarkAuras() const override
    {
        return { SPELL_CURSE_OF_DOOM, SPELL_CURSE_OF_EXHAUSTION, SPELL_HUNTED };
    }

    void FightAuras(std::vector<uint32>& spells) const override
    {
        spells.insert(spells.end(), { SPELL_CURSE_OF_DOOM, SPELL_CURSE_OF_ELEMENTS, SPELL_CURSE_OF_ELEMENTS_TANK,
            SPELL_WEAKNESS, SPELL_CURSE_OF_EXHAUSTION, SPELL_CURSE_OF_RECKLESSNESS, SPELL_KNOCKDOWN,
            SPELL_THUNDER_CLAP_HIT, SPELL_HUNTED });
    }

    // The captives join when they are sent; the stalkers never do.
    bool ZoneSummon(Creature* /*summon*/) const override { return false; }

    void OnReset() override
    {
        _f = Fight();
        _arena.Reset();
        _idleMs = kIdlePollMs;      // the party is back at the next idle update
    }

    void UpdateIdle(uint32 diff) override
    {
        _idleMs += diff;
        if (_idleMs < kIdlePollMs || !me->IsAlive() || me->IsInEvadeMode() || InFight() || Won())
            return;

        _idleMs = 0;
        BindParty();
    }

    void OnSummonDespawned(Creature* summon) override
    {
        for (ObjectGuid& guid : _bodies)
            if (guid == summon->GetGUID())
                guid.Clear();
    }

    void OnPull(Unit* /*who*/) override
    {
        _f = Fight();
        TakeHits(me->GetMap());

        BossMechanics::EncounterOptions options;
        options.bossStateId = kSlot;
        Mechanic::BeginEncounter(me, options);
        BindParty();
        for (uint8 k = 0; k < KIND_COUNT; ++k)
        {
            _f.party[k].guid = _bodies[k];
            _hold[k].Reset();
            if (Creature* body = Body(Kind(k)))
                Mechanic::TrackUnit(me, body);
        }
        _arena.Engage(me);
        _f.ranks = RanksFor(Heroic(), {});
        Describe();
        Fired("party", Acore::StringFormat("n={} per_player={} curses={} per={}", CaptiveCount(Heroic()),
            PartyHealthPerPlayer(Heroic()), CurseKinds(Heroic()), Targets(CursePer(Heroic()))));
    }

    void OnFightEnd(DungeonKit::Raid::FightEnd why) override
    {
        _runner.Stop(me);
        for (MechanicHandle const& h : { _f.leap.mark, _f.strike.mark, _f.burn[0], _f.burn[1], _f.burn[2],
            _f.burn[3], _f.apart, _f.park })
            if (h)
                Mechanic::Cancel(me, h);
        if (why == DungeonKit::Raid::FightEnd::Kill)
            FreeParty();
        TakeHits(me->GetMap());
        _arena.Reset();
        LogSummary(me, kBossKeys[kSlot], Counters());
        _f = Fight();
    }

    void OnKill(Unit* /*killer*/) override
    {
        AddLoot(BossListRef(kSlot, Heroic()));
    }

    std::string KillDetail() const override
    {
        return Acore::StringFormat("waves={} rebound={} dooms={}", _f.n.waves, _f.n.rebound, _f.n.doomHits);
    }

    void UpdateFight(uint32 diff) override
    {
        if (!_arena.Update(me, diff))
            return;     // he left his room: evading

        uint32 const now = FightMs();
        UpdateWeakness();
        UpdateDooms(now);
        UpdateFallen();
        if (now >= _f.nextShockMs)
        {
            _f.nextShockMs = NextDue(_f.nextShockMs, Tune::kShockEveryMs, now);
            ShadowShock();
        }
        if (now >= _f.nextCurseMs)
        {
            _f.nextCurseMs = NextDue(_f.nextCurseMs, Tune::kCurseEveryMs, now);
            CurseRound(now);
        }
        if (now >= _f.nextWaveMs)
        {
            _f.nextWaveMs = NextDue(_f.nextWaveMs, Tune::kWaveEveryMs, now);
            SendWave(now);
        }
        UpdateWarrior(now);
        UpdateMage(now);
        UpdatePriest(now);
        UpdateRogue(now);
        _runner.Update(me, diff);
        if (InFight() && me->IsAlive())
            RaidBossAI::UpdateFight(diff);
    }

    void OnBeat() override
    {
        uint32 const now = FightMs();
        KeepApart(now);
        KeepWarriorApart(now);
        DispelRanks const ranks = RanksFor(Heroic(), Clocks(now));
        if (ranks != _f.ranks)
        {
            _f.ranks = ranks;
            Describe();
        }
    }

private:
    // ================================================================================================================
    // State
    // ================================================================================================================

    struct CaptiveRun
    {
        ObjectGuid guid;
        bool out = false;           // sent and standing
        bool fallen = false;        // at 1 health: he kneels at the next update
        bool empowered = false;     // stood when the next wave was sent
        uint32 nextAMs = 0;         // warrior: Leap; mage: Flamestrike; priest: Heal
        uint32 nextBMs = 0;         // warrior: Thunder Clap; priest: Renew
    };

    struct DoomRun
    {
        ObjectGuid player;
        uint32 dueMs = 0;
    };

    struct LeapRun
    {
        MechanicHandle mark;
        Position spot;
        uint32 jumpAtMs = 0;        // 0: none under way
    };

    struct StrikeRun
    {
        MechanicHandle mark;
        Position spot;
        uint32 landAtMs = 0;        // 0: none under way
        bool empowered = false;
        bool inspired = false;      // of the mage, as he began
    };

    enum class HealEnd : uint8
    {
        None,
        Cast,
        Kicked
    };

    struct HealRun
    {
        bool casting = false;
        HealEnd end = HealEnd::None;
        ObjectGuid target;
        uint32 startMs = 0;
    };

    enum class HuntStep : uint8
    {
        None,
        Tell,
        Chasing
    };

    struct HuntRun
    {
        HuntStep step = HuntStep::None;
        ObjectGuid prey;
        bool cursed = false;        // picked for his Recklessness: the hunt ends with the curse
        uint32 atMs = 0;            // Tell: the opener
        uint32 nextOpenerMs = 0;
    };

    struct Counts
    {
        uint32 rounds = 0;
        std::array<uint32, CURSE_COUNT> curses{};
        uint32 doomHits = 0;
        uint32 doomsLifted = 0;
        uint32 shocks = 0;
        uint32 waves = 0;
        uint32 kneeled = 0;
        uint32 rebound = 0;
        uint32 leaps = 0;
        uint32 claps = 0;
        uint32 strikes = 0;
        uint32 heals = 0;
        uint32 healsKicked = 0;
        uint32 ambushes = 0;
    };

    struct Fight
    {
        uint32 nextShockMs = Tune::kShockFirstMs;
        uint32 nextCurseMs = Tune::kCurseFirstMs;
        uint32 nextWaveMs = Tune::kWaveFirstMs;
        std::array<CaptiveRun, KIND_COUNT> party;
        std::vector<DoomRun> dooms;
        GuidSet weak;               // players with Weakness stacks
        LeapRun leap;
        StrikeRun strike;
        HealRun heal;
        HuntRun hunt;
        std::array<MechanicHandle, 4> burn;     // the burning grounds: bit 0 a mage bound again, bit 1 Inspired
        MechanicHandle apart;       // bots: off a slowed player
        MechanicHandle park;        // bots: the warrior's place
        uint32 parkUntilMs = 0;
        DispelRanks ranks{};
        Counts n;
    };

    // ================================================================================================================
    // Helpers
    // ================================================================================================================

    Creature* Body(Kind k) const
    {
        return _bodies[k] ? ObjectAccessor::GetCreature(*me, _bodies[k]) : nullptr;
    }

    // The captive when he is sent and standing.
    Creature* Standing(Kind k) const
    {
        Creature* body = IsOut(k) ? Body(k) : nullptr;
        return body && body->IsAlive() && !_f.party[k].fallen ? body : nullptr;
    }

    void Fired(char const* mechanic, std::string const& detail = {}) const
    {
        LogFiring(me, kBossKeys[kSlot], mechanic, FightMs(), detail);
    }

    // The brand of Koro Inspires whoever stands near a standard, and no percent hit reads the aura (rule 3).
    static bool Inspired(Unit const* dealer)
    {
        return dealer->HasAura(MoltenCoreKit::SPELL_BRAND_INSPIRE);
    }

    // A percent of the reference row on one player (the tank row on a tank), whoever deals it.
    void Hit(Unit* dealer, Player* target, uint32 spell, float pct)
    {
        int32 const amount = int32(DungeonKit::RefFlatOn(me, target, pct));
        dealer->CastCustomSpell(target, spell, &amount, nullptr, nullptr, true);
    }

    // The players a pick may take: living, no game master, in the room.
    std::vector<Player*> InRoom() const
    {
        std::vector<Player*> out = MoltenCoreKit::LivingPlayers(me, kPlayerRadiusYd);
        std::erase_if(out, [this](Player const* p) { return OutOfPlay(p); });
        return out;
    }

    static Player* AnyOf(std::vector<Player*> const& from)
    {
        return from.empty() ? nullptr : from[Rand(uint32(from.size()))];
    }

    static bool FightsAtRange(Player* p)
    {
        return p->HasCasterSpec() || p->HasHealSpec();
    }

    Player* BearerOf(std::vector<Player*> const& from, uint32 spell) const
    {
        std::vector<Player*> bearers;
        for (Player* p : from)
            if (p->HasAura(spell))
                bearers.push_back(p);
        return AnyOf(bearers);
    }

    uint32 DoomsTicking() const { return uint32(_f.dooms.size()); }

    std::string Counters() const
    {
        Counts const& n = _f.n;
        return Acore::StringFormat("rounds={} doom={} elements={} exhaustion={} recklessness={} doom_hits={} "
            "doom_lifted={} shocks={} waves={} kneeled={} rebound={} leaps={} claps={} strikes={} heals={} kicked={} "
            "ambushes={}", n.rounds, n.curses[CURSE_DOOM], n.curses[CURSE_ELEMENTS], n.curses[CURSE_EXHAUSTION],
            n.curses[CURSE_RECKLESSNESS], n.doomHits, n.doomsLifted, n.shocks, n.waves, n.kneeled, n.rebound, n.leaps,
            n.claps, n.strikes, n.heals, n.healsKicked, n.ambushes);
    }

    // ================================================================================================================
    // The party: bound, sent, kneeling, free
    // ================================================================================================================

    void BindParty()
    {
        bool const heroic = DungeonKit::IsHeroicMap(me);
        for (uint8 k = 0; k < KIND_COUNT; ++k)
            if (Joins(Kind(k), heroic))
                EnsureBody(Kind(k));
    }

    // The captive's body, kneeling on his spot when there was none.
    Creature* EnsureBody(Kind k)
    {
        if (Creature* body = Body(k); body && body->IsAlive())
            return body;

        CaptiveRow const& row = kCaptives[k];
        float z = me->GetMapHeight(row.x, row.y, kFloorZ + 4.f);
        if (z <= INVALID_HEIGHT)
            z = kFloorZ;
        Position const at(row.x, row.y, z, Position::NormalizeOrientation(std::atan2(me->GetPositionY() - row.y,
            me->GetPositionX() - row.x)));
        Creature* body = me->SummonCreature(row.entry, at, TEMPSUMMON_MANUAL_DESPAWN);
        if (!body)
            return nullptr;

        _bodies[k] = body->GetGUID();
        for (uint8 slot = 0; slot < 2; ++slot)
            body->SetVirtualItem(slot, kWeapons[k][slot]);
        Kneel(body);
        return body;
    }

    static void Kneel(Creature* body)
    {
        body->InterruptNonMeleeSpells(true);
        body->SetReactState(REACT_PASSIVE);
        body->AttackStop();
        body->SetUnitFlag(UnitFlags(UNIT_FLAG_NOT_SELECTABLE | UNIT_FLAG_NON_ATTACKABLE));
        body->RemoveAllAttackers();
        body->GetThreatMgr().ClearAllThreat();
        body->GetMotionMaster()->Clear();
        body->GetMotionMaster()->MoveIdle();
        body->StopMoving();
        body->RemoveAurasDueToSpell(SPELL_RENEW);
        body->SetStandState(UNIT_STAND_STATE_KNEEL);
        body->CastSpell(body, SPELL_BOUND, true);
    }

    static void Rise(Creature* body)
    {
        body->RemoveAurasDueToSpell(SPELL_BOUND);
        body->SetStandState(UNIT_STAND_STATE_STAND);
        body->RemoveUnitFlag(UnitFlags(UNIT_FLAG_NOT_SELECTABLE | UNIT_FLAG_NON_ATTACKABLE));
    }

    void SendWave(uint32 now)
    {
        ++_f.n.waves;
        std::string sent;
        std::string again;
        for (uint8 i = 0; i < KIND_COUNT; ++i)
        {
            Kind const k = Kind(i);
            if (!Joins(k, Heroic()))
                continue;

            Creature* const stood = Standing(k);
            Creature* body = stood ? stood : EnsureBody(k);
            if (!body)
                continue;

            CaptiveRun& run = _f.party[k];
            run.guid = body->GetGUID();
            run.fallen = false;
            uint32 const perPlayer = DungeonKit::RaidCount::HealthFor(Held(), kCaptives[k].healthPerPlayer);
            ApplyAddHealth(body, perPlayer);
            body->SetFullHealth();
            _hold[k].Reset();
            if (stood)
            {
                run.empowered = true;
                body->CastSpell(body, SPELL_EMPOWERED, true);
                ++_f.n.rebound;
                again += std::string(again.empty() ? "" : ",") + kCaptives[k].key;
                continue;
            }
            run.empowered = false;
            run.out = true;
            body->RemoveAurasDueToSpell(SPELL_EMPOWERED);
            Rise(body);
            body->CastSpell(body, SPELL_SENT, true);
            Mechanic::TrackUnit(me, body);
            DoZoneInCombat(body);
            StartKit(k, body, now);
            sent += std::string(sent.empty() ? "" : ",") + kCaptives[k].key;
        }
        Talk(EMOTE_SENT);
        if (!again.empty())
            Talk(EMOTE_BOUND_ANEW);
        if (Heroic())
            Talk(EMOTE_HUNTER);
        Fired("wave", Acore::StringFormat("n={} sent={} again={}", _f.n.waves, sent.empty() ? "-" : sent,
            again.empty() ? "-" : again));
    }

    void StartKit(Kind k, Creature* body, uint32 now)
    {
        CaptiveRun& run = _f.party[k];
        switch (k)
        {
            case KIND_WARRIOR:
                run.nextAMs = now + Tune::kLeapFirstMs;
                run.nextBMs = now + Tune::kClapFirstMs;
                body->SetReactState(REACT_AGGRESSIVE);
                HandToTank(body);
                break;
            case KIND_MAGE:
                run.nextAMs = now + Tune::kStrikeFirstMs;
                break;
            case KIND_PRIEST:
                run.nextAMs = now + Tune::kHealFirstMs;
                run.nextBMs = now;
                Mechanic::NoteNextCastIn(body, SPELL_HEAL, Ms(Tune::kHealFirstMs));
                break;
            default:
                _f.hunt = HuntRun();
                break;
        }
    }

    // At 1 health: he kneels, and what he had under way goes with him (ground already burning burns out).
    void UpdateFallen()
    {
        for (uint8 i = 0; i < KIND_COUNT; ++i)
        {
            CaptiveRun& run = _f.party[i];
            if (!run.out || !run.fallen)
                continue;

            Kind const k = Kind(i);
            run.out = false;
            run.fallen = false;
            run.empowered = false;
            ++_f.n.kneeled;
            StopKit(k);
            if (Creature* body = Body(k))
            {
                body->RemoveAurasDueToSpell(SPELL_EMPOWERED);
                Kneel(body);
            }
            Fired("kneels", Acore::StringFormat("who={}", kCaptives[k].key));
        }
    }

    void StopKit(Kind k)
    {
        switch (k)
        {
            case KIND_WARRIOR:
                Drop(_f.leap.mark);
                _f.leap = LeapRun();
                Drop(_f.park);
                _f.parkUntilMs = 0;
                break;
            case KIND_MAGE:
                Drop(_f.strike.mark);
                _f.strike = StrikeRun();
                break;
            case KIND_PRIEST:
                _f.heal = HealRun();
                break;
            default:
                EndHunt();
                break;
        }
    }

    void Drop(MechanicHandle& handle)
    {
        if (handle)
            Mechanic::Cancel(me, handle);
        handle = {};
    }

    // He is dead: they are captives, not his kin.
    void FreeParty()
    {
        for (uint8 k = 0; k < KIND_COUNT; ++k)
        {
            Creature* body = Body(Kind(k));
            _bodies[k].Clear();
            if (!body || !body->IsAlive())
                continue;

            summons.Despawn(body);      // off the list only: the frame would take them away now
            body->InterruptNonMeleeSpells(true);
            body->SetReactState(REACT_PASSIVE);
            body->SetFaction(FACTION_FRIENDLY);
            body->CombatStop(true);
            body->GetMotionMaster()->Clear();
            body->RemoveAurasDueToSpell(SPELL_EMPOWERED);
            body->RemoveAurasDueToSpell(SPELL_RENEW);
            Rise(body);
            body->SetFullHealth();
            body->HandleEmoteCommand(EMOTE_ONESHOT_BOW);
            body->DespawnOrUnsummon(Ms(kFreedMs));
        }
    }

    // ================================================================================================================
    // N3 Shadow Shock; N1 the curses
    // ================================================================================================================

    void ShadowShock()
    {
        ++_f.n.shocks;
        std::vector<Player*> const raid = MoltenCoreKit::LivingPlayers(me, Tune::kRaidYd);
        for (Player* p : raid)
            Hit(me, p, SPELL_SHADOW_SHOCK, HitPct(Tune::kShockPct, false, Inspired(me)));
        Fired("shock", Acore::StringFormat("hit={}", raid.size()));
    }

    uint32 Carried(Player const* p) const
    {
        uint32 mask = 0;
        if (p->HasAura(SPELL_CURSE_OF_DOOM))
            mask |= 1u << CURSE_DOOM;
        if (BearsElements(p))
            mask |= 1u << CURSE_ELEMENTS;
        if (p->HasAura(SPELL_CURSE_OF_EXHAUSTION))
            mask |= 1u << CURSE_EXHAUSTION;
        if (p->HasAura(SPELL_CURSE_OF_RECKLESSNESS))
            mask |= 1u << CURSE_RECKLESSNESS;
        return mask;
    }

    void CurseRound(uint32 now)
    {
        ++_f.n.rounds;
        Talk(EMOTE_CURSES);
        me->CastSpell(me, SPELL_CURSE_ROUND, true);
        std::string who;
        for (Player* p : RandomPlayers(me, kSlot, Targets(CursePer(Heroic()))))
        {
            Curse const c = PickCurse(Carried(p), Heroic(), Rand);
            if (Lay(c, p, now))
                who += Acore::StringFormat("{}{}:{}", who.empty() ? "" : ",", p->GetName(), kCurseKeys[c]);
        }
        Fired("curses", Acore::StringFormat("round={} who={}", _f.n.rounds, who.empty() ? "-" : who));
    }

    // False: an immunity took it.
    bool Lay(Curse c, Player* p, uint32 now)
    {
        uint32 spell = SPELL_CURSE_OF_DOOM;
        switch (c)
        {
            case CURSE_ELEMENTS:
                spell = p->HasTankSpec() || me->GetVictim() == p ? SPELL_CURSE_OF_ELEMENTS_TANK
                    : SPELL_CURSE_OF_ELEMENTS;
                break;
            case CURSE_EXHAUSTION:
                spell = SPELL_CURSE_OF_EXHAUSTION;
                break;
            case CURSE_RECKLESSNESS:
                spell = SPELL_CURSE_OF_RECKLESSNESS;
                break;
            default:
                break;
        }
        me->CastSpell(p, spell, true);
        Aura* aura = p->GetAura(spell, me->GetGUID());
        if (!aura)
            return false;

        ++_f.n.curses[c];
        if (c == CURSE_DOOM)
        {
            // The clock below owns the hit: the aura outlasts it, so a missing one was lifted.
            aura->SetMaxDuration(int32(Tune::kDoomMs + Tune::kDoomSlackMs));
            aura->SetDuration(int32(Tune::kDoomMs + Tune::kDoomSlackMs));
            std::erase_if(_f.dooms, [p](DoomRun const& d) { return d.player == p->GetGUID(); });
            _f.dooms.push_back({ p->GetGUID(), now + Tune::kDoomMs });
        }
        return true;
    }

    void UpdateDooms(uint32 now)
    {
        std::vector<ObjectGuid> landed;
        std::erase_if(_f.dooms, [&](DoomRun const& d)
        {
            Player const* p = ObjectAccessor::GetPlayer(*me, d.player);
            DoomStep const step = p && p->IsAlive() ? StepDoom(p->HasAura(SPELL_CURSE_OF_DOOM), now, d.dueMs)
                : DoomStep::Lifted;
            if (step == DoomStep::Ticking)
                return false;

            if (step == DoomStep::Lands)
                landed.push_back(d.player);
            else
                ++_f.n.doomsLifted;
            return true;
        });
        for (ObjectGuid const& guid : landed)
            if (Player* p = ObjectAccessor::GetPlayer(*me, guid))
            {
                ++_f.n.doomHits;
                p->RemoveAurasDueToSpell(SPELL_CURSE_OF_DOOM);
                Fired("doom", Acore::StringFormat("target={} weakness={} reckless={}", p->GetName(),
                    DungeonKit::Stacks(p, SPELL_WEAKNESS), p->HasAura(SPELL_CURSE_OF_RECKLESSNESS) ? 1 : 0));
                Hit(me, p, SPELL_DOOM_HIT, HitPct(Tune::kDoomPct, false, Inspired(me)));
            }
    }

    // The queued hits become Weakness stacks; the stacks leave with the curse.
    void UpdateWeakness()
    {
        for (auto const& [raw, hits] : TakeHits(me->GetMap()))
        {
            Player* p = ObjectAccessor::GetPlayer(*me, ObjectGuid(raw));
            if (!p || !p->IsAlive() || !BearsElements(p))
                continue;

            uint32 const has = DungeonKit::Stacks(p, SPELL_WEAKNESS);
            uint32 const wants = WeaknessAfter(has, hits);
            DungeonKit::AddStacks(p, SPELL_WEAKNESS, int32(wants - has), me, Tune::kWeaknessMax);
            _f.weak.insert(p->GetGUID());
        }
        std::erase_if(_f.weak, [this](ObjectGuid const& guid)
        {
            Player* p = ObjectAccessor::GetPlayer(*me, guid);
            if (p && BearsElements(p))
                return false;

            if (p)
                p->RemoveAurasDueToSpell(SPELL_WEAKNESS);
            return true;
        });
    }

    // ================================================================================================================
    // N2a, N2b the warrior
    // ================================================================================================================

    // An arriving add goes to the assist tank, else to Lucifron's own tank, else to the nearest player.
    void HandToTank(Creature* warrior)
    {
        Unit const* main = me->GetVictim();
        Player* assist = nullptr;
        Player* nearest = nullptr;
        for (Player* p : InRoom())
        {
            if (!nearest || warrior->GetExactDist2d(p) < warrior->GetExactDist2d(nearest))
                nearest = p;
            if (p != main && p->HasTankSpec()
                && (!assist || warrior->GetExactDist2d(p) < warrior->GetExactDist2d(assist)))
                assist = p;
        }
        Player* const mainTank = main ? ObjectAccessor::GetPlayer(*me, main->GetGUID()) : nullptr;
        Player* const to = assist ? assist : (mainTank ? mainTank : nearest);
        if (!to)
            return;

        warrior->GetThreatMgr().AddThreat(to, kPickupThreat);
        if (warrior->IsAIEnabled)
            warrior->AI()->AttackStart(to);
    }

    void UpdateWarrior(uint32 now)
    {
        Creature* warrior = Standing(KIND_WARRIOR);
        if (!warrior)
            return;

        CaptiveRun& run = _f.party[KIND_WARRIOR];
        if (_f.leap.jumpAtMs && now >= _f.leap.jumpAtMs)
        {
            _f.leap.jumpAtMs = 0;
            float const yd = warrior->GetExactDist2d(_f.leap.spot.GetPositionX(), _f.leap.spot.GetPositionY());
            warrior->GetMotionMaster()->MoveJump(_f.leap.spot, std::max(8.f, yd * 1000.f / float(Tune::kLeapFlightMs)),
                Tune::kLeapSpeedZ);
        }
        if (now >= run.nextAMs)
        {
            run.nextAMs = NextDue(run.nextAMs, Tune::kLeapEveryMs, now);
            Leap(warrior, nullptr, now);
        }
        if (now >= run.nextBMs && !warrior->HasUnitState(UNIT_STATE_JUMPING))
        {
            run.nextBMs = NextDue(run.nextBMs, Tune::kClapEveryMs, now);
            Clap(warrior);
        }
    }

    bool Leap(Creature* warrior, Player* forced, uint32 now)
    {
        std::vector<Player*> const room = InRoom();
        Player* target = forced;
        bool aimed = false;
        if (!target && Heroic())
        {
            target = BearerOf(room, SPELL_CURSE_OF_EXHAUSTION);
            aimed = target != nullptr;
        }
        if (!target)
        {
            std::vector<Player*> ranged;
            for (Player* p : room)
                if (FightsAtRange(p) && p != warrior->GetVictim() && p != me->GetVictim())
                    ranged.push_back(p);
            target = AnyOf(ranged.empty() ? room : ranged);
        }
        if (!target)
            return false;

        ++_f.n.leaps;
        bool const empowered = _f.party[KIND_WARRIOR].empowered;
        float const pct = HitPct(Tune::kLeapPct, empowered, Inspired(warrior));
        Drop(_f.leap.mark);
        _f.leap.spot = target->GetPosition();
        _f.leap.jumpAtMs = now + Tune::kLeapWarnMs - Tune::kLeapFlightMs;
        _f.leap.mark = Mechanic::Circle(me, BossMechanics::Anchor(_f.leap.spot), Tune::kLeapYd, Ms(Tune::kLeapWarnMs))
            .Damage(pct).TankDamage(pct).Spell(SPELL_LEAP_HIT).Rider(SPELL_KNOCKDOWN).Color(BossMechanics::Color::Red)
            .Tag(TAG_LEAP).Handle();
        warrior->CastSpell(warrior, SPELL_LEAP, true);
        Fired("leap", Acore::StringFormat("target={} aimed={} pct={:.0f}", target->GetName(), aimed ? 1 : 0, pct));
        return true;
    }

    void Clap(Creature* warrior)
    {
        ++_f.n.claps;
        warrior->CastSpell(warrior, SPELL_THUNDER_CLAP, true);
        float const pct = HitPct(Tune::kClapPct, _f.party[KIND_WARRIOR].empowered, Inspired(warrior));
        std::vector<Player*> const near = MoltenCoreKit::LivingPlayers(warrior, Tune::kClapYd);
        for (Player* p : near)
            Hit(warrior, p, SPELL_THUNDER_CLAP_HIT, pct);
        Fired("clap", Acore::StringFormat("hit={} pct={:.1f}", near.size(), pct));
    }

    // ================================================================================================================
    // N2c the mage
    // ================================================================================================================

    void UpdateMage(uint32 now)
    {
        if (_f.strike.landAtMs && now >= _f.strike.landAtMs)
        {
            Burn(_f.strike);
            _f.strike = StrikeRun();
        }
        Creature* mage = Standing(KIND_MAGE);
        CaptiveRun& run = _f.party[KIND_MAGE];
        if (!mage || now < run.nextAMs)
            return;

        run.nextAMs = NextDue(run.nextAMs, Tune::kStrikeEveryMs, now);
        Flamestrike(mage, nullptr, now);
    }

    bool Flamestrike(Creature* mage, Player* forced, uint32 now)
    {
        std::vector<Player*> const room = InRoom();
        Player* target = forced;
        bool aimed = false;
        if (!target && Heroic())
        {
            std::vector<Player*> bearers;
            for (Player* p : room)
                if (BearsElements(p))
                    bearers.push_back(p);
            target = AnyOf(bearers);
            aimed = target != nullptr;
        }
        if (!target)
            target = AnyOf(room);
        if (!target)
            return false;

        ++_f.n.strikes;
        Drop(_f.strike.mark);
        _f.strike.empowered = _f.party[KIND_MAGE].empowered;
        _f.strike.inspired = Inspired(mage);
        _f.strike.spot = target->GetPosition();
        _f.strike.landAtMs = now + Tune::kStrikeCastMs;
        float const pct = HitPct(Tune::kStrikePct, _f.strike.empowered, _f.strike.inspired);
        _f.strike.mark = Mechanic::Circle(me, BossMechanics::Anchor(_f.strike.spot), Tune::kStrikeYd,
            Ms(Tune::kStrikeCastMs)).Damage(pct).TankDamage(pct).Spell(SPELL_FLAMESTRIKE_HIT)
            .Color(BossMechanics::Color::Orange).Tag(TAG_FLAMESTRIKE).Handle();
        mage->CastSpell(mage, SPELL_FLAMESTRIKE, false);
        Fired("flamestrike", Acore::StringFormat("target={} aimed={} pct={:.1f}", target->GetName(), aimed ? 1 : 0,
            pct));
        return true;
    }

    // The ground under a landed Flamestrike: one ZoneSet for every patch of one strength.
    void Burn(StrikeRun const& strike)
    {
        MechanicHandle& set = _f.burn[(strike.empowered ? 1 : 0) + (strike.inspired ? 2 : 0)];
        if (!set)
        {
            float const pct = HitPct(Tune::kBurnPct, strike.empowered, strike.inspired);
            set = Mechanic::ZoneSet(me, BossMechanics::ZoneSets::Spec().Tick(Ms(Tune::kBurnTickMs))).Damage(pct)
                .TankDamage(pct).School(kSchoolFire).Spell(SPELL_FLAMESTRIKE_BURN)
                .Color(BossMechanics::Color::Orange).Tag(TAG_FLAMESTRIKE_BURN).Handle();
        }
        if (!set)
            return;

        Mechanic::ZoneSetAdd(me, set, strike.spot, Tune::kStrikeYd, Ms(Tune::kBurnGraceMs), Ms(Tune::kBurnMs));
        if (Creature* look = me->SummonCreature(MoltenCoreKit::NPC_KIT_STALKER, strike.spot, TEMPSUMMON_TIMED_DESPAWN,
            Tune::kBurnGraceMs + Tune::kBurnMs))
        {
            look->SetReactState(REACT_PASSIVE);
            look->CastSpell(look, SPELL_FLAMESTRIKE_GROUND, true);
        }
    }

    // ================================================================================================================
    // N2d the priest
    // ================================================================================================================

    void UpdatePriest(uint32 now)
    {
        Creature* priest = Standing(KIND_PRIEST);
        if (!priest)
            return;

        if (_f.heal.casting)
        {
            // A cast that ended with neither callback is polled (a stun, a push).
            bool const lost = _f.heal.end == HealEnd::None
                && (now > _f.heal.startMs + Tune::kHealCastMs + kHealSlackMs
                    || (now > _f.heal.startMs + 500 && !priest->FindCurrentSpellBySpellId(SPELL_HEAL)));
            if (_f.heal.end == HealEnd::Cast)
                LandHeal(priest);
            else if (_f.heal.end == HealEnd::Kicked || lost)
            {
                ++_f.n.healsKicked;
                Fired("heal-stopped", lost ? "why=lost" : "why=kicked");
                _f.heal = HealRun();
            }
        }
        CaptiveRun& run = _f.party[KIND_PRIEST];
        if (now >= run.nextBMs)
        {
            run.nextBMs = NextDue(run.nextBMs, Tune::kRenewMs, now);
            if (Creature* warrior = Standing(KIND_WARRIOR))
            {
                int32 const amount = int32(uint64(warrior->GetMaxHealth()) * Tune::kRenewPct / 100);
                priest->CastCustomSpell(warrior, SPELL_RENEW, &amount, nullptr, nullptr, true);
            }
        }
        if (now >= run.nextAMs)
        {
            run.nextAMs = NextDue(run.nextAMs, Tune::kHealEveryMs, now);
            Mechanic::NoteNextCastIn(priest, SPELL_HEAL, Ms(run.nextAMs - now));
            StartHeal(priest, now);
        }
    }

    // Lucifron or a standing captive, the most hurt by percent.
    Creature* HealTarget() const
    {
        std::vector<Creature*> bodies{ me };
        for (uint8 k = 0; k < KIND_COUNT; ++k)
            if (Creature* body = Standing(Kind(k)))
                bodies.push_back(body);
        std::vector<float> pcts;
        for (Creature const* body : bodies)
            pcts.push_back(body->GetHealthPct());
        std::optional<std::size_t> const i = MostHurt(pcts);
        return i ? bodies[*i] : nullptr;
    }

    bool StartHeal(Creature* priest, uint32 now)
    {
        Creature* target = HealTarget();
        if (!target || _f.heal.casting)
            return false;

        _f.heal = HealRun();
        _f.heal.casting = true;
        _f.heal.target = target->GetGUID();
        _f.heal.startMs = now;
        priest->CastSpell(target, SPELL_HEAL, false);
        if (!priest->FindCurrentSpellBySpellId(SPELL_HEAL))
        {
            _f.heal = HealRun();        // his school is still locked by a kick
            Fired("heal", "refused=1");
            return false;
        }
        Fired("heal", Acore::StringFormat("target={} dooms={}", target->GetName(), DoomsTicking()));
        return true;
    }

    // H5 counts the Dooms when the heal lands: a removal during the cast still helps.
    void LandHeal(Creature* priest)
    {
        Creature* target = ObjectAccessor::GetCreature(*me, _f.heal.target);
        _f.heal = HealRun();
        if (!target || !target->IsAlive() || target->HasAura(SPELL_BOUND))
            target = HealTarget();
        if (!target)
            return;

        ++_f.n.heals;
        uint32 const pct = HealPct(Heroic(), DoomsTicking());
        int32 const amount = int32(uint64(target->GetMaxHealth()) * pct / 100);
        priest->CastCustomSpell(target, SPELL_HEAL_AMOUNT, &amount, nullptr, nullptr, true);
        Fired("heal-lands", Acore::StringFormat("target={} pct={} dooms={}", target->GetName(), pct, DoomsTicking()));
    }

    // ================================================================================================================
    // H6, H7 the rogue
    // ================================================================================================================

    void UpdateRogue(uint32 now)
    {
        Creature* rogue = Standing(KIND_ROGUE);
        if (!rogue)
            return;

        HuntRun& hunt = _f.hunt;
        Player* prey = ObjectAccessor::GetPlayer(*me, hunt.prey);
        bool const there = prey && prey->IsAlive() && !OutOfPlay(prey);
        bool const freed = hunt.cursed && there && !prey->HasAura(SPELL_CURSE_OF_RECKLESSNESS);
        if (hunt.step != HuntStep::None && (!there || freed))
        {
            Fired("hunt-over", Acore::StringFormat("why={}", freed ? "curse-gone" : "prey-gone"));
            EndHunt();
        }
        // On a random prey, a fresh bearer takes him over.
        else if (hunt.step == HuntStep::Chasing && (!_runner.Active() || (!hunt.cursed
            && BearerOf(InRoom(), SPELL_CURSE_OF_RECKLESSNESS))))
            EndHunt();

        if (hunt.step == HuntStep::None)
        {
            if (now >= hunt.nextOpenerMs)
                Stalk(rogue, nullptr, now);
        }
        else if (hunt.step == HuntStep::Tell && now >= hunt.atMs)
            Ambush(rogue, prey, now);
    }

    bool Stalk(Creature* rogue, Player* forced, uint32 now)
    {
        ObjectGuid guid = forced ? forced->GetGUID() : ObjectGuid::Empty;
        if (!guid)
        {
            std::vector<Prey> prey;
            for (Player const* p : InRoom())
                prey.push_back({ p->GetGUID().GetRawValue(), p->GetHealthPct(),
                    p->HasAura(SPELL_CURSE_OF_RECKLESSNESS) });
            guid = ObjectGuid(PickPrey(prey, Rand));
        }
        Player* target = guid ? ObjectAccessor::GetPlayer(*me, guid) : nullptr;
        if (!target)
            return false;

        EndHunt();
        rogue->SetReactState(REACT_PASSIVE);
        rogue->AttackStop();
        _f.hunt.step = HuntStep::Tell;
        _f.hunt.prey = guid;
        _f.hunt.cursed = target->HasAura(SPELL_CURSE_OF_RECKLESSNESS);
        _f.hunt.atMs = now + Tune::kHuntTellMs;
        me->AddAura(SPELL_HUNTED, target);
        Fired("hunt", Acore::StringFormat("target={} aimed={}", target->GetName(), _f.hunt.cursed ? 1 : 0));
        return true;
    }

    // Out of the shadows behind his prey, then after them until the curse is gone.
    void Ambush(Creature* rogue, Player* prey, uint32 now)
    {
        ++_f.n.ambushes;
        _f.hunt.step = HuntStep::Chasing;
        _f.hunt.nextOpenerMs = now + Tune::kAmbushGapMs;
        float const o = prey->GetOrientation();
        Position behind(prey->GetPositionX() - std::cos(o) * Tune::kAmbushBehindYd,
            prey->GetPositionY() - std::sin(o) * Tune::kAmbushBehindYd, prey->GetPositionZ(), o);
        if (!LucifronArena().Contains({ behind.GetPositionX(), behind.GetPositionY() }, behind.GetPositionZ()))
            behind = prey->GetPosition();
        rogue->NearTeleportTo(behind);
        rogue->CastSpell(rogue, SPELL_SENT, true);
        rogue->SetReactState(REACT_AGGRESSIVE);

        MoltenCoreKit::RunnerSpec spec;
        spec.chase.speed = Tune::kRogueSpeed;
        spec.chase.reach = Tune::kRogueReachYd;
        spec.chase.endOnArrive = false;
        spec.fleeYd = Tune::kRogueFleeYd;
        spec.markAura = SPELL_HUNTED;
        spec.tag = TAG_ROGUE;
        _runner.Start(me, rogue, prey, std::move(spec));
        if (rogue->IsAIEnabled)
            rogue->AI()->AttackStart(prey);
        float const pct = HitPct(Tune::kAmbushPct, _f.party[KIND_ROGUE].empowered, Inspired(rogue));
        Fired("ambush", Acore::StringFormat("target={} pct={:.0f}", prey->GetName(), pct));
        Hit(rogue, prey, SPELL_AMBUSH, pct);
    }

    // The next opener keeps its gap.
    void EndHunt()
    {
        _runner.Stop(me);
        if (Player* prey = ObjectAccessor::GetPlayer(*me, _f.hunt.prey))
            prey->RemoveAurasDueToSpell(SPELL_HUNTED);
        if (Creature* rogue = Body(KIND_ROGUE))
        {
            rogue->SetReactState(REACT_PASSIVE);
            rogue->AttackStop();
        }
        uint32 const gap = _f.hunt.nextOpenerMs;
        _f.hunt = HuntRun();
        _f.hunt.nextOpenerMs = gap;
    }

    // ================================================================================================================
    // The bots
    // ================================================================================================================

    HuntClocks Clocks(uint32 now) const
    {
        auto left = [now](uint32 due) { return due > now ? due - now : 0; };
        HuntClocks clocks;
        if (IsOut(KIND_MAGE))
            clocks.elementsMs = left(_f.party[KIND_MAGE].nextAMs);
        if (IsOut(KIND_WARRIOR))
            clocks.exhaustionMs = left(_f.party[KIND_WARRIOR].nextAMs);
        if (IsOut(KIND_ROGUE))
            clocks.recklessnessMs = 0;
        return clocks;
    }

    // While anyone is slowed the others keep a Leap's radius off them (a Contagion Spread: the slowed fight on).
    void KeepApart(uint32 /*now*/)
    {
        Drop(_f.apart);
        std::vector<Player*> const room = InRoom();
        if (std::none_of(room.begin(), room.end(), [](Player const* p)
            {
                return p->HasAura(SPELL_CURSE_OF_EXHAUSTION);
            }))
            return;

        _f.apart = Mechanic::Spread(me, Tune::kApartYd, Ms(Tune::kApartWindowMs))
            .SelfTrigger(SPELL_CURSE_OF_EXHAUSTION, 1).Contagion().NoTelegraph().Within(FloorBounds(kSlot))
            .Tag(TAG_EXHAUSTION).Handle();
    }

    // The off tank holds the warrior out of the melee camp.
    void KeepWarriorApart(uint32 now)
    {
        Creature* warrior = Standing(KIND_WARRIOR);
        if (!warrior)
            return;

        if (!warrior->GetVictim() && !warrior->HasUnitState(UNIT_STATE_JUMPING))
            HandToTank(warrior);
        if (now < _f.parkUntilMs || warrior->GetVictim() == me->GetVictim())
            return;     // a lone tank holds both where Lucifron stands

        _f.parkUntilMs = now + Tune::kParkMs;
        Drop(_f.park);
        BossMechanics::Eligibility tankOnly;
        tankOnly.roles = BossMechanics::Role::Tank;
        _f.park = Mechanic::Circle(me, BossMechanics::Anchor(Position(kWarriorTankX, kWarriorTankY, kFloorZ, 0.f)),
            Tune::kParkYd, Ms(Tune::kParkMs)).Park(warrior).NoTelegraph().Eligible(tankOnly).Tag(TAG_PARK).Handle();
    }

    void Describe()
    {
        BossMechanics::Descriptor d;
        for (uint8 i = 0; i < KIND_COUNT; ++i)
        {
            Kind const k = Kind(i);
            if (!Joins(k, Heroic()))
                continue;

            uint32 const entry = kCaptives[k].entry;
            d.ignores.emplace_back(entry, BossMechanics::Condition::HasAura(SPELL_BOUND));
            d.targets.push_back(BossMechanics::TargetEntry(entry, KillPriority(k, Heroic()), BossMechanics::Who::Dps,
                BossMechanics::Condition::LacksAura(SPELL_BOUND)).AoeOk());
        }
        d.targets.emplace_back(uint32(NPC_CAPTIVE_WARRIOR), int8(1), BossMechanics::Who::AssistTank,
            BossMechanics::Condition::LacksAura(SPELL_BOUND));
        d.interrupts.emplace_back(uint32(NPC_CAPTIVE_PRIEST), uint32(SPELL_HEAL), uint8(3), Ms(Tune::kHealEveryMs));
        d.dispels.emplace_back(uint32(SPELL_CURSE_OF_DOOM), _f.ranks[CURSE_DOOM], false, Ms(Tune::kDoomUrgentMs));
        d.dispels.emplace_back(uint32(SPELL_CURSE_OF_ELEMENTS_TANK), kDoomRank, true);
        d.dispels.emplace_back(uint32(SPELL_CURSE_OF_ELEMENTS), _f.ranks[CURSE_ELEMENTS]);
        d.dispels.emplace_back(uint32(SPELL_CURSE_OF_EXHAUSTION), _f.ranks[CURSE_EXHAUSTION]);
        if (Heroic())
            d.dispels.emplace_back(uint32(SPELL_CURSE_OF_RECKLESSNESS), _f.ranks[CURSE_RECKLESSNESS]);
        d.purges.emplace_back(uint32(NPC_CAPTIVE_WARRIOR), uint32(SPELL_RENEW), uint8(1));
        // N4: Elements on his tank swaps; the warrior is listed so a tank left with both hands one over (Trade). He
        // never lays Elements himself, so nothing else swaps him.
        d.tauntSwaps.emplace_back(uint32(NPC_LUCIFRON), uint32(SPELL_CURSE_OF_ELEMENTS_TANK), uint8(1));
        d.tauntSwaps.emplace_back(uint32(NPC_CAPTIVE_WARRIOR), uint32(SPELL_CURSE_OF_ELEMENTS_TANK), uint8(1),
            BossMechanics::Condition::LacksAura(SPELL_BOUND));
        Mechanic::Describe(me, std::move(d));
    }

public:
    // ================================================================================================================
    // `.dbtest mc lucifron ...`
    // ================================================================================================================

    std::string TestState() const
    {
        uint32 const now = FightMs();
        auto left = [now](uint32 due) { return due > now ? (due - now) / 1000 : 0; };
        std::string party;
        for (uint8 k = 0; k < KIND_COUNT; ++k)
            if (_bodies[k])
                party += Acore::StringFormat(" {}={}{}", kCaptives[k].key, IsOut(Kind(k)) ? "out" : "kneels",
                    _f.party[k].empowered ? "(+25%)" : "");
        return Acore::StringFormat("{}{} curses_in={}s wave_in={}s dooms={} weak={} hunt={} {}", StateLine(), party,
            left(_f.nextCurseMs), left(_f.nextWaveMs), DoomsTicking(), _f.weak.size(), uint32(_f.hunt.step),
            Counters());
    }

    // One mechanic now, on `who` when it takes a player. False: out of a fight, its captive kneels, or no target.
    bool TestFire(std::string const& what, Player* who)
    {
        if (!InFight())
            return false;

        uint32 const now = FightMs();
        if (what == "curses")
            return CurseRound(now), true;
        if (what == "shock")
            return ShadowShock(), true;
        if (what == "wave")
            return SendWave(now), true;
        if (Creature* warrior = Standing(KIND_WARRIOR))
        {
            if (what == "leap")
                return Leap(warrior, who, now);
            if (what == "clap")
                return Clap(warrior), true;
        }
        if (Creature* mage = Standing(KIND_MAGE); mage && what == "flamestrike")
            return Flamestrike(mage, who, now);
        if (Creature* priest = Standing(KIND_PRIEST); priest && what == "heal")
            return StartHeal(priest, now);
        if (Creature* rogue = Standing(KIND_ROGUE); rogue && what == "hunt")
            return Stalk(rogue, who, now);
        return false;
    }

    bool TestCurse(Curse c, Player* who)
    {
        return InFight() && who && who->IsAlive() && Lay(c, who, FightMs());
    }

private:
    DungeonKit::ArenaGuard _arena;
    MoltenCoreKit::FixatedRunner _runner;
    std::array<MoltenCoreKit::HoldAtOne, KIND_COUNT> _hold;
    std::array<ObjectGuid, KIND_COUNT> _bodies;     // the party's bodies, in and out of a fight
    Fight _f;
    uint32 _idleMs = 0;
};

namespace
{
    boss_lucifron_rework* LucifronAI(Creature* c)
    {
        if (!c || c->GetEntry() != NPC_LUCIFRON || !c->IsAIEnabled)
            return nullptr;

        return dynamic_cast<boss_lucifron_rework*>(c->AI());
    }

    boss_lucifron_rework* MasterOf(Creature* captive)
    {
        TempSummon const* summon = captive->ToTempSummon();
        return summon ? LucifronAI(ObjectAccessor::GetCreature(*captive, summon->GetSummonerGUID())) : nullptr;
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// The captives
// ---------------------------------------------------------------------------------------------------------------------

struct npc_mcore_lucifron_captive : public ScriptedAI
{
    explicit npc_mcore_lucifron_captive(Creature* creature) : ScriptedAI(creature), _kind(KindOf(creature->GetEntry()))
    {
    }

    // The mage and the priest have no threat table: they stand and cast.
    void AttackStart(Unit* who) override
    {
        if (_kind < KIND_COUNT && !kCaptives[_kind].still && !me->HasReactState(REACT_PASSIVE))
            ScriptedAI::AttackStart(who);
    }

    void MoveInLineOfSight(Unit* /*who*/) override { }

    // Lucifron ends the fight for them.
    void EnterEvadeMode(EvadeReason /*why*/) override { }

    void DamageTaken(Unit* attacker, uint32& damage, DamageEffectType /*type*/, SpellSchoolMask /*mask*/) override
    {
        if (boss_lucifron_rework* boss = MasterOf(me))
            boss->CaptiveDamaged(_kind, me, attacker, damage);
        else
            damage = 0;
    }

    void OnSpellCast(SpellInfo const* spell) override
    {
        HealEnded(spell, true);
    }

    void OnSpellFailed(SpellInfo const* spell) override
    {
        HealEnded(spell, false);
    }

    void UpdateAI(uint32 /*diff*/) override
    {
        NoAssist(me);
        if (_kind >= KIND_COUNT || kCaptives[_kind].still || me->HasReactState(REACT_PASSIVE))
            return;

        boss_lucifron_rework const* boss = MasterOf(me);
        if (!boss || !boss->IsOut(_kind) || (_kind == KIND_ROGUE && !boss->RogueSwings()) || !UpdateVictim())
            return;

        DoMeleeAttackIfReady();
    }

private:
    void HealEnded(SpellInfo const* spell, bool success)
    {
        if (spell->Id == SPELL_HEAL)
            if (boss_lucifron_rework* boss = MasterOf(me))
                boss->HealEnded(success);
    }

    Kind _kind;
};

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest mc lucifron ...`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    boss_lucifron_rework* FindAI(ChatHandler* handler)
    {
        Creature* boss = McTest::FindBoss(handler, NPC_LUCIFRON);
        if (!boss)
            return nullptr;

        boss_lucifron_rework* ai = LucifronAI(boss);
        if (!ai)
            handler->SendErrorMessage("{}", "Lucifron is not running boss_lucifron_rework (check the ScriptName).");
        return ai;
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_lucifron_rework const* ai = FindAI(handler);
        if (!ai)
            return false;

        handler->PSendSysMessage("Lucifron: {}", ai->TestState());
        return true;
    }

    // `fire <curses|shock|wave|leap|clap|flamestrike|heal|hunt>`: now, on the selected player when it takes one.
    bool HandleFire(ChatHandler* handler, std::string what)
    {
        boss_lucifron_rework* ai = FindAI(handler);
        if (!ai)
            return false;

        if (!ai->TestFire(what, handler->getSelectedPlayer()))
        {
            handler->SendErrorMessage("Lucifron: {} refused (curses, shock, wave, leap, clap, flamestrike, heal, hunt; "
                "in the fight, its captive standing).", what);
            return false;
        }
        handler->PSendSysMessage("Lucifron: {} fired.", what);
        return true;
    }

    // `curse <doom|elements|exhaustion|recklessness>`: on the selected player.
    bool HandleCurse(ChatHandler* handler, std::string which)
    {
        boss_lucifron_rework* ai = FindAI(handler);
        if (!ai)
            return false;

        for (uint8 c = 0; c < CURSE_COUNT; ++c)
            if (which == kCurseKeys[c] && ai->TestCurse(Curse(c), handler->getSelectedPlayer()))
            {
                handler->PSendSysMessage("Lucifron: {} laid.", which);
                return true;
            }
        handler->SendErrorMessage("Lucifron: curse {} refused (doom, elements, exhaustion, recklessness; in the fight, "
            "a living player selected).", which);
        return false;
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "", McTest::BossRun<kSlot>, SEC_GAMEMASTER, Console::No },
            { "info", McTest::BossInfo<kSlot>, SEC_GAMEMASTER, Console::No },
            { "state", HandleState, SEC_GAMEMASTER, Console::No },
            { "fire", HandleFire, SEC_GAMEMASTER, Console::No },
            { "curse", HandleCurse, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_lucifron_rework()
{
    new mcore_lucifron_elements_hook();
    RegisterDungeonReworkCreatureAI(boss_lucifron_rework, kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_mcore_lucifron_captive, kInstanceScriptName);
    McTest::RegisterBoss(kBossKeys[kSlot], TestCommands());
}
