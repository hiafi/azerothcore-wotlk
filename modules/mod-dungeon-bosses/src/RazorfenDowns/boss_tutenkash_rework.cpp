/*
 * mod-dungeon-bosses, Razorfen Downs D2: Tuten'kash (7355), from the stub WP-S0 pre-wired (handoff section 3.2). Build
 * spec docs/dungeons/razorfen-downs-rework.md (Tuten'kash), handoff section 3.5 D2 digest; the pure half (ids, Tune,
 * the touch, fray, Pounce chain, fan, feeding, tugger and F32 meet rules) is TutenkashLogic.h.
 *
 *   slot      SLOT_TUTENKASH (0); ScriptName boss_tutenkash_rework (bound by source/npcs/razorfen_downs/tutenkash.py)
 *   numbers   RazorfenDownsRework::Health::kTutenkash (section 3.6; HealthModifier::kTutenkash)
 *   spells    kSpellsTutenkash 221700-221712; creature 301976 (the strand anchor)
 *   adds      npc_tomb_fiend_rework (7349) and npc_tomb_reaver_rework (7351), bound by tutenkash.py: the gong's
 *             summons and his own (the web feeding, the Reavers at 60%)
 *   notes     a summon: the gong's one ring (section 7 #15 A) brings him to kWebFightSpot (the room west of the gong,
 *             HANDOFF section 10 #14 A) with 4 Fiends and 2 Reavers; the instance tracks him by guid (kGuidTutenkash)
 *             and sets the gong phase 3 at his slot's DONE
 *
 * The fight (normal / heroic):
 *   Strand      every 20 / 12 s (first at 10 / 12 s) a 2 yd registry Line wall to wall through a random player's spot
 *               (the kit's WallRayAcross in his room), 2 s warning, then live until snapped; cap 5 (the oldest
 *               frays) / none (ceiling 64, logged). The look: two anchors (301976) at the ends, A channeling the
 *               strand spell (SV 94144) at B. A live strand is touched when a player's move since the last 200 ms
 *               poll comes within 1 yd of it (Touches): the tug.
 *   Tug         the toucher: hidden Tugged lockout (3 s, out of every random pick), slowed 30% / rooted for 2 s, a
 *               Curse of Tuten'kash stack (10% slower attacks and casts a stack, 30 s, cap 3 / none, Curse), and a
 *               Pounce queued on the tug spot.
 *   Pounce      a 5 yd registry Circle on the tug spot after 2 s (a queued one 1 s after the last landing): 30% /
 *               50% + Weakened; heroic the rooted tugger takes its own 50% share with no Weakened. He leaps onto the
 *               spot (the landing look SV 94145, emote "feels the web tremble"), snaps every strand within 5 yd,
 *               then goes back to his victim.
 *   Web Spray   every 20 s (first at 20 s): a random player marked (emote naming them), a locked 20 yd 60 degree cone
 *               after 2 s, 30% / 50% + Weakened + a 2 s root, then a fan of 3 / 5 strands 20 yd long from his feet
 *               (3 s warning, so the rooted are free first).
 *   Feeding     every 20 s (first at 20 s): 1 Fiend per 2 live strands rounded up / 1 per strand (ceilings 10 a
 *               round, 20 alive, logged), each at a strand's end, running along it at double speed to the point
 *               nearest its prey, then fighting. Fiend bites carry Virulent Poison.
 *   Reavers     at 60%: 2 / 3 Reavers; each casts Spin (3 s, kickable) every 10 s (heroic staggered 3 s); a Spin
 *               that lands strings one strand through a random player.
 *   Poison      Virulent Poison on 15% of his and the Fiends' melee hits: 1% of the reference row per 3 s, 30 s.
 *   Bots        the tug bait (F31-F33): with 3 / 2 live strands and no Pounce queued, the bot DPS with the fewest
 *               Curse stacks (ranged first) carries a hidden circle (TAG_BAIT) to where most strands meet (F32,
 *               PickMeet), with an enterable prefer per strand; its tug ends the bait. Heroic: the rooted tugger is
 *               healed up first (PreHeal on the root). Boxed-in bots cross the nearest strand (Crossable).
 *
 * Mirrored stock code (AGENTS.md credit rule): none (the stock SmartAI rows of 7355 are dropped by the S0 rev and
 * replaced here; the stock Virulent Poison proc aura 12254 is dropped by the D2 rev for the scripted copy).
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitBarLatch.h"
#include "DungeonKitFlex.h"
#include "DungeonKitRoamers.h"
#include "Map.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Random.h"
#include "RazorfenDownsKit.h"
#include "RazorfenDownsRework.h"
#include "RazorfenDownsShared.h"
#include "RazorfenDownsTestCommand.h"
#include "ScriptedCreature.h"
#include "SpellInfo.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "ThreatManager.h"
#include "TutenkashLogic.h"
#include <cmath>
#include <deque>
#include <iterator>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

using namespace Acore::ChatCommands;
using namespace RazorfenDownsRework;
using namespace Tutenkash;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;
using DungeonKit::IsHeroicMap;
using Tutenkash::kKey;

namespace
{
    Milliseconds Ms(uint64 ms)
    {
        return Milliseconds(ms);
    }

    bool CountsAsPlayer(Player const* player)
    {
        return player && player->IsInWorld() && player->IsAlive() && !player->IsGameMaster();
    }

    // Rule 114: every random pick excludes a held player (tugged, rooted by the tug or the Spray).
    bool Held(Player const* player)
    {
        return player->HasAura(SPELL_TUGGED) || player->HasAura(SPELL_TUG_ROOT) || player->HasAura(SPELL_SPRAY_ROOT);
    }

    Position At(Vec2 p, float z, float o = 0.f)
    {
        return Position(p.x, p.y, z, o);
    }

    enum TutenkashActions : int32
    {
        ACTION_SPIN_LANDED = 1,     // a Reaver's Spin landed: string one strand
    };

    enum TutenkashTexts : uint8
    {
        EMOTE_RING = 0,             // the gong's ring brings him
        EMOTE_POUNCE = 1,           // "%s feels the web tremble."
        EMOTE_SPRAY = 2,            // names the marked player ($n)
    };

    // A Reaver's Spin (rule 86: the kit's latch; the interrupt is the reward).
    constexpr DungeonKit::BarSpec kSpinBar{ .spell = SPELL_SPIN, .tag = TAG_SPIN, .name = "spin", .kickable = true };

    // The Reavers' floor spots at 60%: the S0 summon group's two Reaver points and its first Fiend point, beside
    // kWebFightSpot in the room west of the gong (z on the mesh floor, F-1c), facing as he does.
    Position const kReaverSpots[] =
    {
        { 2517.5f, 855.19f, 47.7f, 0.636f },
        { 2517.97f, 861.5f, 47.7f, 0.636f },
        { 2515.93f, 857.34f, 47.9f, 0.636f },
    };

    // Virulent Poison on 15% of a melee hit (the boss and the Fiends).
    void MaybePoison(Creature* me, Unit* victim, DamageEffectType type)
    {
        if (victim && victim->IsAlive() && type == DIRECT_DAMAGE && roll_chance_i(int32(Tune::kPoisonChancePct)))
            me->CastSpell(victim, SPELL_VIRULENT, true);
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// Tomb Fiend (7349): the gong's and the web's. A web Fiend runs along its strand first (RunStrand).
// ---------------------------------------------------------------------------------------------------------------------

struct npc_tomb_fiend_rework : public ScriptedAI
{
    explicit npc_tomb_fiend_rework(Creature* creature) : ScriptedAI(creature) { }

    void Reset() override
    {
        if (me->IsAlive() && !me->IsEngaged())
            DungeonKit::Flex::SetHealth(me, Tune::kFiendHealth(IsHeroicMap(me)), true);
    }

    void IsSummonedBy(WorldObject* /*summoner*/) override
    {
        DoZoneInCombat();       // the stock row 0 (set in combat with the zone)
    }

    // The web's run: along `strand` from where it stands to the point nearest `prey`, at double its run speed.
    void RunStrand(Segment const& strand, float z, Player* prey)
    {
        if (!prey)
            return;
        Vec2 const to = NearestOn(strand, DungeonKit::PlaneOf(prey));
        RazorfenDownsShared::WalkSpec spec;
        spec.speed = me->GetSpeed(MOVE_RUN) * Tune::kFiendSpeedFactor;
        spec.reach = Tune::kFiendReachYd;
        spec.ignorePathfinding = true;      // the strand is a straight wall-to-wall chord on the mesh
        ObjectGuid const preyGuid = prey->GetGUID();
        spec.onArrive = [preyGuid](Creature* walker, WorldObject* /*target*/)
        {
            Player* p = ObjectAccessor::GetPlayer(*walker, preyGuid);
            if (p && p->IsAlive() && walker->IsAIEnabled)
                walker->AI()->AttackStart(p);
        };
        spec.onStuck = [preyGuid](Creature* walker)
        {
            Player* p = ObjectAccessor::GetPlayer(*walker, preyGuid);
            if (p && p->IsAlive() && walker->IsAIEnabled)
                walker->AI()->AttackStart(p);
        };
        _walker.StartAt(me, At(to, z), spec);
    }

    void DamageDealt(Unit* victim, uint32& /*damage*/, DamageEffectType type, SpellSchoolMask /*mask*/) override
    {
        MaybePoison(me, victim, type);
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        _walker.Stop(me);
        ScriptedAI::EnterEvadeMode(why);
    }

    void UpdateAI(uint32 diff) override
    {
        RazorfenDownsRework::NoAssist(me);      // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (_walker.Active())
        {
            _walker.Update(me, diff);
            return;
        }
        if (!UpdateVictim())
            return;
        DoMeleeAttackIfReady();
    }

