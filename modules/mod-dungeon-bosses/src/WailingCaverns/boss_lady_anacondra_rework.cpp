/*
 * mod-dungeon-bosses, Wailing Caverns D1: Lady Anacondra (3671), the north section's teacher and the first Shared
 * Dream fight, normal (level 20) and heroic (60). Build spec: docs/dungeons/wailing-caverns-rework.md "## Lady
 * Anacondra" (Build spec) and "## The Shared Dream"; handoff section 3.5 D1 digest, rules 76-84, the kick table, 3.6,
 * 3.8, 3.9 row 2, s7 #21 A, #22 A, #25 A, #28 A, #29 A, #30 (j) A, s10. Replaces SmartAI 3671 rows 0-5 (the S0 rev
 * drops them: Lightning Bolt 9532, Druid's Slumber 8040, Healing Touch 5187 and Thorns 8148 became this slice's copies,
 * the aggro line is said here, the death's instance data 2 = 3 is the rework instance's slot 0 DONE). Bound by S0's
 * apps/dbc-tools source/npcs/wailing_caverns/lady_anacondra.py binding; the numbers in AnacondraLogic.h; the texts in
 * rev_lady_anacondra_wailing_caverns.sql.
 *
 * The rules (AnacondraLogic.h's header has the whole kit): Sow (a 5 yd marker, a patch, a volley), the Bramble
 * Patches (both worlds; heroic: Overgrowth and a dream 5 yd wider), Thorns in the Garden (her wreath while she stands
 * in one), Lightning Bolt at her victim, Healing Touch (the kick), and Druid's Slumber: the Dream Portal, the seeds a
 * dreamer stomps, the sprouts when they are left.
 *
 * The Shared Dream is KT-WC's kit through FangLordDream.h: one DungeonKit::DreamFight armed at the pull from
 * LordDreamFight(me, LORD_ANACONDRA), this fight's callbacks added before Arm (the portal's onClosed, the world's
 * onEnter and onWake), every end path through the bundle (HoldsEvade, Evaded, Reset, OwnerDied, OnSummonDied), the
 * bots' Fragment rule through Describe. The heroic Fragment of Nightmare stands up with each portal (the bundle's
 * OpenPortal, rule 79).
 *
 * Every firing logs one INFO line "wailing-caverns-build anacondra <mechanic> hp=<pct> t=<s> ..."; `.dbtest wailing
 * anacondra <mechanic>` fires one (sow, sowme, slumber, heal, bolt, sprout, grow, volley) and `state` prints the
 * clocks, the patches and the seeds.
 */

#include "AnacondraLogic.h"
#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitFields.h"
#include "DungeonKitFloor.h"
#include "DungeonKitSoaks.h"
#include "DungeonKitZones.h"
#include "FangLordDream.h"
#include "GameObject.h"
#include "InstanceScript.h"
#include "Map.h"
#include "MechanicDescriptor.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Random.h"
#include "ScriptedCreature.h"
#include "SpellInfo.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "WailingCavernsKit.h"
#include "WailingCavernsRework.h"
#include "WailingCavernsTestCommand.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <list>
#include <optional>
#include <string>
#include <vector>

using namespace Acore::ChatCommands;
using namespace WailingCavernsRework;
using namespace WailingCavernsAnacondra;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;

namespace
{
    char constexpr kKey[] = "anacondra";

    // Registered once bound: S0's lady_anacondra.py binds 3671 to boss_lady_anacondra_rework; this WP's DT rows declare
    // the slice and the two helpers in the same change.
    bool constexpr kBound = true;

    uint32 constexpr kNever = std::numeric_limits<uint32>::max();
    uint32 constexpr kSeedLifeSec = 60;             // a seed object's own life (the wake despawns it first)
    uint32 constexpr kStompLookMs = 1500;           // the anchor stays this long for the stomp's look
    float constexpr kFloorProbeYd = 4.f;            // a floor sample within this of the reference height

    enum AnacondraActions : int32
    {
        ACTION_TEST_SOW = 1,
        ACTION_TEST_SOW_ME,
        ACTION_TEST_SLUMBER,
        ACTION_TEST_HEAL,
        ACTION_TEST_BOLT,
        ACTION_TEST_SPROUT,
        ACTION_TEST_GROW,
        ACTION_TEST_VOLLEY,
    };

    enum AnacondraData : uint32
    {
        DATA_TEST_ENGAGED = 1,
        DATA_TEST_PATCHES,
        DATA_TEST_SEEDS,
        DATA_TEST_KICKS,
    };

    Milliseconds Ms(uint32 ms)
    {
        return Milliseconds(ms);
    }

    bool Counts(Player const* player)
    {
        return player && player->IsInWorld() && player->IsAlive() && !player->IsGameMaster();
    }

    std::string Until(uint32 at, uint32 now)
    {
        if (at == kNever)
            return "never";
        return at > now ? std::to_string(at - now) : std::string("0");
    }

    Vec2 V(Position const& p)
    {
        return { p.GetPositionX(), p.GetPositionY() };
    }
}

struct boss_lady_anacondra_rework : public BossAI
{
    explicit boss_lady_anacondra_rework(Creature* creature)
        : BossAI(creature, BOSS_ANACONDRA), _arena(AnacondraArena(), LeashOptions(kKey)), _room(AnacondraArena()),
        _bounds(FloorBounds(BOSS_ANACONDRA))
    {
    }

    void Reset() override
    {
        // Before _Reset: the Fragment reports, every dreamer wakes (rule 77). Only once armed: the bundle's release
        // sweeps every dream aura on the map, and a spawn's Reset must never wake another fight's dreamers.
        _ending = true;         // the release's wakes are no stake (OnDreamerWoke, OnPortalClosed)
        if (_dream.Armed())
            _dream.Reset(me);
        Cleanup("reset");
        _Reset();
        // s7 #30 (j) A: she kneels again (the addon reload of an evade already did; a respawn too). Not while walking
        // home: JustReachedHome kneels her there.
        if (me->GetMotionMaster()->GetCurrentMovementGeneratorType() != HOME_MOTION_TYPE)
            Kneel(true);
    }

    void JustReachedHome() override
    {
        BossAI::JustReachedHome();
        Kneel(true);
    }

