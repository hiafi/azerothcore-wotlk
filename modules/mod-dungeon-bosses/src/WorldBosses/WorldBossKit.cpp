/*
 * mod-dungeon-bosses, T1 world bosses: the open-world framework's engine glue (WorldBossKit.h; HANDOFF section 3.2).
 */

#include "WorldBossKit.h"
#include "BossMechanics.h"
#include "CellImpl.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitLoot.h"
#include "GameTime.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "LeashMechanics.h"
#include "Log.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "PathGenerator.h"
#include "Player.h"
#include "PlayerScript.h"
#include "Random.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "ThreatManager.h"
#include "WaypointMgr.h"
#include <algorithm>
#include <list>
#include <mutex>
#include <utility>

using WorldBossesRework::kLogDungeon;

namespace WorldBossKit
{
    namespace
    {
        // The path check's allowance (OnBossGround): a spot is on the boss's ground when he can walk there in at most
        // this many times the straight distance plus the slack.
        float constexpr kIslandDetourFactor = 2.f;
        float constexpr kIslandDetourSlackYd = 10.f;

        // The live-fight registry (section 3.2 item 2). One mutex: maps 0 and 1 update on different threads. Never
        // freed: an AI destructor may run while the server shuts down.
        struct LiveFights
        {
            std::mutex lock;
            FightTable table;
        };

        LiveFights& Live()
        {
            static LiveFights* live = new LiveFights();
            return *live;
        }

        // Drops the records on `map` whose boss is gone (not on the map or dead) before a player hook reads them
        // (section 3.2 item 2: a stale entry is pruned on the next lookup). The caller holds the lock and runs on
        // `map`'s thread.
        void PruneGone(Map* map)
        {
            std::vector<FightRecord> pruned = Live().table.PruneMap(map->GetId(), [map](Key boss)
            {
                Creature const* c = map->GetCreature(ObjectGuid(boss));
                return !c || !c->IsAlive();
            });
            for (FightRecord const& f : pruned)
                LOG_WARN(DungeonKit::kLogCategory, "{} {} fight record pruned (boss {} gone)", kLogDungeon, f.bossKey,
                    ObjectGuid(f.boss).ToString());
        }

        std::string PosText(float x, float y, float z)
        {
            return Acore::StringFormat("({:.1f}, {:.1f}, {:.1f})", x, y, z);
        }

        // The lockout hooks (section 3.2 item 6). Deaths count for a player seen on the fight's threat list, or killed
        // by the boss or one of his summons; the mark goes on at release; a resurrection before release forgets the
        // death; marks never go on at death.
        class world_bosses_lockout_playerscript : public PlayerScript
        {
        public:
            world_bosses_lockout_playerscript() : PlayerScript("world_bosses_lockout_playerscript", {
                PLAYERHOOK_ON_PLAYER_JUST_DIED, PLAYERHOOK_ON_PLAYER_KILLED_BY_CREATURE,
                PLAYERHOOK_ON_PLAYER_RELEASED_GHOST, PLAYERHOOK_ON_PLAYER_RESURRECT }) { }

            void OnPlayerKilledByCreature(Creature* killer, Player* killed) override
            {
                if (!killer || !killed)
                    return;
                ObjectGuid summoner;
                if (TempSummon const* summon = killer->ToTempSummon())
                    summoner = summon->GetSummonerGUID();
                if (!summoner)
                    summoner = killer->GetOwnerGUID();
                NoteDeath(killed, killer->GetGUID().GetRawValue(), summoner.GetRawValue(), killer->GetName());
            }

            void OnPlayerJustDied(Player* player) override
            {
                if (player)
                    NoteDeath(player, 0, 0, "");
            }

