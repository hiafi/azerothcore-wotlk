/*
 * mod-dungeon-bosses, Zul'Gurub D3H: High Priestess Mar'li's hard mode, Two bodies and Into the nest (heroic only;
 * rulings 63, 70, 72, 73, 78-80). Build spec: docs/dungeons/zul-gurub-rework.md "High Priestess Mar'li", "Hard mode",
 * ML15-ML20; HANDOFF section 3.7.3 (hard mode part), section 3.5 rules 1-40 (32: the hard mode shape), section 7 #20 A
 * (the nest point), Df-31 (the nest eggs are creatures). Numbers and pure rules: MarliHardModeLogic.h. Data: apps/
 * dbc-tools source/npcs/zul_gurub/marli_hard_mode.py and the D3H rev (texts).
 *
 * It fights on D3's AI (boss_marli_rework) through MarliFight.h and never edits it: the factory below makes one
 * MarliTwoBodies per hard mode pull (the frame's HardMode(): heroic and the offering the instance latched at the pull;
 * S0 owns the trigger, the kill slot and the loot bit; bots never arm it, Df-9).
 *
 *   ML15 Two bodies     the Avatar of Shadra (301427) walks out of her at the pull; one bar for both
 *                       (DungeonKit::SharedHealthPool, 335,000 a player); D3's spider kit comes from the Avatar
 *                       (SetSpiderCaster; Corrosive, Poison Shock and Web Spray from the pull), she stays a troll with
 *                       the troll kit the whole fight (KitSwitches); the wraps stay on D3's grid
 *   ML13 (HM)           8 s after a wrap the Avatar bites its tank for three Corrosive stacks and feeds on a cocoon
 *                       (20% a second, the bar +1%), until the cocoon opens, 60 s or 40%; its cocoon is first to kill
 *   ML16 Kinship        within 20 yd of each other both deal +50% (215670); bots: the Avatar's tank parks it 30 yd off
 *   ML17 Mend           her 3 s cast (kick) at cycle offsets 5 s and 27 s heals the bar 3% (spell_zg_marli_mend)
 *   ML18 Into the nest  at 40% both walk to the nest and root 22 yd apart; the raid is hauled in (one hop each); a
 *                       ring of 31 eggs at 20 yd and 1 loose egg per 2 players (301428 under the stock egg object,
 *                       one ZoneSet); an egg hatches a Spawn on a Poison Shock within 5 yd or a player within 3 yd for
 *                       3 s; Web Spray, To the nest, the mother feeds and Webbers stop; Bursters and Leapers still come
 *                       25 s after each wrap, from outside the ring
 *   ML19 Nest shocks    the Volley's beats become Poison Shock on 1 per 5, on top of the Avatar's own every 8 s (both
 *                       ours in the nest: each landing hatches the eggs within 5 yd)
 *   ML20                8:00 (ruling 80): every nest egg left hatches, the Avatar enrages with her
 *
 * Every firing logs one INFO line "zg marli hm-<mechanic> ... hp=<pct>" through D3's FightLog (rule 40). `.dbtest zg
 * marlihm <sub>` prints the state or fires one piece now (logged "hm-test").
 */

#include "BossMechanics.h"
#include "Chat.h"
#include "ChatCommand.h"
#include "Containers.h"
#include "Creature.h"
#include "CreatureAI.h"
#include "DungeonKit.h"
#include "DungeonKitPool.h"
#include "DungeonKitRaidCount.h"
#include "GameObject.h"
#include "InstanceScript.h"
#include "Map.h"
#include "MarliFight.h"
#include "MarliHardModeLogic.h"
#include "MarliLogic.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "PassiveAI.h"
#include "Player.h"
#include "Random.h"
#include "ScriptedCreature.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "ZulGurubKit.h"
#include "ZulGurubRework.h"
#include "ZulGurubTestCommand.h"
#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <vector>

using namespace Acore::ChatCommands;
using namespace ZulGurubRework;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;
using ZgMarli::Kit;
using ZgMarli::KitSwitches;
using ZgMarli::MarliFight;
namespace HM = ZgMarliHardMode;
namespace ML = ZgMarli;

namespace
{
    uint32 constexpr kWalkPoint = 1;

    Milliseconds Ms(uint32 ms)
    {
        return Milliseconds(ms);
    }

    BossMechanics::Color constexpr kEggColor = BossMechanics::Color::Red;     // Df-24: the default
    BossMechanics::Color constexpr kHitColor = BossMechanics::Color::Red;

    // Players only, never a wrapped one (rule 14; D3's eligibility).
    BossMechanics::Eligibility FightEligibility()
    {
        BossMechanics::Eligibility e;
        e.excludeAuras = { ML::SPELL_SILK_WRAP };
        e.playersOnly = true;
        return e;
    }

    // A point of the nest on the map's floor (rule 19, 29): the map's height there when it is within the tolerance of
    // the nest's, else the nest's.
    Position FloorAt(WorldObject const* ref, HM::Point2 p)
    {
        float z = ref->GetMapHeight(p.x, p.y, HM::Tune::kNestZ + 5.f);
        if (z <= INVALID_HEIGHT || std::fabs(z - HM::Tune::kNestZ) > HM::Tune::kFloorToleranceYd)
            z = HM::Tune::kNestZ;
        return Position(p.x, p.y, z);
    }

    // A point near her spawn on the floor (the Avatar's park).
    Position TerraceAt(WorldObject const* ref, HM::Point2 p)
    {
        float const baseZ = ZulGurubRework::kMarliSpawn.z;
        float z = ref->GetMapHeight(p.x, p.y, baseZ + 5.f);
        if (z <= INVALID_HEIGHT || std::fabs(z - baseZ) > HM::Tune::kFloorToleranceYd)
            z = baseZ;
        return Position(p.x, p.y, z);
    }

    HM::Point2 P2(WorldObject const* o)
    {
        return { o->GetPositionX(), o->GetPositionY() };
    }

    // D3's AI as the hard mode sees it: the Mar'li of `any`'s instance (ObjectData), when her AI is D3's.
    MarliFight* FightOf(WorldObject const* any)
    {
        InstanceScript* instance = any ? any->GetInstanceScript() : nullptr;
        Creature* marli = instance ? instance->GetCreature(ZulGurubRework::DATA_MARLI) : nullptr;
        if (!marli || !marli->IsAIEnabled || !marli->AI())
            return nullptr;
        return dynamic_cast<MarliFight*>(marli->AI());
    }

    bool IsTank(Player const* p, Unit const* bossVictim)
    {
        return p && (p == bossVictim || BossMechanics::GetRoleProvider().Get(nullptr, p) == BossMechanics::Role::Tank);
    }

}

class MarliTwoBodies;

namespace
{
    // The hard mode of `any`'s instance while Mar'li fights one (nullptr otherwise).
    MarliTwoBodies* TwoBodiesOf(WorldObject const* any);
}

// =====================================================================================================================
// Avatar of Shadra (301427): a thin AI. Its health is the shared bar's (every hit and heal goes through the pool), it
// never evades or resets on its own (her fight ends it), and its moves (feeding, the walk, the root) are the hard
// mode's. Its own update runs the pool's death tick (the pool kept alive by a local copy: her death ends the fight
// and the hard mode object inside that tick).
// =====================================================================================================================

struct npc_marli_avatar_rework : public ScriptedAI
{
    explicit npc_marli_avatar_rework(Creature* creature) : ScriptedAI(creature) { }

    void Bind(std::shared_ptr<DungeonKit::SharedHealthPool> pool)
    {
        _pool = std::move(pool);
    }

