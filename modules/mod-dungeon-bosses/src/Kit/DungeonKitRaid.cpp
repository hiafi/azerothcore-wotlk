/*
 * mod-dungeon-bosses, the shared dungeon kit: the instanced raid boss frame's engine part (DungeonKitRaid.h; Zul'Gurub
 * WP KT-R, HANDOFF section 3.2.1). Ported from the T1 world bosses' OpenWorldBossAI (src/WorldBosses/WorldBossKit.cpp)
 * onto BossAI.
 */

#include "DungeonKitRaid.h"
#include "BossMechanics.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "GameTime.h"
#include "InstanceScript.h"
#include "Log.h"
#include "Map.h"
#include "Player.h"
#include "StringFormat.h"
#include <algorithm>
#include <mutex>
#include <utility>

namespace DungeonKit
{
    namespace
    {
        // The live-fight book and the armed knobs of every instance. Never freed: an AI destructor may run while the
        // server shuts down.
        struct RaidFights
        {
            std::mutex lock;
            Raid::FightBook book;
        };

        RaidFights& Fights()
        {
            static RaidFights* fights = new RaidFights();
            return *fights;
        }

        uint64 NowMs()
        {
            return uint64(GameTime::GetGameTimeMS().count());
        }
    }

    // -----------------------------------------------------------------------------------------------------------------
    // RaidBossAI
    // -----------------------------------------------------------------------------------------------------------------

    RaidBossAI::RaidBossAI(Creature* creature, uint32 bossId, RaidBossSpec spec)
        : BossAI(creature, bossId), _spec(std::move(spec)), _instanceKey(RaidTest::KeyOf(creature->GetMap())),
        _guid(creature->GetGUID())
    {
    }

    RaidBossAI::~RaidBossAI()
    {
        // No virtual hooks and no map access here (the creature may be leaving its map): the record only.
        if (_inFight)
        {
            std::lock_guard<std::mutex> guard(Fights().lock);
            Fights().book.Close(_instanceKey, _guid.GetRawValue());
        }
    }

    void RaidBossAI::Reset()
    {
        if (_won)
            return;     // the slot is DONE: BossAI::_Reset would set it back to NOT_STARTED
        if (_inFight)
            EndFight(Raid::FightEnd::Reset);
        BossAI::_Reset();
        // The pull keeps the health percent (ApplyHealth), so a pull right after an evade would begin below full.
        if (me->IsAlive())
            me->SetFullHealth();
        OnReset();
    }

    void RaidBossAI::JustEngagedWith(Unit* who)
    {
        if (_won)
        {
            me->CombatStop(true);
            return;
        }
        BossAI::_JustEngagedWith(who);
        if (!me->IsEngaged() || me->IsInEvadeMode() || !me->IsAlive())
            return;     // BossAI evaded (a required boss is not done)
        StartFight(who);
    }

    void RaidBossAI::EnterEvadeMode(EvadeReason why)
    {
        if (_won)
        {
            EngagementOver();
            me->CombatStop(true);
            return;     // no walk home, no reset
        }
        if (_inFight && me->IsAlive() && !me->IsInEvadeMode())
        {
            Raid::FightEnd const reason = Raid::EvadeReasonFor(_gmEnd, AnyLivingPlayer());
            Log("evade", Acore::StringFormat("reason={} why={} time={} count={} {}", Raid::FightEndName(reason),
                uint32(why), FightMs() / 1000, _count.Held(), Raid::HealthPctText(me->GetHealth(),
                me->GetMaxHealth())));
            EndFight(reason);
        }
        _gmEnd = false;
        BossAI::_EnterEvadeMode(why);
    }

    void RaidBossAI::JustDied(Unit* killer)
    {
        if (_inFight)
            FinishKill(killer, false);
        BossAI::_JustDied();       // events, scheduler, summons; the boss state DONE and saved
    }

    void RaidBossAI::FinishKill(Unit* killer, bool win)
    {
        _lootAdded = 0;
        _chests = 0;
        OnKill(killer);
        FrameKilled(killer);
        std::string const detail = KillDetail();
        Log("kill", Acore::StringFormat("time={} count={} loot={} added={} chests={} killer={}{}{}{}",
            FightMs() / 1000, _count.Held(), _count.Loot(), _lootAdded, _chests,
            killer ? killer->GetName() : "-", win ? " win=1" : "", detail.empty() ? "" : " ", detail));
        EndFight(Raid::FightEnd::Kill);
    }

    bool RaidBossAI::Win(Unit* credit)
    {
        if (!_inFight || _won || !me->IsAlive())
            return false;
        FinishKill(credit, true);
        _won = true;            // before the combat stop: nothing it triggers may evade or reset the slot
        if (me->IsEngaged())
            EngagementOver();
        me->CombatStop(true);
        me->GetThreatMgr().ClearAllThreat();
        BossAI::_JustDied();    // the same end as a death: events, scheduler, summons; the slot DONE and saved
        OnWon();
        return true;
    }