private:
    RazorfenDownsShared::Walker _walker;
};

// ---------------------------------------------------------------------------------------------------------------------
// Tomb Reaver (7351): the gong's fight plainly; his own (at 60%) Spin.
// ---------------------------------------------------------------------------------------------------------------------

struct npc_tomb_reaver_rework : public ScriptedAI
{
    explicit npc_tomb_reaver_rework(Creature* creature) : ScriptedAI(creature) { }

    void Reset() override
    {
        if (me->IsAlive())
            _bars.Cancel(me);
        _bars.Reset();
        _clockMs = 0;
        if (me->IsAlive() && !me->IsEngaged())
            DungeonKit::Flex::SetHealth(me, Tune::kReaverHealth(IsHeroicMap(me)), true);
    }

    void IsSummonedBy(WorldObject* /*summoner*/) override
    {
        DoZoneInCombat();       // the stock row 0 (set in combat with the zone)
    }

    // His summons spin: the first Spin FirstSpinMs after this (heroic staggered by `index`).
    void MakeSpinner(uint32 index, bool heroic, ObjectGuid boss)
    {
        _boss = boss;
        _spinAt = _clockMs + FirstSpinMs(index, heroic);
    }

    void OnSpellCast(SpellInfo const* spell) override
    {
        ScriptedAI::OnSpellCast(spell);
        if (auto r = _bars.OnSpellCast(me, spell))
            OnBarEnded(*r);
    }

    void OnSpellFailed(SpellInfo const* spell) override
    {
        ScriptedAI::OnSpellFailed(spell);
        if (auto r = _bars.OnSpellFailed(me, spell))
            OnBarEnded(*r);
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        if (me->IsAlive())
            _bars.Cancel(me);
        ScriptedAI::EnterEvadeMode(why);
    }

    void JustDied(Unit* /*killer*/) override
    {
        _bars.Reset();
    }