            void OnPlayerReleasedGhost(Player* player) override
            {
                if (!player || !player->IsInWorld())
                    return;
                std::vector<MarkOrder> orders;
                {
                    std::lock_guard<std::mutex> guard(Live().lock);
                    if (Live().table.Empty())
                        return;
                    PruneGone(player->GetMap());
                    orders = Live().table.NoteRelease(player->GetMapId(), player->GetGUID().GetRawValue());
                }
                for (MarkOrder const& order : orders)
                {
                    if (player->AddAura(order.markSpell, player))
                        DungeonKit::LogMechanic(kLogDungeon, order.bossKey.c_str(), "lockout",
                            Acore::StringFormat("mark player={} spell={}", player->GetName(), order.markSpell));
                    else
                        LOG_WARN(DungeonKit::kLogCategory, "{} {} lockout mark {} did not land on {} (the spell needs "
                            "ALLOW_DEAD_TARGET and ALLOW_AURA_WHILE_DEAD)", kLogDungeon, order.bossKey,
                            order.markSpell, player->GetName());
                }
            }

            void OnPlayerResurrect(Player* player, float /*restorePercent*/, bool& /*applySickness*/) override
            {
                if (!player || !player->IsInWorld())
                    return;
                std::lock_guard<std::mutex> guard(Live().lock);
                if (Live().table.Empty())
                    return;
                Live().table.NoteRaised(player->GetMapId(), player->GetGUID().GetRawValue());
            }

        private:
            static void NoteDeath(Player* player, Key killer, Key killerSummoner, std::string const& killerName)
            {
                if (!player->IsInWorld())
                    return;
                std::vector<DeathNote> counted;
                {
                    std::lock_guard<std::mutex> guard(Live().lock);
                    if (Live().table.Empty())
                        return;
                    PruneGone(player->GetMap());
                    counted = Live().table.NoteDeath(player->GetMapId(), player->GetGUID().GetRawValue(), killer,
                        killerSummoner);
                }
                for (DeathNote const& note : counted)
                    DungeonKit::LogMechanic(kLogDungeon, note.bossKey.c_str(), "death", Acore::StringFormat(
                        "player={} by={} deaths={}", player->GetName(), killerName.empty() ? "?" : killerName,
                        note.deaths));
            }
        };
    }

    // -----------------------------------------------------------------------------------------------------------------
    // OpenWorldBossAI
    // -----------------------------------------------------------------------------------------------------------------

    OpenWorldBossAI::OpenWorldBossAI(Creature* creature, BossSpec const& spec)
        : ScriptedAI(creature), _spec(spec), _mapId(creature->GetMapId()), _guid(creature->GetGUID()),
        _summons(creature)
    {
        ASSERT(_spec.info, "OpenWorldBossAI needs a BossSpec with its WorldBossInfo");
    }

    OpenWorldBossAI::~OpenWorldBossAI()
    {
        // No virtual hooks and no map access here (the creature may be leaving its map): the record and the leash only.
        if (_inFight)
        {
            std::lock_guard<std::mutex> guard(Live().lock);
            Live().table.Close(_mapId, _guid.GetRawValue());
        }
        LeashMechanics::Clear(me);
    }

    void OpenWorldBossAI::Reset()
    {
        if (_inFight)
            EndFight(FightEnd::Reset);
        OnReset();
    }

    void OpenWorldBossAI::JustEngagedWith(Unit* who)
    {
        StartFight(who);
    }

    void OpenWorldBossAI::EnterEvadeMode(EvadeReason why)
    {
        if (_inFight && me->IsAlive() && !me->IsInEvadeMode())
        {
            FightEnd const reason = EvadeReasonFor(_gmEnd, AnyLivingSeen(),
                _latch.Distance2d(me->GetPositionX(), me->GetPositionY()), WorldBossesRework::kLeashRadius);
            DungeonKit::LogMechanic(kLogDungeon, Info().key, "evade",
                Acore::StringFormat("reason={} {}", FightEndName(reason), FightLine()));
            EndFight(reason);
        }
        _gmEnd = false;
        ScriptedAI::EnterEvadeMode(why);
    }

    void OpenWorldBossAI::JustDied(Unit* /*killer*/)
    {
        if (_inFight)
        {
            DungeonKit::LogMechanic(kLogDungeon, Info().key, "kill", FightLine() + DeathDetail());
            if (_spec.lootListRef)
                DungeonKit::AddDistinctLoot(me, _spec.lootListRef, _count.Loot());
        }
        SaveRespawn(me);
        EndFight(FightEnd::Kill);
    }