    void RaidBossAI::UpdateAI(uint32 diff)
    {
        FrameTick(diff);
        if (_won)
        {
            UpdateIdle(diff);
            return;
        }

        if (!UpdateVictim())
        {
            UpdateIdle(diff);
            return;
        }

        // Combat without an engage call (an AI rebuilt mid-fight): open the frame now, the stock way.
        if (!_inFight)
        {
            JustEngagedWith(me->GetVictim());
            if (!_inFight)
                return;
        }

        _beatMs += diff;
        if (_beatMs >= kBeatMs)
        {
            _beatMs = 0;
            OnBeat();
        }

        if (_inFight && me->IsAlive())
            FrameUpdate(diff);
        if (_inFight && me->IsAlive())
            UpdateFight(diff);
    }

    void RaidBossAI::UpdateFight(uint32 diff)
    {
        events.Update(diff);
        scheduler.Update(diff);
        if (me->IsActionPreventedByCasting())
            return;
        while (uint32 const eventId = events.ExecuteEvent())
        {
            ExecuteEvent(eventId);
            if (me->IsActionPreventedByCasting())
                return;
        }
        if (IsAutoAttackAllowed())
            DoMeleeAttackIfReady();
    }

    void RaidBossAI::JustSummoned(Creature* summon)
    {
        summons.Summon(summon);
        if (me->IsEngaged() && ZoneSummon(summon))
            DoZoneInCombat(summon);
        OnSummoned(summon);
    }

    void RaidBossAI::SummonedCreatureDespawn(Creature* summon)
    {
        summons.Despawn(summon);
        OnSummonDespawned(summon);
    }

    void RaidBossAI::PullNow(Player* who)
    {
        if (_inFight || !me->IsAlive() || me->IsInEvadeMode())
            return;
        if (!who)
        {
            float best = 0.f;
            for (auto const& ref : me->GetMap()->GetPlayers())
            {
                Player* p = ref.GetSource();
                if (!p || !p->IsAlive() || p->IsGameMaster() || p->IsSpectator())
                    continue;
                float const d = me->GetExactDist(p);
                if (!who || d < best)
                {
                    who = p;
                    best = d;
                }
            }
        }
        if (!who)
        {
            LOG_WARN(kLogCategory, "{} {} pull: no living non-GM player on the map", _spec.dungeon, _spec.key);
            return;
        }
        PullTarget(who);
    }

    void RaidBossAI::PullTarget(Player* who)
    {
        AttackStart(who);
    }

    void RaidBossAI::GmEvade()
    {
        if (!_inFight)
            return;
        _gmEnd = true;
        EnterEvadeMode(EVADE_REASON_OTHER);
    }

    uint32 RaidBossAI::HealthPerPlayer() const
    {
        if (_heroic && _spec.heroicHealthPerPlayer)
            return _spec.heroicHealthPerPlayer;
        return _spec.healthPerPlayer;
    }

    uint32 RaidBossAI::PerPlayerHealth() const
    {
        return Raid::ScaledPerPlayer(HealthPerPlayer(), _knobs.healthPct);
    }

    void RaidBossAI::ApplyAddHealth(Creature* add, uint32 fullHealth) const
    {
        if (add && fullHealth)
            RaidCount::ApplyHealth(add, Raid::ScaledPerPlayer(fullHealth, _knobs.healthPct));
    }

    uint32 RaidBossAI::FightMs() const
    {
        if (!_inFight)
            return 0;
        return uint32(NowMs() - _fightStartMs);
    }

    std::string RaidBossAI::StateLine() const
    {
        return Acore::StringFormat("{} fight={} held={} read={} clamped={} loot={} heroic={} hardmode={} scale={} "
            "count-test={} time={} pulls={} last={} {}", _spec.key, _inFight ? 1 : 0, _count.Held(), _read,
            _count.Clamped(), _count.Loot(), _heroic ? 1 : 0, _hardMode ? 1 : 0, _knobs.healthPct, _knobs.count,
            FightMs() / 1000, _pulls, _lastEnd ? Raid::FightEndName(*_lastEnd) : "-",
            Raid::HealthPctText(me->GetHealth(), me->GetMaxHealth()));
    }

    void RaidBossAI::Log(char const* mechanic, std::string const& detail) const
    {
        LogMechanic(_spec.dungeon, _spec.key, mechanic, detail);
    }

    void RaidBossAI::LogCycle(char const* mechanic, std::string const& detail) const
    {
        std::string const hp = Raid::HealthPctText(me->GetHealth(), me->GetMaxHealth());
        LogMechanic(_spec.dungeon, _spec.key, mechanic, detail.empty() ? hp : detail + " " + hp);
    }

