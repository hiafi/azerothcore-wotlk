/*
 * mod-dungeon-bosses, Razorfen Downs D3: Mordresh Fire Eye (7357), the Scourge's recruiter at a rally: his flock
 * stands and listens until his fire touches it; then it burns, attacks and bursts. Build spec
 * docs/dungeons/razorfen-downs-rework.md "Mordresh Fire Eye" (S:464-600, Build spec 578-600, rulings 14-17); handoff
 * section 3.5 D3 digest, 3.6, 3.8, 3.9 row 5, section 10 (section 7 #18, #30, #34, #35, #37, #40 A). Bound by
 * apps/dbc-tools source/npcs/razorfen_downs/mordresh_fire_eye.py; pure rules MordreshLogic.h
 * (tests/razorfen_downs_mordresh_fire_eye_test.cpp).
 *
 *   The Flock: twelve Faithful Skeletons (301979, passive, attackable) in four clusters of three, standing before the
 *       pull (summoned out of combat, back after a wipe). Any of his fire that touches one lights it: it becomes a
 *       Flaming Skeleton (301980, a new unit at full health, the On Fire look) that engages and attacks the nearest
 *       player. Every flock member lives in the one SummonSet `_flock` (rule 116, LS N23, B19).
 *   MO1 Fireball: every 8 s from 4 s, a 2.5 s kickable bar at a marked random player, tank included (heroic two
 *       marks); a carried 5 yd circle on each mark (RazorfenDownsKit::CarriedDrop, P3, tag 1101) whose drop avoids
 *       every unlit skeleton; at the landing the mark takes 15% / 25% Fire (a script hit), everyone else within 5 yd
 *       30% / 50% and Weakened (the circle), and every unlit skeleton within 5 yd of a mark is lit. A kick stops all.
 *   MO2 Fire Nova: every 20 s from 15 s, a sermon line, his step through flame (Blink's look) to the cluster with the
 *       most unlit skeletons, a 2 s bar that must land (Physical school: never locked by a Fireball kick, rule 124),
 *       a registry RunOut of 10 yd from him (tag 1102): 30% / 50% Fire and Weakened, and every unlit skeleton within
 *       10 yd is lit. His own copy of the nova; 12470 is never cast (section 7 #30).
 *   MO3 Bone Burst: a Flaming Skeleton that dies bursts 2 s later, a 5 yd circle on its corpse (tag 1104): 30% / 50%
 *       Fire and Weakened (an unlit one dies quietly). Heroic: the burst lights every unlit skeleton in it, and a
 *       Flaming Skeleton burns out (dies, so bursts) 12 s after it is lit.
 *   MO4 Rise, Brethren: every 30 s from 30 s, the pull yell, and the flock rises at the clusters' free slots: normal
 *       back to twelve, at most four; heroic the replacements plus two (no cap in the design; ceiling 30, logged).
 *   Bots: the registry's shapes; the interrupt list holds Fireball (normal 1, heroic 2); kill order the Flaming
 *       Skeletons (Who::Dps), then him; normal every unlit skeleton is ignored; heroic the ranged cull the cluster his
 *       next Nova picks (TargetEntry::ForUnit, Who::Ranged, below the Flaming) and the rest of the unlit are
 *       ignored; heroic the tank parks every lit skeleton on the park spot farthest from the unlit (Park(lit), tanks
 *       only, tag 1105, F44).
 *
 * He steps from his mound to the fight spot at the foot at the pull (kMordreshFoot). Every firing logs one INFO line
 * "razorfen-downs-build mordresh <mechanic> hp=<pct> t=<s> ..."; `.dbtest rfd mordresh info|state|fireball|nova|
 * rise|light|flock` fires one on demand.
 *
 * Mirrored stock code (AGENTS.md credit rule): none (the stock SmartAI rows of 7357, Fireball 12466, Fire Nova 12470
 * and the call for help, are dropped by the S0 rev and replaced here; the four stock lines are reused by group).
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitBarLatch.h"
#include "Map.h"
#include "MordreshLogic.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "RazorfenDownsKit.h"
#include "RazorfenDownsRework.h"
#include "RazorfenDownsShared.h"
#include "RazorfenDownsTestCommand.h"
#include "ScriptedCreature.h"
#include "SpellInfo.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "ThreatManager.h"
#include <array>
#include <cmath>
#include <map>
#include <optional>
#include <string>
#include <vector>

using namespace Acore::ChatCommands;
using namespace RazorfenDownsRework;
using namespace Mordresh;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;
using DungeonKit::IsHeroicMap;
using Mordresh::kKey;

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

    // The Fireball bar (kickable: the reward on normal, expected on heroic) and the Fire Nova bar (must land; rule 86:
    // the kit's latch for both).
    constexpr DungeonKit::BarSpec kFireballBar{ .spell = SPELL_MO_FIREBALL, .tag = TAG_MO_FIREBALL_BAR,
        .name = "fireball", .kickable = true };
    constexpr DungeonKit::BarSpec kNovaBar{ .spell = SPELL_MO_NOVA, .tag = TAG_MO_NOVA_BAR, .name = "fire-nova" };

    // A floor point for a slot: the vmap height under it, else the cluster's own z.
    Position FloorAt(WorldObject const* ref, Vec2 p, float zHint, float o)
    {
        float const z = ref->GetMapHeight(p.x, p.y, zHint + 3.f);
        bool const valid = z > INVALID_HEIGHT && std::fabs(z - zHint) < 4.f;
        return Position(p.x, p.y, valid ? z : zHint, o);
    }
}

struct boss_mordresh_fire_eye_rework : public BossAI
{
    explicit boss_mordresh_fire_eye_rework(Creature* creature)
        : BossAI(creature, SLOT_MORDRESH), _arena(ArenaFor(SLOT_MORDRESH), LeashOptions(kKey))
    {
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Encounter
    // ----------------------------------------------------------------------------------------------------------------
    void Reset() override
    {
        _Reset();
        Cleanup();
        DespawnFlock();
        _flockDue = me->IsAlive();      // the flock stands again on the next tick out of combat
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustEngagedWith(Unit* who) override
    {
        BossAI::JustEngagedWith(who);
        if (!me->IsEngaged())
            return;     // BossAI evaded

        Cleanup();      // a `.dbtest` firing out of combat may have left something behind (the flock stays)
        _fightMs = 0;
        _heroic = IsHeroicMap(me);
        if (_flockDue)
            RestoreFlock();
        BossMechanics::EncounterOptions options;
        options.bossStateId = SLOT_MORDRESH;
        Mechanic::BeginEncounter(me, options);
        _arena.Engage(me);
        StepTo(ToPosition(kMordreshFoot), "pull");      // he comes down from the mound to the foot
        _fireballDue = FireballAt(0);
        _novaDue = NovaAt(0);
        _riseDue = RiseAt(0);
        _descDirty = true;
        Describe();
        OnBossPull(me, kKey);
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        Cleanup();
        DespawnFlock();
        _flockDue = true;
        BossAI::EnterEvadeMode(why);
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustDied(Unit* killer) override
    {
        Talk(YELL_MO_DEATH);
        LogFiring(me, kKey, "death", uint32(_fightMs), Acore::StringFormat("fireballs={} kicked={} novas={} lit={} "
            "bursts={} burnouts={} risen={} flock={} killer={}", _fireballs, _bars.Kicks(), _novas, _litTotal,
            _burstsTotal, _burnOuts, _risenTotal, _flock.CountAlive(me), killer ? killer->GetName() : "none"));
        Cleanup();
        DespawnFlock();
        _flockDue = false;
        BossAI::JustDied(killer);
    }

    void JustSummoned(Creature* summon) override
    {
        uint32 const entry = summon->GetEntry();
        if (entry == NPC_MO_STALKER)
        {
            summon->SetReactState(REACT_PASSIVE);
            _stalkers.Add(summon);      // W15: never in BossAI's summon list
            return;
        }
        if (entry != NPC_FAITHFUL && entry != NPC_FLAMING)
        {
            BossAI::JustSummoned(summon);
            return;
        }
        // Rule 116: every flock member in the one set (Cleanup and DespawnFlock clear it); never zoned in by BossAI.
        _flock.Add(summon);
        Member& m = _members[summon->GetGUID()];
        m = Member();
        m.lit = entry == NPC_FLAMING;
        m.litAt = _fightMs;
        bool const heroic = IsHeroicMap(me);   // the flock stands before the pull too
        uint32 const health = m.lit ? Tune::kFlamingHealth(heroic) : Tune::kFaithfulHealth(heroic);
        if (heroic && summon->GetMaxHealth() != health)
        {
            summon->SetMaxHealth(health);   // until WP-H's heroic template carries it
            summon->SetFullHealth();
        }
        if (m.lit)
            summon->CastSpell(summon, SPELL_MO_ON_FIRE, true);
        else
        {
            summon->SetReactState(REACT_PASSIVE);
            summon->SetFacingTo(summon->GetAbsoluteAngle(kMordreshSpawn.x, kMordreshSpawn.y));
        }
        _descDirty = true;
    }

    void SummonedCreatureDespawn(Creature* summon) override
    {
        ObjectGuid const guid = summon->GetGUID();
        _stalkers.Remove(guid);
        if (_flock.Remove(guid))
        {
            _members.erase(guid);
            CancelPark(guid);
            _descDirty = true;
        }
        BossAI::SummonedCreatureDespawn(summon);
    }

    void SummonedCreatureDies(Creature* summon, Unit* killer) override
    {
        BossAI::SummonedCreatureDies(summon, killer);
        ObjectGuid const guid = summon->GetGUID();
        auto const it = _members.find(guid);
        if (it == _members.end())
            return;
        bool const lit = it->second.lit;
        _members.erase(it);
        _flock.Remove(guid);
        CancelPark(guid);
        _descDirty = true;
        if (!lit)
            return;     // an unlit skeleton dies quietly
        Burst(summon->GetPosition(), killer == summon ? "burnout" : "killed");
        summon->DespawnOrUnsummon(Ms(Tune::kBurstWarnMs + 1000));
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
        RazorfenDownsRework::NoAssist(me);      // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (_flockDue && !me->IsInCombat() && me->IsInWorld() && !me->IsInEvadeMode() && me->IsAlive())
            RestoreFlock();
        if (!UpdateVictim())
            return;
        _fightMs += diff;
        if (!_arena.Update(me, diff))
            return;     // off the arena, or nobody on it for 10 s: evading

        if (auto r = _bars.Check(me))     // every tick, before any gate (rule 86, W14)
            OnBarEnded(*r);

        _tickMs += diff;
        if (_tickMs >= Tune::kTickMs)
        {
            _tickMs = 0;
            Tick();
        }
        UpdateBursts();
        if (_fightMs >= _riseDue)
            Rise();

        if (_bars.Busy(me))
            return;     // he stands still for a bar
        if (_fightMs >= _novaDue)
            StartNova();
        else if (_fightMs >= _fireballDue)
            StartFireball();
        if (!_bars.Busy(me))
            DoMeleeAttackIfReady();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The flock
    // ----------------------------------------------------------------------------------------------------------------

    // Twelve unlit at the inner slots (out of combat: before the pull and after a wipe).
    void RestoreFlock()
    {
        _flockDue = false;
        if (SlotState(instance, SLOT_MORDRESH) == DungeonKit::State::Done)
            return;
        DespawnFlock();
        uint32 raised = 0;
        for (std::size_t c = 0; c < kClusters; ++c)
            for (uint32 s = 0; s < kInnerSlots; ++s)
                raised += RaiseAt(c, s, false) ? 1 : 0;
        Log("flock", Acore::StringFormat("raised={} of={}", raised, Tune::kFlockSize));
    }

    Creature* RaiseAt(std::size_t cluster, uint32 slot, bool look)
    {
        Point3 const& c = kClusterCenters[cluster];
        Position const at = FloorAt(me, SlotPoint(cluster, slot), c.z, 0.f);
        Creature* s = me->SummonCreature(NPC_FAITHFUL, at, TEMPSUMMON_MANUAL_DESPAWN);
        if (!s)
            return nullptr;
        auto const it = _members.find(s->GetGUID());
        if (it != _members.end())
        {
            it->second.cluster = int32(cluster);
            it->second.slot = slot;
        }
        if (look)
            s->CastSpell(s, SPELL_MO_RISE, true);
        return s;
    }

    void DespawnFlock()
    {
        _flock.DespawnAll(me);      // W15: the set is swapped out before the first despawn
        _members.clear();
        CancelParks();
    }

    std::vector<Creature*> Unlit() const
    {
        std::vector<Creature*> out;
        for (Creature* c : _flock.Alive(me))
            if (c->GetEntry() == NPC_FAITHFUL)
                out.push_back(c);
        return out;
    }

    std::vector<Creature*> Lit() const
    {
        std::vector<Creature*> out;
        for (Creature* c : _flock.Alive(me))
            if (c->GetEntry() == NPC_FLAMING)
                out.push_back(c);
        return out;
    }

    std::array<uint32, kClusters> UnlitPerCluster() const
    {
        std::array<uint32, kClusters> counts{};
        for (Creature* c : Unlit())
        {
            auto const it = _members.find(c->GetGUID());
            if (it != _members.end() && it->second.cluster >= 0 && std::size_t(it->second.cluster) < kClusters)
                ++counts[std::size_t(it->second.cluster)];
        }
        return counts;
    }

    // Lights every unlit skeleton within `r` of `at` (2D, the room's height band). Returns how many.
    uint32 LightWithin(Position const& at, float r, char const* why)
    {
        uint32 lit = 0;
        for (Creature* s : Unlit())
            if (s->GetExactDist2d(at.GetPositionX(), at.GetPositionY()) <= r
                && std::fabs(s->GetPositionZ() - at.GetPositionZ()) <= 8.f && Light(s, lit == 0))
                ++lit;
        if (lit)
            Log("lit", Acore::StringFormat("by={} n={} at=({:.1f}, {:.1f}) unlit={} lit={}", why, lit,
                at.GetPositionX(), at.GetPositionY(), Unlit().size(), Lit().size()));
        return lit;
    }

    // A Faithful becomes a Flaming Skeleton at full health where it stands and attacks the nearest player.
    bool Light(Creature* faithful, bool emote)
    {
        Position const at = faithful->GetPosition();
        faithful->DespawnOrUnsummon();
        Creature* f = me->SummonCreature(NPC_FLAMING, at, TEMPSUMMON_MANUAL_DESPAWN);
        if (!f)
            return false;
        ++_litTotal;
        if (emote && f->IsAIEnabled)
            f->AI()->Talk(EMOTE_FS_LIT);
        if (me->IsEngaged() && f->IsAIEnabled)
        {
            CreatureAI::DoZoneInCombat(f, Tune::kLitEngageYd);
            if (Player* nearest = NearestPlayer(f))
            {
                f->GetThreatMgr().AddThreat(nearest, 100.f);
                f->AI()->AttackStart(nearest);
            }
        }
        return true;
    }

    Player* NearestPlayer(Creature* from) const
    {
        Player* best = nullptr;
        for (MapReference const& ref : me->GetMap()->GetPlayers())
        {
            Player* p = ref.GetSource();
            if (!CountsAsPlayer(p) || !from->IsValidAttackTarget(p) || !_arenaRoom.Contains(DungeonKit::PlaneOf(p),
                p->GetPositionZ()))
                continue;
            if (!best || from->GetExactDist2d(p) < from->GetExactDist2d(best))
                best = p;
        }
        return best;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // MO1 Fireball
    // ----------------------------------------------------------------------------------------------------------------
    bool StartFireball()
    {
        if (FireballWaitsForNova(_fightMs, _novaDue))
        {
            _fireballDue = _novaDue + Tune::kNovaCastMs + 250;
            return false;
        }
        std::vector<Player*> const players = FightPlayers();
        std::vector<Player*> const marks = DungeonKit::PickPlayers(me, RandomPlayerRule(),
            FireballMarks(_heroic, uint32(players.size())));
        if (marks.empty())
        {
            _fireballDue = _fightMs + Tune::kFireballEveryMs;
            Log("fireball-none", "nobody to mark");
            return false;
        }
        DungeonKit::BarStart const start = _bars.Start(me, marks.front(), kFireballBar);
        if (start != DungeonKit::BarStart::Started)
        {
            _fireballDue = _fightMs + DungeonKit::BarLatch::RetryMs(kFireballBar);
            return false;
        }
        _fireballDue = _fightMs + Tune::kFireballEveryMs;
        ++_fireballs;
        CancelFireball();
        RazorfenDownsKit::CarriedDropSpec spec;
        spec.radiusYd = Tune::kFireballRadiusYd;
        spec.carryMs = Tune::kFireballCastMs;
        spec.room = _arenaRoom;
        spec.away = true;
        spec.bounds = FloorBounds(SLOT_MORDRESH);
        spec.tag = TAG_MO_FIREBALL;
        std::vector<Unit*> unlit;
        for (Creature* s : Unlit())
            unlit.push_back(s);
        RazorfenDownsKit::AvoidUnits(spec, unlit, Tune::kFireballAvoidYd);
        float const pct = Tune::kSplashPct(_heroic);
        std::string names;
        for (Player* p : marks)
        {
            me->CastSpell(p, SPELL_MO_FIREBALL_MARK, true);
            _marked.push_back(p->GetGUID());
            MechanicRef ref = RazorfenDownsKit::CarriedDrop(me, p, spec);
            if (ref.IsValid())
            {
                ref.Damage(pct).TankDamage(pct).Spell(SPELL_MO_SPLASH).Weakened();
                _splashes.push_back(ref.Handle());
            }
            names += Acore::StringFormat("{}{}{}", names.empty() ? "" : ",", p->GetName(),
                p == me->GetVictim() ? "(tank)" : "");
        }
        Log("fireball", Acore::StringFormat("n={} marks={} splash={:.0f} own={:.0f} avoid={} circles={} tag={}",
            _fireballs, names, pct, Tune::kFireballTargetPct(_heroic), unlit.size(), _splashes.size(),
            uint32(TAG_MO_FIREBALL)));
        return true;
    }

    // The landing: each mark takes the own hit and lights the unlit within 5 yd (the splash is the registry's).
    void LandFireball()
    {
        _splashes.clear();      // resolved at their own timer
        uint32 hits = 0;
        uint32 lit = 0;
        for (ObjectGuid const& guid : _marked)
        {
            Player* p = ObjectAccessor::GetPlayer(*me, guid);
            if (!p)
                continue;
            p->RemoveAurasDueToSpell(SPELL_MO_FIREBALL_MARK);
            if (!CountsAsPlayer(p) || !p->IsInMap(me))
                continue;
            int32 const amount = int32(DungeonKit::RefFlatOn(me, p, Tune::kFireballTargetPct(_heroic)));
            me->CastCustomSpell(p, SPELL_MO_FIREBALL_HIT, &amount, nullptr, nullptr, true);
            ++hits;
            lit += LightWithin(p->GetPosition(), Tune::kFireballRadiusYd, "fireball");
        }
        _marked.clear();
        Log("fireball-land", Acore::StringFormat("hits={} lit={}", hits, lit));
    }

    void CancelFireball()
    {
        for (MechanicHandle const& h : _splashes)
            if (h)
                Mechanic::Cancel(me, h);
        _splashes.clear();
        for (ObjectGuid const& guid : _marked)
            if (Player* p = ObjectAccessor::GetPlayer(*me, guid))
                p->RemoveAurasDueToSpell(SPELL_MO_FIREBALL_MARK);
        _marked.clear();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // MO2 Fire Nova
    // ----------------------------------------------------------------------------------------------------------------
    bool StartNova()
    {
        _novaDue = NovaAt(++_novaK);
        std::optional<std::size_t> const cluster = NovaCluster(UnlitPerCluster(), DungeonKit::PlaneOf(me));
        Talk(uint8(SAY_MO_SERMON_1 + (_novaK - 1) % kSermonLines));
        if (cluster)
            StepTo(ToPosition(kClusterCenters[*cluster]), "nova");
        if (_bars.Start(me, nullptr, kNovaBar) != DungeonKit::BarStart::Started)
        {
            Log("nova-skipped", "the bar could not start");
            return false;
        }
        ++_novas;
        CancelNova();
        GuidSet everyone;
        for (Player* p : FightPlayers())
            everyone.insert(p->GetGUID());
        float const pct = Tune::kNovaPct(_heroic);
        if (!everyone.empty())
        {
            MechanicRef ref = Mechanic::RunOut(me, nullptr, Tune::kNovaRadiusYd, Ms(Tune::kNovaCastMs));
            if (ref.IsValid())
            {
                ref.Targets(everyone).From(BossMechanics::MeasuredFrom::Owner).Damage(pct).TankDamage(pct)
                    .Spell(SPELL_MO_NOVA_HIT).Weakened().Within(FloorBounds(SLOT_MORDRESH)).Tag(TAG_MO_NOVA);
                _nova = ref.Handle();
            }
        }
        std::array<uint32, kClusters> const counts = UnlitPerCluster();
        Log("nova", Acore::StringFormat("n={} cluster={} unlit={}/{}/{}/{} pct={:.0f} runout={} tag={}", _novas,
            cluster ? char('A' + *cluster) : '-', counts[0], counts[1], counts[2], counts[3], pct, _nova ? 1 : 0,
            uint32(TAG_MO_NOVA)));
        return true;
    }

    void CancelNova()
    {
        if (_nova)
            Mechanic::Cancel(me, _nova);
        _nova = MechanicHandle();
    }

    // His step through flame: Blink's look where he leaves and where he lands.
    void StepTo(Position const& to, char const* why)
    {
        Position const at = FloorAt(me, { to.GetPositionX(), to.GetPositionY() }, to.GetPositionZ(),
            me->GetOrientation());
        me->CastSpell(me, SPELL_MO_STEP, true);
        me->NearTeleportTo(at.GetPositionX(), at.GetPositionY(), at.GetPositionZ(), me->GetOrientation());
        me->CastSpell(me, SPELL_MO_STEP, true);
        Log("step", Acore::StringFormat("why={} to=({:.1f}, {:.1f}, {:.1f})", why, at.GetPositionX(),
            at.GetPositionY(), at.GetPositionZ()));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The bars
    // ----------------------------------------------------------------------------------------------------------------
    void OnBarEnded(DungeonKit::BarResult const& r)
    {
        if (r.tag == TAG_MO_FIREBALL_BAR)
        {
            if (r.Landed())
            {
                LandFireball();
                return;
            }
            CancelFireball();
            Log(r.CountsAsKick() ? "fireball-kicked" : "fireball-lost", Acore::StringFormat("end={} kicks={}",
                uint32(r.end), _bars.Kicks()));
            return;
        }
        if (r.tag == TAG_MO_NOVA_BAR)
        {
            if (r.Landed())
            {
                uint32 const lit = LightWithin(me->GetPosition(), Tune::kNovaRadiusYd, "nova");
                Log("nova-land", Acore::StringFormat("lit={}", lit));
                _nova = MechanicHandle();       // resolved at its own timer
                return;
            }
            CancelNova();
            Log("nova-lost", Acore::StringFormat("end={}", uint32(r.end)));
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // MO3 Bone Burst
    // ----------------------------------------------------------------------------------------------------------------
    void Burst(Position const& at, char const* why)
    {
        Pending b;
        b.at = at;
        b.due = _fightMs + Tune::kBurstWarnMs;
        float const pct = Tune::kBurstPct(_heroic);
        MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(at), Tune::kBurstRadiusYd,
            Ms(Tune::kBurstWarnMs));
        if (ref.IsValid())
        {
            ref.Damage(pct).TankDamage(pct).Spell(SPELL_MO_BURST_HIT).Weakened().Within(FloorBounds(SLOT_MORDRESH))
                .Tag(TAG_MO_BURST);
            b.zone = ref.Handle();
        }
        if (Creature* stalker = me->SummonCreature(NPC_MO_STALKER, at, TEMPSUMMON_TIMED_DESPAWN,
            Tune::kBurstStalkerMs))
            b.stalker = stalker->GetGUID();
        _bursts.push_back(b);
        ++_burstsTotal;
        Log("bone-burst", Acore::StringFormat("why={} at=({:.1f}, {:.1f}) pct={:.0f} zone={} tag={}", why,
            at.GetPositionX(), at.GetPositionY(), pct, b.zone ? 1 : 0, uint32(TAG_MO_BURST)));
    }

    void UpdateBursts()
    {
        if (_bursts.empty())
            return;
        std::vector<Pending> due;
        for (auto it = _bursts.begin(); it != _bursts.end();)
        {
            if (_fightMs >= it->due)
            {
                due.push_back(*it);
                it = _bursts.erase(it);
            }
            else
                ++it;
        }
        for (Pending const& b : due)
        {
            if (Creature* stalker = ObjectAccessor::GetCreature(*me, b.stalker))
                stalker->CastSpell(stalker, SPELL_MO_BURST_LOOK, true);
            if (_heroic)
                LightWithin(b.at, Tune::kBurstRadiusYd, "burst");
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // MO4 Rise, Brethren
    // ----------------------------------------------------------------------------------------------------------------
    uint32 Rise()
    {
        uint32 const index = _riseK++;
        _riseDue = RiseAt(_riseK);
        uint32 const alive = _flock.CountAlive(me);
        bool capped = false;
        uint32 const want = RiseCount(_heroic, alive, index, &capped);
        if (capped && !_ceilingLogged)
        {
            _ceilingLogged = true;
            Log("rise-ceiling", Acore::StringFormat("want={} ceiling={} (rule 48: a technical ceiling)",
                HeroicFlockTarget(index), Tune::kFlockCeiling));
        }
        Talk(YELL_MO_RISE);
        SlotMap taken{};
        for (Creature* s : Unlit())
        {
            auto const it = _members.find(s->GetGUID());
            if (it != _members.end() && it->second.cluster >= 0 && it->second.slot < kSlotsPerCluster)
                taken[std::size_t(it->second.cluster)][it->second.slot] = true;
        }
        uint32 raised = 0;
        for (uint32 i = 0; i < want; ++i)
        {
            std::optional<SlotPick> const pick = PickSlot(taken);
            if (!pick)
                break;
            taken[pick->cluster][pick->slot] = true;
            if (RaiseAt(pick->cluster, pick->slot, true))
                ++raised;
        }
        _risenTotal += raised;
        Log("rise", Acore::StringFormat("n={} alive={} want={} raised={} flock={}", _riseK, alive, want, raised,
            _flock.CountAlive(me)));
        return raised;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The 1 s tick: heroic burn-outs, the heroic park, the descriptor
    // ----------------------------------------------------------------------------------------------------------------
    void Tick()
    {
        if (_heroic)
        {
            for (Creature* f : Lit())
            {
                auto const it = _members.find(f->GetGUID());
                if (it != _members.end() && BurnedOut(_fightMs, it->second.litAt))
                {
                    ++_burnOuts;
                    f->KillSelf();      // SummonedCreatureDies: the burst
                }
            }
            UpdatePark();
        }
        if (_descDirty)
            Describe();
    }

    // Heroic (F44): every lit skeleton gets a tanks-only Park circle on the spot farthest from the unlit.
    void UpdatePark()
    {
        std::vector<Vec2> unlit;
        for (Creature* s : Unlit())
            unlit.push_back(DungeonKit::PlaneOf(s));
        std::size_t const spot = ParkSpot(unlit, _parkSpot);
        if (_parkSpot && *_parkSpot != spot)
        {
            CancelParks();
            Log("park-moved", Acore::StringFormat("spot={}", spot));
        }
        _parkSpot = spot;
        BossMechanics::Eligibility tankOnly;
        tankOnly.roles = BossMechanics::Role::Tank;
        for (Creature* f : Lit())
        {
            if (_parks.count(f->GetGUID()))
                continue;
            MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(ToPosition(kParkSpots[spot])),
                Tune::kParkRadiusYd, Ms(Tune::kParkLifeMs));
            if (!ref.IsValid())
                continue;
            ref.Park(f).NoTelegraph().Eligible(tankOnly).Within(FloorBounds(SLOT_MORDRESH)).Tag(TAG_MO_PARK);
            _parks[f->GetGUID()] = ref.Handle();
        }
    }

    void CancelPark(ObjectGuid const& guid)
    {
        auto const it = _parks.find(guid);
        if (it == _parks.end())
            return;
        if (it->second)
            Mechanic::Cancel(me, it->second);
        _parks.erase(it);
    }

    void CancelParks()
    {
        std::map<ObjectGuid, MechanicHandle> parks;
        parks.swap(_parks);
        for (auto const& [guid, h] : parks)
            if (h)
                Mechanic::Cancel(me, h);
        _parkSpot.reset();
    }

    // The bots: Fireball is the kick (normal a reward, heroic expected); the Flaming Skeletons die first; normal the
    // unlit are left alone; heroic the ranged cull the cluster his next Nova picks (after the Flaming) and leave the
    // rest.
    void Describe()
    {
        _descDirty = false;
        if (!me->IsEngaged())
            return;
        BossMechanics::Descriptor d;
        d.interrupts.emplace_back(NPC_MORDRESH, SPELL_MO_FIREBALL, uint8(_heroic ? 2 : 1));
        d.targets.emplace_back(NPC_FLAMING, int8(3), BossMechanics::Who::Dps);
        if (!_heroic)
            d.ignores.emplace_back(NPC_FAITHFUL);
        else
        {
            std::optional<std::size_t> const next = NovaCluster(UnlitPerCluster(), DungeonKit::PlaneOf(me));
            for (Creature* s : Unlit())
            {
                auto const it = _members.find(s->GetGUID());
                bool const cull = next && it != _members.end() && it->second.cluster == int32(*next);
                if (cull)
                    // Priority 2, below the Flaming Skeletons' 3: they die first for everyone (user #29 B).
                    d.targets.push_back(BossMechanics::TargetEntry::ForUnit(s->GetGUID().GetRawValue(), int8(2),
                        BossMechanics::Who::Ranged));
                else
                    d.ignores.push_back(BossMechanics::IgnoreEntry::ForUnit(s->GetGUID().GetRawValue()));
            }
        }
        Mechanic::Describe(me, std::move(d));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // `.dbtest rfd mordresh` entry points
    // ----------------------------------------------------------------------------------------------------------------
    enum class TestMechanic : uint8
    {
        Fireball,
        Nova,
        Rise,
        Light,
        Flock,
    };

    std::string TestFire(TestMechanic mechanic)
    {
        if (mechanic == TestMechanic::Flock)
        {
            if (me->IsEngaged())
                return "Mordresh is in combat (the flock stands again after a wipe).";
            RestoreFlock();
            return {};
        }
        if (!me->IsEngaged())
            return "Mordresh must be in combat.";
        switch (mechanic)
        {
            case TestMechanic::Fireball:
                if (_bars.Busy(me))
                    return "A bar is already up.";
                _novaDue = std::max<uint64>(_novaDue, _fightMs + Tune::kFireballClearMs + 1);
                if (!StartFireball())
                    return "The bar could not start (busy, locked or nobody to mark).";
                break;
            case TestMechanic::Nova:
                if (_bars.Busy(me))
                    return "A bar is already up.";
                if (!StartNova())
                    return "The bar could not start.";
                break;
            case TestMechanic::Rise:
                Rise();
                break;
            case TestMechanic::Light:
            {
                std::vector<Creature*> const unlit = Unlit();
                if (unlit.empty())
                    return "No unlit skeleton stands.";
                Light(unlit.front(), true);
                break;
            }
            default:
                break;
        }
        return {};
    }

    bool HeroicNumbers() const { return _heroic; }

    std::string TestState() const
    {
        auto due = [this](uint64 t)
        {
            return t > _fightMs ? double(t - _fightMs) / 1000.0 : 0.0;
        };
        std::array<uint32, kClusters> const counts = UnlitPerCluster();
        return Acore::StringFormat("t={}s heroic={} hp={:.1f} unlit={}/{}/{}/{} lit={} flock={} next-fireball={:.1f}s "
            "next-nova={:.1f}s next-rise={:.1f}s bar={} marks={} bursts={} parks={} park-spot={} fireballs={} "
            "kicked={} novas={} lit-total={} bursts-total={} burnouts={} risen={}", _fightMs / 1000, _heroic ? 1 : 0,
            me->GetHealthPct(), counts[0], counts[1], counts[2], counts[3], Lit().size(), _flock.CountAlive(me),
            due(_fireballDue), due(_novaDue), due(_riseDue), _bars.Name(), _marked.size(), _bursts.size(),
            _parks.size(), _parkSpot ? int32(*_parkSpot) : -1, _fireballs, _bars.Kicks(), _novas, _litTotal,
            _burstsTotal, _burnOuts, _risenTotal);
    }

private:
    struct Member
    {
        bool lit = false;
        int32 cluster = -1;         // the unlit's cluster (a lit one stands in none)
        uint32 slot = 0;
        uint64 litAt = 0;
    };

    struct Pending
    {
        Position at;
        uint64 due = 0;
        MechanicHandle zone;
        ObjectGuid stalker;
    };

    static Position ToPosition(Point3 const& p)
    {
        return Position(p.x, p.y, p.z, p.o);
    }

    void Log(char const* what, std::string const& detail) const
    {
        LogFiring(me, kKey, what, uint32(_fightMs), detail);
    }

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

    // RB-1: every aura, shape, helper, latch and clock of a pull, in one place (reset, evade, death, a new pull). The
    // unlit flock stays (DespawnFlock is the wipe's and the death's); a lit skeleton never outlives its pull.
    void Cleanup()
    {
        CancelFireball();
        CancelNova();
        CancelParks();
        for (Pending const& b : _bursts)
            if (b.zone)
                Mechanic::Cancel(me, b.zone);
        _bursts.clear();
        if (me->IsAlive())
            _bars.Cancel(me);
        _bars.Reset();
        _stalkers.DespawnAll(me);
        for (Creature* f : Lit())
            f->DespawnOrUnsummon();
        _fireballDue = 0;
        _novaDue = 0;
        _riseDue = 0;
        _novaK = 0;
        _riseK = 0;
        _tickMs = 0;
        _fireballs = 0;
        _novas = 0;
        _litTotal = 0;
        _burstsTotal = 0;
        _burnOuts = 0;
        _risenTotal = 0;
        _ceilingLogged = false;
        _descDirty = false;
        _arena.Reset();
    }

    DungeonKit::ArenaGuard _arena;
    RazorfenDownsRework::Arena const _arenaRoom = ArenaFor(SLOT_MORDRESH);
    RazorfenDownsShared::SummonSet _flock;          // rule 116: every Faithful and Flaming Skeleton (W15)
    RazorfenDownsShared::SummonSet _stalkers;       // the Bone Burst look stalkers (W15)
    std::map<ObjectGuid, Member> _members;
    DungeonKit::BarLatch _bars{ kLogDungeon, kKey };
    std::vector<MechanicHandle> _splashes;
    std::vector<ObjectGuid> _marked;
    MechanicHandle _nova;
    std::vector<Pending> _bursts;
    std::map<ObjectGuid, MechanicHandle> _parks;
    std::optional<std::size_t> _parkSpot;
    uint64 _fightMs = 0;                            // ms since the pull: every timer of the fight
    uint64 _fireballDue = 0;
    uint64 _novaDue = 0;
    uint64 _riseDue = 0;
    uint32 _novaK = 0;
    uint32 _riseK = 0;
    uint32 _tickMs = 0;
    uint32 _fireballs = 0;
    uint32 _novas = 0;
    uint32 _litTotal = 0;
    uint32 _burstsTotal = 0;
    uint32 _burnOuts = 0;
    uint32 _risenTotal = 0;
    bool _heroic = false;
    bool _flockDue = true;
    bool _ceilingLogged = false;
    bool _descDirty = false;
};

// ---------------------------------------------------------------------------------------------------------------------
// 301979 Faithful Skeleton: stands and listens (passive; it can be killed where it stands, rule 29 every tick).
// ---------------------------------------------------------------------------------------------------------------------
struct npc_rfd_faithful_skeleton_rework : public ScriptedAI
{
    explicit npc_rfd_faithful_skeleton_rework(Creature* creature) : ScriptedAI(creature)
    {
    }

    void Reset() override
    {
        me->SetReactState(REACT_PASSIVE);
    }

    void AttackStart(Unit* /*who*/) override { }
    void MoveInLineOfSight(Unit* /*who*/) override { }

    void UpdateAI(uint32 /*diff*/) override
    {
        RazorfenDownsRework::NoAssist(me);      // rule 29: every boss add, every tick
    }
};