    void OpenWorldBossAI::UpdateAI(uint32 diff)
    {
        // No assist calls (LESSONS L1, LS 7.2 #6): the engine calls again every CreatureFamilyAssistancePeriod
        // whatever the template flags say.
        me->SetAssistanceTimer(0);

        if (!UpdateVictim())
        {
            if (UpdateTestIdle(diff))
                return;
            UpdateIdle(diff);
            return;
        }

        // Combat without an engage call (an AI rebuilt mid-fight): open the frame now.
        if (!_inFight)
            StartFight(me->GetVictim());

        _beatMs += diff;
        if (_beatMs >= WorldBossesRework::kPollMs)
        {
            _beatMs = 0;
            Beat();
        }

        if (_inFight && me->IsAlive())
            UpdateFight(diff);
    }

    void OpenWorldBossAI::JustSummoned(Creature* summon)
    {
        _summons.Summon(summon);
        OnSummoned(summon);
    }

    void OpenWorldBossAI::SummonedCreatureDespawn(Creature* summon)
    {
        _summons.Despawn(summon);
        OnSummonDespawned(summon);
    }

    void OpenWorldBossAI::DoAction(int32 action)
    {
        if (action == WorldBossesRework::ACTION_PULL)
        {
            PullNow();
            return;
        }
        OnAction(action);
    }

    void OpenWorldBossAI::PullNow(Player* who)
    {
        if (_inFight || !me->IsAlive() || me->IsInEvadeMode())
            return;
        if (!who)
            who = NearestPullTarget(me);
        if (!who)
        {
            LOG_WARN(DungeonKit::kLogCategory, "{} {} pull: no living non-GM player within {:.0f} yd", kLogDungeon,
                Info().key, WorldBossesRework::kPullSearchYd);
            return;
        }
        PullTarget(who);
    }

    void OpenWorldBossAI::PullTarget(Player* who)
    {
        AttackStart(who);
    }

    bool OpenWorldBossAI::SetTestHealthPct(uint32 pct)
    {
        if (!TestKnobs::ValidPct(pct))
            return false;
        _knobs.healthPct = pct;
        if (_inFight)
        {
            DungeonKit::RaidCount::Update(_count, me, PerPlayerHealth(), kLogDungeon, Info().key, true);
            DungeonKit::LogMechanic(kLogDungeon, Info().key, "test", Acore::StringFormat("health={}% max={}", pct,
                me->GetMaxHealth()));
        }
        else
            DungeonKit::LogMechanic(kLogDungeon, Info().key, "test", Acore::StringFormat("health={}% (next pull)",
                pct));
        return true;
    }

    void OpenWorldBossAI::SetTestCountFloor(uint32 floor)
    {
        _knobs.countFloor = floor;
        if (_inFight)
        {
            bool const grew = _count.SetFloor(floor);
            DungeonKit::RaidCount::Update(_count, me, PerPlayerHealth(), kLogDungeon, Info().key, true);
            if (grew)
                OnHeldCountGrew();
        }
        DungeonKit::LogMechanic(kLogDungeon, Info().key, "test", Acore::StringFormat("count floor={}{}", floor,
            _inFight ? "" : " (next pull)"));
    }

    void OpenWorldBossAI::AllowTestOnSpawnRow(uint32 ms)
    {
        _testForcedUntilMs = ms ? uint64(GameTime::GetGameTimeMS().count()) + ms : 0;
        DungeonKit::LogMechanic(kLogDungeon, Info().key, "test", Acore::StringFormat("force={}s guid={}", ms / 1000,
            me->GetGUID().ToString()));
    }

    bool OpenWorldBossAI::TestActionAllowed() const
    {
        return WorldBossKit::TestActionAllowed(me->IsSummon(), uint64(GameTime::GetGameTimeMS().count()),
            _testForcedUntilMs);
    }

    uint32 OpenWorldBossAI::TestForceLeftMs() const
    {
        uint64 const now = uint64(GameTime::GetGameTimeMS().count());
        return _testForcedUntilMs > now ? uint32(_testForcedUntilMs - now) : 0;
    }