    void JustEngagedWith(Unit* who) override
    {
        BossAI::JustEngagedWith(who);
        if (!me->IsEngaged())
            return;     // BossAI evaded

        Cleanup("pull");    // a `.dbtest` mechanic out of combat may have left something behind
        _heroic = DungeonKit::IsHeroicMap(me);
        _engaged = true;
        _now = 0;
        Kneel(false);       // s7 #30 (j) A: she rises at the pull

        Talk(SAY_AGGRO);
        OnBossPull(me, kKey);
        BossMechanics::EncounterOptions options;
        options.bossStateId = BOSS_ANACONDRA;
        Mechanic::BeginEncounter(me, options);

        // The dream (rule 77): KT-WC's bundle from FangLordDream.h, with this fight's job wired in before Arm.
        DreamPlanNow const plan = DreamPlanFor(me, LORD_ANACONDRA);
        _portalPlaces = plan.places;
        _slumberEveryMs = plan.everyMs;
        _slumberAt = plan.firstMs > Tune::kSlumberCastMs ? plan.firstMs - Tune::kSlumberCastMs : 0;
        DungeonKit::DreamFightSpec spec = LordDreamFight(me, LORD_ANACONDRA);
        spec.portal.tag = TAG_PORTAL;
        spec.portal.mustMeet = true;    // CLEAR1-DIAG-ANACONDRA: a bot named to the portal crosses a patch to it
        spec.dream.onEnter = [this](Player* dreamer) { OnDreamerEntered(dreamer); };    // every entry (D3 note 4)
        spec.portal.onClosed = [this](uint32 taken) { OnPortalClosed(taken); };
        spec.dream.onWake = [this](Player* player, ObjectGuid guid, DungeonKit::DreamWake why)
        {
            OnDreamerWoke(player, guid, why);
        };
        _dream.Arm(me, std::move(spec));

        _sowAt = Tune::kSowFirstMs(_heroic);
        _healAt = Tune::kHealFirstMs;
        _boltAt = Tune::kBoltFirstMs;
        _thornsPollAt = Tune::kThornsPollMs;
        Describe();
        _arena.Engage(me);
        LogAn("engage", Acore::StringFormat("heroic={} who={} places={} first-portal={}ms dream={}ms fragment={}",
            _heroic ? 1 : 0, who ? who->GetName() : "-", plan.places, plan.firstMs, plan.dreamLimitMs,
            plan.fragment ? 1 : 0));
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        if (_dream.HoldsEvade(me, why))
            return;     // s10 #9 A, rule 77: a living group member dreams; she holds
        LogAn("evade", Acore::StringFormat("reason={} patches={} sows={} sprouts={} kicks={}", uint32(why),
            _patches.size(), _sows, _sprouts, _kicks));
        _ending = true;
        if (_dream.Armed())
            _dream.Evaded(me);  // portal shut, Fragment stood down, every dreamer woken
        Cleanup("evade");
        BossAI::EnterEvadeMode(why);
    }

    void JustDied(Unit* killer) override
    {
        Talk(SAY_DEATH);
        LogAn("death", Acore::StringFormat("killer={} patches={} sows={} sprouts={} stomps={} heals={} kicks={} "
            "portals={} dreamers={}", killer ? killer->GetName() : "-", _patches.size(), _sows, _sprouts, _stompCount,
            _healsLanded, _kicks, _portals, _dreamersTotal));
        _ending = true;
        if (_dream.Armed())
            _dream.OwnerDied(me);   // the Fragment is lost with its lord (rule 79); the instance marks it at DONE
        Cleanup("death");
        BossAI::JustDied(killer);
    }

    // Her kit units (patch looks, seed anchors, the Fragment) are tracked for the cleanup and kept passive: no zone in
    // combat (BossAI's default would pull them in before the dream's phase change; KT-WC's note).
    void JustSummoned(Creature* summon) override
    {
        summons.Summon(summon);
        summon->SetReactState(REACT_PASSIVE);
    }

    void SummonedCreatureDies(Creature* summon, Unit* killer) override
    {
        _dream.OnSummonDied(me, summon);    // the Fragment killed: reported (rule 79)
        BossAI::SummonedCreatureDies(summon, killer);
    }

    void DoAction(int32 action) override
    {
        if (!_engaged)
            return;
        switch (action)
        {
            case ACTION_TEST_SOW:
                Sow(false, "test");
                break;
            case ACTION_TEST_SOW_ME:
                Sow(true, "test");
                break;
            case ACTION_TEST_SLUMBER:
                _slumberAt = _now;
                break;
            case ACTION_TEST_HEAL:
                _healAt = _now;
                break;
            case ACTION_TEST_BOLT:
                _boltAt = _now;
                break;
            case ACTION_TEST_SPROUT:
            {
                std::vector<Position> const spots = SeedSpots(SeedLayout{ 0, 1 }, nullptr);
                for (Position const& at : spots)
                    Sprout(at, "test");
                break;
            }
            case ACTION_TEST_GROW:
                GrowAll(Tune::kOvergrowthStepYd, "test");
                break;
            case ACTION_TEST_VOLLEY:
                Volley("test");
                break;
            default:
                break;
        }
    }

    uint32 GetData(uint32 id) const override
    {
        switch (id)
        {
            case DATA_TEST_ENGAGED:
                return _engaged ? 1 : 0;
            case DATA_TEST_PATCHES:
                return uint32(_patches.size());
            case DATA_TEST_SEEDS:
                return uint32(_seeds.size());
            case DATA_TEST_KICKS:
                return _kicks;
            default:
                return 0;
        }
    }

    // `.dbtest wailing anacondra state`.
    std::string DescribeState()
    {
        std::string patches;
        for (Patch const& p : _patches)
            patches += Acore::StringFormat(" #{}({:.0f},{:.0f} r{:.1f})", p.serial, p.at.GetPositionX(),
                p.at.GetPositionY(), p.radius);
        return Acore::StringFormat("engaged={} heroic={} t={}s | sow in {} slumber in {} heal in {} bolt in {} | "
            "bar={} wreathed={} | patches={}{} | seeds={} landings={} | dreamers={} portal={} | sows={} sprouts={} "
            "stomps={} heals={} kicks={} portals={}", _engaged ? 1 : 0, _heroic ? 1 : 0, _now / 1000,
            Until(_sowAt, _now), Until(_slumberAt, _now), Until(_healAt, _now), Until(_boltAt, _now),
            BarName(_bar.bar), _wreathed ? 1 : 0, _patches.size(), patches.empty() ? std::string(" -") : patches,
            _seeds.size(), _landings.size(), _dream.World().Count(), _dream.Portal().IsOpen() ? "open" : "shut",
            _sows, _sprouts, _stompCount, _healsLanded, _kicks, _portals);
    }

    void UpdateAI(uint32 diff) override
    {
        WailingCavernsRework::NoAssist(me);     // rule 29, LESSONS L1: every tick, before UpdateVictim
        bool const fighting = UpdateVictim();
        if (!fighting && !_dream.Holding(me))
            return;
        if (!_engaged)
            return;
        if (fighting && !_arena.Update(me, diff))
            return;     // off her cavern, or nobody in it for 10 s: evading (the release wakes everyone)

        // The dream, the seeds, the landings and the patches move every tick, cast or not; while she holds (every
        // living player dreams) only these run (rule 77: the dream-side beats).
        _now += diff;
        _dream.Update(me, diff);
        _seedSoaks.Update(me, diff);
        FlushStomps();
        UpdateLandings();
        UpdatePatches(diff);
        UpdateThorns(diff);
        if (!fighting)
            return;

        if (_now >= _sowAt)
            Sow(false, "timer");

        CheckBar();     // F-1c (R-1-N M1): a bar that failed on completion never gates the rest
        if (me->HasUnitState(UNIT_STATE_CASTING) || _bar.bar != Bar::None)
            return;
        switch (NextBar(_now >= _slumberAt, _now >= _healAt, _now >= _boltAt))
        {
            case Bar::Slumber:
                TrySlumber();
                break;
            case Bar::Heal:
                TryHeal();
                break;
            case Bar::Bolt:
                TryBolt();
                break;
            default:
                break;
        }
        if (!me->HasUnitState(UNIT_STATE_CASTING))
            DoMeleeAttackIfReady();     // the Build spec: she closes to melee between casts
    }

    // A bar finished: its effect lands.
    void OnSpellCast(SpellInfo const* spell) override
    {
        BossAI::OnSpellCast(spell);
        if (!spell || !_engaged || _bar.bar == Bar::None || spell->Id != _bar.spell)
            return;
        Bar const bar = _bar.bar;
        ObjectGuid const target = _bar.target;
        _bar = BarState{};
        switch (bar)
        {
            case Bar::Slumber:
                OpenPortal();
                break;
            case Bar::Heal:
                HealLanded();
                break;
            case Bar::Bolt:
                BoltLanded(target);
                break;
            default:
                break;
        }
    }