    void RaidBossAI::NoteLoot(RaidLoot const& loot)
    {
        _lootAdded += loot.added;
        _chests += loot.chests;
    }

    RaidLoot RaidBossAI::AddLoot(uint32 listRef, Draw draw, uint32 count)
    {
        RaidLoot const out = DungeonKit::AddLoot(me, listRef, count ? count : LootCount(), draw);
        NoteLoot(out);
        return out;
    }

    RaidLoot RaidBossAI::AddLootItems(std::vector<uint32> const& pool, Draw draw, uint32 count, char const* label)
    {
        RaidLoot const out = DungeonKit::AddLootItems(me, pool, count ? count : LootCount(), draw, label);
        NoteLoot(out);
        return out;
    }

    RaidLoot RaidBossAI::LootChest(uint32 goEntry, std::vector<LootDraw> const& draws, uint32 lifeSec,
        Position const* at)
    {
        RaidLoot const out = DungeonKit::LootChest(me, goEntry, draws, lifeSec, at);
        NoteLoot(out);
        return out;
    }

    void RaidBossAI::StartFight(Unit* who)
    {
        if (_inFight)
            return;
        _inFight = true;
        _gmEnd = false;
        _beatMs = 0;
        _fightStartMs = NowMs();
        ++_pulls;
        _lootAdded = 0;
        _chests = 0;

        // The knobs armed for this instance apply to this pull only.
        _instanceKey = RaidTest::KeyOf(me->GetMap());
        bool lapsed = false;
        {
            std::lock_guard<std::mutex> guard(Fights().lock);
            _knobs = Fights().book.Take(_instanceKey, _fightStartMs, &lapsed);
        }
        if (lapsed)
            LOG_WARN(kLogCategory, "{} {} pull: test knobs armed over {} min ago lapsed (not applied)", _spec.dungeon,
                _spec.key, Raid::kKnobLifeMs / 60000);

        // The count (section 7 #6 A): the map read at the pull, held for the fight; a test override replaces it.
        _read = RaidCount::ReadMap(me);
        _count.Reset();
        _count.Observe(_knobs.count ? _knobs.count : _read);

        // Difficulty, hard mode and its loot bit, at the pull (rule 1, rule 32).
        _heroic = IsHeroicMap(me);
        _hardMode = _heroic && IsHardModePull();
        if (_spec.hardModeLoot && _hardMode)
            SetHardModeLoot(me, true);

        // Health per player x the clamped count, percent kept.
        if (uint32 const perPlayer = PerPlayerHealth())
            RaidCount::ApplyHealth(me, RaidCount::HealthFor(_count.Held(), perPlayer));

        {
            Raid::LiveFight live;
            live.boss = _guid.GetRawValue();
            live.entry = me->GetEntry();
            live.bossKey = _spec.key;
            live.held = _count.Held();
            live.healthPct = _knobs.healthPct;
            live.heroic = _heroic;
            live.hardMode = _hardMode;
            live.startMs = _fightStartMs;
            std::lock_guard<std::mutex> guard(Fights().lock);
            if (Fights().book.Open(_instanceKey, live))
                LOG_WARN(kLogCategory, "{} {} pull replaced a stale fight record", _spec.dungeon, _spec.key);
        }

        int32 const aspects = PullAspects();
        std::string const detail = PullDetail();
        Log("pull", Acore::StringFormat("count={} read={} health={} heroic={} hardmode={} aspects={} scale={} test={} "
            "loot={} who={}{}{}", _count.Held(), _read, me->GetMaxHealth(), _heroic ? 1 : 0, _hardMode ? 1 : 0,
            aspects >= 0 ? std::to_string(aspects) : std::string("-"), _knobs.healthPct, _knobs.Any() ? 1 : 0,
            _count.Loot(), who ? who->GetName() : "-", detail.empty() ? "" : " ", detail));

        OnPull(who);
        if (_inFight)
            FramePulled(who);
    }

    void RaidBossAI::EndFight(Raid::FightEnd reason)
    {
        if (!_inFight)
            return;
        _inFight = false;
        _lastEnd = reason;

        FrameEnding(reason);
        OnFightEnd(reason);
        StripFightAuras();
        summons.DespawnAll();

        {
            std::lock_guard<std::mutex> guard(Fights().lock);
            Fights().book.Close(_instanceKey, _guid.GetRawValue());
        }

        // The encounter (scope, descriptor, the boss's mechanics) ends at the registry's next tick, so OnKill could
        // still read its ledger.
        if (BossMechanics::Registry* reg = BossMechanics::Registry::Get(me->GetMap()))
            reg->DeferEndEncounter(me->GetGUID());

        _count.Reset();
        _read = 0;
        _knobs.Clear();
        _hardMode = false;
        _gmEnd = false;
        _beatMs = 0;
        _fightStartMs = 0;
    }