    bool OpenWorldBossAI::UpdateTestIdle(uint32 diff)
    {
        if (KnobsLapse(me->IsSummon(), _inFight, _knobs.Any(), uint64(GameTime::GetGameTimeMS().count()),
            _testForcedUntilMs))
        {
            DungeonKit::LogMechanic(kLogDungeon, Info().key, "test", Acore::StringFormat("knobs lapsed health={}% "
                "floor={} (spawn row, force window closed)", _knobs.healthPct, _knobs.countFloor));
            _knobs.Clear();
        }
        bool const idle = me->IsAlive() && !_inFight && !me->IsInCombat() && !me->IsInEvadeMode();
        if (!_idle.Tick(diff, idle) || !me->IsSummon())
            return false;
        DungeonKit::LogMechanic(kLogDungeon, Info().key, "test", Acore::StringFormat("idle despawn after {} s guid={}",
            _idle.limitMs / 1000, me->GetGUID().ToString()));
        _idle.Reset();
        me->DespawnOrUnsummon();
        return true;
    }

    void OpenWorldBossAI::EndFightNow(FightEnd reason)
    {
        if (!_inFight)
            return;
        DungeonKit::LogMechanic(kLogDungeon, Info().key, "evade",
            Acore::StringFormat("reason={} {}", FightEndName(reason), FightLine()));
        EndFight(reason);
    }

    Position OpenWorldBossAI::PullAnchor() const
    {
        if (_latch.latched)
            return Position(_latch.x, _latch.y, _latch.z);
        return me->GetHomePosition();
    }

    uint32 OpenWorldBossAI::FightMs() const
    {
        if (!_inFight)
            return 0;
        return uint32(uint64(GameTime::GetGameTimeMS().count()) - _fightStartMs);
    }

    uint32 OpenWorldBossAI::PerPlayerHealth() const
    {
        return ScaledPerPlayer(Info().healthPerPlayer, _knobs.healthPct);
    }

    void OpenWorldBossAI::ApplyAddHealth(Creature* add, uint32 fullHealth) const
    {
        DungeonKit::RaidCount::ApplyHealth(add, ScaledPerPlayer(fullHealth, _knobs.healthPct));
    }

    uint32 OpenWorldBossAI::FightDeaths() const
    {
        std::lock_guard<std::mutex> guard(Live().lock);
        FightRecord const* f = Live().table.Find(_mapId, _guid.GetRawValue());
        return f ? f->book.Deaths() : 0;
    }

    void OpenWorldBossAI::StartFight(Unit* who)
    {
        if (_inFight)
            return;
        _inFight = true;
        _gmEnd = false;
        _beatMs = 0;
        _fightStartMs = uint64(GameTime::GetGameTimeMS().count());
        ++_pulls;
        _idle.Reset();

        // A spawn row's knobs left past its force window never reach a real pull (the idle beat may not have run).
        if (KnobsLapse(me->IsSummon(), false, _knobs.Any(), uint64(GameTime::GetGameTimeMS().count()),
            _testForcedUntilMs))
            _knobs.Clear();

        // The raid count at the pull (KT-W): health for the count now, the test floor and scale on it.
        _count.Reset();
        if (_knobs.countFloor)
            _count.SetFloor(_knobs.countFloor);
        DungeonKit::RaidCount::Update(_count, me, PerPlayerHealth(), kLogDungeon, Info().key, true);

        // The pull point and the 150 yd leash on it (CORE-L; user ruling 2026-12-02: no ground vet, no walk).
        _latch.Latch(me->GetPositionX(), me->GetPositionY(), me->GetPositionZ());
        LeashMechanics::Set(me, Position(_latch.x, _latch.y, _latch.z), WorldBossesRework::kLeashRadius);

        FightRecord record;
        record.map = _mapId;
        record.boss = _guid.GetRawValue();
        record.entry = me->GetEntry();
        record.bossKey = Info().key;
        record.anchorX = _latch.x;
        record.anchorY = _latch.y;
        record.anchorZ = _latch.z;
        record.markSpell = (_spec.lockoutMark && _spec.lockoutEffect) ? _spec.lockoutMark : 0;
        record.effectSpell = record.markSpell ? _spec.lockoutEffect : 0;
        record.startMs = _fightStartMs;
        if (who && who->IsPlayer())
            record.book.Seen(who->GetGUID().GetRawValue());
        {
            std::lock_guard<std::mutex> guard(Live().lock);
            if (Live().table.Open(std::move(record)))
                LOG_WARN(DungeonKit::kLogCategory, "{} {} pull replaced a stale fight record", kLogDungeon,
                    Info().key);
        }

        DungeonKit::LogMechanic(kLogDungeon, Info().key, "pull", Acore::StringFormat(
            "count={} health={} scale={} anchor={}", _count.Held(), me->GetMaxHealth(), _knobs.healthPct,
            PosText(_latch.x, _latch.y, _latch.z)));

        FeedFight();
        OnPull(who);
    }