    // Healing Touch kicked is the reward (rule 81); the other bars cannot be interrupted, and if one fails anyway (a
    // death, a charm) it is tried again in a second.
    void OnSpellFailed(SpellInfo const* spell) override
    {
        BossAI::OnSpellFailed(spell);
        if (!spell || !_engaged || _bar.bar == Bar::None || spell->Id != _bar.spell || !me->IsAlive())
            return;     // a death interrupts the bar before JustDied: no kick counted on the corpse
        if (_bar.bar == Bar::Heal)
        {
            ++_kicks;
            LogAn("heal-kicked", Acore::StringFormat("kicks={}", _kicks));
        }
        else
        {
            LogAn("bar-failed", Acore::StringFormat("bar={}", BarName(_bar.bar)));
            if (_bar.bar == Bar::Slumber)
                _slumberAt = _now + Tune::kBarRetryMs;
        }
        _bar = BarState{};
    }

private:
    struct BarState
    {
        Bar bar = Bar::None;
        uint32 spell = 0;
        ObjectGuid target;
    };

    struct Patch
    {
        uint32 serial = 0;
        Position at;
        uint32 bornAt = 0;
        float bonusYd = 0.f;
        float radius = Tune::kPatchStartYd;
        DungeonKit::GrowingZone awake;      // normal: both worlds; heroic: the waking world at its radius
        DungeonKit::GrowingZone dream;      // heroic: the dream's, 5 yd wider (rule 78)
        ObjectGuid disc;                    // normal: phase 3; heroic: phase 1
        ObjectGuid dreamDisc;               // heroic: phase 2 at the dream's radius
    };

    struct Landing
    {
        Position at;
        uint32 landAt = 0;
        bool sprout = false;
        MechanicHandle marker;
    };

    struct Seed
    {
        uint32 serial = 0;
        ObjectGuid dreamer;
        Position at;
        ObjectGuid anchor;
        ObjectGuid object;
        uint32 soak = 0;
        bool stomped = false;
    };

    struct Stomp
    {
        uint32 serial = 0;
        ObjectGuid taker;
    };

    void LogAn(char const* mechanic, std::string const& detail = {}) const
    {
        DungeonKit::LogMechanic(kLogDungeon, kKey, mechanic, Acore::StringFormat("hp={} t={}{}{}",
            uint32(me->GetHealthPct()), _now / 1000, detail.empty() ? "" : " ", detail));
    }

