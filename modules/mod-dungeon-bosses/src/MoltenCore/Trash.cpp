/*
 * mod-dungeon-bosses, Molten Core: Trash.h's engine half (WP KT-MC; HANDOFF 3.13). Mirrored stock code (AGENTS.md
 * credit rule): none.
 */

#include "Trash.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitLink.h"
#include "GameTime.h"
#include "Log.h"
#include "Map.h"
#include "MoltenCoreTestCommand.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include <algorithm>

namespace MoltenCoreKit
{
    namespace
    {
        TrashTable gPacks;                          // written at load only
        constexpr uint32 kDownForGood = MONTH;      // past any lockout: looting shortens what is written

        static_assert(uint32(EvadeKind::NoHostiles) == CreatureAI::EVADE_REASON_NO_HOSTILES);
        static_assert(uint32(EvadeKind::Boundary) == CreatureAI::EVADE_REASON_BOUNDARY);
        static_assert(uint32(EvadeKind::SequenceBreak) == CreatureAI::EVADE_REASON_SEQUENCE_BREAK);
        static_assert(uint32(EvadeKind::NoPath) == CreatureAI::EVADE_REASON_NO_PATH);
        static_assert(uint32(EvadeKind::Other) == CreatureAI::EVADE_REASON_OTHER);

        void Say(char const* mechanic, std::string const& detail)
        {
            DungeonKit::LogMechanic(kLogDungeon, kTrashKey, mechanic, detail);
        }

        McTrashPackAI* PackAIOf(Creature* c)
        {
            return c && c->IsAIEnabled ? dynamic_cast<McTrashPackAI*>(c->AI()) : nullptr;
        }

        // The spawn `guid` as it stands on `map`: the living one, else a corpse, else null.
        Creature* SpawnOn(Map* map, uint32 guid)
        {
            Creature* found = nullptr;
            auto const range = map->GetCreatureBySpawnIdStore().equal_range(guid);
            for (auto it = range.first; it != range.second; ++it)
                if (Creature* c = it->second; c && c->IsInWorld() && (!found || c->IsAlive()))
                    found = c;
            return found;
        }

        void KeepDown(Map* map, uint32 guid, Creature* c)
        {
            if (c)
            {
                c->SetRespawnTime(kDownForGood);
                c->SaveRespawnTime();
                return;
            }

            time_t never = GameTime::GetGameTime().count() + kDownForGood;
            map->SaveCreatureRespawnTime(guid, never);
        }
    }

    void SetTrashPacks(std::vector<TrashRow> const& rows)
    {
        for (TrashRow const& bad : gPacks.Set(rows))
            LOG_ERROR(DungeonKit::kLogCategory, "mc trash: pack row left out: pull {} guid {}", bad.pull, bad.guid);
    }

    TrashTable const& TrashPacks()
    {
        return gPacks;
    }

    McTrashAI* TrashAIOf(Creature* c)
    {
        return c && c->IsAIEnabled ? dynamic_cast<McTrashAI*>(c->AI()) : nullptr;
    }