    void OpenWorldBossAI::EndFight(FightEnd reason)
    {
        if (!_inFight)
            return;
        _inFight = false;
        _lastEnd = reason;

        OnFightEnd(reason);
        _summons.DespawnAll();

        std::optional<FightRecord> record;
        {
            std::lock_guard<std::mutex> guard(Live().lock);
            record = Live().table.Close(_mapId, _guid.GetRawValue());
        }
        if (record && record->markSpell)
        {
            // Section 7 #4 A: the lockout covers only the fight you died in. Players off this map keep a dormant mark
            // (no fight scans it) until it expires.
            LockoutBook::Cleared const cleared = record->book.Clear();
            for (Key k : cleared.marked)
                if (Player* p = ObjectAccessor::GetPlayer(*me, ObjectGuid(k)))
                    p->RemoveAurasDueToSpell(record->markSpell);
            for (Key k : cleared.affected)
                if (Player* p = ObjectAccessor::GetPlayer(*me, ObjectGuid(k)))
                    p->RemoveAurasDueToSpell(record->effectSpell);
        }

        LeashMechanics::Clear(me);
        // The encounter (scope, descriptor, the boss's mechanics) ends at the registry's next tick, so JustDied can
        // still read its ledger.
        if (BossMechanics::Registry* reg = BossMechanics::Registry::Get(me->GetMap()))
            reg->DeferEndEncounter(me->GetGUID());

        _count.Reset();
        _knobs.Clear();
        _latch.Clear();
        _gmEnd = false;
        _beatMs = 0;
        _fightStartMs = 0;
    }

    void OpenWorldBossAI::Beat()
    {
        if (!_inFight)
            return;
        if (DungeonKit::RaidCount::Update(_count, me, PerPlayerHealth(), kLogDungeon, Info().key))
            OnHeldCountGrew();
        FeedFight();
        ScanLockouts();
        OnBeat();
    }

    void OpenWorldBossAI::FeedFight()
    {
        GuidSet scope;
        std::vector<Key> seen;
        for (ThreatReference const* ref : me->GetThreatMgr().GetUnsortedThreatList())
        {
            Unit const* victim = ref->GetVictim();
            if (!victim || !victim->IsPlayer())
                continue;
            seen.push_back(victim->GetGUID().GetRawValue());
            if (ref->IsAvailable())
                scope.insert(victim->GetGUID());
        }
        {
            std::lock_guard<std::mutex> guard(Live().lock);
            if (FightRecord* f = Live().table.Find(_mapId, _guid.GetRawValue()))
                for (Key k : seen)
                    f->book.Seen(k);
        }
        // Section 7 #6 A: exactly the raid runs the mechanics strategy (the training dummy's pattern).
        BossMechanics::Registry::GetOrCreate(me->GetMap()).SetScopePlayers(me->GetGUID(), std::move(scope));
    }