    void Reset() override { }
    void EnterEvadeMode(EvadeReason /*why*/) override { }
    void MoveInLineOfSight(Unit* /*who*/) override { }

    void DamageTaken(Unit* attacker, uint32& damage, DamageEffectType type, SpellSchoolMask /*mask*/) override
    {
        if (_pool)
            _pool->DamageTaken(me, attacker, damage, type);
    }

    void HealReceived(Unit* healer, uint32& heal) override
    {
        if (_pool)
            _pool->HealReceived(me, healer, heal);
    }

    void UpdateAI(uint32 diff) override
    {
        if (std::shared_ptr<DungeonKit::SharedHealthPool> pool = _pool)
        {
            pool->Update(me);
            if (!me->IsAlive())
                return;
        }
        _orphanMs += diff;
        if (_orphanMs >= 1000)
        {
            _orphanMs = 0;
            // Her hard mode fight is gone (a GM despawn, a crash of the pull): this body goes too (rule 4).
            if (!TwoBodiesOf(me))
            {
                me->DespawnOrUnsummon();
                return;
            }
        }
        if (UpdateVictim())
            DoMeleeAttackIfReady();
    }

private:
    std::shared_ptr<DungeonKit::SharedHealthPool> _pool;
    uint32 _orphanMs = 0;
};

// =====================================================================================================================
// Nest Egg (301428): an invisible stalker the hard mode places at each egg of the nest; it owns the stock egg object on
// it (its despawn deletes the object). Never moves, never fights.
// =====================================================================================================================

struct npc_marli_nest_egg_rework : public NullCreatureAI
{
    explicit npc_marli_nest_egg_rework(Creature* creature) : NullCreatureAI(creature) { }
};

// =====================================================================================================================
// The hard mode of one pull
// =====================================================================================================================

class MarliTwoBodies final : public ML::MarliHardMode
{
public:
    // ---- MarliHardMode ----

    uint32 HealthPerPlayer(uint32 /*heroic*/) const override
    {
        return HM::Tune::kHealthPerPlayer;
    }

    void OnEngage(MarliFight& fight) override
    {
        Creature* marli = fight.Marli();
        KitSwitches& sw = fight.Switches();
        sw.priestessTransforms = false;
        sw.spiderKitAlways = true;
        sw.trollKitAlways = true;
        sw.hardEnrageMs = HM::Tune::kHardEnrageMs;

        DungeonKit::SharedHealthPoolSpec spec;
        spec.maxHealth = marli->GetMaxHealth();
        spec.dungeon = ZulGurubRework::kLogDungeon;
        spec.boss = ML::kKey;
        _pool = std::make_shared<DungeonKit::SharedHealthPool>(spec);
        _shockLandings = std::make_shared<std::vector<HM::Point2>>();

        Creature* avatar = SummonAvatar(fight);
        // The Avatar first: the death tick kills it before her (her death ends the fight and this object).
        if (avatar)
            _pool->Add(avatar);
        _pool->Add(marli);
        _pool->Engage(marli);
        if (avatar)
        {
            if (auto* ai = dynamic_cast<npc_marli_avatar_rework*>(avatar->AI()))
                ai->Bind(_pool);
            fight.SetSpiderCaster(avatar);
            fight.JoinFight(avatar);
            AvatarTakesTank(fight, avatar);
        }
        fight.Say(HM::EMOTE_TWO_BODIES);
        uint32 const now = fight.ElapsedMs();
        _nextMendMs = HM::NextMendAt(now);
        _parkAtMs = now;
        fight.RefreshDescriptor();
        fight.FightLog("hm-two-bodies", Acore::StringFormat("bar={} per_player={} held={} avatar={} enrage_s={}",
            _pool->Max(), HM::Tune::kHealthPerPlayer, fight.HeldCount(), avatar ? avatar->GetGUID().GetCounter() : 0,
            sw.hardEnrageMs / 1000));
    }

    void OnUpdate(MarliFight& fight, uint32 diff) override
    {
        Creature* marli = fight.Marli();
        if (!_pool || !marli)
            return;
        // Her heals the hooks do not see (Drain Life's) go into the pool, then she shows its percent. False: the death
        // tick ran here (her death ends the fight and this object): touch nothing more.
        if (!SyncPriestess(marli) || _pool->Emptied())
            return;
        uint32 const now = fight.ElapsedMs();
        // ML20: the nest eggs hatch before D3's enrage opens the field's (her own update, later in this tick).
        if (!_enraged && now >= fight.Switches().hardEnrageMs)
            Enrage(fight);
        switch (_phase)
        {
            case HM::Phase::TwoBodies:
                if (HM::NestDue(_pool->Pct()))
                    StartWalk(fight, "bar");
                else
                    UpdateFeed(fight, now, diff);
                break;
            case HM::Phase::Walking:
                UpdateWalk(fight, now);
                break;
            case HM::Phase::Nest:
                UpdateNest(fight, now, diff);
                break;
        }
        UpdateMend(fight, now);
    }

    void OnBeat(MarliFight& fight) override
    {
        Creature* marli = fight.Marli();
        if (!_pool || !marli || _pool->Emptied())
            return;
        Creature* avatar = Avatar(marli);
        UpdateKinship(fight, marli, avatar);
        uint32 const now = fight.ElapsedMs();
        if (_phase == HM::Phase::TwoBodies && avatar && avatar->IsAlive() && now >= _parkAtMs)
            RenewPark(fight, marli, avatar, now);
        if (_phase == HM::Phase::Walking)
        {
            KeepWalking(marli, _priestessSpot);
            if (avatar && avatar->IsAlive())
                KeepWalking(avatar, _avatarSpot);
        }
    }

    void OnDamageTaken(MarliFight& fight, Unit* attacker, uint32& damage, DamageEffectType type) override
    {
        // The real damage type (as the Avatar's AI passes): a cleave or an AoE over both bodies merges into one cast
        // and counts once on the shared bar (R-PRI-A M1, D3H request 3a).
        if (_pool)
            _pool->DamageTaken(fight.Marli(), attacker, damage, type);
    }

    void OnWrap(MarliFight& fight, std::vector<Player*> const& /*wrapped*/) override
    {
        uint32 const now = fight.ElapsedMs();
        _lastWrapMs = now;
        if (_phase == HM::Phase::TwoBodies)
            _feedAtMs = now + HM::Tune::kFeedAfterWrapMs;
        else
            _wavesAtMs.push_back(now + ML::Tune::kMixedWaveAfterWrapMs);
    }

    void OnSummonDied(MarliFight& fight, Creature* summon, Unit* /*killer*/) override
    {
        if (!summon || summon->GetGUID() != _avatar || (_pool && _pool->Emptied()))
            return;
        // A GM kill (no hit through the pool): she fights on alone; D3's spider kit falls back to her.
        EndFeed(fight, "avatar died");
        fight.SetSpiderCaster(nullptr);
        fight.FightLog("hm-avatar-lost", "outside the shared bar (a GM kill)");
    }

