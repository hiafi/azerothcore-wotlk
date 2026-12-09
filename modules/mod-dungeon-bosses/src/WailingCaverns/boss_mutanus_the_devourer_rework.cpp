/*
 * mod-dungeon-bosses, Wailing Caverns D9: Mutanus the Devourer (3654), the full clear's last fight, normal (level 20)
 * and heroic (60), with the hard mode's hooks for D9H (MutanusFight.h). Build spec: docs/dungeons/wailing-caverns-
 * rework.md "## Mutanus the Devourer" (Build spec, the reworked awakening); handoff section 3.5 D9 digest, rules 76-84,
 * the kick table, 3.6, 3.7, 3.8, 3.9 rows 1 and 9, s7 #9 A, #10 A, #12 A, #13 A, #18 A, #27 A, #30 (f, g), #35 A.
 * Replaces SmartAI 3654 rows 0-6 (the S0 rev drops them: the walk to the bed, Naralex's Nightmare 7967, Terrify 7399
 * and Thundercrack 8150 became this slice's copies, the death's Naralex data and instance data 4 became the rework
 * instance's slot 7 DONE and this file's Naralex scene) and Nightmare Ectoplasm 5763's (the stock counter feed). Bound
 * by S0's apps/dbc-tools source/npcs/wailing_caverns/mutanus_the_devourer.py binding (this WP adds the ectoplasm's
 * script there); the numbers in MutanusLogic.h; the texts and the dream thorn GO in rev_mutanus_wailing_caverns.sql.
 *
 * The scene that summons him (the Disciple's gossip, the 10 s channel, the wipe's return, Naralex's waking) is
 * npc_naralex_awakening_rework.cpp; the instance (S0) owns the awakening's state and its persistence.
 *
 * The Shared Dream is KT-WC's kit through FangLordDream.h, wired as D1, D3 and D4 proved it: one DungeonKit::DreamFight
 * armed at the pull from LordDreamFight(me, kLordCount) (Mutanus's red portal, no Fragment), this fight's callbacks
 * added before Arm, every end path through the bundle guarded by Armed() and an _ending flag, the thorns
 * DungeonKit::ObjectJobs jobs made dream jobs by DreamJob (their completions queued and handled after the jobs'
 * Update), dream-only shapes through ApplyDreamSide, the dreamer's setup in the world's onEnter, the dream units
 * summoned with World().SummonDream and passive.
 *
 * Every firing logs one INFO line "wailing-caverns-build mutanus <mechanic> hp=<pct> t=<s> ..."; `.dbtest wailing
 * mutanus <mechanic>` fires one (nightmare, crack, terrify, devour, spill, thorn, eat, lunge, wipe) and `state` prints
 * the clocks; `ritual` starts the scene from Waiting without the gossip.
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitDream.h"
#include "DungeonKitObjectJobs.h"
#include "FangLordDream.h"
#include "GameObject.h"
#include "InstanceScript.h"
#include "Map.h"
#include "MechanicDescriptor.h"
#include "MutanusFight.h"
#include "MutanusLogic.h"
#include "NaralexAwakening.h"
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
#include <functional>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

using namespace Acore::ChatCommands;
using namespace WailingCavernsRework;
using namespace WailingCavernsMutanus;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;

namespace
{
    char constexpr kKey[] = "mutanus";

    uint32 constexpr kNever = std::numeric_limits<uint32>::max();
    uint32 constexpr kPointCrawl = 1;
    uint32 constexpr kEctoplasmCorpseMs = 300000;      // its corpse keeps its loot (Wailing Essence) this long
    uint32 constexpr kDreamObjectLifeSec = 120;
    uint32 constexpr kCrawlPollMs = 500;

    enum MutanusTestActions : int32
    {
        ACTION_TEST_NIGHTMARE = 1,
        ACTION_TEST_CRACK,
        ACTION_TEST_TERRIFY,
        ACTION_TEST_DEVOUR,
        ACTION_TEST_SPILL,
        ACTION_TEST_THORN,
        ACTION_TEST_EAT,
        ACTION_TEST_LUNGE,
        ACTION_TEST_WIPE,
    };

    enum MutanusData : uint32
    {
        DATA_TEST_ENGAGED = 1,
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

    Creature* SummonerOf(Creature* me)
    {
        TempSummon* summon = me ? me->ToTempSummon() : nullptr;
        Unit* summoner = summon ? summon->GetSummonerUnit() : nullptr;
        return summoner ? summoner->ToCreature() : nullptr;
    }

    // The registered hard mode package (D9H's AddSC_; MutanusFight.h).
    WailingCavernsMutanus::MutanusHardModeFactory& HardModeFactory()
    {
        static WailingCavernsMutanus::MutanusHardModeFactory factory;
        return factory;
    }
}

struct boss_mutanus_the_devourer_rework : public BossAI, public WailingCavernsMutanus::MutanusFight
{
    explicit boss_mutanus_the_devourer_rework(Creature* creature)
        : BossAI(creature, BOSS_MUTANUS), _arena(NaralexChamberArena(), LeashOptions(kKey)),
        _room(NaralexChamberArena()), _bounds(FloorBounds(BOSS_MUTANUS))
    {
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The encounter's end paths
    // ----------------------------------------------------------------------------------------------------------------
    void Reset() override
    {
        // Before _Reset: every dreamer wakes (rule 77). Only once armed: the bundle's release sweeps every dream aura
        // on the map, and a fresh summon's Reset must never wake another fight's dreamers (D1's pitfall 1).
        _ending = true;
        if (_dream.Armed())
            _dream.Reset(me);
        Cleanup("reset");
        _Reset();
    }

    void JustEngagedWith(Unit* who) override
    {
        BossAI::JustEngagedWith(who);
        if (!me->IsEngaged())
            return;     // BossAI evaded

        Cleanup("pull");
        _heroic = DungeonKit::IsHeroicMap(me);
        _engaged = true;
        _now = 0;

        // RB-24: the verdict at every pull. Heroic with the armed flag asks D9H's package for this pull's object.
        _hardMode = false;
        if (_heroic && instance && instance->GetData(DATA_HARD_MODE))
        {
            _hm = CreateMutanusHardMode(*this);
            _hardMode = _hm != nullptr;
            if (!_hardMode)
                LogMu("hardmode-none", Acore::StringFormat("registered={}", MutanusHardModeRegistered() ? 1 : 0));
        }
        _tier = TierOf(_heroic, _hardMode);
        if (_hardMode)
        {
            me->SetCreateHealth(Tune::kHardModeHealth);
            me->SetMaxHealth(Tune::kHardModeHealth);
            me->SetHealth(Tune::kHardModeHealth);
        }
        SendMutanusVerdict(me, _hardMode);
        OnBossPull(me, kKey, _hardMode);
        BossMechanics::EncounterOptions options;
        options.bossStateId = BOSS_MUTANUS;
        Mechanic::BeginEncounter(me, options);

        // The dream (rule 77): KT-WC's bundle on Mutanus's red portal plan, this fight's callbacks before Arm.
        DreamPlanNow const plan = DreamPlanFor(me, kLordCount);
        _nightmareEveryMs = plan.everyMs;
        _nightmareAt = FirstNightmareBarMs(plan.firstMs);
        DungeonKit::DreamFightSpec spec = LordDreamFight(me, kLordCount);
        spec.portal.tag = TAG_PORTAL;
        spec.portal.onClosed = [this](uint32 taken) { OnPortalClosed(taken); };
        spec.dream.onEnter = [this](Player* dreamer) { OnDreamerEntered(dreamer); };
        spec.dream.onWake = [this](Player* player, ObjectGuid guid, DungeonKit::DreamWake why)
        {
            OnDreamerWoke(player, guid, why);
        };
        _dream.Arm(me, std::move(spec));

        _crackAt = Tune::kCrackFirstMs;
        _terrifyAt = Tune::kTerrifyFirstMs;
        _devourAt = _heroic ? Tune::kDevourFirstMs : kNever;
        _thresholds.clear();
        if (_hm)
            for (float pct : _hm->HealthThresholds())
                _thresholds.push_back({ pct, false });
        Describe();
        _arena.Engage(me);
        LogMu("engage", Acore::StringFormat("tier={} who={} health={} places={} first-portal={}ms dream={}ms "
            "hooks={}", TierName(_tier), who ? who->GetName() : "-", me->GetMaxHealth(), plan.places, plan.firstMs,
            plan.dreamLimitMs, MutanusHardModeRegistered() ? 1 : 0));
        if (_hm)
            _hm->OnEngage(*this);
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        if (_dream.HoldsEvade(me, why))
            return;     // s10 #9 A, rule 77: a living group member dreams; he holds
        bool const wasFighting = _engaged;
        LogMu("evade", Acore::StringFormat("reason={} eaten={} fed={}", uint32(why), _eaten, FedStacks()));
        EndHardMode(false);
        _ending = true;
        if (_dream.Armed())
            _dream.Evaded(me);  // portal shut, every dreamer woken
        Cleanup("evade");
        BossAI::EnterEvadeMode(why);
        if (!wasFighting)
            return;
        // The wipe (s7 #13 A): he and every add go; the Disciple gets his gossip back at the ritual spot (his look
        // follows the state). The instance's backstop writes the same on slot 7's NOT_STARTED.
        if (AwakeningStateOf(me) == AWAKE_FIGHT)
            SetAwakeningState(me, AWAKE_WAITING, "wipe");
        me->DespawnOrUnsummon(Ms(Tune::kWipeDespawnMs));
    }

    void JustDied(Unit* killer) override
    {
        LogMu("death", Acore::StringFormat("killer={} tier={} portals={} dreamers={} thorns-pulled={} thorns-left={} "
            "spills={} eaten={} fed={} devours={} cracks={} terrifies={} lunges={}", killer ? killer->GetName() : "-",
            TierName(_tier), _portals, _dreamersTotal, _thornsPulled, _thornsLeft, _spills, _eaten, FedStacks(),
            _devours, _cracks, _terrifies, _lunges));
        EndHardMode(true);
        _ending = true;
        if (_dream.Armed())
            _dream.OwnerDied(me);
        Cleanup("death");
        BossAI::JustDied(killer);   // slot 7 DONE: the instance writes the awakening Done (and slot 9 when armed)
        // The scene (s7 #13 A): Naralex wakes, says his stock lines 3 to 5 and stays (normal).
        if (Creature* naralex = FindNaralex(me))
            if (naralex->IsAlive() && naralex->IsAIEnabled)
                naralex->AI()->DoAction(ACTION_NARALEX_WAKES);
    }

    // His kit units are tracked for the cleanup and kept passive: no zone in combat (BossAI's default would pull them
    // in before the dream's phase change; KT-WC's note). The ectoplasms stay off the summon list: BossAI::_JustDied
    // despawns it, and a dead ectoplasm's corpse keeps its loot (Wailing Essence, Smart Drinks).
    void JustSummoned(Creature* summon) override
    {
        summon->SetReactState(REACT_PASSIVE);
        if (summon->GetEntry() == NPC_NIGHTMARE_ECTOPLASM)
            return;
        summons.Summon(summon);
    }

    void SummonedCreatureDies(Creature* summon, Unit* killer) override
    {
        _dream.OnSummonDied(me, summon);
        if (summon && DropFromPile(summon->GetGUID()) && !_ending)
            LogMu("killed", Acore::StringFormat("what={} by={}", summon->GetEntry() == NPC_NIGHTMARE_THORN ? "thorn"
                : "ectoplasm", killer ? killer->GetName() : "-"));
        BossAI::SummonedCreatureDies(summon, killer);
    }

    void SummonedCreatureDespawn(Creature* summon) override
    {
        if (summon)
            DropFromPile(summon->GetGUID());
        BossAI::SummonedCreatureDespawn(summon);
    }

    void DoAction(int32 action) override
    {
        if (action == ACTION_EMERGE)
        {
            Emerge();
            return;
        }
        if (!_engaged)
            return;
        switch (action)
        {
            case ACTION_TEST_NIGHTMARE:
                _nightmareAt = _now;
                break;
            case ACTION_TEST_CRACK:
                _crackAt = _now;
                break;
            case ACTION_TEST_TERRIFY:
                _terrifyAt = _now;
                break;
            case ACTION_TEST_DEVOUR:
                _devourAt = _now;
                break;
            case ACTION_TEST_SPILL:
                Spill(1, "test");
                break;
            case ACTION_TEST_THORN:
                if (Player* p = NearestFightPlayer())
                    SpawnWakingThorn(p->GetPosition(), "test");
                break;
            case ACTION_TEST_EAT:
                EatNearest();
                break;
            case ACTION_TEST_LUNGE:
                if (_td.active)
                    _td.lungeAt = _now;
                break;
            case ACTION_TEST_WIPE:
                if (_dream.Armed())
                    _dream.World().WakeAll(me, DungeonKit::DreamWake::Script);
                EnterEvadeMode(EVADE_REASON_SEQUENCE_BREAK);
                break;
            default:
                break;
        }
    }

    uint32 GetData(uint32 id) const override
    {
        return id == DATA_TEST_ENGAGED && _engaged ? 1 : 0;
    }

    // `.dbtest wailing mutanus state`.
    std::string DescribeState()
    {
        std::string hm = _hm ? _hm->Describe() : std::string();
        return Acore::StringFormat("engaged={} tier={} t={}s swallowed={} | nightmare in {} crack in {} terrify in {} "
            "devour in {} | bar={} | dream={} thorns={}/{} dreamers={} portal={} lunge in {} | pile={} eaten={} fed={} "
            "unravel={} | portals={} spills={} devours={} cracks={} terrifies={} lunges={} | hooks={}{}{}",
            _engaged ? 1 : 0, TierName(_tier), _now / 1000, _swallowed ? 1 : 0, Until(_nightmareAt, _now),
            Until(_crackAt, _now), Until(_terrifyAt, _now), Until(_devourAt, _now), BarName(_bar.bar),
            _td.active ? 1 : 0, _td.pulled, uint32(_td.thorns.size()), _dream.World().Count(),
            _dream.Portal().IsOpen() ? "open" : "shut", _td.active ? Until(_td.lungeAt, _now) : std::string("-"),
            uint32(_pile.size()), _eaten, FedStacks(), DungeonKit::Stacks(me, SPELL_UNRAVELING), _portals, _spills,
            _devours, _cracks, _terrifies, _lunges, MutanusHardModeRegistered() ? 1 : 0, hm.empty() ? "" : " | ", hm);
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
            return;     // off his chamber, or nobody in it for 10 s: evading (the release wakes everyone)

        // The dream, the thorns, the lunge, the pile and the eating move every tick, cast or not; while he holds
        // (every living player dreams) only these run (rule 77: the dream-side beats).
        _now += diff;
        _dream.Update(me, diff);
        _thornJobs.Update(me, diff);
        FlushThornDone();
        UpdateThornDream();
        UpdatePile(diff);
        UpdateEatQueue();
        UpdateThresholds();
        if (_hm)
            _hm->OnUpdate(*this, diff);
        if (!fighting || !me->IsAlive())
            return;

        CheckBar();
        if (me->HasUnitState(UNIT_STATE_CASTING) || _bar.bar != Bar::None)
            return;
        Bar const next = NextBar(!_swallowed && _now >= _nightmareAt, !_swallowed && _now >= _devourAt,
            _now >= _crackAt, _now >= _terrifyAt);
        if (next != Bar::None)
        {
            StartBar(next);
            if (me->HasUnitState(UNIT_STATE_CASTING) || _bar.bar != Bar::None)
                return;
        }
        DoMeleeAttackIfReady();
    }

    // A bar finished: its effect lands (Thundercrack's and Terrify's hits are the registry's, on the same clock).
    void OnSpellCast(SpellInfo const* spell) override
    {
        BossAI::OnSpellCast(spell);
        if (!spell || !_engaged || _bar.bar == Bar::None || spell->Id != _bar.spell)
            return;
        Bar const bar = _bar.bar;
        _bar = BarState{};
        switch (bar)
        {
            case Bar::Nightmare:
                StartThornDream();
                break;
            case Bar::Devour:
                DevourLands();
                break;
            default:
                break;
        }
    }

    // No bar of his can be interrupted (InterruptFlags 0); if one fails anyway (a death, a charm) its registry shape
    // is canceled and the bar is tried again in a second (rule 15).
    void OnSpellFailed(SpellInfo const* spell) override
    {
        BossAI::OnSpellFailed(spell);
        if (!spell || !_engaged || _bar.bar == Bar::None || spell->Id != _bar.spell || !me->IsAlive())
            return;
        LogMu("bar-failed", Acore::StringFormat("bar={}", BarName(_bar.bar)));
        RetryBar();
    }

    // A bar whose cast ended with neither hook (Spell::_cast's CheckCast failing at completion, Spell::update's
    // cancel): without this the gate in UpdateAI would hold every later bar and his melee for the pull (R-1-N M1, as
    // Skum's CheckBoltBar). Treated as a failed bar.
    void CheckBar()
    {
        if (_bar.bar == Bar::None || me->FindCurrentSpellBySpellId(_bar.spell))
            return;
        LogMu("bar-lost", Acore::StringFormat("bar={} (the cast ended without landing)", BarName(_bar.bar)));
        RetryBar();
    }

    // The failed bar's shape canceled and the bar tried again in a second.
    void RetryBar()
    {
        if (_bar.shape)
            Mechanic::Cancel(me, _bar.shape);
        switch (_bar.bar)
        {
            case Bar::Nightmare:
                _nightmareAt = _now + Tune::kBarRetryMs;
                break;
            case Bar::Devour:
                me->SetEmoteState(EMOTE_ONESHOT_NONE);
                _devourAt = _now + Tune::kBarRetryMs;
                break;
            case Bar::Crack:
                _crackAt = _now + Tune::kBarRetryMs;
                break;
            case Bar::Terrify:
                _terrifyAt = _now + Tune::kBarRetryMs;
                break;
            default:
                break;
        }
        _bar = BarState{};
    }

    // ----------------------------------------------------------------------------------------------------------------
    // MutanusFight (MutanusFight.h; D9H's view of the encounter)
    // ----------------------------------------------------------------------------------------------------------------
    Creature* Boss() override
    {
        return me;
    }

    InstanceScript* Instance() override
    {
        return instance;
    }

    bool Heroic() const override
    {
        return _heroic;
    }

    bool HardMode() const override
    {
        return _hardMode;
    }

    uint64 ClockMs() const override
    {
        return _now;
    }

    std::vector<Player*> FightPlayers() override
    {
        return Players(false);
    }

    void Log(char const* mechanic, std::string const& detail = {}) override
    {
        LogMu(mechanic, detail);
    }

    DungeonKit::DreamWorld& Dream() override
    {
        return _dream.World();
    }

    void SetSwallowed(bool on, char const* why) override
    {
        if (on == _swallowed)
            return;
        _swallowed = on;
        if (on)
        {
            // "No portal, thorns or ectoplasms in this phase" (S:1691): the waking beats stop; the pile goes.
            if (_bar.bar == Bar::Nightmare || _bar.bar == Bar::Devour)
                CancelBar("swallowed");
            _dream.Portal().Clear(me);
            if (_td.active)
                EndThornDream("swallowed", false);
            ClearPile("swallowed");
            me->SetPhaseMask(kPhaseBoth, true);     // s7 #9 A: the fight cannot evade
            _nightmareAt = kNever;
            _devourAt = kNever;
        }
        else
        {
            me->SetPhaseMask(kPhaseAwake, true);
            _nightmareAt = _now + Tune::kSwallowNightmareMs;
            _devourAt = _heroic ? _now + Tune::kSwallowDevourMs : kNever;
        }
        LogMu("swallowed", Acore::StringFormat("{} why={}", on ? 1 : 0, why ? why : "-"));
    }

    bool Swallowed() const override
    {
        return _swallowed;
    }

    uint32 Eaten() const override
    {
        return _eaten;
    }

    uint32 FedStacks() const override
    {
        return DungeonKit::Stacks(me, _hardMode ? SPELL_FED_HARD_MODE : SPELL_FED);
    }

    std::vector<ObjectGuid> Pile() const override
    {
        std::vector<ObjectGuid> out;
        out.reserve(_pile.size());
        for (auto const& entry : _pile)
            out.push_back(entry.first);
        return out;
    }

    BossMechanics::SpotBounds const& Bounds() const override
    {
        return _bounds;
    }

private:
    struct BarState
    {
        Bar bar = Bar::None;
        uint32 spell = 0;
        MechanicHandle shape;           // the registry shape the bar warns of (Thundercrack, Terrify, Devour's ring)
    };

    struct DreamThorn
    {
        ObjectGuid go;
        uint32 job = 0;
        Position at;
        bool pulled = false;
    };

    // One Naralex's Nightmare: the thorns on dream Naralex, the two dream-selves, the portal's look and the lunge.
    struct ThornDream
    {
        bool active = false;
        std::vector<DreamThorn> thorns;
        uint32 pulled = 0;
        ObjectGuid dreamMutanus;
        ObjectGuid dreamNaralex;
        ObjectGuid portalLook;
        bool portalOk = false;          // a portal that never opened costs nothing (logged)
        uint32 lungeAt = kNever;
        uint32 lungeLandAt = kNever;
        MechanicHandle lunge;
    };

    struct PileUnit
    {
        bool thorn = false;
        bool dragged = false;           // Devour pulled it in: eaten at the jump's end
        MechanicHandle keepAway;
        uint32 keepAwayUntil = 0;
    };

    void LogMu(char const* mechanic, std::string const& detail = {}) const
    {
        DungeonKit::LogMechanic(kLogDungeon, kKey, mechanic, Acore::StringFormat("hp={} t={}{}{}",
            uint32(me->GetHealthPct()), _now / 1000, detail.empty() ? "" : " ", detail));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The players and the floor
    // ----------------------------------------------------------------------------------------------------------------

    // The players of his fight: alive, not game masters, in combat with him, or dreaming within the chamber (rule 76:
    // nobody of another section is near). `awakeOnly` leaves the dreamers out (rule 78).
    std::vector<Player*> Players(bool awakeOnly) const
    {
        std::vector<Player*> out;
        for (auto const& ref : me->GetMap()->GetPlayers())
        {
            Player* p = ref.GetSource();
            if (!Counts(p))
                continue;
            bool const dreaming = DungeonKit::IsDreaming(p);
            if (awakeOnly && dreaming)
                continue;
            bool const near = p->GetExactDist2d(kNaralexBed.x, kNaralexBed.y) <= Tune::kFightRangeYd;
            if (p->IsInCombatWith(me) || (dreaming && near))
                out.push_back(p);
        }
        return out;
    }

    // The targets of a waking-world hit: the awake players, or everyone while he is swallowed (all dream then).
    GuidSet HitTargets() const
    {
        GuidSet out;
        for (Player* p : Players(!_swallowed))
            out.insert(p->GetGUID());
        return out;
    }

    DungeonKit::DreamSide HitSide() const
    {
        return _swallowed ? DungeonKit::DreamSide::Both : DungeonKit::DreamSide::Awake;
    }

    Player* NearestFightPlayer() const
    {
        Player* best = nullptr;
        for (Player* p : Players(true))
            if (!best || me->GetExactDist2d(p) < me->GetExactDist2d(best))
                best = p;
        return best;
    }

    // The floor under (x, y) near `refZ`, inside his chamber (s7 #18 A: the rivers are floor).
    std::optional<float> FloorZ(Vec2 p, float refZ) const
    {
        float const h = me->GetMap()->GetHeight(kPhaseAwake, p.x, p.y, refZ + 3.f, true);
        if (h <= INVALID_HEIGHT + 1.f || std::fabs(h - refZ) > Tune::kFloorProbeYd)
            return std::nullopt;
        if (!_room.Contains(p, h))
            return std::nullopt;
        return h;
    }

    Position BedFloor() const
    {
        float z = kMutanusStop.z;
        if (std::optional<float> const fz = FloorZ(kNaralexBed.XY(), kMutanusStop.z))
            z = *fz;
        return Position(kNaralexBed.x, kNaralexBed.y, z, kNaralexBed.o);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The emergence (the Disciple's ritual ends: NaralexAwakening.h's Fight)
    // ----------------------------------------------------------------------------------------------------------------
    void Emerge()
    {
        if (_engaged || !me->IsAlive())
            return;
        std::vector<Player*> inRoom;
        for (auto const& ref : me->GetMap()->GetPlayers())
        {
            Player* p = ref.GetSource();
            if (Counts(p) && _room.Contains(V(p->GetPosition()), p->GetPositionZ()))
                inRoom.push_back(p);
        }
        if (inRoom.empty())
        {
            LogMu("emerge-empty", "nobody in the chamber: back to Waiting");
            if (AwakeningStateOf(me) == AWAKE_FIGHT)
                SetAwakeningState(me, AWAKE_WAITING, "nobody");
            me->DespawnOrUnsummon(Ms(Tune::kWipeDespawnMs));
            return;
        }
        Player* first = inRoom.front();
        for (Player* p : inRoom)
            if (me->GetExactDist2d(p) < me->GetExactDist2d(first))
                first = p;
        LogMu("emerge", Acore::StringFormat("players={} first={}", inRoom.size(), first->GetName()));
        for (Player* p : inRoom)
            me->EngageWithTarget(p);
        AttackStart(first);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The bars
    // ----------------------------------------------------------------------------------------------------------------
    bool CastBar(Bar bar, uint32 spell)
    {
        SpellCastResult const r = me->CastSpell(me, spell, false);
        if (r != SPELL_CAST_OK)
        {
            LogMu("bar-refused", Acore::StringFormat("bar={} result={}", BarName(bar), uint32(r)));
            return false;
        }
        _bar.bar = bar;
        _bar.spell = spell;
        _bar.shape = {};
        return true;
    }

    void CancelBar(char const* why)
    {
        if (_bar.shape)
            Mechanic::Cancel(me, _bar.shape);
        Bar const was = _bar.bar;
        _bar = BarState{};      // before the interrupt: OnSpellFailed then sees no bar
        if (me->IsAlive() && me->HasUnitState(UNIT_STATE_CASTING))
            me->InterruptNonMeleeSpells(false);
        me->SetEmoteState(EMOTE_ONESHOT_NONE);
        if (was != Bar::None)
            LogMu("bar-canceled", Acore::StringFormat("bar={} why={}", BarName(was), why));
    }

    void StartBar(Bar bar)
    {
        switch (bar)
        {
            case Bar::Nightmare:
                _nightmareAt = _now + _nightmareEveryMs;
                if (!CastBar(Bar::Nightmare, SPELL_NARALEX_NIGHTMARE))
                    _nightmareAt = _now + Tune::kBarRetryMs;
                else
                    LogMu("nightmare", Acore::StringFormat("next={}ms", _nightmareEveryMs));
                break;
            case Bar::Devour:
                _devourAt = _now + Tune::kDevourEveryMs;
                StartDevour();
                break;
            case Bar::Crack:
                _crackAt = _now + Tune::kCrackEveryMs(_tier);
                StartCrack();
                break;
            case Bar::Terrify:
                _terrifyAt = _now + Tune::kTerrifyEveryMs(_tier);
                StartTerrify();
                break;
            default:
                break;
        }
    }

    // MU5: the 2 s wind-up, then 10 / 12 / 12 yd round him: a RunOut measured from him on every awake player of the
    // fight (the tank included), Weakened (rule 22).
    void StartCrack()
    {
        GuidSet const targets = HitTargets();
        if (targets.empty())
        {
            LogMu("crack-skipped", "nobody awake");
            return;
        }
        if (!CastBar(Bar::Crack, SPELL_THUNDERCRACK))
        {
            _crackAt = _now + Tune::kBarRetryMs;
            return;
        }
        float const pct = Tune::kCrackPct(_tier);
        float const r = Tune::kCrackRadiusYd(_tier);
        MechanicRef ref = Mechanic::RunOut(me, nullptr, r, Ms(Tune::kCrackWindupMs));
        ref.Targets(targets).From(BossMechanics::MeasuredFrom::Owner).Damage(pct).TankDamage(pct)
            .School(SPELL_SCHOOL_NATURE).Spell(SPELL_THUNDERCRACK_HIT).Weakened().Within(_bounds)
            .Tag(TAG_THUNDERCRACK);
        ApplyDreamSide(ref, HitSide());
        _bar.shape = ref.Handle();
        ++_cracks;
        LogMu("thundercrack", Acore::StringFormat("r={:.0f} pct={:.0f} targets={} cracks={}", r, pct, targets.size(),
            _cracks));
    }

    // MU6: a 2 s cast; anyone facing him then is feared 2 s and Weakened, the tank included (turn away).
    void StartTerrify()
    {
        if (HitTargets().empty())
        {
            LogMu("terrify-skipped", "nobody awake");
            return;
        }
        if (!CastBar(Bar::Terrify, SPELL_TERRIFY))
        {
            _terrifyAt = _now + Tune::kBarRetryMs;
            return;
        }
        float const pct = Tune::kTerrifyPct(_tier);
        BossMechanics::GazeSpec glare(me);
        glare.Range(Tune::kTerrifyRangeYd).Arc(Tune::kTerrifyArcDeg);
        MechanicRef ref = Mechanic::Gaze(me, glare, Ms(Tune::kTerrifyCastMs));
        ref.Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_SHADOW).Spell(SPELL_TERRIFY_HIT).Weakened()
            .Rider(SPELL_TERRIFY_FEAR).Tag(TAG_TERRIFY);
        ApplyDreamSide(ref, HitSide());
        _bar.shape = ref.Handle();
        ++_terrifies;
        LogMu("terrify", Acore::StringFormat("pct={:.0f} terrifies={}", pct, _terrifies));
    }

    // MU4 heroic: a 2.5 s wind-up with his jaws open; then every thorn and ectoplasm within 20 yd is dragged in.
    void StartDevour()
    {
        if (!CastBar(Bar::Devour, SPELL_DEVOUR))
        {
            _devourAt = _now + Tune::kBarRetryMs;
            return;
        }
        me->SetEmoteState(Emote(kEmoteStateJaws));
        Talk(EMOTE_DEVOUR);
        // Humans see his reach; bots never see a Decoy (the keep-away circles are their answer, s7 #10 A).
        MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(static_cast<Unit const*>(me)),
            Tune::kDevourReachYd, Ms(Tune::kDevourCastMs));
        if (ref.IsValid())
        {
            ref.Decoy().Color(BossMechanics::Color::Purple).Tag(TAG_DEVOUR);
            ApplyDreamSide(ref, DungeonKit::DreamSide::Awake);
            _bar.shape = ref.Handle();
        }
        uint32 inReach = 0;
        for (auto const& entry : _pile)
            if (Creature* c = ObjectAccessor::GetCreature(*me, entry.first))
                if (c->IsAlive() && me->GetExactDist2d(c) <= Tune::kDevourReachYd)
                    ++inReach;
        LogMu("devour-bar", Acore::StringFormat("in-reach={} pile={}", inReach, _pile.size()));
    }

    void DevourLands()
    {
        me->SetEmoteState(EMOTE_ONESHOT_NONE);
        uint32 dragged = 0;
        for (auto& [guid, unit] : _pile)
        {
            if (unit.dragged)
                continue;
            Creature* c = ObjectAccessor::GetCreature(*me, guid);
            if (!c || !c->IsAlive())
                continue;
            float const dist = me->GetExactDist2d(c);
            if (dist > Tune::kDevourReachYd)
                continue;
            unit.dragged = true;
            if (unit.keepAway)
                Mechanic::Cancel(me, unit.keepAway);
            unit.keepAway = {};
            if (c->IsAIEnabled)
                c->AI()->DoAction(ACTION_DEVOURED);
            c->SetControlled(false, UNIT_STATE_ROOT);
            c->GetMotionMaster()->Clear();
            DungeonKit::JumpTo(c, me->GetPosition(), Tune::kDevourPullSpeedXY, Tune::kDevourPullSpeedZ,
                SPELL_DEVOUR_PULL, me);
            uint32 const flight = uint32(dist / Tune::kDevourPullSpeedXY * 1000.f) + Tune::kDevourEatPadMs;
            _eatAt.emplace_back(guid, _now + flight);
            ++dragged;
        }
        ++_devours;
        LogMu("devour", Acore::StringFormat("dragged={} devours={}", dragged, _devours));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // MU1 / MU2 / MU3 Naralex's Nightmare: the thorns, the portal, the dream-selves and the lunge
    // ----------------------------------------------------------------------------------------------------------------
    void StartThornDream()
    {
        if (_swallowed)
            return;
        if (_td.active)
            EndThornDream("next", true);
        _td = ThornDream{};
        _td.active = true;
        ++_portals;

        ThornCount const tc = ThornsThisDream(_tier, _eaten);
        if (tc.ceiling)
            LogMu("thorns-ceiling", Acore::StringFormat("eaten={} ceiling={}", _eaten, Tune::kThornsCeiling));
        Position const bed = BedFloor();
        Position const naralexSpot(kNaralexBed.x, kNaralexBed.y, kNaralexBed.z, kNaralexBed.o);
        if (Creature* n = _dream.World().SummonDream(me, NPC_DREAM_NARALEX, naralexSpot, kPhaseDream))
        {
            n->SetStandState(UNIT_STAND_STATE_SLEEP);
            n->CastSpell(n, SPELL_DREAM_SELF, true);
            _td.dreamNaralex = n->GetGUID();
        }
        if (Creature* m = _dream.World().SummonDream(me, NPC_DREAM_MUTANUS, bed, kPhaseDream))
        {
            m->SetControlled(true, UNIT_STATE_ROOT);
            m->CastSpell(m, SPELL_DREAM_SELF, true);
            _td.dreamMutanus = m->GetGUID();
        }

        // The thorns on a ring round the bed, the ring turned by a uniform start (rule 82); each a dream Use job.
        float const start = float(rand_norm()) * 2.f * 3.14159265f;
        for (uint32 i = 0; i < tc.count; ++i)
        {
            Vec2 const c = ThornSpot(kNaralexBed.XY(), i, tc.count, start);
            float z = bed.GetPositionZ();
            if (std::optional<float> const fz = FloorZ(c, bed.GetPositionZ()))
                z = *fz;
            Position const at(c.x, c.y, z, std::atan2(kNaralexBed.y - c.y, kNaralexBed.x - c.x));
            GameObject* go = _dream.World().SummonDreamObject(me, GO_DREAM_THORN, at, kPhaseDream,
                kDreamObjectLifeSec);
            DreamThorn thorn;
            thorn.at = at;
            if (go)
            {
                thorn.go = go->GetGUID();
                DungeonKit::ObjectJobSpec spec;
                spec.useSpell = SPELL_PULL_THORN;
                spec.doneAura = SPELL_THORN_PULLED;
                spec.useRangeYd = Tune::kThornUseRangeYd;
                spec.radius = Tune::kThornSoakYd;
                spec.dwell = Ms(Tune::kThornUseMs);
                spec.tag = TAG_THORN;
                spec.onDone = [this](Player* taker, GameObject* object)
                {
                    // handled after the jobs' Update (never mutate a job from its own onDone: D1's pitfall 3)
                    _thornDone.emplace_back(object ? object->GetGUID() : ObjectGuid::Empty,
                        taker ? taker->GetGUID() : ObjectGuid::Empty);
                };
                spec.dungeon = kLogDungeon;
                spec.boss = kKey;
                spec.name = "thorn";
                thorn.job = _thornJobs.Open(me, go, DreamJob(std::move(spec)));
                if (thorn.job)
                    _thornJobs.NameForBots(me, thorn.job);
            }
            _td.thorns.push_back(thorn);
        }

        DreamPlanNow const plan = DreamPlanFor(me, kLordCount);
        GameObject* portal = _dream.OpenPortal(me, plan.portal);
        _td.portalOk = portal != nullptr;
        if (portal)
            if (TempSummon* look = me->SummonCreature(NPC_NIGHTMARE_PORTAL, plan.portal, TEMPSUMMON_MANUAL_DESPAWN))
            {
                look->CastSpell(look, SPELL_NIGHTMARE_PORTAL, true);
                _td.portalLook = look->GetGUID();
            }
        if (Creature* disciple = FindDisciple(me))
            if (disciple->IsAlive() && disciple->IsAIEnabled)
                disciple->AI()->Talk(SAY_DISCIPLE_PORTAL);
        if (_portals == 1)
            if (Creature* naralex = FindNaralex(me))
                if (naralex->IsAlive() && naralex->IsAIEnabled)
                    naralex->AI()->Talk(EMOTE_NARALEX_VISION);
        LogMu("portal", Acore::StringFormat("n={} at=({:.1f}, {:.1f}, {:.1f}) ok={} places={} thorns={} ring={:.1f} "
            "eaten={}", _portals, plan.portal.GetPositionX(), plan.portal.GetPositionY(), plan.portal.GetPositionZ(),
            portal ? 1 : 0, plan.places, tc.count, ThornRingRadius(tc.count), _eaten));
        Spill(Tune::kEctoplasmsPerCast, "nightmare");
    }

    // The thorns' completions caught in the jobs' Update this tick.
    void FlushThornDone()
    {
        if (_thornDone.empty())
            return;
        std::vector<std::pair<ObjectGuid, ObjectGuid>> done;
        done.swap(_thornDone);
        for (auto const& [goGuid, takerGuid] : done)
        {
            if (!_td.active)
                continue;
            auto it = std::find_if(_td.thorns.begin(), _td.thorns.end(), [&goGuid](DreamThorn const& t)
            {
                return t.go == goGuid;
            });
            if (it == _td.thorns.end() || it->pulled)
                continue;
            it->pulled = true;
            it->job = 0;                    // the job closed itself (closeOnDone)
            ++_td.pulled;
            ++_thornsPulled;
            if (GameObject* go = ObjectAccessor::GetGameObject(*me, it->go))
                go->DespawnOrUnsummon();
            if (Creature* n = ObjectAccessor::GetCreature(*me, _td.dreamNaralex))
                n->CastSpell(n, SPELL_THORN_PULL_LOOK, true);
            DungeonKit::AddStacks(me, SPELL_UNRAVELING, 1, me, Tune::kUnravelStackCeiling);
            Player* taker = takerGuid.IsEmpty() ? nullptr : ObjectAccessor::GetPlayer(*me, takerGuid);
            LogMu("thorn-pulled", Acore::StringFormat("by={} bot={} pulled={}/{} unravel={}", taker ?
                taker->GetName() : "-", taker && IsBotPlayer(taker) ? 1 : 0, _td.pulled, _td.thorns.size(),
                DungeonKit::Stacks(me, SPELL_UNRAVELING)));
            // Heroic: the pulled thorn falls out of the dream where its dreamer stands (S:1665).
            if (_heroic && taker)
                SpawnWakingThorn(taker->GetPosition(), "pulled");
            if (DreamDoneByThorns(uint32(_td.thorns.size()), _td.pulled))
            {
                // The last thorn frees him: every dreamer wakes clean and the portal shuts (designer question 2).
                for (ObjectGuid const& guid : _dream.World().Dreamers())
                    if (Player* p = ObjectAccessor::GetPlayer(*me, guid))
                        _dream.World().Wake(me, p, DungeonKit::DreamWake::Job);
                if (_dream.Portal().IsOpen())
                    _dream.Portal().Close(me, "thorns-done");
            }
        }
    }

    void UpdateThornDream()
    {
        if (!_td.active)
            return;
        bool const portalOpen = _dream.Portal().IsOpen();
        if (!portalOpen && !_td.portalLook.IsEmpty())
        {
            if (Creature* look = ObjectAccessor::GetCreature(*me, _td.portalLook))
                look->DespawnOrUnsummon();
            _td.portalLook.Clear();
        }
        if (_td.lungeLandAt != kNever && _now >= _td.lungeLandAt)
        {
            _td.lungeLandAt = kNever;
            if (Creature* m = ObjectAccessor::GetCreature(*me, _td.dreamMutanus))
                m->HandleEmoteCommand(EMOTE_ONESHOT_ATTACK_UNARMED);
        }
        if (_dream.World().Count() > 0 && _td.lungeAt != kNever && _now >= _td.lungeAt)
            Lunge();
        if (!portalOpen && _dream.World().Count() == 0)
            EndThornDream("over", true);
    }

    // MU3: the dream-self lunges at a dreamer (uniform, rule 27): a 2 s wind-up, a 60 degree cone, 12 yd, dream only.
    void Lunge()
    {
        _td.lungeAt = _now + Tune::kLungeEveryMs(_tier);
        Creature* m = ObjectAccessor::GetCreature(*me, _td.dreamMutanus);
        std::vector<Player*> dreamers;
        for (ObjectGuid const& guid : _dream.World().Dreamers())
            if (Player* p = ObjectAccessor::GetPlayer(*me, guid))
                if (Counts(p))
                    dreamers.push_back(p);
        if (!m || dreamers.empty())
            return;
        Player* target = dreamers[urand(0, uint32(dreamers.size()) - 1)];
        float const o = m->GetAngle(target);
        m->SetFacingTo(o);      // rooted: never a moving unit
        Position const apex(m->GetPositionX(), m->GetPositionY(), m->GetPositionZ(), o);
        float const pct = Tune::kLungePct(_tier);
        MechanicRef ref = Mechanic::Zone(me, BossMechanics::Shapes::Cone(BossMechanics::Anchor(apex),
            Tune::kLungeAngleDeg, Tune::kLungeLengthYd), Ms(Tune::kLungeWindupMs));
        if (!ref.IsValid())
            return;
        ref.Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_SHADOW).Spell(SPELL_DREAM_LUNGE).Weakened()
            .Within(_bounds).Tag(TAG_LUNGE);
        ApplyDreamSide(ref, DungeonKit::DreamSide::Dream);     // rule 78: drawn and landing in the dream only
        _td.lunge = ref.Handle();
        _td.lungeLandAt = _now + Tune::kLungeWindupMs;
        ++_lunges;
        LogMu("lunge", Acore::StringFormat("target={} bot={} dreamers={} pct={:.0f} lunges={}", target->GetName(),
            IsBotPlayer(target) ? 1 : 0, dreamers.size(), pct, _lunges));
    }

    // The dream is over (the portal shut, nobody dreaming): the stake, one ectoplasm per thorn left (S:1636).
    void EndThornDream(char const* why, bool stake)
    {
        uint32 const total = uint32(_td.thorns.size());
        uint32 const left = EctoplasmsForLeft(total, _td.pulled);
        stake = stake && _td.portalOk;
        _thornJobs.Clear(me);
        for (DreamThorn const& t : _td.thorns)
            if (GameObject* go = t.go.IsEmpty() ? nullptr : ObjectAccessor::GetGameObject(*me, t.go))
                go->DespawnOrUnsummon();
        for (ObjectGuid const& guid : { _td.dreamMutanus, _td.dreamNaralex, _td.portalLook })
            if (Creature* c = guid.IsEmpty() ? nullptr : ObjectAccessor::GetCreature(*me, guid))
                c->DespawnOrUnsummon();
        if (_td.lunge)
            Mechanic::Cancel(me, _td.lunge);
        _thornDone.clear();
        _td = ThornDream{};
        _thornsLeft += left;
        LogMu("dream-over", Acore::StringFormat("why={} thorns={} left={} stake={}", why, total, left,
            stake && left ? 1 : 0));
        if (stake && left && !_ending)
            Spill(left, "thorns-left");
    }

    void OnDreamerEntered(Player* dreamer)
    {
        if (!dreamer)
            return;
        if (_swallowed || !_td.active)
        {
            LogMu("dream-enter", Acore::StringFormat("dreamer={} bot={} (no thorn dream)", dreamer->GetName(),
                IsBotPlayer(dreamer) ? 1 : 0));
            return;
        }
        ++_dreamersTotal;
        if (_td.lungeAt == kNever)
            _td.lungeAt = _now + Tune::kLungeFirstMs;
        LogMu("dream-enter", Acore::StringFormat("dreamer={} bot={} dreamers={} thorns-left={}", dreamer->GetName(),
            IsBotPlayer(dreamer) ? 1 : 0, _dream.World().Count(), uint32(_td.thorns.size()) - _td.pulled));
    }

    // The world's onWake. The stake is the thorns left, settled when the dream is over (UpdateThornDream).
    void OnDreamerWoke(Player* player, ObjectGuid guid, DungeonKit::DreamWake why)
    {
        LogMu("dream-woke", Acore::StringFormat("dreamer={} why={}", guid.ToString(), DungeonKit::DreamWakeName(why)));
        if (_ending || !player)
            return;
        if (why == DungeonKit::DreamWake::Timer && player->IsAlive())
            player->CastSpell(player, SPELL_DREAM_WAKE, true);
    }

    void OnPortalClosed(uint32 taken)
    {
        LogMu("portal-closed", Acore::StringFormat("taken={}", taken));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // MU4 the pile: spills, waking thorns, the crawl, eating, the keep-away
    // ----------------------------------------------------------------------------------------------------------------

    // A spill spot: uniform over the floor of the ring 12-20 yd round the bed in his chamber (rule 82); a fallback at
    // his stop is logged.
    Position SpillSpot()
    {
        for (uint32 i = 0; i < Tune::kSpillTries; ++i)
        {
            Vec2 const c = SpillCandidate(kNaralexBed.XY(), float(rand_norm()), float(rand_norm()));
            if (std::optional<float> const z = FloorZ(c, kMutanusStop.z))
                return Position(c.x, c.y, *z, 0.f);
        }
        LogMu("floor-fallback", "what=spill no floor cell in the ring: his stop");
        return Position(kMutanusStop.x, kMutanusStop.y, kMutanusStop.z, 0.f);
    }

    // Heroic adds: the template's health until H's copies exist (then a no-op), the hard mode's numbers always.
    void SetAddHealth(Creature* add, uint32 want, char const* what)
    {
        if (!add || !want || add->GetMaxHealth() == want)
            return;
        if (_heroic && add->GetLevel() < Tune::kAddLevelHeroic)
            add->SetLevel(Tune::kAddLevelHeroic);
        add->SetCreateHealth(want);
        add->SetMaxHealth(want);
        add->SetHealth(want);
        LogMu("add-health", Acore::StringFormat("what={} health={} level={}", what, want, add->GetLevel()));
    }

    void EngageAwake(Creature* add)
    {
        for (Player* p : Players(true))
            add->EngageWithTarget(p);
    }

    void Spill(uint32 count, char const* why)
    {
        if (_swallowed || _ending || !count)
            return;
        for (uint32 i = 0; i < count; ++i)
        {
            Position const at = SpillSpot();
            TempSummon* e = me->SummonCreature(NPC_NIGHTMARE_ECTOPLASM, at, TEMPSUMMON_CORPSE_TIMED_DESPAWN,
                kEctoplasmCorpseMs);
            if (!e)
            {
                LogMu("spill-failed", why);
                continue;
            }
            if (_heroic)
                SetAddHealth(e, Tune::kEctoplasmHealth(_tier), "ectoplasm");
            EngageAwake(e);
            _pile[e->GetGUID()] = PileUnit{};
            ++_spills;
            LogMu("spill", Acore::StringFormat("why={} at=({:.1f}, {:.1f}) dist={:.1f} health={} spills={}", why,
                at.GetPositionX(), at.GetPositionY(), me->GetExactDist2d(at.GetPositionX(), at.GetPositionY()),
                e->GetMaxHealth(), _spills));
        }
    }

    void SpawnWakingThorn(Position const& at, char const* why)
    {
        if (_swallowed || _ending)
            return;
        TempSummon* t = me->SummonCreature(NPC_NIGHTMARE_THORN, at, TEMPSUMMON_MANUAL_DESPAWN);
        if (!t)
        {
            LogMu("thorn-failed", why);
            return;
        }
        t->SetPhaseMask(kPhaseAwake, true);
        SetAddHealth(t, Tune::kThornHealth(_tier), "thorn");
        EngageAwake(t);
        PileUnit unit;
        unit.thorn = true;
        _pile[t->GetGUID()] = unit;
        LogMu("waking-thorn", Acore::StringFormat("why={} at=({:.1f}, {:.1f}) dist={:.1f} health={}", why,
            at.GetPositionX(), at.GetPositionY(), me->GetExactDist2d(at.GetPositionX(), at.GetPositionY()),
            t->GetMaxHealth()));
    }

    bool DropFromPile(ObjectGuid guid)
    {
        auto it = _pile.find(guid);
        if (it == _pile.end())
            return false;
        if (it->second.keepAway)
            Mechanic::Cancel(me, it->second.keepAway);
        _pile.erase(it);
        return true;
    }

    // Take the pile out before despawning: a TempSummon's despawn calls SummonedCreatureDespawn -> DropFromPile
    // synchronously, which would erase the node this loop stands on (R-1-MU B1). DropFromPile then finds nothing.
    void ClearPile(char const* why)
    {
        std::map<ObjectGuid, PileUnit> pile;
        pile.swap(_pile);
        _eatAt.clear();
        uint32 n = 0;
        for (auto const& [guid, unit] : pile)
        {
            if (unit.keepAway)
                Mechanic::Cancel(me, unit.keepAway);
            if (Creature* c = ObjectAccessor::GetCreature(*me, guid))
                if (c->IsAlive())
                {
                    c->DespawnOrUnsummon();
                    ++n;
                }
        }
        if (n)
            LogMu("pile-cleared", Acore::StringFormat("why={} units={}", why, n));
    }

    // One thing eaten: he heals 5% and gains Fed (normal cap 5), Nothing Wasted counts it (S:1647-1650, S:1667).
    void EatUnit(Creature* unit, char const* how)
    {
        if (!unit || !unit->IsAlive())
            return;
        bool const thorn = unit->GetEntry() == NPC_NIGHTMARE_THORN;
        DropFromPile(unit->GetGUID());
        unit->DespawnOrUnsummon();
        EatResult const r = Eat(_tier, FedStacks(), _eaten);
        _eaten = r.eaten;
        me->ModifyHealth(int32(me->CountPctFromMaxHealth(Tune::kEatHealPct)));
        if (!r.capped)
            DungeonKit::AddStacks(me, _hardMode ? SPELL_FED_HARD_MODE : SPELL_FED, 1, me, Tune::kFedCap(_tier));
        LogMu("eaten", Acore::StringFormat("what={} how={} eaten={} fed={} capped={} next-thorns={}", thorn ? "thorn"
            : "ectoplasm", how, _eaten, FedStacks(), r.capped ? 1 : 0, r.nextThorns));
    }

    void EatNearest()
    {
        Creature* best = nullptr;
        for (auto const& entry : _pile)
            if (Creature* c = ObjectAccessor::GetCreature(*me, entry.first))
                if (c->IsAlive() && (!best || me->GetExactDist2d(c) < me->GetExactDist2d(best)))
                    best = c;
        EatUnit(best, "test");
    }

    void UpdateEatQueue()
    {
        if (_eatAt.empty())
            return;
        std::vector<ObjectGuid> due;
        for (auto it = _eatAt.begin(); it != _eatAt.end();)
        {
            if (_now >= it->second)
            {
                due.push_back(it->first);
                it = _eatAt.erase(it);
            }
            else
                ++it;
        }
        for (ObjectGuid const& guid : due)
            EatUnit(ObjectAccessor::GetCreature(*me, guid), "devour");
    }

    // The crawl's end (an ectoplasm reached him) and the heroic keep-away, every 250 ms.
    void UpdatePile(uint32 diff)
    {
        _pilePollMs += diff;
        if (_pilePollMs < Tune::kPilePollMs)
            return;
        _pilePollMs = 0;
        std::vector<Creature*> reached;
        for (auto it = _pile.begin(); it != _pile.end();)
        {
            Creature* c = ObjectAccessor::GetCreature(*me, it->first);
            if (!c || !c->IsAlive())
            {
                if (it->second.keepAway)
                    Mechanic::Cancel(me, it->second.keepAway);
                it = _pile.erase(it);
                continue;
            }
            if (!it->second.thorn && !it->second.dragged && me->GetExactDist2d(c) <= Tune::kEatReachYd)
                reached.push_back(c);
            ++it;
        }
        for (Creature* c : reached)
            EatUnit(c, "crawl");
        UpdateKeepAway();
    }

    // s7 #10 A (F26): a tank-only, no-damage, persistent 20 yd circle on each of the 12 pile units nearest him, so the
    // bot tank drags him out of Devour's reach (the drag-out); drawn for nobody (bots only).
    void UpdateKeepAway()
    {
        if (!_heroic || _swallowed)
            return;
        std::vector<ObjectGuid> guids;
        std::vector<float> dist;
        for (auto const& [guid, unit] : _pile)
        {
            if (unit.dragged)
                continue;
            if (Creature* c = ObjectAccessor::GetCreature(*me, guid))
            {
                guids.push_back(guid);
                dist.push_back(me->GetExactDist2d(c));
            }
        }
        std::set<ObjectGuid> want;
        for (std::size_t i : KeepAwayPick(dist))
            want.insert(guids[i]);
        for (auto& [guid, unit] : _pile)
        {
            if (want.count(guid))
                continue;
            if (unit.keepAway)
                Mechanic::Cancel(me, unit.keepAway);
            unit.keepAway = {};
        }
        if (_pile.size() > Tune::kKeepAwayLive && !_keepAwayCapLogged)
        {
            LogMu("keep-away-cap", Acore::StringFormat("pile={} live={}", _pile.size(), Tune::kKeepAwayLive));
            _keepAwayCapLogged = true;
        }
        for (ObjectGuid const& guid : want)
        {
            PileUnit& unit = _pile[guid];
            if (unit.keepAway && _now < unit.keepAwayUntil)
                continue;
            Creature* c = ObjectAccessor::GetCreature(*me, guid);
            if (!c)
                continue;
            if (unit.keepAway)
                Mechanic::Cancel(me, unit.keepAway);
            uint32 const life = unit.thorn ? Tune::kWakingThornLifeMs : Tune::kKeepAwayEctoplasmMs;
            MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(static_cast<Unit const*>(c)),
                Tune::kKeepAwayYd, Ms(Tune::kKeepAwayTickMs));
            if (!ref.IsValid())
                continue;
            ref.Persistent(Ms(life), Ms(Tune::kKeepAwayTickMs)).Damage(0.f).TankDamage(0.f).NoTelegraph()
                .Within(_bounds).Tag(TAG_KEEP_AWAY);
            BossMechanics::Eligibility tank;
            tank.roles = BossMechanics::Role::Tank;
            ApplyDreamSide(ref, DungeonKit::DreamSide::Awake, tank);
            unit.keepAway = ref.Handle();
            unit.keepAwayUntil = _now + life;       // renewed a tick before the circle's end
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The hard mode's package (MutanusFight.h)
    // ----------------------------------------------------------------------------------------------------------------
    void UpdateThresholds()
    {
        if (!_hm || _thresholds.empty() || !me->IsAlive())
            return;
        MutanusHardMode* hm = _hm.get();
        std::vector<float> const fire = StepThresholds(_thresholds, me->GetHealthPct(), [hm](float pct)
        {
            return hm->RearmAbove(pct);
        });
        for (float pct : fire)
        {
            LogMu("threshold", Acore::StringFormat("pct={:.0f}", pct));
            _hm->OnHealthPct(*this, pct);
            if (!_hm)
                return;
        }
    }

    void EndHardMode(bool won)
    {
        if (!_hm)
            return;
        _hm->OnEnd(*this, won);
        LogMu("hardmode-end", Acore::StringFormat("won={}", won ? 1 : 0));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Bots and the cleanup
    // ----------------------------------------------------------------------------------------------------------------
    void Describe()
    {
        using BossMechanics::Condition;
        using BossMechanics::Who;
        BossMechanics::Descriptor d;
        // The kick table (s7 #28 A): nothing of his is kickable; his bars land (do not spend a kick on them).
        for (uint32 spell : { uint32(SPELL_NARALEX_NIGHTMARE), uint32(SPELL_THUNDERCRACK), uint32(SPELL_TERRIFY),
            uint32(SPELL_DEVOUR) })
            d.interrupts.emplace_back(uint32(NPC_MUTANUS), spell, uint8(0));
        d.dispels.emplace_back(uint32(SPELL_TERRIFY_FEAR), uint8(1));     // Magic: a reward
        // Kill order: the ectoplasms (normal: all of them; heroic: what is within Devour's reach, thorns too).
        if (_heroic)
        {
            d.targets.emplace_back(uint32(NPC_NIGHTMARE_ECTOPLASM), int8(1), Who::Dps,
                Condition::NearUnit(NPC_MUTANUS, Tune::kKeepAwayYd));
            d.targets.emplace_back(uint32(NPC_NIGHTMARE_THORN), int8(1), Who::Dps,
                Condition::NearUnit(NPC_MUTANUS, Tune::kKeepAwayYd));
        }
        else
            d.targets.emplace_back(uint32(NPC_NIGHTMARE_ECTOPLASM), int8(1), Who::Dps);
        _dream.Describe(d);     // s10 #12 A (no Fragment on his: harmless)
        Mechanic::Describe(me, std::move(d));
    }

    // RB-1: everything of the pull in one place. The dream bundle's end paths run before this.
    void Cleanup(char const* why)
    {
        if (_bar.bar != Bar::None)
            CancelBar(why);
        _bar = BarState{};
        me->SetEmoteState(EMOTE_ONESHOT_NONE);
        if (_td.active)
            EndThornDream(why, false);
        _thornJobs.Clear(me);
        _thornDone.clear();
        ClearPile(why);
        for (uint32 aura : { uint32(SPELL_FED), uint32(SPELL_FED_HARD_MODE), uint32(SPELL_UNRAVELING) })
            me->RemoveAurasDueToSpell(aura);
        if (_swallowed)
            me->SetPhaseMask(kPhaseAwake, true);
        if (_engaged)
            LogMu("cleanup", Acore::StringFormat("why={}", why));
        _hm.reset();
        _thresholds.clear();
        _swallowed = false;
        _hardMode = false;
        _engaged = false;
        _now = 0;
        _nightmareAt = _crackAt = _terrifyAt = _devourAt = kNever;
        _portals = _dreamersTotal = _thornsPulled = _thornsLeft = _spills = _eaten = _devours = 0;
        _cracks = _terrifies = _lunges = 0;
        _pilePollMs = 0;
        _keepAwayCapLogged = false;
        _arena.Reset();
        _ending = false;
    }

    DungeonKit::ArenaGuard _arena;
    Arena _room;
    BossMechanics::SpotBounds _bounds;
    DungeonKit::DreamFight _dream;
    DungeonKit::ObjectJobs _thornJobs;
    std::vector<std::pair<ObjectGuid, ObjectGuid>> _thornDone;  // (thorn object, taker)
    ThornDream _td;
    std::map<ObjectGuid, PileUnit> _pile;
    std::vector<std::pair<ObjectGuid, uint32>> _eatAt;          // Devour's catches: eaten at the jump's end
    std::unique_ptr<MutanusHardMode> _hm;
    std::vector<Threshold> _thresholds;
    BarState _bar;
    Tier _tier = Tier::Normal;
    uint32 _now = 0;
    uint32 _nightmareAt = kNever;
    uint32 _crackAt = kNever;
    uint32 _terrifyAt = kNever;
    uint32 _devourAt = kNever;
    uint32 _nightmareEveryMs = 30000;
    uint32 _pilePollMs = 0;
    uint32 _portals = 0;
    uint32 _dreamersTotal = 0;
    uint32 _thornsPulled = 0;
    uint32 _thornsLeft = 0;
    uint32 _spills = 0;
    uint32 _eaten = 0;
    uint32 _devours = 0;
    uint32 _cracks = 0;
    uint32 _terrifies = 0;
    uint32 _lunges = 0;
    bool _keepAwayCapLogged = false;
    bool _swallowed = false;
    bool _hardMode = false;
    bool _ending = false;               // an end path (reset, evade, death) is releasing the dream
    bool _heroic = false;
    bool _engaged = false;
};

// ---------------------------------------------------------------------------------------------------------------------
// MU4 the Nightmare Ectoplasm (5763, stock entry reused; its SmartAI dropped by S0): passive, it crawls to Mutanus at
// half a walk; he eats it on contact (his pile poll). Its corpse keeps the stock loot (Wailing Essence).
// ---------------------------------------------------------------------------------------------------------------------
struct npc_wc_nightmare_ectoplasm : public ScriptedAI
{
    explicit npc_wc_nightmare_ectoplasm(Creature* creature) : ScriptedAI(creature) { }

    void Reset() override
    {
        me->SetReactState(REACT_PASSIVE);
        me->SetWalk(true);
        _pollMs = kCrawlPollMs;
        _devoured = false;
    }

    void AttackStart(Unit* /*who*/) override { }
    void MoveInLineOfSight(Unit* /*who*/) override { }
    void EnterEvadeMode(EvadeReason /*why*/) override { }      // Mutanus's end paths despawn it

    void DoAction(int32 action) override
    {
        if (action == ACTION_DEVOURED)
            _devoured = true;
    }

    void UpdateAI(uint32 diff) override
    {
        WailingCavernsRework::NoAssist(me);     // rule 29: a boss add too
        if (!me->IsAlive() || _devoured)
            return;
        _pollMs += diff;
        if (_pollMs < kCrawlPollMs)
            return;
        _pollMs = 0;
        Creature* mutanus = SummonerOf(me);
        if (!mutanus || !mutanus->IsAlive())
        {
            me->DespawnOrUnsummon();
            return;
        }
        if (me->GetExactDist2d(mutanus) <= Tune::kEatReachYd)
        {
            me->StopMoving();
            return;
        }
        me->GetMotionMaster()->MovePoint(kPointCrawl, mutanus->GetPositionX(), mutanus->GetPositionY(),
            mutanus->GetPositionZ(), FORCED_MOVEMENT_NONE, Tune::kCrawlSpeedYdS);
    }