    bool IsThrown(Player const* player)
    {
        // Unit::IsFalling is the movement flag; Player::IsFalling compares heights and is false on the way up.
        return player && ThrownInTheAir(player->HasUnitState(UNIT_STATE_JUMPING), player->Unit::IsFalling(),
            player->m_movementInfo.jump.zspeed);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The pack
    // ----------------------------------------------------------------------------------------------------------------

    McTrashPackAI::McTrashPackAI(Creature* creature) : ScriptedAI(creature)
    {
        me->SetReactState(REACT_PASSIVE);
        me->SetCombatMovement(false);
    }

    McTrashPackAI::~McTrashPackAI() = default;

    std::vector<Creature*> McTrashPackAI::FindMembers(Creature* on, uint32 pull)
    {
        std::vector<Creature*> out;
        if (!on || !pull)
            return out;
        for (uint32 const guid : gPacks.GuidsOf(pull))
            if (Creature* c = SpawnOn(on->GetMap(), guid); c && c->IsAlive())
                out.push_back(c);
        return out;
    }

    void McTrashPackAI::Begin(Creature* first, Unit* who)
    {
        if (_open || !first || !who)
            return;
        _open = true;
        _pull = gPacks.PullOf(first->GetSpawnId());
        _heroic = DungeonKit::IsHeroicMap(me);

        // `.dbtest mc trash <pull> health N` arms the raid frame's knobs: this pull takes them.
        DungeonKit::Raid::TestKnobs const knobs = DungeonKit::RaidTest::Armed(me->GetMap());
        _scalePct = std::max<uint32>(1, knobs.healthPct);
        if (knobs.Any())
        {
            DungeonKit::RaidTest::ArmHealth(me->GetMap(), 100);
            DungeonKit::RaidTest::ArmCount(me->GetMap(), 0);
        }
        uint32 const read = DungeonKit::RaidCount::ReadMap(me);
        _count.Observe(knobs.count ? knobs.count : read);

        std::vector<Creature*> members = FindMembers(first, _pull);
        if (std::find(members.begin(), members.end(), first) == members.end())
            members.push_back(first);
        // A member another open pack holds stays there (never with a right table).
        std::erase_if(members, [this, first](Creature* c)
        {
            McTrashAI* ai = TrashAIOf(c);
            return !ai || (c != first && ai->Pack() && ai->Pack() != this);
        });

        std::vector<float> weights;
        for (Creature* c : members)
        {
            McTrashAI* ai = TrashAIOf(c);
            ai->Join(me->GetGUID());
            weights.push_back(ai->HealthWeight());
            _members.push_back({ c->GetGUID(), c->GetSpawnId(), true, false });
        }
        std::vector<uint32> const health = PackHealth(_heroic, _count.Held(), _scalePct, weights);
        for (std::size_t i = 0; i < members.size(); ++i)
            DungeonKit::RaidCount::ApplyHealth(members[i], health[i]);

        Mechanic::BeginEncounter(me);
        BossMechanics::Descriptor d;
        std::vector<uint32> kinds;
        for (Creature* c : members)
        {
            Mechanic::TrackUnit(me, c);
            if (std::find(kinds.begin(), kinds.end(), c->GetEntry()) != kinds.end())
                continue;
            kinds.push_back(c->GetEntry());
            TrashAIOf(c)->DescribeKind(d);
        }
        Mechanic::Describe(me, std::move(d));

        BrandFight fight;
        fight.held = _count.Held();
        fight.healthPct = _scalePct;
        fight.enemies = [this]() { return Living(); };
        fight.markAuras = [this]() { return MarkAuras(); };
        _brands.FightBegan(me, std::move(fight));

        Center();
        Say("pull", Acore::StringFormat("pull={} mobs={} count={} read={} health={} heroic={} scale={} who={}", _pull,
            members.size(), _count.Held(), read, uint64(TrashPerPlayer(_heroic)) * _count.Clamped() * _scalePct / 100,
            _heroic ? 1 : 0, _scalePct, who->GetName()));

        DungeonKit::LinkPull(members, who);
        for (Creature* c : members)
            if (McTrashAI* ai = TrashAIOf(c); ai && _open)
                ai->OnPackPulled(who);
    }

    std::vector<Creature*> McTrashPackAI::Members(uint32 kind) const
    {
        std::vector<Creature*> out;
        for (Member const& m : _members)
            if (Creature* c = ObjectAccessor::GetCreature(*me, m.guid); c && (!kind || c->GetEntry() == kind))
                out.push_back(c);
        return out;
    }

    std::vector<Creature*> McTrashPackAI::Living(uint32 kind) const
    {
        std::vector<Creature*> out = Members(kind);
        std::erase_if(out, [](Creature* c)
        {
            McTrashAI const* ai = TrashAIOf(c);
            return !c->IsAlive() || (ai && ai->IsBody());
        });
        return out;
    }

    bool McTrashPackAI::Adopt(Creature* add)
    {
        if (!_open || !add)
            return false;
        ObjectGuid const guid = add->GetGUID();
        if (std::none_of(_members.begin(), _members.end(), [guid](Member const& m) { return m.guid == guid; }))
            _members.push_back({ guid, 0, true, true });
        if (McTrashAI* ai = TrashAIOf(add))
            ai->Join(me->GetGUID());
        return true;
    }

    void McTrashPackAI::AddMember(Creature* add, uint32 healthPerPlayer, bool counts)
    {
        if (!Adopt(add))
            return;
        for (Member& m : _members)
            if (m.guid == add->GetGUID())
                m.counts = counts;
        if (healthPerPlayer)
            DungeonKit::RaidCount::ApplyHealth(add, DungeonKit::Raid::ScaledPerPlayer(
                _count.Health(healthPerPlayer), _scalePct));
        Mechanic::TrackUnit(me, add);
        Relink(add);
    }

    // `member` in on whom the others fight. False: none of them fights a living player.
    bool McTrashPackAI::Relink(Creature* member)
    {
        for (Creature* c : Living())
        {
            if (c == member)
                continue;
            // Asked now, as SelectVictim would: GetVictim() still names one who vanished, feigned death or left.
            Unit* const victim = c->IsEngaged() ? c->GetThreatMgr().GetCurrentVictim() : nullptr;
            if (!HandsOn(c->IsEngaged(), c->IsCharmed(), victim && victim->IsAlive()))
                continue;
            member->EngageWithTarget(victim);       // it may count as engaged still, with nobody left to fight
            return true;
        }
        return false;
    }

    std::vector<uint32> McTrashPackAI::MarkAuras() const
    {
        std::vector<uint32> out;
        for (Creature* c : Living())
            if (McTrashAI const* ai = TrashAIOf(c))
                for (uint32 const aura : ai->MarkAuras())
                    if (std::find(out.begin(), out.end(), aura) == out.end())
                        out.push_back(aura);
        return out;
    }

    void McTrashPackAI::MemberDied(Creature* member)
    {
        if (!_open)
            return;
        for (Creature* c : Living())
            if (McTrashAI* ai = TrashAIOf(c); ai && c != member)
                ai->OnMemberDied(member);
    }

    // The owner stands among the living: bots read the nearest encounter, and the brands pick within reach of it.
    void McTrashPackAI::Center()
    {
        std::vector<Creature*> const living = Living();
        if (living.empty())
            return;
        float x = 0.f;
        float y = 0.f;
        for (Creature* c : living)
        {
            x += c->GetPositionX();
            y += c->GetPositionY();
        }
        x /= float(living.size());
        y /= float(living.size());
        Creature* nearest = living.front();
        for (Creature* c : living)
            if (c->GetExactDist2d(x, y) < nearest->GetExactDist2d(x, y))
                nearest = c;
        if (me->GetExactDist(nearest) > 3.f)
            me->UpdatePosition(nearest->GetPosition(), true);   // a member's own floor, never the lava between them
    }

    void McTrashPackAI::UpdateAI(uint32 diff)
    {
        if (!_open)
            return;
        _fightMs += diff;
        _brands.Update(me, diff);
        _pollMs += diff;
        if (_pollMs < kPollMs)
            return;
        _pollMs = 0;

        std::vector<PackMember> now;
        for (Member const& m : _members)
        {
            if (!m.counts)
                continue;
            Creature* c = ObjectAccessor::GetCreature(*me, m.guid);
            McTrashAI const* ai = TrashAIOf(c);
            PackMember one;
            one.up = c && c->IsAlive() && !(ai && ai->IsBody());
            one.fighting = one.up && c->IsEngaged() && !c->IsInEvadeMode();
            now.push_back(one);
        }
        switch (JudgePack(now, _fightMs >= kGraceMs))
        {
            case PackVerdict::Killed:
                End(true, "killed");
                return;
            case PackVerdict::Evade:
                End(false, "nobody-fights");
                return;
            case PackVerdict::Fighting:
                // A member that was still on its way home at the pull, or lost its last enemy, comes back in.
                for (Creature* c : Living())
                    if (!c->IsEngaged() && !c->IsInEvadeMode())
                        Relink(c);
                Center();
                return;
        }
    }

    void McTrashPackAI::Evade(char const* why)
    {
        End(false, why);
    }

    void McTrashPackAI::End(bool killed, char const* why)
    {
        if (!_open)
            return;
        _open = false;          // the evades and deaths below find a closed pack
        _brands.FightEnded(me);
        if (BossMechanics::Registry* reg = BossMechanics::Registry::Get(me->GetMap()))
            reg->DeferEndEncounter(me->GetGUID());
        for (auto const& ref : me->GetMap()->GetPlayers())
            if (Player* p = ref.GetSource())
                for (uint32 const aura : _strip)
                    p->RemoveAurasDueToSpell(aura);
        Say(killed ? "kill" : "evade", Acore::StringFormat("pull={} time={} count={} why={}", _pull, _fightMs / 1000,
            _count.Held(), why));

        Map* const map = me->GetMap();
        std::vector<Member> const members = _members;
        _members.clear();
        for (Member const& m : members)
        {
            Creature* c = ObjectAccessor::GetCreature(*me, m.guid);
            if (McTrashAI* ai = TrashAIOf(c))
            {
                ai->events.Reset();
                ai->OnPackEnded(killed);
                ai->Join(ObjectGuid::Empty);
            }
            if (m.summoned)
            {
                if (c && (!killed || c->IsAlive()))
                    c->DespawnOrUnsummon();
                continue;
            }
            if (killed)
            {
                // Down for good: the instance is saved (section 7.7 q).
                if (c && c->IsAlive())
                    c->KillSelf();              // a body that waited for the others
                if (c || m.spawn)
                    KeepDown(map, m.spawn, c);
                continue;
            }
            if (c && c->IsAlive())
            {
                if (!c->IsInEvadeMode())
                    c->AI()->EnterEvadeMode(CreatureAI::EVADE_REASON_OTHER);
            }
            else if (c)
                c->Respawn(true);
            else if (m.spawn)
                map->ForceCreatureRespawn(m.spawn);
        }
        EndAbsent(killed, members);
        me->DespawnOrUnsummon(500ms);
    }

    // The spawns of the pull that were not there at the pull: the pack carried the whole pull's health without them, so
    // they end as it does and never come back later as a pull of their own.
    void McTrashPackAI::EndAbsent(bool killed, std::vector<Member> const& members)
    {
        Map* const map = me->GetMap();
        for (uint32 const guid : gPacks.GuidsOf(_pull))
        {
            if (std::any_of(members.begin(), members.end(), [guid](Member const& m) { return m.spawn == guid; }))
                continue;
            Creature* const c = SpawnOn(map, guid);
            McTrashAI const* const ai = TrashAIOf(c);
            time_t const due = c ? c->GetRespawnTime() : map->GetCreatureRespawnTime(guid);
            AbsentSpawn now;
            now.alive = c && c->IsAlive();
            now.otherPack = ai && ai->Pack();
            now.dead = !now.alive && due && due < GameTime::GetGameTime().count() + time_t(DAY);
            AbsentFate const fate = JudgeAbsent(now, killed);
            if (fate == AbsentFate::Leave)
                continue;
            Say("absent", Acore::StringFormat("pull={} spawn={} fate={}", _pull, guid, uint32(fate)));
            if (fate == AbsentFate::StayDown)
                KeepDown(map, guid, c);
            else if (fate == AbsentFate::TakeAway)
                c->DespawnOrUnsummon(0ms, Seconds(kDownForGood));
            else if (c)
                c->Respawn(true);
            else
                map->ForceCreatureRespawn(guid);
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // A member
    // ----------------------------------------------------------------------------------------------------------------

    McTrashAI::McTrashAI(Creature* creature) : ScriptedAI(creature)
    {
    }

    McTrashPackAI* McTrashAI::Pack() const
    {
        if (!_pack)
            return nullptr;
        McTrashPackAI* pack = PackAIOf(ObjectAccessor::GetCreature(*me, _pack));
        return pack && pack->Open() ? pack : nullptr;
    }

    Creature* McTrashAI::ShapeOwner() const
    {
        McTrashPackAI* pack = Pack();
        return pack ? pack->me : me;
    }

    // The engine calls it once more on a spawn's first tick (JustRespawned), and a mob may be pulled before that tick:
    // while its pack fights, the timers that OnPackPulled set stay. End clears them itself.
    void McTrashAI::Reset()
    {
        if (!Pack())
            events.Reset();
    }

    DungeonKit::PickRule McTrashAI::FightRule(float maxRange) const
    {
        DungeonKit::PickRule rule;
        rule.maxRange = maxRange;
        rule.requireLos = true;
        for (Player const* p : LivingPlayers(me, maxRange))
            if (IsThrown(p))
                rule.exclude.push_back(p->GetGUID().GetRawValue());
        return rule;
    }

    std::vector<Player*> McTrashAI::Fighters(float yd) const
    {
        std::vector<Player*> out = LivingPlayers(me, yd);
        std::erase_if(out, [](Player const* p) { return !p->IsInCombat(); });
        return out;
    }

    // Before the engine lets a new creature look around (Map::SummonCreature: InitSummon, then the relocation notifier,
    // which can pull it inside SummonCreature): it is in its summoner's pack by then.
    void McTrashAI::IsSummonedBy(WorldObject* summoner)
    {
        McTrashAI* const by = TrashAIOf(summoner ? summoner->ToCreature() : nullptr);
        if (McTrashPackAI* pack = by ? by->Pack() : nullptr)
            pack->Adopt(me);
    }

    void McTrashAI::JustEngagedWith(Unit* who)
    {
        EngageStep const step = StepOnEngage(Pack() != nullptr, _joining, me->IsSummon());
        if (step == EngageStep::Alone)
            Say("no-pack", Acore::StringFormat("summon={}", me->GetEntry()));
        if (step != EngageStep::OpenPack || !who)
            return;
        _joining = true;
        if (TempSummon* owner = me->GetMap()->SummonCreature(NPC_PACK_OWNER, me->GetPosition()))
        {
            if (McTrashPackAI* pack = PackAIOf(owner))
                pack->Begin(me, who);
            else
                owner->DespawnOrUnsummon();
        }
        else
            Say("no-owner", Acore::StringFormat("mob={} spawn={}", me->GetEntry(), me->GetSpawnId()));
        _joining = false;
    }

    void McTrashAI::EnterEvadeMode(EvadeReason why)
    {
        // One goes home, all go home: End() sends the others (and this one, when it is still up). But a mob whose only
        // enemy died, while the rest of the pack fights on, takes theirs.
        if (McTrashPackAI* pack = Pack())
        {
            if (AsksTheOthers(EvadeKind(why)) && pack->Relink(me))
            {
                me->AttackStop();       // the one it lost; the next tick picks the new one
                return;
            }
            pack->Evade("member-evades");
            return;
        }
        ScriptedAI::EnterEvadeMode(why);
    }

    void McTrashAI::JustDied(Unit* killer)
    {
        McTrashPackAI* pack = Pack();
        if (!pack)
            return;
        OnKindDied(killer);
        pack->MemberDied(me);
    }

    void McTrashAI::UpdateAI(uint32 diff)
    {
        NoAssist(me);
        if (IsBody())
        {
            UpdateKind(diff);       // a body has no victim and must not evade: the kind keeps its clock
            return;
        }
        if (UpdateVictim())
            UpdateKind(diff);
    }

    namespace
    {
        // `.dbtest mc trash <pull>` (S0's shell has applied brands= and health).
        bool HandlePull(ChatHandler* handler, uint32 pull)
        {
            Player* const gm = handler->GetPlayer();
            Creature* mob = nullptr;
            auto const& store = gm->GetMap()->GetCreatureBySpawnIdStore();
            for (uint32 const guid : gPacks.GuidsOf(pull))
            {
                auto const range = store.equal_range(guid);
                for (auto it = range.first; it != range.second; ++it)
                    if (it->second->IsInWorld() && it->second->IsAlive() && !it->second->IsInCombat())
                        mob = it->second;
            }
            if (!mob)
            {
                handler->PSendSysMessage("Pull {}: {}", pull, gPacks.GuidsOf(pull).empty() ? "not in the pack table"
                    : "no living mob out of combat");
                return true;
            }
            Player* who = nullptr;
            for (Player* p : LivingPlayers(mob, 5000.f))
                if (!who || mob->GetExactDist2d(p) < mob->GetExactDist2d(who))
                    who = p;
            if (!who)
            {
                handler->PSendSysMessage("Pull {}: no living player that is no game master", pull);
                return true;
            }
            mob->EngageWithTarget(who);
            handler->PSendSysMessage("Pull {}: {} on {} ({:.0f} yd)", pull, mob->GetName(), who->GetName(),
                mob->GetExactDist2d(who));
            return true;
        }

        struct npc_mcore_pack_owner : public McTrashPackAI
        {
            explicit npc_mcore_pack_owner(Creature* c) : McTrashPackAI(c) { }
        };
    }
}

void AddSC_mcore_trash_frame()
{
    using namespace MoltenCoreKit;
    RegisterDungeonReworkCreatureAI(npc_mcore_pack_owner, MoltenCoreRework::kInstanceScriptName);
    McTest::RegisterTrashPull(HandlePull);
}