    // s7 #30 (j) A: kneeling channel at rest, standing in the fight.
    void Kneel(bool kneel)
    {
        if (kneel)
        {
            me->SetStandState(kStandStateKneel);
            if (!me->HasAura(SPELL_NATURE_CHANNELING))
                me->AddAura(SPELL_NATURE_CHANNELING, me);
        }
        else
        {
            me->RemoveAurasDueToSpell(SPELL_NATURE_CHANNELING);
            me->SetStandState(kStandStateStand);
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The fight's players and the floor
    // ----------------------------------------------------------------------------------------------------------------

    // The awake players of her fight: alive, in combat with her, not dreaming (rule 78: a hit never crosses worlds).
    std::vector<Player*> AwakePlayers() const
    {
        std::vector<Player*> out;
        for (auto const& ref : me->GetMap()->GetPlayers())
        {
            Player* p = ref.GetSource();
            if (Counts(p) && !DungeonKit::IsDreaming(p) && p->IsInCombatWith(me))
                out.push_back(p);
        }
        return out;
    }

    // Every player of her fight in either world: the awake players and her own dream's dreamers (rule 76: another
    // lord's dreamers are never hers). U5 B: the Thorn Volley's targets.
    std::vector<Player*> FightPlayers() const
    {
        std::vector<Player*> out = AwakePlayers();
        for (ObjectGuid const& guid : _dream.World().Dreamers())
        {
            Player* p = ObjectAccessor::GetPlayer(*me, guid);
            if (Counts(p) && DungeonKit::IsDreaming(p) && std::find(out.begin(), out.end(), p) == out.end())
                out.push_back(p);
        }
        return out;
    }

    // A floor point of her cavern near `refZ` (the room polygon and z band, off the south-west rim), or nullopt.
    std::optional<float> FloorAt(Vec2 p, float refZ) const
    {
        float const h = me->GetMap()->GetHeight(kPhaseBoth, p.x, p.y, refZ + 3.f, true);
        if (h <= INVALID_HEIGHT || std::fabs(h - refZ) > kFloorProbeYd)
            return std::nullopt;
        if (!_room.Contains(p, h) || NearRim(p))
            return std::nullopt;
        return h;
    }

    std::vector<PatchCircle> PatchCircles(bool dreamSide) const
    {
        std::vector<PatchCircle> out;
        for (Patch const& p : _patches)
            out.push_back({ V(p.at), p.at.GetPositionZ(), dreamSide ? DreamRadius(_heroic, p.radius) : p.radius });
        return out;
    }

    // Rule 82 (s7 #21 A): a uniform floor pick minYd..maxYd from `near`, outside the patches (the dream's radius; a
    // heroic near-her seed only the awake radius, R1-Q2 B: SeedAvoidRadius) and SproutKeepOffSeedYd from every
    // `keepOff` seed (CP-11), apart from `taken`; logged when only the best effort was found.
    std::optional<Position> PickFloor(Position const& near, float minYd, float maxYd,
        std::vector<Vec2> const& taken, char const* what, bool nearHer = false,
        std::vector<Vec2> const& keepOff = {}) const
    {
        DungeonKit::FloorSpotRules rules;
        rules.near = V(near);
        rules.minRange = minYd;
        rules.maxRange = maxYd;
        for (Patch const& p : _patches)
            rules.avoid.push_back({ V(p.at), SeedAvoidRadius(_heroic, nearHer, p.radius) });
        for (Vec2 const& seed : keepOff)
            rules.avoid.push_back({ seed, SproutKeepOffSeedYd(_heroic) });
        rules.avoidMargin = 1.f;
        rules.awayFrom = taken;
        rules.minFromAway = Tune::kSeedSpacingYd;
        rules.tries = 32;
        float const refZ = near.GetPositionZ();
        std::optional<DungeonKit::FloorSpot> const spot = DungeonKit::PickFloorSpotFrom(rules,
            []() { return float(rand_norm()); }, [this, refZ](Vec2 p) { return FloorAt(p, refZ); });
        if (!spot)
        {
            LogAn("floor-fallback", Acore::StringFormat("what={} near=({:.1f}, {:.1f}) no floor", what,
                near.GetPositionX(), near.GetPositionY()));
            return std::nullopt;
        }
        if (!spot->full)
            LogAn("floor-best-effort", Acore::StringFormat("what={} at=({:.1f}, {:.1f})", what, spot->p.x, spot->p.y));
        return Position(spot->p.x, spot->p.y, spot->z, 0.f);
    }

    // AN7: one place's seed (or sprout) spots: N 1 / H 2 within 3-8 yd of her, the rest 2-6 yd from random awake
    // players (with none awake: near her too). `dreamer` is left out of the awake players (it is dreaming anyway).
    // `keepOff`: live seeds a sprout keeps off (CP-11).
    std::vector<Position> SeedSpots(SeedLayout layout, Player const* dreamer,
        std::vector<Vec2> const& keepOff = {}) const
    {
        std::vector<Position> out;
        std::vector<Vec2> taken;
        auto keep = [&out, &taken](std::optional<Position> const& p)
        {
            if (!p)
                return;
            out.push_back(*p);
            taken.push_back(V(*p));
        };
        for (uint32 i = 0; i < layout.nearHer; ++i)
            keep(PickFloor(me->GetPosition(), Tune::kSeedNearHerMinYd, Tune::kSeedNearHerMaxYd, taken, "seed-her",
                true, keepOff));
        std::vector<Player*> awake = AwakePlayers();
        awake.erase(std::remove(awake.begin(), awake.end(), dreamer), awake.end());
        for (uint32 i = 0; i < layout.nearPlayers; ++i)
        {
            if (awake.empty())
            {
                keep(PickFloor(me->GetPosition(), Tune::kSeedNearHerMinYd, 2.f * Tune::kSeedNearHerMaxYd, taken,
                    "seed-her-fallback", false, keepOff));
                continue;
            }
            Player const* p = awake[urand(0, uint32(awake.size()) - 1)];
            keep(PickFloor(p->GetPosition(), Tune::kSeedNearPlayerMinYd, Tune::kSeedNearPlayerMaxYd, taken,
                "seed-player", false, keepOff));
        }
        return out;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // AN1 Sow and the landings (Sow and sprouts)
    // ----------------------------------------------------------------------------------------------------------------
    void Sow(bool forceHer, char const* why)
    {
        SowAt where = forceHer ? SowAt::Boss : SowTargetFor(_heroic, _sows);
        Player* target = nullptr;
        if (where == SowAt::Player)
        {
            DungeonKit::PickRule rule = RandomPlayerRule();
            for (ObjectGuid const& guid : _dream.World().Dreamers())
                rule.exclude.push_back(guid.GetRawValue());
            std::vector<Player*> picked = DungeonKit::PickPlayers(me, rule, 1);
            if (!picked.empty() && !DungeonKit::IsDreaming(picked.front()))
                target = picked.front();
            else
                where = SowAt::Boss;    // nobody awake to pick: her own feet (logged)
        }
        Position spot = target ? target->GetPosition() : me->GetPosition();
        spot = OffRim(spot);
        MechanicHandle const h = Land(spot, false);
        ++_sows;
        _sowAt = _now + Tune::kSowEveryMs(_heroic);
        LogAn("sow", Acore::StringFormat("why={} at={} target={} spot=({:.1f}, {:.1f}) ok={}", why,
            where == SowAt::Boss ? "boss" : "player", target ? target->GetName() : "-", spot.GetPositionX(),
            spot.GetPositionY(), h ? 1 : 0));
    }

    // AN7: a seed left in the dream takes root in the waking world.
    void Sprout(Position const& at, char const* why)
    {
        Position const spot = OffRim(at);
        MechanicHandle const h = Land(spot, true);
        ++_sprouts;
        if (_now >= _sproutLineAt)
        {
            Talk(EMOTE_SPROUT);
            _sproutLineAt = _now + Tune::kSproutLineEveryMs;
        }
        LogAn("sprout", Acore::StringFormat("why={} spot=({:.1f}, {:.1f}) ok={} sprouts={}", why, spot.GetPositionX(),
            spot.GetPositionY(), h ? 1 : 0, _sprouts));
    }

    // The south-west rim rule (the digest): no patch center within 3 yd of the drops.
    Position OffRim(Position const& spot) const
    {
        Vec2 const p = V(spot);
        if (!NearRim(p))
            return spot;
        Vec2 const moved = ClampOffRim(p);
        float z = spot.GetPositionZ();
        float const h = me->GetMap()->GetHeight(kPhaseBoth, moved.x, moved.y, z + 3.f, true);
        if (h > INVALID_HEIGHT && std::fabs(h - z) <= kFloorProbeYd)
            z = h;
        LogAn("rim-clamp", Acore::StringFormat("from=({:.1f}, {:.1f}) to=({:.1f}, {:.1f})", p.x, p.y, moved.x,
            moved.y));
        return Position(moved.x, moved.y, z, spot.GetOrientation());
    }

    // A Sow or a sprout: the awake-only 5 yd marker (rule 78), then at its end a patch and a volley (UpdateLandings).
    MechanicHandle Land(Position const& spot, bool sprout)
    {
        uint32 const warn = sprout ? Tune::kSproutWarnMs(_heroic) : Tune::kSowWarnMs;
        float const pct = sprout ? Tune::kSproutPct(_heroic) : Tune::kSowPct(_heroic);
        float const radius = sprout ? Tune::kSproutRadiusYd : Tune::kSowRadiusYd;
        MechanicRef ref = Mechanic::Zone(me, BossMechanics::Shapes::Circle(BossMechanics::Anchor(spot), radius),
            Ms(warn));
        if (!ref.IsValid())
            return {};
        ref.Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_NATURE).Spell(sprout ? SPELL_SPROUT : SPELL_SOW)
            .Weakened().Within(_bounds).Tag(sprout ? TAG_SPROUT : TAG_SOW);
        ApplyDreamSide(ref, DungeonKit::DreamSide::Awake);
        MechanicHandle const h = ref.Handle();
        Landing l;
        l.at = spot;
        l.landAt = _now + warn;
        l.sprout = sprout;
        l.marker = h;
        _landings.push_back(l);
        return h;
    }

    void UpdateLandings()
    {
        for (auto it = _landings.begin(); it != _landings.end();)
        {
            if (_now < it->landAt)
            {
                ++it;
                continue;
            }
            Landing const l = *it;
            it = _landings.erase(it);
            AddPatch(l.at, l.sprout ? "sprout" : "sow");
            if (l.sprout && _now < _sproutVolleyUntil)
            {
                // R-C4 B: this sprout shares the volley that just fired
                LogAn("volley-shared", Acore::StringFormat("why=sprout volleys={}", _volleys));
                continue;
            }
            Volley(l.sprout ? "sprout" : "sow");
            if (l.sprout)
                _sproutVolleyUntil = _now + Tune::kSproutVolleyShareMs;
        }
    }

    // AN3: every player of the fight in either world, unavoidable (U5 B, HANDOFF s10 batch 1: the dreamers too).
    void Volley(char const* why)
    {
        GuidSet targets;
        for (Player* p : FightPlayers())
            targets.insert(p->GetGUID());
        if (targets.empty())
            return;
        MechanicHandle const h = HitBothWorlds(targets, Tune::kVolleyPct(_heroic), SPELL_THORN_VOLLEY,
            SPELL_SCHOOL_NATURE, TAG_VOLLEY);
        me->CastSpell(me, SPELL_VOLLEY_LOOK, true);
        ++_volleys;
        LogAn("volley", Acore::StringFormat("why={} hit={} pct={:.0f} ok={} volleys={}", why, targets.size(),
            Tune::kVolleyPct(_heroic), h ? 1 : 0, _volleys));
    }

    // The kit's RegistryHit (DungeonKitFields.h) in both worlds, as Cobrahn's Shudder: a RunOut measured from her on
    // exactly these players, NoTelegraph, warn 0, no Weakened, with the both-world phase mask so its hidden resolve
    // caster sees the dreamers too (rule 78).
    MechanicHandle HitBothWorlds(GuidSet const& targets, float pct, uint32 spellId, uint8 school, uint32 tag)
    {
        GuidSet found;
        float reach = 0.f;
        float dz = 0.f;
        for (ObjectGuid const& guid : targets)
        {
            Player* player = ObjectAccessor::GetPlayer(*me, guid);
            if (!Counts(player))
                continue;
            found.insert(guid);
            reach = std::max(reach, me->GetExactDist2d(player));
            dz = std::max(dz, std::fabs(player->GetPositionZ() - me->GetPositionZ()));
        }
        if (found.empty())
            return {};
        float constexpr kMarginYd = 10.f;
        BossMechanics::Eligibility who;
        who.carriers = found;
        MechanicRef ref = Mechanic::RunOut(me, nullptr, reach + kMarginYd, Ms(0));
        ref.Targets(found).From(BossMechanics::MeasuredFrom::Owner).NoTelegraph().ZTolerance(dz + kMarginYd)
            .Damage(pct).TankDamage(pct).School(school).Spell(spellId).Tag(tag);
        ApplyDreamSide(ref, DungeonKit::DreamSide::Both, who);
        return ref.Handle();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // AN2 Bramble Patches
    // ----------------------------------------------------------------------------------------------------------------
    DungeonKit::GrowingZoneSpec PatchSpec(Position const& at, float radius, DungeonKit::DreamSide side, uint32 tag,
        char const* name) const
    {
        DungeonKit::GrowingZoneSpec spec;
        spec.anchor = BossMechanics::Anchor(at);
        spec.fromYd = radius;
        spec.toYd = radius;                 // grown by hand (Overgrowth, the missed heals)
        spec.warnMs = Tune::kPatchFirstWarnMs;
        spec.stepWarnMs = Tune::kPatchStepWarnMs;
        spec.tickMs = Tune::kPatchTickMs;
        spec.pct = Tune::kPatchPct(_heroic);
        spec.tankPct = Tune::kPatchPct(_heroic);
        spec.school = SPELL_SCHOOL_NATURE;
        spec.spellId = SPELL_BRAMBLE_PATCH;
        spec.rider = SPELL_BRAMBLE_SLOW;
        spec.tag = tag;
        BossMechanics::SpotBounds const bounds = _bounds;
        spec.configure = [side, bounds](MechanicRef& ref)
        {
            ApplyDreamSide(ref, side);      // rule 78: the world it is drawn and judged in
            ref.Within(bounds);
        };
        spec.dungeon = kLogDungeon;
        spec.boss = kKey;
        spec.name = name;
        return spec;
    }

    Creature* Disc(Position const& at, float radius, uint32 phaseMask)
    {
        TempSummon* disc = me->SummonCreature(NPC_BRAMBLE_PATCH, at, TEMPSUMMON_MANUAL_DESPAWN);
        if (!disc)
            return nullptr;
        disc->SetPhaseMask(phaseMask, true);
        disc->SetDisplayId(kDisplayNatureDisc, DiscScale(radius));     // one call: a display change resets the scale
        return disc;
    }

    void AddPatch(Position const& at, char const* why)
    {
        for (uint32 n = PatchesToWither(_patches.size(), _heroic); n > 0 && !_patches.empty(); --n)
        {
            LogAn("patch-wither", Acore::StringFormat("serial={} live={}", _patches.front().serial, _patches.size()));
            DropPatch(_patches.front());
            _patches.pop_front();
        }
        _patches.emplace_back();
        Patch& p = _patches.back();
        p.serial = ++_patchSerial;
        p.at = at;
        p.bornAt = _now;
        p.radius = PatchRadius(_heroic, 0, 0.f);
        bool started = false;
        if (_heroic)
        {
            started = p.awake.Start(me, PatchSpec(at, p.radius, DungeonKit::DreamSide::Awake, TAG_PATCH, "patch"));
            p.dream.Start(me, PatchSpec(at, DreamRadius(true, p.radius), DungeonKit::DreamSide::Dream, TAG_PATCH_DREAM,
                "patch-dream"));
            if (Creature* disc = Disc(at, p.radius, kPhaseAwake))
                p.disc = disc->GetGUID();
            if (Creature* disc = Disc(at, DreamRadius(true, p.radius), kPhaseDream))
                p.dreamDisc = disc->GetGUID();
        }
        else
        {
            started = p.awake.Start(me, PatchSpec(at, p.radius, DungeonKit::DreamSide::Both, TAG_PATCH, "patch"));
            if (Creature* disc = Disc(at, p.radius, kPhaseBoth))
                p.disc = disc->GetGUID();
        }
        if (Creature* disc = ObjectAccessor::GetCreature(*me, p.disc))
            disc->CastSpell(disc, SPELL_SOW_LAND, true);
        LogAn("patch", Acore::StringFormat("why={} serial={} at=({:.1f}, {:.1f}) r={:.1f} live={} ok={}", why,
            p.serial, at.GetPositionX(), at.GetPositionY(), p.radius, _patches.size(), started ? 1 : 0));
    }

    void DropPatch(Patch& p)
    {
        p.awake.Cancel(me);
        p.dream.Cancel(me);
        for (ObjectGuid const& guid : { p.disc, p.dreamDisc })
            if (Creature* disc = guid.IsEmpty() ? nullptr : ObjectAccessor::GetCreature(*me, guid))
                disc->DespawnOrUnsummon();
    }

    void GrowPatch(Patch& p, float radius)
    {
        if (radius <= p.radius + 0.01f)
            return;
        p.radius = radius;
        p.awake.GrowTo(me, radius);
        if (_heroic)
            p.dream.GrowTo(me, DreamRadius(true, radius));
        if (Creature* disc = p.disc.IsEmpty() ? nullptr : ObjectAccessor::GetCreature(*me, p.disc))
            disc->SetDisplayId(kDisplayNatureDisc, DiscScale(radius));
        if (Creature* disc = p.dreamDisc.IsEmpty() ? nullptr : ObjectAccessor::GetCreature(*me, p.dreamDisc))
            disc->SetDisplayId(kDisplayNatureDisc, DiscScale(DreamRadius(true, radius)));
    }

    // Heroic Overgrowth (s7 #22 A): each patch 1 yd per full 15 s of its own; the missed heals' bonus on top.
    void UpdatePatches(uint32 diff)
    {
        for (Patch& p : _patches)
        {
            p.awake.Update(me, diff);
            p.dream.Update(me, diff);
            if (!_heroic)
                continue;
            float const want = PatchRadius(true, _now - p.bornAt, p.bonusYd);
            if (want > p.radius + 0.01f)
            {
                GrowPatch(p, want);
                LogAn("overgrowth", Acore::StringFormat("serial={} r={:.1f}", p.serial, p.radius));
            }
        }
    }

    // A heroic Healing Touch that lands (and `.dbtest ... grow`): every patch now standing grows.
    void GrowAll(float yd, char const* why)
    {
        for (Patch& p : _patches)
        {
            p.bonusYd += yd;
            GrowPatch(p, PatchRadius(_heroic, _now - p.bornAt, p.bonusYd));
        }
        LogAn("grow-all", Acore::StringFormat("why={} by={:.0f} patches={}", why, yd, _patches.size()));
    }

    // AN4 Thorns in the Garden: her wreath while she stands in a patch (its waking radius).
    void UpdateThorns(uint32 diff)
    {
        _thornsClock += diff;
        if (_thornsClock < _thornsPollAt)
            return;
        _thornsClock = 0;
        bool const inside = InAnyPatch(V(me->GetPosition()), me->GetPositionZ(), PatchCircles(false));
        if (inside == _wreathed)
            return;
        _wreathed = inside;
        if (inside)
        {
            int32 const bp = int32(ThornsAmount(_heroic));
            me->CastCustomSpell(me, SPELL_THORNS_IN_THE_GARDEN, &bp, nullptr, nullptr, true);
        }
        else
            me->RemoveAurasDueToSpell(SPELL_THORNS_IN_THE_GARDEN);
        LogAn(inside ? "thorns-on" : "thorns-off", Acore::StringFormat("per-hit={}", ThornsAmount(_heroic)));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The bars: Druid's Slumber, Healing Touch, Lightning Bolt
    // ----------------------------------------------------------------------------------------------------------------
    bool StartBar(Bar bar, uint32 spell, Unit* target, int32 const* bp0 = nullptr)
    {
        SpellCastResult const r = bp0 ? me->CastCustomSpell(target, spell, bp0, nullptr, nullptr, false)
            : me->CastSpell(target, spell, false);
        if (r != SPELL_CAST_OK)
        {
            LogAn("bar-refused", Acore::StringFormat("bar={} result={}", BarName(bar), uint32(r)));
            return false;
        }
        _bar.bar = bar;
        _bar.spell = spell;
        _bar.target = target ? target->GetGUID() : ObjectGuid::Empty;
        return true;
    }

    // F-1c (R-1-N M1, R-1-S M1, as Skum's CheckBoltBar): a bar whose cast ended without OnSpellCast or OnSpellFailed
    // (the engine fails it on completion when the target dreams, died, or left line of sight or range) is cleared and
    // logged; a lost Slumber is tried again in a second, as OnSpellFailed does. No kick counts. It cannot fire on the
    // bar's first tick: StartBar records the bar only after CastSpell returned OK, with the spell already current.
    void CheckBar()
    {
        if (!BarLost(_bar.bar, me->FindCurrentSpellBySpellId(_bar.spell) != nullptr))
            return;
        LogAn("bar-lost", Acore::StringFormat("bar={} (the cast ended without landing)", BarName(_bar.bar)));
        if (_bar.bar == Bar::Slumber)
            _slumberAt = _now + Tune::kBarRetryMs;
        _bar = BarState{};
    }

    void TrySlumber()
    {
        _slumberAt = _now + _slumberEveryMs;
        Talk(EMOTE_SLUMBER);
        Talk(SAY_SLUMBER);
        if (!StartBar(Bar::Slumber, SPELL_DRUIDS_SLUMBER, me))
            _slumberAt = _now + Tune::kBarRetryMs;
        else
            LogAn("slumber", Acore::StringFormat("next={}ms", _slumberEveryMs));
    }

    void TryHeal()
    {
        _healAt = _now + Tune::kHealEveryMs;
        int32 const bp = int32(HealAmount(_heroic, me->GetMaxHealth()));
        if (StartBar(Bar::Heal, SPELL_HEALING_TOUCH, me, &bp))
        {
            Mechanic::NoteNextCastIn(me, SPELL_HEALING_TOUCH, Ms(Tune::kHealEveryMs));
            LogAn("heal-cast", Acore::StringFormat("amount={}", bp));
        }
        else
            _healAt = _now + Tune::kBarRetryMs;
    }

    void TryBolt()
    {
        _boltAt = _now + Tune::kBoltEveryMs;
        Unit* victim = me->GetVictim();
        if (!victim || !victim->IsPlayer())
            return;     // a pet holds her: melee only this round
        if (!StartBar(Bar::Bolt, SPELL_LIGHTNING_BOLT, victim))
            _boltAt = _now + Tune::kBarRetryMs;
    }

    void HealLanded()
    {
        ++_healsLanded;
        LogAn("heal", Acore::StringFormat("pct={:.0f} heals={}", Tune::kHealPct(_heroic), _healsLanded));
        if (_heroic)
            GrowAll(Tune::kMissedHealGrowYd, "heal");
    }

    void BoltLanded(ObjectGuid targetGuid)
    {
        Player* target = targetGuid.IsEmpty() ? nullptr : ObjectAccessor::GetPlayer(*me, targetGuid);
        if (!Counts(target) || DungeonKit::IsDreaming(target))
            return;     // it crossed during the bar: RegistryHit cannot reach a dreamer (D3 note 2, rule 78)
        float const pct = BoltPct(_heroic, _wreathed);
        DungeonKit::RegistryHitSpec spec;
        spec.pct = pct;
        spec.tankPct = pct;
        spec.school = SPELL_SCHOOL_NATURE;
        spec.spellId = SPELL_LIGHTNING_BOLT_HIT;
        spec.weakened = false;
        spec.tag = TAG_BOLT;
        DungeonKit::RegistryHit(me, GuidSet{ target->GetGUID() }, spec);
        LogAn("bolt", Acore::StringFormat("target={} pct={:.0f} wreathed={}", target->GetName(), pct,
            _wreathed ? 1 : 0));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // AN7 the Shared Dream: the portal, the seeds, the stake
    // ----------------------------------------------------------------------------------------------------------------

    // s7 #21 A: the plan's spot while she stands 10-20 yd from it, else the floor point 15 yd from her nearest it.
    Position PortalSpot() const
    {
        DreamPlanNow const plan = DreamPlanFor(me, LORD_ANACONDRA);
        Vec2 const her = V(me->GetPosition());
        std::vector<PatchCircle> const patches = PatchCircles(false);
        auto clear = [&patches](Vec2 p, float z)
        {
            return !InAnyPatch(p, z, patches);
        };
        if (PlanSpotFits(DungeonKit::Distance(her, V(plan.portal)))
            && clear(V(plan.portal), plan.portal.GetPositionZ()))
            return plan.portal;
        std::optional<Position> fallback;
        for (Vec2 const& c : PortalRing(her, V(plan.portal)))
        {
            std::optional<float> const z = FloorAt(c, me->GetPositionZ());
            if (!z)
                continue;
            float const facing = std::atan2(her.y - c.y, her.x - c.x);
            if (clear(c, *z))
                return Position(c.x, c.y, *z, facing);
            if (!fallback)
                fallback = Position(c.x, c.y, *z, facing);
        }
        if (fallback)
            return *fallback;
        LogAn("portal-spot-fallback", "no floor 15 yd round her: the plan's spot");
        return plan.portal;
    }

    void OpenPortal()
    {
        Position const at = PortalSpot();
        GameObject* portal = _dream.OpenPortal(me, at);
        ++_portals;
        LogAn("portal", Acore::StringFormat("at=({:.1f}, {:.1f}, {:.1f}) places={} ok={} fragment={}",
            at.GetPositionX(), at.GetPositionY(), at.GetPositionZ(), _portalPlaces, portal ? 1 : 0,
            _dream.Carried().IsUp() ? 1 : 0));
    }

    // The world's onEnter: this dreamer's seeds (N 3, H 6) in the dream, one held one-seat Soak each for that dreamer
    // (drill row 2).
    void OnDreamerEntered(Player* dreamer)
    {
        if (!dreamer)
            return;
        ++_dreamersTotal;
        std::vector<Position> spots = SeedSpots(SeedLayoutFor(_heroic), dreamer);
        // R-C4 A follow-up (CLEAR4): the seeds are one exclusive claim group served lowest id first, so place them
        // nearest the dreamer first; a far seed placed first held his one claim while his near MustMeet seeds were
        // left (tr-20261210-184527-1: must=2 and 3, no stomps).
        std::stable_sort(spots.begin(), spots.end(), [dreamer](Position const& a, Position const& b)
        {
            return dreamer->GetExactDist2d(a) < dreamer->GetExactDist2d(b);
        });
        uint32 placed = 0;
        uint32 mustMeet = 0;    // R-C4 A: placed within kSeedMustMeetYd of the dreamer
        for (Position const& at : spots)
            if (PlaceSeed(dreamer, at))
            {
                ++placed;
                if (dreamer->GetExactDist2d(at) <= Tune::kSeedMustMeetYd)
                    ++mustMeet;
            }
        LogAn("seeds", Acore::StringFormat("dreamer={} bot={} placed={} of {} must={}", dreamer->GetName(),
            IsBotPlayer(dreamer) ? 1 : 0, placed, SeedLayoutFor(_heroic).Total(), mustMeet));
        if (!placed)
            _dream.World().Wake(me, dreamer, DungeonKit::DreamWake::Job);   // no seed could stand: nothing to do
    }

    bool PlaceSeed(Player* dreamer, Position const& at)
    {
        Creature* anchor = _dream.World().SummonDream(me, NPC_DREAM_SEED, at, kPhaseDream);
        if (!anchor)
            return false;
        Seed seed;
        seed.serial = ++_seedSerial;
        seed.dreamer = dreamer->GetGUID();
        seed.at = at;
        seed.anchor = anchor->GetGUID();
        if (GameObject* go = _dream.World().SummonDreamObject(me, GO_DREAM_SEED, at, kPhaseDream, kSeedLifeSec))
            seed.object = go->GetGUID();

        DungeonKit::DwellSoakSpec spec;
        spec.radius = Tune::kSeedStompYd;
        spec.zBand = Tune::kSeedZBandYd;
        spec.dwell = Ms(0);                         // walking over it
        spec.who.carriers = GuidSet{ dreamer->GetGUID() };
        spec.who.auraSpell = SPELL_DREAMING;        // rule 78: a dream-only shape
        spec.who.minStacks = 1;
        spec.oneClaimPerBot = true;                 // one seed at a time: a route
        spec.tag = TAG_SEED;
        // BM-W1 (F18): drawn and judged in the dream. MustMeet only near the dreamer: R-C2 A (user 2026-12-10,
        // CLEAR2) took it off after it walked heroic dreamers 14-41 yd through 20%/s dream patches to their deaths
        // (run tr-20261210-040744-1); R-C4 A (user 2026-12-10, CLEAR3) puts it back within kSeedMustMeetYd, since
        // unstomped seeds sprouted into stacked volleys. The portal keeps its MustMeet.
        bool const mustMeet = dreamer->GetExactDist2d(at) <= Tune::kSeedMustMeetYd;
        spec.configure = [mustMeet](MechanicRef& ref)
        {
            ref.PhaseMask(kPhaseDream);
            if (mustMeet)
                ref.MustMeet();
        };
        uint32 const serial = seed.serial;
        spec.onDone = [this, serial](Player* taker, Unit* /*anchor*/)
        {
            _stomps.push_back({ serial, taker ? taker->GetGUID() : ObjectGuid::Empty });
        };
        spec.dungeon = kLogDungeon;
        spec.boss = kKey;
        spec.name = "seed";
        seed.soak = _seedSoaks.Add(me, anchor, std::move(spec));
        _seeds.push_back(seed);
        return true;
    }

    void DespawnSeed(Seed const& seed, bool stomped)
    {
        if (seed.soak)
            _seedSoaks.Cancel(me, seed.soak);
        if (GameObject* go = seed.object.IsEmpty() ? nullptr : ObjectAccessor::GetGameObject(*me, seed.object))
            go->DespawnOrUnsummon();
        if (Creature* anchor = seed.anchor.IsEmpty() ? nullptr : ObjectAccessor::GetCreature(*me, seed.anchor))
        {
            if (stomped)
            {
                anchor->CastSpell(anchor, SPELL_SEED_STOMP, true);
                anchor->DespawnOrUnsummon(Ms(kStompLookMs));
            }
            else
                anchor->DespawnOrUnsummon();
        }
    }

    // The stomps caught by the held Soaks this tick (deferred out of DwellSoaks::Update): all of a dreamer's seeds
    // stomped wakes them clean (the job).
    void FlushStomps()
    {
        if (_stomps.empty())
            return;
        std::vector<Stomp> stomps;
        stomps.swap(_stomps);
        GuidSet done;
        for (Stomp const& s : stomps)
        {
            auto it = std::find_if(_seeds.begin(), _seeds.end(), [&s](Seed const& seed)
            {
                return seed.serial == s.serial;
            });
            if (it == _seeds.end() || it->stomped)
                continue;
            it->soak = 0;       // the held Soak is already gone
            it->stomped = true;
            ++_stompCount;
            DespawnSeed(*it, true);
            uint32 const left = uint32(std::count_if(_seeds.begin(), _seeds.end(), [&it](Seed const& seed)
            {
                return seed.dreamer == it->dreamer && !seed.stomped;
            }));
            LogAn("seed-stomp", Acore::StringFormat("serial={} dreamer={} left={}", s.serial, it->dreamer.ToString(),
                left));
            if (!left)
                done.insert(it->dreamer);
        }
        for (ObjectGuid const& guid : done)
            if (Player* dreamer = ObjectAccessor::GetPlayer(*me, guid))
                _dream.World().Wake(me, dreamer, DungeonKit::DreamWake::Job);
    }

    // The world's onWake (after the kit's Fragment report): the seeds still standing sprout unless the job was done
    // or the fight is ending (SproutsOnWake).
    void OnDreamerWoke(Player* /*player*/, ObjectGuid guid, DungeonKit::DreamWake why)
    {
        // A wake of the fight's end (the bundle's release: a dreamer it can no longer find reads as Left) is no stake.
        bool const sprout = _engaged && !_ending && SproutsOnWake(why);
        std::vector<Position> left;
        for (auto it = _seeds.begin(); it != _seeds.end();)
        {
            if (it->dreamer != guid)
            {
                ++it;
                continue;
            }
            if (!it->stomped)
            {
                left.push_back(it->at);
                DespawnSeed(*it, false);
            }
            it = _seeds.erase(it);
        }
        LogAn("dream-woke", Acore::StringFormat("dreamer={} why={} seeds-left={} sprout={}", guid.ToString(),
            DungeonKit::DreamWakeName(why), left.size(), sprout ? 1 : 0));
        if (sprout)
            for (Position const& at : left)
                Sprout(at, "dream-left");
    }

    // The portal's onClosed: every place nobody took sprouts its whole set ("whether or not anyone takes it").
    void OnPortalClosed(uint32 taken)
    {
        uint32 const untaken = _portalPlaces > taken ? _portalPlaces - taken : 0;
        LogAn("portal-closed", Acore::StringFormat("taken={} places={} sprouts={}", taken, _portalPlaces,
            UntakenSprouts(_heroic, _portalPlaces, taken)));
        if (!_engaged || _ending)
            return;
        std::vector<Vec2> live;     // CP-11: an empty place's sprouts keep off the dreamers' live seeds
        for (Seed const& seed : _seeds)
            if (!seed.stomped)
                live.push_back(V(seed.at));
        for (uint32 i = 0; i < untaken; ++i)
            for (Position const& at : SeedSpots(SeedLayoutFor(_heroic), nullptr, live))
                Sprout(at, "portal-empty");
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Bots and the cleanup
    // ----------------------------------------------------------------------------------------------------------------
    void Describe()
    {
        BossMechanics::Descriptor d;
        // s7 #28 A: Healing Touch is the kick (normal a reward, heroic expected); the bolt and the portal bar cannot
        // be interrupted (do not spend a kick on them).
        d.interrupts.emplace_back(uint32(NPC_ANACONDRA), uint32(SPELL_HEALING_TOUCH), Tune::kHealKickPriority,
            Ms(Tune::kHealEveryMs));
        d.interrupts.emplace_back(uint32(NPC_ANACONDRA), uint32(SPELL_DRUIDS_SLUMBER), uint8(0));
        d.interrupts.emplace_back(uint32(NPC_ANACONDRA), uint32(SPELL_LIGHTNING_BOLT), uint8(0));
        _dream.Describe(d);     // s10 #12 A: the bots never attack the Fragment of Nightmare
        Mechanic::Describe(me, std::move(d));
    }

    // RB-1: everything of the pull in one place: the bar, the landings, the patches and their looks, the seeds and
    // their Soaks, the wreath, the clocks and counters, the leash. The dream bundle's end paths run before this.
    void Cleanup(char const* why)
    {
        bool const casting = _bar.bar != Bar::None;
        _bar = BarState{};
        if (casting && me->IsAlive())
            me->InterruptNonMeleeSpells(false);
        for (Landing const& l : _landings)
            if (l.marker)
                Mechanic::Cancel(me, l.marker);
        _landings.clear();
        for (Patch& p : _patches)
            DropPatch(p);
        _patches.clear();
        for (Seed const& s : _seeds)
            DespawnSeed(s, false);
        _seeds.clear();
        _seedSoaks.Clear(me);
        _stomps.clear();
        if (_wreathed || me->HasAura(SPELL_THORNS_IN_THE_GARDEN))
            me->RemoveAurasDueToSpell(SPELL_THORNS_IN_THE_GARDEN);
        _wreathed = false;
        if (_engaged)
            LogAn("cleanup", Acore::StringFormat("why={}", why));
        _engaged = false;
        _now = 0;
        _sowAt = _slumberAt = _healAt = _boltAt = kNever;
        _thornsClock = 0;
        _sproutLineAt = 0;
        _sproutVolleyUntil = 0;
        _sows = _sprouts = _stompCount = _healsLanded = _kicks = _portals = _volleys = _dreamersTotal = 0;
        _arena.Reset();
        _ending = false;
    }

    DungeonKit::ArenaGuard _arena;
    Arena _room;
    BossMechanics::SpotBounds _bounds;
    DungeonKit::DreamFight _dream;
    DungeonKit::DwellSoaks _seedSoaks;
    std::list<Patch> _patches;          // oldest first; stable addresses (the zones are members)
    std::vector<Landing> _landings;
    std::vector<Seed> _seeds;
    std::vector<Stomp> _stomps;
    BarState _bar;
    uint32 _now = 0;
    uint32 _sowAt = kNever;
    uint32 _slumberAt = kNever;
    uint32 _healAt = kNever;
    uint32 _boltAt = kNever;
    uint32 _slumberEveryMs = 30000;
    uint32 _portalPlaces = 1;
    uint32 _thornsClock = 0;
    uint32 _thornsPollAt = Tune::kThornsPollMs;
    uint32 _sproutLineAt = 0;
    uint32 _sproutVolleyUntil = 0;      // R-C4 B: sprouts landing before this share the last sprout volley
    uint32 _patchSerial = 0;
    uint32 _seedSerial = 0;
    uint32 _sows = 0;
    uint32 _sprouts = 0;
    uint32 _stompCount = 0;
    uint32 _healsLanded = 0;
    uint32 _kicks = 0;
    uint32 _portals = 0;
    uint32 _volleys = 0;
    uint32 _dreamersTotal = 0;
    bool _wreathed = false;
    bool _ending = false;               // an end path (reset, evade, death) is releasing the dream
    bool _heroic = false;
    bool _engaged = false;
};

namespace
{
    boss_lady_anacondra_rework* AnacondraAI(ChatHandler* handler)
    {
        Creature* boss = WailingCavernsTest::FindBoss(handler, NPC_ANACONDRA);
        if (!boss)
            return nullptr;
        auto* ai = boss->IsAIEnabled ? dynamic_cast<boss_lady_anacondra_rework*>(boss->AI()) : nullptr;
        if (!ai)
            handler->SendErrorMessage("Lady Anacondra does not run boss_lady_anacondra_rework.");
        return ai;
    }

    bool Fire(ChatHandler* handler, int32 action, char const* what)
    {
        boss_lady_anacondra_rework* ai = AnacondraAI(handler);
        if (!ai)
            return false;
        if (!ai->GetData(DATA_TEST_ENGAGED))
        {
            handler->SendErrorMessage("Lady Anacondra is not in combat: pull her first.");
            return false;
        }
        ai->DoAction(action);
        handler->PSendSysMessage("anacondra {}: fired. {}", what, ai->DescribeState());
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return WailingCavernsTest::ShowBossInfo(handler, NPC_ANACONDRA, BOSS_ANACONDRA);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_lady_anacondra_rework* ai = AnacondraAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("anacondra: {}", ai->DescribeState());
        return true;
    }

    bool HandleSow(ChatHandler* handler) { return Fire(handler, ACTION_TEST_SOW, "sow"); }
    bool HandleSowMe(ChatHandler* handler) { return Fire(handler, ACTION_TEST_SOW_ME, "sowme"); }
    bool HandleSlumber(ChatHandler* handler) { return Fire(handler, ACTION_TEST_SLUMBER, "slumber"); }
    bool HandleHeal(ChatHandler* handler) { return Fire(handler, ACTION_TEST_HEAL, "heal"); }
    bool HandleBolt(ChatHandler* handler) { return Fire(handler, ACTION_TEST_BOLT, "bolt"); }
    bool HandleSprout(ChatHandler* handler) { return Fire(handler, ACTION_TEST_SPROUT, "sprout"); }
    bool HandleGrow(ChatHandler* handler) { return Fire(handler, ACTION_TEST_GROW, "grow"); }
    bool HandleVolley(ChatHandler* handler) { return Fire(handler, ACTION_TEST_VOLLEY, "volley"); }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",    HandleInfo,    SEC_GAMEMASTER, Console::No },
            { "state",   HandleState,   SEC_GAMEMASTER, Console::No },
            { "sow",     HandleSow,     SEC_GAMEMASTER, Console::No },
            { "sowme",   HandleSowMe,   SEC_GAMEMASTER, Console::No },
            { "slumber", HandleSlumber, SEC_GAMEMASTER, Console::No },
            { "heal",    HandleHeal,    SEC_GAMEMASTER, Console::No },
            { "bolt",    HandleBolt,    SEC_GAMEMASTER, Console::No },
            { "sprout",  HandleSprout,  SEC_GAMEMASTER, Console::No },
            { "grow",    HandleGrow,    SEC_GAMEMASTER, Console::No },
            { "volley",  HandleVolley,  SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_lady_anacondra_rework()
{
    if (kBound)
        RegisterDungeonReworkCreatureAI(boss_lady_anacondra_rework, WailingCavernsRework::kInstanceScriptName);
    WailingCavernsTest::RegisterBoss("anacondra", TestCommands());
}