    void OpenWorldBossAI::ScanLockouts()
    {
        if (!_spec.lockoutMark || !_spec.lockoutEffect)
            return;
        std::vector<Key> marked;
        {
            std::lock_guard<std::mutex> guard(Live().lock);
            if (FightRecord const* f = Live().table.Find(_mapId, _guid.GetRawValue()))
                marked = f->book.Marked();
        }
        for (Key k : marked)
        {
            Player* p = ObjectAccessor::GetPlayer(*me, ObjectGuid(k));
            if (!p)
                continue;                               // elsewhere: the mark waits
            bool const hasMark = p->HasAura(_spec.lockoutMark);
            bool applied = false;
            if (hasMark && p->IsAlive() && me->GetExactDist(p) <= WorldBossesRework::kLockoutRadius)
                applied = me->AddAura(_spec.lockoutEffect, p) != nullptr;
            if (!hasMark || applied)
            {
                std::lock_guard<std::mutex> guard(Live().lock);
                if (FightRecord* f = Live().table.Find(_mapId, _guid.GetRawValue()))
                {
                    if (applied)
                        f->book.Applied(k);
                    else
                        f->book.Unmark(k);
                }
            }
            if (applied)
            {
                p->RemoveAurasDueToSpell(_spec.lockoutMark);
                DungeonKit::LogMechanic(kLogDungeon, Info().key, "lockout", Acore::StringFormat(
                    "effect player={} spell={}", p->GetName(), _spec.lockoutEffect));
            }
        }
    }

    bool OpenWorldBossAI::AnyLivingSeen() const
    {
        std::vector<Key> seen;
        {
            std::lock_guard<std::mutex> guard(Live().lock);
            if (FightRecord const* f = Live().table.Find(_mapId, _guid.GetRawValue()))
                seen = f->book.SeenPlayers();
        }
        // Only a player still at the fight counts (review R-1 m5): on the threat list, or near the pull point.
        for (Key k : seen)
            if (Player const* p = ObjectAccessor::GetPlayer(*me, ObjectGuid(k)))
                if (PresentAtEvade(p->IsAlive(), me->GetThreatMgr().IsThreatenedBy(p, true),
                    _latch.Distance2d(p->GetPositionX(), p->GetPositionY()), WorldBossesRework::kWipePresenceYd))
                    return true;
        return false;
    }

    std::string OpenWorldBossAI::FightLine() const
    {
        return Acore::StringFormat("time={} deaths={} count={}", FightMs() / 1000, FightDeaths(), _count.Held());
    }

    OpenWorldBossAI* AIOf(Creature* c)
    {
        return c ? dynamic_cast<OpenWorldBossAI*>(c->AI()) : nullptr;
    }

    OpenWorldBossAI const* AIOf(Creature const* c)
    {
        return c ? dynamic_cast<OpenWorldBossAI const*>(c->AI()) : nullptr;
    }

    // -----------------------------------------------------------------------------------------------------------------
    // Summon API
    // -----------------------------------------------------------------------------------------------------------------

    Creature* SummonBoss(Map* map, WorldBossInfo const& boss, Position const& at, SummonOptions const& opt)
    {
        if (!map || map->GetId() != boss.map)
            return nullptr;
        TempSummon* summon = map->SummonCreature(boss.entry, at, nullptr, WorldBossesRework::kTestCorpseMs);
        if (!summon)
            return nullptr;
        // Map::SummonCreature makes a timed summon from the duration; the corpse timer is what the test wants.
        summon->SetTempSummonType(TEMPSUMMON_CORPSE_TIMED_DESPAWN);
        OpenWorldBossAI* ai = AIOf(summon);
        if (!ai)
        {
            LOG_ERROR(DungeonKit::kLogCategory, "{} {} summon: entry {} has no world boss AI (ScriptName {} not "
                "bound?)",
                kLogDungeon, boss.key, boss.entry, boss.scriptName);
            summon->DespawnOrUnsummon();
            return nullptr;
        }
        if (opt.healthPct != 100)
            ai->SetTestHealthPct(opt.healthPct);
        if (opt.countFloor)
            ai->SetTestCountFloor(opt.countFloor);
        ai->SetIdleDespawn(opt.idleDespawnMs);
        if (opt.patrol && boss.pathId)
            summon->GetMotionMaster()->MoveWaypoint(boss.pathId, true);
        DungeonKit::LogMechanic(kLogDungeon, boss.key, "summon", Acore::StringFormat(
            "at={} patrol={} health={} floor={} idle={}s guid={}", PosText(at.GetPositionX(), at.GetPositionY(),
            at.GetPositionZ()), opt.patrol ? 1 : 0, ai->Knobs().healthPct, ai->Knobs().countFloor,
            opt.idleDespawnMs / 1000, summon->GetGUID().ToString()));
        return summon;
    }