    void ConfigureDescriptor(MarliFight& /*fight*/, BossMechanics::Descriptor& d) override
    {
        // One tank each (ML15): the assist tank holds the Avatar, not the brood (the brood is slowed, rooted, burned
        // down, or it feeds).
        d.targets.erase(std::remove_if(d.targets.begin(), d.targets.end(), [](BossMechanics::TargetEntry const& t)
        {
            return t.who == BossMechanics::Who::AssistTank
                && (t.entry == ML::NPC_SPAWN_OF_MARLI || t.entry == ML::NPC_HATCHLING);
        }), d.targets.end());
        d.targets.emplace_back(HM::NPC_AVATAR_OF_SHADRA, 3, BossMechanics::Who::AssistTank);
        // ML13: the cocoon the Avatar feeds on is first.
        if (_feeding && !_feedCocoon.IsEmpty())
            d.targets.push_back(BossMechanics::TargetEntry::ForUnit(_feedCocoon.GetRawValue(), 6));
        // ML17: Mend above Drain Life (3) and Enlarge (2).
        d.interrupts.emplace_back(ML::kEntry, HM::SPELL_MEND, 4);
        // "The tanks trade bosses when the Corrosive Poison stacks get high."
        d.tauntSwaps.emplace_back(HM::NPC_AVATAR_OF_SHADRA, ML::SPELL_CORROSIVE_POISON, HM::Tune::kSwapAtStacks);
    }

    void OnEnd(MarliFight& fight, bool died) override
    {
        Creature* marli = fight.Marli();
        for (MechanicHandle h : _handles)
            if (h)
                Mechanic::Cancel(marli, h);
        _handles.clear();
        for (Egg const& e : _eggs)
            if (Creature* stalker = ObjectAccessor::GetCreature(*marli, e.unit))
                stalker->DespawnOrUnsummon();
        if (Creature* avatar = Avatar(marli))
        {
            avatar->RemoveAurasDueToSpell(HM::SPELL_KINSHIP);
            avatar->RemoveAurasDueToSpell(HM::SPELL_NESTING);
            avatar->SetControlled(false, UNIT_STATE_ROOT);
        }
        marli->RemoveAurasDueToSpell(HM::SPELL_KINSHIP);
        marli->RemoveAurasDueToSpell(HM::SPELL_NESTING);
        marli->SetControlled(false, UNIT_STATE_ROOT);
        marli->SetReactState(REACT_AGGRESSIVE);
        if (_pool)
            _pool->Reset();
        fight.SetSpiderCaster(nullptr);
        fight.FightLog("hm-summary", Acore::StringFormat("end={} {}", died ? "kill" : "other", Summary()));
    }

    // ---- the Mend spell script ----

    void MendLanded(MarliFight& fight)
    {
        _mendLanded = true;
        uint32 const gain = _pool ? _pool->RestorePct(fight.Marli(), float(HM::Tune::kMendBasisPoints) / 100.f) : 0;
        ++_mendsLanded;
        _mendHealed += gain;
        fight.FightLog("hm-mend-landed", Acore::StringFormat("gain={} bar={}", gain, _pool ? _pool->Current() : 0));
    }

    // ---- `.dbtest zg marlihm` ----

    bool TestNest(MarliFight& fight)
    {
        if (_phase != HM::Phase::TwoBodies)
            return false;
        StartWalk(fight, "test");
        return true;
    }

    bool TestFeed(MarliFight& fight)
    {
        return StartFeed(fight, fight.ElapsedMs(), "test");
    }

    bool TestMend(MarliFight& fight)
    {
        return CastMend(fight, fight.ElapsedMs(), "test");
    }

    bool TestShock(MarliFight& fight)
    {
        return _phase == HM::Phase::Nest && PriestessShocks(fight, "test") > 0;
    }

    bool TestWave(MarliFight& fight)
    {
        return _phase == HM::Phase::Nest && NestWave(fight, "test");
    }

    // The live egg nearest `near`.
    bool TestHatch(MarliFight& fight, WorldObject const* near)
    {
        std::size_t best = _eggs.size();
        float bestYd = 0.f;
        for (std::size_t i = 0; i < _eggs.size(); ++i)
        {
            if (_eggs[i].hatched)
                continue;
            float const d = HM::Dist(_eggs[i].at, P2(near));
            if (best == _eggs.size() || d < bestYd)
            {
                best = i;
                bestYd = d;
            }
        }
        if (best == _eggs.size())
            return false;
        HatchEgg(fight, best, "test");
        return true;
    }

    void PrintState(ChatHandler* handler, MarliFight& fight)
    {
        Creature* marli = fight.Marli();
        Creature* avatar = Avatar(marli);
        uint32 const now = fight.ElapsedMs();
        handler->PSendSysMessage("Mar'li hard mode: {} at {} s; bar {} / {} ({:.1f}%); avatar {}{}; kinship {}; "
            "feeding {}; next mend in {} s.", HM::PhaseName(_phase), now / 1000, _pool ? _pool->Current() : 0,
            _pool ? _pool->Max() : 0, _pool ? _pool->Pct() : 0.f, avatar && avatar->IsAlive() ? "alive" : "gone",
            avatar ? Acore::StringFormat(" {:.1f} yd from her", marli->GetExactDist2d(avatar)) : std::string(),
            _kinship ? "on" : "off", _feeding ? "yes" : "no", _nextMendMs > now ? (_nextMendMs - now) / 1000 : 0);
        if (_phase == HM::Phase::Nest)
            handler->PSendSysMessage("  nest: eggs {} of {} live; next shocks avatar {} s, priestess {} s; waves "
                "pending {}.", LiveEggs(), _eggs.size(), _nextAvatarShockMs > now ? (_nextAvatarShockMs - now) / 1000
                : 0, _nextPriestessShockMs > now ? (_nextPriestessShockMs - now) / 1000 : 0, _wavesAtMs.size());
        handler->PSendSysMessage("  {}", Summary());
    }

private:
    struct Egg
    {
        ObjectGuid unit;
        ObjectGuid object;
        HM::Point2 at;
        Position pos;
        uint32 circle = 0;
        bool ring = false;
        bool hatched = false;
    };

    // ---- bodies ----

    Creature* Avatar(Creature const* marli) const
    {
        return marli && !_avatar.IsEmpty() ? ObjectAccessor::GetCreature(*marli, _avatar) : nullptr;
    }

    Creature* SummonAvatar(MarliFight& fight)
    {
        Creature* marli = fight.Marli();
        Position const at = marli->GetNearPosition(HM::Tune::kAvatarSpawnYd, float(M_PI) / 2.f);
        Creature* avatar = marli->SummonCreature(HM::NPC_AVATAR_OF_SHADRA, at, TEMPSUMMON_MANUAL_DESPAWN);
        if (!avatar)
        {
            fight.FightLog("hm-avatar-refused", "the summon failed: she fights alone");
            return nullptr;
        }
        _avatar = avatar->GetGUID();
        DungeonKit::RaidCount::ApplyHealth(avatar, marli->GetMaxHealth());
        avatar->CastSpell(avatar, ML::SPELL_TRANSFORM_BACK, true);
        return avatar;
    }

    // Rule 17: the Avatar picks the assist tank (a tank who is not her tank), else the nearest player of the fight.
    void AvatarTakesTank(MarliFight& fight, Creature* avatar)
    {
        Unit const* herTank = fight.Marli()->GetVictim();
        Player* nearest = nullptr;
        Player* assist = nullptr;
        for (Player* p : fight.FightPlayers())
        {
            if (p == herTank)
                continue;
            if (!nearest || avatar->GetExactDist(p) < avatar->GetExactDist(nearest))
                nearest = p;
            if (IsTank(p, nullptr) && (!assist || avatar->GetExactDist(p) < avatar->GetExactDist(assist)))
                assist = p;
        }
        Player* target = assist ? assist : nearest;
        if (!target)
            return;
        avatar->AddThreat(target, 1000.f);
        avatar->AI()->AttackStart(target);
    }