// ---------------------------------------------------------------------------------------------------------------------
// 301980 Flaming Skeleton: attacks the nearest player (Mordresh engages it), then its threat; it never walks home
// (Mordresh's cleanup despawns it at the end of the pull).
// ---------------------------------------------------------------------------------------------------------------------
struct npc_rfd_flaming_skeleton_rework : public ScriptedAI
{
    explicit npc_rfd_flaming_skeleton_rework(Creature* creature) : ScriptedAI(creature)
    {
    }

    void EnterEvadeMode(EvadeReason /*why*/) override { }

    void UpdateAI(uint32 /*diff*/) override
    {
        RazorfenDownsRework::NoAssist(me);      // rule 29: every boss add, every tick
        if (!UpdateVictim())
            return;
        DoMeleeAttackIfReady();
    }
};

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest rfd mordresh <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    boss_mordresh_fire_eye_rework* FindMordreshAI(ChatHandler* handler)
    {
        Creature* boss = RazorfenDownsTest::FindBoss(handler, Mordresh::kEntry);
        if (!boss)
            return nullptr;
        auto* ai = boss->IsAIEnabled ? dynamic_cast<boss_mordresh_fire_eye_rework*>(boss->AI()) : nullptr;
        if (!ai)
            handler->SendErrorMessage("{}",
                "Mordresh Fire Eye is not running boss_mordresh_fire_eye_rework (check the ScriptName).");
        return ai;
    }

    bool Fire(ChatHandler* handler, boss_mordresh_fire_eye_rework::TestMechanic mechanic, char const* what)
    {
        boss_mordresh_fire_eye_rework* ai = FindMordreshAI(handler);
        if (!ai)
            return false;
        std::string const error = ai->TestFire(mechanic);
        if (!error.empty())
        {
            handler->SendErrorMessage("{}", error);
            return false;
        }
        handler->PSendSysMessage("Mordresh Fire Eye: {} fired ({}).", what, ai->HeroicNumbers() ? "heroic numbers"
            : "normal numbers");
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return RazorfenDownsTest::ShowBossInfo(handler, Mordresh::kEntry, SLOT_MORDRESH);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_mordresh_fire_eye_rework* ai = FindMordreshAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("Mordresh Fire Eye: {}", ai->TestState());
        return true;
    }

    bool HandleFireball(ChatHandler* handler)
    {
        return Fire(handler, boss_mordresh_fire_eye_rework::TestMechanic::Fireball,
            "Fireball (MO1: the bar now, marks and their carried splashes)");
    }

    bool HandleNova(ChatHandler* handler)
    {
        return Fire(handler, boss_mordresh_fire_eye_rework::TestMechanic::Nova,
            "Fire Nova (MO2: the sermon, his step to the largest unlit cluster, the bar)");
    }

    bool HandleRise(ChatHandler* handler)
    {
        return Fire(handler, boss_mordresh_fire_eye_rework::TestMechanic::Rise, "Rise, Brethren (MO4)");
    }

    bool HandleLight(ChatHandler* handler)
    {
        return Fire(handler, boss_mordresh_fire_eye_rework::TestMechanic::Light, "one skeleton lit");
    }

    bool HandleFlock(ChatHandler* handler)
    {
        return Fire(handler, boss_mordresh_fire_eye_rework::TestMechanic::Flock,
            "the flock (twelve unlit, out of combat only)");
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",     HandleInfo,     SEC_GAMEMASTER, Console::No },
            { "state",    HandleState,    SEC_GAMEMASTER, Console::No },
            { "fireball", HandleFireball, SEC_GAMEMASTER, Console::No },
            { "nova",     HandleNova,     SEC_GAMEMASTER, Console::No },
            { "rise",     HandleRise,     SEC_GAMEMASTER, Console::No },
            { "light",    HandleLight,    SEC_GAMEMASTER, Console::No },
            { "flock",    HandleFlock,    SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_mordresh_fire_eye_rework()
{
    RegisterDungeonReworkCreatureAI(boss_mordresh_fire_eye_rework, RazorfenDownsRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_rfd_faithful_skeleton_rework, RazorfenDownsRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_rfd_flaming_skeleton_rework, RazorfenDownsRework::kInstanceScriptName);
    RazorfenDownsTest::RegisterBoss(kKey, TestCommands());
}