    Position PatrolStart(WorldBossInfo const& boss)
    {
        if (WaypointPath const* path = sWaypointMgr->GetPath(boss.pathId))
            if (!path->Nodes.empty())
            {
                WaypointNode const& node = path->Nodes.front();
                return Position(node.X, node.Y, node.Z, node.Orientation.value_or(boss.pathStart.o));
            }
        return Position(boss.pathStart.x, boss.pathStart.y, boss.pathStart.z, boss.pathStart.o);
    }

    Position TestSpot(WorldBossInfo const& boss, Map const* map)
    {
        float z = boss.testSpot.z;
        if (map && map->GetId() == boss.map)
        {
            float const h = map->GetHeight(PHASEMASK_NORMAL, boss.testSpot.x, boss.testSpot.y, boss.testSpot.z + 8.f,
                true, 60.f);
            if (h > INVALID_HEIGHT + 1.f)
                z = h;
        }
        return Position(boss.testSpot.x, boss.testSpot.y, z, boss.testSpot.o);
    }

    // -----------------------------------------------------------------------------------------------------------------
    // Ground helpers
    // -----------------------------------------------------------------------------------------------------------------

    std::optional<float> FloorAt(WorldObject const* ref, float x, float y, float refZ, float upYd, float downYd)
    {
        if (!ref || !ref->GetMap())
            return std::nullopt;
        float const h = ref->GetMap()->GetHeight(ref->GetPhaseMask(), x, y, refZ + upYd, true, upYd + downYd);
        if (h <= INVALID_HEIGHT + 1.f)
            return std::nullopt;
        return h;
    }

    bool OnBossGround(Creature const* boss, float x, float y, float z, float straightYd)
    {
        if (!boss)
            return false;
        PathGenerator path(boss);
        path.SetPathLengthLimit(kIslandDetourFactor * straightYd + kIslandDetourSlackYd);
        path.CalculatePath(x, y, z, false);
        PathType const type = path.GetPathType();
        if (type & PATHFIND_NOT_USING_PATH)
            return true;                                // no navmesh here: the floor and edge checks stand alone
        return (type & PATHFIND_NORMAL) && !(type & (PATHFIND_NOPATH | PATHFIND_INCOMPLETE | PATHFIND_SHORT));
    }

    namespace
    {
        auto FloorProbe(WorldObject const* ref, GroundRule const& rule)
        {
            return [ref, up = rule.maxDz + 2.f](float x, float y, float refZ) { return FloorAt(ref, x, y, refZ, up); };
        }

        auto ReachProbe(Creature const* boss)
        {
            return [boss](float x, float y, float z)
            {
                return OnBossGround(boss, x, y, z, boss->GetExactDist2d(x, y));
            };
        }
    }

    std::optional<Position> RingSpot(Creature const* boss, float radius, float bearing, GroundRule const& rule,
        Position const* center, std::vector<std::pair<float, GroundVerdict>>* verdicts)
    {
        if (!boss || !boss->GetMap())
            return std::nullopt;
        Position const c = center ? *center : boss->GetPosition();
        std::optional<GroundSpot> const spot = PickRingSpot(c.GetPositionX(), c.GetPositionY(), c.GetPositionZ(),
            radius, bearing, FloorProbe(boss, rule), ReachProbe(boss), rule, verdicts);
        if (!spot)
            return std::nullopt;
        Position out(spot->x, spot->y, spot->z);
        out.SetOrientation(out.GetAbsoluteAngle(c.GetPositionX(), c.GetPositionY()));
        return out;
    }

    std::optional<Position> AnnulusSpot(Creature const* boss, float minR, float maxR, GroundRule const& rule,
        Position const* center, uint32 tries)
    {
        if (!boss || !boss->GetMap())
            return std::nullopt;
        Position const c = center ? *center : boss->GetPosition();
        std::optional<GroundSpot> const spot = PickAnnulusSpot(c.GetPositionX(), c.GetPositionY(), c.GetPositionZ(),
            minR, maxR, FloorProbe(boss, rule), ReachProbe(boss), [] { return float(rand_norm()); }, tries, rule);
        if (!spot)
            return std::nullopt;
        Position out(spot->x, spot->y, spot->z);
        out.SetOrientation(out.GetAbsoluteAngle(c.GetPositionX(), c.GetPositionY()));
        return out;
    }