    // Returns false when the pool's death tick ran here.
    bool SyncPriestess(Creature* marli)
    {
        if (!_pool->Engaged())
            return true;
        if (_pool->Emptied())
        {
            Creature* avatar = Avatar(marli);
            if (avatar && avatar->IsAlive() && avatar->IsInWorld())
                return true;    // the Avatar's update runs the death tick
            std::shared_ptr<DungeonKit::SharedHealthPool> keep = _pool;
            keep->Update(marli);
            return false;
        }
        uint32 const mirror = _pool->Logic().Mirror(marli->GetMaxHealth());
        if (marli->GetHealth() > mirror)
            _unseenHealed += _pool->Restore(marli, marli->GetHealth() - mirror);
        _pool->Update(marli);
        return true;
    }

    // ---- ML16 Kinship ----

    void UpdateKinship(MarliFight& fight, Creature* marli, Creature* avatar)
    {
        bool const both = avatar && avatar->IsAlive() && marli->IsAlive();
        float const dist = both ? marli->GetExactDist2d(avatar) : 0.f;
        bool const on = both && HM::KinshipOn(dist);
        for (Creature* body : { marli, avatar })
        {
            if (!body || !body->IsAlive())
                continue;
            if (on && !body->HasAura(HM::SPELL_KINSHIP))
                body->CastSpell(body, HM::SPELL_KINSHIP, true);
            else if (!on && body->HasAura(HM::SPELL_KINSHIP))
                body->RemoveAurasDueToSpell(HM::SPELL_KINSHIP);
        }
        if (on != _kinship)
        {
            _kinship = on;
            if (on)
                ++_kinships;
            fight.FightLog("hm-kinship", Acore::StringFormat("{} dist={:.1f}", on ? "on" : "off", dist));
        }
    }

    // Bots: the Avatar's tank holds it on its park (tank only, no marker), renewed while the two bodies fight apart.
    void RenewPark(MarliFight& fight, Creature* marli, Creature* avatar, uint32 now)
    {
        if (_park)
            Mechanic::Cancel(marli, _park);
        BossMechanics::Eligibility tankOnly;
        tankOnly.roles = BossMechanics::Role::Tank;
        {
            MechanicRef ref = Mechanic::Circle(marli, BossMechanics::Anchor(TerraceAt(marli, HM::AvatarParkPoint())),
                HM::Tune::kAvatarParkRadiusYd, Ms(HM::Tune::kParkMs));
            ref.Park(avatar).NoTelegraph().Eligible(tankOnly).Tag(HM::TAG_KINSHIP_PARK);
            _park = ref.Handle();
        }
        Track(fight, _park);
        _parkAtMs = now + HM::Tune::kParkRenewMs;
    }

    void CancelPark(Creature* marli)
    {
        if (_park)
            Mechanic::Cancel(marli, _park);
        _park = MechanicHandle();
        _parkAtMs = 0;
    }

    // ---- ML13 the Avatar feeds ----

    bool StartFeed(MarliFight& fight, uint32 now, char const* why)
    {
        Creature* marli = fight.Marli();
        Creature* avatar = Avatar(marli);
        if (_feeding || _phase != HM::Phase::TwoBodies || !avatar || !avatar->IsAlive())
            return false;
        std::vector<Creature*> pool;
        for (Creature* c : fight.Cocoons())
            if (fight.Passenger(c))
                pool.push_back(c);
        if (pool.empty())
        {
            fight.FightLog("hm-avatar-feed-skipped", "no closed cocoon");
            return false;
        }
        Creature* cocoon = Acore::Containers::SelectRandomContainerElement(pool);
        Player* p = fight.Passenger(cocoon);
        Unit* tank = avatar->GetVictim();
        if (tank)
            for (uint32 i = 0; i < ML::Tune::kMotherBiteStacks; ++i)
                avatar->CastSpell(tank, ML::SPELL_CORROSIVE_POISON, true);
        avatar->AI()->Talk(HM::AVATAR_EMOTE_FEEDS, p);
        avatar->InterruptNonMeleeSpells(false);
        avatar->SetReactState(REACT_PASSIVE);
        avatar->AttackStop();
        avatar->GetMotionMaster()->Clear(false);
        avatar->GetMotionMaster()->MoveFollow(cocoon, 1.5f, 0.f);
        _feeding = true;
        _feedCocoon = cocoon->GetGUID();
        _feedSinceMs = now;
        _feedTickMs = 0;
        ++_feeds;
        fight.RefreshDescriptor();
        fight.FightLog("hm-avatar-feeds", Acore::StringFormat("why={} player={} tank={}", why,
            p ? p->GetName() : std::string("-"), tank ? tank->GetName() : std::string("-")));
        return true;
    }

    void UpdateFeed(MarliFight& fight, uint32 now, uint32 diff)
    {
        if (!_feeding)
        {
            if (_feedAtMs && now >= _feedAtMs)
            {
                _feedAtMs = 0;
                StartFeed(fight, now, "wrap");
            }
            return;
        }
        Creature* avatar = Avatar(fight.Marli());
        Creature* cocoon = ObjectAccessor::GetCreature(*fight.Marli(), _feedCocoon);
        Player* p = fight.Passenger(cocoon);
        if (!avatar || !avatar->IsAlive())
        {
            EndFeed(fight, "avatar gone");
            return;
        }
        if (!p)
        {
            EndFeed(fight, "cocoon opened");
            return;
        }
        if (now - _feedSinceMs > ML::Tune::kMotherMaxMs)
        {
            EndFeed(fight, "timeout");
            return;
        }
        _feedTickMs += diff;
        if (_feedTickMs < ML::Tune::kFeedTickMs)
            return;
        _feedTickMs = 0;
        if (avatar->GetExactDist2d(cocoon) > ML::Tune::kMotherFeedYd)
            return;
        avatar->CastSpell(p, ML::SPELL_MOTHER_FEED, true);
        // Its bite heals the bar 1% (a heal on the Avatar: the pool takes it; healing reduction on it cuts it).
        avatar->CastCustomSpell(ML::SPELL_MOTHER_FEED_HEAL, SPELLVALUE_BASE_POINT0,
            int32(ML::PctOfMax(_pool->Max(), ML::Tune::kMotherHealBasisPoints)), avatar, true);
        ++_bites;
    }

    void EndFeed(MarliFight& fight, char const* why)
    {
        if (!_feeding)
            return;
        _feeding = false;
        _feedCocoon.Clear();
        if (Creature* avatar = Avatar(fight.Marli()))
            if (avatar->IsAlive())
            {
                avatar->SetReactState(REACT_AGGRESSIVE);
                avatar->GetMotionMaster()->Clear(false);
                if (Unit* victim = avatar->SelectVictim())
                    avatar->AI()->AttackStart(victim);
            }
        fight.RefreshDescriptor();
        fight.FightLog("hm-avatar-feed-ends", Acore::StringFormat("why={}", why));
    }

    // ---- ML17 Mend ----

    bool CastMend(MarliFight& fight, uint32 now, char const* why)
    {
        Creature* marli = fight.Marli();
        if (_phase == HM::Phase::Walking || marli->HasUnitState(UNIT_STATE_CASTING))
        {
            ++_mendsSkipped;
            fight.FightLog("hm-mend-skipped", Acore::StringFormat("why={} {}", why,
                _phase == HM::Phase::Walking ? "walking" : "busy"));
            return false;
        }
        _mendLanded = false;
        marli->CastSpell(marli, HM::SPELL_MEND, false);
        if (!marli->FindCurrentSpellBySpellId(HM::SPELL_MEND))
        {
            ++_mendsSkipped;
            fight.FightLog("hm-mend-refused", Acore::StringFormat("why={} (silenced or locked out)", why));
            return false;
        }
        _mendCasting = true;
        _mendStartMs = now;
        ++_mends;
        fight.FightLog("hm-mend", Acore::StringFormat("why={} cast_ms={}", why, HM::Tune::kMendCastMs));
        return true;
    }

