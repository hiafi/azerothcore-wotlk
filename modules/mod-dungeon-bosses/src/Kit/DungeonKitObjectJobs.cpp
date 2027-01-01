/*
 * mod-dungeon-bosses, the shared dungeon kit: a job at a named object, the engine part (DungeonKitObjectJobs.h; Dire
 * Maul WP-KT-DM, F52). The human's use follows this repository's Scarlet Monastery gravestones (thalnos_hard_mode.cpp
 * Disturb: a not-triggered player cast from the object's gossip); the bots' half is the kit's DwellSoaks.
 */

#include "DungeonKitObjectJobs.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "GameObject.h"
#include "GameTime.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Spell.h"
#include "SpellMgr.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "WorldSession.h"
#include <algorithm>
#include <string>

namespace DungeonKit
{
    namespace
    {
        bool Counts(Player const* p)
        {
            return p && p->IsInWorld() && p->IsAlive() && !p->IsGameMaster();
        }

        // A bot (no session, or its socket closed): the Zul'Gurub altar rule.
        bool IsBot(Player const* p)
        {
            WorldSession* session = p ? p->GetSession() : nullptr;
            return !session || session->IsSocketClosed();
        }

        void Say(ObjectJobSpec const& spec, char const* what, std::string const& detail = {})
        {
            LogMechanic(spec.dungeon, spec.boss, (std::string(spec.name) + "-" + what).c_str(), detail);
        }

        bool CastingUse(Player const* p, uint32 useSpell)
        {
            Spell const* spell = p->GetCurrentSpell(CURRENT_GENERIC_SPELL);
            return spell && spell->GetSpellInfo() && spell->GetSpellInfo()->Id == useSpell;
        }