    void UpdateAI(uint32 diff) override
    {
        RazorfenDownsRework::NoAssist(me);      // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (auto r = _bars.Check(me))           // rule 86: every tick, before any gate (R-1-A N1)
            OnBarEnded(*r);
        if (!UpdateVictim())
            return;
        _clockMs += diff;
        if (_bars.Busy(me))
            return;
        if (_spinAt && _clockMs >= *_spinAt)
        {
            _spinAt = _clockMs + Tune::kSpinEveryMs;
            if (_bars.Start(me, me, kSpinBar) != DungeonKit::BarStart::Started)
                _spinAt = _clockMs + DungeonKit::BarLatch::RetryMs(kSpinBar);
        }
        if (!_bars.Busy(me))
            DoMeleeAttackIfReady();
    }

private:
    void OnBarEnded(DungeonKit::BarResult const& r)
    {
        if (r.Landed())
        {
            Creature* boss = ObjectAccessor::GetCreature(*me, _boss);
            if (boss && boss->IsAlive() && boss->IsAIEnabled)
                boss->AI()->DoAction(ACTION_SPIN_LANDED);
        }
        else if (r.retryMs && _spinAt)
            _spinAt = _clockMs + r.retryMs;
    }

    DungeonKit::BarLatch _bars{ kLogDungeon, kKey };
    ObjectGuid _boss;
    std::optional<uint64> _spinAt;          // set only on his own Reavers
    uint64 _clockMs = 0;
};

// ---------------------------------------------------------------------------------------------------------------------
// Tuten'kash
// ---------------------------------------------------------------------------------------------------------------------

struct boss_tutenkash_rework : public BossAI
{
    explicit boss_tutenkash_rework(Creature* creature)
        : BossAI(creature, SLOT_TUTENKASH), _arena(ArenaFor(SLOT_TUTENKASH), LeashOptions(kKey)),
        _room(TutenkashArena()), _bounds(FloorBounds(SLOT_TUTENKASH))
    {
    }