    void UpdateMend(MarliFight& fight, uint32 now)
    {
        Creature* marli = fight.Marli();
        if (_mendCasting)
        {
            if (_mendLanded)
                _mendCasting = false;
            else if (!marli->FindCurrentSpellBySpellId(HM::SPELL_MEND) && now >= _mendStartMs + 100)
            {
                // Rule 21: no landing and no bar: kicked (or broken by a silence or a stun).
                _mendCasting = false;
                ++_mendsKicked;
                fight.FightLog("hm-mend-kicked", Acore::StringFormat("after_ms={}", now - _mendStartMs));
            }
        }
        if (!_mendDueMs && now >= _nextMendMs)
        {
            _mendDueMs = _nextMendMs;
            _nextMendMs = HM::NextMendAt(now);
        }
        if (!_mendDueMs)
            return;
        // A cast of hers still running at the beat (an Enlarge that started a tick late) is waited out briefly.
        if (marli->HasUnitState(UNIT_STATE_CASTING) && now < _mendDueMs + HM::Tune::kMendWaitMs)
            return;
        _mendDueMs = 0;
        CastMend(fight, now, "grid");
    }

    // ---- ML18 Into the nest ----

    void StartWalk(MarliFight& fight, char const* why)
    {
        Creature* marli = fight.Marli();
        Creature* avatar = Avatar(marli);
        uint32 const now = fight.ElapsedMs();
        _phase = HM::Phase::Walking;
        _walkSinceMs = now;
        // Ruling 78: these stop from 40%; the nest's shocks and waves are this file's from now on.
        KitSwitches& sw = fight.Switches();
        sw.webSpray = false;
        sw.motherFeeds = false;
        sw.toTheNest = false;
        sw.webbers = false;
        sw.mixedWave = false;
        sw.poisonShock = false;
        sw.volley = false;
        // The troll beats wait while she walks (D3 counts them as skipped).
        sw.trollKitAlways = false;
        EndFeed(fight, "nest");
        _feedAtMs = 0;
        CancelPark(marli);
        // A wave due from a wrap before 40% still comes, from outside the ring.
        if (_lastWrapMs && _lastWrapMs + ML::Tune::kMixedWaveAfterWrapMs > now)
            _wavesAtMs.push_back(_lastWrapMs + ML::Tune::kMixedWaveAfterWrapMs);
        fight.SetNestPoint(FloorAt(marli, HM::NestPoint()));
        HM::BodySpots const spots = HM::NestBodySpots();
        _priestessSpot = FloorAt(marli, spots.priestess);
        _avatarSpot = FloorAt(marli, spots.avatar);
        _priestessTank = marli->GetVictim() ? marli->GetVictim()->GetGUID() : ObjectGuid::Empty;
        _avatarTank = avatar && avatar->GetVictim() ? avatar->GetVictim()->GetGUID() : ObjectGuid::Empty;
        // Who is hauled: the players of the fight now (within 90 yd of her where she stands at 40%), so nobody is lost
        // to her walk; the haul adds anyone of the fight near her at the nest.
        _haulList.clear();
        for (Player* p : fight.FightPlayers())
            _haulList.push_back(p->GetGUID());
        fight.Say(HM::SAY_INTO_THE_NEST);
        Walk(marli, _priestessSpot);
        if (avatar && avatar->IsAlive())
            Walk(avatar, _avatarSpot);
        fight.RefreshDescriptor();
        fight.FightLog("hm-nest-walk", Acore::StringFormat("why={} bar_pct={:.1f} waves_carried={}", why,
            _pool->Pct(), _wavesAtMs.size()));
    }

    static void Walk(Creature* body, Position const& spot)
    {
        body->InterruptNonMeleeSpells(false);
        body->SetReactState(REACT_PASSIVE);
        body->AttackStop();
        body->GetMotionMaster()->Clear(false);
        body->GetMotionMaster()->MovePoint(kWalkPoint, spot, FORCED_MOVEMENT_RUN);
    }

    static void KeepWalking(Creature* body, Position const& spot)
    {
        if (body->GetExactDist2d(spot) <= HM::Tune::kNestArriveYd || body->HasUnitState(UNIT_STATE_CASTING))
            return;
        if (body->GetMotionMaster()->GetCurrentMovementGeneratorType() != POINT_MOTION_TYPE)
            body->GetMotionMaster()->MovePoint(kWalkPoint, spot, FORCED_MOVEMENT_RUN);
    }

    void UpdateWalk(MarliFight& fight, uint32 now)
    {
        Creature* marli = fight.Marli();
        Creature* avatar = Avatar(marli);
        bool const herThere = marli->GetExactDist2d(_priestessSpot) <= HM::Tune::kNestArriveYd;
        bool const itThere = !avatar || !avatar->IsAlive()
            || avatar->GetExactDist2d(_avatarSpot) <= HM::Tune::kNestArriveYd;
        if (herThere && itThere)
            Haul(fight, now, "arrived");
        else if (now - _walkSinceMs >= HM::Tune::kNestWalkMaxMs)
            Haul(fight, now, "timeout");
    }

    // A body at its nest spot, rooted (past her root immunity), the marker on.
    void Settle(MarliFight& fight, Creature* body, Position const& spot)
    {
        if (body->GetExactDist2d(spot) > HM::Tune::kNestArriveYd)
        {
            fight.FightLog("hm-nest-placed", Acore::StringFormat("entry={} from={:.1f} yd", body->GetEntry(),
                body->GetExactDist2d(spot)));
            body->NearTeleportTo(spot.GetPositionX(), spot.GetPositionY(), spot.GetPositionZ(), body->GetOrientation());
        }
        body->GetMotionMaster()->Clear(false);
        body->StopMoving();
        body->SetControlled(true, UNIT_STATE_ROOT);
        body->CastSpell(body, HM::SPELL_NESTING, true);
    }

