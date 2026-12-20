/*
 * mod-dungeon-bosses, Maraudon D3: Lord Vyletongue (12236), Smoke and Arrows. Build spec
 * docs/dungeons/maraudon-rework.md (S:555-719), handoff section 3.5 D3 digest; the pure half (numbers, rules) is
 * VyletongueLogic.h, the data apps/dbc-tools source/npcs/maraudon/lord_vyletongue.py, the texts the SQL rev
 * rev_lord_vyletongue_maraudon.sql.
 *
 *   slot      SLOT_VYLETONGUE (2); ScriptName boss_lord_vyletongue_rework (bound by lord_vyletongue.py)
 *   numbers   MaraudonRework::Health::kVyletongue (section 3.6; HealthModifier::kVyletongue)
 *   spells    kSpellsVyletongue 222440-222509; creatures 302046-302053
 *   notes     Purple's first; spawn 54579 (kVyletongueSpawn); the slimes 11-17 yd below sit on another level
 *             (VyletongueArena's z band and the spot filter's keep them out)
 *
 * The fight (the boss's clock _fightMs; the smoke's own clock is the PuddleField's):
 *   VY1 Smoke     6 yd clouds (a PuddleField, Green, tag 1240): from his bomb at each Vanish (30 s) and from every
 *                 popped image (20 s, heroic 30 s). Inside: Unseen (nothing he or an image fires lands) and Choking (a
 *                 stack each second inside, stacks x 2% / heroic 5% each second; the debuff clears 5 s after
 *                 leaving). No Weakened.
 *   VY2 Vanish    10 s, then every 30 s (R-C9 A): the bomb at his feet, 2 s hidden (threat kept), then him and up to
 *                 two Vyle Images at three floor cells of his alcove 12+ yd apart (R-C9 B; one triple picked uniformly
 *                 among the valid ones). Only he carries the glint. Images: normal no new one while 6 stand; heroic
 *                 uncapped (ceiling 20, logged).
 *   VY3 Barrage   20 s, then every 30 s: a 4 s bar (not kickable) and the emote; then 75% (heroic 90%) to every
 *                 player he can see. The get-in: one Soak per cloud alive at the resolve (BM-MA1's claim window,
 *                 the cloud and its keep-off ring lifted for its claimer).
 *   VY4 Image     rooted, Shoots a random visible player every 2 s for 2% (heroic 4%); its death pops a cloud and
 *                 stuns players within 5 yd for 2 s (a registry rider, tag 1242).
 *   VY5 Multi-Shot every 8 s, 8% (heroic 15%) to every visible player.
 *   Shoot         stock 16100 every 2 s at the tank out of melee; a tank inside a cloud is not seen: the next
 *                 visible player on his threat list takes it. He melees a visible tank in reach; he does not chase
 *                 (he stands where he appears and the tank comes to him).
 *   Heroic        Ambush (inside more than 2 s: 80% and a 10 yd throw out, the first one emoted); Backstab (each
 *                 cloud's Smoke Stalker hits the nearest visible player within 6 yd of its cloud every 6 s for 10%);
 *                 bots keep a 12 yd ring off every cloud outside their claim window (R-C8 B).
 *   Bots          ranged list the images above him; melee and the tank ignore images and keep 5 yd off a live one
 *                 (F37, a bots-only circle); nobody kicks or dispels.
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitBarLatch.h"
#include "DungeonKitFields.h"
#include "VyletongueLogic.h"
#include "Map.h"
#include "MaraudonRework.h"
#include "MaraudonShared.h"
#include "MaraudonTestCommand.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Random.h"
#include "ScriptedCreature.h"
#include "SpellAuras.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "ThreatManager.h"
#include <cmath>
#include <iterator>
#include <map>
#include <optional>
#include <string>
#include <vector>

using namespace Acore::ChatCommands;
using namespace MaraudonRework;
using namespace Vyletongue;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;
using DungeonKit::IsHeroicMap;
using Vyletongue::kKey;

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

    // Barrage must land (rule 86: the kit's latch; not kickable, so no kick reward and no lockout).
    constexpr DungeonKit::BarSpec kBarrageBar{ .spell = SPELL_VY_BARRAGE_BAR, .tag = TAG_VY_BARRAGE_BAR,
        .name = "barrage" };

    uint8 constexpr kSchoolPhysical = 0;
    uint8 constexpr kSchoolArcane = 6;
}

struct boss_lord_vyletongue_rework : public BossAI
{
    explicit boss_lord_vyletongue_rework(Creature* creature)
        : BossAI(creature, SLOT_VYLETONGUE), _arena(ArenaFor(SLOT_VYLETONGUE), LeashOptions(kKey))
    {
        me->SetCombatMovement(false);   // he stands where he appears; the tank comes to him (before any combat)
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
            if (!me->HasAura(SPELL_STOCK_DUAL_WIELD))
                DoCastSelf(SPELL_STOCK_DUAL_WIELD, true);   // the stock SmartAI's row 0 (the rev drops the rows)
            Glint();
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
        _vanishDue = Tune::kVanishFirstMs;
        _barrageDue = Tune::kBarrageFirstMs;
        _multiShotDue = Tune::kMultiShotFirstMs;
        _shootDue = Tune::kShootEveryMs;
        BossMechanics::EncounterOptions options;
        options.bossStateId = SLOT_VYLETONGUE;
        Mechanic::BeginEncounter(me, options);
        _arena.Engage(me);
        OnBossPull(me, kKey);
        Describe();
        Glint();
        Talk(YELL_VY_AGGRO);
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
        LogFiring(me, kKey, "death", uint32(_fightMs), Acore::StringFormat("killer={} vanishes={} barrages={} "
            "pops={} images={} ambushes={} backstabs={}", killer ? killer->GetName() : "none", _vanishes, _barrages,
            _pops, _imagesTotal, _ambushes, _backstabs));
        _bars.Reset();
        Cleanup();
        BossAI::JustDied(killer);
    }

    // R-1-A M1: the cloud looks and the Smoke Stalkers live in _helpers only (Cleanup despawns them), never zoned.
    void JustSummoned(Creature* summon) override
    {
        if (summon && JoinsHisFight(summon->GetEntry()))
            BossAI::JustSummoned(summon);
    }

    void SummonedCreatureDies(Creature* summon, Unit* killer) override
    {
        if (summon && summon->GetEntry() == NPC_VY_IMAGE)
            Pop(summon, killer);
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
        if (_vanished)
        {
            // Hidden for 2 s (untargetable, threat kept): the smoke and the images go on; no victim update, as
            // Deadmines VanCleef's vanish.
            if (!me->IsEngaged())
            {
                EndVanish();
                return;
            }
            _fightMs += diff;
            UpdateWorld(diff);
            if (_fightMs >= _reappearAt)
                Reappear();
            return;
        }
        if (!UpdateVictim())
            return;
        _fightMs += diff;
        if (!_arena.Update(me, diff))
            return;     // off the arena, or nobody on it for 10 s: evading

        if (auto r = _bars.Check(me))     // every tick, before any gate (rule 86, W14)
            OnBarEnded(*r);
        UpdateWorld(diff);

        if (_fightMs >= _multiShotDue)
            MultiShot();
        if (_bars.Busy(me))
            return;     // he stands still for the Barrage bar
        if (_fightMs >= _vanishDue)
        {
            StartVanish();
            return;
        }
        if (_fightMs >= _barrageDue)
            StartBarrage();
        if (_bars.Busy(me))
            return;
        ShootOrMelee();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // `.dbtest mara vyletongue` entry points
    // ----------------------------------------------------------------------------------------------------------------
    enum class TestMechanic : uint8
    {
        Vanish,
        Barrage,
        MultiShot,
        Cloud,
        Image,
    };

    // Empty: fired. Otherwise the reason it was not.
    std::string TestFire(TestMechanic mechanic, Player* gm)
    {
        if (!me->IsAlive())
            return "Lord Vyletongue is dead.";
        if (mechanic == TestMechanic::Cloud)
        {
            if (!gm)
                return "No player to drop the cloud on.";
            AddCloud(gm->GetPosition(), false, "test");
            return {};
        }
        if (!me->IsEngaged())
            return "Pull Lord Vyletongue first (the fight's clock and its players).";
        if (_vanished)
            return "He is vanished: wait 2 s.";
        switch (mechanic)
        {
            case TestMechanic::Vanish:
                if (_bars.Busy(me))
                    return "The Barrage bar is casting.";
                StartVanish();
                return {};
            case TestMechanic::Barrage:
                if (_bars.Busy(me))
                    return "A bar is casting.";
                _barrageDue = _fightMs;
                StartBarrage();
                return {};
            case TestMechanic::MultiShot:
                MultiShot();
                return {};
            case TestMechanic::Image:
            {
                if (!gm)
                    return "No player to place the image by.";
                std::optional<Position> at = FloorAt(me, SpotFilter(), DungeonKit::Advance(
                    Vec2{ gm->GetPositionX(), gm->GetPositionY() }, gm->GetOrientation(), 10.f));
                if (!at)
                    return "No floor 10 yd in front of you.";
                SummonImage(*at);
                return {};
            }
            default:
                return "Unknown mechanic.";
        }
    }

    std::string TestState() const
    {
        return Acore::StringFormat("{} fight={}s vanished={} images={} clouds={} next vanish={}s barrage={}s "
            "multi-shot={}s; vanishes={} barrages={} pops={} images-total={} ambushes={} backstabs={}",
            _heroic ? "heroic" : "normal", _fightMs / 1000, _vanished ? "yes" : "no", _images.CountAlive(me),
            _cloudInfo.size(), SecondsTo(_vanishDue), SecondsTo(_barrageDue), SecondsTo(_multiShotDue), _vanishes,
            _barrages, _pops, _imagesTotal, _ambushes, _backstabs);
    }

    bool HeroicNumbers() const { return IsHeroicMap(me); }

private:
    struct Cloud
    {
        ObjectGuid look;                // 302047: the burst and the lasting cloud look
        ObjectGuid stalker;             // 302048: heroic only
        MechanicHandle keepOff;         // heroic: the bots-only 12 yd ring (R-C8 B)
        uint64 nextBackstabMs = 0;      // heroic, on the boss's clock
        bool bomb = false;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // The world tick: smoke, clouds, images
    // ----------------------------------------------------------------------------------------------------------------
    void UpdateWorld(uint32 diff)
    {
        std::vector<ObjectGuid> ambushes;
        _clouds.Update(me, diff, [this, &ambushes](Player* p, uint32 inside)
        {
            OnSmokeTick(p, inside, ambushes);
        });
        PruneStays();
        for (ObjectGuid const& guid : ambushes)
            if (Player* p = ObjectAccessor::GetPlayer(*me, guid))
                Ambush(p);
        UpdateClouds();
        UpdateImages();
    }

    // VY1: a living player inside any cloud, every 250 ms. Unseen refreshed; a Choking stack and hit each new second
    // inside; heroic Ambush past 2 s (queued: the throw runs after the field's pass).
    void OnSmokeTick(Player* p, uint32 inside, std::vector<ObjectGuid>& ambushes)
    {
        if (!CountsAsPlayer(p))
            return;
        if (Aura* unseen = p->GetAura(SPELL_VY_UNSEEN))
            unseen->RefreshDuration();
        else
            me->AddAura(SPELL_VY_UNSEEN, p);
        _unseen.insert(p->GetGUID());

        StayClock& clock = _stays[p->GetGUID()];
        for (uint32 n = NewChokeSeconds(clock, inside); n > 0; --n)
        {
            uint32 const stacks = DungeonKit::AddStacks(p, SPELL_VY_CHOKING, 1, me, Tune::kChokingStackCap);
            int32 const amount = int32(DungeonKit::RefFlatOn(me, p, ChokingHitPct(stacks, _heroic)));
            if (amount > 0)
                me->CastCustomSpell(p, SPELL_VY_CHOKING_HIT, &amount, nullptr, nullptr, true);
        }
        if (AmbushDue(clock, inside, _heroic))
        {
            clock.ambushed = true;
            ambushes.push_back(p->GetGUID());
        }
    }

    // A player no longer inside: the stay ends (a new one starts its own clock) and Unseen goes at once.
    void PruneStays()
    {
        GuidSet inside;
        for (auto const& [raw, ms] : _clouds.Inside())
            inside.insert(ObjectGuid(raw));
        for (auto it = _stays.begin(); it != _stays.end();)
            it = inside.count(it->first) ? std::next(it) : _stays.erase(it);
        for (auto it = _unseen.begin(); it != _unseen.end();)
        {
            if (inside.count(*it))
            {
                ++it;
                continue;
            }
            if (Player* p = ObjectAccessor::GetPlayer(*me, *it))
                p->RemoveAurasDueToSpell(SPELL_VY_UNSEEN);
            it = _unseen.erase(it);
        }
    }

    // A cloud's life ran out: its look, stalker and ring go. Heroic: each live cloud's Backstab.
    void UpdateClouds()
    {
        uint64 const clock = _clouds.ClockMs();
        for (auto it = _cloudInfo.begin(); it != _cloudInfo.end();)
        {
            DungeonKit::Puddle const* puddle = _clouds.Find(it->first);
            if (!puddle || puddle->Expired(clock))
            {
                if (puddle)
                    _clouds.Remove(me, it->first);
                EndCloud(it->second);
                it = _cloudInfo.erase(it);
                continue;
            }
            if (_heroic && _fightMs >= it->second.nextBackstabMs)
            {
                it->second.nextBackstabMs = _fightMs + Tune::kBackstabEveryMs;
                Backstab(*puddle, it->second);
            }
            ++it;
        }
    }

    void EndCloud(Cloud& cloud)
    {
        if (cloud.keepOff)
            Mechanic::Cancel(me, cloud.keepOff);
        cloud.keepOff = {};
        for (ObjectGuid const& guid : { cloud.look, cloud.stalker })
            if (Creature* c = ObjectAccessor::GetCreature(*me, guid))
                c->DespawnOrUnsummon();
    }

    // VY4: each live image Shoots a random visible player (line of sight from the image) every 2 s.
    void UpdateImages()
    {
        for (Creature* image : _images.Alive(me))
        {
            uint64& due = _imageShotDue[image->GetGUID()];
            if (!due)
                due = _fightMs + Tune::kImageShotEveryMs;
            if (_fightMs < due)
                continue;
            due = _fightMs + Tune::kImageShotEveryMs;
            std::vector<Player*> seen;
            for (Player* p : FightPlayers())
                if (Visible(p, image))
                    seen.push_back(p);
            if (seen.empty())
                continue;
            Player* target = seen[urand(0, uint32(seen.size()) - 1)];
            int32 const amount = int32(DungeonKit::RefFlatOn(me, target, Tune::kImageShotPct(_heroic)));
            image->SetFacingToObject(target);
            image->CastCustomSpell(target, SPELL_VY_IMAGE_SHOT, &amount, nullptr, nullptr, true);
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // VY1 Smoke
    // ----------------------------------------------------------------------------------------------------------------
    void AddCloud(Position const& at, bool bomb, char const* why)
    {
        uint32 const life = CloudLifeMs(bomb, _heroic);
        DungeonKit::PuddleSpec spec;
        spec.radius = Tune::kCloudRadiusYd;
        spec.armAfter = Ms(0);
        spec.life = Ms(life);
        spec.merge = false;
        spec.color = BossMechanics::Color::Green;
        spec.fillTimer = false;
        spec.tag = TAG_VY_SMOKE;
        DungeonKit::PuddleSet::AddResult const added = _clouds.Add(me, at, spec);
        if (!added.id)
        {
            Log("cloud-refused", Acore::StringFormat("why={} at={:.1f},{:.1f}", why, at.GetPositionX(),
                at.GetPositionY()));
            return;
        }
        Cloud cloud;
        cloud.bomb = bomb;
        cloud.nextBackstabMs = _fightMs + Tune::kBackstabEveryMs;
        if (TempSummon* look = me->SummonCreature(NPC_VY_CLOUD, at, TEMPSUMMON_TIMED_DESPAWN, life))
        {
            // The look stays on its zone: never zoned in (JustSummoned), passive and rooted besides (R-1-A M1).
            look->SetReactState(REACT_PASSIVE);
            look->SetControlled(true, UNIT_STATE_ROOT);
            look->CastSpell(look, SPELL_VY_SMOKE_BURST, true);
            look->CastSpell(look, SPELL_VY_SMOKE_CLOUD, true);
            _helpers.Add(look);
            cloud.look = look->GetGUID();
        }
        if (_heroic && me->IsEngaged())
        {
            if (TempSummon* stalker = me->SummonCreature(NPC_VY_STALKER, at, TEMPSUMMON_MANUAL_DESPAWN))
            {
                stalker->SetVirtualItem(0, Tune::kStalkerWeapon);
                _helpers.Add(stalker);
                cloud.stalker = stalker->GetGUID();
            }
            // Bots keep 6 yd off the cloud outside their claim window (spec Bots): ranged and healers; the tank
            // and melee follow him wherever he stands (designer question 2).
            BossMechanics::Eligibility far;
            far.roles = BossMechanics::Role::Ranged | BossMechanics::Role::Healer;
            MechanicRef ring = Mechanic::Circle(me, at, Tune::kKeepOffYd, Ms(0));
            if (ring.IsValid())
            {
                ring.Persistent(Ms(life), Ms(0)).NoTelegraph().Eligible(far).Within(FloorBounds(SLOT_VYLETONGUE))
                    .Tag(TAG_VY_KEEP_OFF);
                cloud.keepOff = ring.Handle();
            }
        }
        _cloudInfo[added.id] = cloud;
        Log("cloud", Acore::StringFormat("why={} id={} at={:.1f},{:.1f} life={}ms clouds={} tag={}", why, added.id,
            at.GetPositionX(), at.GetPositionY(), life, _cloudInfo.size(), uint32(TAG_VY_SMOKE)));
        // A cloud that forms while the bar casts is a shelter too (CLEAR4 run 3: an image popped 0.3 s into the
        // cast and its cloud was never offered; the only shelter was 42 yd off). Register the set again.
        if (_barrageLandMs && _clouds.ClockMs() < _barrageLandMs)
        {
            ClearShelters();
            RegisterShelters();
        }
    }

    bool Unseen(Unit const* u) const
    {
        return _clouds.Contains(u);
    }

    // "He can see": alive, on the map, not inside a cloud, in line of sight of the shooter (designer question 1).
    bool Visible(Player* p, WorldObject const* shooter) const
    {
        return CountsAsPlayer(p) && p->IsInMap(me) && !Unseen(p) && shooter && shooter->IsWithinLOSInMap(p);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // VY2 Vanish
    // ----------------------------------------------------------------------------------------------------------------
    void StartVanish()
    {
        _vanishDue = _fightMs + Tune::kVanishEveryMs;
        ++_vanishes;
        uint32 const left = _images.CountAlive(me);
        AddCloud(me->GetPosition(), true, "bomb");
        Talk(EMOTE_VY_VANISH);
        DoCastSelf(SPELL_VY_VANISH, true);
        me->InterruptNonMeleeSpells(false);
        me->AttackStop();
        me->StopMoving();
        me->GetMotionMaster()->Clear();
        me->GetMotionMaster()->MoveIdle();
        me->SetUnitFlag(UNIT_FLAG_NOT_SELECTABLE | UNIT_FLAG_NON_ATTACKABLE);
        me->SetVisible(false);
        _vanished = true;
        _reappearAt = _fightMs + Tune::kVanishHiddenMs;
        // Tag 1245 (drill only): the images still standing as he vanishes.
        Log("vanish", Acore::StringFormat("n={} images-left={} tag={}", _vanishes, left,
            uint32(TAG_VY_IMAGE_LEFT)));
    }

    // Undo only what StartVanish did (where he stands stays).
    void EndVanish()
    {
        if (!_vanished)
            return;
        _vanished = false;
        me->RemoveUnitFlag(UNIT_FLAG_NOT_SELECTABLE | UNIT_FLAG_NON_ATTACKABLE);
        me->SetVisible(true);
    }

    // The 2 s are up: him at one of three floor cells 12+ yd apart, an image at each of the others (the cap allowing).
    void Reappear()
    {
        std::vector<Position> spots = PickSpots();
        if (spots.empty())
            spots.push_back(me->GetPosition());
        uint32 const mine = urand(0, uint32(spots.size()) - 1);
        Unit* victim = me->GetVictim() ? me->GetVictim() : me->SelectVictim();
        Position at = spots[mine];
        float const facing = victim ? at.GetAbsoluteAngle(victim) : me->GetOrientation();
        me->NearTeleportTo(at.GetPositionX(), at.GetPositionY(), at.GetPositionZ(), facing);
        EndVanish();
        DoCastSelf(SPELL_VY_VANISH, true);
        Glint();

        uint32 const standing = _images.CountAlive(me);
        uint32 const add = ImagesToAdd(_heroic, standing);
        if (CeilingBinds(_heroic, standing) && !_ceilingLogged)
        {
            _ceilingLogged = true;
            Log("image-ceiling", Acore::StringFormat("standing={} ceiling={} (heroic is uncapped by design; RB-121)",
                standing, Tune::kImageCap.heroic));
        }
        uint32 added = 0;
        for (uint32 i = 0; i < uint32(spots.size()) && added < add; ++i)
        {
            if (i == mine)
                continue;
            if (SummonImage(spots[i]))
                ++added;
        }
        if (victim && me->IsEngaged())
            AttackStart(victim);
        _shootDue = std::max(_shootDue, _fightMs + 500);
        Log("reappear", Acore::StringFormat("at={:.1f},{:.1f} spots={} images-added={} standing={}",
            at.GetPositionX(), at.GetPositionY(), spots.size(), added, standing + added));
    }

    MaraudonRework::FloorFilter SpotFilter() const
    {
        MaraudonRework::FloorFilter filter = FloorFilterFor(SLOT_VYLETONGUE, kVyletongueSpawn.z);
        filter.zBand = Tune::kFloorZBandYd;
        return filter;
    }

    // A floor cell with kSpotClearanceYd of floor round it (eight probes, each within 1.5 yd of its height).
    std::optional<Position> ClearCell(MaraudonRework::FloorFilter const& filter, Vec2 c) const
    {
        std::optional<Position> cell = FloorAt(me, filter, c);
        if (!cell)
            return std::nullopt;
        float const r = Tune::kSpotClearanceYd;
        float const k = r * 0.70710678f;
        for (Vec2 const& d : { Vec2{ r, 0.f }, Vec2{ -r, 0.f }, Vec2{ 0.f, r }, Vec2{ 0.f, -r }, Vec2{ k, k },
                 Vec2{ k, -k }, Vec2{ -k, k }, Vec2{ -k, -k } })
        {
            std::optional<Position> probe = FloorAt(me, filter, Vec2{ c.x + d.x, c.y + d.y });
            if (!probe || std::fabs(probe->GetPositionZ() - cell->GetPositionZ()) > Tune::kSpotFlatYd)
                return std::nullopt;
        }
        return cell;
    }

    // Three spots: uniform floor cells of his alcove (outside the clouds when there are enough), then one triple
    // 12+ yd apart picked uniformly among the valid ones (rule 82); none valid: the widest triple (logged).
    std::vector<Position> PickSpots()
    {
        MaraudonRework::FloorFilter const filter = SpotFilter();
        std::vector<Position> clear;
        std::vector<Position> smoky;
        for (uint32 attempt = 0; attempt < Tune::kSpotAttempts && clear.size() < Tune::kSpotCandidates; ++attempt)
        {
            Vec2 const c{ frand(Tune::kSpotMinX, Tune::kSpotMaxX), frand(Tune::kSpotMinY, Tune::kSpotMaxY) };
            std::optional<Position> cell = ClearCell(filter, c);
            if (!cell)
                continue;
            (_clouds.Contains(*cell) ? smoky : clear).push_back(*cell);
        }
        if (clear.size() < 3)
            clear.insert(clear.end(), smoky.begin(), smoky.end());
        std::vector<Vec2> plane;
        for (Position const& p : clear)
            plane.push_back(Vec2{ p.GetPositionX(), p.GetPositionY() });
        std::vector<Triple> const valid = ValidTriples(plane, Tune::kSpotApartYd);
        std::optional<Triple> pick;
        if (!valid.empty())
            pick = valid[urand(0, uint32(valid.size()) - 1)];
        else
        {
            pick = WidestTriple(plane);
            Log("spots-fallback", Acore::StringFormat("cells={} widest={:.1f}", plane.size(),
                pick ? MinPairYd(plane, *pick) : 0.f));
        }
        if (!pick)
            return clear;   // fewer than three cells: what there is
        return { clear[(*pick)[0]], clear[(*pick)[1]], clear[(*pick)[2]] };
    }

    void Glint()
    {
        if (me->IsAlive() && !me->HasAura(SPELL_VY_GLINT))
            DoCastSelf(SPELL_VY_GLINT, true);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // VY4 Vyle Image
    // ----------------------------------------------------------------------------------------------------------------
    bool SummonImage(Position const& at)
    {
        TempSummon* image = me->SummonCreature(NPC_VY_IMAGE, at, TEMPSUMMON_MANUAL_DESPAWN);
        if (!image)
            return false;
        _images.Add(image);
        ++_imagesTotal;
        image->SetMaxHealth(Tune::kImageHealth(_heroic));
        image->SetFullHealth();
        for (uint32 slot = 0; slot < 3; ++slot)
            image->SetVirtualItem(slot, me->GetVirtualItemId(slot));    // Clone Me! would copy the display only
        image->CastSpell(image, SPELL_VY_VANISH, true);
        if (Unit* victim = me->GetVictim())
            image->SetFacingToObject(victim);
        _imageShotDue[image->GetGUID()] = _fightMs + Tune::kImageShotEveryMs;
        // F37: the tank and melee keep 5 yd off a live image (its pop stuns); bots only.
        BossMechanics::Eligibility close;
        close.roles = BossMechanics::Role::Tank | BossMechanics::Role::Melee;
        MechanicRef circle = Mechanic::Circle(me, static_cast<Unit const*>(image), Tune::kImageCircleYd, Ms(0));
        if (circle.IsValid())
        {
            circle.Persistent(DungeonKit::PuddleField::kWholeFight, Ms(0)).NoTelegraph().Eligible(close)
                .Within(FloorBounds(SLOT_VYLETONGUE)).Tag(TAG_VY_IMAGE_CIRCLE);
            _imageCircles[image->GetGUID()] = circle.Handle();
        }
        return true;
    }

    // An image died: a cloud where it stood and a 2 s stun on every player within 5 yd (the tank too, rule 93).
    void Pop(Creature* image, Unit* killer)
    {
        ObjectGuid const guid = image->GetGUID();
        if (!_images.Contains(guid))
            return;
        _images.Remove(guid);
        _imageShotDue.erase(guid);
        auto const circle = _imageCircles.find(guid);
        if (circle != _imageCircles.end())
        {
            Mechanic::Cancel(me, circle->second);
            _imageCircles.erase(circle);
        }
        ++_pops;
        Position const at = image->GetPosition();
        if (me->IsEngaged())
            AddCloud(at, false, "pop");
        GuidSet stunned;
        for (Player* p : FightPlayers())
            if (p->GetExactDist2d(at.GetPositionX(), at.GetPositionY()) <= Tune::kPopRadiusYd
                && std::fabs(p->GetPositionZ() - at.GetPositionZ()) <= 4.f)
                stunned.insert(p->GetGUID());
        if (!stunned.empty())
        {
            DungeonKit::RegistryHitSpec spec;
            spec.pct = 0.f;
            spec.rider = SPELL_VY_POP_STUN;
            spec.weakened = false;
            spec.tag = TAG_VY_POP;
            DungeonKit::RegistryHit(me, stunned, spec);
        }
        image->DespawnOrUnsummon(Ms(Tune::kImageCorpseMs));
        Log("pop", Acore::StringFormat("n={} killer={} stunned={} images={} tag={}", _pops,
            killer ? killer->GetName() : "none", stunned.size(), _images.CountAlive(me), uint32(TAG_VY_POP)));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // VY3 Barrage
    // ----------------------------------------------------------------------------------------------------------------
    void StartBarrage()
    {
        DungeonKit::BarStart const start = _bars.Start(me, nullptr, kBarrageBar);
        if (start != DungeonKit::BarStart::Started)
        {
            _barrageDue = _fightMs + DungeonKit::BarLatch::RetryMs(kBarrageBar);
            return;
        }
        _barrageDue = _fightMs + Tune::kBarrageEveryMs;
        ++_barrages;
        Talk(EMOTE_VY_BARRAGE);
        _barrageLandMs = _clouds.ClockMs() + Tune::kBarrageCastMs;
        RegisterShelters();
    }

    // One get-in Soak per cloud alive past the resolve that is some player's nearest (NearestShelters, R-C8 A),
    // eligible to those players only, room for all of them, one claim a bot. Bots step in for the last lead ms and out right after (BM-MA1); the cloud, the clouds it overlaps and the keep-off
    // rings round it are lifted for the claimer (rule 88: the shelter is a hazard by design, paid by the lift).
    // Called at the bar's start and again for a cloud formed mid-cast (AddCloud): the soaks end when the bar lands.
    void RegisterShelters()
    {
        uint64 const now = _clouds.ClockMs();
        if (now >= _barrageLandMs)
            return;
        uint32 const untilLand = uint32(_barrageLandMs - now);
        uint64 const resolve = _barrageLandMs + Tune::kCloudAliveMarginMs;
        std::vector<DungeonKit::Puddle> alive;
        for (DungeonKit::Puddle const& p : _clouds.All())
            if (p.Armed(now) && !p.Expired(resolve))
                alive.push_back(p);
        std::vector<Player*> const fighters = FightPlayers();
        uint32 const players = uint32(fighters.size());
        uint32 const lead = Tune::kBarrageLeadMs(_heroic);
        std::vector<ShelterPoint> at;
        for (Player* p : fighters)
            at.push_back(ShelterPoint{ p->GetPositionX(), p->GetPositionY(), p->GetPositionZ() });
        std::vector<ShelterPoint> clouds;
        for (DungeonKit::Puddle const& c : alive)
            clouds.push_back(ShelterPoint{ c.center.x, c.center.y, c.z });
        std::vector<std::size_t> const pick = NearestShelters(at, clouds);
        std::vector<GuidSet> takers(alive.size());
        for (std::size_t k = 0; k < pick.size(); ++k)
            takers[pick[k]].insert(fighters[k]->GetGUID());
        for (std::size_t i = 0; i < alive.size(); ++i)
        {
            if (takers[i].empty())
                continue;
            DungeonKit::Puddle const& c = alive[i];
            MechanicRef soak = Mechanic::Soak(me, DungeonKit::ToPosition(c.center, c.z),
                Tune::kBarrageSoakRadiusYd, uint8(std::min<std::size_t>(takers[i].size(), 255)), Ms(untilLand));
            if (!soak.IsValid())
                continue;
            BossMechanics::Eligibility mine;
            mine.carriers = takers[i];
            soak.Eligible(mine);
            // MustMeet: a spot short of the shelter ranks behind every spot in it, so a late claimer walks in
            // instead of holding at 0 yd (CLEAR5 DIAG-FALLBACK, CP-8: the Fallback's 32 nearest scans never
            // reached the shelter, and a path through an expiring, unlifted cloud ranked staying first).
            soak.OneClaimPerBot().ClaimWindow(Ms(lead), Ms(Tune::kBarrageStayMs)).MustMeet()
                .MissedSoak(BossMechanics::MissedSoakMode::Never).Color(BossMechanics::Color::Green)
                .Within(FloorBounds(SLOT_VYLETONGUE)).Tag(TAG_VY_BARRAGE_SOAK);
            for (DungeonKit::Puddle const& d : alive)
            {
                float const apart = DungeonKit::Distance(c.center, d.center);
                if (apart < c.radius + d.radius)
                    if (MechanicHandle zone = _clouds.ZoneOf(d.id))
                        soak.LiftForClaimer(zone);
            }
            for (auto const& [id, cloud] : _cloudInfo)
            {
                DungeonKit::Puddle const* d = _clouds.Find(id);
                if (cloud.keepOff && d && DungeonKit::Distance(c.center, d->center)
                    < Tune::kBarrageSoakRadiusYd + Tune::kKeepOffYd)
                    soak.LiftForClaimer(cloud.keepOff);
            }
            _soaks.push_back(soak.Handle());
        }
        Log("barrage", Acore::StringFormat(
            "n={} shelters={} clouds={} lead={}ms stay={}ms players={} land-in={}ms tag={}", _barrages,
            _soaks.size(), alive.size(), lead, Tune::kBarrageStayMs, players, untilLand, uint32(TAG_VY_BARRAGE_SOAK)));
    }

    void ClearShelters()
    {
        for (MechanicHandle const& h : _soaks)
            if (h)
                Mechanic::Cancel(me, h);
        _soaks.clear();
    }

    void OnBarEnded(DungeonKit::BarResult const& r)
    {
        if (r.tag != TAG_VY_BARRAGE_BAR)
            return;
        if (r.Landed())
        {
            LandBarrage();
            return;
        }
        ClearShelters();
        _barrageLandMs = 0;
        if (r.retryMs)
            _barrageDue = _fightMs + r.retryMs;
        Log("barrage-lost", Acore::StringFormat("end={} retry={}ms", uint32(r.end), r.retryMs));
    }

    // The bar landed: 75% (heroic 90%, R-C5 A) on every player he can see; no Weakened (a large hit).
    void LandBarrage()
    {
        _soaks.clear();     // the shelters resolve at their own timer
        _barrageLandMs = 0;
        GuidSet seen;
        uint32 hidden = 0;
        for (Player* p : FightPlayers())
        {
            if (Visible(p, me))
                seen.insert(p->GetGUID());
            else
                ++hidden;
        }
        if (!seen.empty())
        {
            float const pct = Tune::kBarragePct(_heroic);
            DungeonKit::RegistryHitSpec spec;
            spec.pct = pct;
            spec.tankPct = pct;
            spec.school = kSchoolArcane;
            spec.spellId = SPELL_VY_BARRAGE;
            spec.weakened = false;
            spec.tag = TAG_VY_BARRAGE;
            DungeonKit::RegistryHit(me, seen, spec);
        }
        Log("barrage-land", Acore::StringFormat("hit={} hidden={} pct={:.0f} tag={}", seen.size(), hidden,
            Tune::kBarragePct(_heroic), uint32(TAG_VY_BARRAGE)));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // VY5 Multi-Shot, Shoot and melee
    // ----------------------------------------------------------------------------------------------------------------
    void MultiShot()
    {
        _multiShotDue = _fightMs + Tune::kMultiShotEveryMs;
        uint32 hits = 0;
        for (Player* p : FightPlayers())
        {
            if (!Visible(p, me))
                continue;
            int32 const amount = int32(DungeonKit::RefFlatOn(me, p, Tune::kMultiShotPct(_heroic)));
            me->CastCustomSpell(p, SPELL_VY_MULTI_SHOT, &amount, nullptr, nullptr, true);
            ++hits;
        }
        Log("multi-shot", Acore::StringFormat("hits={} pct={:.0f} tag={}", hits, Tune::kMultiShotPct(_heroic),
            uint32(TAG_VY_PULSE)));
    }

    // He melees a visible tank in reach; otherwise Shoot (16100) every 2 s at the tank, or, when the tank is inside a
    // cloud, at the next visible player on his threat list.
    void ShootOrMelee()
    {
        Unit* victim = me->GetVictim();
        if (!victim)
            return;
        Player* tank = victim->ToPlayer();
        bool const tankSeen = !tank || Visible(tank, me);
        if (tankSeen && me->IsWithinMeleeRange(victim))
        {
            DoMeleeAttackIfReady();
            return;
        }
        if (_fightMs < _shootDue)
            return;
        _shootDue = _fightMs + Tune::kShootEveryMs;
        Unit* target = tankSeen ? victim : NextVisible(victim);
        if (!target)
            return;
        me->SetFacingToObject(target);
        me->CastSpell(target, SPELL_STOCK_SHOOT, false);
    }

    Player* NextVisible(Unit const* skip) const
    {
        for (ThreatReference const* ref : me->GetThreatMgr().GetSortedThreatList())
        {
            Unit* unit = ref->GetVictim();
            Player* p = unit ? unit->ToPlayer() : nullptr;
            if (p && p != skip && Visible(p, me))
                return p;
        }
        return nullptr;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Heroic: Ambush and Backstab
    // ----------------------------------------------------------------------------------------------------------------
    // VY6: inside a cloud more than 2 s: 80% and thrown 10 yd on, out of the cloud (no Weakened: a large hit).
    void Ambush(Player* p)
    {
        if (!CountsAsPlayer(p))
            return;
        ++_ambushes;
        DungeonKit::RegistryHitSpec spec;
        spec.pct = Tune::kAmbushPct;
        spec.tankPct = Tune::kAmbushPct;
        spec.school = kSchoolPhysical;
        spec.spellId = SPELL_VY_AMBUSH;
        spec.weakened = false;
        spec.tag = TAG_VY_AMBUSH;
        DungeonKit::RegistryHit(me, GuidSet{ p->GetGUID() }, spec);
        if (_ambushes == 1)
            Talk(EMOTE_VY_AMBUSH);

        std::optional<uint32> const id = _clouds.PuddleAt(p->GetPosition());
        DungeonKit::Puddle const* cloud = id ? _clouds.Find(*id) : nullptr;
        bool thrown = false;
        if (cloud)
        {
            Vec2 const at{ p->GetPositionX(), p->GetPositionY() };
            float const out = DungeonKit::Distance(cloud->center, at) + Tune::kAmbushThrowYd;
            MaraudonRework::FloorFilter filter = SpotFilter();
            filter.minFromCenterYd = cloud->radius + 1.f;
            std::optional<Position> dest = FloorAtBearing(me, filter, cloud->center,
                DungeonKit::BearingTo(cloud->center, at), out);
            if (dest)
            {
                DungeonKit::JumpTo(p, *dest, Tune::kAmbushSpeedXY, Tune::kAmbushSpeedZ);
                thrown = true;
            }
        }
        Log("ambush", Acore::StringFormat("n={} on={} thrown={} tag={}", _ambushes, p->GetName(),
            thrown ? "yes" : "no", uint32(TAG_VY_AMBUSH)));
    }

    // VY7: the cloud's stalker hits the nearest visible player within 6 yd of the cloud (12 yd of its center, R-C8 B).
    void Backstab(DungeonKit::Puddle const& puddle, Cloud const& cloud)
    {
        Creature* stalker = ObjectAccessor::GetCreature(*me, cloud.stalker);
        Creature* look = ObjectAccessor::GetCreature(*me, cloud.look);
        WorldObject const* eye = stalker ? static_cast<WorldObject const*>(stalker) : look;
        if (!eye)
            return;
        Player* nearest = nullptr;
        float best = Tune::kKeepOffYd;
        for (Player* p : FightPlayers())
        {
            float const d = DungeonKit::Distance(puddle.center, Vec2{ p->GetPositionX(), p->GetPositionY() });
            if (d <= best && std::fabs(p->GetPositionZ() - puddle.z) <= 4.f && Visible(p, eye))
            {
                best = d;
                nearest = p;
            }
        }
        if (!nearest)
            return;
        ++_backstabs;
        DungeonKit::RegistryHitSpec spec;
        spec.pct = Tune::kBackstabPct;
        spec.tankPct = Tune::kBackstabPct;
        spec.school = kSchoolPhysical;
        spec.spellId = SPELL_VY_BACKSTAB;
        spec.weakened = false;
        spec.tag = TAG_VY_BACKSTAB;
        DungeonKit::RegistryHit(me, GuidSet{ nearest->GetGUID() }, spec);
        Log("backstab", Acore::StringFormat("n={} on={} yd={:.1f} tag={}", _backstabs, nearest->GetName(), best,
            uint32(TAG_VY_BACKSTAB)));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Helpers
    // ----------------------------------------------------------------------------------------------------------------
    // The bots: ranged pop images first, then him; melee and the tank ignore images; nobody kicks or dispels. The
    // stalkers and the cloud looks are never targets.
    void Describe()
    {
        BossMechanics::Descriptor d;
        d.targets.emplace_back(NPC_VY_IMAGE, int8(3), BossMechanics::Who::Ranged);
        d.ignores.push_back(BossMechanics::IgnoreEntry(NPC_VY_IMAGE).For(BossMechanics::Who::Melee));
        d.ignores.push_back(BossMechanics::IgnoreEntry(NPC_VY_IMAGE).For(BossMechanics::Who::Tank));
        d.ignores.emplace_back(NPC_VY_STALKER);
        d.ignores.emplace_back(NPC_VY_CLOUD);
        Mechanic::Describe(me, std::move(d));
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

    uint64 SecondsTo(uint64 due) const
    {
        return due > _fightMs ? (due - _fightMs) / 1000 : 0;
    }

    void Log(char const* what, std::string const& detail) const
    {
        LogFiring(me, kKey, what, uint32(_fightMs), detail);
    }

    // RB-1: every aura, shape, helper, latch and clock of a pull, in one place (reset, evade, death, a new pull).
    void Cleanup()
    {
        ClearShelters();
        for (auto const& [guid, h] : _imageCircles)
            if (h)
                Mechanic::Cancel(me, h);
        _imageCircles.clear();
        for (auto& [id, cloud] : _cloudInfo)
            EndCloud(cloud);
        _cloudInfo.clear();
        _clouds.Clear(me);
        if (me->IsAlive())
            _bars.Cancel(me);
        _bars.Reset();
        _images.DespawnAll(me);
        _images.Clear();
        _helpers.DespawnAll(me);
        _helpers.Clear();
        if (me->IsInWorld())
            for (auto const& ref : me->GetMap()->GetPlayers())
                if (Player* p = ref.GetSource())
                {
                    p->RemoveAurasDueToSpell(SPELL_VY_UNSEEN);
                    p->RemoveAurasDueToSpell(SPELL_VY_CHOKING);
                }
        _stays.clear();
        _unseen.clear();
        _imageShotDue.clear();
        EndVanish();
        _vanishDue = 0;
        _barrageDue = 0;
        _barrageLandMs = 0;
        _multiShotDue = 0;
        _shootDue = 0;
        _reappearAt = 0;
        _vanishes = 0;
        _barrages = 0;
        _pops = 0;
        _imagesTotal = 0;
        _ambushes = 0;
        _backstabs = 0;
        _ceilingLogged = false;
        _arena.Reset();
    }

    DungeonKit::ArenaGuard _arena;
    DungeonKit::PuddleField _clouds{ Milliseconds(Tune::kTickMs) };
    DungeonKit::BarLatch _bars{ kLogDungeon, kKey };
    MaraudonShared::SummonSet _images;              // rule 87: every live Vyle Image
    MaraudonShared::SummonSet _helpers;             // the cloud looks and the Smoke Stalkers
    std::map<uint32, Cloud> _cloudInfo;             // by PuddleField id
    std::map<ObjectGuid, StayClock> _stays;
    GuidSet _unseen;
    std::map<ObjectGuid, MechanicHandle> _imageCircles;
    std::map<ObjectGuid, uint64> _imageShotDue;
    std::vector<MechanicHandle> _soaks;
    uint64 _fightMs = 0;                    // ms since the pull: every timer of the fight
    uint64 _vanishDue = 0;
    uint64 _barrageDue = 0;
    uint64 _barrageLandMs = 0;              // the clouds' clock when the casting bar lands; 0: no bar
    uint64 _multiShotDue = 0;
    uint64 _shootDue = 0;
    uint64 _reappearAt = 0;
    uint32 _vanishes = 0;
    uint32 _barrages = 0;
    uint32 _pops = 0;
    uint32 _imagesTotal = 0;
    uint32 _ambushes = 0;
    uint32 _backstabs = 0;
    bool _heroic = false;
    bool _vanished = false;
    bool _ceilingLogged = false;
};

// ---------------------------------------------------------------------------------------------------------------------
// 302046 Vyle Image: his look and gear (the boss copies his weapons onto it), rooted, never melees or walks home; the
// boss shoots through it and pops it (SummonedCreatureDies). Rule 29 every tick.
// ---------------------------------------------------------------------------------------------------------------------
struct npc_vyle_image_rework : public ScriptedAI
{
    explicit npc_vyle_image_rework(Creature* creature) : ScriptedAI(creature)
    {
    }

    void Reset() override
    {
        me->SetReactState(REACT_PASSIVE);
        me->SetControlled(true, UNIT_STATE_ROOT);
    }

    void AttackStart(Unit* /*who*/) override { }
    void EnterEvadeMode(EvadeReason /*why*/) override { }

    void UpdateAI(uint32 /*diff*/) override
    {
        MaraudonRework::NoAssist(me);       // rule 29: every boss add, every tick
    }
};