private:
    uint32 _pollMs = 0;
    bool _devoured = false;
};

// ---------------------------------------------------------------------------------------------------------------------
// MU2 heroic: the Nightmare Thorn in the waking world (301812): a pulled thorn where its dreamer stood, passive and
// rooted, withers after 20 s (S:1665). Mutanus's Devour eats it within 20 yd.
// ---------------------------------------------------------------------------------------------------------------------
struct npc_wc_nightmare_thorn : public ScriptedAI
{
    explicit npc_wc_nightmare_thorn(Creature* creature) : ScriptedAI(creature) { }

    void Reset() override
    {
        me->SetReactState(REACT_PASSIVE);
        me->SetControlled(true, UNIT_STATE_ROOT);
        _lifeMs = 0;
        _withering = false;
    }

    void IsSummonedBy(WorldObject* /*summoner*/) override
    {
        me->HandleEmoteCommand(kEmoteEmerge);
    }

    void AttackStart(Unit* /*who*/) override { }
    void MoveInLineOfSight(Unit* /*who*/) override { }
    void EnterEvadeMode(EvadeReason /*why*/) override { }

    void DoAction(int32 action) override
    {
        if (action == ACTION_DEVOURED)
            _withering = true;      // dragged in: it no longer withers on its own
    }

    void UpdateAI(uint32 diff) override
    {
        WailingCavernsRework::NoAssist(me);
        if (!me->IsAlive() || _withering)
            return;
        _lifeMs += diff;
        if (_lifeMs < Tune::kWakingThornLifeMs)
            return;
        _withering = true;
        me->HandleEmoteCommand(kEmoteSubmerge);
        me->DespawnOrUnsummon(Ms(Tune::kWitherMs));
        DungeonKit::LogMechanic(kLogDungeon, kKey, "thorn-withered");
    }

private:
    uint32 _lifeMs = 0;
    bool _withering = false;
};

