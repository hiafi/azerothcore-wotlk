/*
 * mod-dungeon-bosses, Wailing Caverns D8: Verdan the Everliving (5775), "the Slow Giant who grows" (rulings 49-53),
 * section 2's end boss. Build spec docs/dungeons/wailing-caverns-rework.md "Verdan the Everliving" (S:1417-1577,
 * Build spec 1550-1570); handoff section 3.5 D8 digest, 3.6, 3.8 (the island), 3.9 row 8, section 7 #10 A, #23 A,
 * #28 A, #29 A and section 10. Bound by apps/dbc-tools source/npcs/wailing_caverns/verdan_the_everliving.py (S0's
 * binding: SmartAI off, the S0 rev drops his stock row 0, Grasping Vines 8142). Pure rules: VerdanLogic.h.
 *
 *   Swing       a 3 s swing (set by the script), about 12% (heroic 25%) of the tank row; every second attack a blow.
 *   Slam        he stops, raises both arms for 2 s (the emote, his facing locked on the tank), then a 90 degree cone
 *               10 yd + 1 a stack: 40% (heroic 60% + 10% a stack) and Weakened, the tank included.
 *   Earthshaker every third Slam instead: fists up 2.5 s, then 8 yd + 1 a stack round him, the same hit.
 *   The shake  each Slam and Earthshaker: 4% to everyone on his floor, plus 25% of that a stack.
 *   Vines      at 6 s, then every 12 s: a 4 yd circle under 2 (heroic 3) random players, the tank included, 2 s:
 *               20% (heroic 50%), Weakened, a 2 s root (Magic) and a stack of Overgrowth for each player caught.
 *   Overgrowth normal: a stack every 20 s and one a catch, cap 8. Each stack: 1 yd more reach, a larger Verdan.
 *   Lumbering  60% of a player's run; his target out of his reach 4 s is dragged to his feet (+1, heroic +2).
 *   Heroic     every circle leaves a Living Vine (301805; immune to players): +1 as it takes root, +1 every 10 s it
 *               lives; no cap, no time stacks. Prune: a Slam or Earthshaker cuts every vine under it, -1 each and
 *               -1 more when it cuts any. The tank aims the locked cone (BM frontalAims on the Living Vines; the
 *               first Slam, 5 s in, lands before the first vine and teaches the bots the cone); the scripted tank
 *               Spot is the fallback (`.dbtest wailing verdan aim spot`). The players about to be named are marked
 *               3 s ahead with a Spot inside his reach in front of him (designer question 1).
 *   Serpentis  68.6 yd away (s7 #23 A): no kill order; while his slot is not DONE the reach holds at 38 yd (logged).
 *
 * Boss data: no interrupt, dispel or kill order lists (the spec); heroic: the vines ignored and aimed at. Every
 * firing logs one INFO line "wailing-caverns-build verdan <mechanic> ... hp=<pct> t=<s>"; `.dbtest wailing verdan
 * info|state|slam|earthshaker|vines|grow|drag|vine|aim` fires one on demand.
 *
 * Mirrored stock code (AGENTS.md credit rule): none (the stock fight was one SmartAI row). The facing hold follows
 * Dire Maul's Mol'dar (this repo); the drag follows Tendris's Entangle pull (this repo).
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitFields.h"
#include "InstanceScript.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "ScriptedCreature.h"
#include "SpellInfo.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "ThreatManager.h"
#include "VerdanLogic.h"
#include "WailingCavernsKit.h"
#include "WailingCavernsRework.h"
#include "WailingCavernsTestCommand.h"
#include <algorithm>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

using namespace Acore::ChatCommands;
using namespace WailingCavernsRework;
using namespace WailingCavernsVerdan;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;
using DungeonKit::IsHeroicMap;

namespace
{
    char constexpr kKey[] = "verdan";
    uint8 constexpr kSchoolNature = 3;      // SPELL_SCHOOL_NATURE: per-stack hits never Physical (rule 2)
    // The fallback aim (s7 #10): off by default; `.dbtest wailing verdan aim spot` switches one pull's AI to it.
    bool constexpr kAimBySpotDefault = false;

    Milliseconds Ms(uint64 ms)
    {
        return Milliseconds(ms);
    }

    bool CountsAsPlayer(Player const* player)
    {
        return player && player->IsInWorld() && player->IsAlive() && !player->IsGameMaster();
    }

    char const* BlowName(Blow blow)
    {
        switch (blow)
        {
            case Blow::Slam:
                return "slam";
            case Blow::Earthshaker:
                return "earthshaker";
            default:
                return "swing";
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// Living Vine (301805, heroic): rooted, passive, immune to players (the template); feeds Verdan through its beam until
// a Slam or Earthshaker cuts it. Verdan summons, feeds from and despawns it.
// ---------------------------------------------------------------------------------------------------------------------
struct npc_wc_living_vine : public ScriptedAI
{
    explicit npc_wc_living_vine(Creature* creature) : ScriptedAI(creature) { }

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
        WailingCavernsRework::NoAssist(me);     // rule 29: every boss add, every tick
    }
};

struct boss_verdan_the_everliving_rework : public BossAI
{
private:
    struct CircleRec
    {
        Vec2 at;
        float z = 0.f;
        uint64 landAt = 0;
    };

    struct VineRec
    {
        ObjectGuid guid;
        Vec2 at;
        uint64 bornMs = 0;
        uint32 fed = 0;
    };

public:
    explicit boss_verdan_the_everliving_rework(Creature* creature)
        : BossAI(creature, BOSS_VERDAN), _arena(VerdanArena(), LeashOptions(kKey)), _floor(VerdanArena()),
          _catches(std::make_shared<std::vector<ObjectGuid>>()), _baseScale(creature->GetObjectScale())
    {
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Encounter
    // ----------------------------------------------------------------------------------------------------------------

    void Reset() override
    {
        _Reset();
        Cleanup();
        DungeonKit::SetRunSpeedPct(me, Tune::kRunSpeedPct);
        ApplySwing();
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustEngagedWith(Unit* who) override
    {
        BossAI::JustEngagedWith(who);
        if (!me->IsEngaged())
            return;     // BossAI evaded

        Cleanup();      // a `.dbtest` firing out of combat may have left something behind
        _heroic = IsHeroicMap(me);
        _bounds = BoundsOf(VerdanArena());
        BossMechanics::EncounterOptions options;
        options.bossStateId = BOSS_VERDAN;
        Mechanic::BeginEncounter(me, options);
        Describe();
        _arena.Engage(me);
        DungeonKit::SetRunSpeedPct(me, Tune::kRunSpeedPct);
        ApplySwing();

        _vinesDue = Tune::kVinesFirstMs;
        OnBossPull(me, kKey);
        Log("pull-detail", Acore::StringFormat("swing={}ms damage={:.0f}-{:.0f} target={} serpentis-alive={} aim={} "
            "scale={:.2f}", me->GetAttackTime(BASE_ATTACK), me->GetFloatValue(UNIT_FIELD_MINDAMAGE),
            me->GetFloatValue(UNIT_FIELD_MAXDAMAGE), DungeonKit::RefFlat(me, Tune::kSwingTankPct(_heroic), true),
            SerpentisAlive() ? 1 : 0, _aimBySpot ? "spot" : "bm", _baseScale));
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
        Log("death", Acore::StringFormat("stacks={} max={} slams={} earthshakers={} vines={} caught={} drags={} "
            "living={} cut={} stripped={} fed={} killer={}", _stacks, _maxStacks, _slams, _earthshakers, _vineCasts,
            _caught, _drags, _vinesSpawned, _vinesCut, _stripped, _fedStacks, killer ? killer->GetName() : "none"));
        Cleanup();
        BossAI::JustDied(killer);
    }

    // The vines are scenery he feeds from: never zoned into combat.
    void JustSummoned(Creature* summon) override
    {
        summons.Summon(summon);
    }

    void UpdateAI(uint32 diff) override
    {
        WailingCavernsRework::NoAssist(me);     // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (!UpdateVictim())
            return;
        _clockMs += diff;
        if (!_arena.Update(me, diff))
            return;     // off his half of the cavern, or nobody in it for 10 s: evading

        HandleCatches();
        UpdateBlow();
        UpdateVines();
        UpdateLivingVines();
        UpdateTimeStacks();
        UpdateLumbering(diff);
        Reassert(diff);
        if (_blow != Blow::Swing || me->HasUnitState(UNIT_STATE_CASTING))
            return;
        UpdateAttacks();
    }

    // A refused or broken bar: the wind-up's shape is canceled and the blow tries again (rule 15).
    void OnSpellFailed(SpellInfo const* spell) override
    {
        BossAI::OnSpellFailed(spell);
        if (!spell || _blow == Blow::Swing)
            return;
        if (spell->Id != SPELL_SLAM_CAST && spell->Id != SPELL_EARTHSHAKER_CAST)
            return;
        if (_blowZone)
            Mechanic::Cancel(me, _blowZone);
        _blowZone = MechanicHandle();
        Log("blow-lost", Acore::StringFormat("blow={} (the bar ended early; again in 1 s)", BlowName(_blow)));
        _retryBlow = _blow;
        _blow = Blow::Swing;
        _landAt = 0;
        _retryAt = _clockMs + Tune::kRetryMs;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The attack cadence: a swing, then a blow (Slam, or every third an Earthshaker)
    // ----------------------------------------------------------------------------------------------------------------

    // Ruling 51, s7 #29 A: a 3 s swing of about 12% (heroic 25%) of the tank row, the mean before armor, +-15% (rule
    // 2: a percent through RefFlat with the boss as the owner). Set from the script on both difficulties, so neither
    // the template's DamageModifier nor WP-H's heroic copy changes: Creature::CalculateMinMaxDamage is (weapon + AP /
    // 14) x DamageModifier x the swing in seconds, solved here for the weapon range.
    void ApplySwing()
    {
        me->SetAttackTime(BASE_ATTACK, Tune::kSwingMs);
        float const mean = float(DungeonKit::RefFlat(me, Tune::kSwingTankPct(IsHeroicMap(me)), true));
        float const modifier = me->GetCreatureTemplate()->DamageModifier;
        if (mean <= 0.f || modifier <= 0.f)
            return;
        float const per = modifier * float(Tune::kSwingMs) / 1000.f;
        float const ap = me->GetTotalAttackPowerValue(BASE_ATTACK) / 14.f;
        float const lo = std::max(0.f, mean * (1.f - Tune::kSwingSpread) / per - ap);
        float const hi = std::max(lo, mean * (1.f + Tune::kSwingSpread) / per - ap);
        me->SetBaseWeaponDamage(BASE_ATTACK, MINDAMAGE, lo);
        me->SetBaseWeaponDamage(BASE_ATTACK, MAXDAMAGE, hi);
        me->UpdateDamagePhysical(BASE_ATTACK);
    }

    void UpdateAttacks()
    {
        Unit* victim = me->GetVictim();
        if (!victim || !me->isAttackReady() || !me->IsWithinMeleeRange(victim))
            return;
        if (_retryBlow != Blow::Swing)
        {
            if (_clockMs >= _retryAt)
            {
                Blow const blow = _retryBlow;
                if (StartBlow(blow))
                    _retryBlow = Blow::Swing;
            }
            return;
        }
        Blow const next = BlowOf(_attacks + 1);
        if (next == Blow::Swing)
        {
            ++_attacks;
            DoMeleeAttackIfReady();
            return;
        }
        ++_attacks;
        if (!StartBlow(next))
            _retryBlow = next;
    }

    bool StartBlow(Blow blow)
    {
        Unit* victim = me->GetVictim();
        if (!victim)
            return false;
        me->StopMoving();
        _lockedFacing = me->GetAngle(victim);
        me->SetFacingTo(_lockedFacing);
        bool const slam = blow == Blow::Slam;
        uint32 const bar = slam ? SPELL_SLAM_CAST : SPELL_EARTHSHAKER_CAST;
        SpellCastResult const result = me->CastSpell(me, bar, false);
        if (result != SPELL_CAST_OK)
        {
            _retryAt = _clockMs + Tune::kRetryMs;   // rule 15
            Log("blow-refused", Acore::StringFormat("blow={} result={}", BlowName(blow), uint32(result)));
            return false;
        }
        me->resetAttackTimer();
        uint32 const windup = slam ? Tune::kSlamWindupMs : Tune::kEarthshakerWindupMs;
        Reach const reach = slam ? SlamReach(_stacks, SerpentisAlive()) : EarthshakerReach(_stacks, SerpentisAlive());
        NoteReachCeiling(reach);
        float const pct = SlamPct(_heroic, _stacks);
        if (slam)
        {
            Talk(EMOTE_SLAM);
            // Not tank exempt (S:1436: the tank steps out like everyone); the bot tank holds the facing (s7 #10).
            MechanicRef ref = Mechanic::Cone(me, me, Tune::kSlamArcDeg, reach.yd, Ms(windup));
            ref.Damage(pct).TankDamage(pct).School(kSchoolNature).Spell(SPELL_SLAM_HIT).Weakened().HoldTankFacing()
                .Within(_bounds).Tag(kTagSlam);
            _blowZone = ref.Handle();
            ++_slams;
        }
        else
        {
            Talk(EMOTE_EARTHSHAKER);
            GuidSet everyone;
            for (Player* p : FightPlayers())
                everyone.insert(p->GetGUID());
            if (!everyone.empty())
            {
                MechanicRef ref = Mechanic::RunOut(me, nullptr, reach.yd, Ms(windup));
                ref.Targets(everyone).From(BossMechanics::MeasuredFrom::Owner).Damage(pct).TankDamage(pct)
                    .School(kSchoolNature).Spell(SPELL_EARTHSHAKER_HIT).Weakened().Within(_bounds)
                    .Tag(kTagEarthshaker);
                _blowZone = ref.Handle();
            }
            ++_earthshakers;
        }
        _blow = blow;
        _blowReach = reach.yd;
        _landAt = _clockMs + windup;
        CancelAimSpot();
        CancelVineSpot();
        // tank-dist: his center to the tank (the reach is measured from his center; designer question 4).
        Log(BlowName(blow), Acore::StringFormat("n={} stacks={} reach={:.1f} pct={:.0f} facing={:.2f} tank={} "
            "tank-dist={:.1f} combat-reach={:.1f}", slam ? _slams : _earthshakers, _stacks, reach.yd, pct,
            _lockedFacing, victim->GetName(), me->GetExactDist2d(victim), me->GetCombatReach()));
        return true;
    }

    // The wind-up holds his facing (rule 11: no SetFacingTo in the tick of a move: he is casting, not moving); at its
    // end the blow lands: the shake, the heroic Prune, the next swing in 3 s.
    void UpdateBlow()
    {
        if (_blow == Blow::Swing)
            return;
        if (_clockMs < _landAt)
        {
            if (std::fabs(me->GetOrientation() - _lockedFacing) > 0.01f)
                me->SetFacingTo(_lockedFacing);
            return;
        }
        Blow const blow = _blow;
        _blow = Blow::Swing;
        _landAt = 0;
        _blowZone = MechanicHandle();
        me->setAttackTimer(BASE_ATTACK, int32(Tune::kAfterSlamSwingMs));
        Shake();
        if (_heroic)
            Prune(blow);
        if (_heroic && _aimBySpot)
            RegisterAimSpot();
    }

    void Shake()
    {
        GuidSet everyone;
        for (Player* p : FightPlayers())
            everyone.insert(p->GetGUID());
        float const pct = ShakePct(_stacks);
        if (!everyone.empty())
        {
            DungeonKit::RegistryHitSpec spec;
            spec.pct = pct;
            spec.tankPct = pct;
            spec.school = kSchoolNature;
            spec.spellId = SPELL_SHAKE_HIT;
            spec.weakened = false;
            spec.tag = kTagShake;
            Track(DungeonKit::RegistryHit(me, everyone, spec));
        }
        Log("shake", Acore::StringFormat("pct={:.1f} stacks={} hit={}", pct, _stacks, everyone.size()));
    }

    // Heroic Prune (ruling 53): every Living Vine under the blow is cut; each strips a stack, a blow that cuts any
    // strips one more.
    void Prune(Blow blow)
    {
        Vec2 const apex = DungeonKit::PlaneOf(me);
        bool const earthshaker = blow == Blow::Earthshaker;
        uint32 cut = 0;
        for (auto it = _vines.begin(); it != _vines.end();)
        {
            Creature* vine = ObjectAccessor::GetCreature(*me, it->guid);
            Vec2 const at = vine ? DungeonKit::PlaneOf(vine) : it->at;
            bool const hit = earthshaker ? InEarthshaker(apex, _blowReach, at)
                : InSlam(apex, _lockedFacing, _blowReach, at);
            if (!hit)
            {
                ++it;
                continue;
            }
            if (vine)
            {
                vine->InterruptNonMeleeSpells(false);
                vine->CastSpell(vine, SPELL_PRUNE_LOOK, true);
                vine->HandleEmoteCommand(EMOTE_ONESHOT_SUBMERGE);
                vine->DespawnOrUnsummon(Ms(Tune::kPruneDespawnMs));
            }
            it = _vines.erase(it);
            ++cut;
        }
        if (!cut)
        {
            Log("prune", Acore::StringFormat("blow={} cut=0 live={} stacks={}", BlowName(blow), _vines.size(),
                _stacks));
            return;
        }
        uint32 const strip = PruneStrip(cut);
        uint32 const before = _stacks;
        ChangeStacks(-int32(strip), "prune");
        _vinesCut += cut;
        _stripped += before - _stacks;
        Log("prune", Acore::StringFormat("blow={} cut={} strip={} stacks={}->{} live={}", BlowName(blow), cut, strip,
            before, _stacks, _vines.size()));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Grasping Vines (and the heroic marks ahead of them)
    // ----------------------------------------------------------------------------------------------------------------

    void UpdateVines()
    {
        uint64 const due = _vinesDue + _vinesHeldMs;
        if (_heroic && Tune::kVineMarkLeadMs && !_marked && _clockMs + Tune::kVineMarkLeadMs >= due)
            TryMarkVines();
        if (_clockMs >= _vinesDue + _vinesHeldMs)
        {
            if (StartVines())
                _vinesDue = NextDue(_vinesDue, Tune::kVinesEveryMs, _clockMs);
            else
                _vinesDue = _clockMs + Tune::kRetryMs;
            _vinesHeldMs = 0;
            _marked = false;
        }
        if (_circles.empty())
            return;
        for (auto it = _circles.begin(); it != _circles.end();)
        {
            if (_clockMs < it->landAt)
            {
                ++it;
                continue;
            }
            if (_heroic)
                SpawnVine(it->at, it->z);
            it = _circles.erase(it);
        }
    }

    // R-1-S m4: the marks wait while a blow winds up or is due inside their lead (their Spots stand in his front);
    // the vines wait with them so the 3 s lead holds (U10), at most kVineMarkDeferMaxMs, then they mark anyway.
    void TryMarkVines()
    {
        uint32 const timer = uint32(std::max<int32>(0, me->getAttackTimer(BASE_ATTACK)));
        uint32 const toBlow = MsToNextBlow(_attacks, timer, _blow != Blow::Swing, _retryBlow != Blow::Swing);
        if (!VineMarkMayOpen(toBlow, uint32(_vinesHeldMs)))
        {
            _vinesHeldMs = _clockMs + Tune::kVineMarkLeadMs - _vinesDue;
            return;
        }
        if (_vinesHeldMs)
            Log("vine-mark-held", Acore::StringFormat("by={}ms next-blow-in={}ms{}", _vinesHeldMs, toBlow,
                toBlow < Tune::kVineMarkLeadMs ? " (the longest wait: marked anyway)" : ""));
        MarkVines();
        _vineSpotUntil = _clockMs + Tune::kVineMarkLeadMs;
    }

    // The players the vines will name: random on his floor, the tank included (s7 #30 h A).
    std::vector<Player*> PickVineTargets()
    {
        DungeonKit::PickRule rule = RandomPlayerRule();
        ExcludeOffFloor(rule);
        return DungeonKit::PickPlayers(me, rule, Tune::kVinesTargets(_heroic));
    }

    // Heroic: the named are marked 3 s ahead, each (but the tank, who stands in front already) with a Spot inside his
    // reach in front of him: the vine lands where the Slam can cut it.
    void MarkVines()
    {
        _marked = true;
        _pending.clear();
        std::vector<Player*> const targets = PickVineTargets();
        if (targets.empty())
            return;
        Unit* victim = me->GetVictim();
        float const facing = victim ? me->GetAngle(victim) : me->GetOrientation();
        Reach const reach = SlamReach(_stacks, SerpentisAlive());
        std::vector<Player*> movers;
        for (Player* p : targets)
        {
            _pending.push_back(p->GetGUID());
            me->AddAura(SPELL_VINE_MARK, p);
            if (p != victim)
                movers.push_back(p);
        }
        std::vector<std::optional<Vec2>> const spots = VineSpots(DungeonKit::PlaneOf(me), facing, reach.yd,
            uint32(movers.size()));
        std::unordered_map<ObjectGuid, Position> map;
        std::string where;
        for (std::size_t i = 0; i < movers.size(); ++i)
        {
            if (!spots[i])
            {
                where += Acore::StringFormat(" {}=none", movers[i]->GetName());
                continue;
            }
            Vec2 const at = *spots[i];
            map.emplace(movers[i]->GetGUID(), Position(at.x, at.y, FloorZ(at), facing));
            where += Acore::StringFormat(" {}=({:.1f},{:.1f})", movers[i]->GetName(), at.x, at.y);
        }
        if (!map.empty())
        {
            MechanicRef ref = Mechanic::Spot(me, map, Ms(Tune::kVineMarkLeadMs), Tune::kSpotRadiusYd);
            ref.Within(_bounds).Tag(kTagVineSpot);
            _vineSpot = ref.Handle();
            Track(_vineSpot);
        }
        Log("vine-mark", Acore::StringFormat("named={} reach={:.1f} spots:{}", targets.size(), reach.yd, where));
    }

    bool StartVines()
    {
        std::vector<Player*> targets;
        for (ObjectGuid const& guid : _pending)
        {
            Player* p = ObjectAccessor::GetPlayer(*me, guid);
            if (CountsAsPlayer(p) && OnFloor(p))
                targets.push_back(p);
        }
        _pending.clear();
        if (targets.empty())
            targets = PickVineTargets();
        if (targets.empty())
            return false;
        float const pct = Tune::kVinesPct(_heroic);
        std::shared_ptr<std::vector<ObjectGuid>> catches = _catches;
        std::string who;
        for (Player* p : targets)
        {
            p->RemoveAurasDueToSpell(SPELL_VINE_MARK);
            Vec2 const at = DungeonKit::PlaneOf(p);
            float const z = p->GetPositionZ();
            MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(Position(at.x, at.y, z)),
                Tune::kVinesRadiusYd, Ms(Tune::kVinesWarnMs));
            ref.Damage(pct).TankDamage(pct).School(kSchoolNature).Spell(SPELL_VINES_HIT).Weakened()
                .Rider(SPELL_VINES_ROOT).Within(_bounds).Tag(kTagVines)
                .OnHit([catches](Unit* hit)
                {
                    if (hit && hit->IsPlayer())
                        catches->push_back(hit->GetGUID());     // RB-64: the stack is added in his next UpdateAI
                });
            Track(ref.Handle());
            _circles.push_back({ at, z, _clockMs + Tune::kVinesWarnMs });
            who += Acore::StringFormat("{}{}{}", who.empty() ? "" : ",", p->GetName(),
                p == me->GetVictim() ? "(tank)" : "");
        }
        ++_vineCasts;
        Log("vines", Acore::StringFormat("n={} targets={} pct={:.0f}", _vineCasts, who, pct));
        return true;
    }

    // Each player a circle caught: a stack (normal: the cap holds it at 8).
    void HandleCatches()
    {
        if (_catches->empty())
            return;
        std::vector<ObjectGuid> const caught = std::move(*_catches);
        _catches->clear();
        _caught += uint32(caught.size());
        uint32 const before = _stacks;
        ChangeStacks(int32(caught.size()), "catch");
        Talk(EMOTE_FED);
        Log("catch", Acore::StringFormat("caught={} stacks={}->{}", caught.size(), before, _stacks));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Heroic Living Vines: feeding
    // ----------------------------------------------------------------------------------------------------------------

    void SpawnVine(Vec2 at, float z)
    {
        if (_vines.size() >= Tune::kLiveVinesCeiling)
        {
            if (!_vineCeilingLogged)
            {
                _vineCeilingLogged = true;
                Log("vine-ceiling", Acore::StringFormat("live={} (rule 48: technical ceiling)", _vines.size()));
            }
            return;
        }
        float const ground = FloorZNear(at, z);
        Creature* vine = me->SummonCreature(NPC_LIVING_VINE, Position(at.x, at.y, ground,
            DungeonKit::BearingTo(at, DungeonKit::PlaneOf(me))), TEMPSUMMON_MANUAL_DESPAWN);
        if (!vine)
            return;
        vine->HandleEmoteCommand(EMOTE_ONESHOT_EMERGE);
        vine->CastSpell(me, SPELL_FEED_BEAM, true);
        _vines.push_back({ vine->GetGUID(), at, _clockMs, 0 });
        ++_vinesSpawned;
        uint32 const before = _stacks;
        ChangeStacks(1, "root");
        if (_aimBySpot && _blow == Blow::Swing)
            RegisterAimSpot();
        ++_fedStacks;
        Log("vine-root", Acore::StringFormat("at=({:.1f}, {:.1f}) live={} stacks={}->{} in-slam={}", at.x, at.y,
            _vines.size(), before, _stacks,
            InSlam(DungeonKit::PlaneOf(me), me->GetOrientation(), SlamReach(_stacks, SerpentisAlive()).yd, at)
            ? 1 : 0));
    }

    void UpdateLivingVines()
    {
        if (_vines.empty())
            return;
        uint32 fed = 0;
        for (auto it = _vines.begin(); it != _vines.end();)
        {
            Creature* vine = ObjectAccessor::GetCreature(*me, it->guid);
            if (!vine || !vine->IsAlive())
            {
                it = _vines.erase(it);
                continue;
            }
            uint32 const due = FeedTicksDue(_clockMs - it->bornMs);
            if (due > it->fed)
            {
                fed += due - it->fed;
                it->fed = due;
            }
            ++it;
        }
        if (fed)
        {
            uint32 const before = _stacks;
            ChangeStacks(int32(fed), "feed");
            _fedStacks += fed;
            Log("feed", Acore::StringFormat("stacks={}->{} live={}", before, _stacks, _vines.size()));
        }
    }

    // Normal: a stack every 20 s from the pull (heroic grows from the vines alone).
    void UpdateTimeStacks()
    {
        if (_heroic)
            return;
        uint32 const due = TimeStacksDue(_clockMs);
        if (due <= _timeStacks)
            return;
        uint32 const add = due - _timeStacks;
        _timeStacks = due;
        uint32 const before = _stacks;
        ChangeStacks(int32(add), "time");
        Log("grow", Acore::StringFormat("stacks={}->{} (every 20 s, cap {})", before, _stacks,
            Tune::kOvergrowthCapNormal));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Lumbering: the drag
    // ----------------------------------------------------------------------------------------------------------------

    void UpdateLumbering(uint32 diff)
    {
        Unit* victim = me->GetVictim();
        Player* target = victim ? victim->ToPlayer() : nullptr;
        ObjectGuid const guid = target ? target->GetGUID() : ObjectGuid::Empty;
        if (guid != _lumberTarget)
        {
            _lumberTarget = guid;
            _lumber.Reset();
        }
        bool const out = CountsAsPlayer(target) && OnFloor(target) && !me->IsWithinMeleeRange(target);
        bool const paused = _blow != Blow::Swing || me->HasUnitState(UNIT_STATE_CASTING);
        if (_lumber.Update(diff, out, paused))
            Drag(target);
    }

    // His target is dragged to his feet (rule 44: the landing on his floor, 3 yd off its edge) and he grows.
    void Drag(Player* target)
    {
        if (!CountsAsPlayer(target))
            return;
        Vec2 const apex = DungeonKit::PlaneOf(me);
        std::optional<Vec2> const landing = DragLanding(apex, DungeonKit::PlaneOf(target), me->GetCombatReach());
        if (!landing)
        {
            // Rule 80 (R-1-S m5): no landing off the rim, the edge and the shaft round him: no pull, he still grows.
            ++_drags;
            uint32 const before = _stacks;
            ChangeStacks(int32(Tune::kDragStacks(_heroic)), "drag");
            Log("drag-no-landing", Acore::StringFormat("player={} at=({:.1f}, {:.1f}) stacks={}->{} tag={}",
                target->GetName(), apex.x, apex.y, before, _stacks, kTagDrag));
            return;
        }
        Vec2 const at = *landing;
        float const facing = DungeonKit::BearingTo(at, apex);
        DungeonKit::JumpTo(target, Position(at.x, at.y, FloorZ(at), facing), Tune::kDragSpeedXY,
            Tune::kDragMinSpeedZ, SPELL_DRAG_BEAM, me);
        ++_drags;
        uint32 const before = _stacks;
        ChangeStacks(int32(Tune::kDragStacks(_heroic)), "drag");
        Log("drag", Acore::StringFormat("player={} to=({:.1f}, {:.1f}) stacks={}->{} tag={}", target->GetName(), at.x,
            at.y, before, _stacks, kTagDrag));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Overgrowth: the count, his size (rule 25: reasserted each second)
    // ----------------------------------------------------------------------------------------------------------------

    void ChangeStacks(int32 delta, char const* why)
    {
        Count const c = AddOvergrowth(_stacks, delta, _heroic);
        if (c.ceilingHit && !_stackCeilingLogged)
        {
            _stackCeilingLogged = true;
            Log("stack-ceiling", Acore::StringFormat("stacks={} by={} (rule 48: technical ceiling)", c.stacks, why));
        }
        _stacks = c.stacks;
        _maxStacks = std::max(_maxStacks, _stacks);
        ApplyStacks();
    }

    void ApplyStacks()
    {
        uint32 const shown = DungeonKit::Stacks(me, SPELL_OVERGROWTH);
        if (shown != _stacks)
            DungeonKit::AddStacks(me, SPELL_OVERGROWTH, int32(_stacks) - int32(shown), me, Tune::kOvergrowthCeiling);
        Scale const scale = ScaleFor(_stacks);
        if (scale.ceilingHit && !_scaleCeilingLogged)
        {
            _scaleCeilingLogged = true;
            Log("scale-ceiling", Acore::StringFormat("stacks={} x{:.2f} (VR flag 21: technical ceiling)", _stacks,
                scale.factor));
        }
        float const want = _baseScale * scale.factor;
        if (std::fabs(me->GetObjectScale() - want) > 0.001f)
            me->SetObjectScale(want);
    }

    void Reassert(uint32 diff)
    {
        _reassertMs += diff;
        if (_reassertMs < Tune::kReassertMs)
            return;
        _reassertMs = 0;
        ApplyStacks();
        for (VineRec const& rec : _vines)
            if (Creature* vine = ObjectAccessor::GetCreature(*me, rec.guid))
                if (vine->IsAlive() && !vine->HasUnitState(UNIT_STATE_CASTING))
                    vine->CastSpell(me, SPELL_FEED_BEAM, true);     // the beam back after a break (a look only)
    }

    void NoteReachCeiling(Reach const& reach)
    {
        if (reach.ceilingHit && !_reachCeilingLogged)
        {
            _reachCeilingLogged = true;
            Log("reach-ceiling", Acore::StringFormat("stacks={} reach={:.0f} (s7 #23 A: Serpentis lives)", _stacks,
                reach.yd));
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The aim: BM frontalAims (s7 #10 A), or the scripted tank Spot (the fallback)
    // ----------------------------------------------------------------------------------------------------------------

    // Between blows: the tank's Spot on the bearing whose next Slam holds the most vines (none in reach: no Spot).
    void RegisterAimSpot()
    {
        CancelAimSpot();
        Unit* victim = me->GetVictim();
        Player* tank = victim ? victim->ToPlayer() : nullptr;
        if (!CountsAsPlayer(tank) || _vines.empty())
            return;
        std::vector<Vec2> spots;
        for (VineRec const& rec : _vines)
            spots.push_back(rec.at);
        Vec2 const apex = DungeonKit::PlaneOf(me);
        uint32 count = 0;
        float const bearing = AimBearing(spots, apex, SlamReach(_stacks, SerpentisAlive()).yd, me->GetAngle(tank),
            &count);
        if (!count)
            return;
        std::optional<Vec2> const at = AimSpot(apex, bearing);
        if (!at)
        {
            Log("aim-spot-none", Acore::StringFormat("bearing={:.2f} vines={}", bearing, count));
            return;
        }
        std::unordered_map<ObjectGuid, Position> map;
        map.emplace(tank->GetGUID(), Position(at->x, at->y, FloorZ(*at), DungeonKit::BearingTo(*at, apex)));
        MechanicRef ref = Mechanic::Spot(me, map, Ms(Tune::kAfterSlamSwingMs), Tune::kSpotRadiusYd);
        ref.HoldTankFacing().Within(_bounds).Tag(kTagAimSpot);
        _aimSpot = ref.Handle();
        Log("aim-spot", Acore::StringFormat("bearing={:.2f} vines={} at=({:.1f}, {:.1f})", bearing, count, at->x,
            at->y));
    }

    void CancelAimSpot()
    {
        if (_aimSpot)
            Mechanic::Cancel(me, _aimSpot);
        _aimSpot = MechanicHandle();
    }

    // R-1-S m4, the guard behind the held marks (a mark forced by the longest wait, a blow the estimate missed): a
    // blow that starts while the vine Spots stand in his front takes them down, so nobody is told to stand in it.
    void CancelVineSpot()
    {
        if (_vineSpot && _clockMs < _vineSpotUntil)
        {
            Mechanic::Cancel(me, _vineSpot);
            Log("vine-spot-dropped", Acore::StringFormat("blow={} left={}ms (a wind-up began under the Spots)",
                BlowName(_blow), _vineSpotUntil - _clockMs));
        }
        _vineSpot = MechanicHandle();
        _vineSpotUntil = 0;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Boss data (spec "Boss data": no interrupt, dispel or kill order lists)
    // ----------------------------------------------------------------------------------------------------------------

    void Describe()
    {
        BossMechanics::Descriptor d;
        d.targets.emplace_back(NPC_VERDAN, 1, BossMechanics::Who::Dps);
        if (_heroic)
        {
            d.ignores.emplace_back(NPC_LIVING_VINE);        // immune to players: never a target
            if (!_aimBySpot)
                d.frontalAims.emplace_back(NPC_LIVING_VINE);    // s7 #10 A: the tank turns the Slam onto the vines
        }
        Mechanic::Describe(me, std::move(d));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // `.dbtest wailing verdan` entry points
    // ----------------------------------------------------------------------------------------------------------------

    enum class TestMechanic : uint8
    {
        Slam,
        Earthshaker,
        Vines,
        Drag,
        Vine,
    };

    std::string TestFire(TestMechanic mechanic, Player* gm)
    {
        if (!me->IsEngaged())
            return "Verdan must be in combat (the picks read his threat list).";
        switch (mechanic)
        {
            case TestMechanic::Slam:
            case TestMechanic::Earthshaker:
                if (_blow != Blow::Swing || me->HasUnitState(UNIT_STATE_CASTING))
                    return "He is winding up.";
                if (!StartBlow(mechanic == TestMechanic::Slam ? Blow::Slam : Blow::Earthshaker))
                    return "The bar was refused.";
                break;
            case TestMechanic::Vines:
                if (_heroic && Tune::kVineMarkLeadMs)
                {
                    MarkVines();
                    _vinesDue = _clockMs + Tune::kVineMarkLeadMs;
                    _vinesHeldMs = 0;
                    _vineSpotUntil = _clockMs + Tune::kVineMarkLeadMs;
                    _marked = true;
                }
                else if (!StartVines())
                    return "No Vines (nobody on his floor).";
                break;
            case TestMechanic::Drag:
            {
                Unit* victim = me->GetVictim();
                Player* target = victim ? victim->ToPlayer() : nullptr;
                if (!CountsAsPlayer(target))
                    return "His target is not a player.";
                Drag(target);
                break;
            }
            case TestMechanic::Vine:
                if (!gm)
                    return "No GM position.";
                SpawnVine(DungeonKit::PlaneOf(gm), gm->GetPositionZ());
                break;
        }
        return {};
    }

    std::string TestGrow(int32 delta)
    {
        if (!me->IsEngaged())
            return "Verdan must be in combat.";
        ChangeStacks(delta, "test");
        return {};
    }

    std::string TestAim(bool bySpot)
    {
        _aimBySpot = bySpot;
        if (me->IsEngaged())
        {
            Describe();
            if (!bySpot)
                CancelAimSpot();
        }
        Log("aim-mode", bySpot ? "spot (the scripted fallback)" : "bm (frontalAims)");
        return {};
    }

    bool HeroicNumbers() const { return _heroic; }

    std::string TestState() const
    {
        return Acore::StringFormat("t={}s heroic={} hp={:.1f} stacks={} max={} scale=x{:.2f} slam-reach={:.1f} "
            "attacks={} slams={} earthshakers={} vines={} caught={} living={} cut={} stripped={} drags={} "
            "serpentis-alive={} aim={} next-vines={}s out-of-reach={}ms", _clockMs / 1000, _heroic ? 1 : 0,
            me->GetHealthPct(), _stacks, _maxStacks, ScaleFor(_stacks).factor, SlamReach(_stacks, SerpentisAlive()).yd,
            _attacks, _slams, _earthshakers, _vineCasts, _caught, _vines.size(), _vinesCut, _stripped, _drags,
            SerpentisAlive() ? 1 : 0, _aimBySpot ? "spot" : "bm", _vinesDue > _clockMs ? (_vinesDue - _clockMs) / 1000
            : 0, _lumber.OutMs());
    }

private:
    void Log(char const* what, std::string const& detail) const
    {
        DungeonKit::LogMechanic(kLogDungeon, kKey, what, Acore::StringFormat("{} hp={:.1f} t={}", detail,
            me->GetHealthPct(), _clockMs / 1000));
    }

    // s7 #23 A: Serpentis lives while his slot is not DONE (the same section: rule 76 allows it).
    bool SerpentisAlive() const
    {
        return SlotState(instance, BOSS_SERPENTIS) != DungeonKit::State::Done;
    }

    bool OnFloor(Unit const* unit) const
    {
        return unit && _floor.Contains(DungeonKit::PlaneOf(unit), unit->GetPositionZ());
    }

    // The vmap floor under `p` near `nearZ` inside his half's z band (rule 51), else `nearZ`.
    float FloorZNear(Vec2 p, float nearZ) const
    {
        float const z = me->GetMap()->GetHeight(me->GetPhaseMask(), p.x, p.y, nearZ + 3.f, true, 8.f);
        return z >= _floor.ZMin() && z <= _floor.ZMax() ? z : nearZ;
    }

    float FloorZ(Vec2 p) const
    {
        return FloorZNear(p, me->GetPositionZ());
    }

    // Players on his threat list on his floor (rule 5: a player fallen down the shaft is never hit or picked).
    std::vector<Player*> FightPlayers() const
    {
        std::vector<Player*> out;
        for (ThreatReference const* ref : me->GetThreatMgr().GetUnsortedThreatList())
        {
            Player* player = ref->GetVictim() ? ref->GetVictim()->ToPlayer() : nullptr;
            if (CountsAsPlayer(player) && OnFloor(player))
                out.push_back(player);
        }
        return out;
    }

    void ExcludeOffFloor(DungeonKit::PickRule& rule) const
    {
        for (ThreatReference const* ref : me->GetThreatMgr().GetUnsortedThreatList())
        {
            Unit* unit = ref->GetVictim();
            if (unit && !OnFloor(unit))
                rule.exclude.push_back(unit->GetGUID().GetRawValue());
        }
    }

    void Track(MechanicHandle handle)
    {
        if (handle)
            _live.push_back(handle);
    }

    // RB-1: every aura, shape, unit, latch and clock of a pull, in one place (reset, evade, death, a new pull).
    void Cleanup()
    {
        for (MechanicHandle const& handle : _live)
            Mechanic::Cancel(me, handle);
        _live.clear();
        if (_blowZone)
            Mechanic::Cancel(me, _blowZone);
        _blowZone = MechanicHandle();
        CancelAimSpot();
        for (VineRec const& rec : _vines)
            if (Creature* vine = ObjectAccessor::GetCreature(*me, rec.guid))
                vine->DespawnOrUnsummon();
        _vines.clear();
        summons.DespawnAll();
        _circles.clear();
        _pending.clear();
        _catches->clear();
        if (instance)
        {
            instance->DoRemoveAurasDueToSpellOnPlayers(SPELL_VINES_ROOT);
            instance->DoRemoveAurasDueToSpellOnPlayers(SPELL_VINE_MARK);
            instance->DoRemoveAurasDueToSpellOnPlayers(SPELL_DRAG_BEAM);
        }
        if (me->HasUnitState(UNIT_STATE_CASTING))
            me->InterruptNonMeleeSpells(false);
        me->RemoveAurasDueToSpell(SPELL_OVERGROWTH);
        me->RemoveAurasDueToSpell(SPELL_FEED_BEAM);
        me->SetObjectScale(_baseScale);
        _lumber.Reset();
        _lumberTarget = ObjectGuid::Empty;
        _blow = Blow::Swing;
        _retryBlow = Blow::Swing;
        _clockMs = 0;
        _landAt = 0;
        _retryAt = 0;
        _vinesDue = 0;
        _vinesHeldMs = 0;
        _vineSpotUntil = 0;
        _vineSpot = MechanicHandle();
        _reassertMs = 0;
        _lockedFacing = 0.f;
        _blowReach = 0.f;
        _marked = false;
        _stacks = 0;
        _maxStacks = 0;
        _timeStacks = 0;
        _attacks = 0;
        _slams = 0;
        _earthshakers = 0;
        _vineCasts = 0;
        _caught = 0;
        _drags = 0;
        _vinesSpawned = 0;
        _vinesCut = 0;
        _stripped = 0;
        _fedStacks = 0;
        _stackCeilingLogged = false;
        _scaleCeilingLogged = false;
        _reachCeilingLogged = false;
        _vineCeilingLogged = false;
        _arena.Reset();
    }

    DungeonKit::ArenaGuard _arena;
    Arena const _floor;                     // his half of the island cavern with its z band (rules 5, 14)
    std::shared_ptr<std::vector<ObjectGuid>> _catches;     // players a circle caught, stacked next tick (RB-64)
    float _baseScale = 1.f;                 // his own scale: Overgrowth multiplies it
    BossMechanics::SpotBounds _bounds;
    std::vector<MechanicHandle> _live;      // circles, Spots, registry hits
    MechanicHandle _blowZone;
    MechanicHandle _aimSpot;
    MechanicHandle _vineSpot;               // heroic: the marked players' Spots in his front (tag 713)
    std::vector<CircleRec> _circles;        // the landing circles (heroic: each leaves a vine)
    std::vector<VineRec> _vines;
    std::vector<ObjectGuid> _pending;       // heroic: the marked players, named at the circles
    LumberClock _lumber;
    ObjectGuid _lumberTarget;
    Blow _blow = Blow::Swing;               // the wind-up under way (Swing: none)
    Blow _retryBlow = Blow::Swing;          // a refused blow waiting for its retry (rule 15)
    uint64 _clockMs = 0;                    // ms since the pull: every timer of the fight
    uint64 _landAt = 0;
    uint64 _retryAt = 0;
    uint64 _vinesDue = 0;
    uint64 _vinesHeldMs = 0;                // R-1-S m4: how long the marks (and the vines) wait out a blow
    uint64 _vineSpotUntil = 0;              // the vine Spots' end (canceled when a blow starts before it)
    uint32 _reassertMs = 0;
    float _lockedFacing = 0.f;
    float _blowReach = 0.f;
    bool _marked = false;
    bool _heroic = false;
    bool _aimBySpot = kAimBySpotDefault;
    uint32 _stacks = 0;
    uint32 _maxStacks = 0;
    uint32 _timeStacks = 0;
    uint32 _attacks = 0;
    uint32 _slams = 0;
    uint32 _earthshakers = 0;
    uint32 _vineCasts = 0;
    uint32 _caught = 0;
    uint32 _drags = 0;
    uint32 _vinesSpawned = 0;
    uint32 _vinesCut = 0;
    uint32 _stripped = 0;
    uint32 _fedStacks = 0;
    bool _stackCeilingLogged = false;
    bool _scaleCeilingLogged = false;
    bool _reachCeilingLogged = false;
    bool _vineCeilingLogged = false;
};

namespace
{
    boss_verdan_the_everliving_rework* FindVerdanAI(ChatHandler* handler)
    {
        Creature* boss = WailingCavernsTest::FindBoss(handler, NPC_VERDAN);
        if (!boss)
            return nullptr;
        auto* ai = boss->IsAIEnabled ? dynamic_cast<boss_verdan_the_everliving_rework*>(boss->AI()) : nullptr;
        if (!ai)
            handler->SendErrorMessage("{}",
                "Verdan is not running boss_verdan_the_everliving_rework (check the ScriptName).");
        return ai;
    }

    bool Fire(ChatHandler* handler, boss_verdan_the_everliving_rework::TestMechanic mechanic, char const* what)
    {
        boss_verdan_the_everliving_rework* ai = FindVerdanAI(handler);
        if (!ai)
            return false;
        Player* gm = handler->GetSession() ? handler->GetSession()->GetPlayer() : nullptr;
        std::string const error = ai->TestFire(mechanic, gm);
        if (!error.empty())
        {
            handler->SendErrorMessage("{}", error);
            return false;
        }
        handler->PSendSysMessage("Verdan: {} fired ({}).", what, ai->HeroicNumbers() ? "heroic numbers"
            : "normal numbers");
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return WailingCavernsTest::ShowBossInfo(handler, NPC_VERDAN, BOSS_VERDAN);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_verdan_the_everliving_rework* ai = FindVerdanAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("Verdan: {}", ai->TestState());
        return true;
    }

    bool HandleSlam(ChatHandler* handler)
    {
        return Fire(handler, boss_verdan_the_everliving_rework::TestMechanic::Slam,
            "Slam (2 s arms up, a 90 degree cone 10 yd + 1 a stack, facing locked on the tank)");
    }

    bool HandleEarthshaker(ChatHandler* handler)
    {
        return Fire(handler, boss_verdan_the_everliving_rework::TestMechanic::Earthshaker,
            "Earthshaker (2.5 s fists up, 8 yd + 1 a stack round him)");
    }

    bool HandleVines(ChatHandler* handler)
    {
        return Fire(handler, boss_verdan_the_everliving_rework::TestMechanic::Vines,
            "Grasping Vines (4 yd circles under 2 / 3 players; heroic: marked 3 s ahead, then the circles)");
    }

    bool HandleDrag(ChatHandler* handler)
    {
        return Fire(handler, boss_verdan_the_everliving_rework::TestMechanic::Drag,
            "the Lumbering drag (his target to his feet, +1 / +2 Overgrowth)");
    }

    bool HandleVine(ChatHandler* handler)
    {
        return Fire(handler, boss_verdan_the_everliving_rework::TestMechanic::Vine,
            "a Living Vine at your feet (+1 Overgrowth, feeds every 10 s)");
    }

    bool HandleGrow(ChatHandler* handler, int32 delta)
    {
        boss_verdan_the_everliving_rework* ai = FindVerdanAI(handler);
        if (!ai)
            return false;
        std::string const error = ai->TestGrow(delta);
        if (!error.empty())
        {
            handler->SendErrorMessage("{}", error);
            return false;
        }
        handler->PSendSysMessage("Verdan: Overgrowth {:+} ({}).", delta, ai->TestState());
        return true;
    }

    bool HandleAim(ChatHandler* handler, std::string mode)
    {
        if (mode != "bm" && mode != "spot")
        {
            handler->SendErrorMessage("{}", "Usage: .dbtest wailing verdan aim bm|spot");
            return false;
        }
        boss_verdan_the_everliving_rework* ai = FindVerdanAI(handler);
        if (!ai)
            return false;
        ai->TestAim(mode == "spot");
        handler->PSendSysMessage("Verdan: the heroic aim is now {} (this AI only; a respawn goes back to bm).",
            mode == "spot" ? "the scripted tank Spot" : "BM frontalAims");
        return true;
    }

    ChatCommandTable const& VerdanTestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",        HandleInfo,        SEC_GAMEMASTER, Console::No },
            { "state",       HandleState,       SEC_GAMEMASTER, Console::No },
            { "slam",        HandleSlam,        SEC_GAMEMASTER, Console::No },
            { "earthshaker", HandleEarthshaker, SEC_GAMEMASTER, Console::No },
            { "vines",       HandleVines,       SEC_GAMEMASTER, Console::No },
            { "drag",        HandleDrag,        SEC_GAMEMASTER, Console::No },
            { "vine",        HandleVine,        SEC_GAMEMASTER, Console::No },
            { "grow",        HandleGrow,        SEC_GAMEMASTER, Console::No },
            { "aim",         HandleAim,         SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_verdan_the_everliving_rework()
{
    RegisterDungeonReworkCreatureAI(boss_verdan_the_everliving_rework, WailingCavernsRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_wc_living_vine, WailingCavernsRework::kInstanceScriptName);
    WailingCavernsTest::RegisterBoss("verdan", VerdanTestCommands());
}