    void Haul(MarliFight& fight, uint32 now, char const* why)
    {
        Creature* marli = fight.Marli();
        Creature* avatar = Avatar(marli);
        _phase = HM::Phase::Nest;
        _nestSinceMs = now;
        Settle(fight, marli, _priestessSpot);
        if (avatar && avatar->IsAlive())
            Settle(fight, avatar, _avatarSpot);
        SpawnEggs(fight, marli);

        // The haul: every player of the fight at 40% or now (alive, not wrapped, not a game master) in one hop; a
        // body's tank lands beside it. Rule 25: the haul carries a player up to about 100 yd; the wrapped stay in their
        // cocoons (the drag brings them in), the dead and game masters stay.
        std::vector<Player*> players = fight.FightPlayers();
        for (ObjectGuid const& guid : _haulList)
        {
            Player* p = ObjectAccessor::GetPlayer(*marli, guid);
            if (!p || !p->IsInWorld() || !p->IsAlive() || p->IsGameMaster() || p->HasAura(ML::SPELL_SILK_WRAP)
                || p->GetVehicle() || std::find(players.begin(), players.end(), p) != players.end())
                continue;
            players.push_back(p);
        }
        _haulList.clear();
        HM::Point2 const nest = HM::NestPoint();
        HM::Point2 const herTankAt = HM::Toward(P2Of(_priestessSpot), nest, HM::Tune::kTankLandYd);
        HM::Point2 const itsTankAt = HM::Toward(P2Of(_avatarSpot), nest, HM::Tune::kTankLandYd);
        std::vector<HM::Keepout> keep;
        for (Egg const& e : _eggs)
            keep.push_back({ e.at, HM::Tune::kLandEggClearYd });
        keep.push_back({ P2Of(_priestessSpot), HM::Tune::kLandBodyClearYd });
        keep.push_back({ P2Of(_avatarSpot), HM::Tune::kLandBodyClearYd });
        keep.push_back({ herTankAt, HM::Tune::kLandSpacingYd });
        keep.push_back({ itsTankAt, HM::Tune::kLandSpacingYd });
        std::vector<HM::Point2> const cand = HM::DiscGrid(nest, 0.f, HM::Tune::kLandMaxYd, HM::Tune::kGridStepYd);
        std::vector<std::size_t> order(cand.size());
        for (std::size_t i = 0; i < order.size(); ++i)
            order[i] = i;
        Acore::Containers::RandomShuffle(order);
        std::size_t const others = players.size();
        std::vector<std::size_t> spots = HM::PickSpaced(cand, order, others, keep, HM::Tune::kLandSpacingYd);
        uint32 crowded = 0;
        if (spots.size() < others)
        {
            // Too many for the spacing: any spot clear of the eggs (never on one).
            for (std::size_t i : HM::PickSpaced(cand, order, cand.size(), keep, 0.f))
            {
                if (spots.size() >= others)
                    break;
                if (std::find(spots.begin(), spots.end(), i) == spots.end())
                {
                    spots.push_back(i);
                    ++crowded;
                }
            }
        }
        Unit* source = avatar && avatar->IsAlive() ? static_cast<Unit*>(avatar) : static_cast<Unit*>(marli);
        uint32 hauled = 0;
        std::size_t next = 0;
        for (Player* p : players)
        {
            HM::Point2 dest = nest;
            if (p->GetGUID() == _priestessTank)
                dest = herTankAt;
            else if (p->GetGUID() == _avatarTank)
                dest = itsTankAt;
            else if (next < spots.size())
                dest = cand[spots[next++]];
            Position const to = FloorAt(marli, dest);
            DungeonKit::JumpTo(p, to, HM::HaulSpeed(p->GetExactDist2d(to)), HM::Tune::kHaulMinSpeedZ,
                HM::SPELL_INTO_THE_NEST, source);
            ++hauled;
        }

        // The troll kit runs again (the Volley's beats are the nest shocks now); the shocks start on their grids.
        fight.Switches().trollKitAlways = true;
        _nextAvatarShockMs = HM::NextAvatarShockAt(now);
        _nextPriestessShockMs = HM::NextNestShockAt(now);
        for (Creature* body : { marli, avatar })
            if (body && body->IsAlive())
            {
                body->SetReactState(REACT_AGGRESSIVE);
                if (Unit* victim = body->SelectVictim())
                    body->AI()->AttackStart(victim);
            }
        fight.RefreshDescriptor();
        fight.FightLog("hm-into-the-nest", Acore::StringFormat("why={} hauled={} eggs={} ring={} loose={} crowded={} "
            "walk_s={}", why, hauled, _eggs.size(), _ringEggs, _eggs.size() - _ringEggs, crowded,
            (now - _walkSinceMs) / 1000));
    }

    static HM::Point2 P2Of(Position const& p)
    {
        return { p.GetPositionX(), p.GetPositionY() };
    }

    void SpawnEggs(MarliFight& fight, Creature* marli)
    {
        HM::Point2 const nest = HM::NestPoint();
        uint32 const ringCount = HM::RingEggCount(HM::Tune::kRingRadiusYd, HM::Tune::kEggSpacingYd);
        std::vector<HM::Point2> spots = HM::RingSpots(nest, HM::Tune::kRingRadiusYd, ringCount,
            frand(0.f, 2.f * float(M_PI)));
        _ringEggs = uint32(spots.size());

        // Loose eggs: 1 per 2 players, off the bodies' spots and the tanks' landing spots, 4 yd apart.
        HM::Point2 const herTankAt = HM::Toward(P2Of(_priestessSpot), nest, HM::Tune::kTankLandYd);
        HM::Point2 const itsTankAt = HM::Toward(P2Of(_avatarSpot), nest, HM::Tune::kTankLandYd);
        std::vector<HM::Keepout> const keep = { { P2Of(_priestessSpot), HM::Tune::kLooseEggBodyClearYd },
            { P2Of(_avatarSpot), HM::Tune::kLooseEggBodyClearYd }, { herTankAt, HM::Tune::kLandEggClearYd },
            { itsTankAt, HM::Tune::kLandEggClearYd } };
        std::vector<HM::Point2> const cand = HM::DiscGrid(nest, HM::Tune::kLooseEggMinYd, HM::Tune::kLooseEggMaxYd,
            HM::Tune::kGridStepYd);
        std::vector<std::size_t> order(cand.size());
        for (std::size_t i = 0; i < order.size(); ++i)
            order[i] = i;
        Acore::Containers::RandomShuffle(order);
        for (std::size_t i : HM::PickSpaced(cand, order, HM::LooseEggCount(fight.HeldCount()), keep,
            HM::Tune::kLooseEggSpacingYd))
            spots.push_back(cand[i]);

        // One ZoneSet for every egg (rule 15: one registry mechanic): a bot hazard, no damage of its own.
        _eggSet = Mechanic::ZoneSet(marli, BossMechanics::ZoneSets::Spec().Tick(Ms(1000))).Eligible(FightEligibility())
            .Color(kEggColor).Tag(HM::TAG_EGG_RING);
        Track(fight, _eggSet);
        for (std::size_t i = 0; i < spots.size(); ++i)
        {
            Egg e;
            e.at = spots[i];
            e.pos = FloorAt(marli, spots[i]);
            e.ring = i < _ringEggs;
            if (TempSummon* stalker = marli->GetMap()->SummonCreature(HM::NPC_NEST_EGG, e.pos))
            {
                e.unit = stalker->GetGUID();
                fight.TrackSummon(stalker);
                float const o = frand(0.f, 2.f * float(M_PI));
                if (GameObject* go = stalker->SummonGameObject(ML::GO_SPIDER_EGG, e.pos.GetPositionX(),
                    e.pos.GetPositionY(), e.pos.GetPositionZ(), o, 0.f, 0.f, std::sin(o * 0.5f), std::cos(o * 0.5f),
                    HM::Tune::kEggObjectLifeSec))
                    e.object = go->GetGUID();
            }
            if (_eggSet)
                e.circle = Mechanic::ZoneSetAdd(marli, _eggSet, e.pos, HM::Tune::kEggTouchYd,
                    Ms(HM::Tune::kEggRingWarnMs));
            _eggs.push_back(e);
        }
        _watch.Reset(_eggs.size());
    }

    uint32 LiveEggs() const
    {
        uint32 n = 0;
        for (Egg const& e : _eggs)
            if (!e.hatched)
                ++n;
        return n;
    }

    // ML18: an egg hatches a Spawn of Mar'li (D3's brood: it goes for a closed cocoon, else for the raid).
    // `log`: one line for this egg (the enrage writes one line for all of them).
    void HatchEgg(MarliFight& fight, std::size_t i, char const* why, bool log = true)
    {
        if (i >= _eggs.size() || _eggs[i].hatched)
            return;
        Egg& e = _eggs[i];
        e.hatched = true;
        Creature* marli = fight.Marli();
        if (e.circle && _eggSet)
            Mechanic::ZoneSetRemove(marli, _eggSet, e.circle);
        if (GameObject* go = ObjectAccessor::GetGameObject(*marli, e.object))
            go->SetGoState(GO_STATE_ACTIVE);
        uint32 const made = fight.HatchBrood(1, e.pos, false, "nest-egg");
        ++_hatched;
        if (log)
            fight.FightLog("hm-egg-hatch", Acore::StringFormat("why={} egg={} ring={} spawn={} left={}", why, i,
                e.ring ? 1 : 0, made, LiveEggs()));
    }