    enum class TestMechanic : uint8
    {
        Strand,
        Tug,
        Spray,
        Feed,
        Reavers,
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Encounter
    // ----------------------------------------------------------------------------------------------------------------
    void Reset() override
    {
        _Reset();
        Cleanup();
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void IsSummonedBy(WorldObject* /*summoner*/) override
    {
        Talk(EMOTE_RING);           // the gong's one ring (section 7 #15 A)
    }

    void JustEngagedWith(Unit* who) override
    {
        BossAI::JustEngagedWith(who);
        if (!me->IsEngaged())
            return;     // BossAI evaded

        Cleanup();      // a `.dbtest` firing out of combat may have left something behind
        _fightMs = 0;
        _heroic = IsHeroicMap(me);
        _strandAt = Tune::kStrandFirstMs(_heroic);
        _sprayAt = Tune::kSprayFirstMs;
        _feedAt = Tune::kFeedFirstMs;
        BossMechanics::EncounterOptions options;
        options.bossStateId = SLOT_TUTENKASH;
        Mechanic::BeginEncounter(me, options);
        _arena.Engage(me);
        Describe();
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
        LogFiring(me, kKey, "death", uint32(_fightMs), Acore::StringFormat("strands={} frayed={} tugs={} pounces={} "
            "snapped={} sprays={} fiends={} reavers={} spins={} baits={} killer={}", _strandsMade, _frayed, _tugs,
            _landed, _snapped, _sprays, _fiendsSummoned, _reaversSummoned, _spinStrands, _baits,
            killer ? killer->GetName() : "none"));
        Cleanup();
        BossAI::JustDied(killer);
    }

    void JustSummoned(Creature* summon) override
    {
        if (summon->GetEntry() == NPC_STRAND_ANCHOR)
        {
            // W15: the anchors live in their own SummonSet only (Cleanup despawns them); never zoned into combat.
            summon->SetReactState(REACT_PASSIVE);
            _anchors.Add(summon);
            return;
        }
        if (summon->GetEntry() == NPC_TOMB_FIEND)
            _fiends.Add(summon);
        else if (summon->GetEntry() == NPC_TOMB_REAVER)
            _reavers.Add(summon);
        BossAI::JustSummoned(summon);
    }

    void SummonedCreatureDespawn(Creature* summon) override
    {
        ObjectGuid const guid = summon->GetGUID();
        if (_anchors.Remove(guid))
            return;
        _fiends.Remove(guid);
        _reavers.Remove(guid);
        BossAI::SummonedCreatureDespawn(summon);
    }

    void DoAction(int32 action) override
    {
        if (action != ACTION_SPIN_LANDED || !me->IsEngaged())
            return;
        if (Player* p = PickRandom())
            if (StringStrand(p, "spin"))
                ++_spinStrands;
    }

    void DamageDealt(Unit* victim, uint32& /*damage*/, DamageEffectType type, SpellSchoolMask /*mask*/) override
    {
        MaybePoison(me, victim, type);
    }

    void UpdateAI(uint32 diff) override
    {
        RazorfenDownsRework::NoAssist(me);      // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (!UpdateVictim())
            return;
        _fightMs += diff;
        if (!_arena.Update(me, diff))
            return;     // off the arena, or nobody on it for 10 s: evading

        UpdatePounces();
        PollTouches();
        if (!_reaversDone && me->HealthBelowPct(int32(Tune::kReaverHealthPct)))
            SummonReavers();
        if (_fightMs >= _strandAt)
        {
            _strandAt += Tune::kStrandEveryMs(_heroic);
            if (Player* p = PickRandom())
                StringStrand(p, "timer");
        }
        if (!_spray && _fightMs >= _sprayAt)
        {
            _sprayAt += Tune::kSprayEveryMs;
            StartSpray(nullptr);
        }
        UpdateSpray();
        if (_fightMs >= _feedAt)
        {
            _feedAt += Tune::kFeedEveryMs;
            Feed();
        }
        UpdateBait();

        if (me->HasUnitState(UNIT_STATE_JUMPING))
            return;
        if (_resumeAt)
        {
            if (_fightMs < *_resumeAt)
                return;
            _resumeAt.reset();
            if (Unit* victim = me->GetVictim())
                me->GetMotionMaster()->MoveChase(victim);
        }
        DoMeleeAttackIfReady();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // `.dbtest rfd tutenkash`
    // ----------------------------------------------------------------------------------------------------------------
    bool HeroicNumbers() const { return _heroic; }

    std::string TestFire(TestMechanic mechanic, Player* gm)
    {
        if (!me->IsEngaged())
            return "Tuten'kash is not in combat: pull him first (the strands need the fight's players).";
        switch (mechanic)
        {
            case TestMechanic::Strand:
            {
                Player* p = PickRandom();
                return p && StringStrand(p, "test") ? "" : "no strand: no player to string it through, or no chord.";
            }
            case TestMechanic::Tug:
                if (!gm || !gm->IsAlive())
                    return "no living player to tug.";
                Tug(gm, 0);
                return "";
            case TestMechanic::Spray:
                if (_spray)
                    return "a Web Spray is already pending.";
                return StartSpray(nullptr) ? "" : "no Web Spray: no player to mark.";
            case TestMechanic::Feed:
                return Feed() ? "" : "no Fiends: no live strand, or the alive ceiling.";
            case TestMechanic::Reavers:
                SummonReavers();
                return "";
        }
        return "unknown mechanic.";
    }

    std::string TestState() const
    {
        uint32 live = 0;
        for (Strand const& s : _strands)
            if (_fightMs >= s.liveAt)
                ++live;
        return Acore::StringFormat("t={}s heroic={} strands={} (live {}) made={} frayed={} tugs={} pounces "
            "queued={} landed={} snapped={} sprays={} fiends alive={} summoned={} reavers alive={} spins={} bait={} "
            "baits={} next strand={}s spray={}s feed={}s", _fightMs / 1000, _heroic ? 1 : 0, _strands.size(), live,
            _strandsMade, _frayed, _tugs, _pounces.size(), _landed, _snapped, _sprays, _fiends.CountAlive(me),
            _fiendsSummoned, _reavers.CountAlive(me), _spinStrands, _bait ? 1 : 0, _baits,
            _strandAt / 1000, _sprayAt / 1000, _feedAt / 1000);
    }

private:
    struct Strand
    {
        uint32 serial = 0;
        Segment seg;
        float aZ = 0.f;
        float bZ = 0.f;
        MechanicHandle zone;
        ObjectGuid anchorA;
        ObjectGuid anchorB;
        uint64 liveAt = 0;
        bool fan = false;
    };

    struct PendingPounce
    {
        Position spot;
        ObjectGuid tugger;
        uint64 landAt = 0;
        bool leapt = false;
        MechanicHandle zone;
        MechanicHandle tuggerZone;
    };

    struct PendingSpray
    {
        Position apex;
        float facing = 0.f;
        uint64 resolveAt = 0;
        MechanicHandle zone;
    };

    void Log(char const* what, std::string const& detail) const
    {
        LogFiring(me, kKey, what, uint32(_fightMs), detail);
    }

    uint32 CurseSpell() const { return _heroic ? SPELL_CURSE_H : SPELL_CURSE; }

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

    // A random player, the tank included (rule 93, section 7 #34 A), never a held one (rule 114).
    Player* PickRandom() const
    {
        DungeonKit::PickRule rule = RandomPlayerRule();
        for (Player* p : FightPlayers())
            if (Held(p))
                rule.exclude.push_back(p->GetGUID().GetRawValue());
        std::vector<Player*> const picks = DungeonKit::PickPlayers(me, rule, 1);
        return picks.empty() ? nullptr : picks.front();
    }

    // The bots: the Reavers first, then the Fiends; kick Spin; cure the Curse and the poison. Heroic: the rooted
    // tugger is healed up before the Pounce lands (P8).
    void Describe()
    {
        BossMechanics::Descriptor d;
        d.targets.emplace_back(NPC_TOMB_REAVER, int8(2));
        d.targets.emplace_back(NPC_TOMB_FIEND, int8(1));
        d.interrupts.emplace_back(NPC_TOMB_REAVER, SPELL_SPIN, uint8(_heroic ? 2 : 1), Ms(Tune::kSpinEveryMs));
        d.dispels.emplace_back(CurseSpell(), uint8(1));
        d.dispels.emplace_back(SPELL_VIRULENT, uint8(1));
        Mechanic::Describe(me, std::move(d));
        if (_heroic)
            RazorfenDownsKit::PreHeal(me, SPELL_TUG_ROOT, 100.f);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Strands
    // ----------------------------------------------------------------------------------------------------------------
    std::vector<Segment> LiveSegments(std::vector<std::size_t>* indices = nullptr) const
    {
        std::vector<Segment> out;
        for (std::size_t i = 0; i < _strands.size(); ++i)
            if (_fightMs >= _strands[i].liveAt)
            {
                out.push_back(_strands[i].seg);
                if (indices)
                    indices->push_back(i);
            }
        return out;
    }

    // Wall to wall through `through`'s spot (the kit's WallRayAcross, clipped to his room).
    bool StringStrand(Player* through, char const* why)
    {
        DungeonKit::WallRaySpec spec;
        spec.maxYd = Tune::kStrandRayYd;
        spec.room = &_room;
        spec.minLengthYd = Tune::kStrandMinYd;
        spec.wantYd = Tune::kStrandWantYd;
        DungeonKit::WallChord const c = DungeonKit::WallRayAcross(me, through->GetPosition(), spec);
        if (!c.valid)
        {
            Log("strand-refused", Acore::StringFormat("why={} player={} at=({:.1f}, {:.1f})", why,
                through->GetName(), through->GetPositionX(), through->GetPositionY()));
            return false;
        }
        return AddStrand(c.a, c.aZ, c.b, c.bZ, Tune::kStrandWarnMs, _heroic ? TAG_STRAND_H : TAG_STRAND, false, why);
    }

    bool AddStrand(Vec2 a, float aZ, Vec2 b, float bZ, uint32 warnMs, uint32 tag, bool fan, char const* why)
    {
        uint32 const fray = FrayCount(uint32(_strands.size()), Tune::kStrandCap(_heroic));
        for (uint32 i = 0; i < fray && !_strands.empty(); ++i)
        {
            RemoveStrand(0, "fray");
            ++_frayed;
        }
        if (_strands.size() >= Tune::kStrandCeiling)
        {
            if (!_ceilingLogged)
                Log("strand-ceiling", Acore::StringFormat("standing={}", _strands.size()));
            _ceilingLogged = true;
            return false;
        }

        float const bearing = DungeonKit::BearingTo(a, b);
        MechanicRef ref = Mechanic::Line(me, At(a, aZ, bearing), At(b, bZ, bearing), Tune::kStrandWidthYd, Ms(warnMs));
        if (!ref.IsValid())
            return false;
        ref.Persistent(Ms(Tune::kStrandLingerMs), Ms(0)).Crossable().ZTolerance(Tune::kStrandZToleranceYd)
            .Color(BossMechanics::Color::Yellow).NoFillTimer().Within(_bounds).Tag(tag);

        Strand s;
        s.serial = ++_strandsMade;
        s.seg = Segment{ a, b };
        s.aZ = aZ;
        s.bZ = bZ;
        s.zone = ref.Handle();
        s.liveAt = _fightMs + warnMs;
        s.fan = fan;
        Creature* anchorA = me->SummonCreature(NPC_STRAND_ANCHOR, At(a, aZ, bearing), TEMPSUMMON_MANUAL_DESPAWN);
        Creature* anchorB = me->SummonCreature(NPC_STRAND_ANCHOR, At(b, bZ, bearing), TEMPSUMMON_MANUAL_DESPAWN);
        if (anchorA && anchorB)
            anchorA->CastSpell(anchorB, SPELL_STRAND, true);      // the cord (section 7 #31 A)
        s.anchorA = anchorA ? anchorA->GetGUID() : ObjectGuid::Empty;
        s.anchorB = anchorB ? anchorB->GetGUID() : ObjectGuid::Empty;
        _strands.push_back(s);
        Log(fan ? "fan" : "strand", Acore::StringFormat("why={} n={} len={:.1f} a=({:.1f}, {:.1f}) b=({:.1f}, {:.1f}) "
            "standing={}", why, s.serial, DungeonKit::Distance(a, b), a.x, a.y, b.x, b.y, _strands.size()));
        return true;
    }

    void RemoveStrand(std::size_t index, char const* why)
    {
        if (index >= _strands.size())
            return;
        Strand const s = _strands[index];
        _strands.erase(_strands.begin() + std::ptrdiff_t(index));
        if (s.zone)
            Mechanic::Cancel(me, s.zone);
        for (ObjectGuid const& guid : { s.anchorA, s.anchorB })
        {
            _anchors.Remove(guid);
            if (Creature* anchor = ObjectAccessor::GetCreature(*me, guid))
                anchor->DespawnOrUnsummon();
        }
        if (std::string_view(why) != "cleanup")
            Log("strand-gone", Acore::StringFormat("why={} n={} standing={}", why, s.serial, _strands.size()));
    }

    // Every 200 ms: a player whose move since the last poll touched a live strand is tugged (one strand a poll). A
    // player who was not a living fight player at the last poll (dead, released, out of the fight) starts over, and a
    // step longer than a charge is a teleport or a resurrection: a point check only (R-1-A M4, SweepFrom).
    void PollTouches()
    {
        if (_fightMs < _pollAt)
            return;
        _pollAt = _fightMs + Tune::kTouchPollMs;
        std::vector<Player*> const players = FightPlayers();
        std::map<ObjectGuid, Vec2> seen;
        for (Player* p : players)
        {
            Vec2 const cur = DungeonKit::PlaneOf(p);
            auto const it = _lastPos.find(p->GetGUID());
            Vec2 const prev = SweepFrom(it != _lastPos.end() ? std::optional<Vec2>(it->second) : std::nullopt, cur);
            seen[p->GetGUID()] = cur;
            if (p->HasAura(SPELL_TUGGED))
                continue;
            for (Strand const& s : _strands)
            {
                if (_fightMs < s.liveAt)
                    continue;
                if (std::fabs(p->GetPositionZ() - HeightAt(s.seg, s.aZ, s.bZ, cur)) > Tune::kStrandZToleranceYd)
                    continue;
                if (Touches(s.seg, prev, cur, Tune::kStrandWidthYd / 2.f))
                {
                    Tug(p, s.serial);
                    break;
                }
            }
        }
        _lastPos = std::move(seen);
    }

    void Tug(Player* p, uint32 serial)
    {
        me->CastSpell(p, SPELL_TUGGED, true);
        me->CastSpell(p, _heroic ? SPELL_TUG_ROOT : SPELL_TUG_SLOW, true);
        uint32 const stacks = DungeonKit::AddStacks(p, CurseSpell(), 1, me, Tune::kCurseCap(_heroic));
        ++_tugs;
        bool const bait = _bait && p->GetGUID() == _baitCarrier;
        if (bait)
        {
            EndBait();
            _baitReadyAt = _fightMs + Tune::kBaitCooldownMs;
        }
        Log("tug", Acore::StringFormat("player={} strand={} curse={} bait={}", p->GetName(), serial, stacks,
            bait ? 1 : 0));
        QueuePounce(p);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Pounce
    // ----------------------------------------------------------------------------------------------------------------
    void QueuePounce(Player* tugger)
    {
        uint64 const lastLand = _pounces.empty() ? _lastLandMs : _pounces.back().landAt;
        uint32 const warn = PounceWarnMs(_fightMs, lastLand, Tune::kPounceWarnMs, Tune::kPounceChainGapMs);
        PendingPounce pp;
        pp.spot = tugger->GetPosition();
        pp.tugger = tugger->GetGUID();
        pp.landAt = _fightMs + warn;

        BossMechanics::Eligibility others;
        if (_heroic)
            for (Player* p : FightPlayers())
                if (p != tugger)
                    others.carriers.insert(p->GetGUID());
        // Heroic: the rooted tugger's share is its own (50%, no Weakened); everyone else takes the Pounce. An empty
        // carrier set means everyone, so with nobody else there is only the tugger's share.
        if (!_heroic || !others.carriers.empty())
        {
            MechanicRef ref = Mechanic::Circle(me, pp.spot, Tune::kPounceRadiusYd, Ms(warn));
            ref.Damage(Tune::kPouncePct(_heroic)).Spell(SPELL_POUNCE).Weakened().Within(_bounds).Tag(TAG_POUNCE);
            if (_heroic)
                ref.Eligible(others);
            pp.zone = ref.Handle();
        }
        if (_heroic)
        {
            BossMechanics::Eligibility only;
            only.carriers.insert(tugger->GetGUID());
            MechanicRef share = Mechanic::Circle(me, pp.spot, Tune::kPounceRadiusYd, Ms(warn));
            share.Damage(Tune::kPounceTuggerPctH).Spell(SPELL_POUNCE).Eligible(only).NoTelegraph()
                .Tag(TAG_POUNCE_TUGGER);
            pp.tuggerZone = share.Handle();
        }
        _pounces.push_back(pp);
        Talk(EMOTE_POUNCE);
        Log("pounce", Acore::StringFormat("tugger={} warn={} at=({:.1f}, {:.1f}) queued={}", tugger->GetName(), warn,
            pp.spot.GetPositionX(), pp.spot.GetPositionY(), _pounces.size()));
    }

    void UpdatePounces()
    {
        if (_pounces.empty())
            return;
        PendingPounce& next = _pounces.front();
        if (!next.leapt && _fightMs + Tune::kLeapLeadMs >= next.landAt)
        {
            next.leapt = true;
            float const dist = me->GetExactDist2d(next.spot.GetPositionX(), next.spot.GetPositionY());
            float const speed = std::max(Tune::kLeapSpeedXY, dist * 1000.f / float(Tune::kLeapLeadMs));
            me->StopMoving();
            DungeonKit::JumpTo(me, next.spot, speed, Tune::kLeapMinSpeedZ);
        }
        if (_fightMs < next.landAt)
            return;
        Vec2 const at{ next.spot.GetPositionX(), next.spot.GetPositionY() };
        _pounces.pop_front();
        me->CastSpell(me, SPELL_POUNCE_LOOK, true);
        std::vector<Segment> segs;
        for (Strand const& s : _strands)
            segs.push_back(s.seg);
        std::vector<std::size_t> const snapped = SnappedBy(segs, at, Tune::kSnapYd);
        for (auto it = snapped.rbegin(); it != snapped.rend(); ++it)
            RemoveStrand(*it, "snap");
        _snapped += uint32(snapped.size());
        _lastLandMs = _fightMs;
        _resumeAt = _fightMs + Tune::kPounceResumeMs;
        ++_landed;
        Log("pounce-land", Acore::StringFormat("at=({:.1f}, {:.1f}) snapped={} standing={}", at.x, at.y,
            snapped.size(), _strands.size()));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Web Spray
    // ----------------------------------------------------------------------------------------------------------------
    bool StartSpray(Player* forced)
    {
        Player* target = forced ? forced : PickRandom();
        if (!target)
            return false;
        float const facing = me->GetAngle(target);
        Position const apex(me->GetPositionX(), me->GetPositionY(), me->GetPositionZ(), facing);
        me->SetFacingTo(facing);
        me->CastSpell(target, SPELL_SPRAY_MARK, true);
        Talk(EMOTE_SPRAY, target);
        MechanicRef ref = Mechanic::Zone(me, BossMechanics::Shapes::Cone(BossMechanics::Anchor(apex),
            Tune::kSprayConeDeg, Tune::kSprayLengthYd), Ms(Tune::kSprayWarnMs));
        ref.Damage(Tune::kSprayPct(_heroic)).Spell(SPELL_WEB_SPRAY).Rider(SPELL_SPRAY_ROOT).Weakened().Within(_bounds)
            .Tag(TAG_SPRAY);
        _spray = PendingSpray{ apex, facing, _fightMs + Tune::kSprayWarnMs, ref.Handle() };
        ++_sprays;
        Log("spray", Acore::StringFormat("mark={} facing={:.2f}", target->GetName(), facing));
        return true;
    }

    // At the Spray's resolve: the fan of strands from his feet along the cone.
    void UpdateSpray()
    {
        if (!_spray || _fightMs < _spray->resolveAt)
            return;
        PendingSpray const spray = *_spray;
        _spray.reset();
        Vec2 const apex{ spray.apex.GetPositionX(), spray.apex.GetPositionY() };
        uint32 laid = 0;
        for (float bearing : FanBearings(spray.facing, Tune::kFanCount(_heroic), Tune::kFanSpreadDeg(_heroic)))
        {
            DungeonKit::WallRaySpec spec;
            spec.maxYd = Tune::kFanLengthYd;
            spec.room = &_room;
            DungeonKit::WallChord const c = DungeonKit::WallRay(me, spray.apex, bearing, spec);
            if (!c.valid || c.frontYd < Tune::kFanMinYd)
                continue;
            if (AddStrand(apex, spray.apex.GetPositionZ(), c.b, c.bZ, Tune::kFanWarnMs, TAG_FAN, true, "spray"))
                ++laid;
        }
        Log("fan-laid", Acore::StringFormat("strands={} standing={}", laid, _strands.size()));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The web feeds; the Reavers
    // ----------------------------------------------------------------------------------------------------------------
    bool Feed()
    {
        std::vector<std::size_t> live;
        LiveSegments(&live);
        if (live.empty())
            return false;
        uint32 const alive = _fiends.CountAlive(me);
        uint32 const n = FiendsFor(uint32(live.size()), _heroic, alive);
        uint32 const wanted = _heroic ? uint32(live.size()) : uint32(live.size() + 1) / 2;
        if (n < wanted && !_fiendCeilingLogged)
        {
            Log("fiend-ceiling", Acore::StringFormat("wanted={} summoned={} alive={}", wanted, n, alive));
            _fiendCeilingLogged = true;
        }
        uint32 made = 0;
        for (uint32 i = 0; i < n; ++i)
        {
            Strand const& s = _strands[live[live.size() - 1 - (i % live.size())]];     // the newest first
            bool const atA = urand(0, 1) == 0;
            Vec2 const end = atA ? s.seg.a : s.seg.b;
            float const z = atA ? s.aZ : s.bZ;
            Creature* fiend = me->SummonCreature(NPC_TOMB_FIEND, At(end, z, DungeonKit::BearingTo(end,
                atA ? s.seg.b : s.seg.a)), TEMPSUMMON_CORPSE_TIMED_DESPAWN, 10000);
            if (!fiend)
                continue;
            ++made;
            ++_fiendsSummoned;
            if (auto* ai = fiend->IsAIEnabled ? dynamic_cast<npc_tomb_fiend_rework*>(fiend->AI()) : nullptr)
                ai->RunStrand(s.seg, z, PickRandom());
        }
        Log("feed", Acore::StringFormat("strands={} fiends={} alive={}", live.size(), made, alive + made));
        return made > 0;
    }

    void SummonReavers()
    {
        _reaversDone = true;
        uint32 const n = std::min<uint32>(Tune::kReavers(_heroic), uint32(std::size(kReaverSpots)));
        uint32 made = 0;
        for (uint32 i = 0; i < n; ++i)
        {
            Creature* reaver = me->SummonCreature(NPC_TOMB_REAVER, kReaverSpots[i], TEMPSUMMON_CORPSE_TIMED_DESPAWN,
                10000);
            if (!reaver)
                continue;
            ++made;
            ++_reaversSummoned;
            if (auto* ai = reaver->IsAIEnabled ? dynamic_cast<npc_tomb_reaver_rework*>(reaver->AI()) : nullptr)
                ai->MakeSpinner(i, _heroic, me->GetGUID());
        }
        Log("reavers", Acore::StringFormat("n={}", made));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The tug bait (bots only, F31-F33)
    // ----------------------------------------------------------------------------------------------------------------
    void UpdateBait()
    {
        if (_fightMs < _baitPollAt)
            return;
        _baitPollAt = _fightMs + Tune::kBaitPollMs;
        if (_bait)
        {
            if (_fightMs >= _baitUntil)
            {
                Log("bait-miss", "");
                EndBait();
                _baitReadyAt = _fightMs + Tune::kBaitCooldownMs;
            }
            return;
        }
        if (_fightMs < _baitReadyAt || !_pounces.empty())
            return;
        std::vector<std::size_t> live;
        std::vector<Segment> const segs = LiveSegments(&live);
        if (segs.size() < Tune::kBaitMinStrands(_heroic))
            return;

        std::vector<Player*> const players = FightPlayers();
        std::vector<TuggerCandidate> candidates;
        for (Player* p : players)
        {
            TuggerCandidate c;
            c.bot = IsBotPlayer(p);
            BossMechanics::Role const role = BossMechanics::GetRoleProvider().Get(me, p);
            c.tank = role == BossMechanics::Role::Tank;
            c.healer = role == BossMechanics::Role::Healer;
            c.melee = BossMechanics::IsMeleeDamageDealer(p);
            c.held = Held(p);
            c.curseStacks = DungeonKit::Stacks(p, CurseSpell());
            candidates.push_back(c);
        }
        std::optional<std::size_t> const pick = PickTugger(candidates);
        if (!pick)
            return;
        Player* tugger = players[*pick];
        std::vector<Vec2> others;
        for (Player* p : players)
            if (p != tugger)
                others.push_back(DungeonKit::PlaneOf(p));
        std::optional<MeetPick> const meet = PickMeet(segs, others);
        if (!meet || meet->score < Tune::kMeetMinScore)
            return;

        RazorfenDownsKit::CarriedDropSpec spec;
        spec.radiusYd = Tune::kBaitRadiusYd;
        spec.carryMs = Tune::kBaitCarryMs;
        spec.room = TutenkashArena();
        spec.bounds = _bounds;
        spec.color = BossMechanics::Color::Yellow;
        spec.tag = TAG_BAIT;
        for (std::size_t k : meet->strands)
        {
            Strand const& s = _strands[live[k]];
            Vec2 const on = NearestOn(s.seg, meet->at);
            RazorfenDownsKit::PreferPoints(spec, { At(on, HeightAt(s.seg, s.aZ, s.bZ, on)) }, Tune::kMeetPreferYd,
                s.zone.id);
        }
        MechanicRef ref = RazorfenDownsKit::CarriedDrop(me, tugger, spec);
        if (!ref.IsValid())
            return;
        ref.NoTelegraph();
        _bait = ref.Handle();
        _baitCarrier = tugger->GetGUID();
        _baitUntil = _fightMs + Tune::kBaitCarryMs;
        ++_baits;
        Log("bait", Acore::StringFormat("tugger={} meet=({:.1f}, {:.1f}) score={} clear={:.1f} fallback={}",
            tugger->GetName(), meet->at.x, meet->at.y, meet->score, meet->clearance, meet->fallback ? 1 : 0));
    }

    void EndBait()
    {
        if (_bait)
            Mechanic::Cancel(me, _bait);
        _bait = MechanicHandle();
        _baitCarrier = ObjectGuid::Empty;
    }

    // RB-1: every aura, shape, unit and clock of a pull, in one place (reset, evade, death, a new pull).
    void Cleanup()
    {
        while (!_strands.empty())
            RemoveStrand(_strands.size() - 1, "cleanup");
        for (PendingPounce const& pp : _pounces)
            for (MechanicHandle const& h : { pp.zone, pp.tuggerZone })
                if (h)
                    Mechanic::Cancel(me, h);
        _pounces.clear();
        if (_spray && _spray->zone)
            Mechanic::Cancel(me, _spray->zone);
        _spray.reset();
        EndBait();
        _anchors.DespawnAll(me);        // W15: the set is swapped out before the first despawn
        _fiends.Clear();                // BossAI's summons own the adds (despawned by _Reset and _JustDied)
        _reavers.Clear();
        if (me->IsInWorld())
            for (auto const& ref : me->GetMap()->GetPlayers())
                if (Player* p = ref.GetSource())
                    for (uint32 spell : { uint32(SPELL_TUGGED), uint32(SPELL_TUG_SLOW), uint32(SPELL_TUG_ROOT),
                        uint32(SPELL_CURSE), uint32(SPELL_CURSE_H), uint32(SPELL_SPRAY_MARK),
                        uint32(SPELL_SPRAY_ROOT), uint32(SPELL_VIRULENT) })
                        p->RemoveAurasDueToSpell(spell);
        _lastPos.clear();
        _resumeAt.reset();
        _strandAt = 0;
        _sprayAt = 0;
        _feedAt = 0;
        _pollAt = 0;
        _baitPollAt = 0;
        _baitUntil = 0;
        _baitReadyAt = 0;
        _lastLandMs = 0;
        _strandsMade = 0;
        _frayed = 0;
        _tugs = 0;
        _landed = 0;
        _snapped = 0;
        _sprays = 0;
        _fiendsSummoned = 0;
        _reaversSummoned = 0;
        _spinStrands = 0;
        _baits = 0;
        _reaversDone = false;
        _ceilingLogged = false;
        _fiendCeilingLogged = false;
        _arena.Reset();
    }

    DungeonKit::ArenaGuard _arena;
    DungeonKit::Arena const _room;                  // his room, west of the gong (the strands' clip)
    BossMechanics::SpotBounds const _bounds;        // FloorBounds(SLOT_TUTENKASH): every shape's bot bounds
    RazorfenDownsShared::SummonSet _anchors;        // W15
    RazorfenDownsShared::SummonSet _fiends;
    RazorfenDownsShared::SummonSet _reavers;
    std::vector<Strand> _strands;                   // the oldest first
    std::deque<PendingPounce> _pounces;             // by landing time
    std::optional<PendingSpray> _spray;
    std::map<ObjectGuid, Vec2> _lastPos;            // each player's plane spot at the last touch poll
    MechanicHandle _bait;
    ObjectGuid _baitCarrier;
    std::optional<uint64> _resumeAt;
    uint64 _fightMs = 0;                            // ms since the pull: every timer of the fight
    uint64 _strandAt = 0;
    uint64 _sprayAt = 0;
    uint64 _feedAt = 0;
    uint64 _pollAt = 0;
    uint64 _baitPollAt = 0;
    uint64 _baitUntil = 0;
    uint64 _baitReadyAt = 0;
    uint64 _lastLandMs = 0;
    uint32 _strandsMade = 0;
    uint32 _frayed = 0;
    uint32 _tugs = 0;
    uint32 _landed = 0;
    uint32 _snapped = 0;
    uint32 _sprays = 0;
    uint32 _fiendsSummoned = 0;
    uint32 _reaversSummoned = 0;
    uint32 _spinStrands = 0;
    uint32 _baits = 0;
    bool _heroic = false;
    bool _reaversDone = false;
    bool _ceilingLogged = false;
    bool _fiendCeilingLogged = false;
};

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest rfd tutenkash <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    boss_tutenkash_rework* FindTutenkashAI(ChatHandler* handler)
    {
        Creature* boss = RazorfenDownsTest::FindBoss(handler, Tutenkash::kEntry);
        if (!boss)
            return nullptr;
        auto* ai = boss->IsAIEnabled ? dynamic_cast<boss_tutenkash_rework*>(boss->AI()) : nullptr;
        if (!ai)
            handler->SendErrorMessage("{}", "Tuten'kash is not running boss_tutenkash_rework (check the ScriptName).");
        return ai;
    }

    bool Fire(ChatHandler* handler, boss_tutenkash_rework::TestMechanic mechanic, char const* what)
    {
        boss_tutenkash_rework* ai = FindTutenkashAI(handler);
        if (!ai)
            return false;
        Player* gm = handler->GetSession() ? handler->GetSession()->GetPlayer() : nullptr;
        std::string const error = ai->TestFire(mechanic, gm);
        if (!error.empty())
        {
            handler->SendErrorMessage("{}", error);
            return false;
        }
        handler->PSendSysMessage("Tuten'kash: {} fired ({}).", what, ai->HeroicNumbers() ? "heroic numbers"
            : "normal numbers");
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return RazorfenDownsTest::ShowBossInfo(handler, Tutenkash::kEntry, SLOT_TUTENKASH);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_tutenkash_rework* ai = FindTutenkashAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("Tuten'kash: {}", ai->TestState());
        return true;
    }

    bool HandleStrand(ChatHandler* handler)
    {
        return Fire(handler, boss_tutenkash_rework::TestMechanic::Strand, "a strand (through a random player)");
    }

    bool HandleTug(ChatHandler* handler)
    {
        return Fire(handler, boss_tutenkash_rework::TestMechanic::Tug, "a tug on you (the Pounce lands in 2 s)");
    }

    bool HandleSpray(ChatHandler* handler)
    {
        return Fire(handler, boss_tutenkash_rework::TestMechanic::Spray, "Web Spray (the cone in 2 s, then the fan)");
    }

    bool HandleFeed(ChatHandler* handler)
    {
        return Fire(handler, boss_tutenkash_rework::TestMechanic::Feed, "the web feeding (Fiends at the strand ends)");
    }

    bool HandleReavers(ChatHandler* handler)
    {
        return Fire(handler, boss_tutenkash_rework::TestMechanic::Reavers, "the Reavers (as at 60%)");
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",    HandleInfo,    SEC_GAMEMASTER, Console::No },
            { "state",   HandleState,   SEC_GAMEMASTER, Console::No },
            { "strand",  HandleStrand,  SEC_GAMEMASTER, Console::No },
            { "tug",     HandleTug,     SEC_GAMEMASTER, Console::No },
            { "spray",   HandleSpray,   SEC_GAMEMASTER, Console::No },
            { "feed",    HandleFeed,    SEC_GAMEMASTER, Console::No },
            { "reavers", HandleReavers, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_tutenkash_rework()
{
    RegisterDungeonReworkCreatureAI(boss_tutenkash_rework, RazorfenDownsRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_tomb_fiend_rework, RazorfenDownsRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_tomb_reaver_rework, RazorfenDownsRework::kInstanceScriptName);
    RazorfenDownsTest::RegisterBoss(kKey, TestCommands());
}