// ---------------------------------------------------------------------------------------------------------------------
// 302048 Smoke Stalker (heroic): prowls its cloud, stealthed, never fought (unattackable, not selectable); the boss's
// Backstab is its strike. Rule 29 every tick.
// ---------------------------------------------------------------------------------------------------------------------
struct npc_smoke_stalker_rework : public ScriptedAI
{
    explicit npc_smoke_stalker_rework(Creature* creature) : ScriptedAI(creature)
    {
    }

    void Reset() override
    {
        me->SetReactState(REACT_PASSIVE);
        if (!me->HasAura(SPELL_STOCK_STEALTH))
            me->CastSpell(me, SPELL_STOCK_STEALTH, true);
    }

    void IsSummonedBy(WorldObject* /*summoner*/) override
    {
        me->SetHomePosition(me->GetPosition());
        me->GetMotionMaster()->MoveRandom(Tune::kStalkerRoamYd);
    }

    void AttackStart(Unit* /*who*/) override { }
    void MoveInLineOfSight(Unit* /*who*/) override { }
    void EnterEvadeMode(EvadeReason /*why*/) override { }

    void UpdateAI(uint32 /*diff*/) override
    {
        MaraudonRework::NoAssist(me);       // rule 29: every boss add, every tick
    }
};

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest mara vyletongue <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    boss_lord_vyletongue_rework* FindVyletongueAI(ChatHandler* handler)
    {
        Creature* boss = MaraudonTest::FindBoss(handler, Vyletongue::kEntry);
        if (!boss)
            return nullptr;
        auto* ai = boss->IsAIEnabled ? dynamic_cast<boss_lord_vyletongue_rework*>(boss->AI()) : nullptr;
        if (!ai)
            handler->SendErrorMessage("{}",
                "Lord Vyletongue is not running boss_lord_vyletongue_rework (check the ScriptName).");
        return ai;
    }

    bool Fire(ChatHandler* handler, boss_lord_vyletongue_rework::TestMechanic mechanic, char const* what)
    {
        boss_lord_vyletongue_rework* ai = FindVyletongueAI(handler);
        if (!ai)
            return false;
        Player* gm = handler->GetSession() ? handler->GetSession()->GetPlayer() : nullptr;
        std::string const error = ai->TestFire(mechanic, gm);
        if (!error.empty())
        {
            handler->SendErrorMessage("{}", error);
            return false;
        }
        handler->PSendSysMessage("Lord Vyletongue: {} fired ({}).", what, ai->HeroicNumbers() ? "heroic numbers"
            : "normal numbers");
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return MaraudonTest::ShowBossInfo(handler, Vyletongue::kEntry, SLOT_VYLETONGUE);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_lord_vyletongue_rework* ai = FindVyletongueAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("Lord Vyletongue: {}", ai->TestState());
        return true;
    }

    bool HandleVanish(ChatHandler* handler)
    {
        return Fire(handler, boss_lord_vyletongue_rework::TestMechanic::Vanish,
            "Vanish (VY2: the bomb, 2 s hidden, him and the images at three spots)");
    }

    bool HandleBarrage(ChatHandler* handler)
    {
        return Fire(handler, boss_lord_vyletongue_rework::TestMechanic::Barrage,
            "Barrage (VY3: the 4 s bar and a get-in shelter per cloud)");
    }

    bool HandleMultiShot(ChatHandler* handler)
    {
        return Fire(handler, boss_lord_vyletongue_rework::TestMechanic::MultiShot,
            "Multi-Shot (VY5: every visible player)");
    }

    bool HandleCloud(ChatHandler* handler)
    {
        return Fire(handler, boss_lord_vyletongue_rework::TestMechanic::Cloud,
            "a smoke cloud at your feet (VY1; image life)");
    }

    bool HandleImage(ChatHandler* handler)
    {
        return Fire(handler, boss_lord_vyletongue_rework::TestMechanic::Image,
            "a Vyle Image 10 yd in front of you (VY4)");
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",      HandleInfo,      SEC_GAMEMASTER, Console::No },
            { "state",     HandleState,     SEC_GAMEMASTER, Console::No },
            { "vanish",    HandleVanish,    SEC_GAMEMASTER, Console::No },
            { "barrage",   HandleBarrage,   SEC_GAMEMASTER, Console::No },
            { "multishot", HandleMultiShot, SEC_GAMEMASTER, Console::No },
            { "cloud",     HandleCloud,     SEC_GAMEMASTER, Console::No },
            { "image",     HandleImage,     SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_lord_vyletongue_rework()
{
    RegisterDungeonReworkCreatureAI(boss_lord_vyletongue_rework, MaraudonRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_vyle_image_rework, MaraudonRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_smoke_stalker_rework, MaraudonRework::kInstanceScriptName);
    MaraudonTest::RegisterBoss(kKey, TestCommands());
}