    void UpdateNest(MarliFight& fight, uint32 now, uint32 diff)
    {
        _eggTickMs += diff;
        if (_eggTickMs >= HM::Tune::kEggTickMs)
        {
            uint32 const dt = _eggTickMs;
            _eggTickMs = 0;
            TouchEggs(fight, dt);
        }
        // Poison Shocks that landed (their resolve callbacks only record the spot, rule 23).
        if (_shockLandings && !_shockLandings->empty())
        {
            std::vector<HM::Point2> landings;
            landings.swap(*_shockLandings);
            std::vector<HM::Point2> eggs;
            std::vector<bool> live;
            for (Egg const& e : _eggs)
            {
                eggs.push_back(e.at);
                live.push_back(!e.hatched);
            }
            for (HM::Point2 const& at : landings)
                for (std::size_t i : HM::EggsWithin(eggs, live, at, HM::Tune::kShockHatchYd))
                {
                    live[i] = false;
                    HatchEgg(fight, i, "shock");
                }
        }
        if (now >= _nextAvatarShockMs)
        {
            _nextAvatarShockMs = HM::NextAvatarShockAt(now);
            AvatarShock(fight);
        }
        if (now >= _nextPriestessShockMs)
        {
            _nextPriestessShockMs = HM::NextNestShockAt(now);
            PriestessShocks(fight, "grid");
        }
        for (auto it = _wavesAtMs.begin(); it != _wavesAtMs.end();)
        {
            if (now < *it)
            {
                ++it;
                continue;
            }
            it = _wavesAtMs.erase(it);
            NestWave(fight, "wrap");
        }
    }

    void TouchEggs(MarliFight& fight, uint32 dt)
    {
        std::vector<HM::Point2> eggs;
        std::vector<bool> live;
        for (Egg const& e : _eggs)
        {
            eggs.push_back(e.at);
            live.push_back(!e.hatched);
        }
        std::vector<HM::Walker> walkers;
        for (Player* p : fight.FightPlayers())
            walkers.push_back({ p->GetGUID().GetRawValue(), P2(p) });
        for (std::size_t i : _watch.Update(eggs, live, walkers, dt))
            HatchEgg(fight, i, "touch");
    }

    // ML19: a 10 yd Spread on `p` (25%, the tank row on a tank); its landing hatches the eggs within 5 yd. A carrier
    // bot takes its circle inside the ring and 5 yd off every live egg (DropSpot).
    bool NestShock(MarliFight& fight, Player* p)
    {
        Creature* marli = fight.Marli();
        GuidSet carriers;
        carriers.insert(p->GetGUID());
        BossMechanics::DropSpotRule rule;
        rule.Room(FloorAt(marli, HM::NestPoint()), HM::Tune::kShockRoomYd);
        for (Egg const& e : _eggs)
            if (!e.hatched)
            {
                BossMechanics::DropSpotRule::Circle c;
                c.center = e.pos;
                c.radius = HM::Tune::kShockHatchYd + 0.5f;
                rule.avoid.push_back(c);
            }
        std::shared_ptr<std::vector<HM::Point2>> landings = _shockLandings;
        Map* map = marli->GetMap();
        ObjectGuid const carrier = p->GetGUID();
        MechanicHandle const h = Mechanic::Spread(marli, ML::Tune::kShockRadiusYd, Ms(ML::Tune::kShockWarnMs))
            .Targets(carriers).Damage(ML::Tune::kShockPct).TankDamage(ML::Tune::kShockPct).School(SPELL_SCHOOL_NATURE)
            .Spell(ML::SPELL_POISON_SHOCK).Eligible(FightEligibility()).Color(kHitColor).Tag(HM::TAG_NEST_SHOCK)
            .DropSpot(rule).OnResolve([landings, map, carrier](BossMechanics::ResolveResult const&)
            {
                if (Player* c = ObjectAccessor::GetPlayer(map, carrier))
                    if (c->IsAlive())
                        landings->push_back({ c->GetPositionX(), c->GetPositionY() });
            });
        Track(fight, h);
        ++_nestShocks;
        return h.IsValid();
    }

    void AvatarShock(MarliFight& fight)
    {
        std::vector<Player*> const players = fight.FightPlayers();
        if (players.empty())
            return;
        Player* p = Acore::Containers::SelectRandomContainerElement(players);
        bool const ok = NestShock(fight, p);
        fight.FightLog("hm-nest-shock", Acore::StringFormat("who=avatar target={} ok={}", p->GetName(), ok ? 1 : 0));
    }

    uint32 PriestessShocks(MarliFight& fight, char const* why)
    {
        std::vector<Player*> players = fight.FightPlayers();
        Acore::Containers::RandomShuffle(players);
        uint32 const want = HM::NestShockCount(fight.HeldCount());
        uint32 made = 0;
        for (Player* p : players)
        {
            if (made >= want)
                break;
            made += NestShock(fight, p) ? 1 : 0;
        }
        fight.FightLog("hm-nest-shock", Acore::StringFormat("who=priestess why={} n={} of={}", why, made, want));
        return made;
    }

    // Bursters and Leapers (no Webbers, ruling 78) from outside the ring: D3's wave with the nest point moved there
    // for the one call.
    bool NestWave(MarliFight& fight, char const* why)
    {
        Position const nest = fight.NestPoint();
        fight.SetNestPoint(FloorAt(fight.Marli(), HM::NestWavePoint()));
        bool const ok = fight.FireNow(Kit::MixedWave);
        fight.SetNestPoint(nest);
        ++_waves;
        fight.FightLog("hm-nest-wave", Acore::StringFormat("why={} fired={}", why, ok ? 1 : 0));
        return ok;
    }

    // ---- ML20 ----

    void Enrage(MarliFight& fight)
    {
        _enraged = true;
        uint32 hatched = 0;
        for (std::size_t i = 0; i < _eggs.size(); ++i)
            if (!_eggs[i].hatched)
            {
                HatchEgg(fight, i, "enrage", false);
                ++hatched;
            }
        if (Creature* avatar = Avatar(fight.Marli()))
            if (avatar->IsAlive())
                avatar->CastSpell(avatar, ML::SPELL_BROOD_WAKES, true);
        fight.FightLog("hm-enrage", Acore::StringFormat("nest_hatched={} phase={}", hatched, HM::PhaseName(_phase)));
    }

    // ---- bookkeeping ----

    void Track(MarliFight& fight, MechanicHandle h)
    {
        if (!h)
            return;
        _handles.push_back(h);
        fight.Track(h);
    }

    std::string Summary() const
    {
        return Acore::StringFormat("phase={} kinships={} mends={} landed={} kicked={} skipped={} healed={} "
            "unseen_heals={} feeds={} bites={} eggs={} hatched={} nest_shocks={} waves={} enraged={}",
            HM::PhaseName(_phase), _kinships, _mends, _mendsLanded, _mendsKicked, _mendsSkipped, _mendHealed,
            _unseenHealed, _feeds, _bites, _eggs.size(), _hatched, _nestShocks, _waves, _enraged ? 1 : 0);
    }