    Position FloorPosition(WorldObject const* ref, float x, float y, float refZ, float orientation)
    {
        return Position(x, y, FloorAt(ref, x, y, refZ).value_or(refZ), orientation);
    }

    // -----------------------------------------------------------------------------------------------------------------
    // Helpers
    // -----------------------------------------------------------------------------------------------------------------

    bool InFight(Creature const* boss, Unit const* u)
    {
        if (!boss || !u || !u->IsAlive() || !u->IsInWorld())
            return false;
        return boss->GetThreatMgr().IsThreatenedBy(u, true) || boss->IsInCombatWith(u);
    }

    void SaveRespawn(Creature* boss)
    {
        if (!boss || boss->IsSummon() || !boss->GetSpawnId())
            return;
        boss->SetRespawnTime(WorldBossesRework::kRespawnSeconds);
        boss->SaveRespawnTime();
    }

    void StripPlayerAuras(Creature* boss, Position const& center, float radius, std::vector<uint32> const& spells)
    {
        if (!boss || spells.empty())
            return;
        std::list<Player*> players;
        Acore::AnyPlayerInObjectRangeCheck check(boss, boss->GetExactDist(&center) + radius, false);
        Acore::PlayerListSearcher<Acore::AnyPlayerInObjectRangeCheck> searcher(boss, players, check);
        Cell::VisitObjects(boss, searcher, boss->GetExactDist(&center) + radius);
        for (Player* p : players)
        {
            if (p->GetExactDist(&center) > radius)
                continue;
            for (uint32 spell : spells)
                p->RemoveAurasDueToSpell(spell);
        }
    }

    Player* NearestPullTarget(Creature* boss, float range)
    {
        if (!boss)
            return nullptr;
        std::list<Player*> players;
        Acore::AnyPlayerInObjectRangeCheck check(boss, range, true, true);
        Acore::PlayerListSearcher<Acore::AnyPlayerInObjectRangeCheck> searcher(boss, players, check);
        Cell::VisitObjects(boss, searcher, range);
        Player* best = nullptr;
        for (Player* p : players)
            if (!best || boss->GetExactDist(p) < boss->GetExactDist(best))
                best = p;
        return best;
    }

    std::vector<std::string> DescribeFights()
    {
        std::vector<std::string> lines;
        std::lock_guard<std::mutex> guard(Live().lock);
        Live().table.ForEach([&lines](FightRecord const& f)
        {
            lines.push_back(Acore::StringFormat("fight {} map {} boss {} anchor {} lockout {}/{}: seen {}, dead {}, "
                "marked {}, affected {}, deaths {}", f.bossKey, f.map, ObjectGuid(f.boss).ToString(),
                PosText(f.anchorX, f.anchorY, f.anchorZ), f.markSpell, f.effectSpell, f.book.SeenCount(),
                f.book.DeadCount(), f.book.MarkedCount(), f.book.AffectedCount(), f.book.Deaths()));
        });
        return lines;
    }

    std::optional<FightRecord> FightOf(Creature const* boss)
    {
        if (!boss)
            return std::nullopt;
        std::lock_guard<std::mutex> guard(Live().lock);
        if (FightRecord const* f = Live().table.Find(boss->GetMapId(), boss->GetGUID().GetRawValue()))
            return *f;
        return std::nullopt;
    }
}

void AddSC_boss_azuregos_rework();
void AddSC_boss_lord_kazzak_rework();
void AddSC_world_bosses_test_commandscript();

// The one loader line (dungeon_bosses_loader.cpp): the lockout hooks, both bosses and `.wbtest`. The boss WPs never
// edit the loader.
void AddSC_world_bosses_rework()
{
    new WorldBossKit::world_bosses_lockout_playerscript();
    AddSC_boss_azuregos_rework();
    AddSC_boss_lord_kazzak_rework();
    AddSC_world_bosses_test_commandscript();
}