// ---------------------------------------------------------------------------------------------------------------------
// The hard mode package's registry (MutanusFight.h)
// ---------------------------------------------------------------------------------------------------------------------
namespace WailingCavernsMutanus
{
    void RegisterMutanusHardMode(MutanusHardModeFactory factory)
    {
        HardModeFactory() = std::move(factory);
    }

    std::unique_ptr<MutanusHardMode> CreateMutanusHardMode(MutanusFight& fight)
    {
        MutanusHardModeFactory const& factory = HardModeFactory();
        return factory ? factory(fight) : nullptr;
    }

    bool MutanusHardModeRegistered()
    {
        return bool(HardModeFactory());
    }

    MutanusFight* FindMutanusFight(Map* map)
    {
        InstanceMap* imap = map ? map->ToInstanceMap() : nullptr;
        InstanceScript* instance = imap ? imap->GetInstanceScript() : nullptr;
        if (!instance || map->GetId() != kMapWailingCaverns)
            return nullptr;
        Creature* mutanus = map->GetCreature(instance->GetGuidData(kGuidBossBase + BOSS_MUTANUS));
        if (!mutanus || !mutanus->IsAlive() || !mutanus->IsAIEnabled)
            return nullptr;
        auto* ai = dynamic_cast<boss_mutanus_the_devourer_rework*>(mutanus->AI());
        return ai && ai->GetData(DATA_TEST_ENGAGED) ? static_cast<MutanusFight*>(ai) : nullptr;
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest wailing mutanus <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------
namespace
{
    boss_mutanus_the_devourer_rework* MutanusAI(ChatHandler* handler)
    {
        Creature* boss = WailingCavernsTest::FindBoss(handler, NPC_MUTANUS);
        if (!boss)
            return nullptr;
        auto* ai = boss->IsAIEnabled ? dynamic_cast<boss_mutanus_the_devourer_rework*>(boss->AI()) : nullptr;
        if (!ai)
            handler->SendErrorMessage("Mutanus does not run boss_mutanus_the_devourer_rework.");
        return ai;
    }

    bool Fire(ChatHandler* handler, int32 action, char const* what)
    {
        boss_mutanus_the_devourer_rework* ai = MutanusAI(handler);
        if (!ai)
            return false;
        if (!ai->GetData(DATA_TEST_ENGAGED))
        {
            handler->SendErrorMessage("Mutanus is not in combat: start the ritual first (.dbtest wailing mutanus "
                "ritual).");
            return false;
        }
        ai->DoAction(action);
        handler->PSendSysMessage("mutanus {}: fired. {}", what, ai->DescribeState());
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return WailingCavernsTest::ShowBossInfo(handler, NPC_MUTANUS, BOSS_MUTANUS);
    }

    bool HandleState(ChatHandler* handler)
    {
        InstanceScript* instance = WailingCavernsTest::GmInstance(handler);
        if (!instance)
            return false;
        handler->PSendSysMessage("mutanus: awakening={} hardmode-flag={} hooks={}",
            kAwakeningNames[std::min<uint32>(instance->GetData(DATA_AWAKENING), kAwakeningStateCount - 1)],
            instance->GetData(DATA_HARD_MODE), MutanusHardModeRegistered() ? 1 : 0);
        if (boss_mutanus_the_devourer_rework* ai = MutanusAI(handler))
            handler->PSendSysMessage("mutanus: {}", ai->DescribeState());
        return true;
    }

    // The scene from Waiting without the gossip (the Disciple's GM path; the four lords must be DONE).
    bool HandleRitual(ChatHandler* handler)
    {
        Player* gm = handler->GetPlayer();
        Creature* disciple = gm ? FindDisciple(gm) : nullptr;
        if (!disciple || !disciple->IsAIEnabled)
        {
            handler->SendErrorMessage("No Disciple of Naralex here.");
            return false;
        }
        if (AwakeningStateOf(gm) != AWAKE_WAITING)
        {
            handler->SendErrorMessage("The awakening is not Waiting (`.dbtest wailing awaken` sets it).");
            return false;
        }
        disciple->AI()->DoAction(ACTION_TEST_RITUAL);
        handler->PSendSysMessage("mutanus ritual: started (10 s, then Mutanus).");
        return true;
    }

    bool HandleNightmare(ChatHandler* handler) { return Fire(handler, ACTION_TEST_NIGHTMARE, "nightmare"); }
    bool HandleCrack(ChatHandler* handler) { return Fire(handler, ACTION_TEST_CRACK, "crack"); }
    bool HandleTerrify(ChatHandler* handler) { return Fire(handler, ACTION_TEST_TERRIFY, "terrify"); }
    bool HandleDevour(ChatHandler* handler) { return Fire(handler, ACTION_TEST_DEVOUR, "devour"); }
    bool HandleSpill(ChatHandler* handler) { return Fire(handler, ACTION_TEST_SPILL, "spill"); }
    bool HandleThorn(ChatHandler* handler) { return Fire(handler, ACTION_TEST_THORN, "thorn"); }
    bool HandleEat(ChatHandler* handler) { return Fire(handler, ACTION_TEST_EAT, "eat"); }
    bool HandleLunge(ChatHandler* handler) { return Fire(handler, ACTION_TEST_LUNGE, "lunge"); }
    bool HandleWipe(ChatHandler* handler) { return Fire(handler, ACTION_TEST_WIPE, "wipe"); }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",      HandleInfo,      SEC_GAMEMASTER, Console::No },
            { "state",     HandleState,     SEC_GAMEMASTER, Console::No },
            { "ritual",    HandleRitual,    SEC_GAMEMASTER, Console::No },
            { "nightmare", HandleNightmare, SEC_GAMEMASTER, Console::No },
            { "crack",     HandleCrack,     SEC_GAMEMASTER, Console::No },
            { "terrify",   HandleTerrify,   SEC_GAMEMASTER, Console::No },
            { "devour",    HandleDevour,    SEC_GAMEMASTER, Console::No },
            { "spill",     HandleSpill,     SEC_GAMEMASTER, Console::No },
            { "thorn",     HandleThorn,     SEC_GAMEMASTER, Console::No },
            { "eat",       HandleEat,       SEC_GAMEMASTER, Console::No },
            { "lunge",     HandleLunge,     SEC_GAMEMASTER, Console::No },
            { "wipe",      HandleWipe,      SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_mutanus_the_devourer_rework()
{
    RegisterDungeonReworkCreatureAI(boss_mutanus_the_devourer_rework, WailingCavernsRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_wc_nightmare_ectoplasm, WailingCavernsRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_wc_nightmare_thorn, WailingCavernsRework::kInstanceScriptName);
    WailingCavernsTest::RegisterBoss("mutanus", TestCommands());
}