    std::shared_ptr<DungeonKit::SharedHealthPool> _pool;
    std::shared_ptr<std::vector<HM::Point2>> _shockLandings;
    ObjectGuid _avatar;
    HM::Phase _phase = HM::Phase::TwoBodies;
    bool _kinship = false;
    bool _enraged = false;
    MechanicHandle _park;
    uint32 _parkAtMs = 0;
    std::vector<MechanicHandle> _handles;
    // ML13
    bool _feeding = false;
    ObjectGuid _feedCocoon;
    uint32 _feedAtMs = 0;
    uint32 _feedSinceMs = 0;
    uint32 _feedTickMs = 0;
    uint32 _lastWrapMs = 0;
    // ML17
    uint32 _nextMendMs = 0;
    uint32 _mendDueMs = 0;
    uint32 _mendStartMs = 0;
    bool _mendCasting = false;
    bool _mendLanded = false;
    // ML18, ML19
    uint32 _walkSinceMs = 0;
    uint32 _nestSinceMs = 0;
    Position _priestessSpot;
    Position _avatarSpot;
    ObjectGuid _priestessTank;
    ObjectGuid _avatarTank;
    std::vector<ObjectGuid> _haulList;
    std::vector<Egg> _eggs;
    uint32 _ringEggs = 0;
    MechanicHandle _eggSet;
    HM::EggWatch _watch;
    uint32 _eggTickMs = 0;
    uint32 _nextAvatarShockMs = 0;
    uint32 _nextPriestessShockMs = 0;
    std::vector<uint32> _wavesAtMs;
    // counters (the summary line)
    uint32 _kinships = 0;
    uint32 _mends = 0;
    uint32 _mendsLanded = 0;
    uint32 _mendsKicked = 0;
    uint32 _mendsSkipped = 0;
    uint32 _mendHealed = 0;
    uint32 _unseenHealed = 0;
    uint32 _feeds = 0;
    uint32 _bites = 0;
    uint32 _hatched = 0;
    uint32 _nestShocks = 0;
    uint32 _waves = 0;
};

namespace
{
    MarliTwoBodies* TwoBodiesOf(WorldObject const* any)
    {
        MarliFight* fight = FightOf(any);
        return fight ? dynamic_cast<MarliTwoBodies*>(fight->ActiveHardMode()) : nullptr;
    }
}

// =====================================================================================================================
// ML17 Mend: the finished cast heals the shared bar (a kicked one never reaches here).
// =====================================================================================================================

class spell_zg_marli_mend : public SpellScript
{
    PrepareSpellScript(spell_zg_marli_mend);

    void Landed(SpellEffIndex /*effIndex*/)
    {
        Unit* caster = GetCaster();
        MarliFight* fight = caster ? FightOf(caster) : nullptr;
        if (!fight || fight->Marli() != caster)
            return;
        if (auto* hm = dynamic_cast<MarliTwoBodies*>(fight->ActiveHardMode()))
            hm->MendLanded(*fight);
    }

    void Register() override
    {
        OnEffectHitTarget += SpellEffectFn(spell_zg_marli_mend::Landed, EFFECT_0, SPELL_EFFECT_DUMMY);
    }
};

// =====================================================================================================================
// `.dbtest zg marlihm ...`
// =====================================================================================================================

namespace
{
    bool HandleInfo(ChatHandler* handler)
    {
        InstanceScript* instance = ZgTest::GmInstance(handler);
        if (!instance)
            return false;
        uint32 const boss = HM::kBossSlot;
        handler->PSendSysMessage("{}: boss {}, pull latch {}, kill slot {} {}; aspects in force {}",
            kBossNames[HM::kKillSlot], DungeonTest::StateName(ZulGurubKit::SlotState(instance, boss)),
            instance->GetData(PullArmedData(boss)), HM::kKillSlot,
            DungeonTest::StateName(ZulGurubKit::SlotState(instance, HM::kKillSlot)),
            ZulGurubKit::AspectCount(instance));
        return true;
    }

    // Her fight and its hard mode, or an error to the GM.
    bool GmTwoBodies(ChatHandler* handler, MarliFight*& fight, MarliTwoBodies*& hm)
    {
        Creature* boss = ZgTest::FindBoss(handler, ZulGurubRework::NPC_MARLI);
        if (!boss)
            return false;
        fight = FightOf(boss);
        hm = fight ? dynamic_cast<MarliTwoBodies*>(fight->ActiveHardMode()) : nullptr;
        if (!hm)
        {
            handler->SendErrorMessage("Mar'li is not in a hard mode fight (heroic, the offering armed, pulled).");
            return false;
        }
        return true;
    }

    bool HandleState(ChatHandler* handler)
    {
        MarliFight* fight = nullptr;
        MarliTwoBodies* hm = nullptr;
        if (!GmTwoBodies(handler, fight, hm))
            return false;
        hm->PrintState(handler, *fight);
        return true;
    }

    enum class HmTest : uint8
    {
        Nest,
        Feed,
        Mend,
        Shock,
        Wave,
        Hatch,
    };

    char const* HmTestName(HmTest t)
    {
        switch (t)
        {
            case HmTest::Nest:
                return "nest";
            case HmTest::Feed:
                return "feed";
            case HmTest::Mend:
                return "mend";
            case HmTest::Shock:
                return "shock";
            case HmTest::Wave:
                return "wave";
            case HmTest::Hatch:
                return "hatch";
        }
        return "?";
    }

    template <HmTest T>
    bool HandleFire(ChatHandler* handler)
    {
        MarliFight* fight = nullptr;
        MarliTwoBodies* hm = nullptr;
        if (!GmTwoBodies(handler, fight, hm))
            return false;
        bool ok = false;
        switch (T)
        {
            case HmTest::Nest:
                ok = hm->TestNest(*fight);
                break;
            case HmTest::Feed:
                ok = hm->TestFeed(*fight);
                break;
            case HmTest::Mend:
                ok = hm->TestMend(*fight);
                break;
            case HmTest::Shock:
                ok = hm->TestShock(*fight);
                break;
            case HmTest::Wave:
                ok = hm->TestWave(*fight);
                break;
            case HmTest::Hatch:
                ok = handler->GetPlayer() && hm->TestHatch(*fight, handler->GetPlayer());
                break;
        }
        fight->FightLog("hm-test", Acore::StringFormat("gm={} mech={} fired={}", handler->GetPlayer() ?
            handler->GetPlayer()->GetName() : std::string("console"), HmTestName(T), ok ? 1 : 0));
        handler->PSendSysMessage("Mar'li hard mode: {} {}.", HmTestName(T), ok ? "fired" : "refused");
        return true;
    }

    ChatCommandTable const& MarliHardModeTestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info", HandleInfo, SEC_GAMEMASTER, Console::No },
            { "state", HandleState, SEC_GAMEMASTER, Console::No },
            { "nest", HandleFire<HmTest::Nest>, SEC_GAMEMASTER, Console::No },
            { "feed", HandleFire<HmTest::Feed>, SEC_GAMEMASTER, Console::No },
            { "mend", HandleFire<HmTest::Mend>, SEC_GAMEMASTER, Console::No },
            { "shock", HandleFire<HmTest::Shock>, SEC_GAMEMASTER, Console::No },
            { "wave", HandleFire<HmTest::Wave>, SEC_GAMEMASTER, Console::No },
            { "hatch", HandleFire<HmTest::Hatch>, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_zg_marli_hard_mode()
{
    ZgMarli::RegisterMarliHardMode([](Creature* /*boss*/) { return std::make_unique<MarliTwoBodies>(); });
    RegisterDungeonReworkCreatureAI(npc_marli_avatar_rework, ZulGurubRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_marli_nest_egg_rework, ZulGurubRework::kInstanceScriptName);
    RegisterSpellScript(spell_zg_marli_mend);
    ZgTest::RegisterBoss(HM::kKey, MarliHardModeTestCommands());
}