        uint32 MarkerOf(ObjectJobSpec const& spec)
        {
            return spec.doneAura ? spec.doneAura : spec.useSpell;
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // JobObjectAI
    // ----------------------------------------------------------------------------------------------------------------
    bool JobObjectAI::GossipHello(Player* player, bool reportUse)
    {
        if (reportUse || !player)
            return true;
        if (!_useSpell || !Counts(player))
            return true;        // no job here now: nothing (the object should not be selectable anyway)
        if (CastingUse(player, _useSpell))
            return true;
        if (!sSpellMgr->GetSpellInfo(_useSpell))
        {
            LogMechanic(_dungeon, _boss, "object-use-refused", Acore::StringFormat("object={} by={} no spell {}",
                me->GetEntry(), player->GetName(), _useSpell));
            return true;
        }
        if (player->IsMounted())
            player->RemoveAurasByType(SPELL_AURA_MOUNTED);
        SpellCastResult const result = player->CastSpell(player, _useSpell, false);
        if (result != SPELL_CAST_OK)
        {
            LogMechanic(_dungeon, _boss, "object-use-refused", Acore::StringFormat("object={} by={} result={}",
                me->GetEntry(), player->GetName(), uint32(result)));
            return true;
        }
        _users[player->GetGUID()] = uint64(GameTime::GetGameTimeMS().count());
        LogMechanic(_dungeon, _boss, "object-use", Acore::StringFormat("object={} by={}", me->GetEntry(),
            player->GetName()));
        return true;
    }

    void JobObjectAI::Arm(uint32 useSpell, char const* dungeon, char const* boss)
    {
        _useSpell = useSpell;
        _dungeon = dungeon;
        _boss = boss;
        _users.clear();
    }

    void JobObjectAI::Disarm()
    {
        _useSpell = 0;
        _users.clear();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // ObjectJobs
    // ----------------------------------------------------------------------------------------------------------------
    ObjectJobs::Job* ObjectJobs::Find(uint32 id)
    {
        auto it = std::find_if(_jobs.begin(), _jobs.end(), [id](Job const& j) { return j.id == id; });
        return it == _jobs.end() ? nullptr : &*it;
    }

    ObjectJobs::Job const* ObjectJobs::Find(uint32 id) const
    {
        auto it = std::find_if(_jobs.begin(), _jobs.end(), [id](Job const& j) { return j.id == id; });
        return it == _jobs.end() ? nullptr : &*it;
    }

    uint32 ObjectJobs::Open(Creature* owner, GameObject* object, ObjectJobSpec spec)
    {
        if (!owner || !owner->IsInWorld() || !object || !object->IsInWorld())
            return 0;
        if (uint32 const existing = JobOn(object->GetGUID()))
        {
            Say(spec, "open-refused", Acore::StringFormat("object={} job {} already open", object->GetEntry(),
                existing));
            return 0;
        }
        Job job;
        job.id = _nextId++;
        job.object = object->GetGUID();
        job.spec = std::move(spec);
        job.sinceHumanMs = job.spec.yieldBackMs;
        // The client refuses a click on an object created by a hostile unit, so the boss lets go of it while it is open.
        if (Unit* summoner = object->GetOwner())
        {
            job.summoner = summoner->GetGUID();
            summoner->RemoveGameObject(object, false);
        }
        object->RemoveGameObjectFlag(GO_FLAG_NOT_SELECTABLE);
        bool humans = false;
        if (auto* ai = dynamic_cast<JobObjectAI*>(object->AI()))
        {
            if (job.spec.useSpell)
            {
                ai->Arm(job.spec.useSpell, job.spec.dungeon, job.spec.boss);
                humans = true;
            }
        }
        else
            Say(job.spec, "no-script", Acore::StringFormat("object={}: no job object script, humans cannot use it",
                object->GetEntry()));
        Say(job.spec, "open", Acore::StringFormat("id={} object={} humans={} spell={}", job.id, object->GetEntry(),
            humans ? 1 : 0, job.spec.useSpell));
        _jobs.push_back(std::move(job));
        return _jobs.back().id;
    }

    bool ObjectJobs::NameForBots(Creature* owner, uint32 id)
    {
        Job* job = Find(id);
        if (!owner || !job)
            return false;
        if (!job->spec.anchorEntry)
        {
            Say(job->spec, "named-refused", Acore::StringFormat("id={} no anchor entry", id));
            return false;
        }
        job->named = true;
        Say(job->spec, "named", Acore::StringFormat("id={}", id));
        SyncSoak(owner, *job, false);
        return true;
    }

    void ObjectJobs::UnnameForBots(Creature* owner, uint32 id)
    {
        Job* job = Find(id);
        if (!job || !job->named)
            return;
        job->named = false;
        DropSoak(owner, *job);
        Say(job->spec, "unnamed", Acore::StringFormat("id={}", id));
    }

    void ObjectJobs::DropSoak(Creature* owner, Job& job)
    {
        if (job.soak)
            _soaks.Cancel(owner, job.soak);
        job.soak = 0;
        job.carriers.clear();
        Creature* anchor = owner && !job.anchor.IsEmpty() ? ObjectAccessor::GetCreature(*owner, job.anchor) : nullptr;
        if (anchor)
            anchor->DespawnOrUnsummon();
        job.anchor.Clear();
    }

    // The bots' Soak live exactly when JobSoakWanted says so.
    void ObjectJobs::SyncSoak(Creature* owner, Job& job, bool humanCasting)
    {
        bool const wanted = JobSoakWanted(true, job.named, humanCasting, job.sinceHumanMs, job.spec.yieldBackMs);
        if (!wanted)
        {
            if (job.soak)
            {
                DropSoak(owner, job);
                Say(job.spec, "yield-to-human", Acore::StringFormat("id={}", job.id));
            }
            return;
        }
        // KT-WC: the script's own carriers (the portal's place order, the crossing plan), asked every poll.
        GuidSet named;
        if (job.spec.botCarriers)
        {
            for (ObjectGuid const& g : job.spec.botCarriers(owner))
                named.insert(g);
            if (named.empty() || (job.soak && named != job.carriers))
            {
                if (job.soak)
                    _soaks.Cancel(owner, job.soak);     // the anchor stays: a new set registers below (or none)
                job.soak = 0;
                job.carriers.clear();
                if (named.empty())
                    return;
            }
        }
        if (job.soak)
        {
            std::vector<uint32> const live = _soaks.Ids();
            if (std::find(live.begin(), live.end(), job.soak) != live.end())
                return;
            job.soak = 0;   // ended (taken or lost): a new one below
        }
        GameObject* object = ObjectAccessor::GetGameObject(*owner, job.object);
        if (!object)
            return;
        Creature* anchor = !job.anchor.IsEmpty() ? ObjectAccessor::GetCreature(*owner, job.anchor) : nullptr;
        if (!anchor)
        {
            anchor = owner->SummonCreature(job.spec.anchorEntry, object->GetPositionX(), object->GetPositionY(),
                object->GetPositionZ(), object->GetOrientation(), TEMPSUMMON_MANUAL_DESPAWN);
            if (!anchor)
            {
                Say(job.spec, "anchor-failed", Acore::StringFormat("id={} entry={}", job.id, job.spec.anchorEntry));
                return;
            }
            if (job.spec.anchorPhaseMask)
                anchor->SetPhaseMask(job.spec.anchorPhaseMask, true);
            job.anchor = anchor->GetGUID();
        }
        DwellSoakSpec soak;
        soak.radius = job.spec.radius;
        soak.dwell = job.spec.dwell;
        soak.count = 1;
        soak.who = job.spec.who;
        soak.configure = job.spec.configure;
        if (job.spec.botCarriers)
        {
            soak.who.carriers = named;
            soak.count = static_cast<uint8>(std::min<std::size_t>(named.size(), 255));
            job.carriers = named;
        }
        else if (job.spec.botsOnly)
        {
            soak.who.carriers.clear();
            for (auto const& ref : owner->GetMap()->GetPlayers())
                if (Player* p = ref.GetSource(); Counts(p) && IsBot(p))
                    soak.who.carriers.insert(p->GetGUID());
            if (soak.who.carriers.empty())
                return;     // no bot to send: nothing to register (checked again on the next poll)
        }
        soak.excludeAura = job.spec.excludeAura;
        soak.draw = job.spec.draw;
        soak.color = job.spec.color;
        soak.tag = job.spec.tag;
        soak.dungeon = job.spec.dungeon;
        soak.boss = job.spec.boss;
        soak.name = job.spec.name;
        uint32 const jobId = job.id;
        soak.onDone = [this, jobId](Player* taker, Unit* /*anchor*/)
        {
            if (taker)
                _botDone.emplace_back(jobId, taker->GetGUID());
        };
        job.soak = _soaks.Add(owner, anchor, std::move(soak));
        if (!job.soak)
            Say(job.spec, "soak-refused", Acore::StringFormat("id={}", job.id));
    }

    void ObjectJobs::Shut(Creature* owner, Job& job, GameObject* object)
    {
        uint32 const marker = MarkerOf(job.spec);
        if (object)
        {
            if (auto* ai = dynamic_cast<JobObjectAI*>(object->AI()))
            {
                for (auto const& [guid, start] : ai->Users())
                    if (Player* p = ObjectAccessor::GetPlayer(*owner, guid))
                    {
                        if (CastingUse(p, job.spec.useSpell))
                            p->InterruptSpell(CURRENT_GENERIC_SPELL, false);
                        if (marker)
                            p->RemoveAurasDueToSpell(marker);
                    }
                ai->Disarm();
            }
            if (job.spec.lockOnClose)
                object->SetGameObjectFlag(GO_FLAG_NOT_SELECTABLE);
            // Back to its summoner (AddGameObject does nothing if the object has a creator again).
            if (Unit* summoner = job.summoner.IsEmpty() ? nullptr : ObjectAccessor::GetUnit(*object, job.summoner))
                summoner->AddGameObject(object);
        }
        DropSoak(owner, job);
    }

    void ObjectJobs::Finish(Creature* owner, uint32 id, Player* taker, char const* how)
    {
        Job* job = Find(id);
        if (!job)
            return;
        GameObject* object = ObjectAccessor::GetGameObject(*owner, job->object);
        ObjectJobSpec const spec = job->spec;
        Say(spec, "done", Acore::StringFormat("id={} object={} by={} how={}", id, object ? object->GetEntry() : 0,
            taker ? taker->GetName() : "?", how));
        if (spec.closeOnDone)
        {
            Shut(owner, *job, object);
            _jobs.erase(std::find_if(_jobs.begin(), _jobs.end(), [id](Job const& j) { return j.id == id; }));
        }
        else
        {
            // Stays open: the next human or the bots again, fresh.
            DropSoak(owner, *job);
            if (object)
                if (auto* ai = dynamic_cast<JobObjectAI*>(object->AI()))
                    ai->Arm(spec.useSpell, spec.dungeon, spec.boss);
        }
        if (spec.onDone && taker && object)
            spec.onDone(taker, object);
    }

    void ObjectJobs::Close(Creature* owner, uint32 id)
    {
        Job* job = Find(id);
        if (!job || !owner)
            return;
        Shut(owner, *job, ObjectAccessor::GetGameObject(*owner, job->object));
        Say(job->spec, "closed", Acore::StringFormat("id={}", id));
        _jobs.erase(std::find_if(_jobs.begin(), _jobs.end(), [id](Job const& j) { return j.id == id; }));
    }

    void ObjectJobs::Clear(Creature* owner)
    {
        for (uint32 const id : Ids())
            Close(owner, id);
        _soaks.Clear(owner);
        _botDone.clear();
        _pollMs = 0;
    }

    void ObjectJobs::Update(Creature* owner, uint32 diff)
    {
        if (!owner || !owner->IsInWorld() || _jobs.empty())
            return;
        _soaks.Update(owner, diff);
        // Bot completions caught by the held Soaks (the Soak is already gone).
        std::vector<std::pair<uint32, ObjectGuid>> botDone;
        botDone.swap(_botDone);
        _pollMs += diff;
        bool const poll = _pollMs >= kPollMs;
        uint32 const elapsed = _pollMs;
        if (poll)
            _pollMs = 0;

        for (uint32 const id : Ids())
        {
            Job* job = Find(id);
            if (!job)
                continue;
            GameObject* object = ObjectAccessor::GetGameObject(*owner, job->object);
            if (!object || !object->IsInWorld())
            {
                Say(job->spec, "lost", Acore::StringFormat("id={}", id));
                Close(owner, id);
                continue;
            }
            Player* humanTaker = nullptr;
            bool humanCasting = false;
            if (poll)
            {
                if (auto* ai = dynamic_cast<JobObjectAI*>(object->AI()))
                {
                    uint32 const marker = MarkerOf(job->spec);
                    std::vector<ObjectGuid> drop;
                    for (auto const& [guid, start] : ai->Users())
                    {
                        Player* p = ObjectAccessor::GetPlayer(*owner, guid);
                        if (!Counts(p) || p->GetMap() != owner->GetMap())
                        {
                            drop.push_back(guid);
                            continue;
                        }
                        bool const inRange = p->GetExactDist2d(object) <= job->spec.useRangeYd;
                        JobUser const step = JobUserStep(marker && p->HasAura(marker), inRange,
                            CastingUse(p, job->spec.useSpell));
                        if (step == JobUser::Done && !humanTaker)
                            humanTaker = p;
                        else if (step == JobUser::Casting)
                            humanCasting = true;
                        else if (step != JobUser::Done)
                        {
                            Say(job->spec, "use-dropped", Acore::StringFormat("id={} by={} why={}", id, p->GetName(),
                                kJobUserNames[uint8(step)]));
                            drop.push_back(guid);
                            if (marker)
                                p->RemoveAurasDueToSpell(marker);
                        }
                    }
                    for (ObjectGuid const& guid : drop)
                        ai->Forget(guid);
                }
                job->sinceHumanMs = humanCasting ? 0 : std::min<uint32>(job->sinceHumanMs + elapsed, 600000);
            }

            Player* botTaker = nullptr;
            for (auto const& [jobId, guid] : botDone)
                if (jobId == id && !botTaker)
                    botTaker = ObjectAccessor::GetPlayer(*owner, guid);
            if (botTaker)
                job->soak = 0;      // the held Soak ended with this completion

            switch (PickJobTaker(humanTaker != nullptr, botTaker != nullptr))
            {
                case JobTaker::Human:
                    if (uint32 const marker = MarkerOf(job->spec))
                        humanTaker->RemoveAurasDueToSpell(marker);
                    Finish(owner, id, humanTaker, "use");
                    continue;
                case JobTaker::Bot:
                    Finish(owner, id, botTaker, "dwell");
                    continue;
                default:
                    break;
            }
            if (poll)
                SyncSoak(owner, *job, humanCasting);
        }
    }

    bool ObjectJobs::IsOpen(uint32 id) const
    {
        return Find(id) != nullptr;
    }

    bool ObjectJobs::IsNamed(uint32 id) const
    {
        Job const* job = Find(id);
        return job && job->named;
    }

    uint32 ObjectJobs::JobOn(ObjectGuid object) const
    {
        for (Job const& j : _jobs)
            if (j.object == object)
                return j.id;
        return 0;
    }

    std::vector<uint32> ObjectJobs::Ids() const
    {
        std::vector<uint32> out;
        out.reserve(_jobs.size());
        for (Job const& j : _jobs)
            out.push_back(j.id);
        return out;
    }
}