    void RaidBossAI::StripFightAuras()
    {
        std::vector<uint32> spells = _spec.fightAuras;
        FightAuras(spells);
        if (spells.empty() || !me->IsInWorld())
            return;
        for (auto const& ref : me->GetMap()->GetPlayers())
            if (Player* p = ref.GetSource())
                for (uint32 spell : spells)
                    p->RemoveAurasDueToSpell(spell);
    }

    bool RaidBossAI::AnyLivingPlayer() const
    {
        for (auto const& ref : me->GetMap()->GetPlayers())
            if (Player const* p = ref.GetSource())
                if (p->IsAlive() && !p->IsGameMaster() && !p->IsSpectator())
                    return true;
        return false;
    }

    RaidBossAI* RaidAIOf(Creature* c)
    {
        return c ? dynamic_cast<RaidBossAI*>(c->AI()) : nullptr;
    }

    RaidBossAI const* RaidAIOf(Creature const* c)
    {
        return c ? dynamic_cast<RaidBossAI const*>(c->AI()) : nullptr;
    }

    // -----------------------------------------------------------------------------------------------------------------
    // RaidTest
    // -----------------------------------------------------------------------------------------------------------------

    namespace RaidTest
    {
        uint64 KeyOf(Map const* map)
        {
            return map ? (uint64(map->GetId()) << 32) | uint64(map->GetInstanceId()) : 0;
        }

        Raid::ArmResult ArmHealth(Map const* map, uint32 pct)
        {
            Raid::ArmResult r;
            {
                std::lock_guard<std::mutex> guard(Fights().lock);
                r = Fights().book.ArmHealth(KeyOf(map), pct, NowMs());
            }
            LOG_WARN(kLogCategory, "kit raid test map={} instance={} health={}% {} (the next pull only, lapses in {} "
                "min)", map ? map->GetId() : 0, map ? map->GetInstanceId() : 0, pct, Raid::ArmResultName(r),
                Raid::kKnobLifeMs / 60000);
            return r;
        }

        Raid::ArmResult ArmCount(Map const* map, uint32 count)
        {
            Raid::ArmResult r;
            {
                std::lock_guard<std::mutex> guard(Fights().lock);
                r = Fights().book.ArmCount(KeyOf(map), count, NowMs());
            }
            LOG_WARN(kLogCategory, "kit raid test map={} instance={} count={} {} (the next pull only, lapses in {} "
                "min)", map ? map->GetId() : 0, map ? map->GetInstanceId() : 0, count, Raid::ArmResultName(r),
                Raid::kKnobLifeMs / 60000);
            return r;
        }

        Raid::TestKnobs Armed(Map const* map)
        {
            std::lock_guard<std::mutex> guard(Fights().lock);
            return Fights().book.Armed(KeyOf(map), NowMs());
        }

        bool FightOpen(Map const* map)
        {
            std::lock_guard<std::mutex> guard(Fights().lock);
            return Fights().book.AnyOpen(KeyOf(map));
        }

        std::optional<Raid::LiveFight> Live(Map const* map)
        {
            std::lock_guard<std::mutex> guard(Fights().lock);
            return Fights().book.Live(KeyOf(map));
        }

        uint32 AddHealthFor(Map const* map, uint32 fullHealth)
        {
            std::optional<Raid::LiveFight> const live = Live(map);
            return Raid::ScaledPerPlayer(fullHealth, live ? live->healthPct : 100);
        }

        std::vector<std::string> Describe(Map const* map)
        {
            std::vector<std::string> out;
            Raid::TestKnobs const armed = Armed(map);
            uint64 left = 0;
            {
                std::lock_guard<std::mutex> guard(Fights().lock);
                left = Fights().book.LifeLeftMs(KeyOf(map), NowMs());
            }
            out.push_back(Acore::StringFormat("raid test knobs armed: health={}% count={}{}", armed.healthPct,
                armed.count, armed.Any() ? Acore::StringFormat(" (next pull, lapses in {} s)", left / 1000)
                : std::string(" (none)")));
            std::optional<Raid::LiveFight> const live = Live(map);
            if (live)
                out.push_back(Acore::StringFormat("raid fight: {} entry={} held={} scale={}% heroic={} hardmode={} "
                    "time={}", live->bossKey, live->entry, live->held, live->healthPct, live->heroic ? 1 : 0,
                    live->hardMode ? 1 : 0, (NowMs() - live->startMs) / 1000));
            else
                out.push_back("raid fight: none");
            return out;
        }

        // The instance unloaded: its knobs and records go (instance ids are reused).
        void Forget(Map const* map)
        {
            std::lock_guard<std::mutex> guard(Fights().lock);
            Fights().book.Forget(KeyOf(map));
        }
    }
}
